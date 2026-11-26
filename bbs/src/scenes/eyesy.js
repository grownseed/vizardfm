// Scene 0: EYESY Orbit — procedural audio-reactive shapes with feedback zoom trails

export function drawEyesy(ctx, W, H, palCss, bands, energy, beat, p, t, trails, canvas) {
  const cx = W / 2, cy = H / 2, S = Math.min(W, H);
  if (trails && p[4] > 0.05) {
    // Subtle feedback zoom burst driven by K5 (Zoom) and music energy
    const z = 0.006 + p[4] * 0.022 + energy * 0.015;
    ctx.save();
    ctx.globalAlpha = 0.88;
    ctx.drawImage(canvas, W * z, H * z, W * (1 - z * 2), H * (1 - z * 2), 0, 0, W, H);
    ctx.restore();
  }
  const count = 3 + Math.floor(p[0] * 8);
  const baseR = S * (0.1 + p[1] * 0.24);
  const spin = t * (0.5 + p[2] * 3.0 + energy * 0.6);
  const pts = [];
  ctx.lineWidth = Math.max(2, S * (0.004 + energy * 0.004));
  for (let i = 0; i < count; i++) {
    const b = bands[Math.floor((i * 16) / count)];
    const a = spin + (i * Math.PI * 2) / count;
    const orb = baseR * (0.42 + b * 1.15 + beat * 0.25);
    const x = cx + Math.cos(a) * orb;
    const y = cy + Math.sin(a) * orb;
    const r = S * (0.018 + b * (0.055 + p[5] * 0.1) + beat * 0.02);
    pts.push([x, y, b]);
    ctx.strokeStyle = palCss((i / count + p[6] + b * 0.45) % 1, 0.96);
    ctx.beginPath();
    if (p[7] < 0.33) {
      ctx.arc(x, y, r, 0, Math.PI * 2);
    } else if (p[7] < 0.66) {
      ctx.moveTo(x, y - r); ctx.lineTo(x + r, y); ctx.lineTo(x, y + r); ctx.lineTo(x - r, y); ctx.closePath();
    } else {
      ctx.rect(x - r, y - r, r * 2, r * 2);
    }
    ctx.stroke();
    if (b > 0.45 || beat > 0.35) {
      ctx.fillStyle = palCss((i / count + 0.5) % 1, 0.22 + b * 0.35);
      ctx.fill();
    }
  }
  // Center energy core + connecting polygon web
  const coreR = S * (0.02 + energy * 0.08 + beat * 0.04);
  ctx.strokeStyle = palCss(0.92, 0.85);
  ctx.beginPath(); ctx.arc(cx, cy, coreR, 0, Math.PI * 2); ctx.stroke();
  ctx.beginPath();
  pts.forEach(([x, y], i) => (i === 0 ? ctx.moveTo(x, y) : ctx.lineTo(x, y)));
  ctx.closePath();
  ctx.strokeStyle = palCss(0.72 + energy * 0.25, 0.72);
  ctx.stroke();
}
