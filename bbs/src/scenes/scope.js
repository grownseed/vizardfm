// Scene 1: Tek P31 Scope — Lissajous X-Y oscilloscope with phosphor glow & graticule

export function drawScope(ctx, W, H, palCss, bands, energy, beat, p, t) {
  const cx = W / 2, cy = H / 2, S = Math.min(W, H);
  // Subtle CRT graticule (single batched path)
  ctx.strokeStyle = palCss(0.28, 0.25);
  ctx.lineWidth = 1;
  const step = S / 10;
  ctx.beginPath();
  for (let x = cx % step; x < W; x += step) { ctx.moveTo(x, 0); ctx.lineTo(x, H); }
  for (let y = cy % step; y < H; y += step) { ctx.moveTo(0, y); ctx.lineTo(W, y); }
  ctx.stroke();

  const fx = 1 + Math.floor(p[0] * 7);
  const fy = 1 + Math.floor(p[1] * 7);
  const ph = p[2] * Math.PI * 2 + t * (0.6 + p[4] * 3.0);
  const amp = S * (0.2 + energy * 0.26);

  ctx.save();
  ctx.beginPath();
  const N = 240;
  for (let i = 0; i <= N; i++) {
    const u = (i / N) * Math.PI * 2;
    const bLo = bands[i & 7], bHi = bands[8 + (i & 7)];
    const x = cx + Math.sin(u * fx + ph + bLo * p[5] * 2.5) * amp;
    const y = cy + Math.sin(u * fy + bHi * p[5] * 2.5) * amp;
    if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
  }
  const coreW = Math.max(2, S * 0.0045 + beat * 2);
  const bloom = 1 + p[6] * 2.6;
  ctx.strokeStyle = palCss(0.82, 0.16); ctx.lineWidth = coreW * (3.2 * bloom); ctx.stroke();
  ctx.strokeStyle = palCss(0.9, 0.34); ctx.lineWidth = coreW * (1.7 * bloom); ctx.stroke();
  ctx.strokeStyle = palCss(0.96, 1); ctx.lineWidth = coreW; ctx.stroke();
  ctx.restore();
}
