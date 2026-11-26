// Scene 0: EYESY Orbit — procedural audio-reactive shapes with smooth phase & zoom trails

let eyesyPhase = 0;
let eyesyLastT = 0;
let eyesyEnergy = 0;
let eyesyBeat = 0;
const eyesyBands = new Float32Array(16);

export function drawEyesy(ctx, W, H, palCss, bands, energy, beat, p, t, trails, canvas) {
  const dt = eyesyLastT ? Math.min(0.05, Math.max(0.001, t - eyesyLastT)) : 0.016;
  eyesyLastT = t;

  // Smooth audio envelopes so shapes breathe fluidly with music instead of jittering
  const aBand = Math.min(1, dt * 8);
  const aEnv = Math.min(1, dt * 6);
  eyesyEnergy += (energy - eyesyEnergy) * aEnv;
  eyesyBeat += (beat - eyesyBeat) * Math.min(1, dt * 10);
  for (let i = 0; i < 16; i++) {
    const target = bands[i] || 0;
    eyesyBands[i] += (target - eyesyBands[i]) * aBand;
  }

  // Incremental phase accumulation (never multiplies time by energy or knob position!)
  eyesyPhase += dt * (0.2 + p[2] * 1.15 + eyesyEnergy * 0.25);

  const cx = W / 2, cy = H / 2, S = Math.min(W, H);
  if (trails && p[4] > 0.05) {
    // Gentle feedback zoom drift driven by K5 (Zoom) and smoothed music energy
    const z = 0.002 + p[4] * 0.009 + eyesyEnergy * 0.004;
    ctx.save();
    ctx.globalAlpha = 0.86;
    ctx.drawImage(canvas, W * z, H * z, W * (1 - z * 2), H * (1 - z * 2), 0, 0, W, H);
    ctx.restore();
  }
  const count = 3 + Math.floor(p[0] * 8);
  const baseR = S * (0.1 + p[1] * 0.22);
  const spin = eyesyPhase;
  const pts = [];
  ctx.lineWidth = Math.max(2, S * (0.0038 + eyesyEnergy * 0.003));
  for (let i = 0; i < count; i++) {
    const b = eyesyBands[Math.floor((i * 16) / count)];
    const a = spin + (i * Math.PI * 2) / count;
    const orb = baseR * (0.5 + b * 0.62 + eyesyBeat * 0.14);
    const x = cx + Math.cos(a) * orb;
    const y = cy + Math.sin(a) * orb;
    const r = S * (0.018 + b * (0.042 + p[5] * 0.075) + eyesyBeat * 0.012);
    pts.push([x, y, b]);
    ctx.strokeStyle = palCss((i / count + p[6] + b * 0.35) % 1, 0.94);
    ctx.beginPath();
    if (p[7] < 0.33) {
      ctx.arc(x, y, r, 0, Math.PI * 2);
    } else if (p[7] < 0.66) {
      ctx.moveTo(x, y - r); ctx.lineTo(x + r, y); ctx.lineTo(x, y + r); ctx.lineTo(x - r, y); ctx.closePath();
    } else {
      ctx.rect(x - r, y - r, r * 2, r * 2);
    }
    ctx.stroke();
    if (b > 0.45 || eyesyBeat > 0.38) {
      ctx.fillStyle = palCss((i / count + 0.5) % 1, 0.18 + b * 0.28);
      ctx.fill();
    }
  }
  // Center energy core + connecting polygon web
  const coreR = S * (0.02 + eyesyEnergy * 0.065 + eyesyBeat * 0.025);
  ctx.strokeStyle = palCss(0.92, 0.85);
  ctx.beginPath(); ctx.arc(cx, cy, coreR, 0, Math.PI * 2); ctx.stroke();
  ctx.beginPath();
  pts.forEach(([x, y], i) => (i === 0 ? ctx.moveTo(x, y) : ctx.lineTo(x, y)));
  ctx.closePath();
  ctx.strokeStyle = palCss(0.72 + eyesyEnergy * 0.22, 0.72);
  ctx.stroke();
}
