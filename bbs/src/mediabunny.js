// Self-hosted Mediabunny-compatible WebCodecs MP4 Recorder & ISO BMFF Muxer
// Exposes Output, Mp4OutputFormat, CanvasSource (H.264 @ 60fps / 12 Mbps),
// AudioSampleSource (AAC @ 192 kbps), BufferTarget, and StreamTarget (showSaveFilePicker).

const u32 = (v) => new Uint8Array([(v >>> 24) & 255, (v >>> 16) & 255, (v >>> 8) & 255, v & 255]);
const u16 = (v) => new Uint8Array([(v >>> 8) & 255, v & 255]);
const str4 = (s) => new Uint8Array([s.charCodeAt(0), s.charCodeAt(1), s.charCodeAt(2), s.charCodeAt(3)]);

function concatBytes(parts) {
  let total = 0;
  for (const p of parts) total += p.length;
  const out = new Uint8Array(total);
  let off = 0;
  for (const p of parts) {
    out.set(p, off);
    off += p.length;
  }
  return out;
}

function box(type, ...payloads) {
  const body = concatBytes(payloads);
  return concatBytes([u32(8 + body.length), str4(type), body]);
}

function fullBox(type, version, flags, ...payloads) {
  const hdr = new Uint8Array([version & 255, (flags >>> 16) & 255, (flags >>> 8) & 255, flags & 255]);
  return box(type, hdr, ...payloads);
}

export class BufferTarget {
  constructor() {
    this.buffer = null;
  }
  async write(bytes) {
    this.buffer = bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength);
  }
}

export class StreamTarget {
  constructor(writableStream) {
    this.writable = writableStream;
  }
  async write(bytes) {
    if (!this.writable) return;
    const writer = this.writable.getWriter();
    await writer.write(bytes);
    await writer.close();
  }
}

export class Mp4OutputFormat {
  constructor(opts = {}) {
    this.fastStart = opts.fastStart ?? 'in-memory';
  }
}

export class CanvasSource {
  constructor(canvas, opts = {}) {
    this.canvas = canvas;
    this.codec = opts.codec || 'avc';
    this.bitrate = opts.bitrate || 12_000_000; // 12 Mbps default per spec
    this.fps = opts.fps || 60;
    this.encoder = null;
    this.chunks = [];
    this.avcC = null;
    this.width = 0;
    this.height = 0;
    this.stage = null;
    this.err = null;
  }

  async init() {
    this.width = Math.max(2, Math.floor(this.canvas.width / 2) * 2);
    this.height = Math.max(2, Math.floor(this.canvas.height / 2) * 2);
    this.chunks = [];
    this.avcC = null;
    this.stage = null;
    this.err = null;
    if (typeof VideoEncoder === 'undefined') {
      throw new Error('WebCodecs VideoEncoder unavailable');
    }
    const px = this.width * this.height;
    const lvl = px > 2_097_152 ? '33' : (px > 921_600 ? '2a' : '28');
    let cfg = null;
    for (const prof of ['6400', '4d00', '42e0', '4200']) {
      for (const fps of [this.fps, 30]) {
        const cand = {
          codec: `avc1.${prof}${lvl}`,
          width: this.width,
          height: this.height,
          bitrate: this.bitrate,
          framerate: fps,
          avc: { format: 'avc' },
        };
        try {
          const sup = VideoEncoder.isConfigSupported ? await VideoEncoder.isConfigSupported(cand) : { supported: true };
          if (sup?.supported) { cfg = cand; break; }
        } catch {}
      }
      if (cfg) break;
    }
    if (!cfg) throw new Error('No supported WebCodecs H.264 profile');
    this.fps = cfg.framerate;
    this.encoder = new VideoEncoder({
      output: (chunk, meta) => {
        if (meta?.decoderConfig?.description && !this.avcC) {
          this.avcC = new Uint8Array(meta.decoderConfig.description);
        }
        const data = new Uint8Array(chunk.byteLength);
        chunk.copyTo(data);
        this.chunks.push({
          data,
          timestampUs: chunk.timestamp,
          durationUs: chunk.duration || Math.round(1_000_000 / this.fps),
          isKey: chunk.type === 'key',
        });
      },
      error: (e) => { this.err = e; console.error('[Mediabunny VideoEncoder]', e); },
    });
    this.encoder.configure(cfg);
  }

  add(timestampSec, durationSec, keyFrame = false) {
    if (!this.encoder || this.encoder.state !== 'configured') return;
    if (this.encoder.encodeQueueSize > 8) return; // Backpressure guard
    let src = this.canvas;
    if (src.width !== this.width || src.height !== this.height) {
      if (!this.stage) {
        this.stage = document.createElement('canvas');
        this.stage.width = this.width;
        this.stage.height = this.height;
      }
      this.stage.getContext('2d').drawImage(src, 0, 0, this.width, this.height);
      src = this.stage;
    }
    const frame = new VideoFrame(src, {
      timestamp: Math.round(timestampSec * 1_000_000),
      duration: Math.round(durationSec * 1_000_000),
    });
    this.encoder.encode(frame, { keyFrame });
    frame.close();
  }

  async flush() {
    if (this.encoder && this.encoder.state === 'configured') {
      await this.encoder.flush();
      this.encoder.close();
    }
    this.encoder = null;
  }
}

export class AudioSampleSource {
  constructor(opts = {}) {
    this.codec = opts.codec || 'aac';
    this.bitrate = opts.bitrate || 192_000; // 192 kbps AAC default per spec
    this.sampleRate = opts.sampleRate || 48000;
    this.numberOfChannels = opts.numberOfChannels || 2;
    this.encoder = null;
    this.chunks = [];
    this.audioSpecificConfig = null;
  }

  async init() {
    this.chunks = [];
    this.audioSpecificConfig = null;
    if (typeof AudioEncoder === 'undefined') return;
    const cfg = {
      codec: 'mp4a.40.2',
      sampleRate: this.sampleRate,
      numberOfChannels: this.numberOfChannels,
      bitrate: this.bitrate,
    };
    try {
      const sup = AudioEncoder.isConfigSupported ? await AudioEncoder.isConfigSupported(cfg) : { supported: true };
      if (!sup?.supported) return;
    } catch { return; }
    this.encoder = new AudioEncoder({
      output: (chunk, meta) => {
        if (meta?.decoderConfig?.description && !this.audioSpecificConfig) {
          this.audioSpecificConfig = new Uint8Array(meta.decoderConfig.description);
        }
        const data = new Uint8Array(chunk.byteLength);
        chunk.copyTo(data);
        this.chunks.push({
          data,
          timestampUs: chunk.timestamp,
          durationUs: chunk.duration || Math.round((1024 * 1_000_000) / this.sampleRate),
        });
      },
      error: (e) => console.error('[Mediabunny AudioEncoder]', e),
    });
    this.encoder.configure(cfg);
  }

  addAudioData(audioData) {
    if (this.encoder && this.encoder.state === 'configured') {
      this.encoder.encode(audioData);
    }
    audioData.close();
  }

  addPlanarFloat32(left, right, timestampUs) {
    if (!this.encoder || this.encoder.state !== 'configured' || typeof AudioData === 'undefined') return;
    const frames = left.length;
    const planar = new Float32Array(frames * 2);
    planar.set(left, 0);
    planar.set(right || left, frames);
    const ad = new AudioData({
      format: 'f32-planar',
      sampleRate: this.sampleRate,
      numberOfFrames: frames,
      numberOfChannels: 2,
      timestamp: Math.round(timestampUs),
      data: planar,
    });
    this.addAudioData(ad);
  }

  async flush() {
    if (this.encoder && this.encoder.state === 'configured') {
      await this.encoder.flush();
      this.encoder.close();
    }
    this.encoder = null;
  }
}

function buildEsds(asc) {
  const cfg = asc && asc.length ? asc : new Uint8Array([0x11, 0x90]); // AAC-LC 48kHz stereo
  const decSpecific = new Uint8Array([0x05, cfg.length, ...cfg]);
  const decConfig = concatBytes([
    new Uint8Array([0x04, 13 + decSpecific.length, 0x40, 0x15, 0x00, 0x00, 0x00]),
    u32(192000),
    u32(192000),
    decSpecific,
  ]);
  const slConfig = new Uint8Array([0x06, 0x01, 0x02]);
  const esDesc = concatBytes([
    new Uint8Array([0x03, 3 + decConfig.length + slConfig.length, 0x00, 0x02, 0x00]),
    decConfig,
    slConfig,
  ]);
  return fullBox('esds', 0, 0, esDesc);
}

function buildTrak({ trackId, isVideo, timescale, duration, width, height, sampleRate, channels, chunks, avcC, asc, mdatOffset }) {
  const sttsEntries = [];
  for (const c of chunks) {
    const dur = Math.max(1, Math.round((c.durationUs * timescale) / 1_000_000));
    if (sttsEntries.length && sttsEntries[sttsEntries.length - 1].dur === dur) {
      sttsEntries[sttsEntries.length - 1].count++;
    } else {
      sttsEntries.push({ count: 1, dur });
    }
  }
  const sttsParts = [u32(sttsEntries.length)];
  for (const e of sttsEntries) sttsParts.push(u32(e.count), u32(e.dur));
  const stts = fullBox('stts', 0, 0, ...sttsParts);

  const stszParts = [u32(0), u32(chunks.length)];
  for (const c of chunks) stszParts.push(u32(c.data.length));
  const stsz = fullBox('stsz', 0, 0, ...stszParts);

  const stsc = fullBox('stsc', 0, 0, u32(1), u32(1), u32(1), u32(1));
  const stcoParts = [u32(chunks.length)];
  let cursor = mdatOffset;
  for (const c of chunks) {
    stcoParts.push(u32(cursor));
    cursor += c.data.length;
  }
  const stco = fullBox('stco', 0, 0, ...stcoParts);

  let stss = new Uint8Array(0);
  if (isVideo) {
    const keys = [];
    chunks.forEach((c, i) => { if (c.isKey) keys.push(i + 1); });
    if (keys.length === 0 && chunks.length > 0) keys.push(1);
    const parts = [u32(keys.length), ...keys.map(u32)];
    stss = fullBox('stss', 0, 0, ...parts);
  }

  let sampleEntry;
  if (isVideo) {
    const avcBox = box('avcC', avcC || new Uint8Array([1, 0x64, 0x00, 0x28, 0xff, 0xe1, 0, 0, 0x01, 0, 0]));
    sampleEntry = box(
      'avc1',
      new Uint8Array(6), u16(1), new Uint8Array(16),
      u16(width), u16(height),
      u32(0x00480000), u32(0x00480000), u32(0), u16(1),
      new Uint8Array(32), u16(0x0018), u16(0xffff),
      avcBox,
    );
  } else {
    sampleEntry = box(
      'mp4a',
      new Uint8Array(6), u16(1), new Uint8Array(8),
      u16(channels), u16(16), u16(0), u16(0),
      u32((sampleRate & 0xffff) << 16),
      buildEsds(asc),
    );
  }

  const stsd = fullBox('stsd', 0, 0, u32(1), sampleEntry);
  const stbl = box('stbl', stsd, stts, stss, stsc, stsz, stco);
  const dref = fullBox('dref', 0, 0, u32(1), fullBox('url ', 0, 1));
  const dinf = box('dinf', dref);
  const mediaHdr = isVideo ? fullBox('vmhd', 0, 1, new Uint8Array(8)) : fullBox('smhd', 0, 0, new Uint8Array(4));
  const minf = box('minf', mediaHdr, dinf, stbl);
  const hdlr = fullBox('hdlr', 0, 0, u32(0), str4(isVideo ? 'vide' : 'soun'), new Uint8Array(12), new Uint8Array([0]));
  const mdhd = fullBox('mdhd', 0, 0, u32(0), u32(0), u32(timescale), u32(duration), u16(0x55c4), u16(0));
  const mdia = box('mdia', mdhd, hdlr, minf);

  const matrix = concatBytes([u32(0x00010000), u32(0), u32(0), u32(0), u32(0x00010000), u32(0), u32(0), u32(0), u32(0x40000000)]);
  const tkhd = fullBox(
    'tkhd', 0, 3,
    u32(0), u32(0), u32(trackId), u32(0), u32(duration),
    new Uint8Array(8), u16(0), u16(0), u16(isVideo ? 0 : 0x0100), u16(0),
    matrix, u32(isVideo ? (width << 16) : 0), u32(isVideo ? (height << 16) : 0),
  );
  return box('trak', tkhd, mdia);
}

export class Output {
  constructor({ format, target }) {
    this.format = format || new Mp4OutputFormat();
    this.target = target || new BufferTarget();
    this.videoSource = null;
    this.audioSource = null;
  }

  addVideoTrack(source) {
    this.videoSource = source;
  }

  addAudioTrack(source) {
    this.audioSource = source;
  }

  async start() {
    if (this.videoSource) await this.videoSource.init();
    if (this.audioSource) await this.audioSource.init();
  }

  async finalize() {
    if (this.videoSource) await this.videoSource.flush();
    if (this.audioSource) await this.audioSource.flush();
    const mp4 = this.muxMp4();
    await this.target.write(mp4);
    return mp4;
  }

  muxMp4() {
    const ftyp = box('ftyp', str4('isom'), u32(512), str4('isom'), str4('iso2'), str4('avc1'), str4('mp41'));
    const vChunks = this.videoSource?.chunks || [];
    const aChunks = this.audioSource?.chunks || [];
    if (vChunks.length === 0 && aChunks.length === 0) {
      throw new Error(this.videoSource?.err?.message || 'No encoded video frames captured');
    }

    const mdatHeaderSize = 8;
    const videoDataOffset = ftyp.length + mdatHeaderSize;
    let videoBytes = 0;
    for (const c of vChunks) videoBytes += c.data.length;
    const audioDataOffset = videoDataOffset + videoBytes;

    const mdatParts = [...vChunks.map((c) => c.data), ...aChunks.map((c) => c.data)];
    const mdat = box('mdat', ...mdatParts);

    const movieTimescale = 1000;
    const totalUs = vChunks.reduce((s, c) => s + c.durationUs, 0) || aChunks.reduce((s, c) => s + c.durationUs, 0) || 1_000_000;
    const movieDur = Math.max(1, Math.round(totalUs / 1000));

    const traks = [];
    if (vChunks.length > 0) {
      const vScale = 90000;
      const vDur = Math.max(1, Math.round((totalUs * vScale) / 1_000_000));
      traks.push(buildTrak({
        trackId: 1,
        isVideo: true,
        timescale: vScale,
        duration: vDur,
        width: this.videoSource.width || 1280,
        height: this.videoSource.height || 720,
        chunks: vChunks,
        avcC: this.videoSource.avcC,
        mdatOffset: videoDataOffset,
      }));
    }
    if (aChunks.length > 0) {
      const aScale = this.audioSource.sampleRate || 48000;
      const aDur = Math.max(1, Math.round((totalUs * aScale) / 1_000_000));
      traks.push(buildTrak({
        trackId: 2,
        isVideo: false,
        timescale: aScale,
        duration: aDur,
        sampleRate: aScale,
        channels: this.audioSource.numberOfChannels || 2,
        chunks: aChunks,
        asc: this.audioSource.audioSpecificConfig,
        mdatOffset: audioDataOffset,
      }));
    }

    const matrix = concatBytes([u32(0x00010000), u32(0), u32(0), u32(0), u32(0x00010000), u32(0), u32(0), u32(0), u32(0x40000000)]);
    const mvhd = fullBox(
      'mvhd', 0, 0,
      u32(0), u32(0), u32(movieTimescale), u32(movieDur),
      u32(0x00010000), u16(0x0100), new Uint8Array(10),
      matrix, new Uint8Array(24), u32(3),
    );
    const moov = box('moov', mvhd, ...traks);
    return concatBytes([ftyp, mdat, moov]);
  }
}

// Auto-Record State Machine (IDLE -> ARMED -> RECORDING) per specs.md Section 7
export class AutoRecordMachine {
  constructor(opts = {}) {
    this.state = 'IDLE'; // IDLE | ARMED | RECORDING
    this.thresholdDb = opts.thresholdDb ?? -45;
    this.silenceStopSec = opts.silenceStopSec ?? 0; // 0=Off, 3, or 5
    this.silenceStartMs = null;
    this.onStart = opts.onStart || (() => {});
    this.onStop = opts.onStop || (() => {});
    this.onStateChange = opts.onStateChange || (() => {});
  }

  setState(next) {
    if (this.state !== next) {
      this.state = next;
      this.onStateChange(next);
    }
  }

  arm() {
    if (this.state === 'IDLE') {
      this.silenceStartMs = null;
      this.setState('ARMED');
    }
  }

  disarm() {
    this.silenceStartMs = null;
    if (this.state === 'RECORDING') {
      this.setState('IDLE');
      this.onStop(false);
    } else {
      this.setState('IDLE');
    }
  }

  manualToggle() {
    if (this.state === 'RECORDING') {
      this.silenceStartMs = null;
      this.setState('IDLE');
      this.onStop(false);
    } else {
      this.silenceStartMs = null;
      this.setState('RECORDING');
      this.onStart();
    }
  }

  // Called every frame (16.6ms) with live audio RMS in dBFS
  tick(rmsDb, nowMs) {
    if (this.state === 'ARMED') {
      if (rmsDb >= this.thresholdDb) {
        this.silenceStartMs = null;
        this.setState('RECORDING');
        this.onStart();
        return 'STARTED';
      }
    } else if (this.state === 'RECORDING' && this.silenceStopSec > 0) {
      if (rmsDb < this.thresholdDb - 3) {
        if (this.silenceStartMs === null) this.silenceStartMs = nowMs;
        if ((nowMs - this.silenceStartMs) >= this.silenceStopSec * 1000) {
          this.silenceStartMs = null;
          this.setState('ARMED'); // Finalize & re-arm for next take
          this.onStop(true);
          return 'AUTO_STOPPED';
        }
      } else {
        this.silenceStartMs = null;
      }
    }
    return null;
  }
}
