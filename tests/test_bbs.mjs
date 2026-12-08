import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
import zlib from 'node:zlib';

import {
  crc16, packTelemetry, parseCtrlPacket, parseTelemetryPacket, packUserPreset, packPreviewFrame,
  packWifiCreds, sysexEncode, sysexDecode, encodeLookHash, decodeLookHash, PKT_TYPE, CTRL_SUBTYPE, VIZ_FLAG, packRgb565,
} from '../bbs/src/protocol.js';
import {
  Output, Mp4OutputFormat, BufferTarget, AutoRecordMachine,
} from '../bbs/src/mediabunny.js';
import {
  formatLogoParam, randomizeLogoParams, LogoHatEngine,
} from '../bbs/src/scenes/logo.js';
import {
  HORIZON_FACTORY_PRESETS, formatHorizonParam, randomizeHorizonParams,
} from '../bbs/src/scenes/horizon.js';
import {
  ZENITH_FACTORY_PRESETS, formatZenithParam, randomizeZenithParams,
} from '../bbs/src/scenes/zenith.js';
import {
  TALKING_HEAD_FACTORY_PRESETS, formatTalkingHeadParam, randomizeTalkingHeadParams, TalkingHeadEngine,
} from '../bbs/src/scenes/talking_head.js';
import { BUILTIN_PALETTES, SCENE_NAMES } from '../bbs/src/renderer.js';
import { Fm1Transport, AutoBpmTracker, bleMidiEncodeSysex, bleMidiDecodePacket, BLE_MIDI_SVC } from '../bbs/src/io.js';

// 1. Telemetry packet exact layout & CRC16
const state = {
  bands: Uint8Array.from({ length: 16 }, (_, i) => i * 12),
  rms: 185,
  beatPulse: 220,
  sceneId: 2,
  paletteId: 1,
  params: [10, 20, 30, 40, 50, 60, 70, 80],
  flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH,
  stingers: 0x0005,
};
const pkt = packTelemetry(123, state, 2, -14, 128, 0x07);
assert.equal(pkt.length, 48);
assert.equal(pkt[0], 0x46);
assert.equal(pkt[1], 0x56);
assert.equal(pkt[3], PKT_TYPE.TELEMETRY);
const dv = new DataView(pkt.buffer);
assert.equal(dv.getUint16(46, true), crc16(pkt, 46));
const parsedTelem = parseTelemetryPacket(pkt);
assert.ok(parsedTelem);
assert.equal(parsedTelem.rms, 185);
assert.equal(parsedTelem.beatPulse, 220);
assert.equal(parsedTelem.bpm, 128);
assert.equal(parsedTelem.bands[3], 36);

// 2. SysEx 7-bit roundtrip
const sx = sysexEncode(pkt);
assert.equal(sx[0], 0xf0);
assert.equal(sx[sx.length - 1], 0xf7);
for (let i = 1; i < sx.length - 1; i++) assert.equal(sx[i] & 0x80, 0);
const decoded = sysexDecode(sx);
assert.deepEqual(decoded, pkt);

// 3. Control event packet parser
const ctrlBuf = new Uint8Array(12);
const cdv = new DataView(ctrlBuf.buffer);
ctrlBuf.set([0x46, 0x56, 0x01, PKT_TYPE.CONTROL_EVENT, CTRL_SUBTYPE.KNOB, 3, 210, 0]);
cdv.setUint16(8, 9, true);
cdv.setUint16(10, crc16(ctrlBuf, 10), true);
const ctrl = parseCtrlPacket(ctrlBuf);
assert.equal(ctrl.subtype, CTRL_SUBTYPE.KNOB);
assert.equal(ctrl.id, 3);
assert.equal(ctrl.val, 210);

// 4. 128B User Preset packet
const pal16 = Array.from({ length: 16 }, (_, i) => packRgb565(i * 16, 200, 128));
const presetBuf = packUserPreset({ slotId: 4, sceneId: 1, params: state.params, customPal: pal16, name: 'DX7 NEON' });
assert.equal(presetBuf.length, 132); // 4B header + 128B viz_user_preset_t
const pdv = new DataView(presetBuf.buffer);
assert.equal(pdv.getUint16(4 + 126, true), crc16(presetBuf.subarray(4, 4 + 126), 126));

// 5. 60x60 4bpp Preview frame packet
const pvBuf = packPreviewFrame(60, 60, pal16, new Uint8Array(3600).fill(7));
assert.equal(pvBuf.length, 8 + 32 + 1800);

// 6. Mediabunny ISO BMFF MP4 Muxer verification (synthetic encoded H.264 + AAC chunks)
const target = new BufferTarget();
const out = new Output({ format: new Mp4OutputFormat(), target });
out.videoSource = {
  width: 1280, height: 720,
  avcC: new Uint8Array([1, 0x64, 0, 0x28, 0xff, 0xe1, 0, 4, 0x67, 0x64, 0, 0x28, 1, 0, 2, 0x68, 0xee]),
  chunks: [{ data: new Uint8Array([0, 0, 0, 2, 0x65, 0x88]), timestampUs: 0, durationUs: 16667, isKey: true }],
  async init() {}, async flush() {},
};
out.audioSource = {
  sampleRate: 48000, numberOfChannels: 2,
  audioSpecificConfig: new Uint8Array([0x11, 0x90]),
  chunks: [{ data: new Uint8Array([0x21, 0x10, 0x04, 0x60]), timestampUs: 0, durationUs: 21333 }],
  async init() {}, async flush() {},
};
await out.finalize();
assert.ok(target.buffer && target.buffer.byteLength > 200);
const mp4Str = Buffer.from(target.buffer).toString('latin1');
assert.ok(mp4Str.includes('ftyp'), 'MP4 missing ftyp box');
assert.ok(mp4Str.includes('mdat'), 'MP4 missing mdat box');
assert.ok(mp4Str.includes('moov'), 'MP4 missing moov box');
assert.ok(mp4Str.includes('avc1'), 'MP4 missing H.264 avc1 track');
assert.ok(mp4Str.includes('mp4a'), 'MP4 missing AAC mp4a track');

// 6b. Empty Mediabunny Output must throw rather than emitting a broken 156B empty MP4
const emptyOut = new Output({ format: new Mp4OutputFormat(), target: new BufferTarget() });
assert.throws(() => emptyOut.muxMp4(), /No encoded/);

// 7. Auto-Record State Machine (IDLE -> ARMED -> RECORDING -> Silence Auto-Stop -> ARMED)
let starts = 0, stops = 0, lastRearmed = false;
const arm = new AutoRecordMachine({
  thresholdDb: -45,
  silenceStopSec: 3,
  onStart: () => starts++,
  onStop: (r) => { stops++; lastRearmed = r; },
});
assert.equal(arm.state, 'IDLE');
arm.arm();
assert.equal(arm.state, 'ARMED');
assert.equal(arm.tick(-60, 1000), null);
assert.equal(arm.state, 'ARMED');
assert.equal(arm.tick(-44, 1016), 'STARTED');
assert.equal(arm.state, 'RECORDING');
assert.equal(starts, 1);
assert.equal(arm.tick(-70, 2000), null); // Silence starts
assert.equal(arm.tick(-70, 4900), null); // Still < 3s
assert.equal(arm.tick(-70, 5050), 'AUTO_STOPPED');
assert.equal(arm.state, 'ARMED');
assert.equal(stops, 1);
assert.equal(lastRearmed, true);

// 8. Verify Horizon World layer mapping (None + all choices including new characters/layers/Liquid Mesh) & presets
assert.equal(formatHorizonParam(0, 0), 'None');
assert.equal(formatHorizonParam(0, 38), 'Muscle Car');
assert.equal(formatHorizonParam(0, 141), 'Dirt Bike');
assert.equal(formatHorizonParam(0, 166), 'Penny-Farthing');
assert.equal(formatHorizonParam(0, 192), 'Cloud Rider');
assert.equal(formatHorizonParam(0, 218), 'Capybara');
assert.equal(formatHorizonParam(0, 243), 'Robot');
assert.equal(formatHorizonParam(1, 0), 'None');
assert.equal(formatHorizonParam(1, 166), 'Bird Flocks');
assert.equal(formatHorizonParam(1, 192), 'Bunnies');
assert.equal(formatHorizonParam(1, 218), 'Traffic');
assert.equal(formatHorizonParam(1, 243), 'Ball Toss');
assert.equal(formatHorizonParam(2, 0), 'None');
assert.equal(formatHorizonParam(2, 156), 'Cloud Sea');
assert.equal(formatHorizonParam(2, 185), 'Giant Robots');
assert.equal(formatHorizonParam(2, 213), 'Giant Faces');
assert.equal(formatHorizonParam(2, 242), 'Morphing Blobs');
assert.equal(formatHorizonParam(3, 0), 'None');
assert.equal(formatHorizonParam(3, 185), 'Alien Ship');
assert.equal(formatHorizonParam(3, 213), 'Tornado Eye');
assert.equal(formatHorizonParam(3, 242), 'Bubbles');
assert.equal(formatHorizonParam(4, 0), 'None');
assert.equal(formatHorizonParam(4, 242), 'Liquid Mesh');
assert.equal(formatHorizonParam(7, 0), '50%');
assert.equal(formatHorizonParam(7, 128), '100%');
assert.equal(formatHorizonParam(7, 255), '200%');
assert.equal(BUILTIN_PALETTES.length, 28);
assert.equal(BUILTIN_PALETTES[12].name, 'Phosphor Classic');
assert.equal(BUILTIN_PALETTES[20].name, 'Miami Vice');
assert.equal(BUILTIN_PALETTES[27].name, 'Coral Reef');
assert.equal(HORIZON_FACTORY_PRESETS.length, 6);
const rnd = randomizeHorizonParams([64, 64, 76, 64, 112, 128, 216, 128], () => 0.42);
assert.equal(rnd.length, 8);
assert.equal(rnd[7], 128); // Rand Opts preserves Zoom knob

// 8b. Verify Zenith World top-down vertical scene layer mapping & presets
assert.equal(formatZenithParam(0, 0), 'None');
assert.equal(formatZenithParam(0, 42), 'Plane');
assert.equal(formatZenithParam(0, 71), 'Helicopter');
assert.equal(formatZenithParam(0, 99), 'UFO');
assert.equal(formatZenithParam(0, 128), 'Phoenix');
assert.equal(formatZenithParam(0, 156), 'Big Bee');
assert.equal(formatZenithParam(0, 185), 'Flying Pig');
assert.equal(formatZenithParam(0, 213), '3 Circles');
assert.equal(formatZenithParam(0, 242), 'Groover');
assert.equal(formatZenithParam(1, 0), 'None');
assert.equal(formatZenithParam(1, 42), 'Monsters');
assert.equal(formatZenithParam(1, 71), 'Alien Invaders');
assert.equal(formatZenithParam(1, 185), 'Winged Sheep');
assert.equal(formatZenithParam(1, 213), 'Flies');
assert.equal(formatZenithParam(1, 242), 'Game of Life');
assert.equal(formatZenithParam(2, 0), 'None');
assert.equal(formatZenithParam(2, 42), 'Sparse Clouds');
assert.equal(formatZenithParam(2, 156), 'Lasers');
assert.equal(formatZenithParam(2, 185), 'Explosions');
assert.equal(formatZenithParam(2, 242), 'Flying Leaves');
assert.equal(formatZenithParam(3, 0), 'None');
assert.equal(formatZenithParam(3, 42), 'Cityscape');
assert.equal(formatZenithParam(3, 128), 'Giant Spaceship');
assert.equal(formatZenithParam(3, 156), 'Army Vehicles');
assert.equal(formatZenithParam(3, 213), 'Trippy Zig-Zags');
assert.equal(formatZenithParam(3, 242), 'Matrix Text');
assert.equal(formatZenithParam(4, 0), 'None');
assert.equal(formatZenithParam(4, 99), 'Radar Sweep');
assert.equal(formatZenithParam(4, 242), 'Energy Grid');
assert.equal(formatZenithParam(7, 0), '50%');
assert.equal(formatZenithParam(7, 128), '100%');
assert.equal(formatZenithParam(7, 255), '200%');
assert.equal(ZENITH_FACTORY_PRESETS.length, 3);
const zrnd = randomizeZenithParams([42, 71, 156, 128, 99, 144, 216, 128], () => 0.42);
assert.equal(zrnd.length, 8);
assert.equal(zrnd[7], 128); // Rand Opts preserves Zoom knob

// 8c. Verify Vizard Hat (Scene 0) + Talking Head composable broadcast scene
assert.equal(SCENE_NAMES[0], 'Vizard Hat');
assert.equal(SCENE_NAMES[8], 'Talking Head');
assert.equal(SCENE_NAMES[9], 'Custom GLSL Shader');
assert.equal(formatLogoParam(0, 16), '3D Carousel');
assert.equal(formatLogoParam(0, 128), 'EQ Pulse');
assert.equal(formatLogoParam(0, 240), 'Cascade');
assert.equal(formatLogoParam(1, 16), 'Cycle Down');
assert.equal(formatLogoParam(1, 128), 'Logo Classic');
assert.equal(formatLogoParam(2, 96), 'Prism Aura');
assert.equal(formatLogoParam(3, 160), 'D3 Extrude');
assert.equal(formatLogoParam(7, 128), '100%');
const lrnd = randomizeLogoParams([128, 128, 96, 160, 128, 128, 64, 128], () => 0.42);
assert.equal(lrnd.length, 8);
assert.equal(lrnd[7], 128);
{
  const noop = () => {};
  const grad = { addColorStop: noop };
  const mockCtx = {
    save: noop, restore: noop, translate: noop, scale: noop, rotate: noop,
    beginPath: noop, closePath: noop, moveTo: noop, lineTo: noop,
    quadraticCurveTo: noop, arc: noop, ellipse: noop, fill: noop, stroke: noop,
    fillRect: noop, strokeRect: noop,
    createLinearGradient: () => grad, createRadialGradient: () => grad,
  };
  const lh = new LogoHatEngine();
  const fakeBands = Array.from({ length: 16 }, (_, i) => 0.5 + (i % 4) * 0.1);
  for (let opt = 0; opt < 8; opt++) {
    const v = Math.floor(((opt + 0.5) * 256) / 8);
    lh.render(mockCtx, 1280, 720, () => '#52f2c8', { flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH }, fakeBands, 0.8, [v, v, v, v, 160, 128, 64, 128], 1 + opt * 0.1, BUILTIN_PALETTES[0]);
  }
}
assert.equal(formatTalkingHeadParam(0, 0), 'None');
assert.equal(formatTalkingHeadParam(0, 42), 'News Anchor');
assert.equal(formatTalkingHeadParam(0, 71), 'Charlie');
assert.equal(formatTalkingHeadParam(0, 99), 'Monster');
assert.equal(formatTalkingHeadParam(0, 128), 'Robot');
assert.equal(formatTalkingHeadParam(0, 156), 'Clown');
assert.equal(formatTalkingHeadParam(0, 185), 'Frog');
assert.equal(formatTalkingHeadParam(0, 213), 'Giant Baby');
assert.equal(formatTalkingHeadParam(0, 242), 'Ghost');
assert.equal(formatTalkingHeadParam(1, 0), 'None');
assert.equal(formatTalkingHeadParam(1, 42), 'News Desk');
assert.equal(formatTalkingHeadParam(1, 242), 'Cauldron Altar');
assert.equal(formatTalkingHeadParam(2, 0), 'None');
assert.equal(formatTalkingHeadParam(2, 42), 'BUY NOW!');
assert.equal(formatTalkingHeadParam(2, 242), 'Vote Yes');
assert.equal(formatTalkingHeadParam(3, 0), 'None');
assert.equal(formatTalkingHeadParam(3, 42), 'Velvet Curtain');
assert.equal(formatTalkingHeadParam(3, 242), 'Audio Wall');
assert.equal(formatTalkingHeadParam(4, 0), 'None');
assert.equal(formatTalkingHeadParam(4, 42), 'Smoke');
assert.equal(formatTalkingHeadParam(4, 242), 'Camera Flashes');
assert.equal(formatTalkingHeadParam(7, 128), '100%');
assert.equal(TALKING_HEAD_FACTORY_PRESETS.length, 3);
const thrnd = randomizeTalkingHeadParams([42, 42, 71, 128, 42, 128, 200, 128], () => 0.42);
assert.equal(thrnd.length, 8);
assert.equal(thrnd[7], 128); // Rand Opts preserves Zoom knob
{
  const noop = () => {};
  const grad = { addColorStop: noop };
  const mockCtx = {
    save: noop, restore: noop, translate: noop, scale: noop, rotate: noop,
    beginPath: noop, closePath: noop, moveTo: noop, lineTo: noop,
    quadraticCurveTo: noop, arc: noop, ellipse: noop, fill: noop, stroke: noop,
    fillRect: noop, strokeRect: noop,
    createLinearGradient: () => grad, createRadialGradient: () => grad,
  };
  const th = new TalkingHeadEngine();
  const fakeBands = Array.from({ length: 16 }, (_, i) => 0.5 + (i % 4) * 0.1);
  for (let opt = 0; opt < 9; opt++) {
    const v = Math.floor(((opt + 0.5) * 256) / 9);
    th.render(mockCtx, 1280, 720, () => '#52f2c8', { flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH }, fakeBands, 0.8, [v, v, v, v, v, 128, 200, 128], 1 + opt * 0.1, null);
  }
}

// 9. Verify WebMIDI control parsing (CC + SysEx + toggle dedup)
const rxEvts = [];
const tr = new Fm1Transport((e) => rxEvts.push(e), () => {});
tr.handleMidiIn(new Uint8Array([0xb0, 16 + 2, 100])); // Knob 2 CC
tr.handleMidiIn(new Uint8Array([0xb0, 24, 5]));       // Scene 5 CC
tr.handleMidiIn(new Uint8Array([0xb0, 29, 80]));      // Tap tempo CC (120 BPM)
tr.handleMidiIn(new Uint8Array([0xb0, 28, 127]));     // Graphics-only CC
// Immediate duplicate SysEx GRAPHICS_ONLY should be deduplicated
const gfxPkt = new Uint8Array(12);
const gdv = new DataView(gfxPkt.buffer);
gfxPkt.set([0x46, 0x56, 0x01, PKT_TYPE.CONTROL_EVENT, CTRL_SUBTYPE.GRAPHICS_ONLY, 0, 1, 0]);
gdv.setUint16(8, 10, true);
gdv.setUint16(10, crc16(gfxPkt, 10), true);
tr.handleMidiIn(sysexEncode(gfxPkt));
tr.handleMidiIn(sysexEncode(ctrlBuf)); // Knob 3 val 210 SysEx
assert.equal(rxEvts.length, 5);
assert.deepEqual(rxEvts[0], { subtype: CTRL_SUBTYPE.KNOB, id: 2, val: 200 });
assert.deepEqual(rxEvts[1], { subtype: CTRL_SUBTYPE.SCENE, id: 0, val: 5 });
assert.deepEqual(rxEvts[2], { subtype: CTRL_SUBTYPE.TAP_TEMPO, id: 0, val: 80 });
assert.equal(rxEvts[3].subtype, CTRL_SUBTYPE.GRAPHICS_ONLY);
assert.equal(rxEvts[4].subtype, CTRL_SUBTYPE.KNOB);
assert.equal(rxEvts[4].id, 3);
assert.equal(rxEvts[4].val, 210);

// 9b. Verify BLE-MIDI 1.0 SysEx encode/decode (single-packet MTU 180 + chunked MTU 20) and BLE telemetry routing
{
  for (const maxChunk of [180, 20]) {
    const chunks = bleMidiEncodeSysex(sx, maxChunk, 1234);
    assert.ok(chunks.length >= (maxChunk === 20 ? 3 : 1));
    for (const c of chunks) {
      assert.ok(c.length <= maxChunk, `BLE chunk ${c.length} exceeded ${maxChunk}`);
      assert.equal(c[0] & 0xc0, 0x80, 'BLE-MIDI header must have bit7=1, bit6=0');
    }
    const rx = { inSysex: false, sysex: [], rs: 0, msg: [], need: 0 };
    const decodedMsgs = [];
    for (const c of chunks) decodedMsgs.push(...bleMidiDecodePacket(c, rx));
    assert.equal(decodedMsgs.length, 1);
    assert.deepEqual(decodedMsgs[0], sx);
  }
  let bleTelem = null;
  const bleTx = new Fm1Transport(() => {}, () => {});
  bleTx.onTelemetry = (t) => { bleTelem = t; };
  bleTx.handleMidiIn(sx, 'BLE');
  assert.ok(bleTelem, 'BLE telemetry SysEx should route to onTelemetry');
  assert.equal(bleTelem.bpm, 128);
  assert.equal(bleTelem.rms, 185);

  // 9c. Verify Wi-Fi STA provisioning packet packing + CRC16 + SysEx/BLE roundtrip
  const wp = packWifiCreds('Studio_2.4G', 's3cr3t!pass');
  assert.equal(wp[3], PKT_TYPE.WIFI_PROVISION);
  assert.equal(wp[4], 11);
  assert.equal(wp[5], 11);
  const wdv = new DataView(wp.buffer);
  assert.equal(wdv.getUint16(wp.length - 2, true), crc16(wp, wp.length - 2));
  const wsx = sysexEncode(wp);
  assert.deepEqual(sysexDecode(wsx), wp);
}

// 10. Verify Auto-BPM onset autocorrelation tracker across tempos & silence hold
{
  const bpm = new AutoBpmTracker();
  for (const targetBpm of [120, 138, 92]) {
    bpm.reset();
    const periodMs = 60000 / targetBpm;
    for (let t = 0; t <= 5500; t += 16.667) {
      const phase = t % periodMs;
      const flux = phase < 35 ? 180 : 6;
      bpm.push(flux, 1000 + t);
    }
    assert.ok(bpm.locked, `AutoBpmTracker failed to lock at ${targetBpm} BPM`);
    assert.ok(Math.abs(bpm.bpm - targetBpm) <= 2, `Expected ~${targetBpm} BPM, got ${bpm.bpm}`);
  }
  const heldBpm = bpm.bpm;
  for (let t = 5520; t <= 11000; t += 16.667) bpm.push(0, 1000 + t);
  assert.equal(bpm.locked, false, 'AutoBpmTracker should unlock during silence');
  assert.equal(bpm.bpm, heldBpm, 'AutoBpmTracker should preserve last BPM during silence');
}

// 11. Verify bundled gzipped BBS asset exists, embeds User Guide HTML, decompresses cleanly, and syntax-checks in JS!
const gz = fs.readFileSync('build/bbs.html.gz');
assert.ok(gz.length > 2000 && gz.length < 96 * 1024, `Unexpected gzipped size: ${gz.length}`);
const html = zlib.gunzipSync(gz).toString('utf8');
assert.ok(html.includes('id="viz-canvas"') && html.includes('id="wave-canvas"'));
assert.ok(html.includes('id="topbar"') && html.includes('id="sections-strip"') && html.includes('id="fm1-deck"'), 'Missing grouped BBS sections');
assert.ok(html.includes('Vizard Hat') && html.includes('Horizon World') && html.includes('Zenith World') && html.includes('Talking Head') && html.includes('id="factory-presets-row"'), 'Missing Vizard Hat/Horizon/Zenith/Talking Head scenes or factory presets in BBS');
assert.ok(html.includes('id="btn-rand-opts"') && html.includes('id="btn-rand-preset"') && html.includes('id="btn-rand-colors"'), 'Missing universal Randomize buttons in BBS');
assert.ok(html.includes('id="sel-rand-mode"') && html.includes('Auto: Colors') && html.includes('Auto: All (P+O+C)') && html.includes('id="sel-rand-interval"'), 'Missing Auto-Randomize 8-mode timer controls in BBS');
// Regression guard: state.bands is a Uint8Array; calling .map() on it truncates 0..1 floats to integer 0!
assert.ok(!html.includes('state.bands.map('), 'Regression: state.bands.map() truncates normalized floats to 0 on Uint8Array');
for (const id of ['btn-fx', 'btn-env', 'btn-lfo', 'btn-arp', 'btn-seq', 'btn-play', 'btn-tap', 'btn-edit', 'btn-save', 'btn-home', 'btn-glo', 'btn-oct-minus', 'btn-oct-plus', 'btn-select-page', 'master-gain']) {
  assert.ok(html.includes(`id="${id}"`), `Missing FM-1 control ${id} in BBS`);
}
assert.ok(html.includes('id="modal-docs"') && html.includes('VizardFM User Guide'), 'Missing embedded User Guide in BBS');
assert.ok(html.includes('<h1 class="brand-word" aria-label="VizardFM"><svg'), 'Missing VizardFM SVG brand header in BBS');
assert.ok(!html.includes('<!--BBS_USER_GUIDE_HTML-->'), 'Unexpanded User Guide placeholder in BBS');
assert.ok(html.includes('precision highp float;') && html.includes('void main() {'), 'Multi-line GLSL template literal corrupted');
assert.ok(html.includes('MediaRecorder') && html.includes('isConfigSupported'), 'Missing WebCodecs probe or MediaRecorder fallback');
assert.ok(html.includes('effRmsDb'), 'Missing unified FM-1/local RMS dB for Auto-Rec');
assert.ok(html.includes('id="btn-connect-ble"') && html.includes(BLE_MIDI_SVC), 'Missing Web Bluetooth BLE-MIDI button or service UUID');
assert.ok(html.includes('id="btn-rand-all"') && html.includes('id="btn-share-look"'), 'Missing Rand All or Copy Look buttons in BBS');
assert.ok(html.includes('id="btn-stage-pop"') && /v\d+\.\d+\.\d+/.test(html), 'Missing Stage Window button or version stamp in BBS');
const lh = encodeLookHash({ sceneId: 6, paletteId: 20, params: [38, 38, 42, 42, 100, 128, 216, 128], flags: 3 });
assert.equal(lh, '#v=6.20.38.38.42.42.100.128.216.128.3');
assert.deepEqual(decodeLookHash(lh), { sceneId: 6, paletteId: 20, params: [38, 38, 42, 42, 100, 128, 216, 128], flags: 3 });
assert.equal(decodeLookHash('#v=bad'), null);
const m = html.match(/<script>\n([\s\S]*?)\n<\/script>/);
assert.ok(m, 'Missing inlined script in bbs.html.gz');
new Function(m[1]); // Throws SyntaxError if bundler broke JS syntax!

// Runtime VM smoke test: execute the minified packed BBS bundle across every scene & randomization button
{
  const els = new Map();
  let rafCb = null;
  const mkCtx = () => ({
    save() {}, restore() {}, setTransform() {}, translate() {}, scale() {}, rotate() {},
    clearRect() {}, clip() {}, createPattern() { return {}; },
    createLinearGradient() { return { addColorStop() {} }; },
    createRadialGradient() { return { addColorStop() {} }; },
    beginPath() {}, closePath() {}, moveTo() {}, lineTo() {}, rect() {}, arc() {}, ellipse() {},
    quadraticCurveTo() {}, bezierCurveTo() {}, stroke() {}, fill() {}, fillRect() {}, strokeRect() {},
    drawImage() {}, setLineDash() {}, getImageData() { return { data: new Uint8ClampedArray(60 * 60 * 4) }; },
    createImageData(w, h) { return { data: new Uint8ClampedArray(w * h * 4) }; },
    putImageData() {}, fillText() {}, measureText() { return { width: 10 }; },
  });
  const mkEl = (id = '') => {
    const cls = new Set();
    return {
      id, value: '0', textContent: '', innerHTML: '', checked: false, disabled: false,
      width: 1280, height: 720, style: {}, dataset: {}, options: [],
      classList: {
        add(c) { cls.add(c); }, remove(c) { cls.delete(c); }, contains(c) { return cls.has(c); },
        toggle(c, f) { if (f === undefined) { if (cls.has(c)) { cls.delete(c); return false; } cls.add(c); return true; } f ? cls.add(c) : cls.delete(c); return f; },
      },
      addEventListener() {}, removeEventListener() {}, appendChild(c) { return c; },
      querySelectorAll() { return []; }, querySelector() { return mkEl(); },
      getContext(t) { return t === '2d' ? mkCtx() : null; },
      captureStream() { return { getVideoTracks() { return []; } }; },
      getBoundingClientRect() { return { left: 0, top: 0, width: 220, height: 48 }; },
      click() { if (this.onclick) this.onclick({ target: this }); },
      blur() {},
    };
  };
  const win = {
    innerWidth: 1280, innerHeight: 720, devicePixelRatio: 1, isSecureContext: true,
    addEventListener() {}, removeEventListener() {},
    open() {
      const vid = mkEl('video');
      return {
        closed: false,
        close() { this.closed = true; },
        addEventListener() {},
        document: { open() {}, write() {}, close() {}, querySelector() { return vid; }, addEventListener() {} },
      };
    },
    requestAnimationFrame(cb) { rafCb = cb; return 1; },
    location: { pathname: '/playground/', hostname: 'vizardfm.com', protocol: 'https:', search: '', hash: '', href: 'https://vizardfm.com/playground/' },
    history: { replaceState() {} },
    localStorage: { getItem() { return null; }, setItem() {} },
    navigator: { hardwareConcurrency: 8, clipboard: { writeText: async () => {} } },
    document: {
      body: mkEl('body'),
      getElementById(id) { if (!els.has(id)) els.set(id, mkEl(id)); return els.get(id); },
      createElement(tag) { return mkEl(tag); },
      querySelector() { return null; },
      querySelectorAll() { return []; },
      addEventListener() {},
    },
    performance, setTimeout, clearTimeout, setInterval() { return 1; }, clearInterval() {},
    URLSearchParams, Uint8Array, Uint16Array, Uint32Array, Int8Array, Int16Array, Float32Array,
    DataView, ArrayBuffer, Math, Date, JSON, Map, Set, Array, Object, Number, String, Boolean,
    Promise, Error, RegExp, console, alert() {}, fetch: async () => ({ ok: false }),
  };
  win.window = win; win.globalThis = win; win.self = win;
  vm.runInContext(m[1], vm.createContext(win));
  for (let s = 0; s < SCENE_NAMES.length; s++) {
    els.get('btn-scene-next')?.click();
    els.get('btn-rand-opts')?.click();
    els.get('btn-rand-colors')?.click();
    if (rafCb) { const cb = rafCb; rafCb = null; cb(1000 + s * 33); }
  }
  els.get('btn-rand-all')?.click();
  els.get('btn-share-look')?.click();
  // Verify Stage Window open/close, Bank 2 Setlist stepping + EDIT stinger latch & clear in VM
  els.get('btn-stage-pop')?.click();
  assert.ok(els.get('btn-stage-pop')?.classList.contains('active'), 'Stage Window button should activate');
  els.get('btn-stage-pop')?.click();
  assert.ok(!els.get('btn-stage-pop')?.classList.contains('active'), 'Stage Window button should deactivate on close');
  els.get('btn-oct-plus')?.click();
  els.get('btn-seq')?.click();
  els.get('btn-rand-all')?.click();
  els.get('btn-edit')?.click();
  els.get('btn-home')?.click();
  if (rafCb) { const cb = rafCb; rafCb = null; cb(2000); }
}

console.log(`PASS: Milestone 2 BBS test suite (bundle ${(gz.length / 1024).toFixed(1)} kB gzipped, MP4 muxer, Auto-Rec, protocol)`);
