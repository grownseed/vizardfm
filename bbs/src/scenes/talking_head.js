// Scene 7: Talking Head — Composable 5-Layer Bold Broadcast Scene
// Controls: K1=Host, K2=Desk, K3=Ad Screen (large pixels), K4=Backdrop, K5=Atmosphere,
//           K6=Speed, K7=Opacity, K8=Zoom.
// Display order (back -> front): Backdrop -> Host -> Desk -> Ad Screen -> Atmosphere.

import { VIZ_FLAG } from '../protocol.js';
import { worldZoomPct } from './horizon.js';

export const TALKING_HEAD_HOST_NAMES = [
  'None', 'News Anchor', 'Charlie', 'Monster', 'Robot', 'Clown', 'Frog', 'Giant Baby', 'Ghost',
];
export const TALKING_HEAD_DESK_NAMES = [
  'None', 'News Desk', 'DJ Booth', 'Synth Console', 'Podium', 'Bar Counter', 'Arcade Cabinet', 'Control Panel', 'Cauldron Altar',
];
export const TALKING_HEAD_AD_NAMES = [
  'None', 'BUY NOW!', 'Breaking News', 'OBEY', 'Free Pizza', 'Call 555', 'Test Pattern', 'Soda Pop', 'Vote Yes',
];
export const TALKING_HEAD_BACKDROP_NAMES = [
  'None', 'Velvet Curtain', 'Fire', 'Crowd', 'City Skyline', 'Sunburst Rays', 'Starfield', 'Brick Wall', 'Audio Wall',
];
export const TALKING_HEAD_ATMO_NAMES = [
  'None', 'Smoke', 'Wind & Leaves', 'Rain', 'Confetti', 'CRT Glitch', 'Spotlights', 'Snow', 'Camera Flashes',
];

export const TALKING_HEAD_FACTORY_PRESETS = [
  { slot: 9, name: 'Late Night', sceneId: 8, paletteId: 14, params: [42, 42, 71, 128, 42, 128, 200, 128], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 10, name: 'Clown Show', sceneId: 8, paletteId: 20, params: [156, 128, 42, 42, 128, 144, 216, 128], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 11, name: 'Cyber Bot', sceneId: 8, paletteId: 12, params: [128, 213, 99, 242, 156, 136, 210, 128], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
];

export function formatTalkingHeadParam(idx, rawVal) {
  const lists = [
    TALKING_HEAD_HOST_NAMES, TALKING_HEAD_DESK_NAMES, TALKING_HEAD_AD_NAMES,
    TALKING_HEAD_BACKDROP_NAMES, TALKING_HEAD_ATMO_NAMES,
  ];
  if (idx < 5) return lists[idx][Math.min(lists[idx].length - 1, (rawVal * lists[idx].length) >> 8)];
  if (idx === 5) return `${Math.round(25 + (rawVal / 255) * 175)}%`;
  if (idx === 6) return `${Math.round((rawVal / 255) * 100)}%`;
  return `${worldZoomPct(rawVal)}%`;
}

export function randomizeTalkingHeadParams(curParams, rand = Math.random) {
  const next = [...curParams];
  const pickVal = (count) => Math.min(255, Math.floor(((Math.floor(rand() * count) + 0.5) * 256) / count));
  const indices = [0, 1, 2, 3, 4].sort(() => rand() - 0.5);
  const n = 1 + Math.floor(rand() * 4);
  for (let i = 0; i < n; i++) next[indices[i]] = pickVal(9);
  return next;
}

const thNoise = (s) => { const v = Math.sin(s * 127.1 + 311.7) * 43758.5453; return v - Math.floor(v); };
const thWrap = (v, m) => ((v % m) + m) % m;
function thRoundRect(ctx, x, y, w, h, rad) {
  if (typeof ctx.roundRect === 'function') { ctx.roundRect(x, y, w, h, rad); return; }
  const r = Math.min(rad, w * 0.5, h * 0.5);
  ctx.moveTo(x + r, y); ctx.lineTo(x + w - r, y); ctx.quadraticCurveTo(x + w, y, x + w, y + r);
  ctx.lineTo(x + w, y + h - r); ctx.quadraticCurveTo(x + w, y + h, x + w - r, y + h);
  ctx.lineTo(x + r, y + h); ctx.quadraticCurveTo(x, y + h, x, y + h - r);
  ctx.lineTo(x, y + r); ctx.quadraticCurveTo(x, y, x + r, y);
}

// Compact 3x5 chunky pixel bitmap font for retro large-pixel Ad Screens
const TH_FONT3X5 = {
  A: [2, 5, 7, 5, 5], B: [6, 5, 6, 5, 6], C: [3, 4, 4, 4, 3], D: [6, 5, 5, 5, 6],
  E: [7, 4, 6, 4, 7], F: [7, 4, 6, 4, 4], G: [3, 4, 5, 5, 3], H: [5, 5, 7, 5, 5],
  I: [7, 2, 2, 2, 7], J: [1, 1, 1, 5, 2], K: [5, 5, 6, 5, 5], L: [4, 4, 4, 4, 7],
  M: [5, 7, 7, 5, 5], N: [6, 5, 5, 5, 5], O: [2, 5, 5, 5, 2], P: [6, 5, 6, 4, 4],
  R: [6, 5, 6, 5, 5], S: [3, 4, 2, 1, 6], T: [7, 2, 2, 2, 2], U: [5, 5, 5, 5, 7],
  V: [5, 5, 5, 5, 2], W: [5, 5, 7, 7, 5], X: [5, 5, 2, 5, 5], Y: [5, 5, 2, 2, 2],
  Z: [7, 1, 2, 4, 7], '0': [7, 5, 5, 5, 7], '1': [2, 6, 2, 2, 7], '5': [7, 4, 7, 1, 7],
  '9': [7, 5, 7, 1, 7], '!': [2, 2, 2, 0, 2], '$': [2, 7, 6, 3, 2], '-': [0, 0, 7, 0, 0],
  '*': [0, 5, 2, 5, 0], ' ': [0, 0, 0, 0, 0],
};

function thDrawPxText(ctx, text, gx, gy, cell, ox, oy, col, clipW) {
  ctx.fillStyle = col;
  const s = text.toUpperCase();
  for (let i = 0; i < s.length; i++) {
    const glyph = TH_FONT3X5[s[i]] || TH_FONT3X5[' '];
    const cx = gx + i * 4;
    for (let r = 0; r < 5; r++) {
      const bits = glyph[r];
      for (let c = 0; c < 3; c++) {
        if (bits & (4 >> c)) {
          const px = cx + c;
          if (px >= 0 && px < clipW) {
            ctx.fillRect(ox + px * cell, oy + (gy + r) * cell, cell - 1, cell - 1);
          }
        }
      }
    }
  }
}

function thDrawPxSprite(ctx, rows, gx, gy, cell, ox, oy, col) {
  ctx.fillStyle = col;
  for (let r = 0; r < rows.length; r++) {
    const row = rows[r];
    for (let c = 0; c < row.length; c++) {
      if (row[c] === '#') {
        ctx.fillRect(ox + (gx + c) * cell, oy + (gy + r) * cell, cell - 1, cell - 1);
      }
    }
  }
}

export class TalkingHeadEngine {
  constructor() {
    this.time = 0;
    this.lastTimeSec = 0;
    this.voice = 0;
    this.bass = 0;
    this.high = 0;
    this.prevOpts = null;
    this.fades = {};
    this.flashes = [];
  }

  updateFades(opts, dt) {
    if (!this.prevOpts) { this.prevOpts = { ...opts }; return; }
    for (const k of ['host', 'desk', 'ad', 'backdrop', 'atmo']) {
      if (opts[k] !== this.prevOpts[k]) {
        this.fades[k] = { from: this.prevOpts[k], to: opts[k], t: 0 };
        this.prevOpts[k] = opts[k];
      }
      if (this.fades[k]) {
        this.fades[k].t += dt / 0.4;
        if (this.fades[k].t >= 1) delete this.fades[k];
      }
    }
  }

  drawWithFade(key, active, drawFn) {
    const f = this.fades[key];
    if (f) {
      if (f.from > 0) drawFn(f.from, Math.max(0, 1 - f.t));
      if (f.to > 0) drawFn(f.to, Math.min(1, f.t));
    } else if (active > 0) {
      drawFn(active, 1);
    }
  }

  // ---- LAYER 1 (Back): BACKDROP (K4: 1..8) ----
  drawBackdrop(ctx, opt, W, H, cols, bands, beat, fade) {
    const t = this.time;
    const c = cols.far;
    const c2 = cols.mid;
    ctx.save();
    ctx.globalAlpha = 0.88 * fade;
    ctx.strokeStyle = c;
    ctx.fillStyle = c;
    ctx.lineWidth = Math.max(2, W * 0.004);

    if (opt === 1) { // Velvet Curtain: bold vertical pleated stage drapes
      const folds = 12;
      const fw = W / folds;
      for (let i = 0; i < folds; i++) {
        const sway = Math.sin(t * 1.4 + i * 0.85) * fw * 0.14 * (1 + this.bass);
        ctx.fillStyle = (i & 1) ? c : cols.bd[1] || cols.bd[0];
        ctx.globalAlpha = ((i & 1) ? 0.34 : 0.55) * fade;
        ctx.fillRect(i * fw + sway * 0.4, 0, fw + 2, H * 0.85);
        ctx.globalAlpha = 0.72 * fade;
        ctx.strokeStyle = c;
        ctx.beginPath();
        ctx.moveTo(i * fw + sway, 0);
        ctx.quadraticCurveTo(i * fw - sway * 0.5, H * 0.42, i * fw + sway * 0.7, H * 0.85);
        ctx.stroke();
      }
      // Top valance bar
      ctx.globalAlpha = 0.75 * fade;
      ctx.fillStyle = c;
      ctx.fillRect(0, 0, W, H * 0.07);
    } else if (opt === 2) { // Fire: bold rising layered flame tongues
      for (let layer = 0; layer < 2; layer++) {
        const count = layer === 0 ? 11 : 9;
        ctx.fillStyle = layer === 0 ? c : c2;
        ctx.globalAlpha = (layer === 0 ? 0.36 : 0.28) * fade;
        ctx.beginPath();
        ctx.moveTo(0, H);
        for (let i = 0; i <= count; i++) {
          const x = (i / count) * W;
          const b = bands[i % 12] || 0;
          const h = H * (layer === 0 ? 0.42 : 0.28) + Math.sin(t * (3.6 + layer) + i * 1.7) * H * 0.11 + b * H * 0.28;
          ctx.lineTo(x, H - h);
          if (i < count) {
            const mx = ((i + 0.5) / count) * W;
            ctx.lineTo(mx, H - h * 0.52);
          }
        }
        ctx.lineTo(W, H);
        ctx.closePath();
        ctx.fill();
        ctx.globalAlpha = 0.72 * fade;
        ctx.strokeStyle = layer === 0 ? c : c2;
        ctx.stroke();
      }
    } else if (opt === 3) { // Crowd: bouncing silhouette audience heads & raised waving arms
      const rows = 2;
      for (let r = 0; r < rows; r++) {
        const n = 13 + r * 3;
        const baseY = H * (0.64 + r * 0.11);
        const rad = H * (0.048 + r * 0.012);
        ctx.fillStyle = r === 0 ? c : c2;
        ctx.strokeStyle = r === 0 ? c : c2;
        ctx.globalAlpha = (r === 0 ? 0.42 : 0.65) * fade;
        for (let i = 0; i < n; i++) {
          const x = ((i + 0.5) / n) * W;
          const b = bands[(i + r * 3) & 15] || 0;
          const hop = Math.abs(Math.sin(t * 4.2 + i * 1.3 + r)) * H * 0.035 * (0.4 + this.bass + b);
          const hy = baseY - hop;
          ctx.beginPath(); ctx.arc(x, hy, rad, 0, Math.PI * 2); ctx.fill();
          ctx.beginPath(); ctx.arc(x, hy + rad * 1.75, rad * 1.55, Math.PI, 0); ctx.fill();
          if (((i + r) % 3) === 0) {
            const wave = Math.sin(t * 6 + i) * rad * 0.7;
            ctx.lineWidth = Math.max(3, rad * 0.38);
            ctx.beginPath();
            ctx.moveTo(x + rad * 0.9, hy + rad * 0.7);
            ctx.lineTo(x + rad * 1.4 + wave, hy - rad * 1.5 - hop);
            ctx.stroke();
          }
        }
      }
    } else if (opt === 4) { // City Skyline: bold late-night skyline + glowing windows + moon
      // Moon
      ctx.globalAlpha = 0.6 * fade;
      ctx.beginPath(); ctx.arc(W * 0.18, H * 0.2, H * 0.08, 0, Math.PI * 2); ctx.fill();
      const bldgs = 14;
      const bw = W / bldgs;
      for (let i = 0; i < bldgs; i++) {
        const bh = H * (0.24 + thNoise(i * 7.3 + 2) * 0.42);
        const bx = i * bw;
        const by = H * 0.82 - bh;
        ctx.fillStyle = cols.bd[0];
        ctx.globalAlpha = 0.85 * fade;
        ctx.fillRect(bx + 1, by, bw - 2, bh + H * 0.2);
        ctx.strokeStyle = c;
        ctx.globalAlpha = 0.78 * fade;
        ctx.strokeRect(bx + 1, by, bw - 2, bh + H * 0.2);
        // Chunky lit windows
        ctx.fillStyle = c2;
        const colsW = 3;
        const rowsW = Math.max(2, Math.floor(bh / (H * 0.065)));
        for (let wy = 0; wy < rowsW; wy++) {
          for (let wx = 0; wx < colsW; wx++) {
            const seed = i * 31 + wy * 7 + wx * 3;
            const on = thNoise(seed) > 0.42 && ((Math.floor(t * 0.7 + seed) % 7) !== 0 || beat > 0.65);
            if (on) {
              ctx.globalAlpha = (0.45 + 0.35 * this.bass) * fade;
              ctx.fillRect(bx + bw * (0.18 + wx * 0.26), by + H * 0.025 + wy * H * 0.055, bw * 0.16, H * 0.028);
            }
          }
        }
      }
    } else if (opt === 5) { // Sunburst Rays: rotating game-show beams
      const cx = W * 0.48, cy = H * 0.46;
      const rays = 14;
      const rMax = Math.hypot(W, H);
      const rot = t * 0.45;
      ctx.fillStyle = c;
      ctx.globalAlpha = (0.28 + 0.14 * this.bass) * fade;
      for (let i = 0; i < rays; i++) {
        const a0 = rot + (i / rays) * Math.PI * 2;
        const a1 = a0 + (Math.PI / rays) * 0.92;
        ctx.beginPath();
        ctx.moveTo(cx, cy);
        ctx.arc(cx, cy, rMax, a0, a1);
        ctx.closePath();
        ctx.fill();
      }
    } else if (opt === 6) { // Starfield: bold scrolling stars & shooting streaks
      for (let i = 0; i < 42; i++) {
        const sx = thWrap(thNoise(i * 11.3) * W - t * (16 + thNoise(i * 3.1) * 48), W);
        const sy = thNoise(i * 5.7 + 1) * H * 0.78;
        const sz = (2.5 + thNoise(i * 9.1) * 5.5) * (1 + (i % 5 === 0 ? this.high * 0.9 : 0));
        ctx.globalAlpha = (0.45 + 0.5 * thNoise(i + Math.floor(t * 3))) * fade;
        ctx.fillStyle = (i & 1) ? c : c2;
        ctx.fillRect(sx - sz * 0.5, sy - sz * 0.5, sz, sz);
        if (i < 4) {
          ctx.beginPath(); ctx.moveTo(sx, sy); ctx.lineTo(sx + sz * 9, sy - sz * 2); ctx.stroke();
        }
      }
    } else if (opt === 7) { // Brick Wall: classic comedy-club brick grid + audio-reactive glowing bricks + spotlight
      const bh = Math.max(14, H * 0.075);
      const bw = bh * 2.2;
      const stepT = Math.floor(t * 4.5);
      for (let row = 0; row * bh < H * 0.85; row++) {
        const y = row * bh;
        const off = (row & 1) ? bw * 0.5 : 0;
        for (let col = -1; col * bw + off < W + bw; col++) {
          const x = col * bw + off;
          const h = thNoise(row * 53.7 + col * 19.3 + 4.1);
          const b = bands[Math.floor(h * 16) & 15] || 0;
          const gate = thNoise(stepT * 7.3 + row * 11.1 + col * 23.7);
          if (b > 0.24 && gate < b * 0.82 + beat * 0.32) {
            ctx.fillStyle = ((row + col) & 1) ? cols.viz : c2;
            ctx.globalAlpha = Math.min(0.82, 0.2 + b * 0.6) * fade;
            ctx.fillRect(x + 2, y + 2, bw - 4, bh - 4);
          }
        }
      }
      ctx.strokeStyle = c;
      ctx.globalAlpha = 0.48 * fade;
      for (let row = 0; row * bh < H * 0.85; row++) {
        const y = row * bh;
        ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(W, y); ctx.stroke();
        const off = (row & 1) ? bw * 0.5 : 0;
        for (let x = -bw + off; x < W + bw; x += bw) {
          ctx.beginPath(); ctx.moveTo(x, y); ctx.lineTo(x, y + bh); ctx.stroke();
        }
      }
      // Warm comedy spotlight glow behind host
      const gx = W * 0.48, gy = H * 0.42;
      const rad = Math.min(W, H) * (0.32 + this.bass * 0.08);
      const grad = ctx.createRadialGradient(gx, gy, rad * 0.1, gx, gy, rad);
      grad.addColorStop(0, c2);
      grad.addColorStop(1, 'rgba(0,0,0,0)');
      ctx.fillStyle = grad;
      ctx.globalAlpha = 0.25 * fade;
      ctx.beginPath(); ctx.arc(gx, gy, rad, 0, Math.PI * 2); ctx.fill();
    } else if (opt === 8) { // Audio Wall: giant 16-band LED studio wall
      const bw = W / 16;
      const segs = 12;
      const sh = (H * 0.72) / segs;
      for (let i = 0; i < 16; i++) {
        const lv = Math.max(1, Math.round((bands[i] || 0) * segs));
        for (let s = 0; s < lv; s++) {
          ctx.fillStyle = s > segs * 0.7 ? c2 : c;
          ctx.globalAlpha = (0.32 + (s / segs) * 0.45) * fade;
          ctx.fillRect(i * bw + bw * 0.12, H * 0.78 - (s + 1) * sh, bw * 0.76, sh * 0.76);
        }
      }
    }
    ctx.restore();
  }

  // ---- LAYER 2: HOST (K1: 1..8) — Broad, unmistakable, audio-reactive features ----
  drawHost(ctx, opt, W, H, cols, bands, beat, fade) {
    const t = this.time;
    const S = Math.min(W, H);
    const voice = this.voice;
    const bass = this.bass;
    const bob = Math.sin(t * 2.8) * S * 0.015 - bass * S * 0.025;
    const cx = W * 0.48;
    const cy = H * 0.44 + bob;
    const r = S * 0.19; // Base head radius
    const cMain = cols.main;
    const cAcc = cols.viz;
    const cDark = cols.bd[0];

    ctx.save();
    ctx.globalAlpha = fade;
    ctx.strokeStyle = cMain;
    ctx.fillStyle = cMain;
    ctx.lineWidth = Math.max(3, S * 0.012);
    ctx.lineCap = 'round';
    ctx.lineJoin = 'round';

    const drawTorso = (sw = 1.65, sh = 1.6) => {
      ctx.fillStyle = cMain;
      ctx.beginPath();
      ctx.moveTo(cx - r * sw, cy + r * 2.1);
      ctx.quadraticCurveTo(cx - r * sw, cy + r * 0.9, cx, cy + r * 0.85);
      ctx.quadraticCurveTo(cx + r * sw, cy + r * 0.9, cx + r * sw, cy + r * 2.1);
      ctx.closePath();
      ctx.fill();
      ctx.strokeStyle = cDark;
      ctx.stroke();
      ctx.strokeStyle = cMain;
    };

    if (opt === 1) { // 1. News Anchor: blocky suit/tie, bold hair wave, thick brows, big talking mouth
      drawTorso(1.75);
      // Tie V-cutout + bold tie
      ctx.fillStyle = cDark;
      ctx.beginPath();
      ctx.moveTo(cx - r * 0.45, cy + r * 0.95);
      ctx.lineTo(cx, cy + r * 1.9);
      ctx.lineTo(cx + r * 0.45, cy + r * 0.95);
      ctx.closePath();
      ctx.fill();
      ctx.fillStyle = cAcc;
      ctx.beginPath();
      ctx.moveTo(cx - r * 0.14, cy + r * 1.0);
      ctx.lineTo(cx + r * 0.14, cy + r * 1.0);
      ctx.lineTo(cx + r * 0.2, cy + r * 1.7);
      ctx.lineTo(cx, cy + r * 1.95);
      ctx.lineTo(cx - r * 0.2, cy + r * 1.7);
      ctx.closePath();
      ctx.fill();
      // Broad square-jaw head
      ctx.fillStyle = cMain;
      ctx.beginPath();
      thRoundRect(ctx, cx - r * 0.84, cy - r * 0.95, r * 1.68, r * 1.88, r * 0.36);
      ctx.fill();
      // Sculpted swooped anchor hair cap
      ctx.fillStyle = cDark;
      ctx.beginPath();
      ctx.moveTo(cx - r * 0.92, cy - r * 0.35);
      ctx.quadraticCurveTo(cx - r * 0.95, cy - r * 1.25, cx + r * 0.15, cy - r * 1.15);
      ctx.quadraticCurveTo(cx + r * 1.05, cy - r * 1.1, cx + r * 0.9, cy - r * 0.32);
      ctx.quadraticCurveTo(cx + r * 0.15, cy - r * 0.72, cx - r * 0.92, cy - r * 0.35);
      ctx.fill();
      ctx.strokeStyle = cMain;
      ctx.stroke();
      // Thick audio-reactive eyebrows
      const browLift = voice * r * 0.16;
      ctx.fillStyle = cDark;
      ctx.fillRect(cx - r * 0.58, cy - r * 0.38 - browLift, r * 0.42, r * 0.13);
      ctx.fillRect(cx + r * 0.16, cy - r * 0.38 - browLift, r * 0.42, r * 0.13);
      // Broad bold eyes
      ctx.beginPath(); ctx.arc(cx - r * 0.36, cy - r * 0.12, r * 0.11, 0, Math.PI * 2); ctx.fill();
      ctx.beginPath(); ctx.arc(cx + r * 0.36, cy - r * 0.12, r * 0.11, 0, Math.PI * 2); ctx.fill();
      // Big talking jaw/mouth
      const mh = r * (0.1 + voice * 0.54);
      ctx.fillStyle = cDark;
      ctx.beginPath();
      thRoundRect(ctx, cx - r * 0.42, cy + r * 0.28, r * 0.84, mh, r * 0.14);
      ctx.fill();
      if (mh > r * 0.24) {
        ctx.fillStyle = cMain;
        ctx.fillRect(cx - r * 0.32, cy + r * 0.31, r * 0.64, r * 0.1);
      }
    } else if (opt === 2) { // 2. Charlie Chaplin: bowler hat bouncing, square mustache twitching, bow-tie
      drawTorso(1.55);
      // Bow-tie
      ctx.fillStyle = cDark;
      ctx.beginPath();
      ctx.moveTo(cx, cy + r * 1.02);
      ctx.lineTo(cx - r * 0.42, cy + r * 0.82);
      ctx.lineTo(cx - r * 0.42, cy + r * 1.22);
      ctx.closePath();
      ctx.moveTo(cx, cy + r * 1.02);
      ctx.lineTo(cx + r * 0.42, cy + r * 0.82);
      ctx.lineTo(cx + r * 0.42, cy + r * 1.22);
      ctx.closePath();
      ctx.fill();
      // Round-oval head
      ctx.fillStyle = cMain;
      ctx.beginPath(); ctx.ellipse(cx, cy, r * 0.82, r * 0.95, 0, 0, Math.PI * 2); ctx.fill();
      // Iconic Bowler Hat (pops upward on beats!)
      const hatPop = bass * r * 0.34;
      ctx.fillStyle = cDark;
      ctx.strokeStyle = cMain;
      ctx.beginPath();
      ctx.arc(cx, cy - r * 0.72 - hatPop, r * 0.72, Math.PI, 0);
      ctx.closePath();
      ctx.fill(); ctx.stroke();
      ctx.fillStyle = cMain;
      ctx.fillRect(cx - r * 1.08, cy - r * 0.76 - hatPop, r * 2.16, r * 0.16);
      // Wide expressive eyes + tilted brows
      ctx.fillStyle = cDark;
      ctx.beginPath(); ctx.arc(cx - r * 0.32, cy - r * 0.16, r * 0.14, 0, Math.PI * 2); ctx.fill();
      ctx.beginPath(); ctx.arc(cx + r * 0.32, cy - r * 0.16, r * 0.14, 0, Math.PI * 2); ctx.fill();
      // Iconic square toothbrush mustache (twitches with voice!)
      const stacheY = cy + r * 0.14 - voice * r * 0.14;
      ctx.fillRect(cx - r * 0.24, stacheY, r * 0.48, r * 0.2);
      // Expressive mouth below mustache
      const mh = r * (0.08 + voice * 0.38);
      ctx.beginPath();
      ctx.ellipse(cx, cy + r * 0.5 + mh * 0.2, r * 0.3, mh, 0, 0, Math.PI * 2);
      ctx.fill();
    } else if (opt === 3) { // 3. Monster: blocky head + twin big horns + huge toothy chomping jaw
      drawTorso(1.9);
      // Big curved horns
      ctx.fillStyle = cAcc;
      for (const s of [-1, 1]) {
        ctx.beginPath();
        ctx.moveTo(cx + s * r * 0.65, cy - r * 0.78);
        ctx.quadraticCurveTo(cx + s * r * 1.45, cy - r * 1.0, cx + s * r * 1.25, cy - r * 1.62 - bass * r * 0.2);
        ctx.quadraticCurveTo(cx + s * r * 0.95, cy - r * 1.15, cx + s * r * 0.38, cy - r * 0.9);
        ctx.closePath();
        ctx.fill();
      }
      // Broad monster skull
      ctx.fillStyle = cMain;
      ctx.beginPath();
      thRoundRect(ctx, cx - r * 1.02, cy - r * 0.92, r * 2.04, r * 1.88, r * 0.28);
      ctx.fill();
      // Glowing slanted angry eyes
      ctx.fillStyle = cDark;
      ctx.beginPath();
      ctx.moveTo(cx - r * 0.72, cy - r * 0.45);
      ctx.lineTo(cx - r * 0.16, cy - r * 0.22);
      ctx.lineTo(cx - r * 0.65, cy - r * 0.08);
      ctx.closePath();
      ctx.moveTo(cx + r * 0.72, cy - r * 0.45);
      ctx.lineTo(cx + r * 0.16, cy - r * 0.22);
      ctx.lineTo(cx + r * 0.65, cy - r * 0.08);
      ctx.closePath();
      ctx.fill();
      // Massive chomping jaw with big triangle fangs
      const jawOpen = r * (0.16 + voice * 0.66);
      const my = cy + r * 0.14;
      ctx.fillStyle = cDark;
      ctx.fillRect(cx - r * 0.76, my, r * 1.52, jawOpen);
      ctx.fillStyle = cMain;
      for (let i = 0; i < 4; i++) {
        const tx = cx - r * 0.62 + i * r * 0.41;
        const th = Math.min(jawOpen * 0.55, r * 0.28);
        ctx.beginPath(); ctx.moveTo(tx, my); ctx.lineTo(tx + r * 0.12, my + th); ctx.lineTo(tx + r * 0.24, my); ctx.fill();
        ctx.beginPath(); ctx.moveTo(tx + r * 0.08, my + jawOpen); ctx.lineTo(tx + r * 0.2, my + jawOpen - th); ctx.lineTo(tx + r * 0.32, my + jawOpen); ctx.fill();
      }
    } else if (opt === 4) { // 4. Robot: boxy TV head, twin sparking antennae, LED bar-grille mouth
      drawTorso(1.65);
      // Twin bobbing antennae
      const antBounce = bass * r * 0.22;
      ctx.strokeStyle = cMain;
      for (const s of [-1, 1]) {
        const ax = cx + s * r * 0.55;
        ctx.beginPath(); ctx.moveTo(ax, cy - r * 0.85); ctx.lineTo(ax + s * r * 0.2, cy - r * 1.42 - antBounce); ctx.stroke();
        ctx.fillStyle = cAcc;
        ctx.beginPath(); ctx.arc(ax + s * r * 0.2, cy - r * 1.48 - antBounce, r * (0.15 + beat * 0.09), 0, Math.PI * 2); ctx.fill();
      }
      // Boxy head + ear bolts
      ctx.fillStyle = cMain;
      ctx.fillRect(cx - r * 1.15, cy - r * 0.22, r * 2.3, r * 0.44);
      ctx.beginPath(); thRoundRect(ctx, cx - r * 0.96, cy - r * 0.88, r * 1.92, r * 1.76, r * 0.16); ctx.fill();
      // Glowing square LED eyes
      const eyeS = r * (0.26 + bass * 0.08);
      ctx.fillStyle = cDark;
      ctx.fillRect(cx - r * 0.64, cy - r * 0.46, r * 0.48, r * 0.42);
      ctx.fillRect(cx + r * 0.16, cy - r * 0.46, r * 0.48, r * 0.42);
      ctx.fillStyle = cAcc;
      ctx.fillRect(cx - r * 0.4 - eyeS * 0.5, cy - r * 0.25 - eyeS * 0.5, eyeS, eyeS);
      ctx.fillRect(cx + r * 0.4 - eyeS * 0.5, cy - r * 0.25 - eyeS * 0.5, eyeS, eyeS);
      // Horizontal segmented LED audio-bar mouth grille
      ctx.fillStyle = cDark;
      ctx.fillRect(cx - r * 0.72, cy + r * 0.14, r * 1.44, r * 0.56);
      const bars = 7;
      const bw = (r * 1.3) / bars;
      ctx.fillStyle = cAcc;
      for (let i = 0; i < bars; i++) {
        const b = Math.max(0.15, Math.min(1, (bands[2 + i * 2] || 0) * 1.2 + voice * 0.5));
        const bh = b * r * 0.46;
        ctx.fillRect(cx - r * 0.65 + i * bw + bw * 0.12, cy + r * 0.42 - bh * 0.5, bw * 0.76, bh);
      }
    } else if (opt === 5) { // 5. Clown: big puffy side-hair tufts, giant pulsing nose, wide grin, ruffled collar
      drawTorso(1.65);
      // Zig-zag ruffled collar
      ctx.fillStyle = cAcc;
      ctx.beginPath();
      for (let i = 0; i <= 8; i++) {
        const px = cx - r * 1.05 + (i / 8) * r * 2.1;
        const py = cy + r * ((i & 1) ? 1.25 : 0.9);
        if (i === 0) ctx.moveTo(px, py); else ctx.lineTo(px, py);
      }
      ctx.lineTo(cx + r * 1.05, cy + r * 0.85);
      ctx.lineTo(cx - r * 1.05, cy + r * 0.85);
      ctx.closePath();
      ctx.fill();
      // Giant puffy side-hair tufts (bounce on beats!)
      ctx.fillStyle = cAcc;
      const puff = r * (0.42 + bass * 0.14);
      for (const s of [-1, 1]) {
        ctx.beginPath(); ctx.arc(cx + s * r * 0.95, cy - r * 0.42, puff, 0, Math.PI * 2); ctx.fill();
        ctx.beginPath(); ctx.arc(cx + s * r * 1.02, cy + r * 0.02, puff * 0.85, 0, Math.PI * 2); ctx.fill();
      }
      // Round clown face
      ctx.fillStyle = cMain;
      ctx.beginPath(); ctx.arc(cx, cy, r * 0.9, 0, Math.PI * 2); ctx.fill();
      // Broad eyes
      ctx.fillStyle = cDark;
      ctx.beginPath(); ctx.arc(cx - r * 0.34, cy - r * 0.34, r * 0.13, 0, Math.PI * 2); ctx.fill();
      ctx.beginPath(); ctx.arc(cx + r * 0.34, cy - r * 0.34, r * 0.13, 0, Math.PI * 2); ctx.fill();
      // Wide grin mouth cleanly BELOW nose (top lip anchored at cy + 0.33r, expands downward)
      const mh = r * (0.12 + voice * 0.34);
      ctx.fillStyle = cDark;
      ctx.beginPath();
      ctx.moveTo(cx - r * 0.52, cy + r * 0.33);
      ctx.lineTo(cx + r * 0.52, cy + r * 0.33);
      ctx.quadraticCurveTo(cx + r * 0.48, cy + r * 0.33 + mh * 1.45, cx, cy + r * 0.33 + mh * 1.35);
      ctx.quadraticCurveTo(cx - r * 0.48, cy + r * 0.33 + mh * 1.45, cx - r * 0.52, cy + r * 0.33);
      ctx.closePath();
      ctx.fill();
      // Giant honking pulsing round nose (positioned cleanly above mouth, drawn last)
      ctx.fillStyle = cAcc;
      ctx.beginPath(); ctx.arc(cx, cy - r * 0.04, r * (0.2 + bass * 0.11), 0, Math.PI * 2); ctx.fill();
      ctx.strokeStyle = cDark; ctx.stroke();
    } else if (opt === 6) { // 6. Frog: wide flat head, giant top bulging eyes, wide croaking mouth + throat sac
      drawTorso(1.55);
      // Inflating throat sac swelling on bass/voice!
      const sacR = r * (0.48 + (bass * 0.35 + voice * 0.35));
      ctx.fillStyle = cAcc;
      ctx.beginPath(); ctx.ellipse(cx, cy + r * 0.82, sacR * 1.15, sacR * 0.82, 0, 0, Math.PI * 2); ctx.fill();
      // Wide flat frog head
      ctx.fillStyle = cMain;
      ctx.beginPath(); ctx.ellipse(cx, cy + r * 0.05, r * 1.18, r * 0.72, 0, 0, Math.PI * 2); ctx.fill();
      // Giant bulging top-mounted eyes
      for (const s of [-1, 1]) {
        const ex = cx + s * r * 0.62;
        const ey = cy - r * 0.62 - bass * r * 0.1;
        ctx.fillStyle = cMain;
        ctx.beginPath(); ctx.arc(ex, ey, r * 0.44, 0, Math.PI * 2); ctx.fill();
        ctx.fillStyle = cDark;
        ctx.beginPath(); ctx.arc(ex, ey, r * 0.24, 0, Math.PI * 2); ctx.fill();
        ctx.fillStyle = cAcc;
        ctx.beginPath(); ctx.arc(ex + s * r * 0.06, ey - r * 0.05, r * 0.08, 0, Math.PI * 2); ctx.fill();
      }
      // Super-wide croaking mouth
      const mh = r * (0.08 + voice * 0.54);
      ctx.fillStyle = cDark;
      ctx.beginPath();
      ctx.ellipse(cx, cy + r * 0.26, r * 0.92, mh, 0, 0, Math.PI * 2);
      ctx.fill();
    } else if (opt === 7) { // 7. Giant Baby: massive round head, single top curl, huge wide eyes, big cheeks, wide open mouth
      drawTorso(1.1); // Tiny shoulders under giant head!
      const br = r * 1.24;
      // Single bold curly hair loop on top
      ctx.strokeStyle = cMain;
      ctx.lineWidth = Math.max(4, S * 0.018);
      ctx.beginPath();
      ctx.arc(cx, cy - br * 1.02 - bass * r * 0.1, br * 0.22, Math.PI * 0.35, Math.PI * 2.15);
      ctx.stroke();
      // Big round ears
      ctx.fillStyle = cMain;
      ctx.beginPath(); ctx.arc(cx - br * 0.96, cy, br * 0.22, 0, Math.PI * 2); ctx.fill();
      ctx.beginPath(); ctx.arc(cx + br * 0.96, cy, br * 0.22, 0, Math.PI * 2); ctx.fill();
      // Massive round baby head
      ctx.beginPath(); ctx.arc(cx, cy, br, 0, Math.PI * 2); ctx.fill();
      // Big glowing cheeks
      ctx.fillStyle = cAcc;
      ctx.globalAlpha = 0.55 * fade;
      ctx.beginPath(); ctx.arc(cx - br * 0.55, cy + br * 0.16, br * 0.22, 0, Math.PI * 2); ctx.fill();
      ctx.beginPath(); ctx.arc(cx + br * 0.55, cy + br * 0.16, br * 0.22, 0, Math.PI * 2); ctx.fill();
      ctx.globalAlpha = fade;
      // Huge wide round eyes
      ctx.fillStyle = cDark;
      ctx.beginPath(); ctx.arc(cx - br * 0.36, cy - br * 0.18, br * 0.16, 0, Math.PI * 2); ctx.fill();
      ctx.beginPath(); ctx.arc(cx + br * 0.36, cy - br * 0.18, br * 0.16, 0, Math.PI * 2); ctx.fill();
      ctx.fillStyle = cMain;
      ctx.beginPath(); ctx.arc(cx - br * 0.4, cy - br * 0.23, br * 0.055, 0, Math.PI * 2); ctx.fill();
      ctx.beginPath(); ctx.arc(cx + br * 0.32, cy - br * 0.23, br * 0.055, 0, Math.PI * 2); ctx.fill();
      // Wide crying/giggling mouth
      const mh = br * (0.12 + voice * 0.44);
      ctx.fillStyle = cDark;
      ctx.beginPath(); ctx.ellipse(cx, cy + br * 0.36, br * (0.28 + voice * 0.16), mh, 0, 0, Math.PI * 2); ctx.fill();
    } else if (opt === 8) { // 8. Ghost: floating wavy sheet silhouette, big hollow oval eyes & tall O-mouth
      const hover = Math.sin(t * 2.4) * r * 0.22;
      const gy = cy + hover;
      ctx.fillStyle = cMain;
      ctx.beginPath();
      ctx.arc(cx, gy - r * 0.22, r * 1.05, Math.PI, 0);
      ctx.lineTo(cx + r * 1.12, gy + r * 1.85);
      // Undulating wavy hem
      for (let i = 4; i >= 0; i--) {
        const px = cx - r * 1.12 + (i / 4) * r * 2.24;
        const wy = gy + r * 1.85 + Math.sin(t * 5.2 + i * 1.8) * r * 0.24;
        ctx.lineTo(px, wy);
      }
      ctx.closePath();
      ctx.fill();
      // Big hollow oval eyes
      ctx.fillStyle = cDark;
      ctx.beginPath(); ctx.ellipse(cx - r * 0.36, gy - r * 0.26, r * 0.18, r * (0.28 + bass * 0.08), 0, 0, Math.PI * 2); ctx.fill();
      ctx.beginPath(); ctx.ellipse(cx + r * 0.36, gy - r * 0.26, r * 0.18, r * (0.28 + bass * 0.08), 0, 0, Math.PI * 2); ctx.fill();
      // Big hollow O-mouth stretching vertically with voice
      ctx.beginPath();
      ctx.ellipse(cx, gy + r * 0.36, r * (0.22 + voice * 0.16), r * (0.16 + voice * 0.52), 0, 0, Math.PI * 2);
      ctx.fill();
    }
    ctx.restore();
  }

  // ---- LAYER 3: DESK (K2: 1..8) — Bold desk / desk-like props in front of Host ----
  drawDesk(ctx, opt, W, H, cols, bands, beat, fade) {
    const t = this.time;
    const S = Math.min(W, H);
    const deskY = H * 0.72;
    const deskH = H - deskY + 4;
    const c = cols.bg;
    const cAcc = cols.viz;
    const cDark = cols.bd[0];

    ctx.save();
    ctx.globalAlpha = fade;
    ctx.lineWidth = Math.max(2.5, S * 0.008);
    ctx.lineJoin = 'round';

    const fillDeskSlab = (topY = deskY, inset = 0) => {
      ctx.fillStyle = cDark;
      ctx.fillRect(inset, topY, W - inset * 2, H - topY + 4);
      ctx.fillStyle = c;
      ctx.globalAlpha = 0.28 * fade;
      ctx.fillRect(inset, topY, W - inset * 2, H - topY + 4);
      ctx.globalAlpha = fade;
      ctx.strokeStyle = c;
      ctx.strokeRect(inset, topY, W - inset * 2, H - topY + 4);
    };

    if (opt === 1) { // 1. News Desk: curved broadcast desk + glowing stripe + mic boom + papers
      ctx.fillStyle = cDark;
      ctx.beginPath();
      ctx.moveTo(0, H);
      ctx.lineTo(W * 0.06, deskY);
      ctx.quadraticCurveTo(W * 0.5, deskY - H * 0.05, W * 0.94, deskY);
      ctx.lineTo(W, H);
      ctx.closePath();
      ctx.fill();
      ctx.fillStyle = c;
      ctx.globalAlpha = 0.3 * fade;
      ctx.fill();
      ctx.globalAlpha = fade;
      ctx.strokeStyle = c;
      ctx.stroke();
      // Glowing broadcast front stripe
      ctx.fillStyle = cAcc;
      ctx.fillRect(W * 0.1, deskY + deskH * 0.28, W * 0.8, Math.max(5, H * 0.025));
      // Paper stack + desk microphone
      ctx.fillStyle = c;
      ctx.fillRect(W * 0.24, deskY - H * 0.025, W * 0.14, H * 0.025);
      ctx.strokeStyle = c;
      ctx.beginPath();
      ctx.moveTo(W * 0.62, deskY);
      ctx.lineTo(W * 0.58, deskY - H * 0.09);
      ctx.stroke();
      ctx.fillStyle = cAcc;
      ctx.beginPath(); ctx.arc(W * 0.57, deskY - H * 0.095, S * 0.022, 0, Math.PI * 2); ctx.fill();
    } else if (opt === 2) { // 2. DJ Booth: twin spinning turntables + mixer VU bars
      fillDeskSlab(deskY, W * 0.04);
      for (const px of [W * 0.24, W * 0.76]) {
        const pr = Math.min(W * 0.11, deskH * 0.38);
        const py = deskY + deskH * 0.45;
        ctx.fillStyle = cDark;
        ctx.beginPath(); ctx.arc(px, py, pr, 0, Math.PI * 2); ctx.fill();
        ctx.strokeStyle = c; ctx.stroke();
        const ang = t * 4.5;
        ctx.fillStyle = cAcc;
        ctx.beginPath(); ctx.arc(px + Math.cos(ang) * pr * 0.55, py + Math.sin(ang) * pr * 0.55, pr * 0.18, 0, Math.PI * 2); ctx.fill();
        ctx.beginPath(); ctx.arc(px, py, pr * 0.2, 0, Math.PI * 2); ctx.fill();
      }
      // Center mixer VU bars
      for (let i = 0; i < 6; i++) {
        const h = (0.18 + (bands[i * 2] || 0) * 0.72) * deskH * 0.68;
        ctx.fillStyle = (i === 2 || i === 3) ? cAcc : c;
        ctx.fillRect(W * 0.41 + i * W * 0.03, deskY + deskH * 0.82 - h, W * 0.022, h);
      }
    } else if (opt === 3) { // 3. Synth Console: bold piano keys + knobs + small glowing LCD
      fillDeskSlab(deskY, W * 0.04);
      // White & black keys across front
      const keys = 14;
      const kw = (W * 0.84) / keys;
      const kx0 = W * 0.08;
      const ky = deskY + deskH * 0.36;
      const kh = deskH * 0.52;
      for (let i = 0; i < keys; i++) {
        const lit = (bands[i & 15] || 0) > 0.52;
        ctx.fillStyle = lit ? cAcc : c;
        ctx.fillRect(kx0 + i * kw + 1, ky, kw - 2, kh);
      }
      ctx.fillStyle = cDark;
      for (let i = 0; i < keys - 1; i++) {
        if ((i % 7) !== 2 && (i % 7) !== 6) {
          ctx.fillRect(kx0 + (i + 0.68) * kw, ky, kw * 0.64, kh * 0.58);
        }
      }
      // Top knobs & mini LCD
      ctx.fillStyle = cAcc;
      ctx.fillRect(W * 0.1, deskY + deskH * 0.08, W * 0.22, deskH * 0.18);
      for (let i = 0; i < 6; i++) {
        ctx.fillStyle = c;
        ctx.beginPath(); ctx.arc(W * 0.42 + i * W * 0.08, deskY + deskH * 0.17, S * 0.018, 0, Math.PI * 2); ctx.fill();
      }
    } else if (opt === 4) { // 4. Podium: centered press-conference lectern + twin mics + emblem
      const pw = W * 0.38;
      const px = W * 0.48 - pw * 0.5;
      ctx.fillStyle = cDark;
      ctx.beginPath();
      ctx.moveTo(px - W * 0.04, deskY - H * 0.02);
      ctx.lineTo(px + pw + W * 0.04, deskY - H * 0.02);
      ctx.lineTo(px + pw, H);
      ctx.lineTo(px, H);
      ctx.closePath();
      ctx.fill();
      ctx.fillStyle = c;
      ctx.globalAlpha = 0.32 * fade;
      ctx.fill();
      ctx.globalAlpha = fade;
      ctx.strokeStyle = c;
      ctx.stroke();
      // Glowing podium seal
      ctx.fillStyle = cAcc;
      ctx.beginPath(); ctx.arc(W * 0.48, deskY + deskH * 0.42, S * 0.055 * (1 + beat * 0.15), 0, Math.PI * 2); ctx.fill();
      // Twin gooseneck mics
      for (const s of [-1, 1]) {
        ctx.strokeStyle = c;
        ctx.beginPath();
        ctx.moveTo(W * 0.48 + s * pw * 0.34, deskY - H * 0.02);
        ctx.quadraticCurveTo(W * 0.48 + s * pw * 0.22, deskY - H * 0.11, W * 0.48 + s * pw * 0.14, deskY - H * 0.09);
        ctx.stroke();
        ctx.fillStyle = cAcc;
        ctx.beginPath(); ctx.arc(W * 0.48 + s * pw * 0.14, deskY - H * 0.09, S * 0.018, 0, Math.PI * 2); ctx.fill();
      }
    } else if (opt === 5) { // 5. Bar Counter: sleek bar top + neon strip + martini glass & bottles
      fillDeskSlab(deskY, 0);
      ctx.fillStyle = cAcc;
      ctx.fillRect(0, deskY + deskH * 0.12, W, Math.max(4, H * 0.02));
      // Big iconic martini glass on left
      const gx = W * 0.22, gy = deskY;
      ctx.strokeStyle = cAcc;
      ctx.fillStyle = cAcc;
      ctx.beginPath();
      ctx.moveTo(gx - S * 0.06, gy - S * 0.11);
      ctx.lineTo(gx + S * 0.06, gy - S * 0.11);
      ctx.lineTo(gx, gy - S * 0.045);
      ctx.closePath();
      ctx.fill();
      ctx.beginPath(); ctx.moveTo(gx, gy - S * 0.045); ctx.lineTo(gx, gy); ctx.moveTo(gx - S * 0.035, gy); ctx.lineTo(gx + S * 0.035, gy); ctx.stroke();
      // Twin bottles on right
      for (let i = 0; i < 2; i++) {
        const bx = W * 0.72 + i * S * 0.08;
        ctx.fillStyle = i === 0 ? c : cAcc;
        ctx.fillRect(bx, gy - S * 0.09, S * 0.042, S * 0.09);
        ctx.fillRect(bx + S * 0.012, gy - S * 0.13, S * 0.018, S * 0.042);
      }
    } else if (opt === 6) { // 6. Arcade Cabinet: slanted arcade deck + joystick + glowing mash buttons
      fillDeskSlab(deskY, W * 0.03);
      // Joystick on left (tilts on beats!)
      const jx = W * 0.24, jy = deskY + deskH * 0.35;
      const tilt = Math.sin(t * 7) * S * 0.035 * (0.4 + this.bass);
      ctx.strokeStyle = c;
      ctx.lineWidth = Math.max(4, S * 0.015);
      ctx.beginPath(); ctx.moveTo(jx, jy); ctx.lineTo(jx + tilt, jy - S * 0.11); ctx.stroke();
      ctx.fillStyle = cAcc;
      ctx.beginPath(); ctx.arc(jx + tilt, jy - S * 0.12, S * 0.038, 0, Math.PI * 2); ctx.fill();
      // 6 big glowing arcade buttons
      for (let i = 0; i < 6; i++) {
        const bx = W * 0.44 + (i % 3) * S * 0.095;
        const by = deskY + deskH * (i < 3 ? 0.32 : 0.62);
        const lit = (bands[(i * 2) & 15] || 0) > 0.4;
        ctx.fillStyle = lit ? cAcc : c;
        ctx.beginPath(); ctx.ellipse(bx, by, S * 0.036, S * 0.022, 0, 0, Math.PI * 2); ctx.fill();
      }
    } else if (opt === 7) { // 7. Control Panel: sci-fi mission console + radar + levers + blinking buttons
      fillDeskSlab(deskY, W * 0.02);
      // Mini radar scope
      const rx = W * 0.2, ry = deskY + deskH * 0.5;
      const rr = Math.min(W * 0.09, deskH * 0.38);
      ctx.fillStyle = cDark;
      ctx.beginPath(); ctx.arc(rx, ry, rr, 0, Math.PI * 2); ctx.fill();
      ctx.strokeStyle = cAcc; ctx.stroke();
      ctx.beginPath(); ctx.moveTo(rx, ry); ctx.lineTo(rx + Math.cos(t * 3.5) * rr, ry + Math.sin(t * 3.5) * rr); ctx.stroke();
      // Blinking status matrix
      for (let i = 0; i < 8; i++) {
        const bx = W * 0.36 + (i % 4) * W * 0.075;
        const by = deskY + deskH * (i < 4 ? 0.22 : 0.56);
        const on = ((Math.floor(t * 5) + i) % 3) === 0 || (bands[i * 2] || 0) > 0.5;
        ctx.fillStyle = on ? cAcc : c;
        ctx.globalAlpha = (on ? 0.95 : 0.32) * fade;
        ctx.fillRect(bx, by, W * 0.055, deskH * 0.22);
      }
      ctx.globalAlpha = fade;
      // Twin chunky levers on right
      for (let i = 0; i < 2; i++) {
        const lx = W * 0.74 + i * W * 0.1;
        const pos = Math.sin(t * 2.5 + i * 2) * deskH * 0.2;
        ctx.fillStyle = cDark;
        ctx.fillRect(lx, deskY + deskH * 0.18, W * 0.025, deskH * 0.64);
        ctx.fillStyle = cAcc;
        ctx.fillRect(lx - W * 0.02, deskY + deskH * 0.45 + pos, W * 0.065, deskH * 0.14);
      }
    } else if (opt === 8) { // 8. Cauldron Altar: stone ledge + bubbling cauldron + twin candles
      fillDeskSlab(deskY + H * 0.02, W * 0.03);
      // Big round cauldron centered
      const cx = W * 0.48, cy = deskY + H * 0.04;
      const cr = S * 0.13;
      ctx.fillStyle = cDark;
      ctx.beginPath(); ctx.arc(cx, cy, cr, 0, Math.PI * 2); ctx.fill();
      ctx.strokeStyle = c; ctx.stroke();
      ctx.fillStyle = cAcc;
      ctx.fillRect(cx - cr * 0.85, cy - cr * 0.62, cr * 1.7, cr * 0.22);
      // Rising audio bubbles
      for (let i = 0; i < 6; i++) {
        const p = thWrap(t * 0.9 + i * 0.17, 1);
        const bx = cx + (thNoise(i * 5.1) - 0.5) * cr * 1.2;
        const by = cy - cr * 0.65 - p * S * 0.14;
        ctx.beginPath(); ctx.arc(bx, by, S * (0.012 + (1 - p) * 0.015) * (1 + this.bass * 0.6), 0, Math.PI * 2); ctx.fill();
      }
      // Twin flickering candles
      for (const sx of [W * 0.18, W * 0.8]) {
        ctx.fillStyle = c;
        ctx.fillRect(sx - S * 0.022, deskY - S * 0.08, S * 0.044, S * 0.1);
        ctx.fillStyle = cAcc;
        ctx.beginPath();
        ctx.ellipse(sx, deskY - S * 0.11, S * 0.018, S * (0.032 + beat * 0.015), 0, 0, Math.PI * 2);
        ctx.fill();
      }
    }
    ctx.restore();
  }

  // ---- LAYER 4: AD SCREEN (K3: 1..8) — Large Chunky Pixels (Bottom Broadcast Banner Only) ----
  drawAdScreen(ctx, opt, W, H, cols, beat, fade) {
    const t = this.time;
    const S = Math.min(W, H);
    const cell = Math.max(4, Math.floor(S / 64)); // Bold unmistakable chunky pixels!
    const bannerRows = 9;
    const bh = bannerRows * cell;
    const oy = H - bh;
    const cFg = cols.viz;
    const cAlt = cols.main;
    const cDark = cols.bd[0];
    const blink = Math.floor(t * 3.5) & 1;

    ctx.save();
    ctx.globalAlpha = fade;

    // Bottom chunky-pixel Ad Screen panel + alternating pixel border
    ctx.fillStyle = cDark;
    ctx.globalAlpha = 0.92 * fade;
    ctx.fillRect(0, oy - cell, W, bh + cell + 4);
    ctx.globalAlpha = fade;
    const totalCols = Math.ceil(W / cell);
    ctx.fillStyle = blink ? cFg : cAlt;
    for (let x = 0; x < totalCols; x++) {
      if ((x + blink) & 1) ctx.fillRect(x * cell, oy - cell, cell - 1, cell - 1);
    }

    // Left chunky pixel badge/icon box (cols 1..13) + divider
    const badgeW = 14;
    const textOx = (badgeW + 1) * cell;
    const textCols = Math.max(8, totalCols - badgeW - 1);
    ctx.fillStyle = cFg;
    ctx.fillRect(badgeW * cell, oy, Math.max(2, cell - 1), bh);

    if (opt === 1) { // 1. BUY NOW!
      thDrawPxText(ctx, blink ? '$$$' : 'BUY', 1, 2, cell, 0, oy, blink ? cAlt : cFg, badgeW);
    } else if (opt === 2) { // 2. BREAKING NEWS
      if (blink || beat > 0.45) {
        ctx.fillStyle = cFg;
        ctx.fillRect(cell, oy + cell, 12 * cell, 7 * cell);
        thDrawPxText(ctx, 'HOT', 2, 2, cell, 0, oy, cDark, badgeW);
      } else {
        thDrawPxText(ctx, 'HOT', 2, 2, cell, 0, oy, cFg, badgeW);
      }
    } else if (opt === 3) { // 3. OBEY + blinking hypnotic pixel eye
      const eyeOpen = ['..######..', '.##....##.', '##..##..##', '.##....##.', '..######..'];
      const eyeBlink = ['..........', '..........', '##########', '..........', '..........'];
      thDrawPxSprite(ctx, beat > 0.68 ? eyeBlink : eyeOpen, 2, 2, cell, 0, oy, cAlt);
    } else if (opt === 4) { // 4. FREE PIZZA
      const pizza = ['....#....', '...###...', '..##.##..', '.#######.', '#########'];
      thDrawPxSprite(ctx, pizza, 2, 2, cell, 0, oy, blink ? cAlt : cFg);
    } else if (opt === 5) { // 5. CALL 555
      const phone = ['.#######.', '##.....##', '..#####..', '.#######.', '#########'];
      thDrawPxSprite(ctx, phone, 2, 2, cell, 0, oy, blink ? cFg : cAlt);
    } else if (opt === 6) { // 6. TEST PATTERN
      const barCols = [cFg, cAlt, cols.bg, cols.mid, cols.far, cFg];
      for (let i = 0; i < 6; i++) {
        ctx.fillStyle = barCols[(i + Math.floor(t * 2.5)) % barCols.length];
        ctx.fillRect((1 + i * 2) * cell, oy + cell, cell * 2, cell * 7);
      }
    } else if (opt === 7) { // 7. SODA POP
      const can = ['.####.', '######', '##..##', '######', '.####.'];
      thDrawPxSprite(ctx, can, 4, 3, cell, 0, oy, cFg);
      const bY = Math.floor(t * 6) & 1;
      ctx.fillStyle = cAlt;
      ctx.fillRect((5 + bY) * cell, oy + (1 + bY) * cell, cell - 1, cell - 1);
      ctx.fillRect((8 - bY) * cell, oy + (2 - bY) * cell, cell - 1, cell - 1);
    } else if (opt === 8) { // 8. VOTE YES
      const check = ['......#', '.....##', '#...##.', '##.##..', '.###...'];
      thDrawPxSprite(ctx, check, 3, 2, cell, 0, oy, blink ? cAlt : cFg);
    }

    // Scrolling / flashing large-pixel marquee across the bottom banner
    const tickerTexts = [
      '',
      'BUY NOW! * BIG SALE! * $$$ * ',
      'BREAKING NEWS * LIVE BROADCAST * ',
      'OBEY * STAY TUNED * DO NOT ADJUST * ',
      'FREE PIZZA * HOT & FRESH * CALL NOW * ',
      'CALL 555-0199 * OPERATORS STANDING BY * ',
      'TEST PATTERN * PLEASE STAND BY * ',
      'DRINK FIZZ! * ICE COLD SODA POP! * ',
      'VOTE YES! * MAKE YOUR VOICE HEARD! * ',
    ];
    const msg = tickerTexts[opt] || '';
    const span = msg.length * 4;
    if (span > 0) {
      const off = Math.floor(t * 10) % span;
      for (let rep = -off; rep < textCols + span; rep += span) {
        thDrawPxText(ctx, msg, rep, 2, cell, textOx, oy, blink ? cFg : cAlt, textCols);
      }
    }
    ctx.restore();
  }

  // ---- LAYER 5 (Front): ATMOSPHERE (K5: 1..8, modulated by K7 Opacity) ----
  drawAtmosphere(ctx, opt, W, H, cols, beat, atmoAlpha, fade) {
    if (atmoAlpha <= 0.01) return;
    const t = this.time;
    const S = Math.min(W, H);
    const c = cols.mid;
    const c2 = cols.main;

    ctx.save();
    ctx.strokeStyle = c;
    ctx.fillStyle = c;

    if (opt === 1) { // 1. Smoke: drifting rising smoke plumes
      for (let i = 0; i < 16; i++) {
        const p = thWrap(t * 0.18 + thNoise(i * 4.3), 1);
        const x = thNoise(i * 9.7) * W + Math.sin(t * 1.4 + i) * S * 0.08;
        const y = H * (1.05 - p * 1.15);
        const rad = S * (0.045 + p * 0.095) * (1 + this.bass * 0.25);
        ctx.globalAlpha = (1 - p) * 0.34 * atmoAlpha * fade;
        ctx.beginPath(); ctx.arc(x, y, rad, 0, Math.PI * 2); ctx.fill();
      }
    } else if (opt === 2) { // 2. Wind & Leaves: sweeping streamlines + tumbling leaves
      ctx.globalAlpha = 0.52 * atmoAlpha * fade;
      ctx.lineWidth = Math.max(2, S * 0.006);
      for (let i = 0; i < 6; i++) {
        const x = thWrap(t * W * 0.55 + i * W * 0.28, W * 1.4) - W * 0.2;
        const y = H * (0.12 + thNoise(i * 6.1) * 0.72);
        ctx.beginPath();
        ctx.moveTo(x, y);
        ctx.quadraticCurveTo(x + W * 0.1, y - H * 0.04, x + W * 0.2, y);
        ctx.stroke();
      }
      ctx.globalAlpha = 0.85 * atmoAlpha * fade;
      for (let i = 0; i < 14; i++) {
        const x = thWrap(t * W * (0.28 + thNoise(i * 2.1) * 0.25) + thNoise(i * 8.3) * W, W + 40) - 20;
        const y = thWrap(thNoise(i * 3.7) * H + Math.sin(t * 2.4 + i) * H * 0.08 + t * H * 0.07, H);
        ctx.save();
        ctx.translate(x, y);
        ctx.rotate(t * 3.2 + i);
        ctx.beginPath(); ctx.ellipse(0, 0, S * 0.028, S * 0.012, 0, 0, Math.PI * 2); ctx.fill();
        ctx.restore();
      }
    } else if (opt === 3) { // 3. Rain: slanted falling streaks + desk splash ticks
      ctx.globalAlpha = 0.72 * atmoAlpha * fade;
      ctx.lineWidth = Math.max(2, S * 0.005);
      for (let i = 0; i < 38; i++) {
        const x = thWrap(thNoise(i * 7.7) * W - t * W * 0.18, W);
        const y = thWrap(thNoise(i * 11.1) * H + t * H * (0.95 + thNoise(i * 3.3) * 0.5), H);
        const len = S * (0.045 + thNoise(i * 2.7) * 0.04);
        ctx.beginPath(); ctx.moveTo(x, y); ctx.lineTo(x - len * 0.35, y + len); ctx.stroke();
      }
    } else if (opt === 4) { // 4. Confetti: tumbling festive rectangles
      for (let i = 0; i < 28; i++) {
        const x = thWrap(thNoise(i * 5.9) * W + Math.sin(t * 2 + i) * S * 0.05, W);
        const y = thWrap(thNoise(i * 8.1) * H + t * H * (0.22 + thNoise(i * 2.3) * 0.2), H);
        ctx.fillStyle = (i % 3 === 0) ? c2 : ((i % 3 === 1) ? cols.viz : c);
        ctx.globalAlpha = 0.85 * atmoAlpha * fade;
        ctx.save();
        ctx.translate(x, y);
        ctx.rotate(t * 4.5 + i * 1.7);
        ctx.fillRect(-S * 0.016, -S * 0.008, S * 0.032, S * 0.016);
        ctx.restore();
      }
    } else if (opt === 5) { // 5. CRT Glitch: horizontal scan-tear bars & tracking static
      const bars = 5 + Math.floor(beat * 6);
      for (let i = 0; i < bars; i++) {
        const y = thNoise(Math.floor(t * 14) + i * 13.7) * H;
        const h = Math.max(3, thNoise(i * 4.1 + Math.floor(t * 9)) * S * 0.04);
        ctx.fillStyle = (i & 1) ? c2 : c;
        ctx.globalAlpha = (0.22 + beat * 0.35) * atmoAlpha * fade;
        ctx.fillRect(0, y, W, h);
      }
    } else if (opt === 6) { // 6. Spotlights: sweeping stage light cones from top corners
      for (let i = 0; i < 2; i++) {
        const ox = i === 0 ? W * 0.08 : W * 0.92;
        const tx = W * (0.5 + Math.sin(t * (1.2 + i * 0.45) + i * 2) * 0.38);
        ctx.fillStyle = i === 0 ? c : c2;
        ctx.globalAlpha = (0.16 + this.bass * 0.14) * atmoAlpha * fade;
        ctx.beginPath();
        ctx.moveTo(ox, 0);
        ctx.lineTo(tx - W * 0.14, H);
        ctx.lineTo(tx + W * 0.14, H);
        ctx.closePath();
        ctx.fill();
      }
    } else if (opt === 7) { // 7. Snow: gently swaying plump snowflakes
      ctx.fillStyle = c2;
      for (let i = 0; i < 34; i++) {
        const x = thWrap(thNoise(i * 12.1) * W + Math.sin(t * 1.6 + i) * S * 0.06, W);
        const y = thWrap(thNoise(i * 4.7) * H + t * H * (0.14 + thNoise(i * 3.1) * 0.12), H);
        const r = S * (0.008 + thNoise(i * 7.3) * 0.012);
        ctx.globalAlpha = 0.8 * atmoAlpha * fade;
        ctx.beginPath(); ctx.arc(x, y, r, 0, Math.PI * 2); ctx.fill();
      }
    } else if (opt === 8) { // 8. Camera Flashes: big, bright starburst press flashes popping on beats
      if ((beat > 0.28 || this.high > 0.55) && this.flashes.length < 8) {
        this.flashes.push({ x: (0.08 + Math.random() * 0.84) * W, y: (0.08 + Math.random() * 0.72) * H, life: 1 });
      }
      let peakWash = 0;
      for (let i = this.flashes.length - 1; i >= 0; i--) {
        const fl = this.flashes[i];
        if (fl.life > 0.78) peakWash = Math.max(peakWash, (fl.life - 0.78) / 0.22);
        const r = S * (0.14 + (1 - fl.life) * 0.24);
        const grad = ctx.createRadialGradient(fl.x, fl.y, r * 0.05, fl.x, fl.y, r * 0.9);
        grad.addColorStop(0, '#ffffff');
        grad.addColorStop(0.35, c2);
        grad.addColorStop(1, 'rgba(255,255,255,0)');
        ctx.fillStyle = grad;
        ctx.globalAlpha = Math.min(1, fl.life * 1.15) * atmoAlpha * fade;
        ctx.beginPath(); ctx.arc(fl.x, fl.y, r * 0.9, 0, Math.PI * 2); ctx.fill();
        ctx.strokeStyle = '#ffffff';
        ctx.fillStyle = '#ffffff';
        ctx.globalAlpha = Math.min(1, fl.life * 1.2) * atmoAlpha * fade;
        ctx.lineWidth = Math.max(3, S * 0.015);
        ctx.beginPath(); ctx.arc(fl.x, fl.y, r * 0.22, 0, Math.PI * 2); ctx.fill();
        for (let k = 0; k < 4; k++) {
          const a = (k * Math.PI) / 4;
          const len = (k & 1) ? r * 0.82 : r * 1.15;
          ctx.beginPath();
          ctx.moveTo(fl.x - Math.cos(a) * len, fl.y - Math.sin(a) * len);
          ctx.lineTo(fl.x + Math.cos(a) * len, fl.y + Math.sin(a) * len);
          ctx.stroke();
        }
        fl.life -= 0.075;
        if (fl.life <= 0) this.flashes.splice(i, 1);
      }
      if (peakWash > 0.01) {
        ctx.fillStyle = '#ffffff';
        ctx.globalAlpha = peakWash * 0.26 * atmoAlpha * fade;
        ctx.fillRect(0, 0, W, H);
      }
    }
    ctx.restore();
  }

  render(ctx, W, H, palCss, state, bands, beat, rawParams, timeSec, pal) {
    const dt = this.lastTimeSec ? Math.min(0.05, Math.max(0.001, timeSec - this.lastTimeSec)) : 0.016;
    this.lastTimeSec = timeSec;

    const opts = {
      host: Math.min(8, (rawParams[0] * 9) >> 8),
      desk: Math.min(8, (rawParams[1] * 9) >> 8),
      ad: Math.min(8, (rawParams[2] * 9) >> 8),
      backdrop: Math.min(8, (rawParams[3] * 9) >> 8),
      atmo: Math.min(8, (rawParams[4] * 9) >> 8),
    };
    const speed = 0.25 + (rawParams[5] / 255) * 1.75;
    const atmoAlpha = rawParams[6] / 255;
    const zoom = worldZoomPct(rawParams[7]) / 100;
    const lfoMod = (state.flags & VIZ_FLAG.LFO_DRIFT) ? (1 + Math.sin(timeSec * 0.9) * 0.22) : 1;
    this.time += dt * speed * lfoMod;

    // Smooth audio envelopes for voice (mid bands), bass (low bands), high (sparkle)
    const bassIn = ((bands[0] || 0) + (bands[1] || 0) + (bands[2] || 0)) / 3;
    const voiceIn = ((bands[3] || 0) + (bands[4] || 0) + (bands[5] || 0) + (bands[6] || 0) + (bands[7] || 0)) / 5;
    const highIn = ((bands[10] || 0) + (bands[11] || 0) + (bands[12] || 0) + (bands[13] || 0)) / 4;
    const punch = (state.flags & VIZ_FLAG.BEAT_PUNCH) ? beat * 0.45 : 0;
    this.bass = Math.max(Math.min(1, bassIn + punch), this.bass * 0.82);
    this.voice = Math.max(Math.min(1, voiceIn * 1.35 + punch * 0.7), this.voice * 0.74);
    this.high = Math.max(Math.min(1, highIn * 1.25), this.high * 0.8);

    this.updateFades(opts, dt);

    const cols = pal?.worldCss || {
      bd: [palCss(0.08), palCss(0.04), palCss(0)],
      far: palCss(0.45), mid: palCss(0.68), bg: palCss(0.8), viz: palCss(0.87), main: palCss(0.98),
    };

    // 0. Studio Palette Backdrop Gradient
    if (cols.bd.length > 1) {
      const grad = ctx.createLinearGradient(0, 0, 0, H);
      cols.bd.forEach((c, i) => grad.addColorStop(i / (cols.bd.length - 1), c));
      ctx.fillStyle = grad;
    } else {
      ctx.fillStyle = cols.bd[0];
    }
    ctx.fillRect(0, 0, W, H);

    // Apply Camera Zoom (K8: 50%..200%, 128 = 100%)
    ctx.save();
    if (Math.abs(zoom - 1) > 0.005) {
      ctx.translate(W * 0.5, H * 0.5);
      ctx.scale(zoom, zoom);
      ctx.translate(-W * 0.5, -H * 0.5);
    }

    // Strict back-to-front display order: Backdrop -> Host -> Desk -> Ad Screen -> Atmosphere
    this.drawWithFade('backdrop', opts.backdrop, (o, f) => this.drawBackdrop(ctx, o, W, H, cols, bands, beat, f));
    this.drawWithFade('host', opts.host, (o, f) => this.drawHost(ctx, o, W, H, cols, bands, beat, f));
    this.drawWithFade('desk', opts.desk, (o, f) => this.drawDesk(ctx, o, W, H, cols, bands, beat, f));
    this.drawWithFade('ad', opts.ad, (o, f) => this.drawAdScreen(ctx, o, W, H, cols, beat, f));
    this.drawWithFade('atmo', opts.atmo, (o, f) => this.drawAtmosphere(ctx, o, W, H, cols, beat, atmoAlpha, f));

    ctx.restore();

    // Subtle retro CRT scanlines when FX trails flag is active
    if (state.flags & VIZ_FLAG.FX_TRAILS) {
      ctx.save();
      ctx.fillStyle = 'rgba(0,0,0,0.16)';
      for (let y = 0; y < H; y += 4) ctx.fillRect(0, y, W, 1);
      ctx.restore();
    }
  }
}
