// BBS Audio Capture, Dual AnalyserNode (60Hz FFT/Onset + Independent 220x48 Waveform),
// and Dual Transport (Wi-Fi WebSocket + USB-C WebMIDI SysEx/CC)

import {
  CTRL_SUBTYPE, PKT_TYPE, VIZ_FLAG,
  packTelemetry, packRecState, packUserPreset, packPreviewFrame,
  parseCtrlPacket, sysexEncode, sysexDecode,
} from './protocol.js';

export class AudioHub {
  constructor() {
    this.ctx = null;
    this.fftAnalyser = null;
    this.waveAnalyser = null; // Dedicated AnalyserNode for corner 220x48 waveform
    this.monitorGain = null;
    this.monitorEnabled = false;
    this.sourceNode = null;
    this.stream = null;
    this.testTimer = null;
    this.fftBins = null;
    this.fftFloatBins = null;
    this.waveBuf = null;
    this.prevFlux = 0;
    this.beatPulse = 0;
    this.rmsDb = -96;
    this.rms = 0;
    this.bands = new Uint8Array(16);
    this.onAudioFrame = null; // Optional callback (left, right, tsUs) for AAC AudioSampleSource
    this.processorNode = null;
    this.recStartSec = 0;
  }

  ensureContext() {
    if (!this.ctx) {
      const AC = window.AudioContext || window.webkitAudioContext;
      this.ctx = new AC({ sampleRate: 48000 });
      this.fftAnalyser = this.ctx.createAnalyser();
      this.fftAnalyser.fftSize = 2048;
      this.fftAnalyser.smoothingTimeConstant = 0.55;
      this.waveAnalyser = this.ctx.createAnalyser();
      this.waveAnalyser.fftSize = 512;
      this.waveAnalyser.smoothingTimeConstant = 0.2;
      this.monitorGain = this.ctx.createGain();
      this.monitorGain.gain.value = 0.0;
      this.fftAnalyser.connect(this.monitorGain);
      this.monitorGain.connect(this.ctx.destination);
      this.silentSink = this.ctx.createGain();
      this.silentSink.gain.value = 0.0;
      this.silentSink.connect(this.ctx.destination);
      this.fftBins = new Uint8Array(this.fftAnalyser.frequencyBinCount);
      this.fftFloatBins = new Float32Array(this.fftAnalyser.frequencyBinCount);
      this.waveBuf = new Float32Array(this.waveAnalyser.fftSize);
    }
    if (this.ctx.state === 'suspended') this.ctx.resume();
  }

  stopSource() {
    if (this.testTimer) { clearInterval(this.testTimer); this.testTimer = null; }
    if (this.sourceNode) { try { this.sourceNode.disconnect(); } catch { } this.sourceNode = null; }
    if (this.processorNode) { try { this.processorNode.disconnect(); } catch { } this.processorNode = null; }
    if (this.stream) { this.stream.getTracks().forEach((t) => t.stop()); this.stream = null; }
    this.bands.fill(0);
    if (this.waveBuf) this.waveBuf.fill(0);
    this.rms = 0;
    this.rmsDb = -96;
    this.beatPulse = 0;
    this.prevFlux = 0;
  }

  setMonitor(enabled) {
    this.monitorEnabled = !!enabled;
    if (this.monitorGain) {
      this.monitorGain.gain.value = this.monitorEnabled ? 0.85 : 0.0;
    }
  }

  connectNode(node, monitor = false) {
    this.sourceNode = node;
    node.connect(this.fftAnalyser);
    node.connect(this.waveAnalyser);
    this.setMonitor(monitor);

    // Tap raw PCM for WebCodecs AAC AudioSampleSource during recording (muted sink so it never leaks to speakers)
    if (this.ctx.createScriptProcessor) {
      this.processorNode = this.ctx.createScriptProcessor(1024, 2, 2);
      node.connect(this.processorNode);
      this.processorNode.connect(this.silentSink);
      this.processorNode.onaudioprocess = (ev) => {
        if (!this.onAudioFrame) return;
        const l = ev.inputBuffer.getChannelData(0);
        const r = ev.inputBuffer.numberOfChannels > 1 ? ev.inputBuffer.getChannelData(1) : l;
        const tsUs = Math.max(0, (this.ctx.currentTime - this.recStartSec) * 1_000_000);
        this.onAudioFrame(new Float32Array(l), new Float32Array(r), tsUs);
      };
    }
  }

  async startMicOrUsb(deviceId = '') {
    this.ensureContext();
    const audioConstraints = {
      echoCancellation: false,
      noiseSuppression: false,
      autoGainControl: false,
    };
    if (deviceId) audioConstraints.deviceId = { exact: deviceId };
    const stream = await navigator.mediaDevices.getUserMedia({ audio: audioConstraints, video: false });
    this.stopSource();
    this.stream = stream;
    const src = this.ctx.createMediaStreamSource(this.stream);
    this.connectNode(src, false); // Keep monitor off for mic/USB to avoid feedback
  }

  async startSystemAudio() {
    this.ensureContext();
    let stream;
    try {
      stream = await navigator.mediaDevices.getDisplayMedia({
        audio: {
          echoCancellation: false,
          noiseSuppression: false,
          autoGainControl: false,
          suppressLocalAudioPlayback: false,
        },
        video: true,
      });
    } catch (err) {
      if (err && err.name === 'NotAllowedError') throw err;
      stream = await navigator.mediaDevices.getDisplayMedia({ audio: true, video: true });
    }
    // Stop unnecessary video track immediately; keep audio track
    stream.getVideoTracks().forEach((t) => t.stop());
    if (!stream.getAudioTracks().length) {
      stream.getTracks().forEach((t) => t.stop());
      throw new Error('No audio track shared — enable "Share audio" in the browser dialog');
    }
    this.stopSource();
    this.stream = stream;
    const src = this.ctx.createMediaStreamSource(this.stream);
    // CRITICAL: monitor=false — system/tab audio is already playing on the host speakers;
    // re-routing it to ctx.destination causes double-playback comb filtering and feedback loops.
    this.connectNode(src, false);
  }

  startTestSynth() {
    this.ensureContext();
    this.stopSource();
    const bus = this.ctx.createGain();
    bus.gain.value = 0.55;
    this.connectNode(bus, true);
    let step = 0;
    const notes = [110, 130.8, 146.8, 164.8, 196, 146.8, 220, 164.8];
    this.testTimer = setInterval(() => {
      if (!this.ctx) return;
      const now = this.ctx.currentTime;
      // Kick on 4-on-the-floor
      if (step % 2 === 0) {
        const osc = this.ctx.createOscillator();
        const g = this.ctx.createGain();
        osc.frequency.setValueAtTime(140, now);
        osc.frequency.exponentialRampToValueAtTime(36, now + 0.14);
        g.gain.setValueAtTime(0.9, now);
        g.gain.exponentialRampToValueAtTime(0.001, now + 0.18);
        osc.connect(g); g.connect(bus);
        osc.start(now); osc.stop(now + 0.2);
      }
      // FM bass/arp note
      const car = this.ctx.createOscillator();
      const mod = this.ctx.createOscillator();
      const mg = this.ctx.createGain();
      const cg = this.ctx.createGain();
      const f = notes[step % notes.length];
      car.frequency.value = f;
      mod.frequency.value = f * 2;
      mg.gain.setValueAtTime(f * 2.5, now);
      mg.gain.exponentialRampToValueAtTime(10, now + 0.18);
      cg.gain.setValueAtTime(0.32, now);
      cg.gain.exponentialRampToValueAtTime(0.001, now + 0.22);
      mod.connect(mg); mg.connect(car.frequency);
      car.connect(cg); cg.connect(bus);
      mod.start(now); car.start(now);
      mod.stop(now + 0.23); car.stop(now + 0.23);
      // Crisp metallic hi-hat / upper-band sparkle on alternating steps
      if (step % 2 === 1) {
        const len = Math.floor(this.ctx.sampleRate * 0.045);
        const nb = this.ctx.createBuffer(1, len, this.ctx.sampleRate);
        const ch = nb.getChannelData(0);
        for (let i = 0; i < len; i++) ch[i] = (Math.random() * 2 - 1) * (1 - i / len);
        const ns = this.ctx.createBufferSource();
        ns.buffer = nb;
        const hp = this.ctx.createBiquadFilter();
        hp.type = 'highpass';
        hp.frequency.value = 5500;
        const hg = this.ctx.createGain();
        hg.gain.setValueAtTime(0.24, now);
        hg.gain.exponentialRampToValueAtTime(0.001, now + 0.045);
        ns.connect(hp); hp.connect(hg); hg.connect(bus);
        ns.start(now);
      }
      step++;
    }, 240);
  }

  analyze() {
    if (!this.fftAnalyser) return;
    this.fftAnalyser.getFloatFrequencyData(this.fftFloatBins);
    this.waveAnalyser.getFloatTimeDomainData(this.waveBuf);

    // RMS in linear & dBFS
    let sumSq = 0;
    for (let i = 0; i < this.waveBuf.length; i++) sumSq += this.waveBuf[i] * this.waveBuf[i];
    const rmsF = Math.sqrt(sumSq / this.waveBuf.length);
    this.rmsDb = rmsF > 1e-5 ? Math.max(-96, 20 * Math.log10(rmsF)) : -96;
    this.rms = Math.min(255, Math.round(rmsF * 520));

    // 16 musical logarithmic frequency bands (28 Hz .. 13.5 kHz) using Parseval summed band power
    // so pink-spectrum music responds evenly from sub-bass through treble/hi-hats
    let flux = 0;
    const N = this.fftFloatBins.length;
    const binHz = (this.ctx.sampleRate || 48000) / this.fftAnalyser.fftSize;
    const minHz = 28;
    const ratio = 13500 / minHz;
    for (let b = 0; b < 16; b++) {
      const loHz = minHz * Math.pow(ratio, b / 16);
      const hiHz = minHz * Math.pow(ratio, (b + 1) / 16);
      const lo = Math.max(1, Math.floor(loHz / binHz));
      const hi = Math.max(lo + 1, Math.min(N, Math.ceil(hiHz / binHz)));
      let sumPower = 0;
      for (let k = lo; k < hi; k++) {
        const db = this.fftFloatBins[k];
        if (db > -90 && Number.isFinite(db)) {
          sumPower += Math.pow(10, db / 10);
        }
      }
      let val = 0;
      if (sumPower > 0) {
        // Perceptual treble presence lift (+0..+6 dB across bands 0..15)
        const bandDb = 10 * Math.log10(sumPower) + (b / 15) * 6;
        const norm = Math.max(0, Math.min(1, (bandDb + 72) / 58));
        val = Math.min(255, Math.round(Math.pow(norm, 1.3) * 255));
      }
      if (b < 5 && val > this.bands[b]) flux += (val - this.bands[b]);
      this.bands[b] = val;
    }

    // Spectral-flux onset / transient beat_pulse
    if (flux > 60 && flux > this.prevFlux * 1.35) {
      this.beatPulse = Math.min(255, Math.round(flux * 1.4));
    } else {
      this.beatPulse = Math.floor(this.beatPulse * 0.82);
    }
    this.prevFlux = this.prevFlux * 0.7 + flux * 0.3;
  }

  drawWaveformMonitor(canvas, thresholdDb) {
    const ctx = canvas.getContext('2d');
    const W = canvas.width, H = canvas.height;
    ctx.fillStyle = 'rgba(6,10,14,0.88)';
    ctx.fillRect(0, 0, W, H);

    // Peak level color: green (< -12dB), amber (-12..-3dB), red (> -3dB)
    const waveCol = this.rmsDb > -3 ? '#ff4055' : (this.rmsDb > -12 ? '#ffb020' : '#32e875');

    // Dashed horizontal auto-record trigger threshold line
    const normThr = Math.max(0, Math.min(1, (thresholdDb + 96) / 96));
    const thrY = Math.round(H * (1 - normThr * 0.9 - 0.05));
    ctx.save();
    ctx.strokeStyle = 'rgba(255, 190, 60, 0.85)';
    ctx.setLineDash([4, 3]);
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(0, thrY + 0.5);
    ctx.lineTo(W, thrY + 0.5);
    ctx.stroke();
    ctx.restore();

    // Live time-domain waveform
    if (this.waveBuf) {
      ctx.strokeStyle = waveCol;
      ctx.lineWidth = 1.5;
      ctx.beginPath();
      const step = this.waveBuf.length / W;
      for (let x = 0; x < W; x++) {
        const v = this.waveBuf[Math.floor(x * step)] || 0;
        const y = H * 0.5 - v * (H * 0.44);
        if (x === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
      }
      ctx.stroke();
    }

    ctx.fillStyle = 'rgba(220,235,230,0.85)';
    ctx.font = '10px monospace';
    ctx.fillText(`${this.rmsDb.toFixed(0)}dB / THR ${thresholdDb}dB`, 5, 11);
  }
}

export class Fm1Transport {
  constructor(onCtrlEvent, onStatus) {
    this.onCtrlEvent = onCtrlEvent;
    this.onStatus = onStatus;
    this.ws = null;
    this.midiOut = null;
    this.midiIn = null;
    this.midiIns = [];
    this.sysexEnabled = false;
    this.lastToggleMs = { [CTRL_SUBTYPE.GRAPHICS_ONLY]: 0, [CTRL_SUBTYPE.TAP_TEMPO]: 0 };
    this.seq = 0;
    this.mode = 'DISCONNECTED';
  }

  connectWebSocket(url) {
    try {
      if (this.ws) this.ws.close();
      const wsUrl = url || `${location.protocol === 'https:' ? 'wss' : 'ws'}://${location.host}/ws`;
      const ws = new WebSocket(wsUrl);
      ws.binaryType = 'arraybuffer';
      ws.onopen = () => { this.mode = 'WS'; this.onStatus('Wi-Fi WS Connected'); };
      ws.onclose = () => { if (this.mode === 'WS') { this.mode = 'DISCONNECTED'; this.onStatus('WS Disconnected'); } };
      ws.onerror = () => { };
      ws.onmessage = (ev) => {
        if (ev.data instanceof ArrayBuffer) {
          const ctrl = parseCtrlPacket(new Uint8Array(ev.data));
          if (ctrl) this.onCtrlEvent(ctrl);
        }
      };
      this.ws = ws;
    } catch { }
  }

  async connectWebMidi() {
    if (!navigator.requestMIDIAccess) {
      this.onStatus('WebMIDI not supported in this browser');
      return false;
    }
    let access;
    try {
      access = await navigator.requestMIDIAccess({ sysex: true });
      this.sysexEnabled = true;
    } catch {
      access = await navigator.requestMIDIAccess({ sysex: false });
      this.sysexEnabled = false;
    }

    const isVizardPort = (name) => {
      const n = (name || '').toLowerCase();
      return n.includes('vizard') || n.includes('fm-1') || n.includes('fm1') || n.includes('mutafono');
    };

    for (const prev of this.midiIns) prev.onmidimessage = null;
    this.midiIns = [];
    this.midiOut = null;
    this.midiIn = null;

    const outputs = Array.from(access.outputs.values());
    const inputs = Array.from(access.inputs.values());

    this.midiOut = outputs.find((p) => isVizardPort(p.name)) || outputs[0] || null;
    const matchedIns = inputs.filter((p) => isVizardPort(p.name));
    this.midiIns = matchedIns.length ? matchedIns : (inputs[0] ? [inputs[0]] : []);
    this.midiIn = this.midiIns[0] || null;

    if (this.midiOut && typeof this.midiOut.open === 'function') {
      try { await this.midiOut.open(); } catch { }
    }
    for (const inp of this.midiIns) {
      if (typeof inp.open === 'function') {
        try { await inp.open(); } catch { }
      }
      inp.onmidimessage = (ev) => this.handleMidiIn(ev.data);
    }

    if (this.midiOut || this.midiIn) {
      this.mode = 'WEBMIDI';
      const outName = this.midiOut ? this.midiOut.name : 'none';
      const inName = this.midiIns.length ? this.midiIns.map((p) => p.name).join(', ') : 'none';
      const sxTag = this.sysexEnabled ? '' : ' [no-sysex]';
      this.onStatus(`USB WebMIDI: ${outName} | RX: ${inName}${sxTag}`);
      return true;
    }
    this.onStatus('No Vizard USB MIDI device found');
    return false;
  }

  emitCtrlDedup(evt) {
    if (evt.subtype === CTRL_SUBTYPE.GRAPHICS_ONLY || evt.subtype === CTRL_SUBTYPE.TAP_TEMPO) {
      const now = (typeof performance !== 'undefined' && performance.now) ? performance.now() : Date.now();
      if (now - (this.lastToggleMs[evt.subtype] || 0) < 50) return;
      this.lastToggleMs[evt.subtype] = now;
    }
    this.onCtrlEvent(evt);
  }

  handleMidiIn(data) {
    if (!data || !data.length) return;
    if (data[0] === 0xf0) {
      const raw = sysexDecode(data);
      const ctrl = raw ? parseCtrlPacket(raw) : null;
      if (ctrl) this.emitCtrlDedup(ctrl);
      return;
    }
    const status = data[0] & 0xf0;
    if (status === 0xb0) {
      const cc = data[1], val = data[2];
      if (cc >= 16 && cc <= 23) this.emitCtrlDedup({ subtype: CTRL_SUBTYPE.KNOB, id: cc - 16, val: val << 1 });
      else if (cc === 24) this.emitCtrlDedup({ subtype: CTRL_SUBTYPE.SCENE, id: 0, val });
      else if (cc === 25) this.emitCtrlDedup({ subtype: CTRL_SUBTYPE.PALETTE, id: 0, val });
      else if (cc === 26) this.emitCtrlDedup({ subtype: CTRL_SUBTYPE.FLAGS, id: 0, val });
      else if (cc === 27) this.emitCtrlDedup({ subtype: CTRL_SUBTYPE.MASTER_GAIN, id: 0, val: val << 1 });
      else if (cc === 28) this.emitCtrlDedup({ subtype: CTRL_SUBTYPE.GRAPHICS_ONLY, id: 0, val: 1 });
      else if (cc === 29) this.emitCtrlDedup({ subtype: CTRL_SUBTYPE.TAP_TEMPO, id: 0, val });
    } else if (status === 0x90 || status === 0x80) {
      const idx = data[1] - (53 + 12);
      if (idx >= 0 && idx < 15) {
        this.emitCtrlDedup({ subtype: CTRL_SUBTYPE.STINGER, id: idx, val: (status === 0x90 && data[2] > 0) ? 1 : 0 });
      }
    }
  }

  sendRaw(bytes) {
    if (this.ws && this.ws.readyState === WebSocket.OPEN) {
      this.ws.send(bytes);
      return true;
    }
    if (this.midiOut && this.sysexEnabled) {
      try {
        this.midiOut.send(sysexEncode(bytes));
        return true;
      } catch {
        return false;
      }
    }
    return false;
  }

  sendTelemetry(state, recStateCode, audioDb, bpm, controlMask = 0) {
    const pkt = packTelemetry(++this.seq, state, recStateCode, audioDb, bpm, controlMask);
    return this.sendRaw(pkt);
  }

  sendRecState(recStateCode, thresholdDb) {
    return this.sendRaw(packRecState(recStateCode, thresholdDb));
  }

  sendPreset(presetObj) {
    return this.sendRaw(packUserPreset(presetObj));
  }

  sendPreview(pv) {
    return this.sendRaw(packPreviewFrame(pv.width, pv.height, pv.paletteRgb565, pv.indices));
  }
}
