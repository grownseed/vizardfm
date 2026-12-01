// BBS Audio Capture, Dual AnalyserNode (60Hz FFT/Onset + Independent 220x48 Waveform),
// and Dual Transport (Wi-Fi WebSocket + USB-C WebMIDI SysEx/CC)

import {
  CTRL_SUBTYPE, PKT_TYPE, VIZ_FLAG,
  packTelemetry, packRecState, packUserPreset, packPreviewFrame, packWifiCreds,
  parseCtrlPacket, parseTelemetryPacket, sysexEncode, sysexDecode,
} from './protocol.js';

export class AutoBpmTracker {
  constructor() {
    this.rateHz = 50; // Fixed 20ms slots (independent of 60Hz/120Hz/144Hz monitor refresh)
    this.slotMs = 1000 / this.rateHz;
    this.len = 256; // 5.12s window
    this.buf = new Float32Array(this.len);
    this.reset();
  }

  reset() {
    this.buf.fill(0);
    this.wr = 0;
    this.count = 0;
    this.lastMs = 0;
    this.accMs = 0;
    this.slotPeak = 0;
    this.evalCd = 0;
    this.hist = [];
    this.bpm = 120;
    this.confidence = 0;
    this.locked = false;
  }

  push(flux, nowMs) {
    if (!this.lastMs) { this.lastMs = nowMs; return; }
    const dt = Math.min(200, Math.max(0, nowMs - this.lastMs));
    this.lastMs = nowMs;
    if (flux > this.slotPeak) this.slotPeak = flux;
    this.accMs += dt;
    while (this.accMs >= this.slotMs) {
      this.accMs -= this.slotMs;
      this.buf[this.wr & (this.len - 1)] = this.slotPeak;
      this.wr++;
      if (this.count < this.len) this.count++;
      this.slotPeak = 0;
      if (++this.evalCd >= 25 && this.count >= 120) { // Re-evaluate every 0.5s after 2.4s warmup
        this.evalCd = 0;
        this.evaluate();
      }
    }
  }

  evaluate() {
    const N = this.count;
    const sig = new Float32Array(N);
    const start = this.wr - N;
    let sum = 0;
    for (let i = 0; i < N; i++) {
      const v = this.buf[(start + i) & (this.len - 1)];
      sig[i] = v;
      sum += v;
    }
    const mean = sum / N;
    let absDev = 0;
    for (let i = 0; i < N; i++) {
      sig[i] -= mean;
      absDev += Math.abs(sig[i]);
    }
    if (absDev < N * 3) {
      this.confidence *= 0.6;
      if (this.confidence < 0.25) this.locked = false;
      return;
    }

    // Lags 16..44 @ 50Hz cover 68..187 BPM (scoring 17..43 => 70..176 BPM with parabolic neighbors)
    const lagMin = 16, lagMax = 44;
    const raw = new Float32Array(lagMax - lagMin + 1);
    let posSum = 0, posCnt = 0;
    let bestIdx = -1, bestWeighted = 0;

    for (let L = lagMin; L <= lagMax; L++) {
      let acc = 0;
      const pairs = N - L;
      for (let i = L; i < N; i++) acc += sig[i] * sig[i - L];
      const norm = pairs > 0 ? acc / pairs : 0;
      raw[L - lagMin] = norm;
      if (L >= 17 && L <= 43) {
        if (norm > 0) { posSum += norm; posCnt++; }
        const candBpm = (this.rateHz * 60) / L;
        // Gentle perceptual weighting around 122 BPM prevents 2x / 0.5x octave flips
        const z = (candBpm - 122) / 48;
        const weight = 0.82 + 0.18 * Math.exp(-0.5 * z * z);
        const score = norm > 0 ? norm * weight : 0;
        if (score > bestWeighted) {
          bestWeighted = score;
          bestIdx = L - lagMin;
        }
      }
    }

    if (bestIdx < 1 || bestIdx >= raw.length - 1 || !posCnt) {
      this.confidence *= 0.7;
      if (this.confidence < 0.25) this.locked = false;
      return;
    }

    const bestRaw = raw[bestIdx];
    const meanPos = posSum / posCnt;
    const ratio = meanPos > 1e-6 ? bestRaw / meanPos : 0;
    this.confidence = Math.max(0, Math.min(1, (ratio - 1.15) / 1.4));
    if (bestRaw < 40 || ratio < 1.32) {
      if (this.confidence < 0.25) this.locked = false;
      return;
    }

    // Parabolic interpolation around peak lag
    const y0 = raw[bestIdx - 1], y1 = raw[bestIdx], y2 = raw[bestIdx + 1];
    const denom = y0 - 2 * y1 + y2;
    let delta = denom < -1e-6 ? 0.5 * (y0 - y2) / denom : 0;
    delta = Math.max(-0.5, Math.min(0.5, delta));
    const lag = lagMin + bestIdx + delta;
    const rawBpm = Math.max(70, Math.min(175, Math.round((this.rateHz * 60) / lag)));

    this.hist.push(rawBpm);
    if (this.hist.length > 5) this.hist.shift();
    const sorted = [...this.hist].sort((a, b) => a - b);
    const med = sorted[sorted.length >> 1];

    if (!this.locked) {
      this.bpm = med;
    } else if (Math.abs(med - this.bpm) >= 2) {
      this.bpm = Math.round(this.bpm * 0.7 + med * 0.3);
    }
    this.locked = true;
  }
}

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
    this.bpmTracker = new AutoBpmTracker();
    this.detectedBpm = 120;
    this.bpmConfidence = 0;
    this.bpmLocked = false;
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
      this.recDest = this.ctx.createMediaStreamDestination ? this.ctx.createMediaStreamDestination() : null;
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
    this.bpmTracker.reset();
    this.bpmConfidence = 0;
    this.bpmLocked = false;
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
    if (this.recDest) node.connect(this.recDest);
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

  requireMediaDevice(method, label) {
    const md = navigator.mediaDevices;
    if (md && typeof md[method] === 'function') return md;
    if (typeof window !== 'undefined' && !window.isSecureContext) {
      const origin = `${location.protocol}//${location.host}`;
      throw new Error(
        `${label} is blocked by the browser on plain HTTP (${origin}).\n\n` +
        `To enable it on Wi-Fi BBS (Chrome / Edge / Android):\n` +
        `1. Open chrome://flags/#unsafely-treat-insecure-origin-as-secure\n` +
        `2. Add ${origin} and set the flag to Enabled\n` +
        `3. Relaunch the browser\n\n` +
        `Or open BBS over HTTPS / localhost (e.g. USB WebMIDI or local proxy).`
      );
    }
    throw new Error(`${label} is not supported in this browser.`);
  }

  async startMicOrUsb(deviceId = '') {
    const md = this.requireMediaDevice('getUserMedia', 'Mic / USB audio');
    this.ensureContext();
    const audioConstraints = {
      echoCancellation: false,
      noiseSuppression: false,
      autoGainControl: false,
    };
    if (deviceId) audioConstraints.deviceId = { exact: deviceId };
    const stream = await md.getUserMedia({ audio: audioConstraints, video: false });
    this.stopSource();
    this.stream = stream;
    const src = this.ctx.createMediaStreamSource(this.stream);
    this.connectNode(src, false); // Keep monitor off for mic/USB to avoid feedback
  }

  async startSystemAudio() {
    const md = this.requireMediaDevice('getDisplayMedia', 'System Audio capture');
    this.ensureContext();
    let stream;
    try {
      stream = await md.getDisplayMedia({
        audio: {
          echoCancellation: false,
          noiseSuppression: false,
          autoGainControl: false,
          suppressLocalAudioPlayback: false,
        },
        video: true,
      });
    } catch (err) {
      if (err && (err.name === 'NotAllowedError' || err.name === 'AbortError')) throw err;
      stream = await md.getDisplayMedia({ audio: true, video: true });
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
    const ctx = this.ctx;
    const bus = ctx.createGain();
    bus.gain.value = 0.55;
    this.connectNode(bus, true);

    // Pre-generate one shared noise buffer for snares & hi-hats (zero per-step allocations)
    const nLen = Math.floor(ctx.sampleRate * 0.16);
    const noiseBuf = ctx.createBuffer(1, nLen, ctx.sampleRate);
    const nCh = noiseBuf.getChannelData(0);
    for (let i = 0; i < nLen; i++) nCh[i] = Math.random() * 2 - 1;

    // 8-bar (128 x 16th-note @ 120 BPM = 16s) evolving FM groove:
    // Bars 0-3: Am - F - C - G | Bars 4-7: Dm - Am - F - E7 (with builds, fills & melody shift)
    const m2f = (m) => 440 * Math.pow(2, (m - 69) / 12);
    const roots = [33, 29, 36, 31, 38, 33, 29, 28]; // A1 F1 C2 G1 D2 A1 F1 E1
    const chords = [
      [0, 3, 7, 12], [0, 4, 7, 12], [0, 4, 7, 12], [0, 4, 7, 11],
      [0, 3, 7, 10], [0, 3, 7, 12], [0, 4, 7, 11], [0, 4, 7, 10],
    ];
    const bassPat = [0, -1, 12, 0, -1, 7, 12, -1, 0, 0, 12, -1, 7, -1, 10, 12];
    const arpA = [0, -1, 1, 2, -1, 3, 2, 1, 0, -1, 2, 3, 2, -1, 1, -1];
    const arpB = [3, 2, -1, 1, 2, 3, 1, -1, 3, -1, 2, 0, 1, 2, 3, 2];

    const fmTone = (now, freq, ratio, idx, dur, amp, endFreq = 0) => {
      const car = ctx.createOscillator(), mod = ctx.createOscillator();
      const mg = ctx.createGain(), cg = ctx.createGain();
      car.frequency.setValueAtTime(freq, now);
      if (endFreq) car.frequency.exponentialRampToValueAtTime(endFreq, now + dur * 0.7);
      mod.frequency.setValueAtTime(freq * ratio, now);
      mg.gain.setValueAtTime(freq * idx, now);
      mg.gain.exponentialRampToValueAtTime(8, now + dur);
      cg.gain.setValueAtTime(amp, now);
      cg.gain.exponentialRampToValueAtTime(0.001, now + dur);
      mod.connect(mg); mg.connect(car.frequency);
      car.connect(cg); cg.connect(bus);
      mod.start(now); car.start(now);
      mod.stop(now + dur + 0.01); car.stop(now + dur + 0.01);
    };

    const noiseHit = (now, type, freq, dur, amp) => {
      const ns = ctx.createBufferSource();
      ns.buffer = noiseBuf;
      const flt = ctx.createBiquadFilter();
      flt.type = type; flt.frequency.value = freq;
      const g = ctx.createGain();
      g.gain.setValueAtTime(amp, now);
      g.gain.exponentialRampToValueAtTime(0.001, now + dur);
      ns.connect(flt); flt.connect(g); g.connect(bus);
      ns.start(now); ns.stop(now + dur + 0.01);
    };

    let step = 0;
    this.testTimer = setInterval(() => {
      if (!this.ctx) return;
      const now = ctx.currentTime;
      const s = step & 15;
      const bar = (step >> 4) & 7;
      const root = roots[bar];
      const ch = chords[bar];
      const fill = bar === 7 && s >= 12;

      // 1. Kick (4-on-the-floor + syncopated pickups)
      if ((s & 3) === 0 || (bar % 2 === 1 && s === 14) || (bar === 3 && s === 10)) {
        const osc = ctx.createOscillator(), g = ctx.createGain();
        osc.frequency.setValueAtTime(145, now);
        osc.frequency.exponentialRampToValueAtTime(36, now + 0.13);
        g.gain.setValueAtTime(0.92, now);
        g.gain.exponentialRampToValueAtTime(0.001, now + 0.18);
        osc.connect(g); g.connect(bus);
        osc.start(now); osc.stop(now + 0.19);
      }

      // 2. Snare / clap on 2 & 4 (enters bar 1) + bar-8 turnaround roll
      if ((bar >= 1 && (s === 4 || s === 12)) || fill) {
        const amp = fill ? 0.22 + (s - 12) * 0.07 : 0.34;
        noiseHit(now, 'bandpass', 1850 + (bar & 1) * 350, 0.11, amp);
        fmTone(now, 195, 1.5, 0.9, 0.08, amp * 0.65, 110);
      }

      // 3. Hi-hats (closed 16ths + open hat lift)
      if ((s & 1) === 1 || (bar >= 2 && (s === 6 || s === 14))) {
        const open = (s === 14 && (bar & 1) === 1) || (s === 10 && bar >= 4);
        noiseHit(now, 'highpass', open ? 6200 : 7600, open ? 0.12 : 0.04, open ? 0.24 : (s % 4 === 2 ? 0.2 : 0.13));
      }

      // 4. Evolving FM bassline (brightens in Section B bars 4..7)
      const bo = bassPat[s];
      if (bo >= 0 && !fill) {
        const f = m2f(root + bo);
        const modIdx = (bar >= 4 ? 3.2 : 2.1) + (s % 4 === 0 ? 1.0 : 0);
        fmTone(now, f, 2, modIdx, s % 4 === 0 ? 0.22 : 0.14, 0.3);
      }

      // 5. Melodic DX7 bell arp (upper mids & highs) + warm chord stab on bar start
      const ai = (bar >= 4 ? arpB : arpA)[s];
      if (ai >= 0 && (bar >= 1 || s >= 8)) {
        const oct = (bar === 5 || bar === 6) ? 36 : 24;
        const f = m2f(root + oct + ch[ai % ch.length]);
        fmTone(now, f, bar >= 4 ? 3 : 2, 1.8, 0.18, 0.16);
      }
      if (s === 0 && bar >= 2) {
        for (const deg of [1, 2]) {
          fmTone(now, m2f(root + 24 + ch[deg]), 1, 0.7, 0.52, 0.1);
        }
      }

      step = (step + 1) & 127;
    }, 125); // 16th note @ exact 120 BPM
  }

  analyze(nowMs = (typeof performance !== 'undefined' ? performance.now() : Date.now())) {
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

    // Spectral-flux onset / transient beat_pulse + Auto-BPM tracker
    if (flux > 60 && flux > this.prevFlux * 1.35) {
      this.beatPulse = Math.min(255, Math.round(flux * 1.4));
    } else {
      this.beatPulse = Math.floor(this.beatPulse * 0.82);
    }
    this.prevFlux = this.prevFlux * 0.7 + flux * 0.3;

    this.bpmTracker.push(flux, nowMs);
    this.detectedBpm = this.bpmTracker.bpm;
    this.bpmConfidence = this.bpmTracker.confidence;
    this.bpmLocked = this.bpmTracker.locked;
  }

  drawWaveformMonitor(canvas, thresholdDb, extBands = null, dispDb = null) {
    const ctx = canvas.getContext('2d');
    const W = canvas.width, H = canvas.height;
    const db = dispDb ?? this.rmsDb;
    ctx.fillStyle = 'rgba(6,10,14,0.88)';
    ctx.fillRect(0, 0, W, H);

    // Peak level color: green (< -12dB), amber (-12..-3dB), red (> -3dB)
    const waveCol = db > -3 ? '#ff4055' : (db > -12 ? '#ffb020' : '#32e875');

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

    if (extBands) {
      // Live 16-band bar preview when driven by FM-1 USB-Host audio telemetry
      ctx.fillStyle = waveCol;
      const bw = W / 16;
      for (let i = 0; i < 16; i++) {
        const bh = Math.round((extBands[i] / 255) * (H - 4));
        if (bh > 0) ctx.fillRect(Math.round(i * bw) + 1, H - bh, Math.max(2, Math.floor(bw) - 2), bh);
      }
    } else if (this.waveBuf) {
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
    ctx.fillText(`${db.toFixed(0)}dB / THR ${thresholdDb}dB`, 5, 11);
  }
}

export const BLE_MIDI_SVC  = '03b80e5a-ede8-4b33-a751-6ce34ec4c700';
export const BLE_MIDI_CHAR = '7772e5db-3868-4112-a1a9-f2669d106bf3';

export function bleMidiEncodeSysex(sx, maxChunk = 180, tsMs = 0) {
  if (!sx || sx.length < 2 || sx[0] !== 0xf0 || sx[sx.length - 1] !== 0xf7) return [];
  const ts = (tsMs | 0) & 0x1fff;
  const hdr = 0x80 | ((ts >> 7) & 0x3f);
  const lo = 0x80 | (ts & 0x7f);
  const cap = Math.max(8, maxChunk | 0);
  if (sx.length + 3 <= cap) {
    const out = new Uint8Array(sx.length + 3);
    out[0] = hdr;
    out[1] = lo;
    out.set(sx.subarray(0, sx.length - 1), 2);
    out[sx.length + 1] = lo;
    out[sx.length + 2] = 0xf7;
    return [out];
  }
  const chunks = [];
  let cur = [hdr, lo, 0xf0];
  for (let i = 1; i < sx.length - 1; i++) {
    if (cur.length >= cap) {
      chunks.push(new Uint8Array(cur));
      cur = [hdr];
    }
    cur.push(sx[i]);
  }
  if (cur.length + 2 <= cap) {
    cur.push(lo, 0xf7);
    chunks.push(new Uint8Array(cur));
  } else {
    chunks.push(new Uint8Array(cur));
    chunks.push(new Uint8Array([hdr, lo, 0xf7]));
  }
  return chunks;
}

export function bleMidiDecodePacket(data, rx) {
  const out = [];
  if (!data || data.length < 2 || (data[0] & 0xc0) !== 0x80) return out;
  let afterTs = false;
  for (let i = 1; i < data.length; i++) {
    const b = data[i];
    if (b >= 0x80) {
      if (!afterTs) { afterTs = true; continue; }
      afterTs = false;
      if (b >= 0xf8) {
        out.push(new Uint8Array([b]));
      } else if (b === 0xf0) {
        rx.inSysex = true; rx.sysex = [0xf0]; rx.rs = 0; rx.need = 0;
      } else if (b === 0xf7) {
        if (rx.inSysex) {
          rx.sysex.push(0xf7);
          out.push(new Uint8Array(rx.sysex));
          rx.inSysex = false; rx.sysex = [];
        }
      } else {
        rx.inSysex = false; rx.sysex = [];
        const need = b < 0xf0 ? ((b & 0xe0) === 0xc0 ? 1 : 2) : (b === 0xf2 ? 2 : (b === 0xf1 || b === 0xf3 ? 1 : 0));
        rx.rs = b < 0xf0 ? b : 0;
        if (need === 0) { out.push(new Uint8Array([b])); rx.need = 0; }
        else { rx.msg = [b]; rx.need = need; }
      }
    } else {
      afterTs = false;
      if (rx.inSysex) {
        if (rx.sysex.length < 512) rx.sysex.push(b);
      } else {
        if (rx.need === 0 && rx.rs) {
          rx.msg = [rx.rs];
          rx.need = (rx.rs & 0xe0) === 0xc0 ? 1 : 2;
        }
        if (rx.need > 0) {
          rx.msg.push(b);
          if (rx.msg.length === rx.need + 1) {
            out.push(new Uint8Array(rx.msg));
            rx.msg = []; rx.need = 0;
          }
        }
      }
    }
  }
  return out;
}

export class Fm1Transport {
  constructor(onCtrlEvent, onStatus, onLog = null, onConnect = null) {
    this.onCtrlEvent = onCtrlEvent;
    this.onStatus = onStatus;
    this.onLog = onLog;
    this.onConnect = onConnect;
    this.ws = null;
    this.wsUrl = null;
    this.wsWasOpen = false;
    this.wsRetryTimer = null;
    this.midiAccess = null;
    this.midiOut = null;
    this.midiIn = null;
    this.midiIns = [];
    this.midiRebindTimer = null;
    this.sysexEnabled = false;
    this.bleDevice = null;
    this.bleChar = null;
    this.bleChunkMax = 180;
    this.bleTxBusy = false;
    this.bleUrgentQ = [];
    this.bleLatestTelem = null;
    this.bleRxState = { inSysex: false, sysex: [], rs: 0, msg: [], need: 0 };
    this.rxCount = 0;
    this.txCount = 0;
    this.lastToggleMs = {};
    this.seq = 0;
    this.mode = 'DISCONNECTED';
  }

  logMsg(dir, src, bytes, detail = '') {
    if (!this.onLog) return;
    let hex = '';
    if (bytes && bytes.length) {
      const cap = Math.min(bytes.length, 20);
      const parts = [];
      for (let i = 0; i < cap; i++) parts.push(bytes[i].toString(16).padStart(2, '0').toUpperCase());
      hex = parts.join(' ') + (bytes.length > cap ? ` …(+${bytes.length - cap}B)` : '');
    }
    this.onLog({ dir, src, hex, len: bytes ? bytes.length : 0, detail, rx: this.rxCount, tx: this.txCount });
  }

  connectWebSocket(url) {
    try {
      clearTimeout(this.wsRetryTimer);
      this.wsRetryTimer = null;
      if (this.ws) {
        this.ws.onclose = null;
        this.ws.close();
      }
      const wsUrl = url || this.wsUrl || `${location.protocol === 'https:' ? 'wss' : 'ws'}://${location.host}/ws`;
      this.wsUrl = wsUrl;
      const ws = new WebSocket(wsUrl);
      ws.binaryType = 'arraybuffer';
      ws.onopen = () => {
        const reconnected = this.wsWasOpen;
        this.wsWasOpen = true;
        this.mode = 'WS';
        this.onStatus('Wi-Fi WS Connected');
        this.logMsg('SYS', 'WS', null, `${reconnected ? 'Reconnected' : 'Connected'} ${wsUrl}`);
        if (this.onConnect) this.onConnect('WS', reconnected);
      };
      ws.onclose = () => {
        if (this.mode === 'WS') {
          this.mode = 'DISCONNECTED';
          this.onStatus('WS Disconnected — reconnecting...');
          this.logMsg('SYS', 'WS', null, 'Disconnected (auto-reconnecting)');
        }
        if (this.wsWasOpen && this.mode !== 'WEBMIDI') {
          clearTimeout(this.wsRetryTimer);
          this.wsRetryTimer = setTimeout(() => {
            if (this.mode !== 'WEBMIDI') this.connectWebSocket(this.wsUrl);
          }, 2000);
        }
      };
      ws.onerror = () => { };
      ws.onmessage = (ev) => {
        if (ev.data instanceof ArrayBuffer) {
          const u8 = new Uint8Array(ev.data);
          this.rxCount++;
          if (u8.length >= 48 && u8[3] === PKT_TYPE.TELEMETRY) {
            const t = parseTelemetryPacket(u8);
            if (t && this.onTelemetry) this.onTelemetry(t);
            return;
          }
          const ctrl = parseCtrlPacket(u8);
          this.logMsg('RX', 'WS', u8, ctrl ? `CTRL sub=${ctrl.subtype} id=${ctrl.id} val=${ctrl.val}` : 'unrecognized');
          if (ctrl) this.onCtrlEvent(ctrl);
        }
      };
      this.ws = ws;
    } catch { }
  }

  listMidiPorts() {
    if (!this.midiAccess) return { inputs: [], outputs: [] };
    const mapPort = (p) => ({ id: p.id, name: p.name || p.id, state: p.state || '', mfr: p.manufacturer || '' });
    return {
      inputs: Array.from(this.midiAccess.inputs.values()).map(mapPort),
      outputs: Array.from(this.midiAccess.outputs.values()).map(mapPort),
    };
  }

  async bindMidiPorts(outputs, inputs) {
    for (const prev of this.midiIns) prev.onmidimessage = null;
    this.midiOut = outputs[0] || null;
    this.midiIns = inputs;
    this.midiIn = this.midiIns[0] || null;

    if (this.midiOut && typeof this.midiOut.open === 'function') {
      try { await this.midiOut.open(); } catch { }
    }
    for (const inp of this.midiIns) {
      if (typeof inp.open === 'function') {
        try { await inp.open(); } catch { }
      }
      const pname = inp.name || inp.id || 'MIDI-IN';
      inp.onmidimessage = (ev) => this.handleMidiIn(ev.data, pname);
    }

    if (this.midiOut || this.midiIns.length) {
      const wasConnected = this.mode === 'WEBMIDI';
      this.mode = 'WEBMIDI';
      const outName = this.midiOut ? this.midiOut.name : 'none';
      const inName = this.midiIns.length ? this.midiIns.map((p) => p.name).join(', ') : 'none';
      const sxTag = this.sysexEnabled ? '' : ' [no-sysex]';
      this.onStatus(`USB WebMIDI: ${outName} | RX: ${inName}${sxTag}`);
      this.logMsg('SYS', 'MIDI', null, `Bound OUT=[${outName}] IN=[${inName}] sysex=${this.sysexEnabled}`);
      if (this.onConnect) this.onConnect('WEBMIDI', wasConnected);
      return true;
    }
    this.onStatus('No Vizard USB MIDI device found');
    this.logMsg('SYS', 'MIDI', null, 'No MIDI ports found');
    return false;
  }

  async selectMidiPorts(outId, inId) {
    if (!this.midiAccess) return this.connectWebMidi();
    const allOut = Array.from(this.midiAccess.outputs.values());
    const allIn = Array.from(this.midiAccess.inputs.values());
    const selOut = outId === '__none__' ? [] : allOut.filter((p) => p.id === outId);
    const selIn = inId === '__all__' ? allIn : (inId === '__none__' ? [] : allIn.filter((p) => p.id === inId));
    return this.bindMidiPorts(selOut, selIn);
  }

  async connectWebMidi() {
    if (!navigator.requestMIDIAccess) {
      this.onStatus('WebMIDI not supported in this browser');
      this.logMsg('SYS', 'MIDI', null, 'WebMIDI unsupported');
      return false;
    }
    try {
      this.midiAccess = await navigator.requestMIDIAccess({ sysex: true });
      this.sysexEnabled = true;
    } catch {
      try {
        this.midiAccess = await navigator.requestMIDIAccess({ sysex: false });
        this.sysexEnabled = false;
      } catch (err) {
        const hint = (typeof window !== 'undefined' && !window.isSecureContext)
          ? ' (requires HTTPS or localhost)'
          : '';
        this.onStatus(`WebMIDI blocked${hint}`);
        this.logMsg('SYS', 'MIDI', null, `WebMIDI failed: ${err?.message || err}`);
        return false;
      }
    }

    const isThrough = (name) => (name || '').toLowerCase().includes('midi through');
    const isVizardPort = (name) => {
      const n = (name || '').toLowerCase();
      return !isThrough(n) && (n.includes('vizard') || n.includes('fm-1') || n.includes('fm1') || n.includes('mutafono'));
    };

    const autoBindVizardPorts = () => {
      const outputs = Array.from(this.midiAccess.outputs.values()).filter((p) => p.state !== 'disconnected');
      const inputs = Array.from(this.midiAccess.inputs.values()).filter((p) => p.state !== 'disconnected');
      this.logMsg('SYS', 'MIDI', null, `Detected ${outputs.length} OUT (${outputs.map((p) => p.name).join(', ') || 'none'}), ${inputs.length} IN (${inputs.map((p) => p.name).join(', ') || 'none'})`);
      const nonThroughOut = outputs.filter((p) => !isThrough(p.name));
      const nonThroughIn = inputs.filter((p) => !isThrough(p.name));
      const matchedOut = nonThroughOut.find((p) => isVizardPort(p.name)) || nonThroughOut[0] || null;
      const matchedIns = nonThroughIn.filter((p) => isVizardPort(p.name));
      const chosenIns = matchedIns.length ? matchedIns : (nonThroughIn[0] ? [nonThroughIn[0]] : []);
      return this.bindMidiPorts(matchedOut ? [matchedOut] : [], chosenIns);
    };

    this.midiAccess.onstatechange = (ev) => {
      const p = ev.port;
      if (!p) return;
      this.logMsg('SYS', 'MIDI', null, `Port ${p.type} "${p.name}" -> ${p.state} (${p.connection})`);
      if (p.state === 'disconnected') {
        if (this.midiOut && this.midiOut.id === p.id) this.midiOut = null;
        this.midiIns = this.midiIns.filter((x) => x.id !== p.id);
        this.midiIn = this.midiIns[0] || null;
        if (!this.midiOut && !this.midiIns.length && this.mode === 'WEBMIDI') {
          this.mode = 'DISCONNECTED';
          this.onStatus('USB WebMIDI Disconnected — waiting for FM-1...');
        }
      } else if (p.state === 'connected' && this.mode !== 'WS' && !isThrough(p.name)) {
        // FM-1 rebooted / re-plugged: debounce slightly so IN & OUT finish enumerating, then auto-rebind & sync!
        const missingSide = (p.type === 'output' && (!this.midiOut || this.midiOut.state === 'disconnected')) ||
                            (p.type === 'input' && !this.midiIns.some((x) => x.id === p.id));
        if (missingSide || this.mode === 'DISCONNECTED') {
          clearTimeout(this.midiRebindTimer);
          this.midiRebindTimer = setTimeout(() => { autoBindVizardPorts(); }, 200);
        }
      }
    };

    return autoBindVizardPorts();
  }

  disconnectBleMidi() {
    this.bleUrgentQ = [];
    this.bleLatestTelem = null;
    this.bleTxBusy = false;
    const dev = this.bleDevice;
    this.bleChar = null;
    this.bleDevice = null;
    if (dev?.gatt?.connected) {
      try { dev.gatt.disconnect(); } catch { }
    }
    if (this.mode === 'BLE') {
      this.mode = 'DISCONNECTED';
      this.onStatus('BLE-MIDI Disconnected');
    }
  }

  async connectBleMidi() {
    if (this.mode === 'BLE' && this.bleChar) {
      this.disconnectBleMidi();
      return false;
    }
    if (typeof navigator === 'undefined' || !navigator.bluetooth) {
      const isLinux = typeof navigator !== 'undefined' && /linux/i.test(navigator.userAgent || '') && !/android/i.test(navigator.userAgent || '');
      const hint = (typeof window !== 'undefined' && !window.isSecureContext)
        ? ' (requires HTTPS or localhost)'
        : (isLinux ? ' (on Linux Chrome enable chrome://flags/#enable-web-bluetooth)' : ' (use Chrome/Edge)');
      this.onStatus(`Web Bluetooth unavailable${hint}`);
      return false;
    }
    try {
      this.onStatus('Scanning BLE-MIDI...');
      const device = await navigator.bluetooth.requestDevice({
        filters: [{ services: [BLE_MIDI_SVC] }],
      });
      this.disconnectBleMidi();
      this.bleDevice = device;
      this.bleChunkMax = 180;
      this.bleRxState = { inSysex: false, sysex: [], rs: 0, msg: [], need: 0 };
      device.addEventListener('gattserverdisconnected', () => {
        if (this.bleDevice === device) {
          this.bleChar = null;
          this.bleUrgentQ = [];
          this.bleLatestTelem = null;
          this.bleTxBusy = false;
          if (this.mode === 'BLE') {
            this.mode = 'DISCONNECTED';
            this.onStatus('BLE-MIDI Disconnected');
          }
        }
      });
      const server = await device.gatt.connect();
      const service = await server.getPrimaryService(BLE_MIDI_SVC);
      const ch = await service.getCharacteristic(BLE_MIDI_CHAR);
      ch.addEventListener('characteristicvaluechanged', (ev) => {
        const v = ev.target?.value;
        if (!v) return;
        const u8 = new Uint8Array(v.buffer, v.byteOffset, v.byteLength);
        const msgs = bleMidiDecodePacket(u8, this.bleRxState);
        for (const m of msgs) this.handleMidiIn(m, 'BLE');
      });
      await ch.startNotifications();
      this.bleChar = ch;
      this.mode = 'BLE';
      const name = device.name || 'VizardFM';
      this.onStatus(`BLE-MIDI: ${name}`);
      this.logMsg('SYS', 'BLE', null, `Connected ${name}`);
      if (this.onConnect) this.onConnect('BLE', false);
      return true;
    } catch (err) {
      if (err?.name !== 'NotFoundError') {
        this.onStatus(`BLE-MIDI failed: ${err?.message || err}`);
        this.logMsg('ERR', 'BLE', null, `${err?.message || err}`);
      } else if (this.mode === 'DISCONNECTED') {
        this.onStatus('Offline');
      }
      return false;
    }
  }

  async flushBleTx() {
    if (this.bleTxBusy || !this.bleChar || this.mode !== 'BLE') return;
    this.bleTxBusy = true;
    try {
      while (this.bleChar && this.mode === 'BLE') {
        const next = this.bleUrgentQ.length ? this.bleUrgentQ.shift() : this.bleLatestTelem;
        if (!next) break;
        if (next === this.bleLatestTelem) this.bleLatestTelem = null;
        const ts = (typeof performance !== 'undefined' && performance.now) ? performance.now() : Date.now();
        let chunks = bleMidiEncodeSysex(next.sx, this.bleChunkMax, ts);
        for (let i = 0; i < chunks.length; i++) {
          if (!this.bleChar || this.mode !== 'BLE') break;
          try {
            if (this.bleChar.writeValueWithoutResponse) await this.bleChar.writeValueWithoutResponse(chunks[i]);
            else await this.bleChar.writeValue(chunks[i]);
          } catch (err) {
            if (this.bleChunkMax > 20 && chunks[i].length > 20) {
              this.bleChunkMax = 20;
              chunks = bleMidiEncodeSysex(next.sx, 20, ts);
              i = -1;
              continue;
            }
            throw err;
          }
        }
        this.txCount++;
        if (next.label || (this.txCount % 60 === 1)) {
          this.logMsg('TX', 'BLE', next.sx, next.label || `telemetry #${this.txCount}`);
        }
      }
    } catch (err) {
      this.logMsg('ERR', 'BLE', null, `BLE TX failed: ${err?.message || err}`);
    } finally {
      this.bleTxBusy = false;
      if ((this.bleUrgentQ.length || this.bleLatestTelem) && this.bleChar && this.mode === 'BLE') {
        setTimeout(() => this.flushBleTx(), 4);
      }
    }
  }

  emitCtrlDedup(evt) {
    if (evt.subtype === CTRL_SUBTYPE.GRAPHICS_ONLY || evt.subtype === CTRL_SUBTYPE.TAP_TEMPO) {
      const now = (typeof performance !== 'undefined' && performance.now) ? performance.now() : Date.now();
      const prev = this.lastToggleMs[evt.subtype];
      if (prev !== undefined && (now - prev) < 50) return;
      this.lastToggleMs[evt.subtype] = now;
    }
    this.onCtrlEvent(evt);
  }

  handleMidiIn(data, portName = 'MIDI') {
    if (!data || !data.length) return;
    this.rxCount++;
    if (data[0] === 0xf0) {
      const raw = sysexDecode(data);
      if (raw && raw.length >= 48 && raw[0] === 0x46 && raw[1] === 0x56 && raw[3] === PKT_TYPE.TELEMETRY && portName === 'BLE') {
        const t = parseTelemetryPacket(raw);
        if (t && this.onTelemetry) this.onTelemetry(t);
        return;
      }
      const ctrl = raw ? parseCtrlPacket(raw) : null;
      let detail = 'SysEx (non-Vizard)';
      if (ctrl) {
        detail = `SysEx CTRL sub=${ctrl.subtype} id=${ctrl.id} val=${ctrl.val}`;
      } else if (raw && raw.length >= 4 && raw[0] === 0x46 && raw[1] === 0x56) {
        const t = raw[3];
        if (t === PKT_TYPE.TELEMETRY || t === PKT_TYPE.PING || t === PKT_TYPE.REC_STATE) {
          detail = `LOOPBACK (own TX pkt type=${t} echoed back!)`;
        } else {
          detail = `Vizard SysEx type=${t} (${raw.length}B)`;
        }
      } else if (raw) {
        detail = `SysEx ${raw.length}B`;
      }
      this.logMsg('RX', portName, data, detail);
      if (ctrl) this.emitCtrlDedup(ctrl);
      return;
    }
    const status = data[0] & 0xf0;
    if (status === 0xb0) {
      const cc = data[1], val = data[2];
      let evt = null;
      if (cc >= 16 && cc <= 23) evt = { subtype: CTRL_SUBTYPE.KNOB, id: cc - 16, val: val << 1 };
      else if (cc === 24) evt = { subtype: CTRL_SUBTYPE.SCENE, id: 0, val };
      else if (cc === 25) evt = { subtype: CTRL_SUBTYPE.PALETTE, id: 0, val };
      else if (cc === 26) evt = { subtype: CTRL_SUBTYPE.FLAGS, id: 0, val };
      else if (cc === 27) evt = { subtype: CTRL_SUBTYPE.MASTER_GAIN, id: 0, val: val << 1 };
      else if (cc === 28) evt = { subtype: CTRL_SUBTYPE.GRAPHICS_ONLY, id: 0, val: 1 };
      else if (cc === 29) evt = { subtype: CTRL_SUBTYPE.TAP_TEMPO, id: 0, val };
      this.logMsg('RX', portName, data, evt ? `CC#${cc}=${val} -> sub=${evt.subtype}` : `CC#${cc}=${val} (unmapped)`);
      if (evt) this.emitCtrlDedup(evt);
    } else if (status === 0x90 || status === 0x80) {
      const idx = data[1] - (53 + 12);
      const on = (status === 0x90 && data[2] > 0) ? 1 : 0;
      const inRange = idx >= 0 && idx < 15;
      this.logMsg('RX', portName, data, inRange ? `Note ${data[1]} -> STINGER#${idx} ${on ? 'ON' : 'OFF'}` : `Note ${data[1]} vel=${data[2]} (outside stinger range 65..79)`);
      if (inRange) this.emitCtrlDedup({ subtype: CTRL_SUBTYPE.STINGER, id: idx, val: on });
    } else {
      this.logMsg('RX', portName, data, `MIDI status 0x${data[0].toString(16).toUpperCase()}`);
    }
  }

  sendRaw(bytes, label = '', urgent = true) {
    if (this.mode === 'BLE' && this.bleChar) {
      const sx = sysexEncode(bytes);
      if (urgent) {
        if (this.bleUrgentQ.length >= 12) this.bleUrgentQ.shift();
        this.bleUrgentQ.push({ sx, label });
      } else {
        this.bleLatestTelem = { sx, label };
      }
      this.flushBleTx();
      return true;
    }
    if (this.ws && this.ws.readyState === WebSocket.OPEN) {
      if (!urgent && this.ws.bufferedAmount > 512) return false;
      this.ws.send(bytes);
      this.txCount++;
      if (label || (this.txCount % 60 === 1)) this.logMsg('TX', 'WS', bytes, label || `telemetry #${this.txCount}`);
      return true;
    }
    if (this.midiOut && this.midiOut.state === 'connected' && this.sysexEnabled) {
      try {
        const sx = sysexEncode(bytes);
        this.midiOut.send(sx);
        this.txCount++;
        if (label || (this.txCount % 60 === 1)) this.logMsg('TX', this.midiOut.name || 'MIDI', sx, label || `telemetry #${this.txCount}`);
        return true;
      } catch (err) {
        this.logMsg('ERR', this.midiOut.name || 'MIDI', null, `send failed: ${err?.message || err}`);
        return false;
      }
    }
    return false;
  }

  sendPing() {
    const pkt = new Uint8Array([0x46, 0x56, 0x01, PKT_TYPE.PING]);
    return this.sendRaw(pkt, 'PING', true);
  }

  sendTelemetry(state, recStateCode, audioDb, bpm, controlMask = 0, urgent = false) {
    const pkt = packTelemetry(++this.seq, state, recStateCode, audioDb, bpm, controlMask);
    return this.sendRaw(pkt, '', urgent);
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

  sendWifiCreds(ssid, pass) {
    if (!ssid) return false;
    return this.sendRaw(packWifiCreds(ssid, pass), 'WIFI', true);
  }
}
