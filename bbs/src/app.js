// BBS Main Controller: Two-layer UI, Auto-hiding HUD, Graphics-Only Mode (G / HOME),
// MP4 Auto-Record, Preset/Palette Designer, Custom Shader Editor, Wi-Fi Provisioning

import { CTRL_SUBTYPE, VIZ_FLAG, packRgb565 } from './protocol.js';
import { VizEngine, SCENE_NAMES, DEFAULT_CUSTOM_GLSL } from './renderer.js';
import { AudioHub, Fm1Transport } from './io.js';
import {
  Output, Mp4OutputFormat, CanvasSource, AudioSampleSource,
  BufferTarget, StreamTarget, AutoRecordMachine,
} from './mediabunny.js';

const $ = (id) => document.getElementById(id);

const state = {
  bands: new Uint8Array(16),
  rms: 0,
  beatPulse: 0,
  sceneId: 0,
  paletteId: 0,
  params: [128, 128, 96, 160, 128, 128, 64, 128],
  flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH,
  stingers: 0,
  masterGain: 128,
  bpm: 120,
};

const engine = new VizEngine($('viz-canvas'));
const audio = new AudioHub();
let graphicsOnly = false;
let hudIdleTimer = null;
let recOutput = null;
let recVideo = null;
let recAudio = null;
let recStartMs = 0;
let recFrameIdx = 0;
let useStreamTarget = false;
let pendingStreamHandle = null;
let controlDirtyMask = 0;
let lastPreviewSentMs = 0;

function recCode(s) { return s === 'RECORDING' ? 2 : (s === 'ARMED' ? 1 : 0); }

const transport = new Fm1Transport((evt) => {
  switch (evt.subtype) {
    case CTRL_SUBTYPE.KNOB:
      if (evt.id < 8) { state.params[evt.id] = evt.val; syncUiFromState(); }
      break;
    case CTRL_SUBTYPE.SCENE:
      state.sceneId = evt.val % SCENE_NAMES.length; syncUiFromState();
      break;
    case CTRL_SUBTYPE.PALETTE:
      state.paletteId = evt.val % engine.palettes.length; syncUiFromState();
      break;
    case CTRL_SUBTYPE.FLAGS:
      state.flags = evt.val; syncUiFromState();
      break;
    case CTRL_SUBTYPE.STINGER:
      if (evt.val) state.stingers |= (1 << evt.id);
      else state.stingers &= ~(1 << evt.id);
      break;
    case CTRL_SUBTYPE.MASTER_GAIN:
      state.masterGain = evt.val;
      break;
    case CTRL_SUBTYPE.GRAPHICS_ONLY:
      toggleGraphicsOnly();
      break;
    case CTRL_SUBTYPE.TAP_TEMPO:
      state.bpm = 40 + evt.val;
      break;
  }
}, (status) => {
  $('conn-status').textContent = status;
});

async function startMp4Recording() {
  try {
    let target = new BufferTarget();
    if (useStreamTarget && pendingStreamHandle) {
      target = new StreamTarget(await pendingStreamHandle.createWritable());
      pendingStreamHandle = null;
    }
    recVideo = new CanvasSource($('viz-canvas'), { codec: 'avc', bitrate: 12_000_000, fps: 60 });
    recAudio = new AudioSampleSource({ codec: 'aac', bitrate: 192_000, sampleRate: audio.ctx?.sampleRate || 48000, numberOfChannels: 2 });
    recOutput = new Output({ format: new Mp4OutputFormat({ fastStart: 'in-memory' }), target });
    recOutput.addVideoTrack(recVideo);
    recOutput.addAudioTrack(recAudio);
    await recOutput.start();
    recStartMs = performance.now();
    recFrameIdx = 0;
    audio.recStartSec = audio.ctx ? audio.ctx.currentTime : 0;
    audio.onAudioFrame = (l, r, tsUs) => recAudio?.addPlanarFloat32(l, r, tsUs);
    state.flags |= VIZ_FLAG.REC_ACTIVE;
    transport.sendRecState(2, autoRec.thresholdDb);
    updateRecBadge();
  } catch (err) {
    $('rec-status').textContent = `Rec Err: ${err.message}`;
    autoRec.disarm();
  }
}

async function stopMp4Recording(rearmed) {
  audio.onAudioFrame = null;
  state.flags &= ~VIZ_FLAG.REC_ACTIVE;
  transport.sendRecState(rearmed ? 1 : 0, autoRec.thresholdDb);
  const out = recOutput;
  recOutput = null; recVideo = null; recAudio = null;
  updateRecBadge();
  if (!out) return;
  try {
    await out.finalize();
    if (out.target instanceof BufferTarget && out.target.buffer) {
      const blob = new Blob([out.target.buffer], { type: 'video/mp4' });
      const ts = new Date().toISOString().replace(/[:.]/g, '-').slice(0, 19);
      const a = document.createElement('a');
      a.href = URL.createObjectURL(blob);
      a.download = `fm1-viz-${ts}.mp4`;
      a.click();
      setTimeout(() => URL.revokeObjectURL(a.href), 5000);
    }
  } catch (err) {
    $('rec-status').textContent = `Finalize Err: ${err.message}`;
  }
}

const autoRec = new AutoRecordMachine({
  thresholdDb: -45,
  silenceStopSec: 0,
  onStart: () => startMp4Recording(),
  onStop: (rearmed) => stopMp4Recording(rearmed),
  onStateChange: () => updateRecBadge(),
});

function updateRecBadge() {
  const el = $('rec-status');
  el.textContent = autoRec.state;
  el.dataset.state = autoRec.state;
}

function toggleGraphicsOnly() {
  graphicsOnly = !graphicsOnly;
  document.body.classList.toggle('graphics-only', graphicsOnly);
}

function bumpHudActivity() {
  document.body.classList.remove('hud-idle');
  clearTimeout(hudIdleTimer);
  hudIdleTimer = setTimeout(() => document.body.classList.add('hud-idle'), 4000);
}

function syncUiFromState() {
  $('scene-select').value = String(state.sceneId);
  $('palette-select').value = String(state.paletteId);
  for (let i = 0; i < 8; i++) {
    const sl = $(`k${i}`);
    if (sl) sl.value = String(state.params[i]);
  }
  $('btn-fx').classList.toggle('active', !!(state.flags & VIZ_FLAG.FX_TRAILS));
  $('btn-env').classList.toggle('active', !!(state.flags & VIZ_FLAG.BEAT_PUNCH));
  $('btn-lfo').classList.toggle('active', !!(state.flags & VIZ_FLAG.LFO_DRIFT));
  $('btn-freeze').classList.toggle('active', !!(state.flags & VIZ_FLAG.FREEZE));
  const sym = (state.flags & VIZ_FLAG.SYM_MASK) >> VIZ_FLAG.SYM_SHIFT;
  $('btn-sym').textContent = `SYM: ${sym === 0 ? 'OFF' : sym === 1 ? '2X' : '4X'}`;
}

function initUi() {
  SCENE_NAMES.forEach((n, i) => {
    const o = document.createElement('option');
    o.value = String(i); o.textContent = `${i + 1}. ${n}`;
    $('scene-select').appendChild(o);
  });
  engine.palettes.forEach((p, i) => {
    const o = document.createElement('option');
    o.value = String(i); o.textContent = p.name;
    $('palette-select').appendChild(o);
  });

  $('scene-select').onchange = (e) => { state.sceneId = +e.target.value; controlDirtyMask |= 1; };
  $('palette-select').onchange = (e) => { state.paletteId = +e.target.value; controlDirtyMask |= 1; };

  const knobsBox = $('knobs-grid');
  for (let i = 0; i < 8; i++) {
    const wrap = document.createElement('label');
    wrap.innerHTML = `<span>K${i + 1}</span><input id="k${i}" type="range" min="0" max="255" value="${state.params[i]}">`;
    wrap.querySelector('input').oninput = (e) => { state.params[i] = +e.target.value; controlDirtyMask |= 2; };
    knobsBox.appendChild(wrap);
  }

  $('btn-fx').onclick = () => { state.flags ^= VIZ_FLAG.FX_TRAILS; controlDirtyMask |= 4; syncUiFromState(); };
  $('btn-env').onclick = () => { state.flags ^= VIZ_FLAG.BEAT_PUNCH; controlDirtyMask |= 4; syncUiFromState(); };
  $('btn-lfo').onclick = () => { state.flags ^= VIZ_FLAG.LFO_DRIFT; controlDirtyMask |= 4; syncUiFromState(); };
  $('btn-freeze').onclick = () => { state.flags ^= VIZ_FLAG.FREEZE; controlDirtyMask |= 4; syncUiFromState(); };
  $('btn-sym').onclick = () => {
    const sym = (((state.flags & VIZ_FLAG.SYM_MASK) >> VIZ_FLAG.SYM_SHIFT) + 1) % 3;
    state.flags = (state.flags & ~VIZ_FLAG.SYM_MASK) | (sym << VIZ_FLAG.SYM_SHIFT);
    controlDirtyMask |= 4; syncUiFromState();
  };

  $('btn-audio-mic').onclick = () => audio.startMicOrUsb().catch((e) => alert(e.message));
  $('btn-audio-sys').onclick = () => audio.startSystemAudio().catch((e) => alert(e.message));
  $('btn-audio-synth').onclick = () => audio.startTestSynth();
  $('btn-connect-ws').onclick = () => transport.connectWebSocket();
  $('btn-connect-midi').onclick = () => transport.connectWebMidi();
  $('btn-graphics').onclick = () => toggleGraphicsOnly();

  // Auto-Record controls + interactive threshold adjustment on waveform monitor
  $('btn-arm').onclick = () => { autoRec.state === 'ARMED' ? autoRec.disarm() : autoRec.arm(); transport.sendRecState(recCode(autoRec.state), autoRec.thresholdDb); };
  $('btn-rec').onclick = () => autoRec.manualToggle();
  $('sel-silence').onchange = (e) => { autoRec.silenceStopSec = +e.target.value; };
  $('btn-stream-target').onclick = async () => {
    if (!window.showSaveFilePicker) { alert('StreamTarget requires desktop File System Access API'); return; }
    pendingStreamHandle = await window.showSaveFilePicker({ suggestedName: 'fm1-viz-set.mp4', types: [{ description: 'MP4 Video', accept: { 'video/mp4': ['.mp4'] } }] });
    useStreamTarget = true;
    $('btn-stream-target').classList.add('active');
  };

  const wf = $('wave-canvas');
  const setThrFromY = (ev) => {
    const rect = wf.getBoundingClientRect();
    const frac = 1 - Math.max(0, Math.min(1, (ev.clientY - rect.top) / rect.height));
    autoRec.thresholdDb = Math.round(frac * 96 - 96);
    $('thr-range').value = String(autoRec.thresholdDb);
  };
  wf.addEventListener('pointerdown', (ev) => {
    setThrFromY(ev);
    const mv = (e) => setThrFromY(e);
    window.addEventListener('pointermove', mv);
    window.addEventListener('pointerup', () => window.removeEventListener('pointermove', mv), { once: true });
  });
  $('thr-range').oninput = (e) => { autoRec.thresholdDb = +e.target.value; };
  $('chk-wave').onchange = (e) => wf.classList.toggle('hidden', !e.target.checked);

  // Custom GLSL Shader Editor modal
  $('glsl-code').value = DEFAULT_CUSTOM_GLSL;
  $('btn-shader-open').onclick = () => $('modal-shader').classList.toggle('hidden');
  $('btn-shader-apply').onclick = () => {
    const ok = engine.compileCustomShader($('glsl-code').value);
    $('shader-err').textContent = ok ? 'Compiled OK — Streaming 60x60 preview to FM-1 (B)' : engine.glError;
    if (ok) { state.sceneId = 5; controlDirtyMask |= 1; syncUiFromState(); }
  };

  // Preset & Palette Designer push (128B binary preset)
  $('btn-preset-open').onclick = () => $('modal-preset').classList.toggle('hidden');
  $('btn-preset-push').onclick = () => {
    const hex2rgb = (h) => [parseInt(h.slice(1,3),16), parseInt(h.slice(3,5),16), parseInt(h.slice(5,7),16)];
    const c0 = hex2rgb($('pal-c0').value), c1 = hex2rgb($('pal-c1').value), c2 = hex2rgb($('pal-c2').value);
    const pal16 = [];
    for (let i = 0; i < 16; i++) {
      const t = i / 15;
      const a = t < 0.5 ? c0 : c1, b = t < 0.5 ? c1 : c2, f = t < 0.5 ? t * 2 : (t - 0.5) * 2;
      pal16.push(packRgb565((a[0] + (b[0] - a[0]) * f) | 0, (a[1] + (b[1] - a[1]) * f) | 0, (a[2] + (b[2] - a[2]) * f) | 0));
    }
    const ok = transport.sendPreset({
      slotId: +$('preset-slot').value,
      sceneId: state.sceneId,
      paletteId: 0x80,
      params: state.params,
      flags: state.flags,
      customPal: pal16,
      name: $('preset-name').value || 'CUSTOM',
    });
    $('preset-status').textContent = ok ? 'Pushed 128B preset to FM-1 (B) flash!' : 'Connect WS or WebMIDI first';
  };

  // Wi-Fi STA Provisioning form
  $('btn-wifi-open').onclick = () => $('modal-wifi').classList.toggle('hidden');
  $('btn-wifi-save').onclick = async () => {
    const ssid = $('wifi-ssid').value.trim();
    const pass = $('wifi-pass').value;
    if (!ssid) return;
    try {
      const res = await fetch('/api/wifi', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ ssid, pass }) });
      $('wifi-status').textContent = res.ok ? 'Saved to flash — reboot/switch to STA' : 'Save failed';
    } catch {
      $('wifi-status').textContent = 'Device HTTP unreachable';
    }
  };

  // Built-in End-User Guide modal (? button, ? hotkey, or /docs -> /?docs=1)
  const toggleDocs = (forceOpen) => {
    const m = $('modal-docs');
    const open = typeof forceOpen === 'boolean' ? forceOpen : m.classList.contains('hidden');
    m.classList.toggle('hidden', !open);
    $('btn-docs-open').classList.toggle('active', open);
    if (open) {
      if (graphicsOnly) toggleGraphicsOnly();
      bumpHudActivity();
    }
  };
  $('btn-docs-open').onclick = () => toggleDocs();
  $('btn-docs-close').onclick = () => toggleDocs(false);
  $('docs-search').oninput = (e) => {
    const q = e.target.value.trim().toLowerCase();
    const sections = $('docs-content').querySelectorAll('section');
    sections.forEach((sec) => {
      sec.classList.toggle('hidden', !!q && !sec.textContent.toLowerCase().includes(q));
    });
  };
  if (!$('docs-content').innerHTML.trim() || $('docs-content').innerHTML.includes('BBS_USER_GUIDE_HTML')) {
    fetch('../docs/USER_GUIDE.md').then((r) => (r.ok ? r.text() : '')).then((md) => {
      if (md) $('docs-content').innerHTML = `<section><pre style="white-space:pre-wrap;font:inherit">${md.replace(/[<>&]/g, (c) => ({'<':'&lt;','>':'&gt;','&':'&amp;'}[c]))}</pre></section>`;
    }).catch(() => {});
  }
  if (new URLSearchParams(location.search).get('docs') === '1') {
    toggleDocs(true);
  }

  window.addEventListener('resize', () => engine.resize());
  window.addEventListener('pointermove', bumpHudActivity);
  window.addEventListener('keydown', (e) => {
    if (e.key === 'Escape') {
      toggleDocs(false);
      $('modal-shader').classList.add('hidden');
      $('modal-preset').classList.add('hidden');
      $('modal-wifi').classList.add('hidden');
      return;
    }
    if (e.target.tagName === 'TEXTAREA' || e.target.tagName === 'INPUT') return;
    if (e.key === 'g' || e.key === 'G') toggleGraphicsOnly();
    if (e.key === '?') toggleDocs();
    bumpHudActivity();
  });

  syncUiFromState();
  updateRecBadge();
  bumpHudActivity();
  transport.connectWebSocket();
}

function frameLoop(nowMs) {
  audio.analyze();
  state.bands.set(audio.bands);
  state.rms = audio.rms;
  state.beatPulse = audio.beatPulse;

  autoRec.tick(audio.rmsDb, nowMs);
  engine.render(state, nowMs * 0.001);

  if (autoRec.state === 'RECORDING' && recVideo) {
    const elapsedSec = (nowMs - recStartMs) / 1000;
    recVideo.add(elapsedSec, 1 / 60, (recFrameIdx % 60) === 0);
    recFrameIdx++;
  }

  audio.drawWaveformMonitor($('wave-canvas'), autoRec.thresholdDb);

  // Downstream 60Hz ~48B telemetry to FM-1 (B)
  transport.sendTelemetry(state, recCode(autoRec.state), audio.rmsDb, state.bpm, controlDirtyMask);
  controlDirtyMask = 0;

  // Stream downsampled 60x60 indexed preview (~15 fps) when browser-only custom shader is active
  if (state.sceneId === 5 && (nowMs - lastPreviewSentMs) >= 66) {
    lastPreviewSentMs = nowMs;
    transport.sendPreview(engine.captureIndexedPreview());
  }

  requestAnimationFrame(frameLoop);
}

initUi();
requestAnimationFrame(frameLoop);
