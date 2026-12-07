// Scene 4: DX7 Wireframe — 3D-projected FM carrier/modulator waveforms

export function drawDx7(ctx, W, H, palCss, bands, energy, beat, p, t) {
  const cx = W / 2, S = Math.min(W, H);
  // Perspective horizon grid
  const horizon = H * 0.72;
  ctx.strokeStyle = palCss(0.3, 0.35);
  ctx.lineWidth = 1;
  ctx.beginPath();
  ctx.moveTo(0, horizon); ctx.lineTo(W, horizon);
  for (let gx = -6; gx <= 6; gx++) {
    ctx.moveTo(cx + gx * S * 0.06, horizon);
    ctx.lineTo(cx + gx * S * 0.28, H);
  }
  ctx.stroke();

  const ratio = 1 + Math.floor(p[0] * 7);
  const modIdx = 0.5 + p[1] * 6.0;
  const tilt = (p[2] - 0.5) * H * 0.14;
  const spread = 0.032 + p[5] * 0.048;
  const depthGain = 0.7 + p[6] * 0.9;
  const slices = 9;
  const pts = 80;
  ctx.save();
  const glow = p[7];
  for (let z = slices - 1; z >= 0; z--) {
    const b = bands[(z * 2) & 15];
    const depth = 1 - z * 0.085;
    const baseY = H * 0.66 - z * (H * spread) + tilt * (z / slices);
    const lw = Math.max(1.5, (1 - z / slices) * (2.6 + glow * 1.4));
    ctx.beginPath();
    for (let i = 0; i < pts; i++) {
      const u = (i / (pts - 1)) * Math.PI * 4 + t * (1 + p[4] * 4) + z * 0.4;
      const fm = Math.sin(u + Math.sin(u * ratio) * modIdx);
      const x = cx + ((i / (pts - 1) - 0.5) * W * 0.85) * depth;
      const y = baseY - fm * (H * (0.04 + b * 0.12 + energy * 0.04 + beat * 0.02) * depthGain) * depth;
      if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    }
    if (glow > 0.08) {
      ctx.strokeStyle = palCss(0.95 - z * 0.08, 0.22 * glow);
      ctx.lineWidth = lw * (2.2 + glow * 2.2);
      ctx.stroke();
    }
    ctx.strokeStyle = palCss(0.95 - z * 0.08, 0.92);
    ctx.lineWidth = lw;
    ctx.stroke();
  }
  ctx.restore();
}
