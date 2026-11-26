// Composable 5-Layer Retro-Phosphor Parallax World ("Horizon World")
// Synced with updated ../fmviz: left-balanced framing (character 0.42W, celestial 0.28W),
// diversified & densified sky/landscape/background layers, 16 cohesive + colorful themes,
// 7 visualizers + None (using real waveform/FFT), smooth layer crossfades, zero dependencies.

import { VIZ_FLAG } from '../protocol.js';

export const HORIZON_PHOSPHOR = [
  '#a5f1d2', // 0: Mint phosphor
  '#81c9cf', // 1: Ice blue
  '#ff6595', // 2: Hot pink
  '#f6c978', // 3: Amber terminal
  '#b3a0ee', // 4: Violet haze
  '#e0e5dd', // 5: Paper white
  '#ff3d7f', // 6: Neon coral
  '#00f0ff', // 7: Electric cyan
  '#c8ff2e', // 8: Acid lime
  '#ff8a2b', // 9: Tangerine flare
  '#ffd83b', // 10: Solar yellow
  '#d966ff', // 11: Hyper magenta
];

export const HORIZON_THEMES = [
  { name: 'Phosphor Classic', bd: ['#000000'],                        c: { main: 0,  bg: 3,  land: 1,  viz: 5,  sky: 2 } },
  { name: 'Midnight Neon',    bd: ['#080b12'],                        c: { main: 2,  bg: 4,  land: 1,  viz: 0,  sky: 3 } },
  { name: 'Blue Hour',        bd: ['#102c46', '#173d48', '#080b12'],  c: { main: 1,  bg: 5,  land: 0,  viz: 1,  sky: 3 } },
  { name: 'Afterglow',        bd: ['#351424', '#692e28', '#16101a'],  c: { main: 3,  bg: 2,  land: 4,  viz: 5,  sky: 3 } },
  { name: 'Arcade Dusk',      bd: ['#271b3c', '#20394c', '#0b1518'],  c: { main: 2,  bg: 1,  land: 4,  viz: 3,  sky: 2 } },
  { name: 'Aurora',           bd: ['#07302c', '#154c49', '#101e2b'],  c: { main: 0,  bg: 1,  land: 0,  viz: 5,  sky: 4 } },
  { name: 'Deep Teal',        bd: ['#092329'],                        c: { main: 0,  bg: 5,  land: 1,  viz: 0,  sky: 3 } },
  { name: 'Paper CRT',        bd: ['#000000'],                        c: { main: 5,  bg: 5,  land: 1,  viz: 5,  sky: 5 } },
  { name: 'Miami Vice',       bd: ['#2c0b3a', '#6e1650', '#121a30'],  c: { main: 6,  bg: 7,  land: 11, viz: 10, sky: 9 } },
  { name: 'Tropical Neon',    bd: ['#072e3a', '#105456', '#0a1c2a'],  c: { main: 8,  bg: 6,  land: 7,  viz: 10, sky: 9 } },
  { name: 'Acid Candy',       bd: ['#220836', '#4a1252', '#10142a'],  c: { main: 8,  bg: 11, land: 7,  viz: 6,  sky: 10 } },
  { name: 'Synthwave Gold',   bd: ['#2a0a24', '#6e2028', '#140c1e'],  c: { main: 10, bg: 9,  land: 6,  viz: 7,  sky: 11 } },
  { name: 'Prism Pop',        bd: ['#141038', '#242c5c', '#0e1424'],  c: { main: 7,  bg: 10, land: 6,  viz: 8,  sky: 11 } },
  { name: 'Cyber Citrus',     bd: ['#0a241c', '#184228', '#091418'],  c: { main: 8,  bg: 10, land: 9,  viz: 7,  sky: 6 } },
  { name: 'Ultraviolet',      bd: ['#180638', '#3e1268', '#0c0820'],  c: { main: 11, bg: 7,  land: 6,  viz: 8,  sky: 10 } },
  { name: 'Coral Reef',       bd: ['#0a2c44', '#165260', '#1c1830'],  c: { main: 9,  bg: 6,  land: 7,  viz: 8,  sky: 10 } },
];

export const HORIZON_MAIN_NAMES = ['None', 'Muscle Car', 'Groover', 'Cowboy', 'Motorbike', 'Dirt Bike', 'Penny-Farthing', 'Cloud Rider', 'Capybara', 'Robot'];
export const HORIZON_BG_NAMES   = ['None', 'Trees', 'Street Life', 'Animals', 'Shapes', 'Singing Choir', 'Bird Flocks', 'Bunnies', 'Traffic', 'Ball Toss'];
export const HORIZON_LAND_NAMES = ['None', 'Mountains', 'City', 'Beach & Ocean', 'Psychedelic', 'Cloud Sea', 'Giant Robots', 'Giant Faces', 'Morphing Blobs'];
export const HORIZON_SKY_NAMES  = ['None', 'Sun & Clouds', 'Rainy Night', 'Deep Space', 'Fireworks', 'Snowy Sky', 'Alien Ship', 'Tornado Eye', 'Bubbles'];
export const HORIZON_VIZ_NAMES  = ['None', 'Bars', 'Waveform', '3D Mesh', 'Vectorscope', 'Radial Halo', '3D Tunnel', 'Waterfall', 'Liquid Mesh'];

export const HORIZON_FACTORY_PRESETS = [
  { slot: 0, name: 'Outrun Cruise',  sceneId: 5, paletteId: 20, params: [38,  38,  42,  42, 100, 128, 216, 128], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 1, name: 'Rainy Groove',   sceneId: 5, paletteId: 13, params: [64,  64,  71,  71,  42, 112, 216, 128], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 2, name: 'Dirtbike Snow',  sceneId: 5, paletteId: 14, params: [141, 141, 42, 156, 185, 144, 200, 128], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 3, name: 'Neon Motorbike', sceneId: 5, paletteId: 24, params: [115, 115, 71, 128, 156, 168, 200, 128], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 4, name: 'Cloud & Drops',  sceneId: 5, paletteId: 21, params: [192, 166, 156, 242, 242, 112, 208, 128], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 5, name: 'Alien Breakbot', sceneId: 5, paletteId: 26, params: [243, 218, 185, 185, 242, 128, 192, 128], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.LFO_DRIFT },
];

export function worldZoomPct(rawVal) {
  return rawVal <= 128
    ? 50 + Math.round((rawVal * 50) / 128)
    : 100 + Math.round(((rawVal - 128) * 100) / 127);
}

export function formatHorizonParam(idx, rawVal) {
  if (idx === 0) return HORIZON_MAIN_NAMES[Math.min(HORIZON_MAIN_NAMES.length - 1, (rawVal * HORIZON_MAIN_NAMES.length) >> 8)];
  if (idx === 1) return HORIZON_BG_NAMES[Math.min(HORIZON_BG_NAMES.length - 1, (rawVal * HORIZON_BG_NAMES.length) >> 8)];
  if (idx === 2) return HORIZON_LAND_NAMES[Math.min(HORIZON_LAND_NAMES.length - 1, (rawVal * HORIZON_LAND_NAMES.length) >> 8)];
  if (idx === 3) return HORIZON_SKY_NAMES[Math.min(HORIZON_SKY_NAMES.length - 1, (rawVal * HORIZON_SKY_NAMES.length) >> 8)];
  if (idx === 4) return HORIZON_VIZ_NAMES[Math.min(HORIZON_VIZ_NAMES.length - 1, (rawVal * HORIZON_VIZ_NAMES.length) >> 8)];
  if (idx === 5) return `${Math.round(25 + (rawVal / 255) * 175)}%`;
  if (idx === 6) return `${Math.round((rawVal / 255) * 100)}%`;
  return `${worldZoomPct(rawVal)}%`;
}

export function randomizeHorizonParams(curParams, rand = Math.random) {
  const next = [...curParams];
  const pickVal = (count) => Math.min(255, Math.floor(((Math.floor(rand() * count) + 0.5) * 256) / count));
  const counts = [HORIZON_MAIN_NAMES.length, HORIZON_BG_NAMES.length, HORIZON_LAND_NAMES.length, HORIZON_SKY_NAMES.length, HORIZON_VIZ_NAMES.length];
  const indices = [0, 1, 2, 3, 4].sort(() => rand() - 0.5);
  const n = 1 + Math.floor(rand() * 4);
  for (let i = 0; i < n; i++) {
    const k = indices[i];
    next[k] = pickVal(counts[k]);
  }
  return next;
}

const HW_ROAD_TOP = 705;
const FADE_DUR = 0.45;
const hwNoise = (s) => { const v = Math.sin(s * 127.1 + 311.7) * 43758.5453; return v - Math.floor(v); };
const hwWrap = (v, m) => ((v % m) + m) % m;

export class HorizonWorldEngine {
  constructor() {
    this.distance = 0;
    this.time = 0;
    this.phase = 0;
    this.lastTimeSec = 0;
    this.pulses = { sky: 0, land: 0, bg: 0, main: 0 };
    this.meshRows = 24;
    this.meshCols = 40;
    this.meshHist = new Float32Array(this.meshRows * this.meshCols);
    this.meshAcc = 0;
    this.tunRings = 12;
    this.tunSegs = 24;
    this.tunHist = new Float32Array(this.tunRings * this.tunSegs);
    this.tunAcc = 0;
    this.wfRows = 22;
    this.wfCols = 40;
    this.wfHist = new Float32Array(this.wfRows * this.wfCols);
    this.wfAcc = 0;
    this.drops = [];
    this.dropTimer = 0;
    this.actionT = 0;         // >0..1 while a character special action is running
    this.actionDur = 2.2;     // Duration (seconds) of each special action
    this.actionCooldown = 1.8; // Triggers quickly (~1.8s) after selecting a character
    this.lastMainOpt = -1;
    this.vizCvs = null;
    this.landCvs = null;
    this.ovlCvs = null;
    this.prevOpts = null;
    this.fades = {};
  }

  updateFades(opts, dt) {
    if (!this.prevOpts) { this.prevOpts = { ...opts }; return; }
    for (const k of ['main', 'bg', 'land', 'sky', 'viz']) {
      if (opts[k] !== this.prevOpts[k]) {
        this.fades[k] = { from: this.prevOpts[k], t: 0 };
        this.prevOpts[k] = opts[k];
      }
      if (this.fades[k]) {
        this.fades[k].t += dt / FADE_DUR;
        if (this.fades[k].t >= 1) delete this.fades[k];
      }
    }
  }

  drawWithFade(ctx, key, curVal, drawFn) {
    const tr = this.fades[key];
    if (!tr) { if (curVal > 0) drawFn(curVal, 1); return; }
    const s = tr.t * tr.t * (3 - 2 * tr.t);
    if (tr.from > 0 && s < 1) drawFn(tr.from, 1 - s);
    if (curVal > 0 && s > 0) drawFn(curVal, s);
  }

  render(ctx, W, H, palCss, state, bands, beat, rawParams, timeSec, pal = null) {
    const dt = this.lastTimeSec ? Math.min(0.05, Math.max(0.001, timeSec - this.lastTimeSec)) : 0.016;
    this.lastTimeSec = timeSec;

    const opts = {
      main: Math.min(HORIZON_MAIN_NAMES.length - 1, (rawParams[0] * HORIZON_MAIN_NAMES.length) >> 8),
      bg:   Math.min(HORIZON_BG_NAMES.length - 1,   (rawParams[1] * HORIZON_BG_NAMES.length) >> 8),
      land: Math.min(HORIZON_LAND_NAMES.length - 1, (rawParams[2] * HORIZON_LAND_NAMES.length) >> 8),
      sky:  Math.min(HORIZON_SKY_NAMES.length - 1,  (rawParams[3] * HORIZON_SKY_NAMES.length) >> 8),
      viz:  Math.min(HORIZON_VIZ_NAMES.length - 1,  (rawParams[4] * HORIZON_VIZ_NAMES.length) >> 8),
    };
    const speedPct = 25 + (rawParams[5] / 255) * 175;
    const landOpacity = Math.round((rawParams[6] / 255) * 100);
    const zoom = worldZoomPct(rawParams[7] ?? 128) / 100;
    const theme = pal?.worldTheme || null;
    const bpm = state.bpm || 120;
    const gain = (state.masterGain ?? 128) / 128;

    this.updateFades(opts, dt);
    this.time += dt;
    this.phase += dt * (bpm / 60);
    this.distance += dt * (bpm / 60) * 42 * (speedPct / 100);

    // Character special-action scheduler: fires ~1.8s after selecting any character,
    // repeats every ~5s automatically, and also fires early on strong beat drops!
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
      if (this.actionCooldown <= 0 || bigDrop) {
        this.actionT = 0.001;
      }
    }

    const avg = (a, b) => { let s = 0; for (let i = a; i <= b; i++) s += bands[i]; return s / (b - a + 1); };
    const targets = {
      sky: avg(0, 2),
      land: avg(3, 5),
      bg: avg(6, 9),
      main: Math.min(1, avg(10, 15) + ((state.flags & VIZ_FLAG.BEAT_PUNCH) ? beat * 0.35 : 0)),
    };
    const k = Math.min(1, dt * 15);
    for (const key of ['sky', 'land', 'bg', 'main']) {
      this.pulses[key] += (targets[key] - this.pulses[key]) * k;
    }

    const wcss = pal?.worldCss || null;
    const cols = wcss ? {
      sky:  wcss.far,
      viz:  wcss.viz,
      land: wcss.mid,
      bg:   wcss.bg,
      main: wcss.main,
    } : (theme ? {
      sky:  HORIZON_PHOSPHOR[theme.c.sky],
      viz:  HORIZON_PHOSPHOR[theme.c.viz],
      land: HORIZON_PHOSPHOR[theme.c.land],
      bg:   HORIZON_PHOSPHOR[theme.c.bg],
      main: HORIZON_PHOSPHOR[theme.c.main],
    } : {
      sky:  palCss(0.45),
      viz:  palCss(0.88),
      land: palCss(0.68),
      bg:   palCss(0.80),
      main: palCss(0.98),
    });

    const baseScale = H / 900;
    const zScale = baseScale * zoom;
    // Zoom-out (<1) widens panoramic VW and anchors road flush at bottom; zoom-in (>1) zooms smoothly toward hero/horizon
    const VW = zoom < 1 ? (W / zScale) : (W / baseScale);
    const tx = zoom < 1 ? 0 : (W * 0.44 * (1 - zoom));
    const ty = zoom < 1 ? (H - 900 * zScale) : (H * 0.68 * (1 - zoom));

    ctx.save();
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.globalAlpha = 1;
    ctx.shadowBlur = 0;

    // 0. Full-Viewport Palette/Theme Backdrop (always edge-to-edge & smoothly crossfaded)
    const bdStops = wcss ? wcss.bd : (theme ? theme.bd : [palCss(0.08), palCss(0.0)]);
    if (bdStops.length === 1) {
      ctx.fillStyle = bdStops[0];
    } else {
      const grad = ctx.createLinearGradient(0, 0, 0, H);
      bdStops.forEach((c, i) => grad.addColorStop(i / (bdStops.length - 1), c));
      ctx.fillStyle = grad;
    }
    ctx.fillRect(0, 0, W, H);

    ctx.setTransform(zScale, 0, 0, zScale, tx, ty);
    ctx.lineJoin = 'round';
    ctx.lineCap = 'round';

    // 1. Sky & Weather (celestial anchored left at 0.28W, matching updated fmviz)
    this.drawWithFade(ctx, 'sky', opts.sky, (opt, fade) => {
      ctx.save();
      const sScale = 1 + this.pulses.sky * 0.06;
      ctx.translate(VW * 0.28, 300); ctx.scale(sScale, sScale); ctx.translate(-VW * 0.28, -300);
      this.drawSky(ctx, VW, opt, cols.sky, fade);
      ctx.restore();
    });

    // 2. Audio Visualizer layer
    const hasViz = opts.viz > 0 || (this.fades.viz && this.fades.viz.from > 0);
    const hasLand = opts.land > 0 || (this.fades.land && this.fades.land.from > 0);
    const translucent = hasViz && hasLand && landOpacity < 100;
    if (hasViz) {
      if (translucent) {
        this.vizCvs = this.vizCvs || document.createElement('canvas');
        const vctx = this.prepOffscreen(this.vizCvs, W, H, zScale, tx, ty);
        this.drawWithFade(vctx, 'viz', opts.viz, (opt, fade) => this.drawVisualizer(vctx, VW, opt, cols.viz, bands, state.waveform, gain, dt, fade));
        ctx.save(); ctx.setTransform(1, 0, 0, 1, 0, 0); ctx.drawImage(this.vizCvs, 0, 0); ctx.restore();
      } else {
        this.drawWithFade(ctx, 'viz', opts.viz, (opt, fade) => this.drawVisualizer(ctx, VW, opt, cols.viz, bands, state.waveform, gain, dt, fade));
      }
    }

    // 3. Landscape layer (with smooth overlap blending over visualizer)
    if (hasLand) {
      if (translucent) {
        this.landCvs = this.landCvs || document.createElement('canvas');
        const lctx = this.prepOffscreen(this.landCvs, W, H, zScale, tx, ty);
        lctx.save();
        lctx.translate(0, HW_ROAD_TOP); lctx.scale(1, 1 + this.pulses.land * 0.05); lctx.translate(0, -HW_ROAD_TOP);
        this.drawWithFade(lctx, 'land', opts.land, (opt, fade) => this.drawLandscape(lctx, VW, opt, cols.land, fade));
        lctx.restore();
        ctx.save(); ctx.setTransform(1, 0, 0, 1, 0, 0); ctx.drawImage(this.landCvs, 0, 0); ctx.restore();

        this.ovlCvs = this.ovlCvs || document.createElement('canvas');
        const octx = this.prepOffscreen(this.ovlCvs, W, H, 1, 0, 0);
        octx.drawImage(this.vizCvs, 0, 0);
        octx.globalCompositeOperation = 'destination-in';
        octx.drawImage(this.landCvs, 0, 0);
        ctx.save();
        ctx.setTransform(1, 0, 0, 1, 0, 0);
        ctx.globalAlpha = 1 - landOpacity / 100;
        ctx.drawImage(this.ovlCvs, 0, 0);
        ctx.restore();
      } else {
        ctx.save();
        ctx.translate(0, HW_ROAD_TOP); ctx.scale(1, 1 + this.pulses.land * 0.05); ctx.translate(0, -HW_ROAD_TOP);
        this.drawWithFade(ctx, 'land', opts.land, (opt, fade) => this.drawLandscape(ctx, VW, opt, cols.land, fade));
        ctx.restore();
      }
    }

    // Road anchor when any ground/world element is visible
    if (opts.main > 0 || opts.bg > 0 || opts.land > 0) {
      this.drawRoad(ctx, VW, cols);
    }

    // 4. Background layer (2x denser & diversified)
    this.drawWithFade(ctx, 'bg', opts.bg, (opt, fade) => this.drawBackground(ctx, VW, opt, cols.bg, fade));

    // 5. Main Character layer (positioned left-of-center at 0.42W)
    this.drawWithFade(ctx, 'main', opts.main, (opt, fade) => this.drawCharacter(ctx, VW, opt, cols.main, fade));

    // 6. Foreground Precipitation pass (Rain / Snow / Bubbles over whole scene)
    this.drawWithFade(ctx, 'sky', opts.sky, (opt, fade) => {
      if (opt === 2 || opt === 5 || opt === 8) this.drawPrecipitation(ctx, VW, opt, cols.sky, fade);
    });

    // Subtle CRT scanlines when FX toggle is active (in screen space)
    if (state.flags & VIZ_FLAG.FX_TRAILS) {
      ctx.setTransform(1, 0, 0, 1, 0, 0);
      ctx.globalAlpha = 0.16;
      ctx.fillStyle = '#000';
      const step = Math.max(3, Math.round(4 * baseScale));
      for (let y = 0; y < H; y += step) ctx.fillRect(0, y, W, Math.max(1, Math.round(1.5 * baseScale)));
    }
    ctx.restore();
  }

  prepOffscreen(cvs, W, H, scale, tx = 0, ty = 0) {
    if (cvs.width !== W || cvs.height !== H) { cvs.width = W; cvs.height = H; }
    const c = cvs.getContext('2d');
    c.setTransform(1, 0, 0, 1, 0, 0);
    c.globalCompositeOperation = 'source-over';
    c.globalAlpha = 1; c.shadowBlur = 0;
    c.clearRect(0, 0, W, H);
    c.setTransform(scale, 0, 0, scale, tx, ty);
    c.lineJoin = 'round'; c.lineCap = 'round';
    return c;
  }

  style(ctx, col, pulse, alpha = 1, glow = false, fade = 1) {
    ctx.strokeStyle = col;
    ctx.fillStyle = col;
    ctx.globalAlpha = Math.min(1, alpha * (1 + pulse * 0.45)) * fade;
    ctx.lineWidth = 1.4 + pulse * 0.55;
    ctx.shadowColor = col;
    ctx.shadowBlur = glow ? (5 + pulse * 5) * fade : 0;
  }

  poly(ctx, pts, close = false, fill = false) {
    ctx.beginPath();
    for (let i = 0; i < pts.length; i++) {
      if (i === 0) ctx.moveTo(pts[i][0], pts[i][1]); else ctx.lineTo(pts[i][0], pts[i][1]);
    }
    if (close) ctx.closePath();
    if (fill) ctx.fill(); else ctx.stroke();
  }

  oval(ctx, x, y, rx, ry = rx, fill = false) {
    ctx.beginPath(); ctx.ellipse(x, y, rx, ry, 0, 0, Math.PI * 2);
    if (fill) ctx.fill(); else ctx.stroke();
  }

  drawSky(ctx, VW, skyOpt, col, fade) {
    const p = this.pulses.sky, off = this.distance * 0.06;
    this.style(ctx, col, p, 0.34, false, fade);
    for (let i = 0; i < VW / 11; i++) {
      const x = hwWrap(hwNoise(i + 1) * (VW + 50) - off, VW + 50) - 25;
      const y = 95 + hwNoise(i + 301) * 435;
      ctx.globalAlpha = (0.15 + hwNoise(i + 100) * 0.45) * (0.85 + Math.sin(this.time + i) * 0.15) * fade;
      ctx.fillRect(x, y, i % 9 === 0 ? 2 : 1, i % 9 === 0 ? 2 : 1);
      if (i % 19 === 0) this.poly(ctx, [[x - 3, y], [x + 3, y]]);
    }
    const cx = Math.max(120, Math.min(VW - 120, VW * 0.28));
    if (skyOpt === 1) {
      // Striped sun + double pulsing outer rings + 16 rotating sun rays + 4 flapping birds + 4 clouds
      const y = 300, r = Math.min(113, VW * 0.2);
      this.style(ctx, col, p, 0.22, false, fade);
      this.oval(ctx, cx, y, r + 14 + p * 8);
      this.style(ctx, col, p, 0.12, false, fade);
      this.oval(ctx, cx, y, r + 28 + p * 14);
      this.style(ctx, col, p, 0.26, false, fade);
      for (let i = 0; i < 16; i++) {
        const a = (i / 16) * Math.PI * 2 + this.time * 0.07;
        const r0 = r + 10, r1 = r + (i % 2 === 0 ? 36 + p * 16 : 22 + p * 8);
        this.poly(ctx, [[cx + Math.cos(a) * r0, y + Math.sin(a) * r0], [cx + Math.cos(a) * r1, y + Math.sin(a) * r1]]);
      }
      this.style(ctx, col, p, 0.88, true, fade);
      ctx.save(); ctx.beginPath(); ctx.arc(cx, y, r, 0, Math.PI * 2); ctx.clip();
      for (let st = -r; st <= r; st += 7) ctx.fillRect(cx - r, y + st, r * 2, st < -20 ? 5 : Math.max(1, 5 - (st + 20) / 35));
      ctx.restore();
      this.style(ctx, col, p, 0.42, false, fade);
      for (let b = 0; b < 4; b++) {
        const bx = hwWrap(VW * 0.52 + b * 48 - this.time * 18, VW + 120) - 60;
        const by = 185 + b * 18 + Math.sin(this.time * 2.2 + b) * 7;
        const fl = Math.sin(this.time * 7 + b * 1.4) * 6;
        this.poly(ctx, [[bx - 12, by - fl], [bx - 4, by - 2], [bx, by + 2], [bx + 4, by - 2], [bx + 12, by - fl]]);
      }
      this.drawCloud(ctx, hwWrap(VW * 0.28 - 180 - off, VW + 350), 245, 1.2, col, p, fade);
      this.drawCloud(ctx, hwWrap(VW * 0.28 + 200 - off, VW + 350), 368, 0.85, col, p, fade);
      this.drawCloud(ctx, hwWrap(VW * 0.68 - off * 1.2, VW + 350), 192, 0.9, col, p, fade);
      this.drawCloud(ctx, hwWrap(VW * 0.86 - off * 0.9, VW + 350), 296, 0.72, col, p, fade);
    } else if (skyOpt === 2) {
      // Moon + outer halo + crescent highlight + nested craters + clouds + periodic forked lightning on right
      this.style(ctx, col, p, 0.2, false, fade);
      this.oval(ctx, cx, 250, 88 + p * 8);
      this.style(ctx, col, p, 0.82, true, fade);
      this.oval(ctx, cx, 250, 68);
      this.style(ctx, col, p, 0.48, true, fade);
      ctx.beginPath(); ctx.arc(cx, 250, 61, -2.1, -0.35); ctx.stroke();
      this.style(ctx, col, p, 0.28, false, fade);
      for (let i = 0; i < 12; i++) {
        const a = hwNoise(i) * Math.PI * 2, r = hwNoise(i + 50) * 47, cr = 4 + hwNoise(i + 90) * 8;
        this.oval(ctx, cx + Math.cos(a) * r, 250 + Math.sin(a) * r, cr);
        if (i % 3 === 0) this.oval(ctx, cx + Math.cos(a) * r, 250 + Math.sin(a) * r, cr * 0.45);
      }
      this.drawCloud(ctx, hwWrap(VW * 0.28 - 80 - off, VW + 350), 312, 1.6, col, p, fade);
      this.drawCloud(ctx, hwWrap(VW * 0.74 - off * 1.15, VW + 350), 210, 1.35, col, p, fade);
      this.drawCloud(ctx, hwWrap(VW * 0.52 - off * 0.85, VW + 350), 265, 1.0, col, p, fade);
      const lb = hwWrap(this.phase, 16);
      if (lb >= 14.2 && lb < 15.1) {
        const lx = VW * 0.72, flick = Math.sin((lb - 14.2) * 35) > -0.2 ? 0.92 : 0.35;
        this.style(ctx, col, p, flick, true, fade);
        this.poly(ctx, [[lx, 120], [lx - 18, 195], [lx + 8, 206], [lx - 26, 305], [lx + 4, 320], [lx - 32, 430]]);
        this.style(ctx, col, p, flick * 0.65, true, fade);
        this.poly(ctx, [[lx - 18, 195], [lx - 48, 245], [lx - 60, 275]]);
        this.poly(ctx, [[lx - 26, 305], [lx + 16, 355]]);
      }
    } else if (skyOpt === 3) {
      // Deep space: 3-ring planet + storm spot + 2 orbiting moons + right spiral galaxy + 5-star constellation + 3-tail comet
      this.style(ctx, col, p, 0.78, true, fade);
      this.oval(ctx, cx, 265, 70);
      ctx.save(); ctx.translate(cx, 265); ctx.rotate(-0.32);
      this.oval(ctx, 0, 0, 118, 22); this.oval(ctx, 0, 0, 133, 27); this.oval(ctx, 0, 0, 149, 34);
      ctx.restore();
      this.style(ctx, col, p, 0.3, false, fade);
      for (let i = 0; i < 9; i++) this.poly(ctx, [[cx - 55, 230 + i * 9], [cx + 55, 230 + i * 9]]);
      this.oval(ctx, cx - 22, 276, 14, 7);
      // 2 orbiting moons
      for (let m = 0; m < 2; m++) {
        const ma = this.time * (0.45 + m * 0.32) + m * 2.4;
        const mx = cx + Math.cos(ma) * (108 + m * 46), my = 265 + Math.sin(ma) * (36 + m * 20);
        this.style(ctx, col, p, 0.72, true, fade);
        this.oval(ctx, mx, my, m === 0 ? 7 : 5, m === 0 ? 7 : 5, m === 1);
      }
      // 2-arm spinning spiral galaxy on right
      const gx = VW * 0.78, gy = 195;
      this.style(ctx, col, p, 0.45, true, fade);
      this.oval(ctx, gx, gy, 8 + p * 3, 5 + p * 2);
      for (let arm = 0; arm < 2; arm++) {
        const pts = [];
        for (let s = 0; s < 26; s++) {
          const th = s * 0.32 + arm * Math.PI + this.time * 0.28, r = 6 + s * 3.1;
          pts.push([gx + Math.cos(th) * r, gy + Math.sin(th) * r * 0.56]);
        }
        this.poly(ctx, pts);
      }
      // 5-star constellation bridging center-right
      const cStars = [[VW * 0.54, 170], [VW * 0.58, 224], [VW * 0.63, 200], [VW * 0.66, 255], [VW * 0.69, 178]];
      this.style(ctx, col, p, 0.28, false, fade);
      this.poly(ctx, cStars);
      this.style(ctx, col, p, 0.72, true, fade);
      for (const [sx, sy] of cStars) this.oval(ctx, sx, sy, 2.5, 2.5, true);
      // 3-tail comet
      const cmx = VW - hwWrap(this.time * 75, VW + 300);
      this.style(ctx, col, p, 0.62, true, fade);
      this.poly(ctx, [[cmx, 154], [cmx + 118, 132]]);
      this.style(ctx, col, p, 0.34, false, fade);
      this.poly(ctx, [[cmx, 154], [cmx + 92, 124]]);
      this.poly(ctx, [[cmx, 154], [cmx + 88, 144]]);
      this.oval(ctx, cmx, 154, 3.5, 3.5, true);
    } else if (skyOpt === 4) {
      for (let i = 0; i < 7; i++) {
        const cyc = hwWrap(this.phase / 4 + i * 0.145, 1);
        const x = hwWrap(hwNoise(i + 400) * VW - off, VW), y = 130 + hwNoise(i + 450) * 235;
        if (cyc < 0.2) {
          const ty = 460 - (460 - y) * (cyc / 0.2);
          this.style(ctx, col, p, 0.65, true, fade);
          this.poly(ctx, [[x, ty + 34], [x, ty]]);
          this.oval(ctx, x, ty, 2.5, 2.5, true);
          continue;
        }
        const b = (cyc - 0.2) / 0.8, rad = b * 128, grav = b * b * 72, aFade = (1 - b) * 0.85 * fade;
        const kind = hwWrap(i, 3);
        this.style(ctx, col, p, aFade, true, 1);
        if (kind === 1) {
          for (let ray = 0; ray < 18; ray++) {
            const a = (ray / 18) * Math.PI * 2 + b * 1.1;
            this.poly(ctx, [[x + Math.cos(a) * rad * 0.45, y + Math.sin(a) * rad * 0.45 + grav * 0.4], [x + Math.cos(a + 0.35) * rad, y + Math.sin(a + 0.35) * rad + grav]]);
          }
        } else if (kind === 2) {
          const pts = [];
          for (let v = 0; v < 24; v++) {
            const a = (v / 24) * Math.PI * 2 + i, r = (v % 2 === 0) ? rad : rad * 0.48;
            pts.push([x + Math.cos(a) * r, y + Math.sin(a) * r + grav * 0.6]);
          }
          this.poly(ctx, pts, true);
          this.oval(ctx, x, y + grav * 0.4, rad * 0.32);
        } else {
          for (let ray = 0; ray < 24; ray++) {
            const a = (ray / 24) * Math.PI * 2, tx = x + Math.cos(a) * rad, ty = y + Math.sin(a) * rad + grav;
            this.poly(ctx, [[x + Math.cos(a) * rad * 0.68, y + Math.sin(a) * rad * 0.68 + grav * 0.8], [tx, ty]]);
            if (ray % 2 === 0) this.oval(ctx, tx, ty, 1.5, 1.5, true);
          }
        }
      }
    } else if (skyOpt === 5) {
      // 5: Snowy sky (wind ribbons + dense drifting cloud cover)
      this.style(ctx, col, p, 0.22, true, fade);
      for (let rb = 0; rb < 3; rb++) {
        const pts = [], by = 115 + rb * 34;
        for (let x = 0; x <= VW; x += 36) pts.push([x, by + Math.sin(x / 180 + this.time * 0.5 + rb * 1.4) * 24 + Math.cos(x / 95 - this.time * 0.3) * 10]);
        this.poly(ctx, pts);
      }
      const n = Math.max(8, Math.ceil(VW / 160));
      for (let i = 0; i < n; i++) {
        const sp = 0.8 + (i % 3) * 0.25;
        const cx2 = hwWrap(hwNoise(i + 510) * (VW + 420) - off * sp - this.time * (8 + (i % 3) * 4), VW + 420) - 160;
        this.drawCloud(ctx, cx2, 130 + (i % 4) * 52 + hwNoise(i + 540) * 24, 0.85 + hwNoise(i + 570) * 0.9, col, p, fade);
      }
    } else if (skyOpt === 6) {
      // 6: Bottom of a gigantic alien mothership looming across the upper sky
      const sx = VW * 0.5, sy = -110, rx = Math.max(520, VW * 0.58), ry = 320;
      ctx.fillStyle = '#060c12'; ctx.globalAlpha = fade;
      this.oval(ctx, sx, sy, rx, ry, true);
      // Sweeping translucent tractor beam pulsing down from central core
      const bw = 75 + p * 65;
      this.style(ctx, col, p, 0.14 + p * 0.18, false, fade);
      this.poly(ctx, [[sx - 44, sy + ry * 0.64], [sx - bw * 2.2, HW_ROAD_TOP], [sx + bw * 2.2, HW_ROAD_TOP], [sx + 44, sy + ry * 0.64]], true, true);
      this.style(ctx, col, p, 0.36 + p * 0.25, true, fade);
      this.poly(ctx, [[sx - 42, sy + ry * 0.64], [sx - bw * 1.9, HW_ROAD_TOP]]);
      this.poly(ctx, [[sx + 42, sy + ry * 0.64], [sx + bw * 1.9, HW_ROAD_TOP]]);
      for (let r = 0; r < 5; r++) {
        const ry2 = sy + ry * 0.72 + hwWrap(this.time * 95 + r * 92, 460);
        const f = Math.max(0.15, (ry2 - (sy + ry * 0.64)) / 460);
        this.style(ctx, col, p, (1 - f) * 0.5, false, fade);
        this.oval(ctx, sx, ry2, 40 + f * bw * 1.5, 10 + f * 18);
      }
      // Concentric underside hull rings + radial structural seams
      for (let ring = 0; ring < 5; ring++) {
        const sc = 1 - ring * 0.17;
        this.style(ctx, col, p, ring === 0 ? 0.85 : 0.42 + ring * 0.08, ring === 0, fade);
        this.oval(ctx, sx, sy, rx * sc, ry * sc);
      }
      this.style(ctx, col, p, 0.3, false, fade);
      for (let i = 0; i < 16; i++) {
        const a = (i / 16) * Math.PI;
        this.poly(ctx, [[sx + Math.cos(a) * rx * 0.32, sy + Math.sin(a) * ry * 0.32], [sx + Math.cos(a) * rx, sy + Math.sin(a) * ry]]);
      }
      // Rotating perimeter porthole lights
      for (let i = 0; i < 18; i++) {
        const a = hwWrap((i / 18) * Math.PI + this.time * 0.18, Math.PI);
        const lx = sx + Math.cos(a) * rx * 0.88, ly = sy + Math.sin(a) * ry * 0.88;
        const glow = Math.sin(this.time * 5 + i * 1.1) > 0;
        this.style(ctx, col, p, glow ? 0.92 : 0.32, glow, fade);
        this.oval(ctx, lx, ly, glow ? 7 + p * 3 : 5, glow ? 4 + p * 2 : 3, glow);
      }
      // Glowing central reactor bay iris
      this.style(ctx, col, p, 0.92, true, fade);
      this.oval(ctx, sx, sy + ry * 0.58, 72 + p * 12, 26 + p * 6);
      this.oval(ctx, sx, sy + ry * 0.58, 34 + p * 10, 12 + p * 4, true);
    } else if (skyOpt === 7) {
      // 7: Inside the eye of a towering spiraling tornado
      const ex = VW * 0.5 + Math.sin(this.time * 0.55) * 45, ey = 96;
      // Bright calm circular eye opening overhead
      this.style(ctx, col, p, 0.85, true, fade);
      this.oval(ctx, ex, ey, 72 + p * 14, 34 + p * 6);
      this.style(ctx, col, p, 0.45, false, fade);
      this.oval(ctx, ex, ey, 44 + p * 8, 20 + p * 4);
      // Stacked spiraling funnel vortex rings descending outward to frame the sky
      for (let r = 0; r < 11; r++) {
        const u = r / 10;
        const wobX = ex + Math.sin(this.time * 1.4 - r * 0.55) * (18 + u * 55);
        const ry = ey + 24 + u * 430;
        const radX = 95 + Math.pow(u, 1.35) * (VW * 0.58);
        const radY = 38 + u * 125;
        this.style(ctx, col, p, (0.2 + u * 0.42), r < 3, fade);
        this.oval(ctx, wobX, ry, radX, radY);
      }
      // Fast rotating helical wind streaks spiraling around the vortex walls
      for (let s = 0; s < 14; s++) {
        const pts = [];
        const baseA = (s / 14) * Math.PI * 2 + this.time * (1.5 + (s % 3) * 0.35);
        for (let k = 0; k < 14; k++) {
          const u = k / 13, a = baseA + u * 3.1;
          const rx = 85 + Math.pow(u, 1.3) * (VW * 0.54);
          const ry = 34 + u * 115;
          const wobX = ex + Math.sin(this.time * 1.4 - u * 5.5) * (18 + u * 55);
          pts.push([wobX + Math.cos(a) * rx, ey + 24 + u * 430 + Math.sin(a) * ry * 0.55]);
        }
        this.style(ctx, col, p, 0.34 + (s % 2) * 0.16, false, fade);
        this.poly(ctx, pts);
      }
      // Swirling debris bits caught in the updraft
      this.style(ctx, col, p, 0.62, true, fade);
      for (let d = 0; d < 18; d++) {
        const u = hwWrap(hwNoise(d + 620) - this.time * (0.09 + (d % 3) * 0.03), 1);
        const a = this.time * (2.6 + (d % 4) * 0.5) + d * 1.7;
        const rx = 95 + Math.pow(u, 1.3) * (VW * 0.52);
        const dx = ex + Math.cos(a) * rx, dy = ey + 30 + u * 420 + Math.sin(a) * (34 + u * 90) * 0.5;
        const sz = 5 + hwNoise(d + 650) * 9;
        this.poly(ctx, [[dx - sz, dy - 3], [dx + sz, dy + 2], [dx + sz * 0.4, dy + 6]], true);
      }
    } else {
      // 8: Lots of buoyant soap bubbles drifting up across the sky
      const n = Math.max(36, Math.round(VW / 28));
      for (let i = 0; i < n; i++) {
        const sp = 28 + hwNoise(i + 710) * 52;
        const r = 10 + hwNoise(i + 720) * 34 + p * 6;
        const sway = Math.sin(this.time * (0.9 + hwNoise(i + 730)) + i * 1.3) * (18 + r * 0.4);
        const bx = hwWrap(hwNoise(i + 740) * (VW + 120) - off * 0.4 + sway, VW + 120) - 60;
        const by = 560 - hwWrap(hwNoise(i + 750) * 580 + this.time * sp, 580);
        const popCyc = hwWrap(this.time * 0.45 + hwNoise(i + 760) * 7, 1);
        if (popCyc > 0.94) {
          this.style(ctx, col, p, 0.65, true, fade);
          for (let ray = 0; ray < 6; ray++) {
            const a = (ray / 6) * Math.PI * 2 + i;
            this.poly(ctx, [[bx + Math.cos(a) * r * 0.8, by + Math.sin(a) * r * 0.8], [bx + Math.cos(a) * r * 1.25, by + Math.sin(a) * r * 1.25]]);
          }
        } else {
          this.style(ctx, col, p, 0.36 + (i % 3) * 0.14, i % 4 === 0, fade);
          this.oval(ctx, bx, by, r);
          // Crescent specular reflection
          ctx.beginPath(); ctx.arc(bx, by, r * 0.72, -2.4, -1.45); ctx.stroke();
          this.oval(ctx, bx - r * 0.34, by - r * 0.36, Math.max(1.5, r * 0.12), Math.max(1.5, r * 0.12), true);
        }
      }
    }
  }

  drawPrecipitation(ctx, VW, skyOpt, col, fade) {
    const p = this.pulses.sky;
    if (skyOpt === 2) {
      this.style(ctx, col, p, 0.24, false, fade);
      ctx.beginPath();
      for (let i = 0; i < 110; i++) {
        const x = hwWrap(hwNoise(i + 800) * VW - this.time * 90, VW);
        const y = hwWrap(hwNoise(i + 900) * 900 + this.time * 430, 900);
        ctx.moveTo(x, y); ctx.lineTo(x - 6, y + 14);
      }
      ctx.stroke();
    } else if (skyOpt === 5) {
      const n = Math.max(108, Math.round(VW / 12));
      for (let i = 0; i < n; i++) {
        const tier = i % 3;
        const sp = 45 + hwNoise(i + 760) * 55;
        const sw = Math.sin(this.time * (1.1 + hwNoise(i + 780) * 0.9) + i) * (10 + tier * 6);
        const x = hwWrap(hwNoise(i + 800) * VW - this.time * 26 + sw, VW);
        const y = hwWrap(hwNoise(i + 900) * 900 + this.time * sp, 900);
        if (tier === 0) {
          const r = 5 + hwNoise(i + 720) * 3, spin = this.time * (0.5 + hwNoise(i + 740) * 0.7) + i;
          this.style(ctx, col, p, 0.55, false, fade);
          for (let arm = 0; arm < 3; arm++) {
            const a = spin + (arm * Math.PI) / 3, dx = Math.cos(a) * r, dy = Math.sin(a) * r;
            this.poly(ctx, [[x - dx, y - dy], [x + dx, y + dy]]);
          }
          this.oval(ctx, x, y, 1.5);
        } else if (tier === 1) {
          const r = 2.5 + hwNoise(i + 720) * 1.5;
          this.style(ctx, col, p, 0.4, false, fade);
          this.poly(ctx, [[x - r, y], [x + r, y]]);
          this.poly(ctx, [[x, y - r], [x, y + r]]);
        } else {
          this.style(ctx, col, p, 0.28, false, fade);
          this.oval(ctx, x, y, 1.4, 1.4, true);
        }
      }
    } else if (skyOpt === 8) {
      // Foreground drifting bubbles rising over the full scene
      const n = Math.max(18, Math.round(VW / 75));
      for (let i = 0; i < n; i++) {
        const r = 8 + hwNoise(i + 830) * 22 + p * 4;
        const sp = 42 + hwNoise(i + 840) * 58;
        const sway = Math.sin(this.time * 1.3 + i * 2.1) * 22;
        const x = hwWrap(hwNoise(i + 850) * VW - this.time * 14 + sway, VW);
        const y = 920 - hwWrap(hwNoise(i + 860) * 940 + this.time * sp, 940);
        this.style(ctx, col, p, 0.34, false, fade);
        this.oval(ctx, x, y, r);
        ctx.beginPath(); ctx.arc(x, y, r * 0.68, -2.35, -1.5); ctx.stroke();
      }
    }
  }

  drawCloud(ctx, x, y, sc, col, p, fade) {
    ctx.save(); ctx.translate(x, y); ctx.scale(sc, sc);
    this.style(ctx, col, p, 0.24, false, fade);
    this.poly(ctx, [[-70,15],[-52,15],[-45,0],[-27,0],[-20,-13],[0,-13],[8,-26],[28,-26],[38,-13],[55,-13],[64,0],[85,0],[95,15],[113,15]]);
    this.poly(ctx, [[-47,25],[87,25]]);
    ctx.restore();
  }

  sampleBand(bands, u) {
    const pos = Math.max(0, Math.min(1, u)) * 15;
    const b0 = Math.floor(pos), b1 = Math.min(15, b0 + 1), f = pos - b0;
    return bands[b0] * (1 - f) + bands[b1] * f;
  }

  drawVisualizer(ctx, VW, vizOpt, col, bands, waveform, gain, dt, fade) {
    ctx.save();
    ctx.strokeStyle = col; ctx.fillStyle = col;
    ctx.shadowColor = col; ctx.shadowBlur = 4 * fade; ctx.lineWidth = 1.4;
    if (vizOpt === 1) {
      const count = 48, cell = VW / count, gap = Math.min(2, cell * 0.18);
      for (let i = 0; i < count; i++) {
        const h = Math.max(2, this.sampleBand(bands, i / (count - 1)) * 310);
        const left = i * cell, bw = Math.max(1, cell - gap);
        ctx.globalAlpha = 0.2 * fade; ctx.fillRect(left, HW_ROAD_TOP - h, bw, h);
        ctx.globalAlpha = 0.78 * fade; ctx.strokeRect(left, HW_ROAD_TOP - h, bw, h);
        ctx.fillRect(left, HW_ROAD_TOP - h - 3, bw, 2);
      }
    } else if (vizOpt === 2) {
      const m = Math.min(50, VW * 0.05);
      ctx.globalAlpha = 0.16 * fade; this.poly(ctx, [[m, 470], [VW - m, 470]]);
      ctx.globalAlpha = 0.88 * fade; ctx.beginPath();
      const hasWave = waveform && waveform.length > 0;
      const pts = 200;
      for (let i = 0; i < pts; i++) {
        const u = i / (pts - 1);
        let w;
        if (hasWave) {
          const si = Math.min(waveform.length - 1, Math.floor(u * waveform.length));
          w = Math.max(-1.2, Math.min(1.2, waveform[si] * (1.2 + gain * 1.1)));
        } else {
          const b = this.sampleBand(bands, u), b2 = this.sampleBand(bands, (u * 3) % 1);
          w = Math.sin(u * Math.PI * 10 + this.time * 6) * (0.25 + b * 0.75) + Math.sin(u * Math.PI * 24 - this.time * 9) * b2 * 0.35;
        }
        const x = m + u * (VW - m * 2), y = 470 - w * 145;
        if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
      }
      ctx.stroke();
    } else if (vizOpt === 3) {
      // 3D perspective spectral mesh (zero dependencies)
      this.meshAcc += dt;
      const steps = Math.min(this.meshRows, Math.floor(this.meshAcc * 30));
      if (steps > 0) {
        this.meshAcc %= 1 / 30;
        this.meshHist.copyWithin(0, steps * this.meshCols);
        for (let r = this.meshRows - steps; r < this.meshRows; r++)
          for (let c = 0; c < this.meshCols; c++) this.meshHist[r * this.meshCols + c] = this.sampleBand(bands, c / (this.meshCols - 1));
      }
      const rows = this.meshRows, cols = this.meshCols, camX = Math.sin(this.time * 0.25) * 1.4, camY = 13.5, camZ = 24, fov = 900;
      const proj = new Array(rows * cols);
      let minY = 900, maxY = 0;
      for (let r = 0; r < rows; r++) {
        const dz = camZ - (-10 + (r / (rows - 1)) * 20);
        for (let c = 0; c < cols; c++) {
          const wx = ((c / (cols - 1)) - 0.5) * 32 - camX, wy = this.meshHist[r * cols + c] * 6.8 - camY;
          const sx = VW * 0.5 + (wx / dz) * fov * (VW / 1150), sy = 250 - (wy / dz) * fov * 0.72;
          proj[r * cols + c] = [sx, sy];
          if (sy < minY) minY = sy; if (sy > maxY) maxY = sy;
        }
      }
      const grad = ctx.createLinearGradient(0, minY, 0, Math.max(minY + 1, maxY));
      grad.addColorStop(0, 'transparent'); grad.addColorStop(1, col);
      ctx.strokeStyle = grad; ctx.shadowBlur = 0;
      for (let r = 0; r < rows; r++) {
        ctx.globalAlpha = (0.14 + (r / (rows - 1)) * 0.56) * fade;
        ctx.beginPath();
        for (let c = 0; c < cols; c++) { const [x, y] = proj[r * cols + c]; if (c === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y); }
        ctx.stroke();
      }
      ctx.globalAlpha = 0.28 * fade;
      for (let c = 0; c < cols; c += 2) {
        ctx.beginPath();
        for (let r = 0; r < rows; r++) { const [x, y] = proj[r * cols + c]; if (r === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y); }
        ctx.stroke();
      }
    } else if (vizOpt === 4) {
      // 4: Lissajous Vectorscope (real quadrature waveform when audio is active)
      ctx.shadowBlur = 0;
      const cx = VW * 0.5, cy = 385, rad = Math.min(220, VW * 0.28);
      ctx.globalAlpha = 0.15 * fade;
      this.poly(ctx, [[cx - rad, cy], [cx + rad, cy]]);
      this.poly(ctx, [[cx, cy - rad], [cx, cy + rad]]);
      this.oval(ctx, cx, cy, rad);
      let waveEnergy = 0;
      if (waveform) for (let i = 0; i < waveform.length; i += 8) waveEnergy += Math.abs(waveform[i]);
      const useReal = waveform && waveEnergy > 0.25;
      const ratio = 2 + Math.floor((this.phase / 8) % 3);
      const trace = (a, lw) => {
        ctx.globalAlpha = a * fade; ctx.lineWidth = lw; ctx.beginPath();
        if (useReal) {
          const N = waveform.length - 16, sc = rad * Math.min(1.6, 0.9 + gain * 0.6);
          for (let i = 0; i < N; i += 2) {
            const px = cx + Math.max(-rad, Math.min(rad, waveform[i] * sc));
            const py = cy - Math.max(-rad, Math.min(rad, waveform[i + 12] * sc));
            if (i === 0) ctx.moveTo(px, py); else ctx.lineTo(px, py);
          }
        } else {
          for (let i = 0; i <= 180; i++) {
            const u = i / 180, t = u * Math.PI * 2, b = 0.35 + this.sampleBand(bands, u) * 0.65;
            const fm = Math.sin(t * 3 + this.time * 1.4) * 0.6;
            const px = cx + Math.sin(t * 2 + this.time * 0.9 + fm) * rad * 0.9 * b;
            const py = cy - Math.sin(t * ratio + this.phase * 0.6) * rad * 0.9 * b;
            if (i === 0) ctx.moveTo(px, py); else ctx.lineTo(px, py);
          }
        }
        ctx.stroke();
      };
      trace(0.24, 3); ctx.shadowBlur = 4 * fade; trace(0.88, 1.4);
    } else if (vizOpt === 5) {
      // 5: Radial Spectrum Halo
      ctx.shadowBlur = 0;
      const cx = VW * 0.5, cy = 395, baseR = Math.min(115, VW * 0.14), maxExt = Math.min(180, VW * 0.22), spin = this.time * 0.22;
      ctx.globalAlpha = 0.2 * fade; this.oval(ctx, cx, cy, baseR * 0.72);
      const tips = [];
      for (let i = 0; i < 48; i++) {
        const a = spin + (i / 48) * Math.PI * 2, v = this.sampleBand(bands, i / 47), outR = baseR + v * maxExt;
        const ix = cx + Math.cos(a) * baseR, iy = cy + Math.sin(a) * baseR, ox = cx + Math.cos(a) * outR, oy = cy + Math.sin(a) * outR;
        tips.push([ox, oy]);
        ctx.globalAlpha = (0.28 + v * 0.55) * fade;
        this.poly(ctx, [[ix, iy], [ox, oy]]);
      }
      ctx.globalAlpha = 0.85 * fade; this.poly(ctx, tips, true);
    } else if (vizOpt === 6) {
      // 6: 3D Frequency Tunnel
      this.tunAcc += dt;
      const steps = Math.min(this.tunRings, Math.floor(this.tunAcc * 20));
      if (steps > 0) {
        this.tunAcc %= 1 / 20;
        this.tunHist.copyWithin(0, steps * this.tunSegs);
        for (let r = this.tunRings - steps; r < this.tunRings; r++)
          for (let s = 0; s < this.tunSegs; s++) this.tunHist[r * this.tunSegs + s] = this.sampleBand(bands, s / (this.tunSegs - 1));
      }
      ctx.shadowBlur = 0;
      const camX = Math.sin(this.time * 0.45) * 1.4, camY = Math.cos(this.time * 0.35) * 0.9, cx = VW * 0.5, cy = 415, focal = 792;
      const pts = [];
      for (let r = 0; r < this.tunRings; r++) {
        const z = -14 + (r / (this.tunRings - 1)) * 22, ps = focal / (14 - z), twist = r * 0.08 + this.time * 0.18;
        ctx.globalAlpha = (0.16 + (r / (this.tunRings - 1)) * 0.72) * fade;
        const ringPts = [];
        for (let s = 0; s < this.tunSegs; s++) {
          const a = (s / this.tunSegs) * Math.PI * 2 + twist, rad = 5.2 + this.tunHist[r * this.tunSegs + s] * 3.8;
          ringPts.push([cx + (Math.cos(a) * rad - camX) * ps, cy - (Math.sin(a) * rad - camY) * ps]);
        }
        pts.push(ringPts);
        this.poly(ctx, ringPts, true);
      }
      ctx.globalAlpha = 0.25 * fade;
      for (let s = 0; s < this.tunSegs; s += 4) this.poly(ctx, pts.map((rp) => rp[s]));
    } else if (vizOpt === 7) {
      // 7: Phosphor Waterfall Spectrogram
      this.wfAcc += dt;
      const steps = Math.min(this.wfRows, Math.floor(this.wfAcc * 22));
      if (steps > 0) {
        this.wfAcc %= 1 / 22;
        this.wfHist.copyWithin(0, steps * this.wfCols);
        for (let r = this.wfRows - steps; r < this.wfRows; r++)
          for (let c = 0; c < this.wfCols; c++) this.wfHist[r * this.wfCols + c] = this.sampleBand(bands, c / (this.wfCols - 1));
      }
      ctx.shadowBlur = 0;
      const cw = VW / this.wfCols, topY = 140, rh = (HW_ROAD_TOP - topY) / this.wfRows, gap = Math.min(3, cw * 0.2);
      for (let r = 0; r < this.wfRows; r++) {
        const df = ((r + 1) / this.wfRows) * fade, y = topY + r * rh;
        for (let c = 0; c < this.wfCols; c++) {
          const e = this.wfHist[r * this.wfCols + c];
          if (e <= 0.03) continue;
          const x = c * cw + gap * 0.5, w = Math.max(1, cw - gap), h = Math.max(2, e * rh * 0.82);
          ctx.globalAlpha = df * (0.2 + e * 0.7); ctx.fillRect(x, y + (rh - h) * 0.5, w, h);
          ctx.globalAlpha = df * (0.45 + e * 0.5); ctx.strokeRect(x, y + (rh - h) * 0.5, w, h);
        }
      }
    } else {
      // 8: Liquid Mesh — 3D wireframe water surface rippled by falling audio-driven droplets
      this.dropTimer -= dt;
      let maxBand = 0, maxIdx = 0;
      for (let i = 0; i < 16; i++) if (bands[i] > maxBand) { maxBand = bands[i]; maxIdx = i; }
      const spawnRate = maxBand > 0.22 ? 0.14 : 0.42;
      if (this.dropTimer <= 0) {
        this.dropTimer = spawnRate + Math.random() * 0.16;
        const u = maxBand > 0.22 ? (maxIdx + Math.random()) / 16 : Math.random();
        const v = 0.18 + Math.random() * 0.68;
        this.drops.push({ x: (u - 0.5) * 30, z: -9 + v * 18, age: -0.22, amp: 1.4 + maxBand * 4.2 });
        if (this.drops.length > 14) this.drops.shift();
      }
      for (let i = this.drops.length - 1; i >= 0; i--) {
        this.drops[i].age += dt;
        if (this.drops[i].age > 3.2) this.drops.splice(i, 1);
      }

      const rows = 20, cols = 34, camX = Math.sin(this.time * 0.2) * 1.1, camY = 12.5, camZ = 24, fov = 900;
      const proj = new Array(rows * cols);
      let minY = 900, maxY = 0;
      for (let r = 0; r < rows; r++) {
        const wz = -10 + (r / (rows - 1)) * 20;
        const dz = camZ - wz;
        for (let c = 0; c < cols; c++) {
          const wx = ((c / (cols - 1)) - 0.5) * 32;
          let wy = Math.sin(wx * 0.4 + this.time * 1.6) * 0.25 + Math.cos(wz * 0.45 - this.time * 1.3) * 0.2;
          for (let d = 0; d < this.drops.length; d++) {
            const dr = this.drops[d];
            if (dr.age <= 0) continue;
            const dist = Math.hypot(wx - dr.x, wz - dr.z);
            const waveFront = dr.age * 7.8;
            const env = Math.exp(-Math.abs(dist - waveFront) * 0.55) * Math.exp(-dr.age * 0.95);
            wy += Math.sin((dist - waveFront) * 2.4) * dr.amp * env;
          }
          const sx = VW * 0.5 + ((wx - camX) / dz) * fov * (VW / 1150);
          const sy = 250 - ((wy - camY) / dz) * fov * 0.72;
          proj[r * cols + c] = [sx, sy];
          if (sy < minY) minY = sy; if (sy > maxY) maxY = sy;
        }
      }
      const grad = ctx.createLinearGradient(0, minY, 0, Math.max(minY + 1, maxY));
      grad.addColorStop(0, 'transparent'); grad.addColorStop(1, col);
      ctx.strokeStyle = grad; ctx.shadowBlur = 0;
      for (let r = 0; r < rows; r++) {
        ctx.globalAlpha = (0.16 + (r / (rows - 1)) * 0.58) * fade;
        ctx.beginPath();
        for (let c = 0; c < cols; c++) { const [x, y] = proj[r * cols + c]; if (c === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y); }
        ctx.stroke();
      }
      ctx.globalAlpha = 0.28 * fade;
      for (let c = 0; c < cols; c += 2) {
        ctx.beginPath();
        for (let r = 0; r < rows; r++) { const [x, y] = proj[r * cols + c]; if (r === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y); }
        ctx.stroke();
      }
      // Render falling water droplets & splash crowns hitting the liquid mesh
      ctx.strokeStyle = col; ctx.fillStyle = col;
      for (const dr of this.drops) {
        const dz = camZ - dr.z;
        const sx = VW * 0.5 + ((dr.x - camX) / dz) * fov * (VW / 1150);
        const surfY = 250 - ((0 - camY) / dz) * fov * 0.72;
        if (dr.age < 0) {
          const dropY = surfY + dr.age * 780;
          ctx.globalAlpha = 0.85 * fade;
          this.poly(ctx, [[sx, dropY - 18], [sx, dropY]]);
          this.oval(ctx, sx, dropY, 2.5, 4, true);
        } else if (dr.age < 0.35) {
          const k = dr.age / 0.35, cr = (8 + k * 28) * (16 / dz);
          ctx.globalAlpha = (1 - k) * 0.85 * fade;
          this.oval(ctx, sx, surfY, cr, cr * 0.35);
          for (let sp = -2; sp <= 2; sp++) {
            this.poly(ctx, [[sx + sp * cr * 0.35, surfY], [sx + sp * cr * 0.52, surfY - (1 - k) * 16]]);
          }
        }
      }
    }
    ctx.restore();
  }

  drawLandscape(ctx, VW, landOpt, col, fade) {
    const p = this.pulses.land;
    if (landOpt === 1) {
      // 4 diversified mountain silhouettes: twin-peak saddle, flat-top mesa, observatory peak, craggy ridge
      for (let d = 0; d < 2; d++) {
        const sp = d === 0 ? 400 : 310, off = this.distance * (d === 0 ? 0.19 : 0.33), start = Math.floor(off / sp) - 2;
        for (let idx = start; idx < start + Math.ceil(VW / sp) + 4; idx++) {
          const x = idx * sp - off, top = (d === 0 ? 320 : 425) + hwNoise(idx + d * 30) * 90, base = HW_ROAD_TOP;
          const kind = hwWrap(idx + d, 4), lt = [x - sp * 0.28, base], rt = [x + sp * 1.32, base];
          let ridge;
          if (kind === 0) {
            // Twin-peak saddle
            ridge = [lt, [x + sp * 0.28, top + 18], [x + sp * 0.52, top + 68], [x + sp * 0.82, top], rt];
          } else if (kind === 1) {
            // Flat-top desert mesa
            ridge = [lt, [x + sp * 0.16, top + 34], [x + sp * 0.88, top + 34], rt];
          } else if (kind === 2) {
            // Tall summit + shoulder (+ observatory dome on distant layer)
            ridge = [lt, [x + sp * 0.34, top + 72], [x + sp * 0.56, top], [x + sp * 0.94, top + 85], rt];
          } else {
            // Craggy jagged sine-arch ridge
            ridge = [lt];
            for (let s = 1; s <= 7; s++) {
              const u = s / 8;
              const arch = Math.sin(u * Math.PI);
              const jag = (s % 2 === 0 ? -1 : 1) * 18 * arch;
              ridge.push([lt[0] + (rt[0] - lt[0]) * u, base - (base - top) * arch + jag]);
            }
            ridge.push(rt);
          }
          ctx.fillStyle = d === 0 ? '#0c131a' : '#0a1419'; ctx.globalAlpha = fade;
          this.poly(ctx, ridge, true, true);
          this.style(ctx, col, p, d === 0 ? 0.28 : 0.58, false, fade);
          this.poly(ctx, ridge);
          // Internal strata / spines / contours
          if (kind === 1) {
            for (let row = 1; row <= 5; row++) {
              const r = row / 6, ry = top + 34 + (base - (top + 34)) * r;
              this.poly(ctx, [[lt[0] + (x + sp * 0.16 - lt[0]) * (1 - r), ry], [rt[0] + (x + sp * 0.88 - rt[0]) * (1 - r), ry]]);
            }
          } else {
            const pk = ridge[Math.floor(ridge.length / 2)];
            this.poly(ctx, [pk, [pk[0] - sp * 0.08, pk[1] + (base - pk[1]) * 0.4], [pk[0] + sp * 0.08, pk[1] + (base - pk[1]) * 0.72], [pk[0], base]]);
            if (kind === 0) this.poly(ctx, [ridge[1], [ridge[1][0] - 12, base]]);
            for (let row = 1; row <= 4; row++) {
              const r = row / 5;
              this.poly(ctx, ridge.map(([rx, ry]) => [rx, ry + (base - ry) * r]));
            }
            if (kind === 2 && d === 0) {
              const ox = ridge[2][0], oy = ridge[2][1];
              this.style(ctx, col, p, 0.52, false, fade);
              ctx.beginPath(); ctx.arc(ox, oy, 16, Math.PI, 0); ctx.stroke();
              this.poly(ctx, [[ox - 18, oy], [ox + 18, oy]]);
              this.poly(ctx, [[ox + 6, oy - 12], [ox + 22, oy - 24]]);
            }
          }
        }
      }
    } else if (landOpt === 2) {
      // 5 diversified city building styles: Art Deco spire, slanted X-truss, twin skybridge, saucer needle, gabled water-tower
      for (let d = 0; d < 2; d++) {
        const sp = 84, off = this.distance * (0.18 + d * 0.18), start = Math.floor(off / sp) - 1;
        for (let idx = start; idx < start + Math.ceil(VW / sp) + 3; idx++) {
          const x = idx * sp - off, h = 85 + hwNoise(idx + d * 140) * 245, y = HW_ROAD_TOP - h;
          const kind = hwWrap(idx + d * 2, 5);
          ctx.globalAlpha = fade; ctx.fillStyle = '#0a1118';
          if (kind === 0) {
            // Art Deco stepped spire + blinking beacon
            const out = [[x,HW_ROAD_TOP],[x,y+36],[x+12,y+36],[x+12,y+16],[x+24,y+16],[x+24,y],[x+52,y],[x+52,y+16],[x+64,y+16],[x+64,y+36],[x+76,y+36],[x+76,HW_ROAD_TOP]];
            this.poly(ctx, out, true, true);
            this.style(ctx, col, p, d ? 0.62 : 0.25, false, fade);
            this.poly(ctx, out);
            this.poly(ctx, [[x+38,y],[x+38,y-36]]);
            if (Math.sin(this.time * 4 + idx) > 0) this.oval(ctx, x + 38, y - 38, 3, 3, true);
            for (let r = 3; r < h / 16; r++) for (let c = 0; c < 4; c++) if (hwNoise(idx * 80 + r * 4 + c) > 0.35) ctx.strokeRect(x + 12 + c * 14, y + r * 16, 5, 7);
          } else if (kind === 1) {
            // Slanted modernist tower with diagonal X-bracing & horizontal strip windows
            const out = [[x,HW_ROAD_TOP],[x,y+24],[x+72,y],[x+72,HW_ROAD_TOP]];
            this.poly(ctx, out, true, true);
            this.style(ctx, col, p, d ? 0.6 : 0.24, false, fade);
            this.poly(ctx, out);
            for (let by = y + 32; by < HW_ROAD_TOP - 28; by += 42) {
              this.poly(ctx, [[x, by], [x + 72, by + 42]]);
              this.poly(ctx, [[x + 72, by], [x, by + 42]]);
              this.poly(ctx, [[x + 6, by + 18], [x + 66, by + 18]]);
            }
          } else if (kind === 2) {
            // Twin towers linked by a skybridge + antenna
            const l = [[x,HW_ROAD_TOP],[x,y+10],[x+28,y+10],[x+28,HW_ROAD_TOP]];
            const r = [[x+44,HW_ROAD_TOP],[x+44,y],[x+72,y],[x+72,HW_ROAD_TOP]];
            const by = y + Math.min(h * 0.45, 90);
            this.poly(ctx, l, true, true); this.poly(ctx, r, true, true);
            ctx.fillRect(x + 28, by, 16, 14);
            this.style(ctx, col, p, d ? 0.6 : 0.24, false, fade);
            this.poly(ctx, l); this.poly(ctx, r);
            ctx.strokeRect(x + 28, by, 16, 14);
            this.poly(ctx, [[x + 58, y], [x + 58, y - 26]]);
            for (let rw = 2; rw < h / 18; rw++) {
              ctx.strokeRect(x + 6, y + rw * 18, 5, 7); ctx.strokeRect(x + 17, y + rw * 18, 5, 7);
              ctx.strokeRect(x + 50, y + rw * 18, 5, 7); ctx.strokeRect(x + 61, y + rw * 18, 5, 7);
            }
          } else if (kind === 3) {
            // Futuristic observation saucer needle tower
            const cx = x + 38, sh = Math.max(110, h);
            const sy = HW_ROAD_TOP - sh;
            const shaft = [[cx-12,HW_ROAD_TOP],[cx-6,sy+26],[cx+6,sy+26],[cx+12,HW_ROAD_TOP]];
            this.poly(ctx, shaft, true, true);
            this.oval(ctx, cx, sy + 20, 34, 12, true);
            this.style(ctx, col, p, d ? 0.64 : 0.26, false, fade);
            this.poly(ctx, shaft);
            this.oval(ctx, cx, sy + 20, 34, 12);
            this.oval(ctx, cx, sy + 14, 22, 7);
            this.poly(ctx, [[cx, sy + 7], [cx, sy - 38]]);
          } else {
            // Gabled roof building + rooftop water tower
            const out = [[x,HW_ROAD_TOP],[x,y+18],[x+36,y],[x+72,y+18],[x+72,HW_ROAD_TOP]];
            this.poly(ctx, out, true, true);
            this.style(ctx, col, p, d ? 0.58 : 0.24, false, fade);
            this.poly(ctx, out);
            // Rooftop water tank on stilts
            this.poly(ctx, [[x+14,y+11],[x+14,y-4],[x+26,y-4],[x+26,y+5]]);
            ctx.strokeRect(x + 11, y - 20, 18, 16);
            this.poly(ctx, [[x+9,y-20],[x+20,y-28],[x+31,y-20]]);
            for (let r = 2; r < h / 16; r++) for (let c = 0; c < 4; c++) if (hwNoise(idx * 60 + r * 4 + c) > 0.36) ctx.strokeRect(x + 9 + c * 14, y + 10 + r * 16, 5, 7);
          }
        }
      }
    } else if (landOpt === 3) {
      // Beach & Ocean: sailboats, sea stacks + lighthouse, 4 curling wave bands, shore foam
      const sp = 480, off = this.distance * 0.22, start = Math.floor(off / sp) - 1;
      for (let idx = start; idx < start + Math.ceil(VW / sp) + 3; idx++) {
        const x = idx * sp - off + hwNoise(idx + 12) * 90;
        if (hwWrap(idx, 2) === 0) {
          const by = 498 + Math.sin(this.time * 1.4 + idx) * 4;
          ctx.save(); ctx.translate(x, by); ctx.rotate(Math.sin(this.time * 1.4 + idx) * 0.06);
          this.style(ctx, col, p, 0.48, false, fade);
          this.poly(ctx, [[-18,0],[20,0],[13,8],[-12,8]], true);
          this.poly(ctx, [[0,0],[0,-46],[20,-6],[0,-6]]);
          this.poly(ctx, [[-2,-40],[-14,-8],[-2,-8]]);
          ctx.restore();
        } else {
          const arch = [[x-62,HW_ROAD_TOP],[x-52,540],[x-28,492],[x+6,480],[x+38,504],[x+56,558],[x+68,HW_ROAD_TOP]];
          ctx.globalAlpha = fade; ctx.fillStyle = '#0a1419'; this.poly(ctx, arch, true, true);
          this.style(ctx, col, p, 0.55, false, fade); this.poly(ctx, arch);
          if (hwWrap(idx, 4) === 3) {
            this.poly(ctx, [[x-10,482],[x-6,440],[x+8,440],[x+12,484]]);
            this.oval(ctx, x + 1, 434, 6);
            this.style(ctx, col, p, 0.24, false, fade);
            this.poly(ctx, [[x+1,434],[x+115,410],[x+115,456]], true);
          }
        }
      }
      const waveBands = [
        { baseY: 506, wl: 280, amp: 14, sp: 0.24, dr: 26, a: 0.42, c: 1, curl: false },
        { baseY: 544, wl: 245, amp: 24, sp: 0.34, dr: 38, a: 0.5,  c: 2, curl: false },
        { baseY: 586, wl: 215, amp: 34, sp: 0.44, dr: 52, a: 0.65, c: 2, curl: true },
        { baseY: 632, wl: 185, amp: 40, sp: 0.56, dr: 66, a: 0.85, c: 3, curl: true },
      ];
      waveBands.forEach((b, bi) => {
        const pts = [], samples = [], sc = this.distance * b.sp + this.time * b.dr;
        for (let x = -20; x <= VW + 30; x += 12) {
          const ph = ((x + sc) / b.wl) * Math.PI * 2 + bi * 1.4;
          const crest = Math.pow((1 + Math.sin(ph + 0.42 * Math.sin(ph))) * 0.5, 1.75);
          const sw = 0.7 + 0.3 * Math.sin(x / 320 - this.time * 0.55 + bi * 1.7);
          const y = b.baseY - crest * sw * (b.amp + p * (8 + bi * 4));
          pts.push([x, y]); samples.push({ x, y, crest });
        }
        ctx.globalAlpha = fade; ctx.fillStyle = '#0a1419';
        this.poly(ctx, [...pts, [VW + 30, HW_ROAD_TOP], [-20, HW_ROAD_TOP]], true, true);
        this.style(ctx, col, p, b.a, false, fade); this.poly(ctx, pts);
        for (let ct = 1; ct <= b.c; ct++) {
          this.style(ctx, col, p, b.a * (0.52 - ct * 0.1), false, fade);
          this.poly(ctx, samples.map((s) => [s.x + ct * 4, s.y + ct * 11 + (1 - s.crest) * ct * 4]));
        }
        if (b.curl) {
          this.style(ctx, col, p, Math.min(1, b.a + 0.12), false, fade);
          for (let i = 2; i < samples.length - 2; i++) {
            const c = samples[i];
            if (c.crest > 0.78 && c.y <= samples[i - 1].y && c.y < samples[i + 1].y) {
              this.poly(ctx, [[c.x, c.y], [c.x + 11, c.y - 4], [c.x + 19, c.y + 3], [c.x + 14, c.y + 10]]);
            }
          }
        }
      });
      const shore = [], foam = [], sw = Math.sin(this.time * 1.6) * 4;
      for (let x = -20; x <= VW + 30; x += 14) {
        const sy = 668 + Math.sin((x + this.distance * 0.55) / 230) * 11 + Math.cos((x + this.distance * 0.55) / 95) * 5;
        shore.push([x, sy]); foam.push([x, sy - 6 + sw * 0.5 + Math.sin(x / 35 + this.time * 2) * 2]);
      }
      ctx.globalAlpha = fade; ctx.fillStyle = '#0a1419';
      this.poly(ctx, [...shore, [VW + 30, HW_ROAD_TOP], [-20, HW_ROAD_TOP]], true, true);
      this.style(ctx, col, p, 0.35, false, fade); this.poly(ctx, foam);
      this.style(ctx, col, p, 0.68, false, fade); this.poly(ctx, shore);
    } else if (landOpt === 4) {
      // Psychedelic terrain + hypnotic arches, ziggurats & spiral mesas
      const sp = 420, off = this.distance * 0.25, start = Math.floor(off / sp) - 1;
      for (let idx = start; idx < start + Math.ceil(VW / sp) + 3; idx++) {
        const x = idx * sp - off + 120, kind = hwWrap(idx, 3), sw = Math.sin(this.time * 0.8 + idx) * 8;
        if (kind === 0) {
          const hw = 92, pkY = 290 - p * 24, arch = [];
          for (let s = 0; s <= 16; s++) { const u = (s / 16) * 2 - 1; arch.push([x + u * hw, pkY + u * u * (HW_ROAD_TOP - pkY)]); }
          ctx.globalAlpha = fade; ctx.fillStyle = '#0a1419'; this.poly(ctx, [[x-hw,HW_ROAD_TOP], ...arch, [x+hw,HW_ROAD_TOP]], true, true);
          for (let r = 0; r < 4; r++) {
            const sh = 1 - r * 0.18;
            this.style(ctx, col, p, 0.55 - r * 0.08, false, fade);
            this.poly(ctx, arch.map(([px, py]) => [x + (px - x) * sh, HW_ROAD_TOP - (HW_ROAD_TOP - py) * sh]));
          }
          const cy = pkY + 92, star = [];
          for (let v = 0; v < 16; v++) { const a = this.time * 0.7 + idx + (v / 16) * Math.PI * 2, r = v % 2 === 0 ? 30 + p * 10 : 12; star.push([x + Math.cos(a) * r, cy + Math.sin(a) * r]); }
          this.style(ctx, col, p, 0.75, true, fade); this.poly(ctx, star, true); this.oval(ctx, x, cy, 8 + p * 4);
        } else if (kind === 1) {
          const ls = [], rs = [];
          for (let t = 0; t < 5; t++) {
            const yb = HW_ROAD_TOP - t * 56, yt = yb - 56, h = 95 * (1 - t * 0.16), sh = Math.sin(this.time * 1.1 + t * 0.8 + idx) * (6 + t * 2);
            ls.push([x - h + sh, yb], [x - h + sh, yt]); rs.unshift([x + h + sh, yt], [x + h + sh, yb]);
          }
          ctx.globalAlpha = fade; ctx.fillStyle = '#0a1419'; this.poly(ctx, [...ls, ...rs], true, true);
          this.style(ctx, col, p, 0.58, false, fade); this.poly(ctx, [...ls, ...rs]);
          const ay = HW_ROAD_TOP - 328 - p * 16, dw = 24 + Math.cos(this.time * 1.4 + idx) * 10;
          this.style(ctx, col, p, 0.72, true, fade);
          this.poly(ctx, [[x+sw,ay-28],[x+sw+dw,ay],[x+sw,ay+28],[x+sw-dw,ay]], true);
        } else {
          const cy = 345 - p * 18, mesa = [[x-42,HW_ROAD_TOP],[x-26+sw*0.3,410],[x-92,cy+25],[x-55,cy-22],[x,cy-34],[x+55,cy-22],[x+92,cy+25],[x+26+sw*0.3,410],[x+42,HW_ROAD_TOP]];
          ctx.globalAlpha = fade; ctx.fillStyle = '#0a1419'; this.poly(ctx, mesa, true, true);
          this.style(ctx, col, p, 0.56, false, fade); this.poly(ctx, mesa);
          const spPts = [];
          for (let s = 0; s < 30; s++) { const th = s * 0.42 - this.time * 1.3, r = s * 1.5; spPts.push([x + Math.cos(th) * r, cy + 6 + Math.sin(th) * r * 0.62]); }
          this.style(ctx, col, p, 0.68, true, fade); this.poly(ctx, spPts);
        }
      }
      for (let row = 0; row < 16; row++) {
        const pts = [], depth = row / 15;
        for (let x = -10; x < VW + 20; x += 14) {
          const el = Math.sin((x + this.distance * 0.4) / 110 + row * 0.13 + this.phase * 0.09) * 52 + Math.cos((x + this.distance * 0.4) / 210 + row * 0.19) * 34;
          pts.push([x, 470 + depth * (HW_ROAD_TOP - 470) + el * (1 - depth) + p * Math.sin(x / 50) * 12 * (1 - depth)]);
        }
        this.style(ctx, col, p, 0.25 + row / 48, false, fade); this.poly(ctx, pts);
      }
    } else if (landOpt === 5) {
      // 5: Dense multi-layered billowing cloud sea across the horizon
      for (let d = 0; d < 3; d++) {
        const sp = 210 - d * 28, off = this.distance * (0.14 + d * 0.11), start = Math.floor(off / sp) - 2;
        const baseY = 470 + d * 78;
        const puffs = [];
        for (let idx = start; idx < start + Math.ceil(VW / sp) + 4; idx++) {
          const cx = idx * sp - off, r = 68 + hwNoise(idx + d * 40) * 58 + p * (10 + d * 4);
          const cy = baseY - hwNoise(idx + d * 70) * 58 + Math.sin(this.time * 0.7 + idx) * 6;
          puffs.push([cx, cy, r]);
        }
        ctx.globalAlpha = fade; ctx.fillStyle = d === 0 ? '#0c131a' : (d === 1 ? '#0a1218' : '#081016');
        ctx.beginPath(); ctx.moveTo(-100, HW_ROAD_TOP);
        for (const [cx, cy, r] of puffs) { ctx.moveTo(cx + r, cy); ctx.arc(cx, cy, r, 0, Math.PI * 2); }
        ctx.fill();
        ctx.fillRect(-40, baseY + 12, VW + 80, HW_ROAD_TOP - (baseY + 12));
        this.style(ctx, col, p, 0.26 + d * 0.2, false, fade);
        for (const [cx, cy, r] of puffs) {
          ctx.beginPath(); ctx.arc(cx, cy, r, Math.PI * 1.05, Math.PI * 1.95); ctx.stroke();
          this.style(ctx, col, p, (0.26 + d * 0.2) * 0.45, false, fade);
          ctx.beginPath(); ctx.arc(cx, cy + 12, r * 0.72, Math.PI * 1.12, Math.PI * 1.88); ctx.stroke();
          this.style(ctx, col, p, 0.26 + d * 0.2, false, fade);
        }
      }
    } else if (landOpt === 6) {
      // 6: Huge silhouetted robots of different sizes very slowly walking across the horizon
      for (let d = 0; d < 2; d++) {
        const sp = d === 0 ? 440 : 340, off = this.distance * (d === 0 ? 0.14 : 0.24), start = Math.floor(off / sp) - 1;
        for (let idx = start; idx < start + Math.ceil(VW / sp) + 3; idx++) {
          const x = idx * sp - off + hwNoise(idx + d * 41) * 90;
          const sc = (d === 0 ? 0.65 : 0.92) + hwNoise(idx + d * 88) * 0.55;
          const kind = hwWrap(idx + d, 3);
          const stride = Math.sin(this.time * (0.42 + (idx % 3) * 0.08) + idx * 1.9);
          ctx.save(); ctx.translate(x, HW_ROAD_TOP); ctx.scale(sc, sc);
          const fillCol = d === 0 ? '#0c131a' : '#081016';
          const alpha = d === 0 ? 0.34 : 0.68;
          // Slow heavy lumbering legs
          for (const side of [-1, 1]) {
            const s = stride * side, hipX = side * 28, footX = hipX + s * 46, kneeX = hipX + s * 22 + 8;
            const leg = [[hipX - 15, -145], [kneeX - 14, -74], [footX - 22, 0], [footX + 26, 0], [kneeX + 16, -74], [hipX + 15, -145]];
            ctx.globalAlpha = fade; ctx.fillStyle = fillCol; this.poly(ctx, leg, true, true);
            this.style(ctx, col, p, side === -1 ? alpha * 0.65 : alpha, false, fade);
            this.poly(ctx, leg, true);
          }
          // Towering torso & shoulder armor
          const torso = kind === 1
            ? [[-62,-145],[-78,-265],[-38,-288],[38,-288],[78,-265],[62,-145]]
            : [[-54,-145],[-72,-250],[-92,-250],[-84,-295],[84,-295],[92,-250],[72,-250],[54,-145]];
          ctx.globalAlpha = fade; ctx.fillStyle = fillCol; this.poly(ctx, torso, true, true);
          this.style(ctx, col, p, alpha, false, fade); this.poly(ctx, torso, true);
          // Slow swinging massive arms
          const armSw = -stride * 24;
          this.poly(ctx, [[-76,-265],[-96+armSw,-195],[-86+armSw,-125],[-62+armSw,-125],[-66+armSw,-195],[-60,-255]], true);
          this.poly(ctx, [[76,-265],[96-armSw,-195],[86-armSw,-125],[62-armSw,-125],[66-armSw,-195],[60,-255]], true);
          // Head & glowing eye visor
          if (kind === 1) {
            ctx.globalAlpha = fade; ctx.fillStyle = fillCol; this.oval(ctx, 0, -310, 38, 32, true);
            this.style(ctx, col, p, alpha, false, fade); this.oval(ctx, 0, -310, 38, 32);
          } else {
            ctx.globalAlpha = fade; ctx.fillStyle = fillCol; ctx.fillRect(-30, -342, 60, 48);
            this.style(ctx, col, p, alpha, false, fade); ctx.strokeRect(-30, -342, 60, 48);
            this.poly(ctx, [[-16,-342],[-16,-372]]); this.poly(ctx, [[18,-342],[24,-366]]);
          }
          if (kind === 2) {
            ctx.strokeRect(-72, -330, 22, 34); ctx.strokeRect(50, -330, 22, 34);
          }
          // Glowing horizontal eye slit
          this.style(ctx, col, p, Math.min(1, alpha + 0.25), true, fade);
          this.poly(ctx, [[-18, -316], [18, -316]]);
          ctx.restore();
        }
      }
    } else if (landOpt === 7) {
      // 7: Very large simple faces rising over the horizon slowly changing expressions
      const sp = 420, off = this.distance * 0.18, start = Math.floor(off / sp) - 1;
      for (let idx = start; idx < start + Math.ceil(VW / sp) + 3; idx++) {
        const x = idx * sp - off + hwNoise(idx + 52) * 80;
        const r = 135 + hwNoise(idx + 72) * 65 + p * 12;
        const cy = HW_ROAD_TOP - r * 0.58;
        ctx.globalAlpha = fade; ctx.fillStyle = '#091118';
        this.oval(ctx, x, cy, r * 0.94, r, true);
        this.style(ctx, col, p, 0.56, false, fade);
        this.oval(ctx, x, cy, r * 0.94, r);
        // Smooth expression phase slowly cycling across 4 moods: smile, surprised O, cheeky wink, sleepy
        const expr = hwWrap(this.time * 0.18 + idx * 0.95, 4);
        const blink = hwWrap(this.time * 0.28 + idx * 1.7, 1) > 0.94;
        const ex = r * 0.34, ey = cy - r * 0.16;
        // Eyes + expressive brows
        for (const side of [-1, 1]) {
          const px = x + side * ex;
          const isWink = expr >= 2 && expr < 3 && side === 1;
          const isSleepy = expr >= 3;
          const isSurp = expr >= 1 && expr < 2;
          const browLift = isSurp ? -14 : (isSleepy ? 4 : -4);
          this.poly(ctx, [[px - 22, ey - 28 + browLift], [px, ey - 34 + browLift], [px + 22, ey - 26 + browLift]]);
          if (blink || isWink || isSleepy) {
            this.poly(ctx, [[px - 20, ey], [px, ey + (isWink ? -7 : 7)], [px + 20, ey]]);
          } else {
            this.oval(ctx, px, ey, isSurp ? 17 : 13, isSurp ? 20 : 14);
            this.oval(ctx, px + Math.sin(this.time * 0.4 + idx) * 4, ey, 4, 4, true);
          }
        }
        // Simple nose line
        this.poly(ctx, [[x, cy - r * 0.04], [x - 8, cy + r * 0.14], [x + 6, cy + r * 0.14]]);
        // Slowly morphing mouth
        const my = cy + r * 0.34;
        if (expr >= 1 && expr < 2) {
          const open = 16 + Math.sin((expr - 1) * Math.PI) * 18;
          this.oval(ctx, x, my + 4, 22, open);
        } else if (expr >= 3) {
          this.poly(ctx, [[x - 28, my + 6], [x, my + 10], [x + 28, my + 6]]);
        } else {
          const curve = expr < 1 ? 26 + Math.sin(expr * Math.PI) * 14 : 22;
          ctx.beginPath(); ctx.moveTo(x - 42, my); ctx.quadraticCurveTo(x, my + curve, x + 42, my); ctx.stroke();
        }
      }
    } else {
      // 8: Large organic blobs repeatedly splitting and merging into each other
      const sp = 420, off = this.distance * 0.2, start = Math.floor(off / sp) - 1;
      for (let idx = start; idx < start + Math.ceil(VW / sp) + 3; idx++) {
        const cx = idx * sp - off + 140;
        const cy = 490 - hwNoise(idx + 91) * 90 + Math.sin(this.time * 0.6 + idx) * 24;
        const R = 74 + hwNoise(idx + 97) * 38 + p * 14;
        // Cycle 0..1: 0 = merged single blob -> 0.5 = split into two blobs -> 1 = merged back
        const split = (1 - Math.cos(this.time * 0.85 + idx * 1.4)) * 0.5;
        const sep = split * R * 1.45;
        const ang = Math.sin(this.time * 0.35 + idx) * 0.35;
        const dx = Math.cos(ang) * sep, dy = Math.sin(ang) * sep;
        const drawOrganicBlob = (bx, by, br, phaseOff) => {
          const pts = [];
          for (let v = 0; v < 36; v++) {
            const th = (v / 36) * Math.PI * 2;
            const wob = 1 + Math.sin(th * 3 + this.time * 1.5 + phaseOff) * 0.08 + Math.cos(th * 2 - this.time * 1.1 + idx) * 0.06;
            pts.push([bx + Math.cos(th) * br * wob, by + Math.sin(th) * br * wob]);
          }
          ctx.globalAlpha = fade; ctx.fillStyle = '#091219'; this.poly(ctx, pts, true, true);
          this.style(ctx, col, p, 0.64, true, fade); this.poly(ctx, pts, true);
          this.style(ctx, col, p, 0.28, false, fade);
          this.poly(ctx, pts.map(([px, py]) => [bx + (px - bx) * 0.65, by + (py - by) * 0.65]), true);
        };
        if (split < 0.62) {
          // Connected metaball / dumbbell silhouette pinching as split increases
          const pts = [];
          const pinch = Math.max(0.18, 1 - split * 1.25);
          for (let v = 0; v < 48; v++) {
            const th = (v / 48) * Math.PI * 2;
            const c = Math.cos(th), s = Math.sin(th);
            const lx = c * (R + sep * 0.85);
            const waist = 1 - (1 - pinch) * Math.pow(s, 2);
            const ly = s * R * waist * (1 + Math.sin(th * 3 + this.time * 1.4 + idx) * 0.06);
            pts.push([cx + lx * Math.cos(ang) - ly * Math.sin(ang), cy + lx * Math.sin(ang) + ly * Math.cos(ang)]);
          }
          ctx.globalAlpha = fade; ctx.fillStyle = '#091219'; this.poly(ctx, pts, true, true);
          this.style(ctx, col, p, 0.64, true, fade); this.poly(ctx, pts, true);
          this.style(ctx, col, p, 0.28, false, fade);
          this.poly(ctx, pts.map(([px, py]) => [cx + (px - cx) * 0.66, cy + (py - cy) * 0.66]), true);
        } else {
          const rSub = R * (0.76 - (split - 0.62) * 0.12);
          drawOrganicBlob(cx - dx * 0.85, cy - dy * 0.85, rSub, idx);
          drawOrganicBlob(cx + dx * 0.85, cy + dy * 0.85, rSub, idx + 3.1);
          if (split < 0.78) {
            // Elastic liquid filament snapping between the two blobs
            this.style(ctx, col, p, (0.78 - split) * 3.2, true, fade);
            this.poly(ctx, [[cx - dx * 0.35, cy - dy * 0.35], [cx + dx * 0.35, cy + dy * 0.35]]);
          }
        }
      }
    }
  }

  drawRoad(ctx, VW, cols) {
    ctx.globalAlpha = 1; ctx.fillStyle = '#0a1116';
    ctx.fillRect(0, HW_ROAD_TOP, VW, 900 - HW_ROAD_TOP);
    this.style(ctx, cols.land, this.pulses.land, 0.48);
    this.poly(ctx, [[0, HW_ROAD_TOP], [VW, HW_ROAD_TOP]]);
    this.style(ctx, cols.land, this.pulses.land, 0.2);
    const off = hwWrap(this.distance * 0.85, 125);
    for (let x = -800; x < VW + 1000; x += 125) this.poly(ctx, [[x - off, HW_ROAD_TOP], [x - off - 240, 900]]);
    for (let i = 1; i <= 10; i++) {
      const y = HW_ROAD_TOP + Math.pow(i / 10, 1.8) * (900 - HW_ROAD_TOP);
      this.poly(ctx, [[0, y], [VW, y]]);
    }
    this.style(ctx, cols.main, this.pulses.main, 0.28);
    for (let x = -200; x < VW + 200; x += 270) {
      const pos = x - hwWrap(this.distance * 1.5, 270);
      this.poly(ctx, [[pos, 824], [pos + 120, 824]]);
    }
    this.style(ctx, cols.bg, this.pulses.bg, 0.45);
    this.poly(ctx, [[0, 716], [VW, 716]]);
  }

  drawBackground(ctx, VW, bgOpt, col, fade) {
    const p = this.pulses.bg;
    // 2x denser spacing matching updated fmviz
    const sp = bgOpt === 1 ? 160 : (bgOpt === 5 ? 104 : (bgOpt === 7 ? 110 : (bgOpt === 8 || bgOpt === 9 ? 220 : 120)));
    const off = bgOpt === 8 ? this.distance * 1.15 : this.distance * 0.8;
    const start = Math.floor(off / sp) - 1;
    for (let idx = start; idx < start + Math.ceil(VW / sp) + 4; idx++) {
      const x = idx * sp - off + hwNoise(idx + 30) * (sp * 0.28);
      const sc = 0.62 + hwNoise(idx + 60) * 0.48;
      ctx.save(); ctx.translate(x, HW_ROAD_TOP); ctx.scale(sc, sc);
      this.style(ctx, col, p, 0.72, true, fade);
      if (bgOpt === 1) this.drawTree(ctx, idx, col, p, fade);
      else if (bgOpt === 2) this.drawCrowd(ctx, idx, col, p, fade);
      else if (bgOpt === 3) this.drawAnimal(ctx, idx, true);
      else if (bgOpt === 4) this.drawShape(ctx, idx, col, p, fade);
      else if (bgOpt === 5) this.drawChoir(ctx, idx, col, p, fade);
      else if (bgOpt === 6) this.drawBirdFlock(ctx, idx, col, p, fade);
      else if (bgOpt === 7) this.drawBunnies(ctx, idx, col, p, fade);
      else if (bgOpt === 8) this.drawTraffic(ctx, idx, col, p, fade);
      else this.drawBallToss(ctx, idx, col, p, fade);
      ctx.restore();
    }
  }

  drawBirdFlock(ctx, idx, col, p, fade) {
    const baseY = -115 - hwNoise(idx + 201) * 155;
    for (let b = 0; b < 6; b++) {
      const colOff = (b - 2.5) * 26, vOff = Math.abs(b - 2.5) * 12;
      const bx = colOff + Math.sin(this.time * 1.5 + idx + b) * 10;
      const by = baseY + vOff + Math.sin(this.time * 2.4 + b * 0.9 + idx) * 14 - p * 12;
      const fl = Math.sin(this.time * 8.5 + b * 1.3 + idx) * 10;
      this.style(ctx, col, p, 0.5 + (b % 2) * 0.25, b === 2, fade);
      this.poly(ctx, [[bx - 16, by - fl], [bx - 6, by - 3], [bx, by + 2], [bx + 6, by - 3], [bx + 16, by - fl]]);
    }
  }

  drawBunnies(ctx, idx, col, p, fade) {
    for (let b = 0; b < 2; b++) {
      const bx = (b === 0 ? -24 : 28) + (hwNoise(idx * 3 + b) - 0.5) * 18;
      const sc = b === 0 ? 0.95 : 0.72;
      const hopPhase = hwWrap(this.phase * 1.15 + idx * 0.37 + b * 0.5, 1);
      const hopY = hopPhase < 0.55 ? Math.sin((hopPhase / 0.55) * Math.PI) * (34 + p * 22) : 0;
      const earWig = Math.sin(this.time * 5 + idx + b) * 4;
      ctx.save(); ctx.translate(bx, -hopY); ctx.scale(sc, sc);
      ctx.globalAlpha = fade; ctx.fillStyle = '#080f14';
      this.oval(ctx, 0, -16, 18, 13, true);
      this.style(ctx, col, p, 0.78, true, fade);
      this.oval(ctx, 0, -16, 18, 13);
      this.oval(ctx, 16, -26, 9, 8);
      // Long bunny ears
      this.oval(ctx, 13 + earWig * 0.4, -44, 3.5, 13);
      this.oval(ctx, 19 + earWig * 0.6, -42, 3.5, 12);
      // Fluffy cotton tail & hind foot
      this.oval(ctx, -19, -15, 5, 5);
      this.poly(ctx, [[-8, -5], [-16, 0], [4, 0]]);
      this.oval(ctx, 20, -27, 1.5, 1.5, true);
      ctx.restore();
    }
  }

  drawTraffic(ctx, idx, col, p, fade) {
    const kind = hwWrap(idx, 5);
    const dir = (idx % 3 === 0) ? -1 : 1;
    const bounce = Math.sin(this.time * 12 + idx) * 1.5 - p * 4;
    ctx.save(); ctx.translate(0, bounce); ctx.scale(dir, 1);
    ctx.globalAlpha = fade; ctx.fillStyle = '#080f14';
    if (kind === 0) {
      // Boxy delivery truck
      const body = [[-68,-12],[-68,-74],[18,-74],[18,-56],[52,-56],[66,-34],[66,-12]];
      this.poly(ctx, body, true, true);
      this.style(ctx, col, p, 0.78, true, fade);
      this.poly(ctx, body, true);
      this.poly(ctx, [[18,-74],[18,-12]]);
      this.poly(ctx, [[24,-52],[46,-52],[56,-34],[24,-34]], true);
      for (const wx of [-44, 42]) { this.oval(ctx, wx, -12, 13); this.oval(ctx, wx, -12, 5); }
    } else if (kind === 1) {
      // Compact hatchback
      const body = [[-46,-10],[-42,-36],[-22,-54],[14,-54],[30,-34],[48,-28],[48,-10]];
      this.poly(ctx, body, true, true);
      this.style(ctx, col, p, 0.78, true, fade);
      this.poly(ctx, body, true);
      this.poly(ctx, [[-20,-50],[12,-50],[24,-34],[-32,-34]], true);
      for (const wx of [-28, 28]) { this.oval(ctx, wx, -10, 11); this.oval(ctx, wx, -10, 4); }
    } else if (kind === 2) {
      // Pickup truck
      const body = [[-62,-12],[-62,-36],[-8,-36],[-4,-62],[28,-62],[40,-38],[64,-34],[64,-12]];
      this.poly(ctx, body, true, true);
      this.style(ctx, col, p, 0.78, true, fade);
      this.poly(ctx, body, true);
      this.poly(ctx, [[2,-56],[24,-56],[34,-38],[2,-38]], true);
      for (const wx of [-40, 40]) { this.oval(ctx, wx, -12, 12); this.oval(ctx, wx, -12, 5); }
    } else if (kind === 3) {
      // Commuter scooter / bicycle with rider
      this.style(ctx, col, p, 0.78, true, fade);
      for (const wx of [-24, 24]) { this.oval(ctx, wx, -13, 13); this.oval(ctx, wx, -13, 4); }
      this.poly(ctx, [[-24,-13],[0,-36],[24,-13],[14,-52],[26,-52]]);
      this.poly(ctx, [[-4,-36],[-2,-62],[14,-52]]);
      this.oval(ctx, -2, -72, 8);
    } else {
      // Classic sedan
      const body = [[-56,-10],[-54,-32],[-28,-36],[-16,-54],[18,-54],[32,-36],[58,-30],[58,-10]];
      this.poly(ctx, body, true, true);
      this.style(ctx, col, p, 0.78, true, fade);
      this.poly(ctx, body, true);
      this.poly(ctx, [[-14,-50],[16,-50],[26,-36],[-24,-36]], true);
      for (const wx of [-34, 34]) { this.oval(ctx, wx, -10, 11); this.oval(ctx, wx, -10, 4); }
    }
    // Headlight beam
    this.style(ctx, col, p, 0.25, false, fade);
    this.poly(ctx, [[56, -24], [104, -34], [104, -12], [56, -18]], true);
    ctx.restore();
  }

  drawBallToss(ctx, idx, col, p, fade) {
    // Two facing figures tossing a glowing ball back and forth along a parabolic arc
    const span = 62;
    const cyc = hwWrap(this.phase * 0.5 + idx * 0.37, 2);
    const goingRight = cyc < 1;
    const u = goingRight ? cyc : (2 - cyc);
    const throwL = goingRight ? Math.sin(Math.min(1, u * 3) * Math.PI) : 0;
    const throwR = !goingRight ? Math.sin(Math.min(1, (1 - u) * 3) * Math.PI) : 0;
    const drawPlayer = (px, dir, armLift) => {
      this.style(ctx, col, p, 0.76, true, fade);
      this.oval(ctx, px, -92, 9, 10);
      this.poly(ctx, [[px, -82], [px, -40]]);
      this.poly(ctx, [[px, -40], [px - 10, 0]]);
      this.poly(ctx, [[px, -40], [px + 10, 0]]);
      // Throwing / catching arms reaching inward
      this.poly(ctx, [[px, -74], [px + dir * 22, -68 - armLift * 28]]);
      this.poly(ctx, [[px, -72], [px - dir * 14, -56 + armLift * 10]]);
    };
    drawPlayer(-span, 1, throwL);
    drawPlayer(span, -1, throwR);
    // Glowing tossed ball + subtle dotted arc trail
    const bx = -span + 18 + u * (span * 2 - 36);
    const peak = 115 + p * 38;
    const by = -80 - Math.sin(u * Math.PI) * peak;
    this.style(ctx, col, p, 0.28, false, fade);
    for (let t = 1; t <= 3; t++) {
      const tu = Math.max(0, Math.min(1, u + (goingRight ? -t * 0.06 : t * 0.06)));
      this.oval(ctx, -span + 18 + tu * (span * 2 - 36), -80 - Math.sin(tu * Math.PI) * peak, 3, 3, true);
    }
    this.style(ctx, col, p, 0.95, true, fade);
    this.oval(ctx, bx, by, 8 + p * 3, 8 + p * 3, true);
  }

  drawChoir(ctx, idx, col, p, fade) {
    this.drawSinger(ctx, -20 + (hwNoise(idx + 11) - 0.5) * 16, -15 - hwNoise(idx + 12) * 14, 22 + hwNoise(idx + 13) * 8, 24 + hwNoise(idx + 14) * 10, 0.48, idx * 2, col, p, fade);
    this.drawSinger(ctx, 14 + (hwNoise(idx + 31) - 0.5) * 16, 0, 24 + hwNoise(idx + 33) * 9, 26 + hwNoise(idx + 34) * 10, 0.82, idx * 2 + 1, col, p, fade);
  }

  drawSinger(ctx, x, y, rx, ry, alpha, seed, col, p, fade) {
    const sway = Math.sin(this.phase * Math.PI + seed) * 4;
    const belt = Math.min(1, Math.abs(Math.sin(this.phase * Math.PI + seed * 1.7)) * 0.65 + p * 0.75);
    const bw = rx / Math.sqrt(1 + belt * 0.08), bh = ry * (1 + belt * 0.08), cx = x + sway, cy = y - bh;
    ctx.globalAlpha = fade; ctx.fillStyle = '#080f14'; this.oval(ctx, cx, cy, bw, bh, true);
    this.style(ctx, col, p, alpha, true, fade); this.oval(ctx, cx, cy, bw, bh);
    const st = hwWrap(seed, 5);
    if (st === 1) { this.oval(ctx, cx - bw, cy - 2, 4, 6); this.oval(ctx, cx + bw, cy - 2, 4, 6); }
    else if (st === 2) { this.poly(ctx, [[cx-12,cy-bh+2],[cx+12,cy-bh+2]]); this.oval(ctx, cx, cy - bh - 3, 8, 5); }
    else if (st === 3) { this.oval(ctx, cx - bw * 0.55, cy - bh * 0.88, 5); this.oval(ctx, cx + bw * 0.55, cy - bh * 0.88, 5); }
    else if (st === 4) { this.oval(ctx, cx - 5, cy - bh * 0.24, 5, 4); this.oval(ctx, cx + 8, cy - bh * 0.24, 5, 4); }
    else { this.poly(ctx, [[cx-2,cy-bh],[cx+2,cy-bh-7],[cx+7,cy-bh-4]]); }
    const fx = cx + 2, ey = cy - bh * 0.24;
    for (const eo of [-6, 7]) {
      if (belt > 0.58) this.poly(ctx, [[fx+eo-3,ey+1],[fx+eo,ey-2],[fx+eo+3,ey+1]]);
      else this.oval(ctx, fx + eo, ey, 1.5, 1.8, true);
    }
    this.oval(ctx, fx + 1, cy + bh * 0.16, 3 + belt * 3, 4 + belt * 5.2);
    const aw = Math.sin(this.phase * Math.PI * 2 + seed) * 5;
    this.poly(ctx, [[cx - bw * 0.88, cy + 2], [cx - bw - 7, cy - 6 - aw]]);
    this.poly(ctx, [[cx + bw * 0.88, cy + 2], [cx + bw + 7, cy - 6 + aw]]);
    if (alpha > 0.6 && hwWrap(seed, 2) === 1) {
      const age = hwWrap(this.time * 0.55 + seed * 0.29, 1);
      const nx = cx + 6 + Math.sin(age * 6 + seed) * 6, ny = cy - bh - 12 - age * 40;
      this.style(ctx, col, p, Math.sin(age * Math.PI) * alpha * 0.85, false, fade);
      this.oval(ctx, nx, ny, 3, 2, true);
      this.poly(ctx, [[nx + 2.5, ny], [nx + 2.5, ny - 12], [nx + 8, ny - 9]]);
    }
  }

  drawTree(ctx, idx, col, p, fade) {
    // 6 diversified tree species: leaning palm (L/R), tiered evergreen, oak, weeping willow, saguaro cactus, tall cypress
    const sway = Math.sin(this.time * 0.8 + idx) * 7 + p * 12, k = hwWrap(idx, 6);
    if (k === 0) {
      const lean = idx % 2 === 0 ? 1 : -1;
      this.poly(ctx, [[-10,0],[-5*lean,-60],[6*lean+sway/2,-120],[19*lean+sway,-190],[27*lean+sway,-190],[17*lean+sway/2,-119],[7*lean,-60],[3,0]], true);
      for (let y = 20; y < 180; y += 16) this.poly(ctx, [[(-6+y/8)*lean,-y],[(3+y/8)*lean,-y-2]]);
      const tx = 23 * lean + sway;
      this.oval(ctx, tx - 5, -184, 4); this.oval(ctx, tx + 4, -183, 4);
      for (const side of [-1, 1]) for (let b = 0; b < 4; b++) {
        const top = -190 + b * 6;
        this.poly(ctx, [[tx,-190],[tx+side*(40+b*14),top-28+b*13],[tx+side*(78+b*12),top-11+b*22],[tx+side*(90+b*12),top+16+b*25]]);
      }
      this.poly(ctx, [[tx,-190],[tx+9*lean,-225],[tx+26*lean,-240]]);
    } else if (k === 1) {
      this.poly(ctx, [[-6,0],[-6,-62],[6,-62],[6,0]]);
      for (let t = 0; t < 5; t++) { const y = -68 - t * 26, br = 62 - t * 10; this.poly(ctx, [[-br+sway,y],[sway,y-60],[br+sway,y],[0,y+10]], true); }
    } else if (k === 2) {
      this.poly(ctx, [[-8,0],[-6,-79],[-25+sway,-115],[-19+sway,-124],[5,-95],[25+sway,-137],[30+sway,-131],[6,-77],[8,0]]);
      for (let l = 0; l < 10; l++) this.oval(ctx, Math.cos(l * 2.4) * 48 + sway, -155 + Math.sin(l * 2.4) * 34, 24, 19);
    } else if (k === 3) {
      // Weeping willow with 9 drooping vines
      this.poly(ctx, [[-9,0],[-7,-92],[-28+sway*0.5,-138],[-18+sway*0.5,-144],[0,-116],[22+sway*0.5,-142],[30+sway*0.5,-134],[7,-90],[9,0]]);
      this.oval(ctx, sway * 0.6, -158, 56, 28);
      this.style(ctx, col, p, 0.5, false, fade);
      for (let v = -4; v <= 4; v++) {
        const vx = v * 13 + sway * 0.7, vs = Math.sin(this.time * 1.4 + v + idx) * 6;
        this.poly(ctx, [[vx, -148 + Math.abs(v) * 4], [vx + vs * 0.5, -96], [vx + vs, -42 - (v % 2) * 14]]);
      }
    } else if (k === 4) {
      // Saguaro cactus with vertical ribs & blossoms
      this.poly(ctx, [[-11,0],[-11,-156],[-6,-166],[6,-166],[11,-156],[11,0]]);
      this.poly(ctx, [[-11,-78],[-34,-78],[-39,-85],[-39,-128],[-31,-134],[-24,-128],[-24,-92],[-11,-92]]);
      this.poly(ctx, [[11,-96],[34,-96],[39,-103],[39,-142],[31,-148],[24,-142],[24,-110],[11,-110]]);
      this.style(ctx, col, p, 0.35, false, fade);
      this.poly(ctx, [[0,-162],[0,-8]]); this.poly(ctx, [[-5,-158],[-5,-10]]); this.poly(ctx, [[5,-158],[5,-10]]);
      this.style(ctx, col, p, 0.78, true, fade);
      this.oval(ctx, 0, -170, 5); this.oval(ctx, -31, -138, 4); this.oval(ctx, 31, -152, 4);
    } else {
      // Tall pointed cypress
      this.poly(ctx, [[-5,0],[-4,-34],[4,-34],[5,0]]);
      this.poly(ctx, [[-18,-30],[-24,-85],[-17,-155],[sway,-232],[17,-155],[24,-85],[18,-30]], true);
      this.style(ctx, col, p, 0.32, false, fade);
      this.poly(ctx, [[0,-34],[sway*0.7,-218]]);
    }
    if (k === 0 || k === 2 || k === 3) {
      this.style(ctx, col, p, 0.45, false, fade);
      for (let l = 0; l < 3; l++) {
        const fall = hwWrap(this.time * 24 + idx * 50 + l * 58, 220);
        const lx = 20 + sway + Math.sin(fall / 20 + l) * 35, ly = -200 + fall;
        if (ly < 0) this.poly(ctx, [[lx,ly],[lx+4,ly-3],[lx+7,ly+2],[lx,ly]], true);
      }
    }
  }

  drawHuman(ctx, x, y, sc, mode, bp, col, p, fade) {
    ctx.save(); ctx.translate(x, y); ctx.scale(sc, sc);
    const g = Math.sin(bp * Math.PI * 2);
    this.oval(ctx, g * 3, -104, 10, 12);
    if (mode === 2) this.poly(ctx, [[-15,-115],[-12,-124],[10,-124],[16,-113]]);
    if (mode === 3) { this.poly(ctx, [[-12,-106],[-10,-120],[10,-120],[12,-106]]); this.oval(ctx, -12, -104, 4, 6); this.oval(ctx, 12, -104, 4, 6); }
    this.poly(ctx, [[-6+g*3,-91],[-15,-72],[-9+g*5,-44],[8+g*5,-44],[16,-72],[7+g*3,-91]], true);
    this.poly(ctx, [[-8+g*5,-44],[-18,-20],[-23-g*8,-3],[-34-g*8,0],[-18-g*8,0],[0,-34],[17+g*8,-6],[17+g*8,0],[34+g*8,0]]);
    if (mode === 1) {
      this.poly(ctx, [[-13,-78],[-30,-58],[-40,-84],[-16,-96]]); this.poly(ctx, [[15,-78],[30,-51],[38,-50]]);
      this.poly(ctx, [[-17,-99],[-26,-99]]);
      this.style(ctx, col, p, 0.35, false, fade);
      this.poly(ctx, [[-26,-105],[-32+Math.sin(this.time)*3,-122],[-27,-139]]);
      this.oval(ctx, -28 + Math.sin(this.time * 1.6) * 4, -148, 5 + p * 3, 3);
    } else if (mode === 2) {
      this.poly(ctx, [[-14,-78],[-32,-55],[-41,-72]]); this.poly(ctx, [[14,-78],[30,-61],[43,-79]]);
      this.poly(ctx, [[-55,-80],[50,-80],[55,-73],[-48,-73]]);
    } else if (mode === 3) {
      // Boombox on shoulder with pulsing speaker rings
      this.poly(ctx, [[-14,-78],[-28,-62],[-18,-92]]); this.poly(ctx, [[14,-78],[28,-92],[20,-108]]);
      ctx.strokeRect(10, -122, 42, 22);
      const spR = 5.5 + p * 2.5;
      this.oval(ctx, 21, -111, spR); this.oval(ctx, 41, -111, spR);
      this.poly(ctx, [[22,-122],[22,-128],[40,-128],[40,-122]]);
    } else if (mode === 4) {
      // Street saxophonist + floating eighth note
      this.poly(ctx, [[-14,-78],[-4,-64],[14,-74]]); this.poly(ctx, [[14,-78],[26,-70],[18,-86]]);
      this.poly(ctx, [[8,-98],[24,-88],[20,-64],[32,-62],[36,-72]]);
      const age = hwWrap(this.time * 0.7 + bp, 1), nx = 38 + Math.sin(age * 6) * 5, ny = -82 - age * 42;
      this.style(ctx, col, p, Math.sin(age * Math.PI) * 0.78, true, fade);
      this.oval(ctx, nx, ny, 3.5, 2.5, true);
      this.poly(ctx, [[nx + 3, ny], [nx + 3, ny - 14], [nx + 10, ny - 11]]);
    } else {
      this.poly(ctx, [[-14,-78],[-30-g*8,-66],[-46,-93+g*14]]); this.poly(ctx, [[14,-78],[31+g*8,-95],[45,-69-g*12]]);
    }
    ctx.restore();
  }

  drawCrowd(ctx, idx, col, p, fade) {
    // 6 diversified street life characters: dancer duo, smoker, worker+cone, boombox listener, saxophonist, pet
    const kind = hwWrap(idx, 6);
    if (kind === 5) { this.drawAnimal(ctx, idx, false); return; }
    this.drawHuman(ctx, 0, 0, 0.8, kind, this.phase + idx * 0.3, col, p, fade);
    this.style(ctx, col, p, 0.65, true, fade);
    if (kind === 0) this.drawHuman(ctx, 56, 0, 0.68, 0, this.phase + 0.5, col, p, fade);
    if (kind === 2) { this.poly(ctx, [[48,0],[68,-34],[88,0]], true); this.poly(ctx, [[58,-16],[78,-16]]); this.poly(ctx, [[62,-24],[74,-24]]); }
  }

  drawAnimal(ctx, idx, wild) {
    // 5 diversified wild species: antlered stag, striped cat, humped bison, crane/heron, grizzly bear
    const kind = hwWrap(idx, wild ? 5 : 3), wag = Math.sin(this.phase * Math.PI + idx) * 7;
    if (wild && kind === 3) {
      // Long-legged crane / heron
      const step = Math.sin(this.time * 2.2 + idx) * 8;
      this.oval(ctx, 0, -64, 24, 13);
      this.poly(ctx, [[-6,-52],[-8+step,-24],[-14+step,0]]);
      this.poly(ctx, [[6,-52],[8-step,-24],[14-step,0]]);
      this.poly(ctx, [[18,-70],[26,-106],[34,-116],[52,-112],[34,-108]]);
      this.poly(ctx, [[-22,-66],[-40,-58],[-32,-52]]);
      this.oval(ctx, 35, -114, 1.5, 1.5, true);
      return;
    }
    if (wild && kind === 4) {
      // Striding grizzly bear
      const st = Math.sin(this.time * 2 + idx) * 6;
      this.poly(ctx, [[-56,-34],[-42,-62],[-10,-68],[22,-64],[44,-54],[54,-42],[44,-32],[28,-24],[-40,-24]], true);
      for (const x of [-40, -24, 16, 30]) this.poly(ctx, [[x,-26],[x+st*(x>0?1:-1),-12],[x-6,0],[x+6,0]]);
      this.oval(ctx, 34, -62, 5); this.oval(ctx, 44, -48, 1.5, 1.5, true);
      return;
    }
    this.poly(ctx, [[-52,-40],[-35,-53],[16,-49],[32,-72],[44,-68],[56,-47],[36,-43],[20,-27],[-34,-28]], true);
    for (const x of [-36, -20, 10, 24]) this.poly(ctx, [[x,-30],[x+Math.sin(this.time*2+x)*5,-13],[x-5,0],[x+3,0]]);
    this.poly(ctx, [[-47,-40],[-65,-55+wag],[-78,-48+wag]]);
    this.oval(ctx, 43, -60, 1.5, 1.5, true);
    if (wild && kind === 0) for (const s of [0, 10]) this.poly(ctx, [[36+s,-70],[26+s,-94],[15+s,-101],[22+s,-102],[20+s,-113]]);
    else if (kind === 1) {
      this.poly(ctx, [[29,-69],[28,-83],[40,-72],[45,-84],[49,-67]]);
      for (const y of [-55, -49]) this.poly(ctx, [[46,y],[66,y-3]]);
      for (const sx of [-24, -10, 4]) this.poly(ctx, [[sx, -50], [sx - 4, -34]]);
    } else if (wild) { this.poly(ctx, [[-35,-52],[-29,-66],[-5,-70],[7,-53]]); this.oval(ctx, -23, -58, 28, 22); }
    else this.poly(ctx, [[30,-69],[23,-60],[30,-49]]);
  }

  drawShape(ctx, idx, col, p, fade) {
    // 5 diversified geometric forms: morphing circle<->square, starburst, hexagram, 3-ring atom, 3D octahedron
    const kind = hwWrap(idx, 5), size = 34 + hwNoise(idx + 80) * 30, cy = -82, angle = this.time * 0.4 + idx;
    if (kind === 0) {
      const morph = (Math.sin(this.phase * 0.35 + idx) + 1) / 2, pts = [];
      for (let v = 0; v < 48; v++) {
        const th = (v / 48) * Math.PI * 2, sq = size / Math.max(Math.abs(Math.cos(th)), Math.abs(Math.sin(th)));
        const rad = (size * (1 - morph) + sq * morph) * (1 + Math.sin(th * (3 + hwWrap(idx, 5))) * p * 0.12);
        pts.push([Math.cos(th + angle) * rad, cy + Math.sin(th + angle) * rad]);
      }
      this.poly(ctx, pts, true);
      this.style(ctx, col, p, 0.25, false, fade);
      this.poly(ctx, pts.map(([x, y]) => [x * 0.58, (y - cy) * 0.58 + cy]), true);
    } else if (kind === 1) {
      // Pulsing starburst
      const pts = [], spikes = 12;
      for (let v = 0; v < spikes * 2; v++) {
        const a = (v / (spikes * 2)) * Math.PI * 2 + angle, r = (v % 2 === 0 ? size * (1.1 + p * 0.3) : size * 0.45);
        pts.push([Math.cos(a) * r, cy + Math.sin(a) * r]);
      }
      this.poly(ctx, pts, true);
      this.oval(ctx, 0, cy, size * 0.24);
    } else if (kind === 2) {
      // Hexagram (dual inverted triangles + inner hexagon)
      for (const dir of [0, Math.PI]) {
        const tri = [];
        for (let v = 0; v < 3; v++) {
          const a = angle + dir + (v / 3) * Math.PI * 2;
          tri.push([Math.cos(a) * size, cy + Math.sin(a) * size]);
        }
        this.poly(ctx, tri, true);
      }
      this.oval(ctx, 0, cy, size * 0.35 + p * 6);
    } else if (kind === 3) {
      // 3-ring atomic orbital with orbiting electrons
      this.oval(ctx, 0, cy, 8 + p * 4, 8 + p * 4, true);
      for (let r = 0; r < 3; r++) {
        const tilt = (r * Math.PI) / 3 + angle * 0.4;
        ctx.save(); ctx.translate(0, cy); ctx.rotate(tilt);
        this.oval(ctx, 0, 0, size, size * 0.36);
        const ea = this.time * 2.1 + r * 2.1 + idx;
        this.oval(ctx, Math.cos(ea) * size, Math.sin(ea) * size * 0.36, 4, 4, true);
        ctx.restore();
      }
    } else {
      // Rotating 3D wireframe octahedron
      const r = size * (0.95 + p * 0.16), cs = Math.cos(angle), sn = Math.sin(angle);
      const eq = [[r*cs, cy+r*sn*0.35], [-r*sn, cy+r*cs*0.35], [-r*cs, cy-r*sn*0.35], [r*sn, cy-r*cs*0.35]];
      const top = [0, cy - r], bot = [0, cy + r];
      this.poly(ctx, eq, true);
      for (const pt of eq) { this.poly(ctx, [top, pt]); this.poly(ctx, [bot, pt]); }
    }
  }

  actionEnv() {
    const t = this.actionT;
    if (t <= 0 || t >= 1) return 0;
    if (t < 0.2) { const u = t / 0.2; return u * u * (3 - 2 * u); }
    if (t < 0.78) return 1;
    const u = (1 - t) / 0.22;
    return u * u * (3 - 2 * u);
  }

  drawCharacter(ctx, VW, mainOpt, col, fade) {
    const p = this.pulses.main, bounce = Math.sin(this.phase * Math.PI * 2) * 1.5 - p * 18;
    const size = Math.min(1.15, Math.max(0.56, VW / 1150)) * (1 + p * 0.05);
    const act = this.actionEnv();
    ctx.save();
    // Positioned left-of-center (0.42W) matching updated fmviz framing
    ctx.translate(VW * (VW < 700 ? 0.5 : 0.42), 760 + bounce);
    ctx.scale(size, size);
    this.style(ctx, col, p, 0.95, true, fade);
    if (mainOpt === 1) this.drawCar(ctx, col, p, fade, act);
    else if (mainOpt === 2) { ctx.scale(1.5, 1.5); this.drawGroover(ctx, col, p, fade, act); }
    else if (mainOpt === 3) this.drawHorse(ctx, col, p, fade, act);
    else if (mainOpt === 4) this.drawBike(ctx, col, p, fade, act);
    else if (mainOpt === 5) this.drawDirtBike(ctx, col, p, fade, act);
    else if (mainOpt === 6) this.drawPennyFarthing(ctx, col, p, fade, act);
    else if (mainOpt === 7) this.drawCloudRider(ctx, col, p, fade, act);
    else if (mainOpt === 8) this.drawCapybara(ctx, col, p, fade, act);
    else this.drawRobot(ctx, col, p, fade, act);
    ctx.restore();
  }

  drawGroover(ctx, col, p, fade, act) {
    const stride = Math.sin(this.phase * Math.PI);
    ctx.save();
    if (act > 0) {
      // Special action: joyful mid-air spin jump with raised arms & sparkles
      const jumpY = -Math.sin(this.actionT * Math.PI) * 58;
      ctx.translate(0, jumpY);
      ctx.scale(Math.cos(this.actionT * Math.PI * 2), 1);
    }
    for (const side of [-1, 1]) {
      const sw = stride * side, lf = Math.max(0, Math.cos(this.phase * Math.PI) * side);
      const fx = sw * 30, fy = -2 - lf * 13, kx = fx * 0.5 + lf * 10, ky = -29 - lf * 5;
      this.style(ctx, col, p, side === -1 ? 0.42 : 0.95, true, fade);
      this.poly(ctx, [[-4,-58],[kx-4,ky],[fx-5,fy-6],[fx-4,fy],[fx+14,fy],[fx+13,fy-4],[fx+2,fy-7],[kx+4,ky],[5,-58]]);
    }
    this.style(ctx, col, p, 0.45, true, fade);
    this.poly(ctx, act > 0 ? [[4,-98],[24,-128],[38,-146]] : [[4,-98],[14+stride*16,-79],[23+stride*25,-69]]);
    this.style(ctx, col, p, 0.95, true, fade);
    this.poly(ctx, [[-5,-103],[9,-105],[16,-86],[9,-59],[-7,-57],[-12,-84]], true);
    this.poly(ctx, [[-8,-65],[10,-66]]);
    this.poly(ctx, [[0,-136],[12,-137],[19,-131],[20,-123],[27,-119],[20,-116],[20,-110],[10,-108],[7,-101],[-4,-104],[-9,-118],[-8,-129]], true);
    this.oval(ctx, -2, -121, 5, 7); this.oval(ctx, 17, -126, 1.5, 1.5, true);
    this.poly(ctx, act > 0 ? [[-4,-96],[-24,-126],[-36,-144]] : [[-4,-96],[-14-stride*15,-80],[-8-stride*27,-63],[-2-stride*27,-66],[-7-stride*15,-82],[2,-94]]);
    ctx.restore();
    if (act > 0) {
      this.style(ctx, col, p, act * 0.8, true, fade);
      this.oval(ctx, 0, 5, 34 + act * 22, 7);
    }
    this.style(ctx, col, p, 0.22, false, fade); this.poly(ctx, [[-38,7],[40,7]]);
  }

  drawCar(ctx, col, p, fade, act) {
    ctx.save();
    if (act > 0) {
      // Special action: nitro boost squat + roaring tailpipe flames
      ctx.translate(-140, -19); ctx.rotate(-act * 0.14); ctx.translate(140, 19);
      const fl = 90 + act * 110 + Math.sin(this.time * 45) * 28;
      this.style(ctx, col, p, 0.95, true, fade);
      this.poly(ctx, [[-208, -28], [-208 - fl, -22], [-208 - fl * 0.6, -16], [-208 - fl * 0.85, -10], [-208, -14]], true);
      this.style(ctx, col, p, 0.45, true, fade);
      this.poly(ctx, [[-208, -24], [-208 - fl * 0.55, -20], [-208, -16]], true, true);
    }
    const body = [[-206,-43],[-192,-75],[-137,-85],[-84,-129],[25,-135],[100,-85],[173,-76],[211,-52],[206,-22],[162,-17],[138,-26],[-141,-24],[-175,-16],[-207,-22]];
    ctx.fillStyle = '#0a1215'; ctx.globalAlpha = fade; this.poly(ctx, body, true, true);
    this.style(ctx, col, p, 0.95, true, fade); this.poly(ctx, body, true);
    this.poly(ctx, [[-123,-86],[-75,-123],[19,-128],[77,-87]], true);
    this.poly(ctx, [[-13,-125],[-9,-86]]);
    this.poly(ctx, [[82,-85],[72,-33],[-105,-33],[-117,-83]]);
    this.poly(ctx, [[-206,-53],[202,-53]]);
    this.poly(ctx, [[-195,-68],[-128,-68],[-117,-79],[100,-79],[187,-66]]);
    this.poly(ctx, [[-196,-31],[-157,-31],[-140,-39],[132,-39],[150,-30],[205,-30]]);
    for (const x of [-140, 139]) {
      ctx.fillStyle = '#080e13'; ctx.globalAlpha = fade; this.oval(ctx, x, -19, 33, 33, true);
      this.style(ctx, col, p, 0.92, true, fade); this.oval(ctx, x, -19, 33); this.oval(ctx, x, -19, 25); this.oval(ctx, x, -19, 6);
      for (let s = 0; s < 8; s++) { const a = (s / 8) * Math.PI * 2 + this.distance / 24; this.poly(ctx, [[x + Math.cos(a) * 8, -19 + Math.sin(a) * 8], [x + Math.cos(a) * 22, -19 + Math.sin(a) * 22]]); }
    }
    this.style(ctx, col, p, 0.24 + p * 0.12 + act * 0.28, false, fade);
    this.poly(ctx, [[213,-56],[298+p*35+act*90,-71],[294+p*35+act*90,-24],[212,-44]], true);
    for (let i = 0; i < (act > 0 ? 7 : 4); i++) { const lx = -230 - hwWrap(this.time * (act > 0 ? 280 : 120) + i * 51, 220); this.poly(ctx, [[lx, -10 - i * 8], [lx + 28 + act * 30, -10 - i * 8]]); }
    ctx.restore();
  }

  drawBike(ctx, col, p, fade, act) {
    ctx.save();
    if (act > 0) {
      // Special action: speed wheelie + exhaust flame burst
      ctx.translate(-88, -10); ctx.rotate(-act * 0.38); ctx.translate(88, 10);
      const fl = 44 + Math.sin(this.time * 40) * 18;
      this.style(ctx, col, p, 0.9, true, fade);
      this.poly(ctx, [[-118, -16], [-118 - fl, -12], [-118, -6]], true);
    }
    for (const x of [-88, 93]) {
      ctx.fillStyle = '#080e13'; ctx.globalAlpha = fade; this.oval(ctx, x, -10, 43, 43, true);
      this.style(ctx, col, p, 0.95, true, fade); this.oval(ctx, x, -10, 43); this.oval(ctx, x, -10, 34); this.oval(ctx, x, -10, 5);
      for (let s = 0; s < 12; s++) { const a = (s / 12) * Math.PI * 2 + this.distance / 32; this.poly(ctx, [[x, -10], [x + Math.cos(a) * 32, -10 + Math.sin(a) * 32]]); }
    }
    this.poly(ctx, [[-88,-10],[-46,-71],[32,-69],[-9,-12],[-88,-10],[24,-14],[32,-69],[93,-10]]);
    this.poly(ctx, [[93,-10],[58,-111],[47,-139],[34,-139]]);
    this.poly(ctx, [[-58,-72],[-62,-85],[-14,-85],[6,-77],[41,-80],[45,-101],[20,-113],[-2,-111],[-14,-86]], true);
    this.poly(ctx, [[52,-104],[82,-106],[89,-89],[61,-86]], true);
    this.poly(ctx, [[73,-113],[67,-157],[49,-162],[50,-126]]);
    this.poly(ctx, [[-24,-116],[-49,-85],[-12,-48],[-31,-7],[-13,-7]]);
    this.poly(ctx, [[-22,-167],[-37,-143],[-24,-115],[-1,-117],[6,-147],[-7,-165]], true);
    this.oval(ctx, -8, -182, 17); this.poly(ctx, [[-22,-185],[9,-184],[9,-174],[-6,-174]]);
    this.poly(ctx, [[2,-151],[25,-129],[45,-138]]);
    ctx.restore();
  }

  drawDirtBike(ctx, col, p, fade, act) {
    const rearX = -86, frontX = 94, wheelY = -10;
    const wheelie = act * (0.48 + p * 0.1 + Math.sin(this.time * 9) * 0.03);
    this.style(ctx, col, p, wheelie > 0 ? 0.45 : 0.2 + p * 0.1, false, fade);
    for (let i = 0; i < (wheelie > 0 ? 6 : 3); i++) {
      const rx = rearX - 42 - hwWrap(this.time * 155 + i * 37, 120);
      const ry = 27 - (i % 3) * 6 - (wheelie > 0 ? i * 3 : 0);
      this.poly(ctx, [[rx, ry], [rx + 18, ry - (wheelie > 0 ? 6 : 1)]]);
    }
    ctx.save();
    if (wheelie) { ctx.translate(rearX, wheelY); ctx.rotate(-wheelie); ctx.translate(-rearX, -wheelY); }
    for (const x of [rearX, frontX]) {
      ctx.fillStyle = '#080e13'; ctx.globalAlpha = fade; this.oval(ctx, x, wheelY, 41, 41, true);
      this.style(ctx, col, p, 0.95, true, fade); this.oval(ctx, x, wheelY, 41); this.oval(ctx, x, wheelY, 31); this.oval(ctx, x, wheelY, 5);
      ctx.beginPath();
      for (let kn = 0; kn < 18; kn++) {
        const a = (kn / 18) * Math.PI * 2 + this.distance / 30, cs = Math.cos(a), sn = Math.sin(a);
        ctx.moveTo(x + cs * 41, wheelY + sn * 41); ctx.lineTo(x + cs * 45, wheelY + sn * 45);
      }
      for (let sp = 0; sp < 12; sp++) {
        const a = (sp / 12) * Math.PI * 2 + this.distance / 30;
        ctx.moveTo(x, wheelY); ctx.lineTo(x + Math.cos(a) * 30, wheelY + Math.sin(a) * 30);
      }
      ctx.stroke();
    }
    this.poly(ctx, [[rearX,wheelY],[-24,-34],[24,-34],[46,-68],[32,-110],[-12,-84],[-24,-34]]);
    this.poly(ctx, [[-52,-23],[-20,-76]]); this.poly(ctx, [[-74,-84],[-24,-34]]);
    this.poly(ctx, [[-76,-86],[-12,-84],[18,-108],[38,-108],[44,-92],[22,-76],[-28,-76]], true);
    this.poly(ctx, [[-76,-86],[-118,-98],[-108,-86],[-66,-78]]);
    this.poly(ctx, [[46,-138],[frontX,wheelY]]); this.poly(ctx, [[41,-136],[frontX-5,wheelY]]);
    this.poly(ctx, [[54,-98],[92,-102],[118,-89],[86,-93],[54,-94]]);
    this.poly(ctx, [[46,-138],[62,-142],[66,-112],[52,-110]]);
    this.poly(ctx, [[46,-138],[38,-158],[22,-156]]);
    this.poly(ctx, [[-24,-88],[2,-68],[-18,-32],[-26,-28],[-6,-28]]);
    this.poly(ctx, [[-24,-88],[-14,-144],[6,-148],[14,-120],[-6,-86]], true);
    this.poly(ctx, [[2,-136],[12,-126],[26,-156]]);
    this.oval(ctx, 4, -166, 16);
    this.poly(ctx, [[-2,-179],[26,-182],[18,-174]]);
    this.poly(ctx, [[0,-170],[18,-170],[18,-163],[4,-163]]);
    ctx.restore();
  }

  drawHorse(ctx, col, p, fade, act) {
    const step = Math.sin(this.phase * Math.PI * 2) * 16;
    ctx.save();
    if (act > 0) {
      // Special action: horse rears up high on hind legs + cowboy waves hat overhead!
      ctx.translate(-60, 0); ctx.rotate(-act * 0.45); ctx.translate(60, 0);
    }
    this.poly(ctx, [[-90,-85],[-72,-113],[-11,-117],[34,-102],[55,-157],[75,-175],[103,-152],[99,-133],[74,-131],[52,-70],[10,-63],[-62,-69]], true);
    this.poly(ctx, [[65,-167],[65,-189],[76,-178],[80,-192],[90,-164]]);
    this.poly(ctx, [[-84,-91],[-112,-95],[-128,-64],[-142,-55]]);
    for (const [x, d] of [[-70,1],[-50,-1],[23,1],[42,-1]]) {
      const paw = (act > 0 && x > 0) ? Math.sin(this.time * 16 + x) * 18 : 0;
      this.poly(ctx, [[x,-71],[x+step*d+paw,-36-act*10*(x>0?1:0)],[x+step*d-8+paw,-act*14*(x>0?1:0)],[x+step*d+4+paw,-act*14*(x>0?1:0)]]);
    }
    this.poly(ctx, [[8,-135],[-4,-112],[21,-88],[7,-55],[22,-53]]);
    this.poly(ctx, [[8,-172],[-4,-149],[8,-135],[26,-136],[32,-156],[22,-172]], true);
    this.oval(ctx, 19, -184, 11, 12);
    if (act > 0) {
      const wave = Math.sin(this.time * 14) * 14;
      this.poly(ctx, [[24,-162],[42,-196],[44+wave,-226]]);
      this.poly(ctx, [[22+wave,-228],[30+wave,-230],[35+wave,-241],[53+wave,-241],[60+wave,-229],[70+wave,-228]]);
    } else {
      this.poly(ctx, [[-3,-194],[5,-196],[10,-207],[28,-207],[35,-195],[45,-194]]);
      this.poly(ctx, [[29,-157],[42,-143],[70,-139],[82,-143]]);
    }
    this.oval(ctx, 88, -156, 1.5, 1.5, true);
    ctx.restore();
  }

  drawPennyFarthing(ctx, col, p, fade, act) {
    // Special action: tumbles forward off high wheel & scrambles back up
    const fall = act;
    const stand = this.actionT > 0.72 ? (this.actionT - 0.72) / 0.28 : 0;
    const bigX = 28, bigY = -66, bigR = 66, smX = -72, smY = -18, smR = 18;
    const pedA = this.distance / 28;
    ctx.save();
    if (fall > 0) {
      ctx.translate(bigX + fall * 20, 0);
      ctx.rotate(fall * 1.12);
      ctx.translate(-bigX, 0);
    }
    // Giant spoked front wheel & tiny rear wheel
    for (const [wx, wy, wr, sp] of [[bigX, bigY, bigR, 16], [smX, smY, smR, 8]]) {
      ctx.fillStyle = '#080e13'; ctx.globalAlpha = fade; this.oval(ctx, wx, wy, wr, wr, true);
      this.style(ctx, col, p, 0.95, true, fade); this.oval(ctx, wx, wy, wr); this.oval(ctx, wx, wy, wr * 0.88);
      for (let s = 0; s < sp; s++) {
        const a = (s / sp) * Math.PI * 2 + pedA * (66 / wr);
        this.poly(ctx, [[wx, wy], [wx + Math.cos(a) * wr * 0.88, wy + Math.sin(a) * wr * 0.88]]);
      }
    }
    // Curved Victorian backbone, tall fork, handlebars & saddle
    this.poly(ctx, [[bigX, bigY], [bigX - 2, -148], [bigX + 24, -148]]);
    this.poly(ctx, [[bigX - 2, -140], [-18, -120], [-52, -76], [smX, smY]]);
    this.poly(ctx, [[-18, -138], [8, -138]]);
    // Rider (tumbles slightly forward during fall, hops back on during stand)
    ctx.save();
    ctx.translate(fall * 48, fall * 16 - Math.sin(stand * Math.PI) * 18);
    ctx.rotate(fall * 0.55);
    const px = bigX + Math.cos(pedA) * 18, py = bigY + Math.sin(pedA) * 18;
    this.poly(ctx, [[-6, -142], [12, -108], [px, py]]);
    this.poly(ctx, [[-12, -142], [-6, -196], [10, -194], [6, -142]], true);
    this.poly(ctx, [[4, -186], [24, -162], [bigX + 18, -148]]);
    this.oval(ctx, 2, -210, 13, 14);
    this.poly(ctx, [[12, -206], [22, -204]]);
    const hatOff = fall * 24;
    this.poly(ctx, [[-14, -222 - hatOff], [18, -222 - hatOff]]);
    this.poly(ctx, [[-9, -222 - hatOff], [-11, -248 - hatOff], [13, -248 - hatOff], [11, -222 - hatOff]], true);
    if (fall > 0.55) {
      for (let st = 0; st < 3; st++) {
        const sa = this.time * 6 + st * 2.1;
        this.oval(ctx, 4 + Math.cos(sa) * 24, -236 + Math.sin(sa) * 8, 3, 3, true);
      }
    }
    ctx.restore();
    ctx.restore();
  }

  drawCloudRider(ctx, col, p, fade, act) {
    // Woman floating on a small cumulus cloud; special action: lightning strikes underneath cloud!
    const strike = act > 0.15;
    const hover = Math.sin(this.time * 2.4) * 10 - 68;
    ctx.save();
    ctx.translate(0, hover);
    if (strike) {
      const flick = Math.sin(this.time * 38) > -0.35;
      this.style(ctx, col, p, flick ? 1 : 0.5, true, fade);
      const j = Math.sin(this.time * 40) * 12;
      this.poly(ctx, [[0, 14], [-18 + j, 58], [10 - j, 70], [-14 + j, 118], [8, 134 - hover]]);
      this.style(ctx, col, p, 0.72, true, fade);
      this.poly(ctx, [[-18 + j, 58], [-48, 92]]);
      this.poly(ctx, [[10 - j, 70], [42, 108]]);
      this.oval(ctx, 8, 134 - hover, 28 + p * 18 + act * 14, 9);
    }
    const puffs = [[-54, -4, 24], [-26, -16, 30], [10, -18, 32], [44, -8, 25], [64, 4, 18], [-68, 6, 17]];
    ctx.globalAlpha = fade; ctx.fillStyle = '#080f14';
    for (const [cx, cy, r] of puffs) this.oval(ctx, cx, cy, r, r * 0.82, true);
    ctx.fillRect(-68, -4, 132, 20);
    this.style(ctx, col, p, 0.95, true, fade);
    for (const [cx, cy, r] of puffs) { ctx.beginPath(); ctx.arc(cx, cy, r, Math.PI * 0.95, Math.PI * 2.05); ctx.stroke(); }
    this.poly(ctx, [[-74, 16], [72, 16]]);
    const flow = Math.sin(this.time * 4.5) * 10;
    this.poly(ctx, [[-20, -24], [8, -24], [24, -44], [6, -54], [-18, -42]], true);
    this.poly(ctx, [[-10, -52], [-14, -104], [12, -104], [10, -52]], true);
    const armY = strike ? -130 : -86;
    this.poly(ctx, [[-12, -96], [-36, armY], [-48, armY - 8]]);
    this.poly(ctx, [[12, -96], [36, armY], [50, armY - 6]]);
    this.oval(ctx, 0, -120, 14, 15);
    this.poly(ctx, [[-10, -128], [-38, -124 + flow * 0.5], [-66, -112 + flow], [-86, -120 + flow * 1.2]]);
    this.poly(ctx, [[-12, -118], [-44, -108 + flow * 0.7], [-74, -98 + flow]]);
    this.style(ctx, col, p, 0.65, false, fade);
    this.poly(ctx, [[-10, -98], [-46, -88 - flow * 0.6], [-92, -74 - flow]]);
    ctx.restore();
  }

  drawCapybara(ctx, col, p, fade, act) {
    // Chill capybara; special action: sits back on haunches and happily rubs its belly!
    const sit = act;
    const stride = Math.sin(this.phase * Math.PI * 2) * 12 * (1 - sit);
    ctx.save();
    if (sit > 0) {
      ctx.translate(-34, -10);
      ctx.rotate(-sit * 0.92);
      ctx.translate(34, 10);
    }
    const body = [[-74,-44],[-64,-78],[-20,-90],[36,-86],[68,-94],[94,-88],[102,-72],[96,-54],[64,-52],[46,-26],[-50,-26],[-74,-34]];
    ctx.globalAlpha = fade; ctx.fillStyle = '#080f14'; this.poly(ctx, body, true, true);
    this.style(ctx, col, p, 0.95, true, fade); this.poly(ctx, body, true);
    this.oval(ctx, 64, -96, 6, 7);
    if (sit > 0.45) {
      this.poly(ctx, [[76, -80], [82, -85], [88, -80]]);
    } else {
      this.oval(ctx, 82, -82, 2.5, 2.5, true);
    }
    this.poly(ctx, [[94, -64], [100, -64]]);
    for (const [lx, d] of [[-52, 1], [-34, -1]]) {
      this.poly(ctx, [[lx, -28], [lx + stride * d, -12], [lx + stride * d - 4, 0], [lx + stride * d + 8, 0]]);
    }
    if (sit > 0.45) {
      const rub = Math.sin(this.time * 12) * 11;
      this.poly(ctx, [[26, -34], [10 + rub, -54], [-6 + rub, -46]]);
      this.poly(ctx, [[38, -32], [22 - rub, -50], [8 - rub, -42]]);
      this.style(ctx, col, p, 0.8, true, fade);
      for (let s = 0; s < 3; s++) {
        const sx = 6 + (s - 1) * 26 + rub * 0.4, sy = -104 - s * 10 - Math.abs(rub);
        this.poly(ctx, [[sx - 5, sy], [sx + 5, sy]]); this.poly(ctx, [[sx, sy - 5], [sx, sy + 5]]);
      }
    } else {
      for (const [lx, d] of [[24, -1], [40, 1]]) {
        this.poly(ctx, [[lx, -28], [lx + stride * d, -12], [lx + stride * d - 4, 0], [lx + stride * d + 8, 0]]);
      }
    }
    ctx.restore();
  }

  drawRobot(ctx, col, p, fade, act) {
    // Retro humanoid robot; special action: drops into a spinning headstand / windmill breakdance!
    const dancing = act > 0.15;
    if (dancing) {
      const spin = this.time * 10;
      const cs = Math.cos(spin), sn = Math.sin(spin);
      this.style(ctx, col, p, 0.4 + p * 0.3, false, fade);
      this.oval(ctx, 0, 2, 54 + Math.abs(sn) * 28, 12);
      this.oval(ctx, 0, 2, 30 + Math.abs(cs) * 18, 7);
      this.style(ctx, col, p, 0.95, true, fade);
      ctx.save();
      ctx.translate(0, -18);
      ctx.rotate(Math.sin(spin * 0.5) * 0.22);
      ctx.fillStyle = '#080f14'; ctx.globalAlpha = fade; ctx.fillRect(-16, -24, 32, 26);
      this.style(ctx, col, p, 0.95, true, fade); ctx.strokeRect(-16, -24, 32, 26);
      this.poly(ctx, [[-11, -12], [11, -12]]);
      ctx.fillStyle = '#080f14'; ctx.globalAlpha = fade; ctx.fillRect(-24, -84, 48, 56);
      this.style(ctx, col, p, 0.95, true, fade); ctx.strokeRect(-24, -84, 48, 56);
      this.poly(ctx, [[-24, -36], [-48, -14], [-34, 16]]);
      this.poly(ctx, [[24, -36], [52, -56 + sn * 18], [68, -44]]);
      const lx1 = cs * 76, ly1 = -132 + sn * 24;
      const lx2 = -cs * 76, ly2 = -124 - sn * 24;
      this.poly(ctx, [[-12, -84], [lx1 * 0.55, -112], [lx1, ly1]]);
      this.poly(ctx, [[12, -84], [lx2 * 0.55, -108], [lx2, ly2]]);
      this.oval(ctx, lx1, ly1, 7); this.oval(ctx, lx2, ly2, 7);
      ctx.restore();
      return;
    }
    const stride = Math.sin(this.phase * Math.PI * 2);
    for (const side of [-1, 1]) {
      const s = stride * side * 26;
      this.style(ctx, col, p, side === -1 ? 0.48 : 0.95, true, fade);
      this.poly(ctx, [[side * 12, -62], [side * 12 + s * 0.5, -30], [side * 12 + s, 0], [side * 12 + s + 16, 0]]);
    }
    ctx.fillStyle = '#080f14'; ctx.globalAlpha = fade; ctx.fillRect(-26, -132, 52, 70);
    this.style(ctx, col, p, 0.95, true, fade); ctx.strokeRect(-26, -132, 52, 70);
    for (let b = 0; b < 3; b++) {
      const w = 10 + p * 24 * (1 - b * 0.2);
      this.poly(ctx, [[-16, -114 + b * 14], [-16 + w, -114 + b * 14]]);
    }
    this.poly(ctx, [[-26, -122], [-44 - stride * 14, -92], [-34 - stride * 24, -68]]);
    this.poly(ctx, [[26, -122], [44 + stride * 14, -92], [56 + stride * 20, -72]]);
    ctx.fillStyle = '#080f14'; ctx.globalAlpha = fade; ctx.fillRect(-20, -172, 40, 34);
    this.style(ctx, col, p, 0.95, true, fade); ctx.strokeRect(-20, -172, 40, 34);
    this.poly(ctx, [[-12, -156], [14, -156]]);
    this.poly(ctx, [[0, -172], [Math.sin(this.time * 6) * 6, -192]]);
    this.oval(ctx, Math.sin(this.time * 6) * 6, -196, 4 + p * 2, 4 + p * 2, true);
  }
}
