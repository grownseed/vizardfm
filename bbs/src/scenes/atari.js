// Scene 2: Atari Video Music (C240) — symmetrical concentric diamonds & satellites

export function drawAtari(ctx, W, H, palCss, bands, energy, beat, p, t) {
  const cx = W / 2, cy = H / 2, S = Math.min(W, H);
  const ax = 0.5 + p[0], ay = 0.5 + p[1];
  const rings = 6 + Math.floor(p[2] * 8);
  ctx.lineWidth = Math.max(2, S * (0.005 + p[6] * 0.008));

  const satOff = S * (0.14 + energy * 0.18);
  const satR = S * (0.04 + bands[12] * 0.09);
  ctx.strokeStyle = palCss((0.5 + t * 0.2) % 1, 0.9);
  for (const [dx, dy] of [[-1, -1], [1, -1], [-1, 1], [1, 1]]) {
    const sx = cx + dx * satOff, sy = cy + dy * satOff;
    ctx.beginPath();
    ctx.moveTo(sx, sy - satR); ctx.lineTo(sx + satR, sy); ctx.lineTo(sx, sy + satR); ctx.lineTo(sx - satR, sy);
    ctx.closePath(); ctx.stroke();
  }

  for (let i = 0; i < rings; i++) {
    const b = bands[Math.floor((i * 16) / rings)];
    const r = S * (0.04 + (i / rings) * 0.42 + b * 0.08 + beat * 0.04);
    const rx = r * ax, ry = r * ay;
    ctx.strokeStyle = palCss((i / rings + t * (0.2 + p[4]) + b * 0.3) % 1, 0.95);
    ctx.beginPath();
    if ((i & 1) === 0 || p[5] < 0.5) {
      ctx.moveTo(cx, cy - ry); ctx.lineTo(cx + rx, cy); ctx.lineTo(cx, cy + ry); ctx.lineTo(cx - rx, cy);
      ctx.closePath();
    } else {
      ctx.ellipse(cx, cy, rx, ry, 0, 0, Math.PI * 2);
    }
    ctx.stroke();
  }
}
