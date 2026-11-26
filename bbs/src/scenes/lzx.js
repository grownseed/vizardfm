// Scene 3: LZX Rasterizer — per-pixel scanline warp, swirl, posterization & video feedback (matches FM-1 C)

let lzxCvs = null, lzxCtx = null, lzxImg = null, lzxScroll = 0, lzxLastT = 0;
const LUT = new Uint8Array(256 * 3);

export function drawLzx(ctx, W, H, pal, bands, energy, beat, p, t, trails) {
  const RW = 240, RH = 160;
  if (!lzxCvs) {
    lzxCvs = document.createElement('canvas');
    lzxCvs.width = RW; lzxCvs.height = RH;
    lzxCtx = lzxCvs.getContext('2d');
    lzxImg = lzxCtx.createImageData(RW, RH);
  }
  const dt = lzxLastT ? Math.min(0.05, Math.max(0.001, t - lzxLastT)) : 0.016;
  lzxLastT = t;
  lzxScroll += dt * (40 + p[5] * 260);

  // Build 256-entry RGB palette LUT
  const stops = pal.stops, last = stops.length - 1;
  for (let i = 0; i < 256; i++) {
    const pos = (i / 255) * last, idx = Math.min(last - 1, pos | 0), f = pos - idx;
    const a = stops[idx], b = stops[idx + 1];
    LUT[i * 3] = (a[0] + (b[0] - a[0]) * f) | 0;
    LUT[i * 3 + 1] = (a[1] + (b[1] - a[1]) * f) | 0;
    LUT[i * 3 + 2] = (a[2] + (b[2] - a[2]) * f) | 0;
  }

  const dispAmt = 8 + p[0] * 64;
  const vFreq = 2 + p[1] * 16;
  const poster = 1 + Math.floor(p[2] * 8);
  const qStep = Math.max(1, (256 / (poster + 2)) | 0);
  const keyThr = (p[3] * 64) | 0;
  const fbMix = trails ? (0.55 + p[4] * 0.35) : 0;
  const invMix = 1 - fbMix;
  const hFreq = 2 + Math.floor(p[6] * 4);
  const syncTwist = (p[7] - 0.5) * 0.04;
  const scrollI = lzxScroll | 0;
  const eBoost = (energy * 64) | 0;
  const d = lzxImg.data;

  for (let y = 0; y < RH; y++) {
    const band = (bands[((y * 16) / RH) | 0] * 255) | 0;
    const y240 = (y * 240) / RH;
    const waveA = (y240 * vFreq + lzxScroll) * (Math.PI * 2 / 1024);
    let shift = Math.sin(waveA + y240 * syncTwist) * (dispAmt + band * 0.25);
    if (beat > 0.55 && ((y >> 2) & 1)) shift += beat * 32;
    const shiftI = shift | 0;
    const yI = y240 | 0;
    let o = y * RW * 4;
    for (let x = 0; x < RW; x++) {
      const sx = x + shiftI;
      const saw = (sx * hFreq + yI + scrollI) & 255;
      const tri = saw < 128 ? (saw << 1) : ((255 - saw) << 1);
      let luma = (tri + band + eBoost) >> 1;
      if (luma > 255) luma = 255;
      let q = (((luma / qStep) | 0) * qStep) & 255;
      if (q < keyThr) q >>= 1;
      const li = q * 3;
      if (fbMix > 0) {
        d[o] = (LUT[li] * invMix + d[o] * fbMix) | 0;
        d[o + 1] = (LUT[li + 1] * invMix + d[o + 1] * fbMix) | 0;
        d[o + 2] = (LUT[li + 2] * invMix + d[o + 2] * fbMix) | 0;
      } else {
        d[o] = LUT[li]; d[o + 1] = LUT[li + 1]; d[o + 2] = LUT[li + 2];
      }
      d[o + 3] = 255;
      o += 4;
    }
  }
  lzxCtx.putImageData(lzxImg, 0, 0);
  ctx.drawImage(lzxCvs, 0, 0, W, H);
}
