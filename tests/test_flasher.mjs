import assert from 'node:assert/strict';
import { webcrypto } from 'node:crypto';
import fs from 'node:fs';
if (!globalThis.crypto) globalThis.crypto = webcrypto;
import {
  pack7, unpack7, crc16Xmodem, crc32, sectorTable, buildFrame, parseFrame,
  buildResponse, parseRequest, parseIdentity, productOf, logicalImage, parsePackage,
  FAST_HELLO, FAST_CMD, FAST_CHUNK, BLOCKS, BLK, KEEP, LOADER_MARK,
} from '../site/flasher.js';

// 1. 7-bit bitstream packing roundtrip (exact match with felucca-bsp fm1_install.py)
const sample = Uint8Array.from({ length: 64 }, (_, i) => (i * 37 + 13) & 0xFF);
const p7 = pack7(sample);
for (const b of p7) assert.equal(b & 0x80, 0, 'pack7 produced high bit');
assert.deepEqual(unpack7(p7).subarray(0, sample.length), sample);

// 2. CRC16-XMODEM (poly 0x1021, init 0) & CRC-32 standard test vector "123456789"
const vec = new TextEncoder().encode('123456789');
assert.equal(crc16Xmodem(vec, 0), 0x31C3);
assert.equal(crc32(vec), 0xCBF43926);

// 3. Fast install frame (FAST_HELLO = cmd 0x31, [1, 0x00, 0x10]) & sector table
const f = parseFrame(FAST_HELLO);
assert.ok(f);
assert.equal(f.cmd, FAST_CMD);
assert.deepEqual(Array.from(f.body), [1, FAST_CHUNK & 0xFF, FAST_CHUNK >> 8]);

const img = new Uint8Array(FAST_CHUNK * 2);
img.fill(0xA5, 0, FAST_CHUNK);
img.fill(0x5A, FAST_CHUNK, FAST_CHUNK * 2);
const tbl = sectorTable(img, 0, 2);
assert.equal(tbl.length, 12);
const dv = new DataView(tbl.buffer);
assert.equal(dv.getUint16(0, true), crc16Xmodem(img.subarray(0, FAST_CHUNK), 0));
assert.equal(dv.getUint32(2, true), crc32(img.subarray(0, FAST_CHUNK)));

// 4. Request & response framing
const reqBody = new Uint8Array([0x00, 0x59, 0x30, 8, 0, 0, 0x01, 0x00, 0x10, 0x00, 0x00, 0x00, 0x02, 0x00, 0]);
let sum = 0;
for (let i = 6; i < 14; i++) sum += reqBody[i];
reqBody[14] = (~sum) & 0xFF;
const reqPkt = new Uint8Array([0xF0, ...pack7(reqBody), 0xF7]);
const req = parseRequest(reqPkt);
assert.deepEqual(req, { fl: 1, addr: 0x1000, len: 0x0200 });

const respPkt = buildResponse(0x1000, new Uint8Array([1, 2, 3, 4]), 1);
assert.equal(respPkt[0], 0xF0);
assert.equal(respPkt[respPkt.length - 1], 0xF7);

// 5. Handshake identity parsing (running firmware vs ota- update loader)
const mkId = (str) => {
  const b = new Uint8Array(34);
  b[0] = 0x00; b[1] = 0x59; b[2] = 0x11;
  for (let i = 0; i < str.length; i++) b[6 + i] = str.charCodeAt(i);
  return new Uint8Array([0xF0, ...pack7(b), 0xF7]);
};
const idRun = parseIdentity(mkId('FM-1_5891'));
assert.deepEqual(idRun, { text: 'FM-1_5891', model: 'FM-1', version: 5891, loader: false });
const idOta = parseIdentity(mkId('ota-FM-1_100'));
assert.deepEqual(idOta, { text: 'ota-FM-1_100', model: 'ota-FM-1', version: 100, loader: true });

// 6. Synthetic .fwsc package decoding & validation
const rawFwsc = new Uint8Array(BLOCKS * BLK + 64);
rawFwsc.fill(0x33);
const prod = 'FM-1_5891';
for (let i = 0; i < BLOCKS; i++) {
  rawFwsc[i * BLK + KEEP] = i < prod.length ? ((prod.charCodeAt(i) + i + 1) & 0xFF) : 0x7D;
}
const markBytes = new TextEncoder().encode(LOADER_MARK);
rawFwsc.set(markBytes, BLOCKS * BLK + 8);
assert.equal(productOf(rawFwsc), 'FM-1_5891');
const logImg = logicalImage(rawFwsc);
assert.equal(logImg.length, rawFwsc.length - BLOCKS);
const pkg = await parsePackage(rawFwsc);
assert.equal(pkg.product, 'FM-1_5891');
assert.equal(pkg.model, 'FM-1');
assert.equal(pkg.hasLoader, true);

// Reject garbage file
await assert.rejects(() => parsePackage(new Uint8Array(100)));

// 7. Verify built static site output in build/site/
const flasherSrc = fs.readFileSync('build/site/flasher.js', 'utf8');
assert.ok(flasherSrc.includes('classic = true'), 'WebMIDI flasher must default to classic 512 B mode');
assert.ok(flasherSrc.includes('this.inp.close()') && flasherSrc.includes('this.out.close()'), 'WebMidiLink.close() must close input/output ports');
const siteHtml = fs.readFileSync('build/site/index.html', 'utf8');
assert.ok(siteHtml.includes('<span class="brand-word" aria-label="VizardFM"><svg'), 'Missing VizardFM SVG logo in site');
assert.ok(siteHtml.includes('viewBox=\'0 0 120 120\''), 'Missing new D3 hat SVG favicon in site');
assert.ok(siteHtml.includes('https://github.com/jvitkauskas/m-flasher'), 'Missing M-Flasher link');
assert.ok(siteHtml.includes('https://github.com/jvitkauskas/m-bootloader'), 'Missing m-bootloader link');
assert.ok(siteHtml.includes('./playground/'), 'Missing Playground link');
assert.ok(fs.existsSync('build/site/flasher.js'), 'Missing build/site/flasher.js');
assert.ok(fs.existsSync('build/site/playground/index.html'), 'Missing build/site/playground/index.html');
assert.ok(fs.existsSync('build/site/downloads/latest.json'), 'Missing build/site/downloads/latest.json');
assert.ok(fs.existsSync('build/site/_headers'), 'Missing build/site/_headers');
assert.ok(fs.existsSync('build/site/screenshots/fm1-tft-scenes.png'), 'Missing native TFT screenshot');
assert.ok(fs.existsSync('build/site/screenshots/bench-vizard-hat.png'), 'Missing Vizard Hat screenshot');
assert.ok(fs.existsSync('build/site/screenshots/bench-talking-head.png'), 'Missing Talking Head screenshot');
assert.ok(siteHtml.includes('Vizard Hat'), 'Missing Vizard Hat preset on site');
assert.ok(siteHtml.includes('Cycle all 9 built-in engines'), 'Stale built-in engine count on site');
assert.ok(siteHtml.includes('property="og:image"'), 'Missing Open Graph image meta tag');
assert.ok(siteHtml.includes('name="twitter:card"'), 'Missing Twitter Card meta tag');
assert.ok(siteHtml.includes('https://git.devqube.io/hjouet/vizard'), 'Missing Source & Issues link in site footer');
const headersTxt = fs.readFileSync('build/site/_headers', 'utf8');
assert.ok(headersTxt.includes('max-age=3600'), 'Expected 1-hour cache TTL for screenshots/media in _headers');
assert.ok(siteHtml.includes('./media/vizardfm-showcase.mp4'), 'Missing hero showcase video in site');
assert.ok(fs.existsSync('build/site/media/vizardfm-showcase.mp4'), 'Missing build/site/media/vizardfm-showcase.mp4');
assert.ok(fs.existsSync('build/site/media/vizardfm-showcase-poster.jpg'), 'Missing build/site/media/vizardfm-showcase-poster.jpg');
const vidBytes = fs.statSync('build/site/media/vizardfm-showcase.mp4').size;
assert.ok(vidBytes > 1_000_000 && vidBytes < 25 * 1024 * 1024, `Showcase MP4 size out of Cloudflare Pages 25 MiB limit: ${vidBytes}`);

console.log('PASS: WebMIDI .fwsc flasher protocol & static Cloudflare Pages site verification');
