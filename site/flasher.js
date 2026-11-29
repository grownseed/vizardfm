// VizardFM In-Browser WebMIDI Firmware Flasher (.fwsc)
// Implements the M-UPGRADE USB-MIDI SysEx protocol (classic + fast 4 KiB sector-diff mode)
// compatible with M-VAVE FM-1 stock firmware, Felucca-BSP / VizardFM, and m-bootloader.
// Protocol reference: hugelton/felucca-bsp tools/fm1_install.py (MPL-2.0).

export const HS_QUERY = new Uint8Array([0xF0, 0x00, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7]);
export const HS_FULL  = new Uint8Array([0xF0, 0x00, 0x32, 0x45, 0x08, 0x00, 0x00, 0x40, 0x00, 0x7E, 0x01, 0xF7]);
export const UPGRADE  = new Uint8Array([0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7]);

export const FINISH_CHECK = 0xE0000000;
export const FINISH_WRITE = 0xF0000000;
export const TABLE_START  = 0xD0000000;
export const TABLE_END    = 0xE0000000;
export const MAXDATA      = 512;
export const FAST_CMD     = 0x31;
export const CHECK_CMD    = 0x32;
export const FAST_CHUNK   = 4096;
export const BLOCKS       = 20;
export const BLK          = 0x30;
export const KEEP         = 0x2F;
export const LOADER_MARK  = 'FELUCCA-LOADER-1';
export const STOCK_V15_SHA256 = 'db1642b2b6fa5c2cccb11ffd13878068bb28601678d3644049f99dc40e7edb8a';

const PORT_RE = /fm-?1|felucca|vizard|ota|composite|sinco|usb-midi/i;
const THROUGH_RE = /midi through/i;

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

// ---- Wire format: 7-bit bitstream packing, framing, CRCs ----

export function pack7(data) {
  const out = [];
  let acc = 0;
  let nb = 0;
  for (let i = 0; i < data.length; i++) {
    acc |= (data[i] & 0xFF) << nb;
    nb += 8;
    while (nb >= 7) {
      out.push(acc & 0x7F);
      acc >>>= 7;
      nb -= 7;
    }
  }
  if (nb > 0) out.push(acc & 0x7F);
  return new Uint8Array(out);
}

export function unpack7(s) {
  const out = [];
  let acc = 0;
  let nb = 0;
  for (let i = 0; i < s.length; i++) {
    acc |= (s[i] & 0x7F) << nb;
    nb += 7;
    while (nb >= 8) {
      out.push(acc & 0xFF);
      acc >>>= 8;
      nb -= 8;
    }
  }
  return new Uint8Array(out);
}

export function crc16Xmodem(data, init = 0) {
  let c = init & 0xFFFF;
  for (let i = 0; i < data.length; i++) {
    c ^= (data[i] & 0xFF) << 8;
    for (let b = 0; b < 8; b++) {
      c = (c & 0x8000) ? (((c << 1) ^ 0x1021) & 0xFFFF) : ((c << 1) & 0xFFFF);
    }
  }
  return c;
}

const CRC32_TABLE = (() => {
  const t = new Uint32Array(256);
  for (let i = 0; i < 256; i++) {
    let c = i;
    for (let k = 0; k < 8; k++) c = (c & 1) ? (0xEDB88320 ^ (c >>> 1)) : (c >>> 1);
    t[i] = c >>> 0;
  }
  return t;
})();

export function crc32(data) {
  let c = 0xFFFFFFFF;
  for (let i = 0; i < data.length; i++) {
    c = CRC32_TABLE[(c ^ data[i]) & 0xFF] ^ (c >>> 8);
  }
  return (c ^ 0xFFFFFFFF) >>> 0;
}

export function sectorTable(image, off, count) {
  const out = new Uint8Array(count * 6);
  const dv = new DataView(out.buffer);
  for (let k = 0; k < count; k++) {
    const start = off + k * FAST_CHUNK;
    const sec = image.subarray(start, start + FAST_CHUNK);
    dv.setUint16(k * 6, crc16Xmodem(sec, 0), true);
    dv.setUint32(k * 6 + 2, crc32(sec), true);
  }
  return out;
}

export function buildFrame(cmd, body) {
  const n = body.length;
  const u = new Uint8Array(7 + n);
  u[0] = 0x00; u[1] = 0x59; u[2] = cmd & 0xFF;
  u[3] = n & 0xFF; u[4] = (n >>> 8) & 0xFF; u[5] = (n >>> 16) & 0xFF;
  let sum = 0;
  for (let i = 0; i < n; i++) { u[6 + i] = body[i]; sum += body[i]; }
  u[6 + n] = (~sum) & 0xFF;
  const packed = pack7(u);
  const pkt = new Uint8Array(packed.length + 2);
  pkt[0] = 0xF0;
  pkt.set(packed, 1);
  pkt[pkt.length - 1] = 0xF7;
  return pkt;
}

export const FAST_HELLO = buildFrame(FAST_CMD, new Uint8Array([1, FAST_CHUNK & 0xFF, (FAST_CHUNK >>> 8) & 0xFF]));

export function buildResponse(addr, data, fl = 0) {
  const n = data.length;
  const lenField = n + 8;
  const body = new Uint8Array(15 + n);
  body[0] = 0x00; body[1] = 0x59; body[2] = 0x30;
  body[3] = lenField & 0xFF; body[4] = (lenField >>> 8) & 0xFF; body[5] = 0;
  body[6] = fl & 0xFF;
  body[7]  = addr & 0xFF;
  body[8]  = (addr >>> 8) & 0xFF;
  body[9]  = (addr >>> 16) & 0xFF;
  body[10] = (addr >>> 24) & 0xFF;
  body[11] = n & 0xFF;
  body[12] = (n >>> 8) & 0xFF;
  body[13] = 0;
  body.set(data, 14);
  let sum = 0;
  for (let i = 6; i < 14 + n; i++) sum += body[i];
  body[14 + n] = (~sum) & 0xFF;
  const packed = pack7(body);
  const pkt = new Uint8Array(packed.length + 2);
  pkt[0] = 0xF0;
  pkt.set(packed, 1);
  pkt[pkt.length - 1] = 0xF7;
  return pkt;
}

export function parseFrame(pkt) {
  if (!pkt || pkt.length < 2 || pkt[0] !== 0xF0 || pkt[pkt.length - 1] !== 0xF7) return null;
  const u = unpack7(pkt.subarray(1, pkt.length - 1));
  if (u.length < 7 || u[0] !== 0x00 || u[1] !== 0x59) return null;
  const n = u[3] | (u[4] << 8) | (u[5] << 16);
  if (u.length !== 7 + n) return null;
  let sum = 0;
  for (let i = 6; i < 6 + n; i++) sum += u[i];
  if (((~sum) & 0xFF) !== u[6 + n]) return null;
  return { cmd: u[2], body: u.subarray(6, 6 + n) };
}

export function parseRequest(pkt) {
  if (!pkt || pkt.length < 2 || pkt[0] !== 0xF0 || pkt[pkt.length - 1] !== 0xF7) return null;
  const u = unpack7(pkt.subarray(1, pkt.length - 1));
  if (u.length !== 15 || u[0] !== 0x00 || u[1] !== 0x59 || u[2] !== 0x30) return null;
  let sum = 0;
  for (let i = 6; i < 14; i++) sum += u[i];
  if (((~sum) & 0xFF) !== u[14]) return null;
  const addr = (u[7] | (u[8] << 8) | (u[9] << 16) | (u[10] << 24)) >>> 0;
  const len = (u[11] | (u[12] << 8) | (u[13] << 16)) >>> 0;
  return { fl: u[6], addr, len };
}

export function parseIdentity(pkt) {
  if (!pkt || pkt.length < 2 || pkt[0] !== 0xF0 || pkt[pkt.length - 1] !== 0xF7) return null;
  const d = unpack7(pkt.subarray(1, pkt.length - 1));
  if (d.length !== 34 || d[0] !== 0x00 || d[1] !== 0x59 || d[2] !== 0x11) return null;
  let end = 33;
  for (let i = 6; i < 33; i++) { if (d[i] === 0) { end = i; break; } }
  let text = '';
  for (let i = 6; i < end; i++) text += String.fromCharCode(d[i]);
  const m = text.match(/^([^_]+)_(\d+)$/);
  if (!m) return null;
  const model = m[1];
  return {
    text,
    model,
    version: parseInt(m[2], 10),
    loader: model.toLowerCase().startsWith('ota-'),
  };
}

// ---- .fwsc package decoding ----

export function productOf(raw) {
  if (!raw || raw.length < BLOCKS * BLK) {
    throw new Error('Not a valid FM-1 .fwsc package (file too short)');
  }
  let out = '';
  for (let i = 0; i < BLOCKS; i++) {
    const m = raw[i * BLK + KEEP];
    if (m !== 0x7D) out += String.fromCharCode((m - i - 1) & 0xFF);
  }
  return out;
}

export function logicalImage(raw) {
  const total = BLOCKS * KEEP + (raw.length - BLOCKS * BLK);
  const out = new Uint8Array(total);
  let pos = 0;
  for (let i = 0; i < BLOCKS; i++) {
    out.set(raw.subarray(i * BLK, i * BLK + KEEP), pos);
    pos += KEEP;
  }
  out.set(raw.subarray(BLOCKS * BLK), pos);
  return out;
}

export function modelOf(text) {
  return text.split('_')[0].replace(/^ota-/i, '');
}

export function hasBytesAscii(haystack, needle) {
  const n = needle.length;
  if (n === 0 || haystack.length < n) return false;
  const first = needle.charCodeAt(0);
  outer: for (let i = 0; i <= haystack.length - n; i++) {
    if (haystack[i] !== first) continue;
    for (let j = 1; j < n; j++) {
      if (haystack[i + j] !== needle.charCodeAt(j)) continue outer;
    }
    return true;
  }
  return false;
}

export async function sha256Hex(bytes) {
  const digest = await crypto.subtle.digest('SHA-256', bytes);
  return Array.from(new Uint8Array(digest), (b) => b.toString(16).padStart(2, '0')).join('');
}

export async function parsePackage(rawBytes, { force = false } = {}) {
  const raw = rawBytes instanceof Uint8Array ? rawBytes : new Uint8Array(rawBytes);
  const product = productOf(raw);
  if (!/^[^_]+_\d+$/.test(product)) {
    throw new Error(`Not a valid FM-1 .fwsc package (identity: "${product}")`);
  }
  const hasLoader = hasBytesAscii(raw, LOADER_MARK);
  const hash = await sha256Hex(raw);
  const isStockV15 = hash === STOCK_V15_SHA256;
  if (!hasLoader && !isStockV15 && !force) {
    throw new Error('This .fwsc lacks the felucca-bsp update loader marker (only VizardFM / Felucca packages and unmodified official M-VAVE FM-1 V15 are accepted).');
  }
  return {
    product,
    model: modelOf(product),
    image: logicalImage(raw),
    hasLoader,
    isStockV15,
    sha256: hash,
    rawSize: raw.length,
  };
}

// ---- WebMIDI Transport & M-UPGRADE Installer ----

class WebMidiLink {
  constructor(inp, out) {
    this.inp = inp;
    this.out = out;
    this.name = inp.name || inp.id || 'MIDI';
    this.queue = [];
    this.waiters = [];
    this._onMsg = (ev) => {
      const d = ev.data;
      if (!d || d.length < 2 || d[0] !== 0xF0 || d[d.length - 1] !== 0xF7) return;
      const pkt = new Uint8Array(d);
      if (this.waiters.length) {
        const w = this.waiters.shift();
        clearTimeout(w.timer);
        w.resolve(pkt);
      } else {
        this.queue.push(pkt);
      }
    };
  }

  async open() {
    if (typeof this.inp.open === 'function') await this.inp.open();
    if (typeof this.out.open === 'function') await this.out.open();
    this.inp.addEventListener('midimessage', this._onMsg);
    await sleep(250);
  }

  get lost() {
    return this.inp.state === 'disconnected' || this.out.state === 'disconnected';
  }

  drain() {
    this.queue.length = 0;
  }

  send(pkt) {
    try {
      if (this.lost) return false;
      this.out.send(pkt);
      return true;
    } catch {
      return false;
    }
  }

  read(timeoutMs) {
    if (this.queue.length) return Promise.resolve(this.queue.shift());
    if (timeoutMs <= 0) return Promise.resolve(null);
    return new Promise((resolve) => {
      const w = { resolve, timer: null };
      w.timer = setTimeout(() => {
        const idx = this.waiters.indexOf(w);
        if (idx >= 0) this.waiters.splice(idx, 1);
        resolve(null);
      }, timeoutMs);
      this.waiters.push(w);
    });
  }

  async close() {
    try { this.inp.removeEventListener('midimessage', this._onMsg); } catch {}
    while (this.waiters.length) {
      const w = this.waiters.shift();
      clearTimeout(w.timer);
      w.resolve(null);
    }
    await sleep(100);
    await Promise.allSettled([
      typeof this.inp.close === 'function' ? this.inp.close() : Promise.resolve(),
      typeof this.out.close === 'function' ? this.out.close() : Promise.resolve(),
    ]);
  }
}

function pairOutput(inPort, outputs) {
  const name = inPort.name || '';
  const exact = outputs.find((o) => o.name === name);
  if (exact) return exact;
  const base = name.replace(/\s+\d+$/, '');
  const same = outputs.filter((o) => (o.name || '').replace(/\s+\d+$/, '') === base);
  if (same.length === 1) return same[0];
  return outputs.length === 1 ? outputs[0] : null;
}

const SUCCESS_BYTES = new Uint8Array([0x73, 0x75, 0x63, 0x63, 0x65, 0x73, 0x73, 0x00]); // "success\0"

export class WebMidiFm1Flasher {
  constructor() {
    this.access = null;
  }

  static isSupported() {
    return typeof navigator !== 'undefined' && typeof navigator.requestMIDIAccess === 'function';
  }

  async ensureAccess() {
    if (!WebMidiFm1Flasher.isSupported()) {
      throw new Error('WebMIDI is not supported in this browser. Please use Chrome, Edge, Brave, or Opera over HTTPS.');
    }
    if (!this.access) {
      try {
        this.access = await navigator.requestMIDIAccess({ sysex: true });
      } catch (err) {
        throw new Error(`WebMIDI SysEx permission denied or unavailable (${err?.message || err}). Allow MIDI SysEx access for this site and retry.`);
      }
    }
    return this.access;
  }

  listCandidatePairs() {
    if (!this.access) return [];
    const ins = Array.from(this.access.inputs.values()).filter((p) => p.state === 'connected' && !THROUGH_RE.test(p.name || ''));
    const outs = Array.from(this.access.outputs.values()).filter((p) => p.state === 'connected' && !THROUGH_RE.test(p.name || ''));
    const matched = ins.filter((p) => PORT_RE.test(p.name || ''));
    const list = matched.length ? matched : ins;
    const pairs = [];
    for (const inp of list) {
      const out = pairOutput(inp, outs);
      if (out) pairs.push({ inp, out });
    }
    return pairs;
  }

  async ask(link, query, timeoutMs) {
    if (!link.send(query)) return false;
    const end = performance.now() + timeoutMs;
    while (true) {
      const left = end - performance.now();
      if (left <= 0) break;
      const p = await link.read(left);
      if (!p) break;
      const ident = parseIdentity(p);
      if (ident) return ident;
    }
    return null;
  }

  async handshake(link, tries = 3) {
    link.drain();
    for (let i = 0; i < tries; i++) {
      const ident = await this.ask(link, HS_QUERY, 900);
      if (ident === false) return null;
      if (!ident) continue;
      if (ident.loader || !/^[^_]+_\d{3}$/.test(ident.text)) return ident;
      const full = await this.ask(link, HS_FULL, 550);
      return (full && full.model === ident.model && full.text.startsWith(ident.text)) ? full : ident;
    }
    return null;
  }

  async findDevice(wantFn = null) {
    await this.ensureAccess();
    const pairs = this.listCandidatePairs();
    for (const { inp, out } of pairs) {
      const link = new WebMidiLink(inp, out);
      try {
        await link.open();
        const ident = await this.handshake(link, 2);
        if (ident && (!wantFn || wantFn(ident))) {
          return { link, id: ident, name: link.name };
        }
      } catch {}
      await link.close();
    }
    return null;
  }

  async waitForDevice(wantFn, timeoutMs) {
    const end = performance.now() + timeoutMs;
    while (performance.now() < end) {
      const dev = await this.findDevice(wantFn);
      if (dev) return dev;
      await sleep(850);
    }
    return null;
  }

  async detect() {
    const dev = await this.findDevice();
    if (!dev) {
      const ports = this.access ? Array.from(this.access.inputs.values()).map((p) => p.name).filter(Boolean) : [];
      throw new Error(`No FM-1 answered handshake. Check your USB data cable and close other MIDI apps. Seen MIDI ports: ${ports.length ? ports.join(', ') : '(none)'}`);
    }
    await dev.link.close();
    return { id: dev.id, portName: dev.name };
  }

  async fastHello(link) {
    link.drain();
    if (!link.send(FAST_HELLO)) return false;
    const end = performance.now() + 500;
    while (true) {
      const left = end - performance.now();
      if (left <= 0) break;
      const p = await link.read(left);
      if (!p) break;
      const f = parseFrame(p);
      if (f && f.cmd === FAST_CMD && f.body.length === 3 && f.body[0] === 1) {
        const chunk = f.body[1] | (f.body[2] << 8);
        if (chunk >= FAST_CHUNK) return true;
      }
    }
    return false;
  }

  async serve(link, image, finishAddr, idleMs, onProgress, { loader = false, fast = false, onChecked = null } = {}) {
    let served = 0;
    let last = performance.now();
    while (true) {
      const pkt = await link.read(800);
      if (!pkt) {
        if (link.lost) return { served, finished: false, lost: true };
        if (performance.now() - last > idleMs) return { served, finished: false, lost: false };
        continue;
      }
      const r = parseRequest(pkt);
      if (!r) {
        if (loader && onChecked) {
          const f = parseFrame(pkt);
          if (f && f.cmd === CHECK_CMD && f.body.length === 4) {
            last = performance.now();
            const k = f.body[0] | (f.body[1] << 8);
            const total = f.body[2] | (f.body[3] << 8);
            onChecked(k, total);
          }
        }
        continue;
      }
      last = performance.now();
      if (r.addr === FINISH_CHECK || r.addr === FINISH_WRITE) {
        link.send(buildResponse(r.addr, SUCCESS_BYTES, 0));
        if (r.addr === finishAddr) return { served, finished: true, lost: false };
        continue;
      }
      let data;
      if (loader && r.addr >= TABLE_START && r.addr < TABLE_END) {
        const off = r.addr - TABLE_START;
        const count = Math.floor(r.len / 6);
        if (r.len === 0 || (r.len % 6) !== 0 || r.len > FAST_CHUNK || off + count * FAST_CHUNK > image.length) {
          throw new Error(`Device requested invalid sector table range (${off.toString(16)} / ${r.len} B)`);
        }
        data = sectorTable(image, off, count);
      } else {
        const maxLen = loader ? FAST_CHUNK : MAXDATA;
        if (r.len > maxLen || r.addr + r.len > image.length) {
          throw new Error(`Device requested out-of-bounds read (0x${r.addr.toString(16)} + ${r.len})`);
        }
        data = image.subarray(r.addr, r.addr + r.len);
      }
      if (!fast) await sleep(10);
      if (!link.send(buildResponse(r.addr, data, r.fl))) {
        return { served, finished: false, lost: true };
      }
      served++;
      onProgress(served, r.addr, r.len);
    }
  }

  // Default to classic 512-byte mode over WebMIDI: Linux ALSA sequencer / PipeWire
  // (used by Chromium WebMIDI) silently drops 4.7 KiB fast-mode SysEx bursts at ~3%.
  async install(rawBytes, { onStep = () => {}, onLog = () => {}, classic = true, force = false } = {}) {
    const pkg = await parsePackage(rawBytes, { force });
    onLog(`Package verified: ${pkg.product} (${(pkg.rawSize / 1024).toFixed(1)} KiB, SHA-256 ${pkg.sha256.slice(0, 12)}…)`);

    onStep('detect', 2, 'Searching for FM-1 over USB-MIDI…');
    const dev = await this.findDevice();
    if (!dev) {
      throw new Error('FM-1 not found. Connect via a USB data cable, close any DAW/MIDI apps, and retry.');
    }
    onLog(`Connected: ${dev.id.text} on "${dev.name}"${dev.id.loader ? ' (already in update mode)' : ''}`);

    if (modelOf(dev.id.text) !== pkg.model) {
      await dev.link.close();
      throw new Error(`Model mismatch: device is ${dev.id.text}, package is for ${pkg.product}`);
    }

    // Step 1: Check package & enter update loader (skipped if already in loader mode)
    let ota = dev;
    if (!dev.id.loader) {
      onStep('check', 8, `Validating package on ${dev.id.text}…`);
      onLog(`Step 1/3: Sending M-UPGRADE command to ${dev.id.text}…`);
      dev.link.send(UPGRADE);
      await sleep(1800);
      const res = await this.serve(dev.link, pkg.image, FINISH_CHECK, 10000, (k) => {
        onStep('check', Math.min(20, 8 + Math.floor(k / 3)), `Verifying package (${k} reads)…`);
      });
      await dev.link.close();
      if (!res.finished) {
        throw new Error(`FM-1 ${res.lost ? 'disconnected' : 'stopped responding'} during package check after ${res.served} reads. Nothing was written.`);
      }
      onStep('loader', 24, 'Rebooting FM-1 into update loader…');
      onLog('Package check passed — waiting for FM-1 update loader to enumerate…');
      await sleep(2800);
      ota = await this.waitForDevice((id) => id.loader, 30000);
      if (!ota) {
        throw new Error('Update loader did not appear within 30s. Replug the USB cable and click Flash again (the FM-1 stays in update mode until finished).');
      }
      onLog(`Update loader ready: ${ota.id.text} on "${ota.name}"`);
    }

    // Step 2: Write firmware (classic 512 B SysEx by default for WebMIDI compatibility)
    const allowFast = !classic && pkg.hasLoader;
    const fast = allowFast ? await this.fastHello(ota.link) : false;
    onLog(fast
      ? 'Step 2/3: Fast sector-diff install active (4 KiB chunks, skips unchanged flash sectors)'
      : 'Step 2/3: Classic M-UPGRADE install active (512 B WebMIDI-safe SysEx frames)');
    onStep('write', 26, fast ? 'Writing changed sectors (fast mode)…' : 'Writing firmware…');

    let barPct = 0;
    let tableOff = null;
    let tableCount = 0;
    let classicBytes = 0;
    const classicTotal = Math.max(pkg.image.length, pkg.image.length * 2 - 0x8000);
    const pushWritePct = (pct) => {
      if (pct > barPct) {
        barPct = pct;
        onStep('write', 26 + Math.round(barPct * 0.68), `Writing flash… ${barPct}% (do NOT unplug!)`);
      }
    };

    ota.link.send(UPGRADE);
    await sleep(fast ? 60 : 1800);
    const wres = await this.serve(
      ota.link,
      pkg.image,
      FINISH_WRITE,
      180000,
      (_k, addr, n) => {
        if (addr >= TABLE_START && addr < TABLE_END) {
          tableOff = addr - TABLE_START;
          tableCount = Math.floor(n / 6);
        } else if (tableOff !== null && tableCount > 0 && addr >= tableOff) {
          pushWritePct(Math.min(99, Math.floor(((Math.floor((addr - tableOff) / FAST_CHUNK) + 1) * 100) / tableCount)));
        } else {
          classicBytes += n;
          pushWritePct(Math.min(99, Math.floor((classicBytes * 100) / classicTotal)));
        }
      },
      {
        loader: true,
        fast,
        onChecked: (k, total) => {
          if (total > 0) pushWritePct(Math.min(99, Math.floor((k * 100) / total)));
        },
      },
    );
    await ota.link.close();
    if (!wres.finished) {
      throw new Error(`Update loader ${wres.lost ? 'disconnected' : 'timed out'} after ${wres.served} reads. Replug USB and run Flash again to resume.`);
    }

    // Step 3: Reboot & verify installed identity
    onStep('reboot', 96, 'Flash complete! Rebooting FM-1 & verifying…');
    onLog('Step 3/3: Flash write complete — waiting for FM-1 to restart…');
    await sleep(3000);
    const back = await this.waitForDevice((id) => !id.loader, 40000);
    if (!back) {
      throw new Error('Firmware written, but FM-1 did not re-enumerate within 40s. Try power-cycling your FM-1.');
    }
    await back.link.close();
    const idOk = back.id.text === pkg.product ||
      (/^[^_]+_\d{3}$/.test(back.id.text) && pkg.product.startsWith(back.id.text));
    if (!idOk) {
      throw new Error(`Written, but FM-1 reported "${back.id.text}" instead of "${pkg.product}".`);
    }
    onStep('done', 100, `Installed ${back.id.text} successfully!`);
    onLog(`Verified: FM-1 is now running ${back.id.text}.`);
    return back.id;
  }
}
