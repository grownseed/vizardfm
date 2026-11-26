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

export const HORIZON_MAIN_NAMES = ['None', 'Muscle Car', 'Groover', 'Cowboy', 'Motorbike', 'Dirt Bike'];
export const HORIZON_BG_NAMES   = ['None', 'Trees', 'Street Life', 'Animals', 'Shapes', 'Singing Choir'];
export const HORIZON_LAND_NAMES = ['None', 'Mountains', 'City', 'Beach & Ocean', 'Psychedelic'];
export const HORIZON_SKY_NAMES  = ['None', 'Sun & Clouds', 'Rainy Night', 'Deep Space', 'Fireworks', 'Snowy Sky'];
export const HORIZON_VIZ_NAMES  = ['None', 'Bars', 'Waveform', '3D Mesh', 'Vectorscope', 'Radial Halo', '3D Tunnel', 'Waterfall'];

export const HORIZON_FACTORY_PRESETS = [
  { slot: 0, name: 'Outrun Cruise',  sceneId: 5, paletteId: 0, params: [64, 64, 76, 64, 112, 128, 216, 136],  flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 1, name: 'Rainy Groove',   sceneId: 5, paletteId: 0, params: [106, 106, 128, 106, 48, 112, 216, 24], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 2, name: 'Dirtbike Snow',  sceneId: 5, paletteId: 0, params: [236, 236, 76, 236, 208, 144, 200, 40], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 3, name: 'Neon Motorbike', sceneId: 5, paletteId: 0, params: [192, 192, 128, 192, 176, 168, 200, 200], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 4, name: 'Coastal Drift',  sceneId: 5, paletteId: 0, params: [64, 64, 178, 64, 144, 108, 216, 152],  flags: VIZ_FLAG.FX_TRAILS },
  { slot: 5, name: 'Pure Horizon',   sceneId: 5, paletteId: 0, params: [0, 0, 228, 150, 240, 96, 170, 232],    flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.LFO_DRIFT },
];

export function formatHorizonParam(idx, rawVal) {
  if (idx === 0) return HORIZON_MAIN_NAMES[Math.min(5, (rawVal * 6) >> 8)];
  if (idx === 1) return HORIZON_BG_NAMES[Math.min(5, (rawVal * 6) >> 8)];
  if (idx === 2) return HORIZON_LAND_NAMES[Math.min(4, (rawVal * 5) >> 8)];
  if (idx === 3) return HORIZON_SKY_NAMES[Math.min(5, (rawVal * 6) >> 8)];
  if (idx === 4) return HORIZON_VIZ_NAMES[(rawVal >> 5) & 7];
  if (idx === 5) return `${Math.round(25 + (rawVal / 255) * 175)}%`;
  if (idx === 6) return `${Math.round((rawVal / 255) * 100)}%`;
  return HORIZON_THEMES[(rawVal >> 4) & 15].name;
}

export function randomizeHorizonParams(curParams, rand = Math.random) {
  const next = [...curParams];
  const pickVal = (count) => Math.min(255, Math.floor(((Math.floor(rand() * count) + 0.5) * 256) / count));
  const counts = [6, 6, 5, 6, 8]; // K1..K5
  const indices = [0, 1, 2, 3, 4].sort(() => rand() - 0.5);
  const n = 1 + Math.floor(rand() * 4);
  for (let i = 0; i < n; i++) {
    const k = indices[i];
    next[k] = pickVal(counts[k]);
  }
  next[7] = pickVal(HORIZON_THEMES.length); // Randomize overall theme across all 16 themes
  return next;
}

const HW_ROAD_TOP = 705;
const FADE_DUR = 0.45;
const hwNoise = (s) => { const v = Math.sin(s * 127.1 + 311.7) * 43758.5453; return v - Math.floor(v); };
const hwWrap = (v, m) => ((v % m) + m) % m;

function dirtBikeWheelie(phase, pulse) {
  const beat = hwWrap(phase, 20);
  if (beat < 13 || beat >= 16.5) return 0;
  const p = (beat - 13) / 3.5;
  let env;
  if (p < 0.25) { const t = p / 0.25; env = t * t * (3 - 2 * t); }
  else if (p < 0.7) env = 1 + Math.sin(((p - 0.25) / 0.45) * Math.PI * 2) * 0.06;
  else { const t = (1 - p) / 0.3; env = t * t * (3 - 2 * t); }
  return (0.4 + pulse * 0.08) * env;
}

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

  render(ctx, W, H, palCss, state, bands, beat, rawParams, timeSec) {
    const dt = this.lastTimeSec ? Math.min(0.05, Math.max(0.001, timeSec - this.lastTimeSec)) : 0.016;
    this.lastTimeSec = timeSec;

    const opts = {
      main: Math.min(5, (rawParams[0] * 6) >> 8),
      bg:   Math.min(5, (rawParams[1] * 6) >> 8),
      land: Math.min(4, (rawParams[2] * 5) >> 8),
      sky:  Math.min(5, (rawParams[3] * 6) >> 8),
      viz:  (rawParams[4] >> 5) & 7,
    };
    const speedPct = 25 + (rawParams[5] / 255) * 175;
    const landOpacity = Math.round((rawParams[6] / 255) * 100);
    const theme = HORIZON_THEMES[(rawParams[7] >> 4) & 15];
    const bpm = state.bpm || 120;
    const gain = (state.masterGain ?? 128) / 128;

    this.updateFades(opts, dt);
    this.time += dt;
    this.phase += dt * (bpm / 60);
    this.distance += dt * (bpm / 60) * 42 * (speedPct / 100);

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

    const useThemeCols = state.paletteId === 0;
    const cols = {
      sky:  useThemeCols ? HORIZON_PHOSPHOR[theme.c.sky]  : palCss(0.55),
      viz:  useThemeCols ? HORIZON_PHOSPHOR[theme.c.viz]  : palCss(0.88),
      land: useThemeCols ? HORIZON_PHOSPHOR[theme.c.land] : palCss(0.72),
      bg:   useThemeCols ? HORIZON_PHOSPHOR[theme.c.bg]   : palCss(0.82),
      main: useThemeCols ? HORIZON_PHOSPHOR[theme.c.main] : palCss(0.98),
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
        const vctx = this.prepOffscreen(this.vizCvs, W, H, scale);
        this.drawWithFade(vctx, 'viz', opts.viz, (opt, fade) => this.drawVisualizer(vctx, VW, opt, cols.viz, bands, state.waveform, gain, dt, fade));
        ctx.drawImage(this.vizCvs, 0, 0, VW, 900);
      } else {
        this.drawWithFade(ctx, 'viz', opts.viz, (opt, fade) => this.drawVisualizer(ctx, VW, opt, cols.viz, bands, state.waveform, gain, dt, fade));
      }
    }

    // 3. Landscape layer (with smooth overlap blending over visualizer)
    if (hasLand) {
      if (translucent) {
        this.landCvs = this.landCvs || document.createElement('canvas');
        const lctx = this.prepOffscreen(this.landCvs, W, H, scale);
        lctx.save();
        lctx.translate(0, HW_ROAD_TOP); lctx.scale(1, 1 + this.pulses.land * 0.05); lctx.translate(0, -HW_ROAD_TOP);
        this.drawWithFade(lctx, 'land', opts.land, (opt, fade) => this.drawLandscape(lctx, VW, opt, cols.land, fade));
        lctx.restore();
        ctx.drawImage(this.landCvs, 0, 0, VW, 900);

        this.ovlCvs = this.ovlCvs || document.createElement('canvas');
        const octx = this.prepOffscreen(this.ovlCvs, W, H, 1);
        octx.drawImage(this.vizCvs, 0, 0);
        octx.globalCompositeOperation = 'destination-in';
        octx.drawImage(this.landCvs, 0, 0);
        ctx.save();
        ctx.globalAlpha = 1 - landOpacity / 100;
        ctx.drawImage(this.ovlCvs, 0, 0, VW, 900);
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

    // 6. Foreground Precipitation pass (Rain / Snow over whole scene)
    this.drawWithFade(ctx, 'sky', opts.sky, (opt, fade) => {
      if (opt === 2 || opt === 5) this.drawPrecipitation(ctx, VW, opt, cols.sky, fade);
    });

    // Subtle CRT scanlines when FX toggle is active
    if (state.flags & VIZ_FLAG.FX_TRAILS) {
      ctx.globalAlpha = 0.16;
      ctx.fillStyle = '#000';
      for (let y = 0; y < 900; y += 4) ctx.fillRect(0, y, VW, 1.5);
    }
    ctx.restore();
  }

  prepOffscreen(cvs, W, H, scale) {
    if (cvs.width !== W || cvs.height !== H) { cvs.width = W; cvs.height = H; }
    const c = cvs.getContext('2d');
    c.setTransform(scale, 0, 0, scale, 0, 0);
    c.globalCompositeOperation = 'source-over';
    c.globalAlpha = 1; c.shadowBlur = 0;
    c.clearRect(0, 0, W / scale, H / scale);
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
    } else {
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
    } else {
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
    } else {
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
    // 2x denser spacing matching updated fmviz (trees=160, choir=104, crowd/animals/shapes=120)
    const sp = bgOpt === 1 ? 160 : (bgOpt === 5 ? 104 : 120);
    const off = this.distance * 0.8, start = Math.floor(off / sp) - 1;
    for (let idx = start; idx < start + Math.ceil(VW / sp) + 4; idx++) {
      const x = idx * sp - off + hwNoise(idx + 30) * (sp * 0.32);
      const sc = 0.62 + hwNoise(idx + 60) * 0.48;
      ctx.save(); ctx.translate(x, HW_ROAD_TOP); ctx.scale(sc, sc);
      this.style(ctx, col, p, 0.72, true, fade);
      if (bgOpt === 1) this.drawTree(ctx, idx, col, p, fade);
      else if (bgOpt === 2) this.drawCrowd(ctx, idx, col, p, fade);
      else if (bgOpt === 3) this.drawAnimal(ctx, idx, true);
      else if (bgOpt === 4) this.drawShape(ctx, idx, col, p, fade);
      else this.drawChoir(ctx, idx, col, p, fade);
      ctx.restore();
    }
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

  drawCharacter(ctx, VW, mainOpt, col, fade) {
    const p = this.pulses.main, bounce = Math.sin(this.phase * Math.PI * 2) * 1.5 - p * 18;
    const size = Math.min(1.15, Math.max(0.56, VW / 1150)) * (1 + p * 0.05);
    ctx.save();
    // Positioned left-of-center (0.42W) matching updated fmviz framing
    ctx.translate(VW * (VW < 700 ? 0.5 : 0.42), 760 + bounce);
    ctx.scale(size, size);
    this.style(ctx, col, p, 0.95, true, fade);
    if (mainOpt === 1) this.drawCar(ctx, col, p, fade);
    else if (mainOpt === 2) { ctx.scale(1.5, 1.5); this.drawGroover(ctx, col, p, fade); }
    else if (mainOpt === 3) this.drawHorse(ctx);
    else if (mainOpt === 4) this.drawBike(ctx, col, p, fade);
    else this.drawDirtBike(ctx, col, p, fade);
    ctx.restore();
  }

  drawGroover(ctx, col, p, fade) {
    const stride = Math.sin(this.phase * Math.PI);
    for (const side of [-1, 1]) {
      const sw = stride * side, lf = Math.max(0, Math.cos(this.phase * Math.PI) * side);
      const fx = sw * 30, fy = -2 - lf * 13, kx = fx * 0.5 + lf * 10, ky = -29 - lf * 5;
      this.style(ctx, col, p, side === -1 ? 0.42 : 0.95, true, fade);
      this.poly(ctx, [[-4,-58],[kx-4,ky],[fx-5,fy-6],[fx-4,fy],[fx+14,fy],[fx+13,fy-4],[fx+2,fy-7],[kx+4,ky],[5,-58]]);
    }
    this.style(ctx, col, p, 0.45, true, fade); this.poly(ctx, [[4,-98],[14+stride*16,-79],[23+stride*25,-69]]);
    this.style(ctx, col, p, 0.95, true, fade);
    this.poly(ctx, [[-5,-103],[9,-105],[16,-86],[9,-59],[-7,-57],[-12,-84]], true);
    this.poly(ctx, [[-8,-65],[10,-66]]);
    this.poly(ctx, [[0,-136],[12,-137],[19,-131],[20,-123],[27,-119],[20,-116],[20,-110],[10,-108],[7,-101],[-4,-104],[-9,-118],[-8,-129]], true);
    this.oval(ctx, -2, -121, 5, 7); this.oval(ctx, 17, -126, 1.5, 1.5, true);
    this.poly(ctx, [[-4,-96],[-14-stride*15,-80],[-8-stride*27,-63],[-2-stride*27,-66],[-7-stride*15,-82],[2,-94]]);
    this.style(ctx, col, p, 0.22, false, fade); this.poly(ctx, [[-38,7],[40,7]]);
  }

  drawCar(ctx, col, p, fade) {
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
    this.style(ctx, col, p, 0.24 + p * 0.12, false, fade);
    this.poly(ctx, [[213,-56],[298+p*35,-71],[294+p*35,-24],[212,-44]], true);
    for (let i = 0; i < 4; i++) { const lx = -230 - hwWrap(this.time * 120 + i * 51, 180); this.poly(ctx, [[lx, -10 - i * 8], [lx + 23, -10 - i * 8]]); }
  }

  drawBike(ctx, col, p, fade) {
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
  }

  drawDirtBike(ctx, col, p, fade) {
    const rearX = -86, frontX = 94, wheelY = -10;
    const wheelie = dirtBikeWheelie(this.phase, p);
    this.style(ctx, col, p, wheelie > 0 ? 0.36 : 0.2 + p * 0.1, false, fade);
    for (let i = 0; i < (wheelie > 0 ? 5 : 3); i++) {
      const rx = rearX - 42 - hwWrap(this.time * 135 + i * 37, 110);
      const ry = 27 - (i % 3) * 6 - (wheelie > 0 ? i * 2 : 0);
      this.poly(ctx, [[rx, ry], [rx + 16, ry - (wheelie > 0 ? 4 : 1)]]);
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

  drawHorse(ctx) {
    const step = Math.sin(this.phase * Math.PI * 2) * 16;
    this.poly(ctx, [[-90,-85],[-72,-113],[-11,-117],[34,-102],[55,-157],[75,-175],[103,-152],[99,-133],[74,-131],[52,-70],[10,-63],[-62,-69]], true);
    this.poly(ctx, [[65,-167],[65,-189],[76,-178],[80,-192],[90,-164]]);
    this.poly(ctx, [[-84,-91],[-112,-95],[-128,-64],[-142,-55]]);
    for (const [x, d] of [[-70,1],[-50,-1],[23,1],[42,-1]]) this.poly(ctx, [[x,-71],[x+step*d,-36],[x+step*d-8,0],[x+step*d+4,0]]);
    this.poly(ctx, [[8,-135],[-4,-112],[21,-88],[7,-55],[22,-53]]);
    this.poly(ctx, [[8,-172],[-4,-149],[8,-135],[26,-136],[32,-156],[22,-172]], true);
    this.oval(ctx, 19, -184, 11, 12);
    this.poly(ctx, [[-3,-194],[5,-196],[10,-207],[28,-207],[35,-195],[45,-194]]);
    this.poly(ctx, [[29,-157],[42,-143],[70,-139],[82,-143]]);
    this.oval(ctx, 88, -156, 1.5, 1.5, true);
  }
}
