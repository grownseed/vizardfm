// Synchronized High-Resolution (1080p/4K) WebGL + Modular Scene Renderer
// Orchestrates all scenes in ./scenes/ + custom GLSL shader + 60x60 TFT preview downsampler

import { VIZ_FLAG, packRgb565 } from './protocol.js';
import { LogoHatEngine } from './scenes/logo.js';
import { drawEyesy } from './scenes/eyesy.js';
import { drawScope } from './scenes/scope.js';
import { drawAtari } from './scenes/atari.js';
import { drawLzx } from './scenes/lzx.js';
import { drawDx7 } from './scenes/dx7.js';
import { HorizonWorldEngine } from './scenes/horizon.js';
import { ZenithWorldEngine } from './scenes/zenith.js';
import { TalkingHeadEngine } from './scenes/talking_head.js';

const PH_RGB = [
  [165, 241, 210], // 0: Mint phosphor
  [129, 201, 207], // 1: Ice blue
  [255, 101, 149], // 2: Hot pink
  [246, 201, 120], // 3: Amber terminal
  [179, 160, 238], // 4: Violet haze
  [224, 229, 221], // 5: Paper white
  [255, 61, 127], // 6: Neon coral
  [0, 240, 255], // 7: Electric cyan
  [200, 255, 46], // 8: Acid lime
  [255, 138, 43], // 9: Tangerine flare
  [255, 216, 59], // 10: Solar yellow
  [217, 102, 255], // 11: Hyper magenta
];
const mkWorldPal = (name, bd, main, bg, mid, viz, far) => {
  const b0 = bd[0], b2 = bd[bd.length - 1];
  const b1 = bd.length >= 3 ? bd[1] : (bd.length === 2 ? [(b0[0] + b2[0]) >> 1, (b0[1] + b2[1]) >> 1, (b0[2] + b2[2]) >> 1] : b0);
  return {
    name,
    stops: [b0, PH_RGB[far], PH_RGB[mid], PH_RGB[bg], PH_RGB[main]],
    world: { bd: [b0, b1, b2], far: PH_RGB[far], mid: PH_RGB[mid], bg: PH_RGB[bg], viz: PH_RGB[viz], main: PH_RGB[main] },
  };
};

export const BUILTIN_PALETTES = [
  { name: 'DX7 Teal/Olive', stops: [[10, 14, 12], [22, 52, 46], [36, 128, 114], [134, 166, 92], [230, 240, 195]] },
  { name: 'P31 Phosphor', stops: [[2, 10, 4], [6, 52, 18], [24, 158, 64], [90, 245, 130], [225, 255, 232]] },
  { name: 'Amber CRT', stops: [[12, 6, 0], [68, 26, 2], [180, 84, 8], [255, 176, 32], [255, 240, 180]] },
  { name: 'Cyber Magenta', stops: [[10, 4, 22], [72, 12, 118], [216, 30, 168], [48, 224, 255], [250, 244, 255]] },
  { name: 'Monochrome', stops: [[0, 0, 0], [56, 56, 56], [136, 136, 136], [210, 210, 210], [255, 255, 255]] },
  { name: 'Miami Sunset', stops: [[18, 6, 34], [168, 24, 118], [255, 74, 110], [255, 190, 64], [100, 248, 255]] },
  { name: 'Acid Rainbow', stops: [[10, 8, 24], [255, 36, 120], [255, 214, 24], [36, 245, 142], [68, 160, 255]] },
  { name: 'Electric Citrus', stops: [[6, 20, 16], [20, 156, 96], [168, 242, 40], [255, 214, 28], [255, 96, 36]] },
  { name: 'Vaporwave', stops: [[16, 10, 36], [120, 64, 230], [255, 105, 210], [92, 236, 255], [255, 244, 185]] },
  { name: 'Solar Flare', stops: [[16, 4, 8], [150, 18, 28], [255, 86, 16], [255, 212, 48], [255, 252, 224]] },
  { name: 'Bioluminescent', stops: [[4, 10, 24], [18, 74, 178], [18, 214, 220], [122, 255, 156], [238, 255, 250]] },
  { name: 'Sakura Pop', stops: [[24, 8, 28], [204, 48, 128], [255, 138, 188], [146, 242, 216], [255, 246, 250]] },
  mkWorldPal('Phosphor Classic', [[0, 0, 0]], 0, 3, 1, 5, 2),
  mkWorldPal('Midnight Neon', [[8, 11, 18]], 2, 4, 1, 0, 3),
  mkWorldPal('Blue Hour', [[16, 44, 70], [23, 61, 72], [8, 11, 18]], 1, 5, 0, 1, 3),
  mkWorldPal('Afterglow', [[53, 20, 36], [105, 46, 40], [22, 16, 26]], 3, 2, 4, 5, 3),
  mkWorldPal('Arcade Dusk', [[39, 27, 60], [32, 57, 76], [11, 21, 24]], 2, 1, 4, 3, 2),
  mkWorldPal('Aurora', [[7, 48, 44], [21, 76, 73], [16, 30, 43]], 0, 1, 0, 5, 4),
  mkWorldPal('Deep Teal', [[9, 35, 41]], 0, 5, 1, 0, 3),
  mkWorldPal('Paper CRT', [[0, 0, 0]], 5, 5, 1, 5, 5),
  mkWorldPal('Miami Vice', [[44, 11, 58], [110, 22, 80], [18, 26, 48]], 6, 7, 11, 10, 9),
  mkWorldPal('Tropical Neon', [[7, 46, 58], [16, 84, 86], [10, 28, 42]], 8, 6, 7, 10, 9),
  mkWorldPal('Acid Candy', [[34, 8, 54], [74, 18, 82], [16, 20, 42]], 8, 11, 7, 6, 10),
  mkWorldPal('Synthwave Gold', [[42, 10, 36], [110, 32, 40], [20, 12, 30]], 10, 9, 6, 7, 11),
  mkWorldPal('Prism Pop', [[20, 16, 56], [36, 44, 92], [14, 20, 36]], 7, 10, 6, 8, 11),
  mkWorldPal('Cyber Citrus', [[10, 36, 28], [24, 66, 40], [9, 20, 24]], 8, 10, 9, 7, 6),
  mkWorldPal('Ultraviolet', [[24, 6, 56], [62, 18, 104], [12, 8, 32]], 11, 7, 6, 8, 10),
  mkWorldPal('Coral Reef', [[10, 44, 68], [22, 82, 96], [28, 24, 48]], 9, 6, 7, 8, 10),
];

export const SCENE_NAMES = [
  'Vizard Hat',
  'EYESY Orbit',
  'Tek P31 Scope',
  'Atari C240',
  'LZX Rasterizer',
  'DX7 Wireframe',
  'Horizon World',
  'Zenith World',
  'Talking Head',
  'Custom GLSL Shader',
];

export const SCENE_PARAM_LABELS = [
  ['Motion', 'Colors', 'Backdrop', 'Style', 'React', 'Speed', 'Gap', 'Scale'],
  ['Shapes', 'Radius', 'Spin', 'Trails', 'Zoom', 'Size', 'Color', 'Morph'],
  ['Freq X', 'Freq Y', 'Phase', 'Persist', 'Drift', 'FM Mod', 'Bloom', 'Grid'],
  ['Width', 'Height', 'Rings', 'Trails', 'Cycle', 'Shape', 'Bold', 'Pulse'],
  ['Warp', 'Lines', 'Poster', 'Key', 'Feedback', 'Scroll', 'Freq', 'Sync'],
  ['Ratio', 'Index', 'Tilt', 'Trails', 'Speed', 'Spread', 'Depth', 'Glow'],
  ['Main', 'BG', 'Landscape', 'Sky', 'Visualizer', 'Speed', 'Opacity', 'Zoom'],
  ['Main', 'BG', 'Tropo', 'Ground', 'Visualizer', 'Speed', 'Opacity', 'Zoom'],
  ['Host', 'Desk', 'Ad Screen', 'Backdrop', 'Atmo', 'Speed', 'Opacity', 'Zoom'],
  ['u_knob1', 'u_knob2', 'u_knob3', 'u_knob4', 'u_knob5', 'u_knob6', 'u_knob7', 'u_knob8'],
];

export const STINGER_DEFS = [
  { name: 'Invert', note: 'F3', key: 'Q' },
  { name: 'Flash', note: 'G3', key: 'W' },
  { name: 'Zoom', note: 'A3', key: 'E' },
  { name: 'Glitch', note: 'B3', key: 'R' },
  { name: 'Spin', note: 'C4', key: 'T' },
  { name: 'Strobe', note: 'D4', key: 'Y' },
  { name: 'Solar', note: 'E4', key: 'U' },
  { name: 'Mosaic', note: 'F4', key: 'I' },
  { name: 'RGB', note: 'G4', key: 'A' },
  { name: 'Mir X', note: 'A4', key: 'S' },
  { name: 'Mir Y', note: 'B4', key: 'D' },
  { name: 'Smear', note: 'C5', key: 'F' },
  { name: 'Noise', note: 'D5', key: 'G' },
  { name: 'Hue', note: 'E5', key: 'H' },
  { name: 'Drop', note: 'F5', key: 'J' },
];

export const DEFAULT_CUSTOM_GLSL = `precision highp float;
uniform vec2 u_res;
uniform float u_time;
uniform float u_rms;
uniform float u_beat;
uniform float u_bands[16];
uniform float u_knob1, u_knob2, u_knob3, u_knob4;
uniform float u_knob5, u_knob6, u_knob7, u_knob8;

void main() {
  vec2 uv = (gl_FragCoord.xy - 0.5 * u_res) / min(u_res.x, u_res.y);
  float r = length(uv);
  float a = atan(uv.y, uv.x);
  int idx = int(clamp(abs(a / 3.14159) * 15.0, 0.0, 15.0));
  float b = 0.0;
  for (int i = 0; i < 16; i++) if (i == idx) b = u_bands[i];
  float rings = sin(r * (14.0 + u_knob1 * 30.0) - u_time * (2.0 + u_knob3 * 5.0) - b * 4.0);
  float glow = smoothstep(0.15, 0.0, abs(rings) - (0.04 + u_beat * 0.14));
  vec3 col = 0.5 + 0.5 * cos(u_time + r * 4.0 + vec3(0.0, 2.09, 4.18) + u_knob2 * 6.28);
  gl_FragColor = vec4(col * (glow + u_rms * 0.25), 1.0);
}`;

const VERT_SRC = `attribute vec2 a_pos;
void main() { gl_Position = vec4(a_pos, 0.0, 1.0); }`;

export function samplePaletteRGB(pal, t) {
  const s = pal.stops;
  const pos = Math.max(0, Math.min(1, t)) * (s.length - 1);
  const i0 = Math.min(s.length - 2, Math.floor(pos));
  const f = pos - i0;
  return [
    (s[i0][0] + (s[i0 + 1][0] - s[i0][0]) * f) | 0,
    (s[i0][1] + (s[i0 + 1][1] - s[i0][1]) * f) | 0,
    (s[i0][2] + (s[i0 + 1][2] - s[i0][2]) * f) | 0,
  ];
}

export function paletteToCss(pal, t, alpha = 1) {
  const [r, g, b] = samplePaletteRGB(pal, t);
  return `rgba(${r},${g},${b},${alpha})`;
}

const rgbCss = (c) => `rgb(${c[0] | 0},${c[1] | 0},${c[2] | 0})`;
const lerpRgb = (a, b, t) => [
  a[0] + (b[0] - a[0]) * t,
  a[1] + (b[1] - a[1]) * t,
  a[2] + (b[2] - a[2]) * t,
];

function buildWorldRgb(pal) {
  if (pal.world) return pal.world;
  return {
    bd: [samplePaletteRGB(pal, 0.08), samplePaletteRGB(pal, 0.04), samplePaletteRGB(pal, 0.0)],
    far: samplePaletteRGB(pal, 0.45),
    mid: samplePaletteRGB(pal, 0.68),
    bg: samplePaletteRGB(pal, 0.80),
    viz: samplePaletteRGB(pal, 0.87),
    main: samplePaletteRGB(pal, 0.98),
  };
}

function cloneWorldRgb(w) {
  return {
    bd: w.bd.map((c) => [...c]),
    far: [...w.far], mid: [...w.mid], bg: [...w.bg], viz: [...w.viz], main: [...w.main],
  };
}

export class VizEngine {
  constructor(canvas) {
    this.canvas = canvas;
    this.ctx = canvas.getContext('2d', { willReadFrequently: false });
    this.glCanvas = document.createElement('canvas');
    this.gl = this.glCanvas.getContext('webgl', { preserveDrawingBuffer: true });
    this.glProg = null;
    this.glError = null;
    this.pvCanvas = document.createElement('canvas');
    this.pvCanvas.width = 60;
    this.pvCanvas.height = 60;
    this.pvCtx = this.pvCanvas.getContext('2d', { willReadFrequently: true });
    this.palettes = BUILTIN_PALETTES.map((p) => ({ name: p.name, world: p.world || null, stops: p.stops.map((c) => [...c]) }));
    this.palTargetIdx = -1;
    this.palFadeT = 1;
    this.palLastSec = 0;
    this.palFromStops = null;
    this.palCurStops = null;
    this.palFromWorld = null;
    this.palCurWorld = null;
    this.frameCount = 0;
    this.lfoPhase = 0;
    this.spinAngle = 0;
    this.smearReady = false;
    this.dprCap = (typeof navigator !== 'undefined' && navigator.hardwareConcurrency > 0 && navigator.hardwareConcurrency <= 4) ? 1 : 2;
    this.slowFrames = 0;
    this.logoHat = new LogoHatEngine();
    this.horizon = new HorizonWorldEngine();
    this.zenith = new ZenithWorldEngine();
    this.talkingHead = new TalkingHeadEngine();
    this.customGlsl = DEFAULT_CUSTOM_GLSL;
    if (this.gl) this.compileCustomShader(this.customGlsl);
    this.resize();
  }

  // Enforce even pixel dimensions (Math.floor(dim / 2) * 2) for H.264 compatibility
  resize() {
    let dpr = Math.min(window.devicePixelRatio || 1, this.dprCap);
    // Cap total 2D canvas pixel budget (~2.5 MP) so HiDPI 4K/5K displays stay smooth on integrated GPUs
    const cssArea = Math.max(1, window.innerWidth * window.innerHeight);
    const maxDpr = Math.sqrt(2560000 / cssArea);
    if (dpr > maxDpr) dpr = Math.max(1, maxDpr);
    const w = Math.max(2, Math.floor((window.innerWidth * dpr) / 2) * 2);
    const h = Math.max(2, Math.floor((window.innerHeight * dpr) / 2) * 2);
    if (this.canvas.width !== w || this.canvas.height !== h) {
      this.canvas.width = w;
      this.canvas.height = h;
      this.glCanvas.width = w;
      this.glCanvas.height = h;
    }
  }

  compileCustomShader(fragSrc) {
    this.customGlsl = fragSrc;
    this.glError = null;
    const gl = this.gl;
    if (!gl) {
      this.glError = 'WebGL unavailable';
      return false;
    }
    const mk = (type, src) => {
      const sh = gl.createShader(type);
      gl.shaderSource(sh, src);
      gl.compileShader(sh);
      if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) {
        const log = gl.getShaderInfoLog(sh);
        gl.deleteShader(sh);
        throw new Error(log || 'Shader compile error');
      }
      return sh;
    };
    try {
      const vs = mk(gl.VERTEX_SHADER, VERT_SRC);
      const fs = mk(gl.FRAGMENT_SHADER, fragSrc);
      const prog = gl.createProgram();
      gl.attachShader(prog, vs);
      gl.attachShader(prog, fs);
      gl.linkProgram(prog);
      if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) {
        throw new Error(gl.getProgramInfoLog(prog) || 'Program link error');
      }
      if (this.glProg) gl.deleteProgram(this.glProg);
      this.glProg = prog;
      const buf = gl.createBuffer();
      gl.bindBuffer(gl.ARRAY_BUFFER, buf);
      gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 1, -1, -1, 1, 1, 1]), gl.STATIC_DRAW);
      const loc = gl.getAttribLocation(prog, 'a_pos');
      gl.enableVertexAttribArray(loc);
      gl.vertexAttribPointer(loc, 2, gl.FLOAT, false, 0, 0);
      return true;
    } catch (err) {
      this.glError = err.message;
      return false;
    }
  }

  render(state, timeSec) {
    if (state.flags & VIZ_FLAG.FREEZE) return;
    const t0 = (this.dprCap > 1 && typeof performance !== 'undefined') ? performance.now() : 0;
    this.frameCount++;
    if (state.flags & VIZ_FLAG.LFO_DRIFT) this.lfoPhase = (this.lfoPhase + 0.03) % (Math.PI * 2);

    const ctx = this.ctx;
    const W = this.canvas.width;
    const H = this.canvas.height;
    const palIdx = state.paletteId % this.palettes.length;
    const targetPal = this.palettes[palIdx];
    const dtPal = this.palLastSec ? Math.min(0.05, Math.max(0.001, timeSec - this.palLastSec)) : 0.016;
    this.palLastSec = timeSec;
    const targetWorld = buildWorldRgb(targetPal);
    if (this.palTargetIdx < 0) {
      this.palTargetIdx = palIdx;
      this.palFadeT = 1;
      this.palFromStops = targetPal.stops.map((c) => [...c]);
      this.palCurStops = targetPal.stops.map((c) => [...c]);
      this.palFromWorld = cloneWorldRgb(targetWorld);
      this.palCurWorld = cloneWorldRgb(targetWorld);
    } else if (palIdx !== this.palTargetIdx) {
      this.palFromStops = this.palCurStops.map((c) => [...c]);
      this.palFromWorld = cloneWorldRgb(this.palCurWorld);
      this.palTargetIdx = palIdx;
      this.palFadeT = 0;
    }
    if (this.palFadeT < 1) {
      this.palFadeT = Math.min(1, this.palFadeT + dtPal / 0.75);
      const s = this.palFadeT * this.palFadeT * (3 - 2 * this.palFadeT);
      this.palCurStops = targetPal.stops.map((c, i) => lerpRgb(this.palFromStops[i] || c, c, s));
      this.palCurWorld = {
        bd: targetWorld.bd.map((c, i) => lerpRgb(this.palFromWorld.bd[i], c, s)),
        far: lerpRgb(this.palFromWorld.far, targetWorld.far, s),
        mid: lerpRgb(this.palFromWorld.mid, targetWorld.mid, s),
        bg: lerpRgb(this.palFromWorld.bg, targetWorld.bg, s),
        viz: lerpRgb(this.palFromWorld.viz, targetWorld.viz, s),
        main: lerpRgb(this.palFromWorld.main, targetWorld.main, s),
      };
    } else {
      this.palCurStops = targetPal.stops;
      this.palCurWorld = targetWorld;
    }
    const pal = {
      name: targetPal.name,
      stops: this.palCurStops,
      worldCss: {
        bd: this.palCurWorld.bd.map(rgbCss),
        far: rgbCss(this.palCurWorld.far),
        mid: rgbCss(this.palCurWorld.mid),
        bg: rgbCss(this.palCurWorld.bg),
        viz: rgbCss(this.palCurWorld.viz),
        main: rgbCss(this.palCurWorld.main),
      },
    };
    const gain = (state.masterGain ?? 128) / 128;
    // IMPORTANT: state.bands is a Uint8Array — Uint8Array.prototype.map() would truncate 0..1 floats to 0!
    const bands = Array.from(state.bands, (b) => Math.min(1, (b / 255) * gain));
    const rms = Math.min(1, (state.rms / 255) * gain);
    const beat = (state.stingers & (1 << 14)) ? 1 : (state.beatPulse / 255);
    const energy = (state.flags & VIZ_FLAG.BEAT_PUNCH) ? Math.min(1, rms + beat * 0.5) : rms;
    const params = state.params.map((p, i) => {
      let v = p / 255;
      if ((state.flags & VIZ_FLAG.LFO_DRIFT) && (i === 0 || i === 2)) {
        v = Math.max(0, Math.min(1, v + Math.sin(this.lfoPhase + i) * 0.12));
      }
      return v;
    });

    const trails = !!(state.flags & VIZ_FLAG.FX_TRAILS) || !!(state.stingers & (1 << 11));

    const palCss = (t, a = 1) => paletteToCss(pal, t, a);
    if (state.sceneId === 9 && this.gl && this.glProg) {
      this.renderCustomGlsl(bands, rms, beat, params, timeSec);
      ctx.drawImage(this.glCanvas, 0, 0, W, H);
    } else if (state.sceneId === 0) {
      this.logoHat.render(ctx, W, H, palCss, state, bands, beat, state.params, timeSec, pal);
    } else if (state.sceneId === 6) {
      this.horizon.render(ctx, W, H, palCss, state, bands, beat, state.params, timeSec, pal);
    } else if (state.sceneId === 7) {
      this.zenith.render(ctx, W, H, palCss, state, bands, beat, state.params, timeSec, pal);
    } else if (state.sceneId === 8) {
      this.talkingHead.render(ctx, W, H, palCss, state, bands, beat, state.params, timeSec, pal);
    } else {
      // Background fade / trails
      if (trails) {
        const fade = Math.max(0.04, 0.25 - params[3] * 0.18);
        ctx.fillStyle = `rgba(0,0,0,${fade})`;
        ctx.fillRect(0, 0, W, H);
      } else {
        ctx.fillStyle = palCss(0, 1);
        ctx.fillRect(0, 0, W, H);
      }

      switch ((state.sceneId - 1) % 5) {
        case 0: drawEyesy(ctx, W, H, palCss, bands, energy, beat, params, timeSec, trails, this.canvas); break;
        case 1: drawScope(ctx, W, H, palCss, bands, energy, beat, params, timeSec); break;
        case 2: drawAtari(ctx, W, H, palCss, bands, energy, beat, params, timeSec); break;
        case 3: drawLzx(ctx, W, H, pal, bands, energy, beat, params, timeSec, trails); break;
        case 4: drawDx7(ctx, W, H, palCss, bands, energy, beat, params, timeSec); break;
      }
    }

    // Symmetry (Off / 2-way / 4-way)
    const sym = (state.flags & VIZ_FLAG.SYM_MASK) >> VIZ_FLAG.SYM_SHIFT;
    if (sym >= 1) {
      ctx.save();
      ctx.translate(W, 0);
      ctx.scale(-1, 1);
      ctx.drawImage(this.canvas, 0, 0, W / 2, H, 0, 0, W / 2, H);
      ctx.restore();
    }
    if (sym === 2) {
      ctx.save();
      ctx.translate(0, H);
      ctx.scale(1, -1);
      ctx.drawImage(this.canvas, 0, 0, W, H / 2, 0, 0, W, H / 2);
      ctx.restore();
    }

    // Momentary VJ Stingers (upper 15 keys)
    this.applyStingers(ctx, W, H, pal, state.stingers);

    // Auto-step down DPR on weak GPUs if frame render consistently exceeds 26ms
    if (t0) {
      if (performance.now() - t0 > 26) {
        if (++this.slowFrames >= 20) { this.dprCap = 1; this.slowFrames = 0; this.resize(); }
      } else if (this.slowFrames > 0) {
        this.slowFrames--;
      }
    }
  }

  renderCustomGlsl(bands, rms, beat, params, timeSec) {
    const gl = this.gl;
    gl.viewport(0, 0, this.glCanvas.width, this.glCanvas.height);
    gl.useProgram(this.glProg);
    const u = (name) => gl.getUniformLocation(this.glProg, name);
    gl.uniform2f(u('u_res'), this.glCanvas.width, this.glCanvas.height);
    gl.uniform1f(u('u_time'), timeSec);
    gl.uniform1f(u('u_rms'), rms);
    gl.uniform1f(u('u_beat'), beat);
    gl.uniform1fv(u('u_bands'), new Float32Array(bands));
    for (let i = 0; i < 8; i++) gl.uniform1f(u(`u_knob${i + 1}`), params[i]);
    gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
  }

  ensureScratch(key, W, H) {
    let c = this[key];
    if (!c) { c = document.createElement('canvas'); this[key] = c; this[key + 'Ctx'] = c.getContext('2d'); }
    if (c.width !== W || c.height !== H) { c.width = W; c.height = H; }
    return this[key + 'Ctx'];
  }

  applyStingers(ctx, W, H, pal, mask) {
    if (!(mask & (1 << 11))) this.smearReady = false;
    if (!(mask & (1 << 4))) this.spinAngle = 0;
    if (!mask) return;
    if (mask & (1 << 11)) { // 12: Max trail feedback smear (works on all scenes incl. Horizon World)
      const sctx = this.ensureScratch('smearCanvas', W, H);
      if (this.smearReady) {
        ctx.save();
        ctx.globalAlpha = 0.86;
        const z = 0.006;
        ctx.drawImage(this.smearCanvas, W * z, H * z, W * (1 - z * 2), H * (1 - z * 2), 0, 0, W, H);
        ctx.restore();
      }
      sctx.globalCompositeOperation = 'copy';
      sctx.drawImage(this.canvas, 0, 0);
      this.smearReady = true;
    }
    if (mask & (1 << 2)) { // 3: Radial zoom burst
      ctx.drawImage(this.canvas, W * 0.04, H * 0.04, W * 0.92, H * 0.92, 0, 0, W, H);
    }
    if (mask & (1 << 3)) { // 4: Scanline tear glitch
      for (let i = 0; i < 12; i++) {
        const y = Math.random() * H;
        const h = 4 + Math.random() * 18;
        const dx = (Math.random() - 0.5) * 60;
        ctx.drawImage(this.canvas, 0, y, W, h, dx, y, W, h);
      }
    }
    if (mask & (1 << 4)) { // 5: Continuous 360-degree camera spin while held
      this.spinAngle = (this.spinAngle + 0.14) % (Math.PI * 2);
      const fctx = this.ensureScratch('fxCanvas', W, H);
      fctx.globalCompositeOperation = 'copy';
      fctx.drawImage(this.canvas, 0, 0);
      ctx.save();
      ctx.fillStyle = '#000';
      ctx.fillRect(0, 0, W, H);
      ctx.translate(W * 0.5, H * 0.5);
      ctx.rotate(this.spinAngle);
      ctx.drawImage(this.fxCanvas, -W * 0.5, -H * 0.5);
      ctx.restore();
    }
    if (mask & (1 << 7)) { // 8: 4x4 mosaic pixelate
      const mw = Math.max(16, (W / 16) | 0), mh = Math.max(16, (H / 16) | 0);
      this.pvCtx.drawImage(this.canvas, 0, 0, Math.min(60, mw), Math.min(60, mh));
      ctx.save();
      ctx.imageSmoothingEnabled = false;
      ctx.drawImage(this.pvCanvas, 0, 0, Math.min(60, mw), Math.min(60, mh), 0, 0, W, H);
      ctx.restore();
    }
    if (mask & (1 << 8)) { // 9: True RGB chromatic channel split (-R / G / +B)
      const fctx = this.ensureScratch('fxCanvas', W, H);
      const cctx = this.ensureScratch('chCanvas', W, H);
      const off = Math.max(6, Math.round(W * 0.01));
      fctx.globalCompositeOperation = 'copy';
      fctx.drawImage(this.canvas, 0, 0);
      ctx.save();
      ctx.globalCompositeOperation = 'source-over';
      ctx.fillStyle = '#000';
      ctx.fillRect(0, 0, W, H);
      ctx.globalCompositeOperation = 'lighter';
      for (const [col, dx] of [['#ff0000', -off], ['#00ff00', 0], ['#0000ff', off]]) {
        cctx.globalCompositeOperation = 'copy';
        cctx.drawImage(this.fxCanvas, 0, 0);
        cctx.globalCompositeOperation = 'multiply';
        cctx.fillStyle = col;
        cctx.fillRect(0, 0, W, H);
        ctx.drawImage(this.chCanvas, dx, 0);
      }
      ctx.restore();
    }
    if (mask & (1 << 9)) { // 10: Momentary Mirror X
      ctx.save(); ctx.translate(W, 0); ctx.scale(-1, 1);
      ctx.drawImage(this.canvas, 0, 0, W / 2, H, 0, 0, W / 2, H);
      ctx.restore();
    }
    if (mask & (1 << 10)) { // 11: Momentary Mirror Y
      ctx.save(); ctx.translate(0, H); ctx.scale(1, -1);
      ctx.drawImage(this.canvas, 0, 0, W, H / 2, 0, 0, W, H / 2);
      ctx.restore();
    }
    if (mask & (1 << 6)) { // 7: Solarize fold (exact FM-1 behavior: dark pixels untouched, bright pixels invert)
      const img = ctx.getImageData(0, 0, W, H);
      const d = img.data;
      for (let i = 0; i < d.length; i += 4) {
        if (d[i + 1] > 127 || (d[i] + (d[i + 1] << 1) + d[i + 2]) > 512) {
          d[i] ^= 255; d[i + 1] ^= 255; d[i + 2] ^= 255;
        }
      }
      ctx.putImageData(img, 0, 0);
    }
    if (mask & (1 << 13)) { // 14: Fast palette hue rotate
      ctx.save(); ctx.globalCompositeOperation = 'hue';
      ctx.fillStyle = `hsl(${(this.frameCount * 24) % 360},90%,55%)`; ctx.fillRect(0, 0, W, H);
      ctx.restore();
    }
    if (mask & (1 << 0)) { // 1: Color invert
      ctx.save(); ctx.globalCompositeOperation = 'difference'; ctx.fillStyle = '#fff'; ctx.fillRect(0, 0, W, H); ctx.restore();
    }
    if (mask & (1 << 1)) { // 2: Phosphor flash
      ctx.fillStyle = paletteToCss(pal, 1, 0.55); ctx.fillRect(0, 0, W, H);
    }
    if (mask & (1 << 12)) { // 13: CRT white noise static
      ctx.fillStyle = 'rgba(255,255,255,0.22)';
      for (let i = 0; i < 90; i++) {
        ctx.fillRect(Math.random() * W, Math.random() * H, 18 + Math.random() * 64, 2);
      }
    }
    if ((mask & (1 << 5)) && (this.frameCount & 2)) { // 6: Strobe blackout
      ctx.fillStyle = '#000'; ctx.fillRect(0, 0, W, H);
    }
  }

  // Downsample #viz-canvas -> 60x60 16-color indexed RGB565 frame for FM-1 (B) TFT preview
  captureIndexedPreview() {
    this.pvCtx.drawImage(this.canvas, 0, 0, 60, 60);
    const img = this.pvCtx.getImageData(0, 0, 60, 60).data;
    const pal = new Uint16Array(16);
    const idx = new Uint8Array(3600);
    // 16-entry quantized 2x2x4-ish adaptive ramp derived from active luminance & chroma buckets
    for (let i = 0; i < 16; i++) {
      const r = ((i & 3) * 85);
      const g = (((i >> 2) & 3) * 85);
      const b = (((i & 1) + ((i >> 2) & 1)) * 127);
      pal[i] = packRgb565(r, g, b);
    }
    for (let p = 0; p < 3600; p++) {
      const r = img[p * 4] >> 6;
      const g = img[p * 4 + 1] >> 6;
      idx[p] = ((g & 3) << 2) | (r & 3);
    }
    return { width: 60, height: 60, paletteRgb565: pal, indices: idx };
  }
}
