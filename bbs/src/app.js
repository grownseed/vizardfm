// BBS Main Controller: Dedicated Brand Header, Grouped Workspace Sections,
// Full FM-1 Hardware Control Deck (with keyboard shortcuts), Graphics-Only Mode,
// MP4 Auto-Record, Preset/Palette Designer, Custom Shader Editor, Wi-Fi Provisioning

import { CTRL_SUBTYPE, CTRL_MASK, VIZ_FLAG, packRgb565, encodeLookHash, decodeLookHash } from './protocol.js';
import {
  VizEngine, SCENE_NAMES, SCENE_PARAM_LABELS, STINGER_DEFS, DEFAULT_CUSTOM_GLSL,
} from './renderer.js';
import { formatLogoParam, randomizeLogoParams } from './scenes/logo.js';
import { HORIZON_FACTORY_PRESETS, formatHorizonParam, randomizeHorizonParams } from './scenes/horizon.js';
import { ZENITH_FACTORY_PRESETS, formatZenithParam, randomizeZenithParams } from './scenes/zenith.js';
import { TALKING_HEAD_FACTORY_PRESETS, formatTalkingHeadParam, randomizeTalkingHeadParams } from './scenes/talking_head.js';
const ALL_FACTORY_PRESETS = [...HORIZON_FACTORY_PRESETS, ...ZENITH_FACTORY_PRESETS, ...TALKING_HEAD_FACTORY_PRESETS];
import { AudioHub, Fm1Transport } from './io.js';
import {
  Output, Mp4OutputFormat, CanvasSource, AudioSampleSource,
  BufferTarget, StreamTarget, AutoRecordMachine,
} from './mediabunny.js';

const $ = (id) => document.getElementById(id);

const GLOBAL_PARAM_DEFS = [
  { key: 'brightness', label: 'Brightness', min: 10, max: 255, fmt: (v) => `${Math.round((v * 100) / 255)}%` },
  { key: 'syncDelayMs', label: 'Sync Delay', min: 0, max: 250, fmt: (v) => `${v} ms` },
  { key: 'fftSmoothing', label: 'FFT Smooth', min: 0, max: 245, fmt: (v) => `${Math.round((v * 100) / 245)}%` },
  { key: 'cycleBars', label: 'Cycle Bars', min: 1, max: 32, fmt: (v) => `${v} bars` },
];

const state = {
  bands: new Uint8Array(16),
  waveform: null,
  rms: 0,
  beatPulse: 0,
  sceneId: 0,
  paletteId: 0,
  params: [128, 128, 96, 160, 128, 128, 64, 128],
  flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH,
  stingers: 0,
  momentaryStingers: 0,
  latchedStingers: 0,
  remoteStingers: 0,
  masterGain: 128,
  bpm: 120,
  knobPage: 0,      // 0 = K1-K4, 1 = K5-K8 (SELECT encoder)
  sceneBank: 0,     // 0 = Bank 1, 1 = Bank 2 (OCT-/OCT+)
  autoRandMode: 0,  // 0=OFF, 1=PRESETS, 2=OPTIONS, 3=BOTH (synced with FM-1 SEQ)
  editLatch: false, // EDIT toggle
  shiftHeld: false, // Momentary Shift key for EDIT
  globals: {
    brightness: 220,
    syncDelayMs: 0,
    fftSmoothing: 140,
    cycleBars: 4,
  },
};

const engine = new VizEngine($('viz-canvas'));
const audio = new AudioHub();
let graphicsOnly = false;
let hudIdleTimer = null;
let toastTimer = null;
let recOutput = null;
let recVideo = null;
let recAudio = null;
let recMedia = null;
let recMediaChunks = [];
let recMediaMime = 'video/mp4';
let recMediaTarget = null;
let recStartMs = 0;
let recFrameIdx = 0;
let useStreamTarget = false;
let pendingStreamHandle = null;
let controlDirtyMask = 0;
let pendingReconnectSync = 0;
let lastPreviewSentMs = 0;
let lastMidiTelemMs = 0;
let lastTxStingers = 0;
let activeAudioMode = '';
let tapTimes = [];
let lastBeatMs = 0;
let beatCount = 0;
let autoRandTimerUnit = 'bars'; // 'bars' | 'sec'
let autoRandIntervalSec = 5;
let lastAutoRandMs = 0;
let setlistIdx = -1;
let stageWin = null;
let autoBpmEnabled = true;
const AUTO_RAND_LABELS = ['OFF', 'PRESETS', 'OPTIONS', 'P+O', 'COLORS', 'P+C', 'O+C', 'ALL'];
const AUTO_RAND_FULL_LABELS = ['Off', 'Presets', 'Options', 'Presets + Options', 'Colors', 'Presets + Colors', 'Options + Colors', 'All (Presets + Options + Colors)'];

function recCode(s) { return s === 'RECORDING' ? 2 : (s === 'ARMED' ? 1 : 0); }
function isEditActive() { return state.editLatch || state.shiftHeld; }

function showToast(msg, ms = 2000) {
  const el = $('toast');
  el.textContent = msg;
  el.classList.add('show');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => el.classList.remove('show'), ms);
}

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
      setStinger(evt.id, !!evt.val, 'remote');
      break;
    case CTRL_SUBTYPE.MASTER_GAIN:
      state.masterGain = evt.val; syncUiFromState();
      break;
    case CTRL_SUBTYPE.GRAPHICS_ONLY:
      toggleGraphicsOnly();
      break;
    case CTRL_SUBTYPE.TAP_TEMPO:
      autoBpmEnabled = false;
      state.bpm = 40 + evt.val; syncUiFromState();
      break;
    case CTRL_SUBTYPE.GLOBAL_PARAM:
      if (evt.id === 0) state.globals.brightness = evt.val;
      else if (evt.id === 1) state.globals.syncDelayMs = Math.round((evt.val * 250) / 255);
      else if (evt.id === 2) { state.globals.fftSmoothing = evt.val; applyFftSmoothing(); }
      else if (evt.id === 3) state.globals.cycleBars = Math.max(1, Math.round((evt.val * 32) / 255));
      else if (evt.id === 4) {
        state.autoRandMode = evt.val & 7;
        beatCount = 0;
        lastBeatMs = performance.now();
        lastAutoRandMs = lastBeatMs;
      }
      syncUiFromState();
      break;
  }
}, (status) => {
  const el = $('conn-status');
  el.textContent = status;
  el.classList.toggle('ok', status.includes('Connected') || status.startsWith('USB WebMIDI:') || status.startsWith('BLE-MIDI:'));
  const bleBtn = $('btn-connect-ble');
  if (bleBtn) bleBtn.classList.toggle('active', transport.mode === 'BLE');
  updateGloSummary();
}, null, (via) => {
  // Whenever FM-1 and BBS (re)establish a link, negotiate master state based on who is processing audio
  pendingReconnectSync = 4;
  if (activeAudioMode) {
    controlDirtyMask |= CTRL_MASK.SCENE_PAL | CTRL_MASK.PARAMS | CTRL_MASK.FLAGS;
    showToast(`FM-1 linked (${via}) — syncing BBS state -> FM-1`, 1800);
  }
});
let fm1Audio = null, fm1AudioMs = 0;
transport.onTelemetry = (t) => { fm1Audio = t; fm1AudioMs = performance.now(); };
window.vizardTransport = transport;

function applyFftSmoothing() {
  if (audio.fftAnalyser) {
    audio.fftAnalyser.smoothingTimeConstant = Math.min(0.95, state.globals.fftSmoothing / 255);
  }
}

function updateGloSummary() {
  const el = $('glo-summary');
  if (!el) return;
  const br = Math.round((state.globals.brightness * 100) / 255);
  el.textContent = `Link: ${$('conn-status').textContent} | Sync: ${state.globals.syncDelayMs} ms | Bright: ${br}% | Cycle: ${state.globals.cycleBars} bars`;
}

function downloadRecBlob(blob, ext) {
  const ts = new Date().toISOString().replace(/[:.]/g, '-').slice(0, 19);
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = `vizardfm-${ts}.${ext}`;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}

async function startMp4Recording() {
  try {
    let streamTarget = null;
    if (useStreamTarget && pendingStreamHandle) {
      streamTarget = new StreamTarget(await pendingStreamHandle.createWritable());
      pendingStreamHandle = null;
    }
    const canvas = $('viz-canvas');
    let startedWebCodecs = false;
    if (typeof VideoEncoder !== 'undefined') {
      try {
        recVideo = new CanvasSource(canvas, { codec: 'avc', bitrate: 12_000_000, fps: 60 });
        recAudio = new AudioSampleSource({ codec: 'aac', bitrate: 192_000, sampleRate: audio.ctx?.sampleRate || 48000, numberOfChannels: 2 });
        recOutput = new Output({ format: new Mp4OutputFormat({ fastStart: 'in-memory' }), target: streamTarget || new BufferTarget() });
        recOutput.addVideoTrack(recVideo);
        recOutput.addAudioTrack(recAudio);
        await recOutput.start();
        recStartMs = performance.now();
        recFrameIdx = 0;
        audio.recStartSec = audio.ctx ? audio.ctx.currentTime : 0;
        audio.onAudioFrame = (l, r, tsUs) => recAudio?.addPlanarFloat32(l, r, tsUs);
        startedWebCodecs = true;
      } catch (wcErr) {
        console.warn('[Rec] WebCodecs unavailable, falling back to MediaRecorder:', wcErr.message);
        recOutput = null; recVideo = null; recAudio = null;
      }
    }
    if (!startedWebCodecs) {
      if (typeof MediaRecorder === 'undefined' || !canvas.captureStream) {
        throw new Error('Browser supports neither WebCodecs nor MediaRecorder');
      }
      const tracks = [...canvas.captureStream(60).getVideoTracks()];
      if (audio.recDest?.stream) tracks.push(...audio.recDest.stream.getAudioTracks());
      const mime = [
        'video/mp4;codecs=avc1,mp4a.40.2', 'video/mp4',
        'video/webm;codecs=vp9,opus', 'video/webm;codecs=vp8,opus', 'video/webm',
      ].find((m) => MediaRecorder.isTypeSupported(m)) || '';
      recMediaChunks = [];
      recMediaMime = mime || 'video/webm';
      recMediaTarget = streamTarget;
      recMedia = new MediaRecorder(new MediaStream(tracks), mime ? { mimeType: mime, videoBitsPerSecond: 12_000_000 } : undefined);
      recMedia.ondataavailable = (ev) => { if (ev.data && ev.data.size > 0) recMediaChunks.push(ev.data); };
      recMedia.start(500);
    }
    state.flags |= VIZ_FLAG.REC_ACTIVE;
    transport.sendRecState(2, autoRec.thresholdDb);
    updateRecBadge();
    syncUiFromState();
  } catch (err) {
    autoRec.disarm();
    $('rec-status').textContent = `Rec Err: ${err.message}`;
    showToast(`Recording error: ${err.message}`, 3500);
  }
}

async function stopMp4Recording(rearmed) {
  audio.onAudioFrame = null;
  state.flags &= ~VIZ_FLAG.REC_ACTIVE;
  transport.sendRecState(rearmed ? 1 : 0, autoRec.thresholdDb);
  const out = recOutput;
  const mr = recMedia;
  const mrTarget = recMediaTarget;
  recOutput = null; recVideo = null; recAudio = null;
  recMedia = null; recMediaTarget = null;
  updateRecBadge();
  syncUiFromState();
  if (mr) {
    try {
      await new Promise((resolve) => {
        mr.onstop = resolve;
        if (mr.state !== 'inactive') mr.stop(); else resolve();
      });
      const blob = new Blob(recMediaChunks, { type: recMediaMime });
      recMediaChunks = [];
      if (blob.size === 0) throw new Error('No video data recorded');
      if (mrTarget) await mrTarget.write(new Uint8Array(await blob.arrayBuffer()));
      else downloadRecBlob(blob, recMediaMime.includes('mp4') ? 'mp4' : 'webm');
    } catch (err) {
      $('rec-status').textContent = `Finalize Err: ${err.message}`;
      showToast(`Recording save failed: ${err.message}`, 3500);
    }
    return;
  }
  if (!out) return;
  try {
    await out.finalize();
    if (out.target instanceof BufferTarget && out.target.buffer) {
      downloadRecBlob(new Blob([out.target.buffer], { type: 'video/mp4' }), 'mp4');
    }
  } catch (err) {
    $('rec-status').textContent = `Finalize Err: ${err.message}`;
    showToast(`Recording finalize failed: ${err.message}`, 3500);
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
  $('btn-arm').classList.toggle('active', autoRec.state === 'ARMED');
  $('btn-rec').classList.toggle('rec-live', autoRec.state === 'RECORDING');
}

function toggleGraphicsOnly(force) {
  const next = typeof force === 'boolean' ? force : !graphicsOnly;
  if (next === graphicsOnly) return;
  graphicsOnly = next;
  document.body.classList.toggle('graphics-only', graphicsOnly);
  $('btn-home').classList.toggle('active', graphicsOnly);
  $('btn-graphics').classList.toggle('active', graphicsOnly);
  if (graphicsOnly) {
    showToast('Graphics-Only Mode — press O, Esc, or double-click canvas to restore UI', 2800);
  } else {
    bumpHudActivity();
  }
}

const HUD_PANEL_SEL = '#topbar, .card, #fm1-deck, .modal:not(.hidden), .modal-docs:not(.hidden)';
let hudHovered = false;

function isHudHeldOpen() {
  if (hudHovered) return true;
  if (document.querySelector('#topbar:hover, .card:hover, #fm1-deck:hover, .modal:not(.hidden):hover, .modal-docs:not(.hidden):hover')) {
    return true;
  }
  const ae = document.activeElement;
  return !!(ae && (ae.tagName === 'INPUT' || ae.tagName === 'SELECT' || ae.tagName === 'TEXTAREA') && ae.closest(HUD_PANEL_SEL));
}

function bumpHudActivity() {
  document.body.classList.remove('hud-idle');
  clearTimeout(hudIdleTimer);
  if (isHudHeldOpen()) return;
  hudIdleTimer = setTimeout(() => {
    if (!isHudHeldOpen()) document.body.classList.add('hud-idle');
  }, 5000);
}

function setScene(idx) {
  const n = SCENE_NAMES.length;
  state.sceneId = ((idx % n) + n) % n;
  controlDirtyMask |= 1;
  syncUiFromState();
}

function setPalette(idx) {
  const n = engine.palettes.length;
  state.paletteId = ((idx % n) + n) % n;
  controlDirtyMask |= 1;
  syncUiFromState();
}

function syncStingerBtn(idx) {
  const mask = 1 << idx;
  const active = !!(state.stingers & mask);
  const latched = !!(state.latchedStingers & mask);
  const btn = $(`stinger-${idx}`);
  if (btn) {
    btn.classList.toggle('active', active);
    btn.classList.toggle('amber', latched);
  }
}

function setStinger(idx, on, mode = 'momentary') {
  if (idx < 0 || idx >= STINGER_DEFS.length) return;
  const bit = 1 << idx;
  if (mode === 'remote') {
    if (on) state.remoteStingers |= bit;
    else state.remoteStingers &= ~bit;
  } else {
    if (on) state.momentaryStingers |= bit;
    else state.momentaryStingers &= ~bit;
  }
  state.stingers = state.momentaryStingers | state.latchedStingers | state.remoteStingers;
  syncStingerBtn(idx);
}

function toggleStingerLatch(idx) {
  if (idx < 0 || idx >= STINGER_DEFS.length) return;
  const bit = 1 << idx;
  state.latchedStingers ^= bit;
  state.stingers = state.momentaryStingers | state.latchedStingers | state.remoteStingers;
  syncStingerBtn(idx);
  const on = !!(state.latchedStingers & bit);
  showToast(`FX Latch: ${STINGER_DEFS[idx].name} ${on ? 'ON' : 'OFF'}`, 1300);
}

function clearLatchedStingers() {
  state.latchedStingers = 0;
  state.stingers = state.momentaryStingers | state.remoteStingers;
  for (let i = 0; i < STINGER_DEFS.length; i++) syncStingerBtn(i);
  showToast('FX Latch: Cleared all', 1300);
}

function stepBank2Setlist(quiet = false) {
  if (!ALL_FACTORY_PRESETS.length) return;
  setlistIdx = (setlistIdx + 1) % ALL_FACTORY_PRESETS.length;
  const fp = ALL_FACTORY_PRESETS[setlistIdx];
  loadFactoryPreset(fp, true);
  if (!quiet) showToast(`Setlist ${setlistIdx + 1}/${ALL_FACTORY_PRESETS.length}: ${fp.name}`, 1500);
}

function toggleStageWindow() {
  const btn = $('btn-stage-pop');
  if (stageWin && !stageWin.closed) {
    stageWin.close();
    stageWin = null;
    btn?.classList.remove('active');
    return;
  }
  const canvas = $('viz-canvas');
  if (!canvas?.captureStream) {
    showToast('Stage Window requires Canvas captureStream support', 2400);
    return;
  }
  const win = window.open('', 'vizardfm_stage', 'width=1280,height=720,menubar=no,toolbar=no,location=no,status=no');
  if (!win) {
    showToast('Pop-up blocked — allow pop-ups to open Stage Window', 2600);
    return;
  }
  stageWin = win;
  const doc = win.document;
  doc.open();
  doc.write('<!doctype html><title>VizardFM Stage Output</title><style>html,body{margin:0;height:100%;background:#000;overflow:hidden}video{width:100vw;height:100vh;object-fit:contain;display:block;background:#000}</style><video autoplay muted playsinline></video>');
  doc.close();
  const vid = doc.querySelector('video');
  vid.srcObject = canvas.captureStream(60);
  vid.play?.().catch(() => {});
  doc.addEventListener('dblclick', () => {
    if (doc.fullscreenElement) doc.exitFullscreen?.();
    else vid.requestFullscreen?.();
  });
  win.addEventListener('beforeunload', () => {
    if (stageWin === win) stageWin = null;
    btn?.classList.remove('active');
  });
  btn?.classList.add('active');
  showToast('Stage Window open — drag to projector & double-click for Fullscreen', 2600);
}

function handleTapTempo() {
  const now = performance.now();
  if (tapTimes.length && (now - tapTimes[tapTimes.length - 1]) > 2000) tapTimes = [];
  tapTimes.push(now);
  if (tapTimes.length > 4) tapTimes.shift();
  if (tapTimes.length >= 2) {
    const avg = (tapTimes[tapTimes.length - 1] - tapTimes[0]) / (tapTimes.length - 1);
    if (avg >= 250 && avg <= 1500) {
      autoBpmEnabled = false;
      state.bpm = Math.max(40, Math.min(240, Math.round(60000 / avg)));
      lastBeatMs = now;
      showToast(`Tap Tempo: ${state.bpm} BPM (Manual — click BPM badge for Auto)`, 1600);
      syncUiFromState();
    }
  } else {
    showToast('Tap REC/TAP again to set BPM...', 1000);
  }
}

function buildPresetPayload() {
  const hex2rgb = (h) => [parseInt(h.slice(1, 3), 16), parseInt(h.slice(3, 5), 16), parseInt(h.slice(5, 7), 16)];
  const c0 = hex2rgb($('pal-c0').value), c1 = hex2rgb($('pal-c1').value), c2 = hex2rgb($('pal-c2').value);
  const pal16 = [];
  for (let i = 0; i < 16; i++) {
    const t = i / 15;
    const a = t < 0.5 ? c0 : c1, b = t < 0.5 ? c1 : c2, f = t < 0.5 ? t * 2 : (t - 0.5) * 2;
    pal16.push(packRgb565((a[0] + (b[0] - a[0]) * f) | 0, (a[1] + (b[1] - a[1]) * f) | 0, (a[2] + (b[2] - a[2]) * f) | 0));
  }
  return {
    slotId: +$('preset-slot').value,
    sceneId: state.sceneId,
    paletteId: 0x80,
    params: state.params,
    flags: state.flags,
    customPal: pal16,
    name: $('preset-name').value || SCENE_NAMES[state.sceneId] || 'CUSTOM',
  };
}

function formatKnobVal(pidx, val) {
  if (state.sceneId === 0) return formatLogoParam(pidx, val);
  if (state.sceneId === 6) return formatHorizonParam(pidx, val);
  if (state.sceneId === 7) return formatZenithParam(pidx, val);
  if (state.sceneId === 8) return formatTalkingHeadParam(pidx, val);
  if (state.sceneId === 1 && pidx === 0) return `${3 + (val >> 5)} shapes`;
  if (state.sceneId === 2 && (pidx === 0 || pidx === 1)) return `${1 + (val >> 5)}x`;
  if (state.sceneId === 2 && pidx === 7) return val >= 128 ? 'ON' : 'OFF';
  if (state.sceneId === 3 && pidx === 2) return `${3 + (val >> 5)} rings`;
  if (state.sceneId === 4 && pidx === 1) return `${8 + (val >> 3)} lines`;
  if (state.sceneId === 4 && pidx === 2) return `${2 + (val >> 5)} lvl`;
  if (state.sceneId === 5 && pidx === 0) return `${1 + (val >> 5)}:1`;
  return `${Math.round((val * 100) / 255)}%`;
}

function loadFactoryPreset(preset, quiet = false) {
  const preserve = state.flags & (VIZ_FLAG.SEQ_AUTO | VIZ_FLAG.REC_ACTIVE);
  state.sceneId = preset.sceneId;
  state.paletteId = preset.paletteId;
  state.params = [...preset.params];
  state.flags = (preset.flags & ~(VIZ_FLAG.SEQ_AUTO | VIZ_FLAG.REC_ACTIVE)) | preserve;
  controlDirtyMask |= 7;
  $('preset-name').value = preset.name.toUpperCase();
  $('preset-slot').value = String(preset.slot);
  if (!quiet) showToast(`Preset: ${preset.name}`, 1500);
  syncUiFromState();
}

function randomizeCurrentOptions(quiet = false) {
  if (state.sceneId === 0) {
    state.params = randomizeLogoParams(state.params);
    controlDirtyMask |= 2;
    if (!quiet) showToast(`Vizard Hat: ${formatLogoParam(0, state.params[0])} / ${formatLogoParam(1, state.params[1])}`, 1400);
  } else if (state.sceneId === 6) {
    state.params = randomizeHorizonParams(state.params);
    controlDirtyMask |= 2;
    if (!quiet) showToast(`Horizon: ${formatHorizonParam(0, state.params[0])} / ${formatHorizonParam(2, state.params[2])}`, 1400);
  } else if (state.sceneId === 7) {
    state.params = randomizeZenithParams(state.params);
    controlDirtyMask |= 2;
    if (!quiet) showToast(`Zenith: ${formatZenithParam(0, state.params[0])} / ${formatZenithParam(3, state.params[3])}`, 1400);
  } else if (state.sceneId === 8) {
    state.params = randomizeTalkingHeadParams(state.params);
    controlDirtyMask |= 2;
    if (!quiet) showToast(`Talking Head: ${formatTalkingHeadParam(0, state.params[0])} / ${formatTalkingHeadParam(1, state.params[1])}`, 1400);
  } else {
    const n = 3 + Math.floor(Math.random() * 4);
    for (let i = 0; i < n; i++) {
      const k = Math.floor(Math.random() * 8);
      state.params[k] = Math.floor(Math.random() * 256);
    }
    controlDirtyMask |= 2;
    if (!quiet) showToast(`Randomized ${SCENE_NAMES[state.sceneId]} options`, 1400);
  }
  syncUiFromState();
}

function randomizeColors(quiet = false) {
  const n = engine.palettes.length;
  if (n <= 1) return;
  let next = Math.floor(Math.random() * n);
  if (next === state.paletteId) next = (next + 1) % n;
  state.paletteId = next;
  controlDirtyMask |= 1;
  if (!quiet) showToast(`Colors: ${engine.palettes[state.paletteId].name}`, 1300);
  syncUiFromState();
}

function randomizePresetOrScene(quiet = false) {
  // Strictly switch ONLY the active scene/preset (never mutate knobs or palette here)
  const builtin = 9; // Scenes 0..8
  let next = Math.floor(Math.random() * builtin);
  if (next === state.sceneId) next = (next + 1) % builtin;
  state.sceneId = next;
  controlDirtyMask |= 1;
  if (!quiet) showToast(`Scene: ${SCENE_NAMES[state.sceneId]}`, 1300);
  syncUiFromState();
}

function renderKnobsDeck() {
  const edit = isEditActive();
  const labels = SCENE_PARAM_LABELS[state.sceneId % SCENE_PARAM_LABELS.length];
  for (let k = 0; k < 4; k++) {
    const cell = $(`knob-cell-${k}`);
    const lbl = $(`knob-lbl-${k}`);
    const valEl = $(`knob-val-${k}`);
    const sl = $(`knob-sl-${k}`);
    if (!cell) continue;
    cell.classList.toggle('global-mode', edit);
    if (edit) {
      const def = GLOBAL_PARAM_DEFS[k];
      const cur = state.globals[def.key];
      lbl.textContent = `K${k + 1} · ${def.label}`;
      sl.min = String(def.min);
      sl.max = String(def.max);
      sl.value = String(cur);
      valEl.textContent = def.fmt(cur);
    } else {
      const pidx = state.knobPage * 4 + k;
      const cur = state.params[pidx];
      lbl.textContent = `K${pidx + 1} · ${labels[pidx]}`;
      sl.min = '0';
      sl.max = '255';
      sl.value = String(cur);
      valEl.textContent = formatKnobVal(pidx, cur);
    }
  }
}

function syncUiFromState() {
  $('scene-select').value = String(state.sceneId);
  $('palette-select').value = String(state.paletteId);
  $('master-gain').value = String(state.masterGain);
  $('master-val').textContent = `${Math.round((state.masterGain * 200) / 255)}%`;

  const edit = isEditActive();
  $('deck-mode-pill').textContent = edit ? 'EDIT: GLOBAL' : `PAGE ${state.knobPage + 1}/2`;
  $('deck-mode-pill').classList.toggle('ok', edit);
  $('btn-select-page').innerHTML = `SELECT: P${state.knobPage + 1} <kbd>P</kbd>`;
  $('btn-select-page').classList.toggle('active', state.knobPage === 1);
  const bpmEl = $('bpm-pill');
  bpmEl.textContent = `${state.bpm} BPM · ${autoBpmEnabled ? (audio.bpmLocked ? 'AUTO*' : 'AUTO') : 'MAN'}`;
  bpmEl.classList.toggle('ok', autoBpmEnabled && audio.bpmLocked);
  $('bank-pill').textContent = (state.sceneBank === 1 && (state.flags & VIZ_FLAG.SEQ_AUTO)) ? 'BANK 2 · SETLIST' : `BANK ${state.sceneBank + 1}`;

  renderKnobsDeck();

  $('btn-fx').classList.toggle('active', !!(state.flags & VIZ_FLAG.FX_TRAILS));
  $('btn-env').classList.toggle('active', !!(state.flags & VIZ_FLAG.BEAT_PUNCH));
  $('btn-lfo').classList.toggle('active', !!(state.flags & VIZ_FLAG.LFO_DRIFT));

  const sym = (state.flags & VIZ_FLAG.SYM_MASK) >> VIZ_FLAG.SYM_SHIFT;
  const arpBtn = $('btn-arp');
  arpBtn.innerHTML = `<span class="led"></span>ARP: ${sym === 0 ? 'OFF' : sym === 1 ? '2X' : '4X'} <kbd>V</kbd>`;
  arpBtn.classList.toggle('active', sym > 0);
  arpBtn.classList.toggle('amber', sym === 1);
  arpBtn.classList.toggle('green', sym === 2);

  const seqOn = !!(state.flags & VIZ_FLAG.SEQ_AUTO);
  const autoMode = seqOn ? (state.autoRandMode || 1) : 0;
  const seqBtn = $('btn-seq');
  seqBtn.innerHTML = `<span class="led"></span>SEQ: ${AUTO_RAND_LABELS[autoMode]} <kbd>B</kbd>`;
  seqBtn.classList.toggle('active', autoMode > 0);
  seqBtn.classList.toggle('green', autoMode === 1);
  seqBtn.classList.toggle('amber', autoMode === 2 || autoMode === 4);
  const selMode = $('sel-rand-mode');
  if (selMode) selMode.value = String(autoMode);
  const selInt = $('sel-rand-interval');
  if (selInt && autoRandTimerUnit === 'bars') {
    const k = `bars:${state.globals.cycleBars}`;
    if ([...selInt.options].some((o) => o.value === k)) selInt.value = k;
  }

  const frozen = !!(state.flags & VIZ_FLAG.FREEZE);
  $('btn-play').classList.toggle('active', frozen);
  $('btn-play').classList.toggle('amber', frozen);

  $('btn-tap').classList.toggle('rec-live', !!(state.flags & VIZ_FLAG.REC_ACTIVE));
  $('btn-edit').classList.toggle('active', edit);
  $('btn-glo').classList.toggle('active', !$('modal-wifi').classList.contains('hidden'));
  $('btn-oct-minus').classList.toggle('active', state.sceneBank === 0);
  $('btn-oct-plus').classList.toggle('active', state.sceneBank === 1);

  for (let i = 0; i < SCENE_NAMES.length; i++) {
    const sk = $(`scene-key-${i}`);
    if (!sk) continue;
    const keyLbl = i === 9 ? '0' : String(i + 1);
    if (state.sceneBank === 1 && i < ALL_FACTORY_PRESETS.length) {
      const fp = ALL_FACTORY_PRESETS[i];
      sk.innerHTML = `${i + 1} ${fp.name.split(' ')[0]} <kbd>${keyLbl}</kbd>`;
      sk.title = `Bank 2 Preset ${i + 1}: ${fp.name} [${keyLbl}]`;
      sk.classList.toggle('active', state.sceneId === fp.sceneId && state.params[0] === fp.params[0] && state.params[2] === fp.params[2] && state.params[3] === fp.params[3]);
    } else {
      sk.innerHTML = `${i + 1} ${SCENE_NAMES[i].split(' ')[0]} <kbd>${keyLbl}</kbd>`;
      sk.title = `Scene ${i + 1}: ${SCENE_NAMES[i]} [${keyLbl}]`;
      sk.classList.toggle('active', state.sceneId === i);
    }
  }
  updateGloSummary();
}

function syncMonitorUi() {
  const btn = $('btn-audio-monitor');
  if (!btn) return;
  btn.textContent = `Monitor: ${audio.monitorEnabled ? 'ON' : 'OFF'}`;
  btn.classList.toggle('active', audio.monitorEnabled);
}

function setAudioSourceUi(mode, label) {
  activeAudioMode = mode;
  $('btn-audio-synth').classList.toggle('active', mode === 'synth');
  $('btn-audio-mic').classList.toggle('active', mode === 'mic');
  $('btn-audio-sys').classList.toggle('active', mode === 'sys');
  const st = $('audio-status');
  st.textContent = label;
  st.classList.toggle('ok', !!mode);
  syncMonitorUi();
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

  // Build 4 physical FM-1 knobs (KNOB 1-4)
  const knobsBox = $('knobs-grid');
  for (let k = 0; k < 4; k++) {
    const cell = document.createElement('div');
    cell.className = 'knob-cell';
    cell.id = `knob-cell-${k}`;
    cell.innerHTML = `<div class="knob-hdr"><b id="knob-lbl-${k}">K${k + 1}</b><span id="knob-val-${k}">128</span></div>` +
      `<input id="knob-sl-${k}" type="range" min="0" max="255" value="128">`;
    const sl = cell.querySelector('input');
    sl.oninput = (e) => {
      const v = +e.target.value;
      if (isEditActive()) {
        const def = GLOBAL_PARAM_DEFS[k];
        state.globals[def.key] = v;
        if (def.key === 'fftSmoothing') applyFftSmoothing();
        $(`knob-val-${k}`).textContent = def.fmt(v);
        updateGloSummary();
      } else {
        const pidx = state.knobPage * 4 + k;
        state.params[pidx] = v;
        controlDirtyMask |= 2;
        $(`knob-val-${k}`).textContent = formatKnobVal(pidx, v);
      }
    };
    cell.addEventListener('wheel', (e) => {
      if (isEditActive()) return;
      e.preventDefault();
      const pidx = state.knobPage * 4 + k;
      const step = e.deltaY < 0 ? 1 : -1;
      const disc = state.sceneId === 0 ? (pidx < 4 ? 8 : 0) : (pidx < 5 ? (state.sceneId === 6 ? (pidx < 2 ? 10 : 9) : (state.sceneId === 7 || state.sceneId === 8 ? 9 : 0)) : 0);
      if (disc > 0) {
        const cur = (state.params[pidx] * disc) >> 8;
        const next = ((cur + step) % disc + disc) % disc;
        state.params[pidx] = Math.min(255, Math.floor((next * 256 + 128) / disc));
      } else {
        state.params[pidx] = (state.params[pidx] + step * 6 + 256) & 255;
      }
      sl.value = String(state.params[pidx]);
      $(`knob-val-${k}`).textContent = formatKnobVal(pidx, state.params[pidx]);
      controlDirtyMask |= 2;
    }, { passive: false });
    knobsBox.appendChild(cell);
  }

  // Lower keys: Bank 1 = scene hot-select (1..9, 0); Bank 2 = factory presets
  const sceneKeysRow = $('scene-keys-row');
  SCENE_NAMES.forEach((name, i) => {
    const b = document.createElement('button');
    const keyLbl = i === 9 ? '0' : String(i + 1);
    b.id = `scene-key-${i}`;
    b.className = 'key-btn';
    b.title = `Scene ${i + 1}: ${name} [${keyLbl}]`;
    b.innerHTML = `${i + 1} ${name.split(' ')[0]} <kbd>${keyLbl}</kbd>`;
    b.onclick = () => {
      if (state.sceneBank === 1 && i < ALL_FACTORY_PRESETS.length) {
        setlistIdx = i;
        loadFactoryPreset(ALL_FACTORY_PRESETS[i]);
      } else {
        setScene(i);
      }
    };
    sceneKeysRow.appendChild(b);
  });

  // Horizon World & Zenith World Factory Presets quick buttons inside Preset Designer modal
  const fpRow = $('factory-presets-row');
  if (fpRow) {
    ALL_FACTORY_PRESETS.forEach((fp) => {
      const b = document.createElement('button');
      b.className = 'step-btn';
      b.textContent = `${fp.slot + 1}. ${fp.name}`;
      b.onclick = () => loadFactoryPreset(fp);
      fpRow.appendChild(b);
    });
  }

  // Upper 15 keys: momentary VJ stingers (pointerdown/up + keyboard hold)
  const stingerRow = $('stinger-keys-row');
  const stingerKeyMap = new Map();
  STINGER_DEFS.forEach((st, idx) => {
    stingerKeyMap.set(st.key.toLowerCase(), idx);
    const b = document.createElement('button');
    b.id = `stinger-${idx}`;
    b.className = 'key-btn stinger';
    b.title = `${st.note} — ${st.name} (hold [${st.key}], Shift/EDIT+${st.key} to latch)`;
    b.innerHTML = `${st.name} <kbd>${st.key}</kbd>`;
    b.addEventListener('pointerdown', (e) => {
      e.preventDefault();
      if (isEditActive()) { toggleStingerLatch(idx); return; }
      b.setPointerCapture?.(e.pointerId);
      setStinger(idx, true);
    });
    const release = () => setStinger(idx, false);
    b.addEventListener('pointerup', release);
    b.addEventListener('pointercancel', release);
    b.addEventListener('lostpointercapture', release);
    stingerRow.appendChild(b);
  });

  // Encoders & Master pot
  $('scene-select').onchange = (e) => setScene(+e.target.value);
  $('btn-scene-prev').onclick = () => setScene(state.sceneId - 1);
  $('btn-scene-next').onclick = () => setScene(state.sceneId + 1);
  $('palette-select').onchange = (e) => setPalette(+e.target.value);
  $('btn-pal-prev').onclick = () => setPalette(state.paletteId - 1);
  $('btn-pal-next').onclick = () => setPalette(state.paletteId + 1);
  $('btn-select-page').onclick = () => { state.knobPage ^= 1; syncUiFromState(); };
  $('master-gain').oninput = (e) => { state.masterGain = +e.target.value; controlDirtyMask |= CTRL_MASK.FLAGS; syncUiFromState(); };

  // All 13 FM-1 Function Buttons
  $('btn-fx').onclick = () => { state.flags ^= VIZ_FLAG.FX_TRAILS; controlDirtyMask |= 4; syncUiFromState(); };
  $('btn-env').onclick = () => { state.flags ^= VIZ_FLAG.BEAT_PUNCH; controlDirtyMask |= 4; syncUiFromState(); };
  $('btn-lfo').onclick = () => { state.flags ^= VIZ_FLAG.LFO_DRIFT; controlDirtyMask |= 4; syncUiFromState(); };
  $('btn-arp').onclick = () => {
    const sym = (((state.flags & VIZ_FLAG.SYM_MASK) >> VIZ_FLAG.SYM_SHIFT) + 1) % 3;
    state.flags = (state.flags & ~VIZ_FLAG.SYM_MASK) | (sym << VIZ_FLAG.SYM_SHIFT);
    controlDirtyMask |= 4; syncUiFromState();
  };
  const setAutoRandMode = (mode) => {
    state.autoRandMode = mode & 7;
    if (state.autoRandMode === 0) state.flags &= ~VIZ_FLAG.SEQ_AUTO;
    else state.flags |= VIZ_FLAG.SEQ_AUTO;
    beatCount = 0;
    lastBeatMs = performance.now();
    lastAutoRandMs = lastBeatMs;
    controlDirtyMask |= CTRL_MASK.FLAGS;
    const when = autoRandTimerUnit === 'sec' ? `${autoRandIntervalSec}s` : `${state.globals.cycleBars} bars`;
    showToast(`Auto-Randomize: ${AUTO_RAND_FULL_LABELS[state.autoRandMode]}${state.autoRandMode ? ` (every ${when})` : ''}`, 1500);
    syncUiFromState();
  };
  $('btn-seq').onclick = () => {
    if (isEditActive()) { randomizeCurrentOptions(); return; }
    setAutoRandMode((state.autoRandMode + 1) % 8);
  };
  $('btn-play').onclick = () => {
    if (isEditActive()) { randomizePresetOrScene(); return; }
    state.flags ^= VIZ_FLAG.FREEZE; controlDirtyMask |= 4; syncUiFromState();
  };
  $('sel-rand-mode').onchange = (e) => { setAutoRandMode(+e.target.value); e.target.blur(); };
  $('sel-rand-interval').onchange = (e) => {
    const [unit, raw] = e.target.value.split(':');
    const n = Math.max(1, Number(raw) || 4);
    autoRandTimerUnit = unit === 'sec' ? 'sec' : 'bars';
    if (autoRandTimerUnit === 'sec') {
      autoRandIntervalSec = n;
    } else {
      state.globals.cycleBars = n;
      controlDirtyMask |= CTRL_MASK.FLAGS;
    }
    beatCount = 0;
    lastBeatMs = performance.now();
    lastAutoRandMs = lastBeatMs;
    showToast(`Auto-Randomize Timer: every ${autoRandTimerUnit === 'sec' ? `${n}s` : `${n} bars`}`, 1400);
    syncUiFromState();
    e.target.blur();
  };
  $('btn-tap').onclick = () => {
    if (isEditActive()) { randomizeColors(); return; }
    handleTapTempo();
  };
  $('bpm-pill').onclick = () => {
    autoBpmEnabled = !autoBpmEnabled;
    showToast(`Auto-BPM: ${autoBpmEnabled ? 'ON (listening to audio)' : 'OFF (Manual Tap Tempo)'}`, 1400);
    syncUiFromState();
  };
  $('btn-edit').onclick = () => { state.editLatch = !state.editLatch; syncUiFromState(); };
  $('btn-save').onclick = () => {
    const ok = transport.sendPreset(buildPresetPayload());
    showToast(ok ? `Saved Preset Slot ${+$('preset-slot').value + 1} to FM-1 Flash` : 'Preset ready — connect WS/WebMIDI or open Preset Designer', 2000);
    if (!ok) $('modal-preset').classList.remove('hidden');
  };
  $('btn-home').onclick = () => {
    if (isEditActive()) clearLatchedStingers();
    else toggleGraphicsOnly();
  };
  const refreshWifiModal = async () => {
    const infoEl = $('wifi-saved-info');
    if (transport.mode === 'BLE' || transport.mode === 'WEBMIDI') {
      if (infoEl) infoEl.textContent = `Connected via ${transport.mode} — enter 2.4 GHz Wi-Fi credentials below to save to FM-1`;
      return;
    }
    if (infoEl) infoEl.textContent = 'Reading FM-1 Wi-Fi status...';
    try {
      const res = await fetch('/api/status', { cache: 'no-store' });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const st = await res.json();
      const modeName = st.mode === 1 ? 'Wi-Fi STA' : (st.mode === 2 ? 'SoftAP' : 'USB Host');
      const saved = st.saved_ssid ? `"${st.saved_ssid}"` : '(none saved)';
      if (st.saved_ssid && !$('wifi-ssid').value) $('wifi-ssid').value = st.saved_ssid;
      if (infoEl) infoEl.textContent = `Mode: ${modeName} (${st.ip || '?'}) · Saved STA: ${saved} · Bat: ${st.battery ?? '?'}%`;
      if (st.diag) $('wifi-status').textContent = `FM-1: ${st.diag}`;
    } catch {
      if (infoEl) infoEl.textContent = 'Connect via Wi-Fi, BLE-MIDI, or USB WebMIDI to save credentials';
    }
  };
  const openWifiModal = () => {
    const hidden = $('modal-wifi').classList.toggle('hidden');
    syncUiFromState();
    if (!hidden) refreshWifiModal();
  };
  $('btn-glo').onclick = openWifiModal;
  $('btn-oct-minus').onclick = () => { state.sceneBank = 0; showToast('Scene Bank 1', 1000); syncUiFromState(); };
  $('btn-oct-plus').onclick = () => { state.sceneBank = 1; showToast('Scene Bank 2', 1000); syncUiFromState(); };
  const PREFS_KEY = 'vizardfm_prefs_v1';
  let prefsTimer = null;
  const writePrefsNow = () => {
    try {
      localStorage.setItem(PREFS_KEY, JSON.stringify({
        t: autoRec.thresholdDb, s: autoRec.silenceStopSec,
        k: !$('keys-panel').classList.contains('hidden'), l: encodeLookHash(state),
      }));
    } catch {}
  };
  const savePrefs = () => { clearTimeout(prefsTimer); prefsTimer = setTimeout(writePrefsNow, 250); };
  window.addEventListener('beforeunload', () => {
    writePrefsNow();
    if (stageWin && !stageWin.closed) stageWin.close();
  });

  $('btn-keys-toggle').onclick = () => {
    const hidden = $('keys-panel').classList.toggle('hidden');
    $('btn-keys-toggle').classList.toggle('active', !hidden);
    savePrefs();
  };
  $('btn-rand-all').onclick = () => {
    if (!isEditActive() && state.sceneBank === 1 && (state.flags & VIZ_FLAG.SEQ_AUTO)) {
      stepBank2Setlist(false);
      beatCount = 0; lastBeatMs = lastAutoRandMs = performance.now();
      savePrefs();
      return;
    }
    const mask = isEditActive() ? 6 : (state.autoRandMode || 7);
    if (mask & 1) randomizePresetOrScene(true);
    if (mask & 2) randomizeCurrentOptions(true);
    if (mask & 4) randomizeColors(true);
    beatCount = 0; lastBeatMs = lastAutoRandMs = performance.now();
    showToast(`${isEditActive() ? 'Rand Look' : (state.autoRandMode ? 'Randomize' : 'Random All')}: ${SCENE_NAMES[state.sceneId]}`, 1500);
    savePrefs();
  };
  $('btn-rand-opts').onclick = () => { randomizeCurrentOptions(); savePrefs(); };
  $('btn-rand-preset').onclick = () => { randomizePresetOrScene(); savePrefs(); };
  $('btn-rand-colors').onclick = () => { randomizeColors(); savePrefs(); };
  $('btn-share-look').onclick = async () => {
    const h = encodeLookHash(state);
    try { history.replaceState(null, '', h); } catch {}
    try { await navigator.clipboard.writeText(location.href); showToast('Look URL copied!', 1600); }
    catch { showToast(`Look URL: ${h}`, 2000); }
  };

  // Audio Input section (clicking Test Synth again stops it cleanly)
  $('btn-audio-mic').onclick = () => audio.startMicOrUsb().then(() => { applyFftSmoothing(); setAudioSourceUi('mic', 'Mic / USB'); }).catch((e) => alert(e.message));
  $('btn-audio-sys').onclick = () => audio.startSystemAudio().then(() => {
    autoBpmEnabled = true;
    audio.bpmTracker?.reset();
    applyFftSmoothing();
    setAudioSourceUi('sys', 'System');
    syncUiFromState();
  }).catch((e) => alert(e.message));
  $('btn-audio-synth').onclick = () => {
    if (activeAudioMode === 'synth') {
      audio.stopSource();
      setAudioSourceUi('', 'Silent');
      return;
    }
    audio.startTestSynth();
    applyFftSmoothing();
    setAudioSourceUi('synth', 'Test Synth');
  };
  $('btn-audio-monitor').onclick = () => { audio.setMonitor(!audio.monitorEnabled); syncMonitorUi(); };

  // Connectivity section
  $('btn-connect-ws').onclick = () => transport.connectWebSocket();
  $('btn-connect-midi').onclick = () => transport.connectWebMidi();
  if ($('btn-connect-ble')) $('btn-connect-ble').onclick = () => transport.connectBleMidi();
  $('btn-wifi-open').onclick = openWifiModal;
  if ($('btn-wifi-refresh')) $('btn-wifi-refresh').onclick = refreshWifiModal;
  $('btn-graphics').onclick = () => toggleGraphicsOnly();
  if ($('btn-stage-pop')) $('btn-stage-pop').onclick = () => toggleStageWindow();

  // Recording section
  $('btn-arm').onclick = () => {
    if (autoRec.state === 'ARMED') {
      autoRec.disarm();
    } else {
      autoRec.arm();
      if (!activeAudioMode && (!fm1Audio || (performance.now() - fm1AudioMs) >= 1200)) {
        showToast('ARMED — start Mic/USB, System Audio, Test Synth, or FM-1 audio to trigger', 2600);
      }
    }
    transport.sendRecState(recCode(autoRec.state), autoRec.thresholdDb);
  };
  $('btn-rec').onclick = () => autoRec.manualToggle();
  $('sel-silence').onchange = (e) => { autoRec.silenceStopSec = +e.target.value; savePrefs(); };
  $('btn-stream-target').onclick = async () => {
    if (!window.showSaveFilePicker) { alert('StreamTarget requires desktop File System Access API'); return; }
    pendingStreamHandle = await window.showSaveFilePicker({ suggestedName: 'vizardfm-set.mp4', types: [{ description: 'MP4 Video', accept: { 'video/mp4': ['.mp4'] } }] });
    useStreamTarget = true;
    $('btn-stream-target').classList.add('active');
  };

  const wf = $('wave-canvas');
  const setThrFromY = (ev) => {
    const rect = wf.getBoundingClientRect();
    const frac = 1 - Math.max(0, Math.min(1, (ev.clientY - rect.top) / rect.height));
    autoRec.thresholdDb = Math.round(frac * 96 - 96);
    $('thr-range').value = String(autoRec.thresholdDb);
    savePrefs();
  };
  wf.addEventListener('pointerdown', (ev) => {
    setThrFromY(ev);
    const mv = (e) => setThrFromY(e);
    window.addEventListener('pointermove', mv);
    window.addEventListener('pointerup', () => window.removeEventListener('pointermove', mv), { once: true });
  });
  $('thr-range').oninput = (e) => { autoRec.thresholdDb = +e.target.value; savePrefs(); };
  $('chk-wave').onchange = (e) => wf.classList.toggle('hidden', !e.target.checked);

  // Authoring modals + close buttons
  document.querySelectorAll('.modal-close').forEach((btn) => {
    btn.onclick = () => { $(btn.dataset.close).classList.add('hidden'); syncUiFromState(); };
  });

  $('glsl-code').value = DEFAULT_CUSTOM_GLSL;
  $('btn-shader-open').onclick = () => $('modal-shader').classList.toggle('hidden');
  $('btn-shader-apply').onclick = () => {
    const ok = engine.compileCustomShader($('glsl-code').value);
    $('shader-err').textContent = ok ? 'Compiled OK — Streaming 60x60 preview to FM-1 (B)' : engine.glError;
    if (ok) setScene(9);
  };

  $('btn-preset-open').onclick = () => $('modal-preset').classList.toggle('hidden');
  $('btn-preset-push').onclick = () => {
    const ok = transport.sendPreset(buildPresetPayload());
    $('preset-status').textContent = ok ? 'Pushed 128B preset to FM-1 (B) flash!' : 'Connect WS or WebMIDI first';
  };

  $('btn-wifi-eye').onclick = () => {
    const inp = $('wifi-pass');
    const show = inp.type === 'password';
    inp.type = show ? 'text' : 'password';
    $('btn-wifi-eye').textContent = show ? 'Hide' : 'Show';
  };
  $('btn-wifi-save').onclick = async () => {
    const ssid = $('wifi-ssid').value.trim();
    const pass = $('wifi-pass').value;
    if (!ssid) return;
    $('wifi-status').textContent = `Saving "${ssid}" to FM-1 flash...`;
    if (transport.mode === 'BLE' || transport.mode === 'WEBMIDI') {
      if (transport.sendWifiCreds(ssid, pass)) {
        $('wifi-saved-info').textContent = `Sent STA: "${ssid}" via ${transport.mode}`;
        $('wifi-status').textContent = `Sent via ${transport.mode}! FM-1 is joining "${ssid}" (check GLO screen for LAN IP).`;
      } else {
        $('wifi-status').textContent = `${transport.mode} send failed (check SysEx / connection)`;
      }
      return;
    }
    try {
      const res = await fetch('/api/wifi', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ ssid, pass }) });
      if (res.ok) {
        $('wifi-saved-info').textContent = `Saved STA: "${ssid}" (in FM-1 flash)`;
        $('wifi-status').textContent = `Saved! FM-1 is joining "${ssid}" (check GLO screen for LAN IP or error).`;
      } else {
        $('wifi-status').textContent = `Save failed (HTTP ${res.status})`;
      }
    } catch {
      $('wifi-status').textContent = 'Device unreachable (connect Wi-Fi, BLE-MIDI, or USB WebMIDI)';
    }
  };

  // Built-in End-User Guide modal (? button, ? hotkey, or /docs -> /?docs=1)
  const toggleDocs = (forceOpen) => {
    const m = $('modal-docs');
    const open = typeof forceOpen === 'boolean' ? forceOpen : m.classList.contains('hidden');
    m.classList.toggle('hidden', !open);
    $('btn-docs-open').classList.toggle('active', open);
    if (open) {
      if (graphicsOnly) toggleGraphicsOnly(false);
      bumpHudActivity();
    }
  };
  $('btn-docs-open').onclick = () => toggleDocs();
  $('btn-docs-close').onclick = () => toggleDocs(false);
  $('docs-search').oninput = (e) => {
    const q = e.target.value.trim().toLowerCase();
    $('docs-content').querySelectorAll('section').forEach((sec) => {
      sec.classList.toggle('hidden', !!q && !sec.textContent.toLowerCase().includes(q));
    });
  };
  if (!$('docs-content').innerHTML.trim() || $('docs-content').innerHTML.includes('BBS_USER_GUIDE_HTML')) {
    fetch('../docs/USER_GUIDE.md').then((r) => (r.ok ? r.text() : '')).then((md) => {
      if (md) $('docs-content').innerHTML = `<section><pre style="white-space:pre-wrap;font:inherit">${md.replace(/[<>&]/g, (c) => ({ '<': '&lt;', '>': '&gt;', '&': '&amp;' }[c]))}</pre></section>`;
    }).catch(() => { });
  }
  if (new URLSearchParams(location.search).get('docs') === '1') {
    toggleDocs(true);
  }

  // Double-click canvas to exit Graphics-Only Mode easily (mouse/touch friendly)
  $('viz-canvas').addEventListener('dblclick', () => {
    if (graphicsOnly) toggleGraphicsOnly(false);
  });

  window.addEventListener('resize', () => engine.resize());
  const updateHover = (e) => {
    const t = e.target && e.target.nodeType === 1 ? e.target : null;
    hudHovered = !!(t && t.closest(HUD_PANEL_SEL));
    bumpHudActivity();
  };
  window.addEventListener('pointermove', updateHover, { passive: true });
  window.addEventListener('mousemove', updateHover, { passive: true });
  document.addEventListener('mouseleave', () => { hudHovered = false; bumpHudActivity(); });
  document.querySelectorAll('#topbar, .card, #fm1-deck, .modal, .modal-docs').forEach((el) => {
    el.addEventListener('mouseenter', () => { hudHovered = true; bumpHudActivity(); });
    el.addEventListener('mouseleave', () => { hudHovered = false; bumpHudActivity(); });
  });

  // Full conflict-free keyboard shortcut mapping matching FM-1 hardware controls
  window.addEventListener('keydown', (e) => {
    if (e.key === 'Escape') {
      if (graphicsOnly) { toggleGraphicsOnly(false); return; }
      toggleDocs(false);
      $('modal-shader').classList.add('hidden');
      $('modal-preset').classList.add('hidden');
      $('modal-wifi').classList.add('hidden');
      syncUiFromState();
      return;
    }
    if (e.target.tagName === 'TEXTAREA' || e.target.tagName === 'INPUT' || e.target.tagName === 'SELECT') return;
    if (e.ctrlKey || e.metaKey || e.altKey) return;

    if (e.key === 'Shift' && !state.shiftHeld) {
      state.shiftHeld = true;
      syncUiFromState();
      return;
    }

    const k = e.key.toLowerCase();
    if (stingerKeyMap.has(k)) {
      if (!e.repeat) {
        if (isEditActive()) toggleStingerLatch(stingerKeyMap.get(k));
        else setStinger(stingerKeyMap.get(k), true);
      }
      return;
    }
    if (e.repeat && k !== '-' && k !== '=') return;

    if ((k >= '1' && k <= '9') || k === '0') {
      const idx = k === '0' ? 9 : Number(k) - 1;
      if (idx < SCENE_NAMES.length) {
        if (state.sceneBank === 1 && idx < ALL_FACTORY_PRESETS.length) {
          setlistIdx = idx;
          loadFactoryPreset(ALL_FACTORY_PRESETS[idx]);
        } else setScene(idx);
      }
    }
    else if (e.key === '[') { setScene(state.sceneId - 1); }
    else if (e.key === ']') { setScene(state.sceneId + 1); }
    else if (e.key === ',') { setPalette(state.paletteId - 1); }
    else if (e.key === '.') { setPalette(state.paletteId + 1); }
    else if (e.key === '-') { state.masterGain = Math.max(0, state.masterGain - 8); controlDirtyMask |= CTRL_MASK.FLAGS; syncUiFromState(); }
    else if (e.key === '=') { state.masterGain = Math.min(255, state.masterGain + 8); controlDirtyMask |= CTRL_MASK.FLAGS; syncUiFromState(); }
    else if (k === 'p') { $('btn-select-page').click(); }
    else if (k === 'z') { $('btn-fx').click(); }
    else if (k === 'x') { $('btn-env').click(); }
    else if (k === 'c') { $('btn-lfo').click(); }
    else if (k === 'v') { $('btn-arp').click(); }
    else if (k === 'b') { $('btn-seq').click(); }
    else if (e.code === 'Space') { e.preventDefault(); $('btn-play').click(); }
    else if (k === 'n') { $('btn-tap').click(); }
    else if (k === 'm') { $('btn-edit').click(); }
    else if (k === 'k') { $('btn-save').click(); }
    else if (k === 'o') { if (isEditActive()) clearLatchedStingers(); else toggleGraphicsOnly(); }
    else if (k === 'l') { $('btn-glo').click(); }
    else if (e.key === '/') { e.preventDefault(); $('btn-rand-all').click(); }
    else if (e.key === ';') { $('btn-rand-opts').click(); }
    else if (e.key === "'") { $('btn-rand-preset').click(); }
    else if (e.key === '\\') { $('btn-rand-colors').click(); }
    else if (e.key === 'PageUp') { e.preventDefault(); $('btn-oct-minus').click(); }
    else if (e.key === 'PageDown') { e.preventDefault(); $('btn-oct-plus').click(); }
    else if (e.key === '?') { toggleDocs(); }
    bumpHudActivity();
  });

  window.addEventListener('keyup', (e) => {
    if (e.key === 'Shift' && state.shiftHeld) {
      state.shiftHeld = false;
      syncUiFromState();
      return;
    }
    const k = e.key.toLowerCase();
    if (stingerKeyMap.has(k)) setStinger(stingerKeyMap.get(k), false);
  });

  window.addEventListener('blur', () => {
    if (state.shiftHeld) { state.shiftHeld = false; syncUiFromState(); }
    if (state.momentaryStingers) {
      for (let i = 0; i < STINGER_DEFS.length; i++) setStinger(i, false);
    }
  });

  const applyLook = (lk) => {
    if (!lk) return;
    state.sceneId = Math.max(0, Math.min(SCENE_NAMES.length - 1, lk.sceneId));
    state.paletteId = lk.paletteId % engine.palettes.length;
    state.params = lk.params.slice(0, 8);
    state.flags = lk.flags & ~(VIZ_FLAG.FREEZE | VIZ_FLAG.REC_ACTIVE);
  };
  try {
    const p = JSON.parse(localStorage.getItem(PREFS_KEY) || 'null');
    if (p) {
      if (Number.isFinite(p.t)) { autoRec.thresholdDb = p.t; $('thr-range').value = String(p.t); }
      if (Number.isFinite(p.s)) { autoRec.silenceStopSec = p.s; $('sel-silence').value = String(p.s); }
      if (p.k) { $('keys-panel').classList.remove('hidden'); $('btn-keys-toggle').classList.add('active'); }
      if (p.l) applyLook(decodeLookHash(p.l));
    }
  } catch {}
  const hashLook = decodeLookHash(location.hash);
  if (hashLook) applyLook(hashLook);

  const urlParams = new URLSearchParams(location.search);
  const reqScene = urlParams.get('scene');
  if (reqScene !== null && reqScene !== '' && Number.isFinite(Number(reqScene))) {
    const idx = Math.max(0, Math.min(SCENE_NAMES.length - 1, Number(reqScene) | 0));
    state.sceneId = idx;
    if (idx === 6) { state.paletteId = 20; state.params = [192, 166, 185, 185, 242, 128, 200, 128]; }
    else if (idx === 7) { state.paletteId = 21; state.params = [42, 71, 156, 42, 99, 144, 216, 128]; }
    else if (idx === 8) { state.paletteId = 20; state.params = [156, 71, 42, 213, 128, 136, 210, 128]; }
  }

  syncUiFromState();
  updateRecBadge();
  bumpHudActivity();

  // Auto-connect local WebSocket when served directly from FM-1 (SoftAP 192.168.4.1, any private LAN
  // STA IP like 192.168.x.x / 10.x.x.x / 172.16-31.x.x, or vizardfm.local) or local vizard_host bench.
  // When hosted publicly (e.g. Cloudflare Pages /playground/), default cleanly to Playground + USB WebMIDI.
  const isPlaygroundPath = /\/playground(\/|$)/i.test(location.pathname);
  const isLocalDevice = !isPlaygroundPath && (
    /^(localhost|127\.0\.0\.1|192\.168\.\d+\.\d+|10\.\d+\.\d+\.\d+|172\.(1[6-9]|2\d|3[01])\.\d+\.\d+|169\.254\.\d+\.\d+|.*\.local)$/i.test(location.hostname) ||
    location.protocol === 'file:'
  );
  const canBle = !isLocalDevice && typeof window !== 'undefined' && window.isSecureContext &&
    typeof navigator !== 'undefined' && !!navigator.bluetooth;
  const bleBtn = $('btn-connect-ble');
  if (bleBtn) bleBtn.classList.toggle('hidden', !canBle);
  if (isLocalDevice) {
    const st = $('conn-status');
    if (st) st.textContent = 'Connecting Wi-Fi WS...';
    transport.connectWebSocket();
  } else {
    const st = $('conn-status');
    if (st) st.textContent = canBle ? 'Playground · USB / BLE' : 'Playground · USB WebMIDI';
  }
}

function frameLoop(nowMs) {
  audio.analyze(nowMs);
  const useFm1Audio = !activeAudioMode && fm1Audio && (nowMs - fm1AudioMs) < 1200;
  if (useFm1Audio) {
    state.bands.set(fm1Audio.bands);
    state.waveform = null;
    state.rms = fm1Audio.rms;
    state.beatPulse = fm1Audio.beatPulse;
    if (autoBpmEnabled && fm1Audio.bpm >= 40 && fm1Audio.bpm <= 240) {
      const bpmEl = $('bpm-pill');
      const changed = state.bpm !== fm1Audio.bpm;
      state.bpm = fm1Audio.bpm;
      if (bpmEl && (changed || !bpmEl.classList.contains('ok'))) {
        bpmEl.textContent = `${state.bpm} BPM · AUTO*`;
        bpmEl.classList.add('ok');
      }
    }
    $('audio-status').textContent = 'FM-1 USB AUDIO';
  } else {
    state.bands.set(audio.bands);
    state.waveform = activeAudioMode ? audio.waveBuf : null;
    state.rms = audio.rms;
    state.beatPulse = audio.beatPulse;
  }
  if (!useFm1Audio && autoBpmEnabled && audio.bpmLocked && audio.detectedBpm >= 40 && audio.detectedBpm <= 240) {
    if (state.bpm !== audio.detectedBpm) {
      state.bpm = audio.detectedBpm;
      const bpmEl = $('bpm-pill');
      if (bpmEl) {
        bpmEl.textContent = `${state.bpm} BPM · AUTO*`;
        bpmEl.classList.add('ok');
      }
    } else {
      $('bpm-pill')?.classList.add('ok');
    }
  } else if (!useFm1Audio && autoBpmEnabled) {
    const bpmEl = $('bpm-pill');
    if (bpmEl && bpmEl.classList.contains('ok')) {
      bpmEl.textContent = `${state.bpm} BPM · AUTO`;
      bpmEl.classList.remove('ok');
    }
  }

  if (activeAudioMode) {
    $('audio-status').textContent = `${activeAudioMode.toUpperCase()} ${audio.rmsDb.toFixed(0)}dB`;
  }

  // Beat clock for REC/TAP LED pulse & SEQ auto-randomize (3-bit bitmask: Presets | Options | Colors)
  const triggerAutoRand = () => {
    if (lastAutoRandMs && (nowMs - lastAutoRandMs) < 900) return; // Guard against consecutive double-triggers
    lastAutoRandMs = nowMs;
    if (state.sceneBank === 1 && ALL_FACTORY_PRESETS.length > 0) {
      stepBank2Setlist(false);
      return;
    }
    const mode = state.autoRandMode || 1;
    if (mode & 1) randomizePresetOrScene(true);
    if (mode & 2) randomizeCurrentOptions(true);
    if (mode & 4) randomizeColors(true);
  };
  if (!lastBeatMs) lastBeatMs = nowMs;
  const beatMs = 60000 / Math.max(40, state.bpm);
  if ((nowMs - lastBeatMs) >= beatMs) {
    lastBeatMs = nowMs;
    beatCount++;
    if (autoRandTimerUnit === 'bars' && (state.flags & VIZ_FLAG.SEQ_AUTO) && !(state.flags & VIZ_FLAG.FREEZE)) {
      const beatsPerCycle = Math.max(1, state.globals.cycleBars) * 4;
      if (beatCount > 0 && (beatCount % beatsPerCycle) === 0) triggerAutoRand();
    }
  }
  if (autoRandTimerUnit === 'sec' && (state.flags & VIZ_FLAG.SEQ_AUTO) && !(state.flags & VIZ_FLAG.FREEZE)) {
    if (!lastAutoRandMs) lastAutoRandMs = nowMs;
    if ((nowMs - lastAutoRandMs) >= autoRandIntervalSec * 1000) {
      triggerAutoRand();
    }
  }
  const tapBtn = $('btn-tap');
  if (tapBtn && !(state.flags & VIZ_FLAG.REC_ACTIVE)) {
    tapBtn.classList.toggle('active', (nowMs - lastBeatMs) < 90);
  }

  const effRmsDb = useFm1Audio
    ? (fm1Audio.rms > 1 ? Math.max(-96, 20 * Math.log10(fm1Audio.rms / 255)) : -96)
    : audio.rmsDb;
  autoRec.tick(effRmsDb, nowMs);
  engine.render(state, nowMs * 0.001);

  if (autoRec.state === 'RECORDING' && recVideo) {
    const elapsedSec = (nowMs - recStartMs) / 1000;
    recVideo.add(elapsedSec, 1 / 60, (recFrameIdx % 60) === 0);
    recFrameIdx++;
  }

  audio.drawWaveformMonitor($('wave-canvas'), autoRec.thresholdDb, useFm1Audio ? fm1Audio.bands : null, effRmsDb);

  // Downstream telemetry to FM-1 (B):
  // - Over Wi-Fi WS: full rAF rate (~60 Hz)
  // Stream telemetry + state flags:
  // - Immediate (0 ms latency) on any control, stinger, or reconnect sync change
  // - Over Wi-Fi WebSocket: 15 Hz (66 ms) while BBS audio is active, ~6.7 Hz (150 ms) keepalive when silent
  //   (keeps Android/iOS Wi-Fi radio out of 802.11 power-save sleep so FM-1 knob/button pushes arrive in <20 ms!)
  // - Over USB WebMIDI: 20 Hz (50 ms) while BBS audio is active, 4 Hz (250 ms) keepalive when silent
  let txMask = controlDirtyMask;
  if (activeAudioMode) txMask |= CTRL_MASK.BBS_AUDIO;
  if (pendingReconnectSync > 0) {
    txMask |= CTRL_MASK.SYNC_REQ;
    if (activeAudioMode) txMask |= CTRL_MASK.SCENE_PAL | CTRL_MASK.PARAMS | CTRL_MASK.FLAGS;
    pendingReconnectSync--;
  }
  const urgent = (controlDirtyMask !== 0) || (state.stingers !== lastTxStingers) || (pendingReconnectSync > 0);
  const telemIntervalMs = (transport.mode === 'WS')
    ? (activeAudioMode ? 66 : 150)
    : (activeAudioMode ? 50 : 250);
  if (urgent || (nowMs - lastMidiTelemMs) >= telemIntervalMs) {
    transport.sendTelemetry(state, recCode(autoRec.state), audio.rmsDb, state.bpm, txMask, urgent);
    lastMidiTelemMs = nowMs;
    lastTxStingers = state.stingers;
    controlDirtyMask = 0;
  }

  // Stream downsampled 60x60 indexed preview over USB WebMIDI or local Split Bench WS
  // (skip over bare-metal FM-1 Wi-Fi WS to keep radio bandwidth free for telemetry)
  const allowPreview = transport.mode === 'WEBMIDI' ||
    (transport.mode === 'WS' && (location.hostname === '127.0.0.1' || location.hostname === 'localhost'));
  const previewIntervalMs = 100;
  if (state.sceneId === 9 && allowPreview && (nowMs - lastPreviewSentMs) >= previewIntervalMs) {
    lastPreviewSentMs = nowMs;
    transport.sendPreview(engine.captureIndexedPreview());
  }

  requestAnimationFrame(frameLoop);
}

initUi();
requestAnimationFrame(frameLoop);
