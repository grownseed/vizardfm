// Scene 3: LZX Rasterizer — scanline displacement, posterization & video feedback

export function drawLzx(ctx, W, H, palCss, bands, energy, beat, p, t) {
  const rows = 48;
  const rh = Math.ceil(H / rows);
  const warp = (0.02 + p[0] * 0.2) * W;
  const vfreq = 0.12 + p[1] * 0.45;
  const poster = 3 + Math.floor(p[2] * 7);
  for (let y = 0; y < rows; y++) {
    const b = bands[Math.floor((y * 16) / rows)];
    const shift = Math.sin(y * vfreq + t * (2 + p[5] * 6)) * warp * (0.4 + b);
    const segs = 12;
    const sw = Math.ceil(W / segs);
    for (let x = 0; x < segs; x++) {
      const phase = ((x / segs) * (1 + p[6] * 3) + y / rows + t * 0.4 + shift / W) % 1;
      const tri = phase < 0.5 ? phase * 2 : (1 - phase) * 2;
      const luma = Math.min(1, tri * 0.65 + b * 0.45 + energy * 0.2);
      const quant = Math.floor(luma * poster) / poster;
      ctx.fillStyle = palCss(quant, 0.9);
      const tear = (beat > 0.55 && (y & 1)) ? beat * 40 : 0;
      ctx.fillRect(x * sw + tear, y * rh, sw + 2, rh + 1);
    }
  }
}
