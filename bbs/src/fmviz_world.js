// Composable 5-Layer Retro-Phosphor Parallax World ("Horizon World")
// Full high-resolution BBS counterpart to Scene 5 in src/viz/scenes.c.
// All 5 layers support 0=None + 4 choices; zero external dependencies (hand-rolled 3D mesh).

import { VIZ_FLAG } from './protocol.js';

export const HORIZON_BACKDROPS = [
  { name: 'Black',       colors: ['#000000'] },
  { name: 'Midnight',    colors: ['#080b12'] },
  { name: 'Deep Teal',   colors: ['#092329'] },
  { name: 'Blue Hour',   colors: ['#102c46', '#173d48', '#080b12'] },
  { name: 'Afterglow',   colors: ['#351424', '#692e28', '#16101a'] },
  { name: 'Arcade Dusk', colors: ['#271b3c', '#20394c', '#0b1518'] },
  { name: 'Aurora',      colors: ['#07302c', '#154c49', '#101e2b'] },
];

export const HORIZON_MAIN_NAMES = ['None', 'Muscle Car', 'Groover', 'Cowboy', 'Motorbike'];
export const HORIZON_BG_NAMES   = ['None', 'Trees', 'Street Life', 'Animals', 'Shapes'];
export const HORIZON_LAND_NAMES = ['None', 'Mountains', 'City', 'Ocean', 'Psychedelic'];
export const HORIZON_SKY_NAMES  = ['None', 'Sun & Clouds', 'Rainy Night', 'Deep Space', 'Fireworks'];
export const HORIZON_VIZ_NAMES  = ['None', 'Bars', 'Waveform', '3D Mesh'];

export const HORIZON_FACTORY_PRESETS = [
  { slot: 0, name: 'Outrun Cruise',  sceneId: 5, paletteId: 0, params: [76, 76, 76, 76, 224, 128, 216, 196],  flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 1, name: 'Rainy Groove',   sceneId: 5, paletteId: 3, params: [128, 128, 128, 128, 96, 112, 216, 52], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 2, name: 'Space Cowboy',   sceneId: 5, paletteId: 2, params: [178, 178, 228, 178, 160, 120, 180, 240], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.LFO_DRIFT },
  { slot: 3, name: 'Neon Motorbike', sceneId: 5, paletteId: 3, params: [228, 228, 128, 228, 224, 168, 200, 156], flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
  { slot: 4, name: 'Coastal Drift',  sceneId: 5, paletteId: 1, params: [76, 76, 178, 76, 160, 108, 216, 120],  flags: VIZ_FLAG.FX_TRAILS },
  { slot: 5, name: 'Pure Horizon',   sceneId: 5, paletteId: 1, params: [0, 0, 76, 178, 224, 96, 170, 16],      flags: VIZ_FLAG.FX_TRAILS | VIZ_FLAG.BEAT_PUNCH },
];

export function formatHorizonParam(idx, rawVal) {
  if (idx === 0) return HORIZON_MAIN_NAMES[Math.min(4, (rawVal * 5) >> 8)];
  if (idx === 1) return HORIZON_BG_NAMES[Math.min(4, (rawVal * 5) >> 8)];
  if (idx === 2) return HORIZON_LAND_NAMES[Math.min(4, (rawVal * 5) >> 8)];
  if (idx === 3) return HORIZON_SKY_NAMES[Math.min(4, (rawVal * 5) >> 8)];
  if (idx === 4) return HORIZON_VIZ_NAMES[(rawVal >> 6) & 3];
  if (idx === 5) return `${Math.round(25 + (rawVal / 255) * 175)}%`;
  if (idx === 6) return `${Math.round((rawVal / 255) * 100)}%`;
  return HORIZON_BACKDROPS[Math.min(6, (rawVal * 7) >> 8)].name;
}

const HW_ROAD_TOP = 705;
const hwNoise = (s) => { const v = Math.sin(s * 127.1 + 311.7) * 43758.5453; return v - Math.floor(v); };
const hwWrap = (v, m) => ((v % m) + m) % m;

export class HorizonWorldEngine {
  constructor() {
    this.distance = 0;
    this.time = 0;
    this.phase = 0;
    this.lastTimeSec = 0;
    this.pulses = { sky: 0, landscape: 0, background: 0, main: 0 };
    this.meshRows = 24;
    this.meshCols = 40;
    this.meshHist = new Float32Array(this.meshRows * this.meshCols);
    this.meshAcc = 0;
    this.vizCvs = null;
    this.landCvs = null;
    this.ovlCvs = null;
  }

  render(ctx, W, H, palCss, state, bands, beat, rawParams, timeSec) {
    const dt = this.lastTimeSec ? Math.min(0.05, Math.max(0.001, timeSec - this.lastTimeSec)) : 0.016;
    this.lastTimeSec = timeSec;

    const mainOpt = Math.min(4, (rawParams[0] * 5) >> 8);
    const bgOpt   = Math.min(4, (rawParams[1] * 5) >> 8);
    const landOpt = Math.min(4, (rawParams[2] * 5) >> 8);
    const skyOpt  = Math.min(4, (rawParams[3] * 5) >> 8);
    const vizOpt  = (rawParams[4] >> 6) & 3;
    const speedPct = 25 + (rawParams[5] / 255) * 175;
    const landOpacity = Math.round((rawParams[6] / 255) * 100);
    const backdropIdx = Math.min(6, (rawParams[7] * 7) >> 8);
    const bpm = state.bpm || 120;

    this.time += dt;
    this.phase += dt * (bpm / 60);
    this.distance += dt * (bpm / 60) * 42 * (speedPct / 100);

    // Frequency-split layer envelopes from 16 FFT bands
    const avg = (a, b) => { let s = 0; for (let i = a; i <= b; i++) s += bands[i]; return s / (b - a + 1); };
    const targets = {
      sky: avg(0, 2),
      landscape: avg(3, 5),
      background: avg(6, 9),
      main: Math.min(1, avg(10, 15) + ((state.flags & VIZ_FLAG.BEAT_PUNCH) ? beat * 0.35 : 0)),
    };
    const k = Math.min(1, dt * 15);
    for (const key of ['sky', 'landscape', 'background', 'main']) {
      this.pulses[key] += (targets[key] - this.pulses[key]) * k;
    }

    const layerColors = {
      sky: palCss(0.55),
      visualizer: palCss(0.88),
      landscape: palCss(0.72),
      background: palCss(0.82),
      main: palCss(0.98),
    };

    const scale = H / 900;
    const VW = W / scale;
    ctx.save();
    ctx.setTransform(scale, 0, 0, scale, 0, 0);
    ctx.lineJoin = 'round';
    ctx.lineCap = 'round';
    ctx.globalAlpha = 1;
    ctx.shadowBlur = 0;

    // 0. Backdrop
    const bd = HORIZON_BACKDROPS[backdropIdx];
    if (bd.colors.length === 1) {
      ctx.fillStyle = bd.colors[0];
    } else {
      const grad = ctx.createLinearGradient(0, 0, 0, 900);
      bd.colors.forEach((c, i) => grad.addColorStop(i / (bd.colors.length - 1), c));
      ctx.fillStyle = grad;
    }
    ctx.fillRect(0, 0, VW, 900);

    // 1. Sky & Weather
    if (skyOpt > 0) {
      ctx.save();
      const sScale = 1 + this.pulses.sky * 0.06;
      ctx.translate(VW * 0.72, 300);
      ctx.scale(sScale, sScale);
      ctx.translate(-VW * 0.72, -300);
      this.drawSky(ctx, VW, skyOpt, layerColors.sky);
      ctx.restore();
    }

    // 2. Audio Visualizer layer
    const translucent = vizOpt > 0 && landOpt > 0 && landOpacity < 100;
    if (vizOpt > 0) {
      if (translucent) {
        this.vizCvs = this.vizCvs || document.createElement('canvas');
        const vctx = this.prepOffscreen(this.vizCvs, W, H, scale);
        this.drawVisualizer(vctx, VW, vizOpt, layerColors.visualizer, bands, dt);
        ctx.drawImage(this.vizCvs, 0, 0, VW, 900);
      } else {
        this.drawVisualizer(ctx, VW, vizOpt, layerColors.visualizer, bands, dt);
      }
    }

    // 3. Landscape layer (with optional smooth overlap blending over visualizer)
    if (landOpt > 0) {
      if (translucent) {
        this.landCvs = this.landCvs || document.createElement('canvas');
        const lctx = this.prepOffscreen(this.landCvs, W, H, scale);
        lctx.save();
        lctx.translate(0, HW_ROAD_TOP);
        lctx.scale(1, 1 + this.pulses.landscape * 0.05);
        lctx.translate(0, -HW_ROAD_TOP);
        this.drawLandscape(lctx, VW, landOpt, layerColors.landscape);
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
        ctx.translate(0, HW_ROAD_TOP);
        ctx.scale(1, 1 + this.pulses.landscape * 0.05);
        ctx.translate(0, -HW_ROAD_TOP);
        this.drawLandscape(ctx, VW, landOpt, layerColors.landscape);
        ctx.restore();
      }
    }

    // Road anchor when any ground/world element is active
    if (mainOpt > 0 || bgOpt > 0 || landOpt > 0) {
      this.drawRoad(ctx, VW, layerColors);
    }

    // 4. Background layer
    if (bgOpt > 0) {
      this.drawBackground(ctx, VW, bgOpt, layerColors.background);
    }

    // 5. Main Character layer
    if (mainOpt > 0) {
      this.drawCharacter(ctx, VW, mainOpt, layerColors.main);
    }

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
    c.globalAlpha = 1;
    c.shadowBlur = 0;
    c.clearRect(0, 0, W / scale, H / scale);
    c.lineJoin = 'round';
    c.lineCap = 'round';
    return c;
  }

  style(ctx, col, pulse, alpha = 1, glow = false) {
    ctx.strokeStyle = col;
    ctx.fillStyle = col;
    ctx.globalAlpha = Math.min(1, alpha * (1 + pulse * 0.45));
    ctx.lineWidth = 1.4 + pulse * 0.55;
    ctx.shadowColor = col;
    ctx.shadowBlur = glow ? 5 + pulse * 5 : 0;
  }

  poly(ctx, pts, close = false, fill = false) {
    ctx.beginPath();
    for (let i = 0; i < pts.length; i++) {
      if (i === 0) ctx.moveTo(pts[i][0], pts[i][1]);
      else ctx.lineTo(pts[i][0], pts[i][1]);
    }
    if (close) ctx.closePath();
    if (fill) ctx.fill(); else ctx.stroke();
  }

  oval(ctx, x, y, rx, ry = rx, fill = false) {
    ctx.beginPath();
    ctx.ellipse(x, y, rx, ry, 0, 0, Math.PI * 2);
    if (fill) ctx.fill(); else ctx.stroke();
  }

  drawSky(ctx, VW, skyOpt, col) {
    const p = this.pulses.sky;
    const off = this.distance * 0.06;
    this.style(ctx, col, p, 0.34);
    for (let i = 0; i < VW / 14; i++) {
      const x = hwWrap(hwNoise(i + 1) * (VW + 50) - off, VW + 50) - 25;
      const y = 105 + hwNoise(i + 301) * 420;
      ctx.globalAlpha = (0.15 + hwNoise(i + 100) * 0.45) * (0.85 + Math.sin(this.time + i) * 0.15);
      ctx.fillRect(x, y, i % 9 === 0 ? 2 : 1, i % 9 === 0 ? 2 : 1);
      if (i % 19 === 0) this.poly(ctx, [[x - 3, y], [x + 3, y]]);
    }
    const cx = Math.max(120, Math.min(VW - 120, VW * 0.72));
    if (skyOpt === 1) {
      const y = 300, r = Math.min(113, VW * 0.2);
      this.style(ctx, col, p, 0.88, true);
      ctx.save();
      ctx.beginPath(); ctx.arc(cx, y, r, 0, Math.PI * 2); ctx.clip();
      for (let st = -r; st <= r; st += 7) {
        const th = st < -20 ? 5 : Math.max(1, 5 - (st + 20) / 35);
        ctx.fillRect(cx - r, y + st, r * 2, th);
      }
      ctx.restore();
      this.drawCloud(ctx, hwWrap(VW * 0.72 - 280 - off, VW + 350), 245, 1.2, col, p);
      this.drawCloud(ctx, hwWrap(VW * 0.72 + 140 - off, VW + 350), 368, 0.8, col, p);
      this.drawCloud(ctx, hwWrap(170 - off * 1.3, VW + 350), 188, 0.7, col, p);
    } else if (skyOpt === 2) {
      this.style(ctx, col, p, 0.82, true);
      this.oval(ctx, cx, 250, 68);
      this.style(ctx, col, p, 0.28);
      for (let i = 0; i < 12; i++) {
        const a = hwNoise(i) * Math.PI * 2, r = hwNoise(i + 50) * 47;
        this.oval(ctx, cx + Math.cos(a) * r, 250 + Math.sin(a) * r, 4 + hwNoise(i + 90) * 8);
      }
      this.drawCloud(ctx, hwWrap(VW * 0.72 - 80 - off, VW + 350), 310, 1.6, col, p);
      this.drawCloud(ctx, VW * 0.22 - (off % 250), 205, 1.3, col, p);
      this.style(ctx, col, p, 0.24);
      for (let i = 0; i < 95; i++) {
        const x = hwWrap(hwNoise(i + 800) * VW - this.time * 90, VW);
        const y = hwWrap(hwNoise(i + 900) * 760 + this.time * 430, 760);
        this.poly(ctx, [[x, y], [x - 6, y + 14]]);
      }
    } else if (skyOpt === 3) {
      this.style(ctx, col, p, 0.78, true);
      this.oval(ctx, cx, 265, 70);
      ctx.save();
      ctx.translate(cx, 265); ctx.rotate(-0.32);
      this.oval(ctx, 0, 0, 133, 27);
      this.oval(ctx, 0, 0, 145, 33);
      ctx.restore();
      this.style(ctx, col, p, 0.3);
      for (let i = 0; i < 9; i++) this.poly(ctx, [[cx - 55, 230 + i * 9], [cx + 55, 230 + i * 9]]);
      const cmx = VW - hwWrap(this.time * 75, VW + 300);
      this.poly(ctx, [[cmx, 160], [cmx + 130, 130]]);
      this.oval(ctx, cmx, 160, 2.5, 2.5, true);
    } else {
      for (let i = 0; i < 6; i++) {
        const cyc = hwWrap(this.phase / 4 + i * 0.17, 1);
        const x = hwWrap(hwNoise(i + 400) * VW - off, VW);
        const y = 140 + hwNoise(i + 450) * 230;
        const rad = cyc * 125, grav = cyc * cyc * 75;
        this.style(ctx, col, p, (1 - cyc) * 0.85, true);
        for (let ray = 0; ray < 24; ray++) {
          const a = (ray / 24) * Math.PI * 2;
          this.poly(ctx, [
            [x + Math.cos(a) * rad * 0.75, y + Math.sin(a) * rad * 0.75 + grav],
            [x + Math.cos(a) * rad, y + Math.sin(a) * rad + grav],
          ]);
        }
      }
    }
  }

  drawCloud(ctx, x, y, sc, col, p) {
    ctx.save(); ctx.translate(x, y); ctx.scale(sc, sc);
    this.style(ctx, col, p, 0.24);
    this.poly(ctx, [[-70,15],[-52,15],[-45,0],[-27,0],[-20,-13],[0,-13],[8,-26],[28,-26],[38,-13],[55,-13],[64,0],[85,0],[95,15],[113,15]]);
    this.poly(ctx, [[-47,25],[87,25]]);
    ctx.restore();
  }

  drawVisualizer(ctx, VW, vizOpt, col, bands, dt) {
    ctx.save();
    ctx.strokeStyle = col;
    ctx.fillStyle = col;
    ctx.shadowColor = col;
    ctx.shadowBlur = 4;
    ctx.lineWidth = 1.4;
    if (vizOpt === 1) {
      const count = 48;
      const cell = VW / count;
      const gap = Math.min(2, cell * 0.18);
      for (let i = 0; i < count; i++) {
        const pos = (i / (count - 1)) * 15;
        const b0 = Math.floor(pos), b1 = Math.min(15, b0 + 1), f = pos - b0;
        const v = bands[b0] * (1 - f) + bands[b1] * f;
        const h = Math.max(2, v * 310);
        const left = i * cell, bw = Math.max(1, cell - gap);
        ctx.globalAlpha = 0.2; ctx.fillRect(left, HW_ROAD_TOP - h, bw, h);
        ctx.globalAlpha = 0.78; ctx.strokeRect(left, HW_ROAD_TOP - h, bw, h);
        ctx.fillRect(left, HW_ROAD_TOP - h - 3, bw, 2);
      }
    } else if (vizOpt === 2) {
      const m = Math.min(50, VW * 0.05);
      ctx.globalAlpha = 0.16;
      this.poly(ctx, [[m, 470], [VW - m, 470]]);
      ctx.globalAlpha = 0.88;
      ctx.beginPath();
      const N = 180;
      for (let i = 0; i < N; i++) {
        const u = i / (N - 1);
        const b = bands[Math.floor(u * 15)];
        const b2 = bands[Math.floor(((u * 3) % 1) * 15)];
        const wave = (Math.sin(u * Math.PI * 10 + this.time * 6) * (0.25 + b * 0.75) +
                      Math.sin(u * Math.PI * 24 - this.time * 9) * b2 * 0.35);
        const x = m + u * (VW - m * 2);
        const y = 470 - wave * 135;
        if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
      }
      ctx.stroke();
    } else {
      // Zero-dependency 3D perspective traveling spectral mesh
      this.meshAcc += dt;
      const steps = Math.min(this.meshRows, Math.floor(this.meshAcc * 30));
      if (steps > 0) {
        this.meshAcc %= 1 / 30;
        this.meshHist.copyWithin(0, steps * this.meshCols);
        for (let r = this.meshRows - steps; r < this.meshRows; r++) {
          for (let c = 0; c < this.meshCols; c++) {
            const pos = (c / (this.meshCols - 1)) * 15;
            const b0 = Math.floor(pos), b1 = Math.min(15, b0 + 1), f = pos - b0;
            this.meshHist[r * this.meshCols + c] = bands[b0] * (1 - f) + bands[b1] * f;
          }
        }
      }
      const rows = this.meshRows, cols = this.meshCols;
      const camX = Math.sin(this.time * 0.25) * 1.4;
      const camY = 13.5, camZ = 24;
      const fov = 900;
      const proj = new Array(rows * cols);
      let minY = 900, maxY = 0;
      for (let r = 0; r < rows; r++) {
        const wz = -10 + (r / (rows - 1)) * 20;
        const dz = camZ - wz;
        for (let c = 0; c < cols; c++) {
          const wx = ((c / (cols - 1)) - 0.5) * 32 - camX;
          const wy = this.meshHist[r * cols + c] * 6.8 - camY;
          const sx = VW * 0.5 + (wx / dz) * fov * (VW / 1150);
          const sy = 250 - (wy / dz) * fov * 0.72;
          proj[r * cols + c] = [sx, sy];
          if (sy < minY) minY = sy;
          if (sy > maxY) maxY = sy;
        }
      }
      const fade = ctx.createLinearGradient(0, minY, 0, Math.max(minY + 1, maxY));
      fade.addColorStop(0, 'transparent');
      fade.addColorStop(1, col);
      ctx.strokeStyle = fade;
      ctx.shadowBlur = 0;
      for (let r = 0; r < rows; r++) {
        ctx.globalAlpha = 0.14 + (r / (rows - 1)) * 0.56;
        ctx.beginPath();
        for (let c = 0; c < cols; c++) {
          const [x, y] = proj[r * cols + c];
          if (c === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
        }
        ctx.stroke();
      }
      ctx.globalAlpha = 0.28;
      for (let c = 0; c < cols; c += 2) {
        ctx.beginPath();
        for (let r = 0; r < rows; r++) {
          const [x, y] = proj[r * cols + c];
          if (r === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
        }
        ctx.stroke();
      }
    }
    ctx.restore();
  }

  drawLandscape(ctx, VW, landOpt, col) {
    const p = this.pulses.landscape;
    if (landOpt === 1) {
      for (let d = 0; d < 2; d++) {
        const sp = d === 0 ? 420 : 330;
        const off = this.distance * (d === 0 ? 0.19 : 0.33);
        const start = Math.floor(off / sp) - 2;
        for (let idx = start; idx < start + Math.ceil(VW / sp) + 4; idx++) {
          const x = idx * sp - off;
          const top = (d === 0 ? 335 : 435) + hwNoise(idx + d * 30) * 90;
          const base = HW_ROAD_TOP;
          const pk = [x + sp * 0.58, top], lt = [x - sp * 0.3, base], rt = [x + sp * 1.4, base];
          ctx.fillStyle = d === 0 ? '#0c131a' : '#0a1419';
          ctx.globalAlpha = 1;
          this.poly(ctx, [lt, pk, rt], true, true);
          this.style(ctx, col, p, d === 0 ? 0.27 : 0.58);
          this.poly(ctx, [lt, pk, rt]);
          this.poly(ctx, [pk, [x + sp * 0.48, top + (base - top) * 0.35], [x + sp * 0.76, top + (base - top) * 0.68], [x + sp * 0.65, base]]);
          for (let row = 1; row < 7; row++) {
            const r = row / 7;
            this.poly(ctx, [[pk[0] + (lt[0] - pk[0]) * r, top + (base - top) * r], [pk[0] + (rt[0] - pk[0]) * r, top + (base - top) * r]]);
          }
          for (let colI = 1; colI < 7; colI++) this.poly(ctx, [pk, [lt[0] + ((rt[0] - lt[0]) * colI) / 7, base]]);
        }
      }
    } else if (landOpt === 2) {
      for (let d = 0; d < 2; d++) {
        const sp = 90, off = this.distance * (0.18 + d * 0.18);
        const start = Math.floor(off / sp) - 1;
        for (let idx = start; idx < start + Math.ceil(VW / sp) + 3; idx++) {
          const x = idx * sp - off;
          const h = 75 + hwNoise(idx + d * 140) * 245, y = HW_ROAD_TOP - h;
          const outline = [[x, HW_ROAD_TOP], [x, y], [x + 65, y], [x + 80, y + 13], [x + 80, HW_ROAD_TOP]];
          ctx.globalAlpha = 1; ctx.fillStyle = '#0a1118';
          this.poly(ctx, outline, true, true);
          this.style(ctx, col, p, d ? 0.6 : 0.24);
          this.poly(ctx, outline);
          this.poly(ctx, [[x + 65, y], [x + 65, HW_ROAD_TOP]]);
          if (idx % 3 === 0) this.poly(ctx, [[x + 32, y], [x + 32, y - 28]]);
          for (let row = 1; row < h / 16; row++)
            for (let c = 0; c < 4; c++)
              if (hwNoise(idx * 80 + row * 4 + c) > 0.38) ctx.strokeRect(x + 9 + c * 13, y + row * 16, 5, 7);
        }
      }
    } else if (landOpt === 3) {
      ctx.globalAlpha = 1; ctx.fillStyle = '#0a1419';
      ctx.fillRect(0, 530, VW, HW_ROAD_TOP - 530);
      this.style(ctx, col, p, 0.52);
      this.poly(ctx, [[0, 530], [VW, 530]]);
      for (let row = 0; row < 14; row++) {
        const pts = [];
        const y = 548 + row * 9;
        for (let x = -20; x < VW + 25; x += 14) {
          pts.push([x, y + Math.sin((x + this.distance * 0.4) / (45 + row * 3) + this.time * 1.2) * (2 + row * 0.35)]);
        }
        this.style(ctx, col, p, 0.2 + row * 0.025);
        this.poly(ctx, pts);
      }
      this.style(ctx, col, p, 0.65);
      this.poly(ctx, [[0, 678], [VW * 0.22, 655], [VW * 0.43, 671], [VW * 0.76, 650], [VW, 676]]);
      for (let i = 0; i < 20; i++) {
        const x = hwWrap(hwNoise(i) * VW - this.distance * 0.55, VW);
        const y = 665 + hwNoise(i + 60) * 25;
        this.poly(ctx, [[x, y], [x + 8, y - 2], [x + 15, y]]);
      }
    } else {
      for (let row = 0; row < 20; row++) {
        const pts = [], depth = row / 19;
        for (let x = -10; x < VW + 20; x += 12) {
          const el = Math.sin((x + this.distance * 0.4) / 110 + row * 0.13 + this.phase * 0.09) * 60 +
                     Math.cos((x + this.distance * 0.4) / 210 + row * 0.19) * 40;
          pts.push([x, 445 + depth * (HW_ROAD_TOP - 445) + el * (1 - depth) + p * Math.sin(x / 50) * 12 * (1 - depth)]);
        }
        if (row === 0) {
          ctx.globalAlpha = 1; ctx.fillStyle = '#0a1419';
          this.poly(ctx, [...pts, [VW + 20, HW_ROAD_TOP], [-10, HW_ROAD_TOP]], true, true);
        }
        this.style(ctx, col, p, 0.25 + row / 55);
        this.poly(ctx, pts);
      }
    }
  }

  drawRoad(ctx, VW, cols) {
    ctx.globalAlpha = 1; ctx.fillStyle = '#0a1116';
    ctx.fillRect(0, HW_ROAD_TOP, VW, 900 - HW_ROAD_TOP);
    this.style(ctx, cols.landscape, this.pulses.landscape, 0.48);
    this.poly(ctx, [[0, HW_ROAD_TOP], [VW, HW_ROAD_TOP]]);
    this.style(ctx, cols.landscape, this.pulses.landscape, 0.2);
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
    this.style(ctx, cols.background, this.pulses.background, 0.45);
    this.poly(ctx, [[0, 716], [VW, 716]]);
  }

  drawBackground(ctx, VW, bgOpt, col) {
    const p = this.pulses.background;
    const sp = bgOpt === 1 ? 320 : 240;
    const off = this.distance * 0.8;
    const start = Math.floor(off / sp) - 1;
    for (let idx = start; idx < start + Math.ceil(VW / sp) + 3; idx++) {
      const x = idx * sp - off + hwNoise(idx + 30) * 70;
      const sc = 0.65 + hwNoise(idx + 60) * 0.5;
      ctx.save(); ctx.translate(x, HW_ROAD_TOP); ctx.scale(sc, sc);
      this.style(ctx, col, p, 0.72, true);
      if (bgOpt === 1) this.drawTree(ctx, idx, col, p);
      else if (bgOpt === 2) this.drawCrowd(ctx, idx, col, p);
      else if (bgOpt === 3) this.drawAnimal(ctx, idx, true);
      else this.drawShape(ctx, idx, col, p);
      ctx.restore();
    }
  }

  drawTree(ctx, idx, col, p) {
    const sway = Math.sin(this.time * 0.8 + idx) * 7 + p * 12;
    const k = hwWrap(idx, 4);
    if (k < 2) {
      this.poly(ctx, [[-10,0],[-5,-60],[6+sway/2,-120],[19+sway,-190],[27+sway,-190],[17+sway/2,-119],[7,-60],[3,0]], true);
      for (let y = 20; y < 180; y += 15) this.poly(ctx, [[-6+y/8,-y],[3+y/8,-y-2]]);
      for (const side of [-1, 1]) for (let b = 0; b < 4; b++) {
        const top = -190 + b * 6;
        this.poly(ctx, [[23+sway,-190],[23+sway+side*(40+b*14),top-28+b*13],[23+sway+side*(78+b*12),top-11+b*22],[23+sway+side*(90+b*12),top+16+b*25]]);
      }
      this.poly(ctx, [[23+sway,-190],[32+sway,-225],[49+sway,-240]]);
    } else if (k === 2) {
      this.poly(ctx, [[-6,0],[-6,-62],[6,-62],[6,0]]);
      for (let t = 0; t < 4; t++) {
        const y = -75 - t * 27, br = 58 - t * 10;
        this.poly(ctx, [[-br+sway,y],[sway,y-64],[br+sway,y],[0,y+10]], true);
      }
    } else {
      this.poly(ctx, [[-8,0],[-6,-79],[-25+sway,-115],[-19+sway,-124],[5,-95],[25+sway,-137],[30+sway,-131],[6,-77],[8,0]]);
      for (let l = 0; l < 8; l++) this.oval(ctx, Math.cos(l * 2.4) * 47 + sway, -155 + Math.sin(l * 2.4) * 33, 25, 20);
    }
    this.style(ctx, col, p, 0.45);
    for (let l = 0; l < 3; l++) {
      const fall = hwWrap(this.time * 24 + idx * 50 + l * 58, 220);
      const lx = 20 + sway + Math.sin(fall / 20 + l) * 35, ly = -200 + fall;
      if (ly < 0) this.poly(ctx, [[lx,ly],[lx+4,ly-3],[lx+7,ly+2],[lx,ly]], true);
    }
  }

  drawHuman(ctx, x, y, sc, mode, beatPhase, col, p) {
    ctx.save(); ctx.translate(x, y); ctx.scale(sc, sc);
    const g = Math.sin(beatPhase * Math.PI * 2);
    this.oval(ctx, g * 3, -104, 10, 12);
    if (mode === 2) this.poly(ctx, [[-15,-115],[-12,-124],[10,-124],[16,-113]]);
    this.poly(ctx, [[-6+g*3,-91],[-15,-72],[-9+g*5,-44],[8+g*5,-44],[16,-72],[7+g*3,-91]], true);
    this.poly(ctx, [[-8+g*5,-44],[-18,-20],[-23-g*8,-3],[-34-g*8,0],[-18-g*8,0],[0,-34],[17+g*8,-6],[17+g*8,0],[34+g*8,0]]);
    if (mode === 1) {
      this.poly(ctx, [[-13,-78],[-30,-58],[-40,-84],[-16,-96]]);
      this.poly(ctx, [[15,-78],[30,-51],[38,-50]]);
      this.poly(ctx, [[-17,-99],[-26,-99]]);
      this.style(ctx, col, p, 0.35);
      this.poly(ctx, [[-26,-105],[-32+Math.sin(this.time)*3,-122],[-27,-139]]);
    } else if (mode === 2) {
      this.poly(ctx, [[-14,-78],[-32,-55],[-41,-72]]);
      this.poly(ctx, [[14,-78],[30,-61],[43,-79]]);
      this.poly(ctx, [[-55,-80],[50,-80],[55,-73],[-48,-73]]);
    } else {
      this.poly(ctx, [[-14,-78],[-30-g*8,-66],[-46,-93+g*14]]);
      this.poly(ctx, [[14,-78],[31+g*8,-95],[45,-69-g*12]]);
    }
    ctx.restore();
  }

  drawCrowd(ctx, idx, col, p) {
    const kind = hwWrap(idx, 4);
    if (kind === 3) { this.drawAnimal(ctx, idx, false); return; }
    this.drawHuman(ctx, 0, 0, 0.8, kind, this.phase + idx * 0.3, col, p);
    this.style(ctx, col, p, 0.65, true);
    if (kind === 0) this.drawHuman(ctx, 60, 0, 0.68, 0, this.phase + 0.5, col, p);
    if (kind === 2) {
      this.poly(ctx, [[50,0],[72,-34],[94,0]], true);
      this.poly(ctx, [[64,-18],[80,-18]]);
    }
  }

  drawAnimal(ctx, idx, wild) {
    const kind = hwWrap(idx, 3);
    const wag = Math.sin(this.phase * Math.PI + idx) * 7;
    this.poly(ctx, [[-52,-40],[-35,-53],[16,-49],[32,-72],[44,-68],[56,-47],[36,-43],[20,-27],[-34,-28]], true);
    for (const x of [-36, -20, 10, 24]) this.poly(ctx, [[x,-30],[x+Math.sin(this.time*2+x)*5,-13],[x-5,0],[x+3,0]]);
    this.poly(ctx, [[-47,-40],[-65,-55+wag],[-78,-48+wag]]);
    this.oval(ctx, 43, -60, 1.5, 1.5, true);
    if (wild && kind === 0) {
      for (const s of [0, 10]) this.poly(ctx, [[36+s,-70],[26+s,-94],[15+s,-101],[22+s,-102],[20+s,-113]]);
    } else if (kind === 1) {
      this.poly(ctx, [[29,-69],[28,-83],[40,-72],[45,-84],[49,-67]]);
      for (const y of [-55, -49]) this.poly(ctx, [[46,y],[66,y-3]]);
    } else if (wild) {
      this.poly(ctx, [[-35,-52],[-29,-66],[-5,-70],[7,-53]]);
      this.oval(ctx, -23, -58, 28, 22);
    } else {
      this.poly(ctx, [[30,-69],[23,-60],[30,-49]]);
    }
  }

  drawShape(ctx, idx, col, p) {
    const size = 35 + hwNoise(idx + 80) * 35;
    const morph = (Math.sin(this.phase * 0.35 + idx) + 1) / 2;
    const angle = this.time * 0.3 + idx;
    const pts = [];
    for (let v = 0; v < 48; v++) {
      const th = (v / 48) * Math.PI * 2;
      const sq = size / Math.max(Math.abs(Math.cos(th)), Math.abs(Math.sin(th)));
      const rad = size * (1 - morph) + sq * morph;
      const rip = 1 + Math.sin(th * (3 + hwWrap(idx, 5))) * p * 0.12;
      pts.push([Math.cos(th + angle) * rad * rip, -80 + Math.sin(th + angle) * rad * rip]);
    }
    this.poly(ctx, pts, true);
    this.style(ctx, col, p, 0.25);
    this.poly(ctx, pts.map(([x, y]) => [x * 0.6, (y + 80) * 0.6 - 80]), true);
  }

  drawCharacter(ctx, VW, mainOpt, col) {
    const p = this.pulses.main;
    const bounce = Math.sin(this.phase * Math.PI * 2) * 1.5 - p * 18;
    const size = Math.min(1.15, Math.max(0.56, VW / 1150)) * (1 + p * 0.05);
    ctx.save();
    ctx.translate(VW * (VW < 700 ? 0.5 : 0.58), 760 + bounce);
    ctx.scale(size, size);
    this.style(ctx, col, p, 0.95, true);
    if (mainOpt === 1) this.drawCar(ctx, col, p);
    else if (mainOpt === 2) { ctx.scale(1.5, 1.5); this.drawGroover(ctx, col, p); }
    else if (mainOpt === 3) this.drawHorse(ctx);
    else this.drawBike(ctx, col, p);
    ctx.restore();
  }

  drawGroover(ctx, col, p) {
    const stride = Math.sin(this.phase * Math.PI);
    for (const side of [-1, 1]) {
      const swing = stride * side, lift = Math.max(0, Math.cos(this.phase * Math.PI) * side);
      const fx = swing * 30, fy = -2 - lift * 13, kx = fx * 0.5 + lift * 10, ky = -29 - lift * 5;
      this.style(ctx, col, p, side === -1 ? 0.42 : 0.95, true);
      this.poly(ctx, [[-4,-58],[kx-4,ky],[fx-5,fy-6],[fx-4,fy],[fx+14,fy],[fx+13,fy-4],[fx+2,fy-7],[kx+4,ky],[5,-58]]);
    }
    this.style(ctx, col, p, 0.45, true);
    this.poly(ctx, [[4,-98],[14+stride*16,-79],[23+stride*25,-69]]);
    this.style(ctx, col, p, 0.95, true);
    this.poly(ctx, [[-5,-103],[9,-105],[16,-86],[9,-59],[-7,-57],[-12,-84]], true);
    this.poly(ctx, [[-8,-65],[10,-66]]);
    this.poly(ctx, [[0,-136],[12,-137],[19,-131],[20,-123],[27,-119],[20,-116],[20,-110],[10,-108],[7,-101],[-4,-104],[-9,-118],[-8,-129]], true);
    this.oval(ctx, -2, -121, 5, 7);
    this.oval(ctx, 17, -126, 1.5, 1.5, true);
    this.poly(ctx, [[-4,-96],[-14-stride*15,-80],[-8-stride*27,-63],[-2-stride*27,-66],[-7-stride*15,-82],[2,-94]]);
    this.style(ctx, col, p, 0.22);
    this.poly(ctx, [[-38,7],[40,7]]);
  }

  drawCar(ctx, col, p) {
    const body = [[-206,-43],[-192,-75],[-137,-85],[-84,-129],[25,-135],[100,-85],[173,-76],[211,-52],[206,-22],[162,-17],[138,-26],[-141,-24],[-175,-16],[-207,-22]];
    ctx.fillStyle = '#0a1215'; ctx.globalAlpha = 1;
    this.poly(ctx, body, true, true);
    this.style(ctx, col, p, 0.95, true);
    this.poly(ctx, body, true);
    this.poly(ctx, [[-123,-86],[-75,-123],[19,-128],[77,-87]], true);
    this.poly(ctx, [[-13,-125],[-9,-86]]);
    this.poly(ctx, [[82,-85],[72,-33],[-105,-33],[-117,-83]]);
    this.poly(ctx, [[-206,-53],[202,-53]]);
    this.poly(ctx, [[-195,-68],[-128,-68],[-117,-79],[100,-79],[187,-66]]);
    this.poly(ctx, [[-196,-31],[-157,-31],[-140,-39],[132,-39],[150,-30],[205,-30]]);
    this.poly(ctx, [[-191,-79],[-163,-89],[-133,-89]]);
    for (const x of [-140, 139]) {
      ctx.fillStyle = '#080e13'; ctx.globalAlpha = 1;
      this.oval(ctx, x, -19, 33, 33, true);
      this.style(ctx, col, p, 0.92, true);
      this.oval(ctx, x, -19, 33); this.oval(ctx, x, -19, 25); this.oval(ctx, x, -19, 6);
      for (let s = 0; s < 8; s++) {
        const a = (s / 8) * Math.PI * 2 + this.distance / 24;
        this.poly(ctx, [[x + Math.cos(a) * 8, -19 + Math.sin(a) * 8], [x + Math.cos(a) * 22, -19 + Math.sin(a) * 22]]);
      }
    }
    this.style(ctx, col, p, 0.24 + p * 0.12);
    this.poly(ctx, [[-170,19],[180,19]]);
    this.poly(ctx, [[213,-56],[298+p*35,-71],[294+p*35,-24],[212,-44]], true);
    for (let i = 0; i < 4; i++) {
      const lx = -230 - hwWrap(this.time * 120 + i * 51, 180);
      this.poly(ctx, [[lx, -10 - i * 8], [lx + 23, -10 - i * 8]]);
    }
  }

  drawBike(ctx, col, p) {
    for (const x of [-88, 93]) {
      ctx.fillStyle = '#080e13'; ctx.globalAlpha = 1;
      this.oval(ctx, x, -10, 43, 43, true);
      this.style(ctx, col, p, 0.95, true);
      this.oval(ctx, x, -10, 43); this.oval(ctx, x, -10, 34); this.oval(ctx, x, -10, 5);
      for (let s = 0; s < 12; s++) {
        const a = (s / 12) * Math.PI * 2 + this.distance / 32;
        this.poly(ctx, [[x, -10], [x + Math.cos(a) * 32, -10 + Math.sin(a) * 32]]);
      }
    }
    this.poly(ctx, [[-88,-10],[-46,-71],[32,-69],[-9,-12],[-88,-10],[24,-14],[32,-69],[93,-10]]);
    this.poly(ctx, [[93,-10],[58,-111],[47,-139],[34,-139]]);
    this.poly(ctx, [[-58,-72],[-62,-85],[-14,-85],[6,-77],[41,-80],[45,-101],[20,-113],[-2,-111],[-14,-86]], true);
    this.poly(ctx, [[52,-104],[82,-106],[89,-89],[61,-86]], true);
    this.poly(ctx, [[73,-113],[67,-157],[49,-162],[50,-126]]);
    this.poly(ctx, [[-24,-116],[-49,-85],[-12,-48],[-31,-7],[-13,-7]]);
    this.poly(ctx, [[-22,-167],[-37,-143],[-24,-115],[-1,-117],[6,-147],[-7,-165]], true);
    this.oval(ctx, -8, -182, 17, 17);
    this.poly(ctx, [[-22,-185],[9,-184],[9,-174],[-6,-174]]);
    this.poly(ctx, [[2,-151],[25,-129],[45,-138]]);
    for (let r = 0; r < 5; r++) this.poly(ctx, [[-12, -58 + r * 6], [16, -58 + r * 6]]);
  }

  drawHorse(ctx) {
    const step = Math.sin(this.phase * Math.PI * 2) * 16;
    this.poly(ctx, [[-90,-85],[-72,-113],[-11,-117],[34,-102],[55,-157],[75,-175],[103,-152],[99,-133],[74,-131],[52,-70],[10,-63],[-62,-69]], true);
    this.poly(ctx, [[65,-167],[65,-189],[76,-178],[80,-192],[90,-164]]);
    this.poly(ctx, [[-84,-91],[-112,-95],[-128,-64],[-142,-55]]);
    for (const [x, d] of [[-70,1],[-50,-1],[23,1],[42,-1]]) {
      this.poly(ctx, [[x,-71],[x+step*d,-36],[x+step*d-8,0],[x+step*d+4,0]]);
    }
    this.poly(ctx, [[8,-135],[-4,-112],[21,-88],[7,-55],[22,-53]]);
    this.poly(ctx, [[8,-172],[-4,-149],[8,-135],[26,-136],[32,-156],[22,-172]], true);
    this.oval(ctx, 19, -184, 11, 12);
    this.poly(ctx, [[-3,-194],[5,-196],[10,-207],[28,-207],[35,-195],[45,-194]]);
    this.poly(ctx, [[29,-157],[42,-143],[70,-139],[82,-143]]);
    this.oval(ctx, 88, -156, 1.5, 1.5, true);
  }
}
