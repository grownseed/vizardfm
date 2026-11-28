// Scene 0: Vizard Hat — Audio-reactive D3 wizard-hat logo bar visualizer
// Mirrors src/viz/scenes/scene_logo.c at full 1080p/4K resolution in BBS.

import { VIZ_FLAG } from '../protocol.js';
import { worldZoomPct } from './horizon.js';

export const LOGO_MOTION_NAMES = [
  '3D Carousel', 'Slide Out', 'Undulate', 'Flip Stack',
  'EQ Pulse', 'Orbit Fan', 'Accordion', 'Cascade',
];
export const LOGO_COLOR_NAMES = [
  'Cycle Down', 'Cycle Up', 'Beat Shift', 'Palette Map',
  'Logo Classic', 'Palette Cycle', 'Audio Heat', 'Neon Split',
];
export const LOGO_BG_NAMES = [
  'Synth Grid', 'Radial Glow', 'Starfield', 'Prism Aura',
  'Scanlines', 'Pulse Rings', 'Diag Stripes', 'Spectrum Wall',
];
export const LOGO_STYLE_NAMES = [
  'Double Depth', 'Neon Outline', 'Split Shade', 'Ghost Echo',
  'LED Blocks', 'D3 Extrude', 'Floor Mirror', 'Flat Crisp',
];

const LOGO_BARS = [
  { w: 28,  r: 4, m: [0x52, 0xf2, 0xc8], d: [0x1a, 0x9e, 0x7c], b0: 12, b1: 15 },
  { w: 56,  r: 4, m: [0x38, 0xbd, 0xf8], d: [0x0e, 0x6f, 0xa8], b0: 9,  b1: 11 },
  { w: 84,  r: 4, m: [0xff, 0x4d, 0x8d], d: [0xa8, 0x18, 0x4e], b0: 6,  b1: 8  },
  { w: 112, r: 4, m: [0xff, 0xb8, 0x4d], d: [0xbd, 0x6d, 0x0a], b0: 3,  b1: 5  },
  { w: 156, r: 5, m: [0xc0, 0x84, 0xfc], d: [0x73, 0x35, 0xba], b0: 0,  b1: 2  },
];

export function formatLogoParam(idx, rawVal) {
  const lists = [LOGO_MOTION_NAMES, LOGO_COLOR_NAMES, LOGO_BG_NAMES, LOGO_STYLE_NAMES];
  if (idx < 4) return lists[idx][Math.min(7, (rawVal * 8) >> 8)];
  if (idx === 4) return `${Math.round(20 + (rawVal / 255) * 180)}%`;
  if (idx === 5) return `${Math.round(25 + (rawVal / 255) * 175)}%`;
  if (idx === 6) return `${Math.round((rawVal / 255) * 100)}%`;
  return `${worldZoomPct(rawVal)}%`;
}

export function randomizeLogoParams(curParams, rand = Math.random) {
  const next = [...curParams];
  const pick8 = () => Math.min(255, Math.floor(((Math.floor(rand() * 8) + 0.5) * 256) / 8));
  const idxs = [0, 1, 2, 3].sort(() => rand() - 0.5);
  const n = 2 + Math.floor(rand() * 3);
  for (let i = 0; i < n; i++) next[idxs[i]] = pick8();
  return next;
}

const lhMix = (a, b, t) => [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t];
const lhScale = (c, s) => [c[0] * s, c[1] * s, c[2] * s];
const lhCss = (c, a = 1) => `rgba(${c[0] | 0},${c[1] | 0},${c[2] | 0},${a})`;
const lhSamplePal = (pal, t) => {
  const s = pal?.stops;
  if (!s || s.length < 2) return [82, 242, 200];
  const p = Math.max(0, Math.min(1, t)) * (s.length - 1);
  const i = Math.min(s.length - 2, Math.floor(p));
  return lhMix(s[i], s[i + 1], p - i);
};

function lhRoundRect(ctx, x, y, w, h, rad) {
  const r = Math.max(0, Math.min(rad, w * 0.5, h * 0.5));
  ctx.beginPath();
  if (typeof ctx.roundRect === 'function') { ctx.roundRect(x, y, w, h, r); return; }
  ctx.moveTo(x + r, y); ctx.lineTo(x + w - r, y); ctx.quadraticCurveTo(x + w, y, x + w, y + r);
  ctx.lineTo(x + w, y + h - r); ctx.quadraticCurveTo(x + w, y + h, x + w - r, y + h);
  ctx.lineTo(x + r, y + h); ctx.quadraticCurveTo(x, y + h, x, y + h - r);
  ctx.lineTo(x, y + r); ctx.quadraticCurveTo(x, y, x + r, y);
  ctx.closePath();
}

export class LogoHatEngine {
  constructor() {
    this.phase = 0;
    this.colPhase = 0;
    this.lastTimeSec = 0;
    this.env = [0, 0, 0, 0, 0];
    this.beatStep = 0;
    this.prevBeat = 0;
    this.hist = [[], []];
  }

  barColors(idx, mode, pal, energy, beat, shade) {
    let cm, cd;
    if (mode === 0 || mode === 1) {
      const p = (this.colPhase * 1.15) % 5;
      const s = mode === 0 ? ((idx - p) % 5 + 5) % 5 : (idx + p) % 5;
      const i0 = Math.floor(s) % 5, i1 = (i0 + 1) % 5, f = s - Math.floor(s);
      cm = lhMix(LOGO_BARS[i0].m, LOGO_BARS[i1].m, f);
      cd = lhMix(LOGO_BARS[i0].d, LOGO_BARS[i1].d, f);
    } else if (mode === 2) {
      const ci = (idx + this.beatStep) % 5;
      cm = LOGO_BARS[ci].m; cd = LOGO_BARS[ci].d;
    } else if (mode === 3) {
      cm = lhSamplePal(pal, 0.25 + idx * 0.17);
      cd = lhScale(cm, 0.52);
    } else if (mode === 5) {
      const t = 0.2 + (((idx * 0.16 + this.colPhase * 0.22) % 1 + 1) % 1) * 0.78;
      cm = lhSamplePal(pal, t);
      cd = lhScale(cm, 0.5);
    } else if (mode === 6) {
      const h = Math.min(0.86, energy * 0.72 + beat * 0.25);
      cm = lhMix(LOGO_BARS[idx].m, [255, 248, 210], h);
      cd = lhMix(LOGO_BARS[idx].d, cm, h * 0.5);
    } else if (mode === 7) {
      const pa = lhSamplePal(pal, (idx & 1) ? 0.92 : 0.38);
      const pb = lhSamplePal(pal, (idx & 1) ? 0.38 : 0.92);
      cm = beat > 0.45 ? lhMix(pa, pb, Math.min(1, (beat - 0.45) * 1.8)) : pa;
      cd = lhScale(pb, 0.48);
    } else {
      cm = LOGO_BARS[idx].m; cd = LOGO_BARS[idx].d;
    }
    // Subtle ALGO palette bearing on logo-hue modes so spinning ALGO visibly tints shadows & highlights
    if (mode !== 3 && mode !== 5 && mode !== 7) {
      const palHi = lhSamplePal(pal, 0.75 + idx * 0.055);
      const palMid = lhSamplePal(pal, 0.42 + idx * 0.07);
      cm = lhMix(cm, palHi, 0.13 + beat * 0.17);
      cd = lhMix(cd, lhScale(palMid, 0.58), 0.28);
    }
    return [lhScale(cm, shade), lhScale(cd, shade)];
  }

  drawBackdrop(ctx, W, H, bgMode, pal, bands, energy, beat) {
    const palLo = lhSamplePal(pal, 0.22);
    const palMid = lhSamplePal(pal, 0.56);
    const acc = lhSamplePal(pal, 0.84);
    if (bgMode === 3) {
      const topC = lhMix([6, 9, 15], lhScale(palLo, 0.28), 0.48);
      const midC = lhMix([12, 20, 30], lhScale(palMid, 0.42), 0.48 + energy * 0.22);
      const bg = ctx.createLinearGradient(0, 0, 0, H);
      bg.addColorStop(0, lhCss(topC));
      bg.addColorStop(0.5, lhCss(midC));
      bg.addColorStop(1, lhCss(topC));
      ctx.fillStyle = bg;
      ctx.fillRect(0, 0, W, H);
      const rad = Math.min(W, H) * (0.34 + energy * 0.16 + beat * 0.08);
      const g = ctx.createRadialGradient(W * 0.5, H * 0.5, rad * 0.04, W * 0.5, H * 0.5, rad);
      g.addColorStop(0, lhCss(acc, 0.36 + beat * 0.2));
      g.addColorStop(0.45, lhCss(palMid, 0.2 + energy * 0.12));
      g.addColorStop(1, lhCss(palMid, 0));
      ctx.fillStyle = g;
      ctx.fillRect(0, 0, W, H);
      const m = Math.min(W, H);
      const dr = m * (0.24 + energy * 0.11 + beat * 0.05);
      const drawDia = (rx, ry, col, a) => {
        ctx.strokeStyle = lhCss(col, a);
        ctx.beginPath();
        ctx.moveTo(W * 0.5, H * 0.5 - ry); ctx.lineTo(W * 0.5 + rx, H * 0.5);
        ctx.lineTo(W * 0.5, H * 0.5 + ry); ctx.lineTo(W * 0.5 - rx, H * 0.5);
        ctx.closePath(); ctx.stroke();
      };
      ctx.lineWidth = Math.max(1.5, m * 0.0028);
      drawDia(dr * 1.38, dr * 1.05, palMid, 0.32 + beat * 0.2);
      drawDia(dr, dr * 0.82, acc, 0.42 + beat * 0.26);
      const shY = H * 0.78, shW = m * (0.26 + energy * 0.24);
      const sg = ctx.createLinearGradient(W * 0.5 - shW, shY, W * 0.5 + shW, shY);
      sg.addColorStop(0, lhCss(acc, 0));
      sg.addColorStop(0.5, lhCss(acc, 0.5 + beat * 0.35));
      sg.addColorStop(1, lhCss(acc, 0));
      ctx.fillStyle = sg;
      ctx.fillRect(W * 0.5 - shW, shY, shW * 2, Math.max(2, H * 0.004));
      return;
    }
    const darkBase = lhMix([9, 16, 22], lhScale(palLo, 0.26), 0.5);
    ctx.fillStyle = lhCss(darkBase, 1);
    ctx.fillRect(0, 0, W, H);

    if (bgMode === 0) {
      const hy = H * 0.57;
      const g = ctx.createLinearGradient(0, hy - H * 0.14, 0, hy);
      g.addColorStop(0, lhCss(acc, 0));
      g.addColorStop(1, lhCss(acc, 0.22 + beat * 0.18));
      ctx.fillStyle = g;
      ctx.fillRect(0, hy - H * 0.14, W, H * 0.14);
      ctx.strokeStyle = lhCss(acc, 0.55 + beat * 0.35);
      ctx.lineWidth = Math.max(1.5, H * 0.0025);
      ctx.beginPath(); ctx.moveTo(0, hy); ctx.lineTo(W, hy); ctx.stroke();
      ctx.strokeStyle = lhCss(acc, 0.26);
      ctx.lineWidth = Math.max(1, H * 0.0018);
      for (let i = -8; i <= 8; i++) {
        ctx.beginPath();
        ctx.moveTo(W * 0.5 + i * W * 0.032, hy);
        ctx.lineTo(W * 0.5 + i * W * 0.22, H);
        ctx.stroke();
      }
      const scr = (this.phase * 0.9) % 1;
      for (let k = 0; k < 10; k++) {
        const p = (k + scr) / 10;
        const y = hy + p * p * (H - hy);
        ctx.strokeStyle = lhCss(acc, 0.12 + p * 0.35);
        ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(W, y); ctx.stroke();
      }
    } else if (bgMode === 1) {
      const rad = Math.min(W, H) * (0.34 + energy * 0.18 + beat * 0.08);
      const g = ctx.createRadialGradient(W * 0.5, H * 0.5, rad * 0.05, W * 0.5, H * 0.5, rad);
      g.addColorStop(0, lhCss(acc, 0.42 + beat * 0.22));
      g.addColorStop(0.55, lhCss(acc, 0.14));
      g.addColorStop(1, lhCss(acc, 0));
      ctx.fillStyle = g;
      ctx.fillRect(0, 0, W, H);
    } else if (bgMode === 2) {
      for (let s = 0; s < 64; s++) {
        const h1 = Math.sin(s * 127.1 + 31.7) * 43758.5453;
        const h2 = Math.sin(s * 269.5 + 183.3) * 19432.123;
        const lay = (s % 3) + 1;
        const sx = (h1 - Math.floor(h1)) * W;
        const sy = (((h2 - Math.floor(h2)) + this.phase * 0.06 * lay) % 1) * H;
        const sz = lay * Math.max(1.2, H * 0.002) * (1 + beat * 0.35);
        ctx.fillStyle = lhCss(lhMix(acc, [255, 255, 255], 0.55), 0.28 + lay * 0.22);
        ctx.fillRect(sx, sy, sz, sz);
      }
    } else if (bgMode === 4) {
      const step = Math.max(4, Math.round(H / 90));
      for (let y = 0; y < H; y += step) {
        const w = 0.5 + 0.5 * Math.sin(y * 0.045 - this.phase * 3.2);
        ctx.fillStyle = lhCss(acc, 0.05 + w * (0.14 + energy * 0.16));
        ctx.fillRect(0, y, W, Math.max(1, step * 0.4));
      }
    } else if (bgMode === 5) {
      const m = Math.min(W, H);
      ctx.lineWidth = Math.max(1.5, m * 0.003);
      for (let k = 0; k < 6; k++) {
        const p = ((k / 6) + (this.phase * 0.28) % 1) % 1;
        ctx.strokeStyle = lhCss(acc, (1 - p) * (0.45 + beat * 0.3));
        ctx.beginPath();
        ctx.arc(W * 0.5, H * 0.5, p * m * 0.65, 0, Math.PI * 2);
        ctx.stroke();
      }
    } else if (bgMode === 6) {
      const sp = Math.max(28, Math.min(W, H) * 0.08);
      const off = (this.phase * sp * 1.4) % sp;
      ctx.save();
      ctx.translate(W * 0.5, H * 0.5);
      ctx.rotate(-Math.PI / 4);
      ctx.fillStyle = lhCss(acc, 0.12 + energy * 0.12);
      const diag = Math.hypot(W, H);
      for (let x = -diag; x < diag; x += sp) {
        ctx.fillRect(x + off, -diag, sp * 0.32, diag * 2);
      }
      ctx.restore();
    } else {
      const bw = W / 16;
      for (let b = 0; b < 16; b++) {
        const bh = H * (0.05 + (bands[b] || 0) * 0.72);
        ctx.fillStyle = lhCss(lhSamplePal(pal, 0.3 + (b / 15) * 0.65), 0.28);
        ctx.fillRect(b * bw + bw * 0.12, H - bh, bw * 0.76, bh);
      }
    }
  }

  drawBar(ctx, bd, style, cm, cd, energy, beat, pal) {
    const { cx, cy, w, h, r, rot, offX, offY, idx } = bd;
    ctx.save();
    ctx.translate(cx, cy);
    if (rot) ctx.rotate(rot);
    const x = -w * 0.5, y = -h * 0.5;

    if (style === 0) {
      ctx.fillStyle = lhCss(lhScale(cd, 0.55));
      lhRoundRect(ctx, x + offX * 1.6, y + offY * 1.6, w, h, r); ctx.fill();
      ctx.fillStyle = lhCss(cd);
      lhRoundRect(ctx, x + offX * 0.8, y + offY * 0.8, w, h, r); ctx.fill();
      ctx.fillStyle = lhCss(cm);
      lhRoundRect(ctx, x, y, w, h, r); ctx.fill();
    } else if (style === 1) {
      ctx.lineWidth = Math.max(2, h * 0.14);
      ctx.strokeStyle = lhCss(cd, 0.85);
      lhRoundRect(ctx, x + offX, y + offY, w, h, r); ctx.stroke();
      ctx.fillStyle = lhCss(lhScale(cd, 0.28), 0.85);
      lhRoundRect(ctx, x, y, w, h, r); ctx.fill();
      ctx.strokeStyle = lhCss(cm);
      lhRoundRect(ctx, x, y, w, h, r); ctx.stroke();
    } else if (style === 2) {
      ctx.fillStyle = lhCss(cd);
      lhRoundRect(ctx, x + offX, y + offY, w, h, r); ctx.fill();
      const g = ctx.createLinearGradient(0, y, 0, y + h);
      g.addColorStop(0, lhCss(lhMix(cm, [255, 255, 255], 0.34)));
      g.addColorStop(0.5, lhCss(cm));
      g.addColorStop(1, lhCss(lhScale(cm, 0.78)));
      ctx.fillStyle = g;
      lhRoundRect(ctx, x, y, w, h, r); ctx.fill();
    } else if (style === 3) {
      for (let g = 1; g >= 0; g--) {
        const prev = this.hist[g][idx];
        if (!prev) continue;
        ctx.save();
        ctx.translate(prev.cx - cx, prev.cy - cy);
        ctx.fillStyle = lhCss(cm, g === 1 ? 0.2 : 0.38);
        lhRoundRect(ctx, -prev.w * 0.5, -prev.h * 0.5, prev.w, prev.h, r); ctx.fill();
        ctx.restore();
      }
      ctx.fillStyle = lhCss(cd);
      lhRoundRect(ctx, x + offX, y + offY, w, h, r); ctx.fill();
      ctx.fillStyle = lhCss(cm);
      lhRoundRect(ctx, x, y, w, h, r); ctx.fill();
    } else if (style === 4) {
      const unit = Math.max(8, h * 0.65);
      const n = Math.max(2, Math.min(24, Math.round(w / unit)));
      const gap = Math.max(2, unit * 0.18);
      const sw = (w - (n - 1) * gap) / n;
      const sx0 = -w * 0.5;
      const mid = (n - 1) * 0.5;
      for (let s = 0; s < n; s++) {
        const tip = Math.abs(s - mid) >= mid - 0.6 && (energy > 0.42 || beat > 0.4);
        const sc = tip ? lhMix(cm, [255, 255, 255], 0.6) : cm;
        ctx.fillStyle = lhCss(cd);
        lhRoundRect(ctx, sx0 + s * (sw + gap) + offX * 0.5, y + offY * 0.5, sw, h, r * 0.45); ctx.fill();
        ctx.fillStyle = lhCss(sc);
        lhRoundRect(ctx, sx0 + s * (sw + gap), y, sw, h, r * 0.45); ctx.fill();
      }
    } else if (style === 7) {
      ctx.fillStyle = lhCss(cm);
      lhRoundRect(ctx, x, y, w, h, r); ctx.fill();
      if (w > h * 1.4) {
        ctx.fillStyle = lhCss(lhMix(cm, [255, 255, 255], 0.65 + beat * 0.25), 0.9);
        const gw = Math.max(3, h * 0.22);
        lhRoundRect(ctx, x + gw, y + h * 0.16, gw, h * 0.68, gw * 0.5); ctx.fill();
        lhRoundRect(ctx, x + w - gw * 2, y + h * 0.16, gw, h * 0.68, gw * 0.5); ctx.fill();
      }
    } else {
      ctx.fillStyle = lhCss(cd);
      lhRoundRect(ctx, x + offX, y + offY, w, h, r); ctx.fill();
      ctx.fillStyle = lhCss(cm);
      lhRoundRect(ctx, x, y, w, h, r); ctx.fill();
    }
    if (style !== 1 && style !== 4 && w > h * 1.1) {
      const gl = lhMix(cm, lhSamplePal(pal, 0.96), 0.45 + beat * 0.25);
      ctx.fillStyle = lhCss(gl, 0.65);
      const inset = Math.max(r * 0.7, 3);
      ctx.fillRect(x + inset, y + Math.max(1, h * 0.08), Math.max(2, w - inset * 2), Math.max(1.5, h * 0.09));
    }
    ctx.restore();
  }

  render(ctx, W, H, _palCss, state, bands, beat, rawParams, timeSec, pal = null) {
    const dt = this.lastTimeSec ? Math.min(0.05, Math.max(0.001, timeSec - this.lastTimeSec)) : 0.016;
    this.lastTimeSec = timeSec;

    const motion = Math.min(7, (rawParams[0] * 8) >> 8);
    const colMode = Math.min(7, (rawParams[1] * 8) >> 8);
    const bgMode = Math.min(7, (rawParams[2] * 8) >> 8);
    const style = Math.min(7, (rawParams[3] * 8) >> 8);
    const react = 0.2 + (rawParams[4] / 255) * 1.8;
    const speed = 0.25 + (rawParams[5] / 255) * 1.75;
    const gapUnit = 3 + (rawParams[6] / 255) * 13;
    const scalePct = worldZoomPct(rawParams[7]) / 100;
    const trails = !!(state.flags & VIZ_FLAG.FX_TRAILS);
    const effBeat = (state.flags & VIZ_FLAG.BEAT_PUNCH) ? beat : beat * 0.5;

    this.phase += dt * speed * 2.1;
    this.colPhase += dt * speed * 1.1;
    if (effBeat > 0.55 && this.prevBeat <= 0.55) this.beatStep = (this.beatStep + 1) % 5;
    this.prevBeat = effBeat;

    let energy = 0;
    for (let i = 0; i < 5; i++) {
      const b = LOGO_BARS[i];
      let sum = 0;
      for (let k = b.b0; k <= b.b1; k++) sum += bands[k] || 0;
      let lvl = sum / (b.b1 - b.b0 + 1);
      if (i === 0) lvl *= 1.35;
      if (i === 1) lvl *= 1.15;
      if (i === 4) lvl += effBeat * 0.28;
      lvl = Math.min(1, lvl);
      this.env[i] = lvl >= this.env[i] ? this.env[i] * 0.25 + lvl * 0.75 : this.env[i] * 0.87 + lvl * 0.13;
      energy += this.env[i];
    }
    energy *= 0.2;

    this.drawBackdrop(ctx, W, H, bgMode, pal, bands, energy, effBeat);

    const u = (Math.min(W, H) / 240) * scalePct;
    const baseH = Math.max(4, 16 * u);
    const stepY = baseH + gapUnit * u;
    const centerY = style === 6 ? H * 0.41 : H * 0.5;
    const baseOff = Math.max(2, 4 * u);
    const bars = [];

    const grows = [34, 42, 50, 56, 62];
    for (let i = 0; i < 5; i++) {
      const def = LOGO_BARS[i];
      let cx = W * 0.5;
      let cy = centerY + (i - 2) * stepY;
      let w = (def.w * 0.82 + this.env[i] * grows[i] * react + effBeat * (6 + i * 2) * react) * u;
      let h = baseH + this.env[i] * 2 * react * u;
      let rot = 0;
      let offX = baseOff, offY = baseOff;
      let z = i * 10, shade = 1, flipBack = false;

      if (motion === 0) {
        const a = this.phase + (i * Math.PI * 2) / 5;
        const cs = Math.cos(a), sn = Math.sin(a);
        const p = 0.64 + 0.44 * ((cs + 1) * 0.5);
        cy = centerY + sn * stepY * 2.3;
        cx += Math.sin(a * 2) * 10 * u;
        w *= p; h *= p; offX *= p; offY *= p;
        z = cs * 100;
        shade = 0.42 + 0.58 * ((cs + 1) * 0.5);
      } else if (motion === 1) {
        const a = this.phase + i * 0.68;
        const dir = (i & 1) ? -1 : 1;
        cx += dir * Math.sin(a) * (26 + this.env[i] * 34 * react) * u;
        cy += Math.cos(a * 2) * 3 * u;
      } else if (motion === 2) {
        const a = this.phase * 1.15 + i * 0.92;
        cx += Math.sin(a) * (20 + this.env[i] * 26 * react) * u;
        cy += Math.cos(a + 0.78) * 7 * u;
        w += Math.sin(a + 1.57) * 12 * u;
      } else if (motion === 3) {
        const a = this.phase * 1.1 + i * 0.8;
        const cs = Math.cos(a);
        h = Math.max(3 * u, h * Math.abs(cs));
        if (cs < 0) { flipBack = true; offY = -baseOff; shade = 0.78; }
        cx += Math.sin(a) * 8 * u;
      } else if (motion === 4) {
        cy += ((i - 2) * effBeat * 2.2 * react + Math.sin(this.phase * 0.55 + i * 0.55) * 2) * u;
      } else if (motion === 5) {
        cx += (i - 2) * Math.sin(this.phase) * 18 * u;
        cy += (i - 2) * Math.cos(this.phase + i * 0.5) * 5 * u;
        rot = Math.sin(this.phase + i * 0.4) * (0.14 + effBeat * 0.08);
      } else if (motion === 6) {
        const sw = Math.sin(this.phase);
        const sp = stepY * (1 + sw * 0.42 + effBeat * 0.26);
        cy = centerY + (i - 2) * sp;
        w *= (1 - sw * 0.24);
        h *= (1 + sw * 0.2);
      } else {
        const c = ((this.phase * 0.45 + (4 - i) * 0.14) % 1 + 1) % 1;
        const tri = c < 0.5 ? c * 2 : (1 - c) * 2;
        w *= (0.28 + tri * 0.82);
        cy += Math.sin(c * Math.PI * 2) * 4 * u;
      }

      bars.push({
        idx: i, cx, cy,
        w: Math.max(8 * u, Math.min(W * 0.94, w)),
        h: Math.max(3, h),
        r: Math.max(2, def.r * u),
        rot, offX, offY, z, shade, flipBack,
      });
    }

    bars.sort((a, b) => a.z - b.z);

    if (style === 6) {
      const floorY = H * 0.72;
      ctx.strokeStyle = lhCss(lhSamplePal(pal, 0.72), 0.36);
      ctx.lineWidth = Math.max(1.5, H * 0.0025);
      ctx.beginPath(); ctx.moveTo(W * 0.08, floorY); ctx.lineTo(W * 0.92, floorY); ctx.stroke();
      for (const bd of bars) {
        const [cm] = this.barColors(bd.idx, colMode, pal, this.env[bd.idx], effBeat, bd.shade * 0.3);
        const ry = floorY + (floorY - bd.cy) * 0.62;
        const rh = bd.h * 0.62;
        if (ry > floorY) {
          ctx.save();
          ctx.translate(bd.cx, ry);
          if (bd.rot) ctx.rotate(-bd.rot);
          ctx.fillStyle = lhCss(cm, 0.72);
          lhRoundRect(ctx, -bd.w * 0.5, -rh * 0.5, bd.w, rh, bd.r * 0.8);
          ctx.fill();
          ctx.restore();
        }
      }
    }

    for (const bd of bars) {
      let [cm, cd] = this.barColors(bd.idx, colMode, pal, this.env[bd.idx], effBeat, bd.shade);
      if (bd.flipBack) { const t = cm; cm = lhMix(cd, [255, 255, 255], 0.2); cd = lhScale(t, 0.48); }
      this.drawBar(ctx, bd, style, cm, cd, this.env[bd.idx], effBeat, pal);
    }

    this.hist[1] = this.hist[0];
    const snap = [];
    for (const bd of bars) snap[bd.idx] = { cx: bd.cx, cy: bd.cy, w: bd.w, h: bd.h };
    this.hist[0] = snap;
  }
}
