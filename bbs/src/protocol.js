// Vizard Binary Protocol, SysEx 7-bit Codec, Preset & Preview Packers
// Exact wire-compatible mirror of src/core/protocol.c

export const PKT_MAGIC_0 = 0x46; // 'F'
export const PKT_MAGIC_1 = 0x56; // 'V'
export const PKT_VERSION = 0x01;

export const PKT_TYPE = {
  TELEMETRY: 0x01,
  CONTROL_EVENT: 0x02,
  PRESET_PUSH: 0x03,
  PREVIEW_FRAME: 0x04,
  REC_STATE: 0x05,
  STATE_SNAPSHOT: 0x06,
  PING: 0x07,
  PONG: 0x08,
  WIFI_PROVISION: 0x09,
};

export const CTRL_SUBTYPE = {
  KNOB: 0x01,
  SCENE: 0x02,
  PALETTE: 0x03,
  FLAGS: 0x04,
  STINGER: 0x05,
  MASTER_GAIN: 0x06,
  GRAPHICS_ONLY: 0x07,
  TAP_TEMPO: 0x08,
  GLOBAL_PARAM: 0x09,
};

export const CTRL_MASK = {
  SCENE_PAL: 0x01,
  PARAMS: 0x02,
  FLAGS: 0x04,
  BBS_AUDIO: 0x08,
  SYNC_REQ: 0x10,
};

export const VIZ_FLAG = {
  FX_TRAILS: 1 << 0,
  BEAT_PUNCH: 1 << 1,
  LFO_DRIFT: 1 << 2,
  SYM_SHIFT: 3,
  SYM_MASK: 3 << 3,
  FREEZE: 1 << 5,
  SEQ_AUTO: 1 << 6,
  REC_ACTIVE: 1 << 7,
};

export const PRESET_MAGIC = 0x50314D46; // 'FM1P'

export function crc16(bytes, len = bytes.length) {
  let crc = 0xffff;
  for (let i = 0; i < len; i++) {
    crc ^= bytes[i] << 8;
    for (let b = 0; b < 8; b++) {
      crc = (crc & 0x8000) ? (((crc << 1) ^ 0x1021) & 0xffff) : ((crc << 1) & 0xffff);
    }
  }
  return crc;
}

export function packRgb565(r, g, b) {
  return ((r & 0xf8) << 8) | ((g & 0xfc) << 3) | ((b & 0xf8) >> 3);
}

// Pack 48-byte viz_telemetry_pkt_t matching C struct layout byte-for-byte
export function packTelemetry(seq, state, recState, audioDb, bpm, controlMask = 0) {
  const buf = new Uint8Array(48);
  const dv = new DataView(buf.buffer);
  buf[0] = PKT_MAGIC_0;
  buf[1] = PKT_MAGIC_1;
  buf[2] = PKT_VERSION;
  buf[3] = PKT_TYPE.TELEMETRY;
  dv.setUint16(4, seq & 0xffff, true);
  dv.setUint16(6, state.stingers & 0xffff, true);
  for (let i = 0; i < 16; i++) buf[8 + i] = state.bands[i] & 0xff;
  buf[24] = state.rms & 0xff;
  buf[25] = state.beatPulse & 0xff;
  buf[26] = state.sceneId & 0xff;
  buf[27] = state.paletteId & 0xff;
  for (let i = 0; i < 8; i++) buf[28 + i] = state.params[i] & 0xff;
  buf[36] = state.flags & 0xff;
  buf[37] = recState & 0xff;
  dv.setInt8(38, Math.max(-96, Math.min(0, Math.round(audioDb))));
  buf[39] = Math.max(40, Math.min(240, Math.round(bpm)));
  buf[40] = controlMask & 0xff;
  let extraMask = 0;
  if (typeof state.masterGain === 'number') {
    buf[41] = state.masterGain & 0xff;
    extraMask |= 0x01;
  }
  if (typeof state.autoRandMode === 'number') {
    buf[42] = state.autoRandMode & 0x07;
    extraMask |= 0x02;
  }
  if (state.globals && typeof state.globals.cycleBars === 'number') {
    buf[43] = Math.max(1, Math.min(32, state.globals.cycleBars | 0));
    extraMask |= 0x04;
  }
  buf[44] = extraMask;
  dv.setUint16(46, crc16(buf, 46), true);
  return buf;
}

export function parseCtrlPacket(buf) {
  if (!buf || buf.length < 12) return null;
  if (buf[0] !== PKT_MAGIC_0 || buf[1] !== PKT_MAGIC_1 || buf[2] !== PKT_VERSION || buf[3] !== PKT_TYPE.CONTROL_EVENT) {
    return null;
  }
  const dv = new DataView(buf.buffer, buf.byteOffset, buf.byteLength);
  if (crc16(buf, 10) !== dv.getUint16(10, true)) return null;
  return {
    subtype: buf[4],
    id: buf[5],
    val: buf[6],
    aux: buf[7],
    seq: dv.getUint16(8, true),
  };
}

export function parseTelemetryPacket(buf) {
  if (!buf || buf.length < 48 || buf[0] !== PKT_MAGIC_0 || buf[1] !== PKT_MAGIC_1 ||
      buf[2] !== PKT_VERSION || buf[3] !== PKT_TYPE.TELEMETRY) return null;
  const dv = new DataView(buf.buffer, buf.byteOffset, buf.byteLength);
  if (crc16(buf, 46) !== dv.getUint16(46, true)) return null;
  return { bands: buf.subarray(8, 24), rms: buf[24], beatPulse: buf[25], bpm: buf[39] };
}

export function packRecState(recState, thresholdDb) {
  const buf = new Uint8Array(6);
  buf[0] = PKT_MAGIC_0;
  buf[1] = PKT_MAGIC_1;
  buf[2] = PKT_VERSION;
  buf[3] = PKT_TYPE.REC_STATE;
  buf[4] = recState & 0xff;
  buf[5] = (Math.max(-96, Math.min(0, Math.round(thresholdDb))) & 0xff);
  return buf;
}

export function packWifiCreds(ssid, pass = '') {
  const enc = new TextEncoder();
  const s = enc.encode(String(ssid || '')).subarray(0, 32);
  const p = enc.encode(String(pass || '')).subarray(0, 63);
  const n = 6 + s.length + p.length;
  const buf = new Uint8Array(n + 2);
  buf[0] = PKT_MAGIC_0;
  buf[1] = PKT_MAGIC_1;
  buf[2] = PKT_VERSION;
  buf[3] = PKT_TYPE.WIFI_PROVISION;
  buf[4] = s.length;
  buf[5] = p.length;
  buf.set(s, 6);
  buf.set(p, 6 + s.length);
  new DataView(buf.buffer).setUint16(n, crc16(buf, n), true);
  return buf;
}

// Pack 4-byte header + 128-byte viz_user_preset_t (total 132 bytes)
export function packUserPreset(p) {
  const buf = new Uint8Array(132);
  const dv = new DataView(buf.buffer);
  buf[0] = PKT_MAGIC_0;
  buf[1] = PKT_MAGIC_1;
  buf[2] = PKT_VERSION;
  buf[3] = PKT_TYPE.PRESET_PUSH;

  const off = 4;
  dv.setUint32(off + 0, PRESET_MAGIC, true);
  buf[off + 4] = 1; // version
  buf[off + 5] = (p.slotId || 0) & 0xff;
  buf[off + 6] = (p.sceneId || 0) & 0xff;
  buf[off + 7] = (p.paletteId ?? 0x80) & 0xff;
  for (let i = 0; i < 8; i++) buf[off + 8 + i] = (p.params?.[i] ?? 128) & 0xff;
  buf[off + 16] = (p.flags || 0) & 0xff;
  buf[off + 17] = (p.lfoRate ?? 64) & 0xff;
  buf[off + 18] = (p.lfoDepth ?? 96) & 0xff;
  buf[off + 19] = (p.lfoTargetMask ?? 0x05) & 0xff;
  for (let i = 0; i < 8; i++) buf[off + 20 + i] = (p.paramMap?.[i] ?? i) & 0xff;
  for (let i = 0; i < 8; i++) buf[off + 28 + i] = (p.modCurve?.[i] ?? (i * 36)) & 0xff;
  for (let i = 0; i < 16; i++) dv.setUint16(off + 36 + i * 2, (p.customPal?.[i] ?? 0) & 0xffff, true);
  const name = (p.name || 'USER PRESET').slice(0, 23);
  for (let i = 0; i < name.length; i++) buf[off + 68 + i] = name.charCodeAt(i) & 0x7f;
  const body = buf.subarray(off, off + 126);
  dv.setUint16(off + 126, crc16(body, 126), true);
  return buf;
}

// Pack 60x60 4bpp indexed-color preview frame (~1840 bytes) for custom browser shaders
export function packPreviewFrame(width, height, paletteRgb565, indices) {
  const palN = Math.min(16, paletteRgb565.length);
  const npx = width * height;
  const packedPx = Math.ceil(npx / 2);
  const buf = new Uint8Array(8 + palN * 2 + packedPx);
  const dv = new DataView(buf.buffer);
  buf[0] = PKT_MAGIC_0;
  buf[1] = PKT_MAGIC_1;
  buf[2] = PKT_VERSION;
  buf[3] = PKT_TYPE.PREVIEW_FRAME;
  buf[4] = width;
  buf[5] = height;
  buf[6] = palN;
  buf[7] = 1; // 4bpp packed
  for (let i = 0; i < palN; i++) dv.setUint16(8 + i * 2, paletteRgb565[i], true);
  const base = 8 + palN * 2;
  for (let i = 0; i < npx; i += 2) {
    const hi = (indices[i] || 0) & 0x0f;
    const lo = ((i + 1 < npx ? indices[i + 1] : 0) || 0) & 0x0f;
    buf[base + (i >> 1)] = (hi << 4) | lo;
  }
  return buf;
}

// 7-bit SysEx encoding matching src/core/protocol.c
export function sysexEncode(raw) {
  const out = [0xf0, 0x7d, 0x46, 0x31];
  for (let i = 0; i < raw.length; i += 7) {
    const chunk = Math.min(7, raw.length - i);
    let msbs = 0;
    for (let j = 0; j < chunk; j++) {
      if (raw[i + j] & 0x80) msbs |= (1 << j);
    }
    out.push(msbs);
    for (let j = 0; j < chunk; j++) out.push(raw[i + j] & 0x7f);
  }
  out.push(0xf7);
  return new Uint8Array(out);
}

export function sysexDecode(sysex) {
  if (!sysex || sysex.length < 5) return null;
  if (sysex[0] !== 0xf0 || sysex[1] !== 0x7d || sysex[2] !== 0x46 || sysex[3] !== 0x31 || sysex[sysex.length - 1] !== 0xf7) {
    return null;
  }
  const out = [];
  let i = 4;
  const end = sysex.length - 1;
  while (i < end) {
    const msbs = sysex[i++];
    const chunk = Math.min(7, end - i);
    for (let j = 0; j < chunk; j++) {
      let b = sysex[i++];
      if (msbs & (1 << j)) b |= 0x80;
      out.push(b);
    }
  }
  return new Uint8Array(out);
}

// Compact shareable URL hash (#v=scene.palette.p0..p7.flags) for BBS Playground looks
export function encodeLookHash(st) {
  const nums = [
    st.sceneId & 0xff,
    st.paletteId & 0xff,
    ...Array.from({ length: 8 }, (_, i) => (st.params?.[i] ?? 0) & 0xff),
    (st.flags ?? 0) & 0xff,
  ];
  return `#v=${nums.join('.')}`;
}

export function decodeLookHash(hash) {
  const m = String(hash || '').match(/(?:^|[#&])v=([0-9.]+)/);
  if (!m) return null;
  const parts = m[1].split('.').map(Number);
  if (parts.length !== 11 || parts.some((n) => !Number.isInteger(n) || n < 0 || n > 255)) return null;
  return { sceneId: parts[0], paletteId: parts[1], params: parts.slice(2, 10), flags: parts[10] };
}
