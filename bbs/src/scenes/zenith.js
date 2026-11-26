// Scene 6: Zenith World — Composable 5-Layer Top-Down Vertical Scrolling Aerial World
// Mirrors src/viz/scenes/scene_zenith.c with full 1080p/4K crisp phosphor vector art,
// smooth layer crossfades, per-character special actions, and 16 cohesive color themes.

import { VIZ_FLAG } from '../protocol.js';
import { HORIZON_PHOSPHOR, HORIZON_THEMES } from './horizon.js';

export const ZENITH_MAIN_NAMES = [
  'None', 'Plane', 'Helicopter', 'UFO', 'Phoenix', 'Big Bee', 'Flying Pig', '3 Circles', 'Groover',
];
export const ZENITH_BG_NAMES = [
  'None', 'Monsters', 'Alien Invaders', 'Birds', 'Planes', 'Small UFOs', 'Winged Sheep', 'Flies', 'Game of Life',
];
export const ZENITH_TROPO_NAMES = [
  'None', 'Sparse Clouds', 'Dense Clouds', 'Bubbles', 'Speed Streaks', 'Lasers', 'Explosions', 'Wind Gusts', 'Flying Leaves',
];
export const ZENITH_GROUND_NAMES = [
  'None', 'Cityscape', 'Mountains/Rivers', 'Trees', 'Giant Spaceship', 'Army Vehicles', 'Wavy Ocean', 'Trippy Zig-Zags', 'Matrix Text',
];
export const ZENITH_VIZ_NAMES = [
  'None', 'Dual Side Bars', 'Vert Waveform', 'Radar Sweep', 'Topo Rings', 'Sonar Ripples', 'Warp Corridor', 'Spectrogram', 'Energy Grid',
];

export const ZENITH_FACTORY_PRESETS = [
  { slot: 6, name: 'Starfighter',  sceneId: 6, paletteId: 0, params: [42,  71, 156, 128,  99, 144, 216, 136], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 7, name: 'Piggy Clouds', sceneId: 6, paletteId: 0, params: [185, 185, 71,  71, 156, 112, 208, 152], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 8, name: 'Matrix Life',  sceneId: 6, paletteId: 0, params: [213, 242, 128, 242, 242, 128, 200,   8], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
];

export function formatZenithParam(idx, rawVal) {
  if (idx === 0) return ZENITH_MAIN_NAMES[Math.min(ZENITH_MAIN_NAMES.length - 1, (rawVal * ZENITH_MAIN_NAMES.length) >> 8)];
  if (idx === 1) return ZENITH_BG_NAMES[Math.min(ZENITH_BG_NAMES.length - 1, (rawVal * ZENITH_BG_NAMES.length) >> 8)];
  if (idx === 2) return ZENITH_TROPO_NAMES[Math.min(ZENITH_TROPO_NAMES.length - 1, (rawVal * ZENITH_TROPO_NAMES.length) >> 8)];
  if (idx === 3) return ZENITH_GROUND_NAMES[Math.min(ZENITH_GROUND_NAMES.length - 1, (rawVal * ZENITH_GROUND_NAMES.length) >> 8)];
  if (idx === 4) return ZENITH_VIZ_NAMES[Math.min(ZENITH_VIZ_NAMES.length - 1, (rawVal * ZENITH_VIZ_NAMES.length) >> 8)];
  if (idx === 5) return `${Math.round(25 + (rawVal / 255) * 175)}%`;
  if (idx === 6) return `${Math.round((rawVal / 255) * 100)}%`;
  return HORIZON_THEMES[(rawVal >> 4) & 15].name;
}

export function randomizeZenithParams(curParams, rand = Math.random) {
  const next = [...curParams];
  const pickVal = (count) => Math.min(255, Math.floor(((Math.floor(rand() * count) + 0.5) * 256) / count));
  const counts = [
    ZENITH_MAIN_NAMES.length, ZENITH_BG_NAMES.length, ZENITH_TROPO_NAMES.length,
    ZENITH_GROUND_NAMES.length, ZENITH_VIZ_NAMES.length,
  ];
  const indices = [0, 1, 2, 3, 4].sort(() => rand() - 0.5);
  const n = 1 + Math.floor(rand() * 4);
  for (let i = 0; i < n; i++) {
    const k = indices[i];
    next[k] = pickVal(counts[k]);
  }
  next[7] = pickVal(HORIZON_THEMES.length);
  return next;
}

const znNoise = (s) => { const v = Math.sin(s * 127.1 + 311.7) * 43758.5453; return v - Math.floor(v); };
const znWrap = (v, m) => ((v % m) + m) % m;

// 3 classic pixelated Alien Invader bitmaps (2 animation frames each, 8x6)
const INVADER_SPRITES = [
  [
    ['..#..#..', '...##...', '..####..', '.##..##.', '########', '.#.##.#.'],
    ['..#..#..', '.#.##.#.', '########', '.##..##.', '..####..', '.#....#.'],
  ],
  [
    ['...##...', '..####..', '.######.', '##.##.##', '########', '.#....#.'],
    ['...##...', '..####..', '.######.', '##.##.##', '########', '..#..#..'],
  ],
  [
    ['.#....#.', '..####..', '.##..##.', '########', '.#.##.#.', '#......#'],
    ['.#....#.', '#.####.#', '###..###', '.######.', '..#..#..', '.#....#.'],
  ],
];

// Classic Conway's Game of Life patterns (multi-phase)
const GOL_PATTERNS = [
  // Glider (4 phases)
  [[[1,0],[2,1],[0,2],[1,2],[2,2]], [[0,1],[2,1],[1,2],[2,2],[1,3]], [[2,1],[0,2],[2,2],[1,3],[2,3]], [[1,1],[2,2],[3,2],[1,3],[2,3]]],
  // LWSS spaceship (2 phases)
  [[[1,0],[4,0],[0,1],[0,2],[4,2],[0,3],[1,3],[2,3],[3,3]], [[0,0],[1,0],[2,0],[3,0],[0,1],[4,1],[0,2],[1,3],[4,3]]],
  // Blinker / Cross oscillator (2 phases)
  [[[1,0],[1,1],[1,2]], [[0,1],[1,1],[2,1]]],
  // Toad oscillator (2 phases)
  [[[1,1],[2,1],[3,1],[0,2],[1,2],[2,2]], [[2,0],[0,1],[3,1],[0,2],[3,2],[1,3]]],
];

const MATRIX_GLYPHS = '0123456789ABCDEFZVX<>+=-:*';

export class ZenithWorldEngine {
  constructor() {
    this.distance = 0;
    this.time = 0;
    this.phase = 0;
    this.lastTimeSec = 0;
    this.pulses = { ground: 0, tropo: 0, bg: 0, main: 0 };
    this.specRows = 28;
    this.specCols = 16;
    this.specHist = new Float32Array(this.specRows * this.specCols);
    this.specAcc = 0;
    this.ripples = [];
    this.ripTimer = 0;
    this.actionT = 0;
    this.actionDur = 2.2;
    this.actionCooldown = 1.6;
    this.lastMainOpt = -1;
    this.prevOpts = null;
    this.fades = {};
  }

  updateFades(opts, dt) {
    if (!this.prevOpts) { this.prevOpts = { ...opts }; return; }
    for (const k of ['ground', 'viz', 'tropo', 'bg', 'main']) {
      if (opts[k] !== this.prevOpts[k]) {
        this.fades[k] = { from: this.prevOpts[k], to: opts[k], t: 0 };
        this.prevOpts[k] = opts[k];
      }
      if (this.fades[k]) {
        this.fades[k].t += dt / 0.45;
        if (this.fades[k].t >= 1) delete this.fades[k];
      }
    }
  }

  drawWithFade(ctx, key, active, drawFn) {
    const f = this.fades[key];
    if (f) {
      if (f.from > 0) drawFn(f.from, Math.max(0, 1 - f.t));
      if (f.to > 0) drawFn(f.to, Math.min(1, f.t));
    } else if (active > 0) {
      drawFn(active, 1);
    }
  }

  style(ctx, col, pulse = 0, alpha = 1, glow = false, fade = 1) {
    ctx.strokeStyle = col;
    ctx.fillStyle = col;
    ctx.globalAlpha = Math.max(0, Math.min(1, alpha * fade));
    ctx.lineWidth = 2.0 + pulse * 1.4;
    if (glow) {
      ctx.shadowColor = col;
      ctx.shadowBlur = 7 + pulse * 12;
    } else {
      ctx.shadowBlur = 0;
    }
  }

  poly(ctx, pts, close = false, fill = false) {
    if (!pts.length) return;
    ctx.beginPath();
    ctx.moveTo(pts[0][0], pts[0][1]);
    for (let i = 1; i < pts.length; i++) ctx.lineTo(pts[i][0], pts[i][1]);
    if (close) ctx.closePath();
    if (fill) ctx.fill(); else ctx.stroke();
  }

  oval(ctx, cx, cy, rx, ry = rx, fill = false) {
    ctx.beginPath();
    ctx.ellipse(cx, cy, Math.max(0.5, rx), Math.max(0.5, ry), 0, 0, Math.PI * 2);
    if (fill) ctx.fill(); else ctx.stroke();
  }

  render(ctx, W, H, palCss, state, bands, beat, rawParams, timeSec) {
    const dt = this.lastTimeSec ? Math.min(0.05, Math.max(0.001, timeSec - this.lastTimeSec)) : 0.016;
    this.lastTimeSec = timeSec;

    const opts = {
      main:   Math.min(ZENITH_MAIN_NAMES.length - 1,   (rawParams[0] * ZENITH_MAIN_NAMES.length) >> 8),
      bg:     Math.min(ZENITH_BG_NAMES.length - 1,     (rawParams[1] * ZENITH_BG_NAMES.length) >> 8),
      tropo:  Math.min(ZENITH_TROPO_NAMES.length - 1,  (rawParams[2] * ZENITH_TROPO_NAMES.length) >> 8),
      ground: Math.min(ZENITH_GROUND_NAMES.length - 1, (rawParams[3] * ZENITH_GROUND_NAMES.length) >> 8),
      viz:    Math.min(ZENITH_VIZ_NAMES.length - 1,    (rawParams[4] * ZENITH_VIZ_NAMES.length) >> 8),
    };
    const speedPct = 25 + (rawParams[5] / 255) * 175;
    const atmoOpacity = rawParams[6] / 255;
    const theme = HORIZON_THEMES[(rawParams[7] >> 4) & 15];
    const bpm = state.bpm || 120;
    const gain = (state.masterGain ?? 128) / 128;

    this.updateFades(opts, dt);
    this.time += dt;
    this.phase += dt * (bpm / 60);
    const lfoBoost = (state.flags & VIZ_FLAG.LFO_DRIFT) ? (1 + Math.sin(this.time * 0.9) * 0.18) : 1;
    this.distance += dt * (bpm / 60) * 58 * (speedPct / 100) * lfoBoost;

    // Special-action scheduler (fires ~1.6s after selection, every ~4.6s, or on beat drops / Stinger 15)
    if (opts.main !== this.lastMainOpt) {
      this.lastMainOpt = opts.main;
      this.actionT = 0;
      this.actionCooldown = 1.6;
    }
    if (this.actionT > 0) {
      this.actionT += dt / this.actionDur;
      if (this.actionT >= 1) {
        this.actionT = 0;
        this.actionCooldown = 4.6;
      }
    } else if (opts.main > 0) {
      this.actionCooldown -= dt;
      const bigDrop = (beat > 0.62 || (state.stingers & (1 << 14))) && this.actionCooldown < 2.2;
      if (this.actionCooldown <= 0 || bigDrop) this.actionT = 0.001;
    }

    const avg = (a, b) => { let s = 0; for (let i = a; i <= b; i++) s += bands[i]; return s / (b - a + 1); };
    const targets = {
      ground: avg(0, 2),
      tropo:  avg(3, 5),
      bg:     avg(6, 9),
      main:   Math.min(1, avg(10, 15) + ((state.flags & VIZ_FLAG.BEAT_PUNCH) ? beat * 0.35 : 0)),
    };
    const k = Math.min(1, dt * 15);
    for (const key of ['ground', 'tropo', 'bg', 'main']) {
      this.pulses[key] += (targets[key] - this.pulses[key]) * k;
    }

    const useTheme = state.paletteId === 0;
    const cols = {
      ground: useTheme ? HORIZON_PHOSPHOR[theme.c.sky]  : palCss(0.45),
      viz:    useTheme ? HORIZON_PHOSPHOR[theme.c.viz]  : palCss(0.86),
      tropo:  useTheme ? HORIZON_PHOSPHOR[theme.c.land] : palCss(0.68),
      bg:     useTheme ? HORIZON_PHOSPHOR[theme.c.bg]   : palCss(0.80),
      main:   useTheme ? HORIZON_PHOSPHOR[theme.c.main] : palCss(0.98),
    };

    const scale = H / 900;
    const VW = W / scale;
    ctx.save();
    ctx.setTransform(scale, 0, 0, scale, 0, 0);
    ctx.lineJoin = 'round';
    ctx.lineCap = 'round';
    ctx.globalAlpha = 1;
    ctx.shadowBlur = 0;

    // 0. Theme Backdrop
    if (theme.bd.length === 1) {
      ctx.fillStyle = theme.bd[0];
    } else {
      const grad = ctx.createLinearGradient(0, 0, 0, 900);
      theme.bd.forEach((c, i) => grad.addColorStop(i / (theme.bd.length - 1), c));
      ctx.fillStyle = grad;
    }
    ctx.fillRect(0, 0, VW, 900);

    // 1. Ground Layer (far below, slow vertical scroll downward)
    this.drawWithFade(ctx, 'ground', opts.ground, (opt, fade) => this.drawGround(ctx, VW, opt, cols.ground, fade));

    // 2. Vertical / Top-Down Audio Visualizer
    this.drawWithFade(ctx, 'viz', opts.viz, (opt, fade) => this.drawVisualizer(ctx, VW, opt, cols.viz, bands, state.waveform, gain, dt, fade));

    // 3. Background Airborne Entities (mid-altitude)
    this.drawWithFade(ctx, 'bg', opts.bg, (opt, fade) => this.drawBackground(ctx, VW, opt, cols.bg, fade));

    // 4. Troposphere Layer (atmospheric weather/FX, modulated by K7 opacity)
    if (atmoOpacity > 0.02) {
      this.drawWithFade(ctx, 'tropo', opts.tropo, (opt, fade) => this.drawTroposphere(ctx, VW, opt, cols.tropo, fade * Math.max(0.15, atmoOpacity)));
    }

    // 5. Main Character (top-down craft/flyer facing upward near bottom-center)
    this.drawWithFade(ctx, 'main', opts.main, (opt, fade) => this.drawMain(ctx, VW, opt, cols.main, fade));

    // Optional CRT scanline sheen when FX flag is active
    if (state.flags & VIZ_FLAG.FX_TRAILS) {
      ctx.shadowBlur = 0;
      ctx.fillStyle = 'rgba(0,0,0,0.16)';
      ctx.globalAlpha = 1;
      for (let y = 0; y < 900; y += 6) ctx.fillRect(0, y, VW, 2);
    }
    ctx.restore();
  }

  // ==================== 1. GROUND LAYER (8 Top-Down Terrains) ====================
  drawGround(ctx, VW, opt, col, fade) {
    const p = this.pulses.ground;
    const scroll = this.distance * 0.9;
    ctx.save();

    if (opt === 1) {
      // Cityscape: overhead avenues, city blocks, rooftop units & helipads
      const tile = 160;
      const offY = znWrap(scroll, tile);
      const colsN = Math.ceil(VW / tile) + 2;
      const rowsN = Math.ceil(900 / tile) + 2;
      const firstRow = Math.floor(scroll / tile);
      this.style(ctx, col, p, 0.25, false, fade);
      for (let c = 0; c <= colsN; c++) this.poly(ctx, [[c * tile, 0], [c * tile, 900]]);
      for (let r = -1; r <= rowsN; r++) {
        const y = r * tile + offY;
        this.poly(ctx, [[0, y], [VW, y]]);
        for (let c = 0; c < colsN; c++) {
          const rid = r - firstRow;
          const h = znNoise(c * 31.7 + rid * 17.3);
          const bx = c * tile + 14, by = y + 14, bw = tile - 28, bh = tile - 28;
          this.style(ctx, col, p, 0.45 + p * 0.2, false, fade);
          ctx.strokeRect(bx, by, bw, bh);
          if (h > 0.65) {
            // Helipad roof
            this.oval(ctx, bx + bw * 0.5, by + bh * 0.5, 24 + p * 4);
            this.poly(ctx, [[bx + bw * 0.5 - 8, by + bh * 0.5 - 10], [bx + bw * 0.5 - 8, by + bh * 0.5 + 10]]);
            this.poly(ctx, [[bx + bw * 0.5 + 8, by + bh * 0.5 - 10], [bx + bw * 0.5 + 8, by + bh * 0.5 + 10]]);
            this.poly(ctx, [[bx + bw * 0.5 - 8, by + bh * 0.5], [bx + bw * 0.5 + 8, by + bh * 0.5]]);
          } else if (h > 0.3) {
            // Twin rooftop towers + skylights
            ctx.strokeRect(bx + 10, by + 10, bw * 0.42, bh * 0.45);
            ctx.strokeRect(bx + bw * 0.54, by + bh * 0.42, bw * 0.36, bh * 0.45);
          } else {
            // Plaza cross & courtyard
            ctx.strokeRect(bx + 22, by + 22, bw - 44, bh - 44);
          }
        }
      }
    } else if (opt === 2) {
      // Mountains, Rivers & Lakes: topographic contour peaks + winding river & lakes
      const cell = 240;
      const offY = znWrap(scroll * 0.85, cell);
      const firstR = Math.floor((scroll * 0.85) / cell);
      for (let r = -1; r <= 5; r++) {
        const rid = r - firstR;
        const cy = r * cell + offY;
        for (let c = 0; c < Math.ceil(VW / cell) + 1; c++) {
          const h = znNoise(c * 19.1 + rid * 43.7);
          const cx = c * cell + (h - 0.5) * 90 + 90;
          if (h > 0.42) {
            // Topographic mountain contours (3 rings)
            for (let k = 0; k < 3; k++) {
              const rad = (24 + k * 24) * (1 + p * 0.08);
              this.style(ctx, col, p, 0.55 - k * 0.14, k === 0, fade);
              const pts = [];
              for (let a = 0; a < 10; a++) {
                const ang = (a / 10) * Math.PI * 2;
                const j = 0.78 + znNoise(c * 7 + rid * 13 + a * 3 + k) * 0.42;
                pts.push([cx + Math.cos(ang) * rad * j, cy + Math.sin(ang) * rad * j]);
              }
              this.poly(ctx, pts, true);
            }
          } else {
            // Shimmering alpine lake
            this.style(ctx, col, p, 0.48, false, fade);
            this.oval(ctx, cx, cy, 48 + p * 6, 30);
            this.style(ctx, col, p, 0.28, false, fade);
            this.oval(ctx, cx - 6, cy - 3, 28, 16);
          }
        }
      }
      // Winding river flowing top to bottom
      this.style(ctx, col, p, 0.65, true, fade);
      const riverPts = [];
      for (let y = -20; y <= 920; y += 22) {
        const wy = y - scroll * 0.85;
        const rx = VW * 0.54 + Math.sin(wy * 0.0055) * 190 + Math.cos(wy * 0.013) * 55;
        riverPts.push([rx, y]);
      }
      this.poly(ctx, riverPts);
      this.style(ctx, col, p, 0.35, false, fade);
      this.poly(ctx, riverPts.map(([x, y]) => [x + 34 + p * 8, y]));
    } else if (opt === 3) {
      // Overhead Forest Canopy (dense varied tree crowns)
      const sp = 95;
      const offY = znWrap(scroll, sp);
      const firstR = Math.floor(scroll / sp);
      const colsN = Math.ceil(VW / sp) + 1;
      for (let r = -1; r <= Math.ceil(900 / sp) + 1; r++) {
        const rid = r - firstR;
        for (let c = 0; c <= colsN; c++) {
          const h = znNoise(c * 23.3 + rid * 51.1);
          if (h < 0.16) continue; // natural forest clearing
          const cx = c * sp + (znNoise(c * 7 + rid * 11) - 0.5) * 44;
          const cy = r * sp + offY + (znNoise(c * 13 + rid * 5) - 0.5) * 36;
          const rad = 18 + h * 22 + p * 4;
          this.style(ctx, col, p, 0.42 + h * 0.25, false, fade);
          if (h > 0.65) {
            // Starry pine crown
            const pts = [];
            for (let i = 0; i < 12; i++) {
              const a = (i / 12) * Math.PI * 2 + h * 4;
              const rr = (i & 1) ? rad * 0.58 : rad;
              pts.push([cx + Math.cos(a) * rr, cy + Math.sin(a) * rr]);
            }
            this.poly(ctx, pts, true);
          } else {
            // Broadleaf canopy cluster
            this.oval(ctx, cx, cy, rad);
            this.oval(ctx, cx + rad * 0.35, cy - rad * 0.25, rad * 0.55);
          }
        }
      }
    } else if (opt === 4) {
      // Top of a Gigantic Spaceship Hull scrolling underneath!
      const hullW = Math.min(VW * 0.88, 1280);
      const x0 = (VW - hullW) * 0.5, x1 = x0 + hullW;
      const secH = 220;
      const offY = znWrap(scroll * 0.75, secH);
      const firstR = Math.floor((scroll * 0.75) / secH);
      // Outer colossal armor flanks
      this.style(ctx, col, p, 0.72, true, fade);
      this.poly(ctx, [[x0, 0], [x0, 900]]);
      this.poly(ctx, [[x1, 0], [x1, 900]]);
      this.style(ctx, col, p, 0.45, false, fade);
      this.poly(ctx, [[x0 + 44, 0], [x0 + 44, 900]]);
      this.poly(ctx, [[x1 - 44, 0], [x1 - 44, 900]]);
      // Central trench corridor
      this.poly(ctx, [[VW * 0.5 - 38, 0], [VW * 0.5 - 38, 900]]);
      this.poly(ctx, [[VW * 0.5 + 38, 0], [VW * 0.5 + 38, 900]]);
      for (let r = -1; r <= 5; r++) {
        const rid = r - firstR;
        const y = r * secH + offY;
        const h = znNoise(rid * 29.7);
        this.style(ctx, col, p, 0.52, false, fade);
        this.poly(ctx, [[x0, y], [x1, y]]);
        // Armor plates left & right
        ctx.strokeRect(x0 + 62, y + 18, hullW * 0.36, secH - 36);
        ctx.strokeRect(VW * 0.5 + 56, y + 18, hullW * 0.36, secH - 36);
        if (h > 0.5) {
          // Glowing reactor core dome in trench
          this.style(ctx, col, p, 0.85, true, fade);
          this.oval(ctx, VW * 0.5, y + secH * 0.5, 22 + p * 8);
          this.oval(ctx, VW * 0.5, y + secH * 0.5, 9 + p * 4, 9 + p * 4, true);
        } else {
          // Twin heavy turret domes on flanks
          for (const tx of [x0 + hullW * 0.24, x1 - hullW * 0.24]) {
            const ty = y + secH * 0.5;
            this.oval(ctx, tx, ty, 24);
            const ang = Math.sin(this.time * 0.8 + rid) * 0.9 - Math.PI * 0.5;
            this.poly(ctx, [[tx, ty], [tx + Math.cos(ang) * 40, ty + Math.sin(ang) * 40]]);
          }
        }
      }
    } else if (opt === 5) {
      // Various Tanks & Army Vehicles slowly rolling along convoy lanes
      const lanes = [0.22, 0.42, 0.62, 0.80];
      this.style(ctx, col, p, 0.22, false, fade);
      for (const lx of lanes) {
        const x = VW * lx;
        this.poly(ctx, [[x - 22, 0], [x - 22, 900]]);
        this.poly(ctx, [[x + 22, 0], [x + 22, 900]]);
      }
      const sp = 210;
      for (let i = 0; i < 12; i++) {
        const lane = i % lanes.length;
        const vx = VW * lanes[lane] + Math.sin(this.time * 0.4 + i) * 6;
        // Slowly moving forward relative to ground scroll
        const vy = znWrap(scroll * 0.62 + i * sp + znNoise(i * 19) * 90, 1080) - 90;
        const kind = i % 3;
        this.style(ctx, col, p, 0.62, false, fade);
        if (kind === 0) {
          // Heavy Tank with treads + rotating turret & cannon
          ctx.strokeRect(vx - 16, vy - 24, 32, 48);
          ctx.strokeRect(vx - 21, vy - 26, 5, 52);
          ctx.strokeRect(vx + 16, vy - 26, 5, 52);
          this.oval(ctx, vx, vy, 10);
          const ang = -Math.PI * 0.5 + Math.sin(this.time * 0.9 + i * 2) * 0.65;
          this.poly(ctx, [[vx, vy], [vx + Math.cos(ang) * 32, vy + Math.sin(ang) * 32]]);
        } else if (kind === 1) {
          // Armored APC (6-wheel)
          ctx.strokeRect(vx - 13, vy - 22, 26, 44);
          this.poly(ctx, [[vx - 13, vy - 10], [vx + 13, vy - 10]]);
          this.oval(ctx, vx, vy + 4, 6);
        } else {
          // Radar / Missile Truck
          ctx.strokeRect(vx - 12, vy - 26, 24, 52);
          this.poly(ctx, [[vx - 12, vy - 8], [vx + 12, vy - 8]]);
          const ra = this.time * 2.5 + i;
          this.poly(ctx, [[vx - Math.cos(ra) * 14, vy + 8 - Math.sin(ra) * 14], [vx + Math.cos(ra) * 14, vy + 8 + Math.sin(ra) * 14]]);
        }
      }
    } else if (opt === 6) {
      // Wavy Ocean: scrolling undulating sine wave crests & sea-foam contours
      const rows = 20;
      const stepY = 960 / rows;
      const offY = znWrap(scroll * 0.7, stepY);
      for (let r = -1; r <= rows; r++) {
        const y0 = r * stepY + offY;
        const amp = 11 + p * 14;
        this.style(ctx, col, p, 0.36 + (r % 3 === 0 ? 0.25 : 0), r % 4 === 0, fade);
        const pts = [];
        for (let x = 0; x <= VW + 32; x += 28) {
          const y = y0 + Math.sin(x * 0.014 + this.time * 2.2 + r * 0.8) * amp + Math.cos(x * 0.031 - this.time * 1.4) * (amp * 0.35);
          pts.push([x, y]);
        }
        this.poly(ctx, pts);
      }
    } else if (opt === 7) {
      // Trippy Right-Angled Zig-Zags (90-degree geometric stepped bands scrolling vertically)
      const bandH = 68;
      const segW = 64;
      const offY = znWrap(scroll * 1.1, bandH * 2);
      for (let r = -2; r <= Math.ceil(900 / bandH) + 2; r++) {
        const by = r * bandH + offY;
        const flip = (r & 1) ? 1 : -1;
        const amp = (24 + p * 18) * flip;
        this.style(ctx, col, p, 0.45 + ((r & 1) ? 0.22 : 0), (r & 1) === 0, fade);
        const pts = [];
        for (let x = -segW; x <= VW + segW; x += segW) {
          const s = (Math.floor(x / segW) & 1) ? amp : -amp;
          pts.push([x, by + s], [x + segW, by + s]);
        }
        this.poly(ctx, pts);
      }
    } else if (opt === 8) {
      // Subtle / Simple Matrix-Style Scrolling Text Columns
      ctx.font = '18px monospace';
      const colW = 36;
      const colsN = Math.ceil(VW / colW);
      const stepY = 26;
      for (let c = 0; c < colsN; c++) {
        const sp = 0.65 + znNoise(c * 13.7) * 0.9;
        const headY = znWrap(scroll * sp * 1.6 + znNoise(c * 7.3) * 900, 1080) - 90;
        const trailLen = 8 + Math.floor(znNoise(c * 29.1) * 8);
        for (let k = 0; k < trailLen; k++) {
          const y = headY - k * stepY;
          if (y < -20 || y > 920) continue;
          const a = Math.max(0.06, (1 - k / trailLen) * (0.42 + p * 0.28));
          this.style(ctx, col, p, a, k === 0, fade);
          const gi = Math.floor(znNoise(c * 41 + Math.floor(y / stepY) * 17 + Math.floor(this.time * 4)) * MATRIX_GLYPHS.length);
          ctx.fillText(MATRIX_GLYPHS[gi % MATRIX_GLYPHS.length], c * colW + 10, y);
        }
      }
    }
    ctx.restore();
  }

  // ==================== 2. TOP-DOWN VERTICAL AUDIO VISUALIZER (8 Modes) ====================
  drawVisualizer(ctx, VW, opt, col, bands, waveform, gain, dt, fade) {
    ctx.save();
    const cx = VW * 0.5, cy = 450;

    if (opt === 1) {
      // Dual Side Bars: symmetrical cockpit HUD spectrum bars extending inward from left & right
      const rowH = 900 / 16;
      for (let i = 0; i < 16; i++) {
        const v = Math.min(1, bands[i] * gain);
        const len = 18 + v * (VW * 0.26);
        const y = i * rowH + 8;
        this.style(ctx, col, v, 0.55 + v * 0.4, v > 0.5, fade);
        ctx.strokeRect(10, y, len, rowH - 16);
        ctx.strokeRect(VW - 10 - len, y, len, rowH - 16);
      }
    } else if (opt === 2) {
      // Vertical Waveform running down the center flight spine
      this.style(ctx, col, this.pulses.main, 0.85, true, fade);
      const pts = [];
      const N = 80;
      for (let i = 0; i <= N; i++) {
        const u = i / N;
        const y = u * 900;
        let v = 0;
        if (waveform && waveform.length) {
          v = waveform[Math.floor(u * (waveform.length - 1))] * gain;
        } else {
          const b = bands[Math.min(15, Math.floor(u * 16))] * gain;
          v = Math.sin(u * Math.PI * 10 + this.time * 8) * b * 0.85;
        }
        pts.push([cx + v * 210, y]);
      }
      this.poly(ctx, pts);
    } else if (opt === 3) {
      // Radar Sweep: top-down aviation radar with rotating beam, range rings & audio blips
      const R = 330;
      this.style(ctx, col, 0, 0.28, false, fade);
      for (let r = 1; r <= 4; r++) this.oval(ctx, cx, cy, (R * r) / 4);
      this.poly(ctx, [[cx - R, cy], [cx + R, cy]]);
      this.poly(ctx, [[cx, cy - R], [cx, cy + R]]);
      const ang = this.time * 1.9;
      this.style(ctx, col, this.pulses.main, 0.9, true, fade);
      this.poly(ctx, [[cx, cy], [cx + Math.cos(ang) * R, cy + Math.sin(ang) * R]]);
      for (let i = 0; i < 16; i++) {
        const v = Math.min(1, bands[i] * gain);
        const ba = (i / 16) * Math.PI * 2;
        const br = 60 + v * (R - 70);
        this.style(ctx, col, v, 0.35 + v * 0.65, v > 0.45, fade);
        this.oval(ctx, cx + Math.cos(ba) * br, cy + Math.sin(ba) * br, 4 + v * 12, 4 + v * 12, v > 0.6);
      }
    } else if (opt === 4) {
      // Topographic Rings: concentric pulsing elevation rings expanding from center
      for (let i = 0; i < 12; i++) {
        const v = Math.min(1, bands[i % 16] * gain);
        const rad = znWrap(i * 42 + this.time * 95, 504) + 18;
        const a = Math.max(0.1, (1 - rad / 522) * (0.45 + v * 0.55));
        this.style(ctx, col, v, a, v > 0.5, fade);
        const pts = [];
        for (let s = 0; s < 32; s++) {
          const ang = (s / 32) * Math.PI * 2;
          const wobble = Math.sin(ang * 4 + this.time * 2 + i) * v * 28;
          pts.push([cx + Math.cos(ang) * (rad + wobble), cy + Math.sin(ang) * (rad + wobble)]);
        }
        this.poly(ctx, pts, true);
      }
    } else if (opt === 5) {
      // Sonar Ripples: audio-triggered circular wave pulses radiating across the ground plane
      this.ripTimer -= dt;
      if (this.ripTimer <= 0 && (this.pulses.ground > 0.22 || this.ripples.length < 3)) {
        this.ripTimer = 0.22;
        this.ripples.push({ x: VW * (0.2 + Math.random() * 0.6), y: 120 + Math.random() * 620, r: 8, amp: Math.min(1, 0.35 + this.pulses.ground * 0.9) });
        if (this.ripples.length > 10) this.ripples.shift();
      }
      for (let i = this.ripples.length - 1; i >= 0; i--) {
        const rp = this.ripples[i];
        rp.r += dt * (180 + rp.amp * 140);
        rp.y += dt * 45;
        const life = Math.max(0, 1 - rp.r / 340);
        if (life <= 0) { this.ripples.splice(i, 1); continue; }
        this.style(ctx, col, rp.amp, life * 0.85, rp.amp > 0.55, fade);
        this.oval(ctx, rp.x, rp.y, rp.r);
        this.style(ctx, col, rp.amp, life * 0.4, false, fade);
        this.oval(ctx, rp.x, rp.y, rp.r * 0.68);
      }
    } else if (opt === 6) {
      // Warp Corridor: overhead vertical dive tunnel rushing straight downward
      const rings = 10;
      for (let r = 0; r < rings; r++) {
        const z = znWrap(r / rings + this.time * 0.45, 1);
        const s = 0.08 + z * z * 0.92;
        const b = Math.min(1, bands[(r * 2) % 16] * gain);
        const hw = (VW * 0.46) * s * (1 + b * 0.14);
        const hh = 420 * s * (1 + b * 0.14);
        this.style(ctx, col, b, Math.min(0.9, z * 0.9), b > 0.5, fade);
        ctx.strokeRect(cx - hw, cy - hh, hw * 2, hh * 2);
      }
    } else if (opt === 7) {
      // Scrolling Vertical Spectrogram flowing downward behind the craft
      this.specAcc += dt;
      if (this.specAcc >= 0.04) {
        this.specAcc = 0;
        for (let r = this.specRows - 1; r > 0; r--) {
          this.specHist.copyWithin(r * this.specCols, (r - 1) * this.specCols, r * this.specCols);
        }
        for (let c = 0; c < this.specCols; c++) {
          this.specHist[c] = Math.min(1, bands[c] * gain);
        }
      }
      const cw = (VW * 0.72) / this.specCols;
      const rh = 900 / this.specRows;
      const x0 = cx - (VW * 0.36);
      for (let r = 0; r < this.specRows; r++) {
        const fadeRow = 1 - r / this.specRows;
        for (let c = 0; c < this.specCols; c++) {
          const v = this.specHist[r * this.specCols + c];
          if (v < 0.08) continue;
          this.style(ctx, col, v, v * fadeRow * 0.85, v > 0.65, fade);
          const h = Math.max(2, v * (rh - 4));
          ctx.fillRect(x0 + c * cw + 3, r * rh + (rh - h) * 0.5, cw - 6, h);
        }
      }
    } else if (opt === 8) {
      // Energy Grid: top-down 2D warping tactical mesh displaced by audio bands
      const cols = 16, rows = 12;
      const dx = VW / cols, dy = 900 / rows;
      this.style(ctx, col, this.pulses.main, 0.45, false, fade);
      for (let r = 0; r <= rows; r++) {
        const pts = [];
        for (let c = 0; c <= cols; c++) {
          const b = Math.min(1, bands[c % 16] * gain);
          const disp = Math.sin(c * 0.6 + this.time * 3 + r * 0.5) * b * 28;
          pts.push([c * dx + disp * 0.5, r * dy + disp]);
        }
        this.poly(ctx, pts);
      }
      for (let c = 0; c <= cols; c++) {
        const b = Math.min(1, bands[c % 16] * gain);
        const pts = [];
        for (let r = 0; r <= rows; r++) {
          const disp = Math.sin(c * 0.6 + this.time * 3 + r * 0.5) * b * 28;
          pts.push([c * dx + disp * 0.5, r * dy + disp]);
        }
        this.poly(ctx, pts);
      }
    }
    ctx.restore();
  }

  // ==================== 3. BACKGROUND AIRBORNE ENTITIES (8 Types) ====================
  drawBackground(ctx, VW, opt, col, fade) {
    const p = this.pulses.bg;
    const scroll = this.distance * 2.1;
    ctx.save();

    if (opt === 1) {
      // Various Monsters (horned octopoids, spiked beetles, winged beasts)
      for (let i = 0; i < 10; i++) {
        const x = znWrap(znNoise(i * 19.7) * VW + Math.sin(this.time * 1.3 + i * 2) * 55, VW);
        const y = znWrap(scroll * (0.7 + (i % 3) * 0.2) + i * 115, 1040) - 70;
        const kind = i % 3;
        this.style(ctx, col, p, 0.72, false, fade);
        if (kind === 0) {
          // Tentacled octopoid
          this.oval(ctx, x, y, 18 + p * 4, 15);
          this.oval(ctx, x - 6, y - 3, 3, 3, true);
          this.oval(ctx, x + 6, y - 3, 3, 3, true);
          for (let t = -2; t <= 2; t++) {
            const w = Math.sin(this.time * 6 + i + t) * 8;
            this.poly(ctx, [[x + t * 6, y + 12], [x + t * 8 + w, y + 28]]);
          }
        } else if (kind === 1) {
          // Horned spiked beetle
          this.oval(ctx, x, y, 14, 20);
          this.poly(ctx, [[x - 8, y - 18], [x - 16, y - 32], [x - 4, y - 24]]);
          this.poly(ctx, [[x + 8, y - 18], [x + 16, y - 32], [x + 4, y - 24]]);
          for (let s = -1; s <= 1; s++) {
            this.poly(ctx, [[x - 14, y + s * 8], [x - 24, y + s * 10]]);
            this.poly(ctx, [[x + 14, y + s * 8], [x + 24, y + s * 10]]);
          }
        } else {
          // Winged gargoyle beast
          const fl = Math.sin(this.time * 7 + i) * 14;
          this.poly(ctx, [[x - 32, y - 6 + fl], [x - 10, y - 12], [x, y + 16], [x + 10, y - 12], [x + 32, y - 6 + fl], [x + 14, y + 12], [x - 14, y + 12]], true);
        }
      }
    } else if (opt === 2) {
      // "Alien Invaders" style pixelated monsters in animated formations
      const frame = Math.floor(this.time * 3.2) & 1;
      const sway = Math.sin(this.time * 1.4) * 70;
      const cell = 6;
      for (let r = 0; r < 4; r++) {
        const y = znWrap(scroll * 0.65 + r * 240, 1040) - 70;
        const spr = INVADER_SPRITES[r % INVADER_SPRITES.length][frame];
        const colsN = Math.max(4, Math.floor(VW / 190));
        for (let c = 0; c < colsN; c++) {
          const x = (c + 0.5) * (VW / colsN) + sway * ((r & 1) ? -1 : 1) - 4 * cell;
          this.style(ctx, col, p, 0.78, p > 0.45, fade);
          for (let py = 0; py < spr.length; py++) {
            for (let px = 0; px < spr[py].length; px++) {
              if (spr[py][px] === '#') ctx.fillRect(x + px * cell, y + py * cell, cell - 1, cell - 1);
            }
          }
        }
      }
    } else if (opt === 3) {
      // Various top-down Birds soaring in flocks
      for (let i = 0; i < 16; i++) {
        const x = znWrap(znNoise(i * 31.3) * VW + Math.sin(this.time * 0.9 + i) * 65, VW);
        const y = znWrap(scroll * (0.85 + (i % 3) * 0.25) + i * 74, 1020) - 60;
        const span = 16 + (i % 3) * 9 + p * 5;
        const flap = Math.sin(this.time * (7 + (i % 3) * 2) + i * 1.7) * (span * 0.45);
        this.style(ctx, col, p, 0.72, false, fade);
        this.poly(ctx, [[x - span, y + flap], [x - span * 0.35, y - 5], [x, y + 4], [x + span * 0.35, y - 5], [x + span, y + flap]]);
        this.poly(ctx, [[x, y - 8], [x, y + 10]]);
      }
    } else if (opt === 4) {
      // Various Planes cruising in squadrons (delta jets, biplanes, twin-props)
      for (let i = 0; i < 10; i++) {
        const x = znWrap(znNoise(i * 47.1) * VW, VW);
        const dir = (i % 3 === 0) ? -1 : 1; // most fly downward past us, some climb
        const y = znWrap(scroll * (dir > 0 ? 1.3 : 0.45) + i * 115, 1040) - 70;
        const kind = i % 3;
        this.style(ctx, col, p, 0.75, false, fade);
        ctx.save();
        ctx.translate(x, y);
        if (dir > 0) ctx.rotate(Math.PI);
        if (kind === 0) {
          this.poly(ctx, [[0, -24], [22, 12], [6, 10], [0, 20], [-6, 10], [-22, 12]], true);
        } else if (kind === 1) {
          this.poly(ctx, [[0, -20], [0, 20]]);
          ctx.strokeRect(-22, -8, 44, 7);
          this.poly(ctx, [[-9, 14], [9, 14]]);
        } else {
          this.poly(ctx, [[0, -24], [5, -6], [28, 2], [28, 8], [5, 6], [4, 20], [11, 24], [-11, 24], [-4, 20], [-5, 6], [-28, 8], [-28, 2], [-5, -6]], true);
        }
        ctx.restore();
      }
    } else if (opt === 5) {
      // Small UFOs zipping and weaving
      for (let i = 0; i < 12; i++) {
        const x = znWrap(znNoise(i * 23.9) * VW + Math.sin(this.time * 2.4 + i * 1.9) * 90, VW);
        const y = znWrap(scroll * (0.9 + (i % 4) * 0.2) + i * 95, 1020) - 60;
        const r = 16 + (i % 3) * 5 + p * 4;
        this.style(ctx, col, p, 0.78, p > 0.4, fade);
        this.oval(ctx, x, y, r);
        this.oval(ctx, x, y, r * 0.42);
        for (let l = 0; l < 4; l++) {
          const a = this.time * 4 + i + (l * Math.PI * 0.5);
          this.oval(ctx, x + Math.cos(a) * r * 0.72, y + Math.sin(a) * r * 0.72, 2.2, 2.2, true);
        }
      }
    } else if (opt === 6) {
      // Lots of Winged Sheep drifting & flapping gently!
      for (let i = 0; i < 16; i++) {
        const x = znWrap(znNoise(i * 37.3) * VW + Math.sin(this.time * 1.1 + i) * 40, VW);
        const y = znWrap(scroll * (0.72 + (i % 3) * 0.16) + i * 68, 1020) - 60;
        const fl = Math.sin(this.time * 8 + i * 2.1) * 8;
        this.style(ctx, col, p, 0.76, false, fade);
        // Little angel wings
        this.poly(ctx, [[x - 10, y - 2], [x - 24, y - 10 + fl], [x - 20, y + 4 + fl * 0.5], [x - 10, y + 4]]);
        this.poly(ctx, [[x + 10, y - 2], [x + 24, y - 10 + fl], [x + 20, y + 4 + fl * 0.5], [x + 10, y + 4]]);
        // Fluffy cloud-wool body (4 puffs)
        this.oval(ctx, x, y, 12, 14);
        this.oval(ctx, x - 6, y - 5, 7, 7);
        this.oval(ctx, x + 6, y - 5, 7, 7);
        this.oval(ctx, x, y + 8, 8, 7);
        // Cute head & ears at top
        this.oval(ctx, x, y - 15, 6, 7, true);
        this.poly(ctx, [[x - 6, y - 16], [x - 11, y - 13]]);
        this.poly(ctx, [[x + 6, y - 16], [x + 11, y - 13]]);
      }
    } else if (opt === 7) {
      // Lots of buzzing Flies darting erratically
      for (let i = 0; i < 28; i++) {
        const bx = znNoise(i * 61.3) * VW;
        const jx = Math.sin(this.time * (7 + (i % 5)) + i * 3.1) * 32 + Math.cos(this.time * 13 + i) * 10;
        const x = znWrap(bx + jx, VW);
        const y = znWrap(scroll * (0.85 + (i % 4) * 0.25) + i * 42 + Math.sin(this.time * 9 + i) * 18, 980) - 40;
        const buzz = (Math.floor(this.time * 28 + i) & 1) ? 9 : 4;
        this.style(ctx, col, p, 0.72, false, fade);
        this.oval(ctx, x, y, 3, 5, true);
        this.oval(ctx, x - 6, y - 1, buzz * 0.7, 3);
        this.oval(ctx, x + 6, y - 1, buzz * 0.7, 3);
      }
    } else if (opt === 8) {
      // Conway's Game of Life creatures cycling through authentic multi-phase states!
      const cell = 11;
      const gen = Math.floor(this.time * 4.5);
      for (let i = 0; i < 14; i++) {
        const pat = GOL_PATTERNS[i % GOL_PATTERNS.length];
        const cells = pat[(gen + i) % pat.length];
        const gx = znWrap(znNoise(i * 43.1) * VW + (i % 4 === 0 ? this.time * 28 : 0), VW);
        const gy = znWrap(scroll * (0.75 + (i % 3) * 0.18) + i * 86, 1020) - 60;
        this.style(ctx, col, p, 0.82, p > 0.45, fade);
        for (const [cx, cy] of cells) {
          ctx.fillRect(gx + cx * cell, gy + cy * cell, cell - 2, cell - 2);
        }
      }
    }
    ctx.restore();
  }

  // ==================== 4. TROPOSPHERE LAYER (8 Atmospheric Weather/FX) ====================
  drawTroposphere(ctx, VW, opt, col, fade) {
    const p = this.pulses.tropo;
    const scroll = this.distance * 3.1;
    ctx.save();

    if (opt === 1 || opt === 2) {
      // 1: Sparse Clouds / 2: Dense Clouds (top-down fluffy cumulus clusters)
      const count = opt === 1 ? 7 : 18;
      for (let i = 0; i < count; i++) {
        const x = znWrap(znNoise(i * 29.3) * (VW + 200) - 100, VW + 200) - 100;
        const y = znWrap(scroll * (0.65 + (i % 3) * 0.25) + i * (1150 / count), 1180) - 140;
        const rad = (opt === 1 ? 44 : 62) + znNoise(i * 11.7) * 44 + p * 14;
        this.style(ctx, col, p, opt === 1 ? 0.48 : 0.62, false, fade);
        this.oval(ctx, x, y, rad, rad * 0.78);
        this.oval(ctx, x - rad * 0.55, y + rad * 0.15, rad * 0.65, rad * 0.55);
        this.oval(ctx, x + rad * 0.58, y - rad * 0.12, rad * 0.62, rad * 0.52);
        this.oval(ctx, x + rad * 0.12, y - rad * 0.48, rad * 0.52, rad * 0.46);
      }
    } else if (opt === 3) {
      // Bubbles floating & pulsing across the sky
      for (let i = 0; i < 24; i++) {
        const r = 14 + znNoise(i * 19.3) * 36 + p * 10;
        const x = znWrap(znNoise(i * 41.7) * VW + Math.sin(this.time * 1.4 + i) * 35, VW);
        const y = znWrap(scroll * (0.6 + znNoise(i * 7.1) * 0.6) + i * 52, 1060) - 80;
        this.style(ctx, col, p, 0.58, false, fade);
        this.oval(ctx, x, y, r);
        ctx.beginPath();
        ctx.arc(x, y, r * 0.72, -2.4, -1.6);
        ctx.stroke();
      }
    } else if (opt === 4) {
      // Vertical Speed Streaks rushing past
      for (let i = 0; i < 32; i++) {
        const x = znNoise(i * 53.7) * VW;
        const sp = 1.6 + znNoise(i * 13.1) * 1.8;
        const len = 65 + znNoise(i * 7.9) * 140 + p * 90;
        const y = znWrap(scroll * sp + znNoise(i * 23.3) * 1200, 1180) - 160;
        this.style(ctx, col, p, 0.32 + znNoise(i * 5) * 0.48, p > 0.5, fade);
        this.poly(ctx, [[x, y], [x, y + len]]);
      }
    } else if (opt === 5) {
      // Lasers slicing from different directions with bright impact flares!
      const dirs = [
        [0, 1], [1, 0], [0.7, 0.7], [-0.7, 0.7], [0.4, 0.9], [-0.4, 0.9],
      ];
      for (let i = 0; i < 8; i++) {
        const cyc = (this.time * (1.8 + (i % 3) * 0.5) + i * 0.37) % 1;
        const [dx, dy] = dirs[i % dirs.length];
        const sx = znNoise(i * 31.1 + Math.floor(this.time * 0.5)) * VW;
        const sy = znNoise(i * 17.7 + Math.floor(this.time * 0.5)) * 900;
        const dist = (cyc - 0.5) * 1500;
        const bx = sx + dx * dist, by = sy + dy * dist;
        const len = 140 + p * 120;
        this.style(ctx, col, p, 0.85, true, fade);
        this.poly(ctx, [[bx - dx * len, by - dy * len], [bx, by]]);
        this.oval(ctx, bx, by, 5 + p * 6, 5 + p * 6, true);
      }
    } else if (opt === 6) {
      // Explosions: blooming shockwave rings & jagged starburst blasts
      for (let i = 0; i < 7; i++) {
        const cyc = (this.time * (0.9 + (i % 3) * 0.35) + i * 0.29) % 1;
        const seed = Math.floor(this.time * (0.9 + (i % 3) * 0.35) + i * 0.29);
        const ex = VW * (0.1 + znNoise(seed * 17 + i * 31) * 0.8);
        const ey = znWrap(znNoise(seed * 23 + i * 13) * 820 + cyc * 140, 900);
        const rad = 12 + cyc * (110 + p * 60);
        const a = Math.max(0, 1 - cyc);
        this.style(ctx, col, p, a * 0.9, cyc < 0.4, fade);
        this.oval(ctx, ex, ey, rad);
        const pts = [];
        for (let k = 0; k < 14; k++) {
          const ang = (k / 14) * Math.PI * 2 + seed;
          const rr = rad * ((k & 1) ? 0.55 : 1.05);
          pts.push([ex + Math.cos(ang) * rr, ey + Math.sin(ang) * rr]);
        }
        this.poly(ctx, pts, true);
      }
    } else if (opt === 7) {
      // Wind Gusts: sweeping curled vector wind ribbons with spiral eddies
      for (let i = 0; i < 10; i++) {
        const y0 = znWrap(scroll * 0.8 + i * 110, 1020) - 60;
        const x0 = znWrap(this.time * (220 + (i % 3) * 90) + i * 230, VW + 340) - 170;
        const len = 130 + (i % 3) * 45 + p * 40;
        this.style(ctx, col, p, 0.58, false, fade);
        const pts = [];
        for (let s = 0; s <= 12; s++) {
          const u = s / 12;
          pts.push([x0 + u * len, y0 + Math.sin(u * Math.PI * 2 + i) * 16]);
        }
        this.poly(ctx, pts);
        // Spiral curl at tip
        const cx = x0 + len, cy = y0 - 10;
        ctx.beginPath();
        ctx.arc(cx, cy, 12 + p * 5, Math.PI * 0.5, Math.PI * 2.1);
        ctx.stroke();
      }
    } else if (opt === 8) {
      // Flying Leaves tumbling & fluttering in the breeze
      for (let i = 0; i < 24; i++) {
        const x = znWrap(znNoise(i * 37.9) * VW + Math.sin(this.time * 2.1 + i * 1.4) * 95, VW);
        const y = znWrap(scroll * (0.75 + (i % 4) * 0.18) + i * 48, 1020) - 60;
        const rot = this.time * (2.6 + (i % 3)) + i * 1.3;
        const sz = 12 + (i % 3) * 5 + p * 4;
        this.style(ctx, col, p, 0.72, false, fade);
        ctx.save();
        ctx.translate(x, y);
        ctx.rotate(rot);
        this.poly(ctx, [[0, -sz], [sz * 0.55, -sz * 0.2], [sz * 0.35, sz * 0.6], [0, sz], [-sz * 0.35, sz * 0.6], [-sz * 0.55, -sz * 0.2]], true);
        this.poly(ctx, [[0, -sz], [0, sz * 1.25]]);
        ctx.restore();
      }
    }
    ctx.restore();
  }

  // ==================== 5. MAIN CHARACTERS (8 Top-Down Flyers + Special Actions) ====================
  drawMain(ctx, VW, opt, col, fade) {
    const p = this.pulses.main;
    const act = this.actionT > 0 ? Math.sin(this.actionT * Math.PI) : 0; // smooth 0 -> 1 -> 0
    const cx = VW * 0.5 + Math.sin(this.time * 1.35) * 48;
    const cy = 635 + Math.sin(this.phase * Math.PI) * (7 + p * 12);

    ctx.save();
    ctx.translate(cx, cy);
    this.style(ctx, col, p, 0.96, true, fade);

    if (opt === 1) {
      // 1: Plane (special action: 360° barrel roll + twin plasma laser volley!)
      const roll = this.actionT > 0 ? Math.cos(this.actionT * Math.PI * 2) : 1;
      const sx = (roll >= 0 ? 1 : -1) * Math.max(0.22, Math.abs(roll));
      if (act > 0.15) {
        // Twin upward plasma bolts during barrel roll!
        for (let b = 0; b < 3; b++) {
          const by = -90 - ((this.time * 900 + b * 140) % 440);
          this.poly(ctx, [[-34, by], [-34, by - 46]]);
          this.poly(ctx, [[34, by], [34, by - 46]]);
        }
      }
      ctx.save();
      ctx.scale(sx, 1);
      const hull = [[0,-82],[14,-44],[20,-12],[86,28],[86,44],[20,30],[16,60],[38,76],[38,86],[10,76],[0,84],[-10,76],[-38,86],[-38,76],[-16,60],[-20,30],[-86,44],[-86,28],[-20,-12],[-14,-44]];
      ctx.fillStyle = '#080f14'; ctx.globalAlpha = fade; this.poly(ctx, hull, true, true);
      this.style(ctx, col, p, 0.98, true, fade); this.poly(ctx, hull, true);
      this.oval(ctx, 0, -28, 8, 22);
      // Twin afterburner flame cones
      const fl = 22 + p * 30 + act * 36;
      this.poly(ctx, [[-12, 82], [-8, 82 + fl], [-4, 82]]);
      this.poly(ctx, [[4, 82], [8, 82 + fl], [12, 82]]);
      ctx.restore();
    } else if (opt === 2) {
      // 2: Helicopter (special action: 360° hover spin + expanding rotor shockwave rings!)
      if (act > 0.1) {
        this.style(ctx, col, p, act * 0.65, true, fade);
        this.oval(ctx, 0, -8, 100 + this.actionT * 140);
        this.oval(ctx, 0, -8, 60 + this.actionT * 95);
      }
      ctx.save();
      if (this.actionT > 0) ctx.rotate(this.actionT * Math.PI * 2);
      this.style(ctx, col, p, 0.96, true, fade);
      // Skids
      this.poly(ctx, [[-28, -42], [-28, 34]]);
      this.poly(ctx, [[28, -42], [28, 34]]);
      this.poly(ctx, [[-28, -14], [28, -14]]);
      this.poly(ctx, [[-28, 16], [28, 16]]);
      // Fuselage + tail boom
      const body = [[0,-56],[20,-34],[22,12],[8,34],[5,88],[16,92],[16,98],[-16,98],[-16,92],[-5,88],[-8,34],[-22,12],[-20,-34]];
      ctx.fillStyle = '#080f14'; ctx.globalAlpha = fade; this.poly(ctx, body, true, true);
      this.style(ctx, col, p, 0.96, true, fade); this.poly(ctx, body, true);
      // Fast spinning 4-blade main rotor
      const ra = this.time * (22 + act * 18);
      this.style(ctx, col, p, 0.35, false, fade);
      this.oval(ctx, 0, -10, 92);
      this.style(ctx, col, p, 0.95, true, fade);
      for (let b = 0; b < 4; b++) {
        const a = ra + b * Math.PI * 0.5;
        this.poly(ctx, [[0, -10], [Math.cos(a) * 90, -10 + Math.sin(a) * 90]]);
      }
      this.oval(ctx, 0, -10, 8, 8, true);
      ctx.restore();
    } else if (opt === 3) {
      // 3: UFO (special action: pulsing concentric energy warp rings + hyper rim strobe!)
      const r = 68 + p * 12;
      if (act > 0.08) {
        for (let k = 0; k < 3; k++) {
          const rr = r + ((this.time * 280 + k * 65) % 190);
          this.style(ctx, col, p, (1 - (rr - r) / 190) * act * 0.9, true, fade);
          this.oval(ctx, 0, 0, rr);
        }
      }
      ctx.fillStyle = '#080f14'; ctx.globalAlpha = fade; this.oval(ctx, 0, 0, r, r, true);
      this.style(ctx, col, p, 0.96, true, fade);
      this.oval(ctx, 0, 0, r);
      this.oval(ctx, 0, 0, r * 0.62);
      this.oval(ctx, 0, 0, r * 0.32);
      const lights = 8;
      for (let i = 0; i < lights; i++) {
        const a = this.time * (3.5 + act * 10) + (i / lights) * Math.PI * 2;
        const lit = ((Math.floor(this.time * (act > 0 ? 18 : 6)) + i) & 1) === 0;
        this.oval(ctx, Math.cos(a) * r * 0.8, Math.sin(a) * r * 0.8, lit ? 5.5 : 3.5, lit ? 5.5 : 3.5, lit);
      }
    } else if (opt === 4) {
      // 4: Phoenix (special action: blazing solar wing-flare burst + trailing embers!)
      const flap = Math.sin(this.phase * Math.PI * 2) * 18 * (1 - act * 0.6);
      const spread = 1 + act * 0.34;
      if (act > 0.1) {
        this.style(ctx, col, p, act * 0.85, true, fade);
        this.oval(ctx, 0, 0, 88 + this.actionT * 130);
        for (let e = 0; e < 12; e++) {
          const a = (e / 12) * Math.PI * 2 + this.time * 2;
          const d = 70 + act * 95 + (e % 3) * 18;
          this.poly(ctx, [[Math.cos(a) * d, Math.sin(a) * d], [Math.cos(a) * (d + 16), Math.sin(a) * (d + 16)]]);
        }
      }
      this.style(ctx, col, p, 0.96, true, fade);
      // Sweeping multi-feather wings
      for (const s of [-1, 1]) {
        const wing = [
          [s * 12, -24], [s * 54 * spread, -48 + flap * 0.5], [s * 116 * spread, -26 + flap],
          [s * 96 * spread, 4 + flap * 0.7], [s * 108 * spread, 20 + flap * 0.6],
          [s * 68 * spread, 24 + flap * 0.3], [s * 16, 18],
        ];
        ctx.fillStyle = '#080f14'; ctx.globalAlpha = fade; this.poly(ctx, wing, true, true);
        this.style(ctx, col, p, 0.96, true, fade); this.poly(ctx, wing, true);
      }
      // Sleek body, crest & 3 undulating fire tail plumes
      this.poly(ctx, [[0,-66],[10,-40],[12,18],[0,34],[-12,18],[-10,-40]], true);
      for (const tx of [-14, 0, 14]) {
        const w = Math.sin(this.time * 9 + tx) * 14;
        const tlen = 86 + p * 24 + act * 36;
        this.poly(ctx, [[tx * 0.5, 28], [tx + w * 0.5, 28 + tlen * 0.5], [tx * 1.2 + w, 28 + tlen]]);
      }
    } else if (opt === 5) {
      // 5: Big Bee (special action: energetic figure-8 waggle dance + glowing pollen stars!)
      ctx.save();
      if (this.actionT > 0) {
        const u = this.actionT * Math.PI * 2;
        ctx.translate(Math.sin(u) * 85, Math.sin(u * 2) * 32);
        ctx.rotate(Math.cos(u) * 0.45);
        this.style(ctx, col, p, 0.85, true, fade);
        for (let s = 0; s < 6; s++) {
          const sx = (s - 2.5) * 26, sy = 56 + ((this.time * 180 + s * 30) % 70);
          this.poly(ctx, [[sx - 5, sy], [sx + 5, sy]]);
          this.poly(ctx, [[sx, sy - 5], [sx, sy + 5]]);
        }
      }
      // Rapidly buzzing translucent double wings
      const bw = Math.sin(this.time * (38 + act * 18)) * 12;
      this.style(ctx, col, p, 0.68, false, fade);
      this.oval(ctx, -46, -6 + bw * 0.4, 38, 18);
      this.oval(ctx, 46, -6 - bw * 0.4, 38, 18);
      this.oval(ctx, -36, 16 - bw * 0.3, 26, 12);
      this.oval(ctx, 36, 16 + bw * 0.3, 26, 12);
      // Striped chubby body + head + antennae + stinger
      ctx.fillStyle = '#080f14'; ctx.globalAlpha = fade; this.oval(ctx, 0, 6, 30, 44, true);
      this.style(ctx, col, p, 0.96, true, fade);
      this.oval(ctx, 0, 6, 30, 44);
      for (const sy of [-12, 4, 20, 34]) {
        const hw = Math.sqrt(Math.max(0, 1 - ((sy - 6) / 44) ** 2)) * 29;
        this.poly(ctx, [[-hw, sy], [hw, sy]]);
      }
      this.oval(ctx, 0, -44, 18, 16);
      this.poly(ctx, [[-8, -58], [-20, -76]]);
      this.poly(ctx, [[8, -58], [20, -76]]);
      this.poly(ctx, [[0, 50], [0, 68]]); // stinger
      ctx.restore();
    } else if (opt === 6) {
      // 6: Flying (Winged) Pig (special action: joyful turbo-flap spin + star sparkles!)
      ctx.save();
      if (this.actionT > 0) {
        ctx.rotate(this.actionT * Math.PI * 2);
        this.style(ctx, col, p, 0.85, true, fade);
        for (let s = 0; s < 5; s++) {
          const a = (s / 5) * Math.PI * 2 + this.time * 4;
          const sx = Math.cos(a) * 95, sy = Math.sin(a) * 95;
          this.poly(ctx, [[sx - 7, sy], [sx + 7, sy]]);
          this.poly(ctx, [[sx, sy - 7], [sx, sy + 7]]);
        }
      }
      const fl = Math.sin(this.time * (12 + act * 14)) * 18;
      // Flapping angel wings
      this.style(ctx, col, p, 0.92, true, fade);
      for (const s of [-1, 1]) {
        this.poly(ctx, [[s * 30, -14], [s * 84, -34 + fl], [s * 76, 2 + fl * 0.7], [s * 62, 18 + fl * 0.4], [s * 30, 12]], true);
      }
      // Chubby round pig body
      ctx.fillStyle = '#080f14'; ctx.globalAlpha = fade; this.oval(ctx, 0, 6, 36, 44, true);
      this.style(ctx, col, p, 0.96, true, fade); this.oval(ctx, 0, 6, 36, 44);
      // Pig head, floppy ears, snout + nostrils, and curly tail!
      this.oval(ctx, 0, -40, 24, 20);
      this.poly(ctx, [[-20, -46], [-34, -58], [-14, -56]], true);
      this.poly(ctx, [[20, -46], [34, -58], [14, -56]], true);
      this.oval(ctx, 0, -58, 12, 8);
      this.oval(ctx, -4, -58, 2, 2.5, true);
      this.oval(ctx, 4, -58, 2, 2.5, true);
      // Curly corkscrew tail
      const tw = Math.sin(this.time * 8) * 6;
      this.poly(ctx, [[0, 50], [8 + tw, 58], [-6 + tw, 66], [6 + tw, 74]]);
      ctx.restore();
    } else if (opt === 7) {
      // 7: 3 Circles Revolving Around Each Other (special action: supernova slingshot expansion + energy triangle!)
      const orbR = 44 + p * 18 + act * 72;
      const spd = 2.8 + act * 6.5;
      const pts = [];
      this.style(ctx, col, p, 0.35 + act * 0.45, false, fade);
      this.oval(ctx, 0, 0, orbR);
      for (let i = 0; i < 3; i++) {
        const a = this.time * spd + (i * Math.PI * 2) / 3;
        pts.push([Math.cos(a) * orbR, Math.sin(a) * orbR]);
      }
      if (act > 0.1) {
        this.style(ctx, col, p, act * 0.9, true, fade);
        this.poly(ctx, pts, true);
      }
      for (let i = 0; i < 3; i++) {
        const [ox, oy] = pts[i];
        const cr = 22 + p * 8 + (i === 0 ? 4 : 0);
        ctx.fillStyle = '#080f14'; ctx.globalAlpha = fade; this.oval(ctx, ox, oy, cr, cr, true);
        this.style(ctx, col, p, 0.98, true, fade);
        this.oval(ctx, ox, oy, cr);
        this.oval(ctx, ox, oy, cr * 0.45, cr * 0.45, act > 0.3);
      }
    } else if (opt === 8) {
      // 8: Groover (top-down person flying with arms stretched wide to the sides! Special action: spinning star-dive twist!)
      ctx.save();
      if (this.actionT > 0) {
        ctx.rotate(this.actionT * Math.PI * 2);
        this.style(ctx, col, p, act * 0.75, true, fade);
        for (let r = 0; r < 8; r++) {
          const a = (r / 8) * Math.PI * 2;
          this.poly(ctx, [[Math.cos(a) * 68, Math.sin(a) * 68], [Math.cos(a) * 102, Math.sin(a) * 102]]);
        }
      }
      const sway = Math.sin(this.phase * Math.PI * 2) * 10;
      const kick = Math.sin(this.phase * Math.PI * 2) * 14;
      // Flowing scarf / wind cape behind shoulders
      this.style(ctx, col, p, 0.55, false, fade);
      this.poly(ctx, [[-16, -12], [-28 + sway, 44], [0, 32], [28 + sway, 44], [16, -12]]);
      this.style(ctx, col, p, 0.98, true, fade);
      // Outstretched arms wide to the left and right!
      this.poly(ctx, [[-94, -14 + sway], [-50, -18], [-18, -16], [18, -16], [50, -18], [94, -14 - sway]]);
      this.oval(ctx, -96, -14 + sway, 6);
      this.oval(ctx, 96, -14 - sway, 6);
      // Torso (top-down back & shoulders)
      const torso = [[-18, -22], [18, -22], [14, 24], [-14, 24]];
      ctx.fillStyle = '#080f14'; ctx.globalAlpha = fade; this.poly(ctx, torso, true, true);
      this.style(ctx, col, p, 0.98, true, fade); this.poly(ctx, torso, true);
      // Head looking forward (upward)
      ctx.fillStyle = '#080f14'; ctx.globalAlpha = fade; this.oval(ctx, 0, -40, 16, 16, true);
      this.style(ctx, col, p, 0.98, true, fade); this.oval(ctx, 0, -40, 16, 16);
      // Trailing legs kicking in the air
      this.poly(ctx, [[-9, 24], [-14 - kick * 0.4, 58], [-16 - kick * 0.5, 84 + kick * 0.4]]);
      this.poly(ctx, [[9, 24], [14 + kick * 0.4, 58], [16 + kick * 0.5, 84 - kick * 0.4]]);
      ctx.restore();
    }

    ctx.restore();
  }
}
