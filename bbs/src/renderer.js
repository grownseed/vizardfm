// Synchronized High-Resolution (1080p/4K) WebGL + Custom GLSL/Canvas2D Renderer
// Mirrors all 5 C scenes + custom browser shaders + 60x60 indexed preview downsampler

import { VIZ_FLAG, packRgb565 } from './protocol.js';
import { HorizonWorldEngine } from './fmviz_world.js';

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
];

export const SCENE_NAMES = [
  'EYESY Orbit',
  'Tek P31 Scope',
  'Atari C240',
  'LZX Rasterizer',
  'DX7 Wireframe',
  'Horizon World',
  'Custom GLSL Shader',
];

export const SCENE_PARAM_LABELS = [
  ['Shapes', 'Radius', 'Spin', 'Trails', 'Zoom', 'Size', 'Color', 'Morph'],
  ['Freq X', 'Freq Y', 'Phase', 'Persist', 'Drift', 'FM Mod', 'Bloom', 'Grid'],
  ['Width', 'Height', 'Rings', 'Trails', 'Cycle', 'Shape', 'Bold', 'Pulse'],
  ['Warp', 'Lines', 'Poster', 'Key', 'Feedback', 'Scroll', 'Freq', 'Sync'],
  ['Ratio', 'Index', 'Tilt', 'Trails', 'Speed', 'Spread', 'Depth', 'Glow'],
  ['Main', 'BG', 'Landscape', 'Sky', 'Visualizer', 'Speed', 'Opacity', 'Theme'],
  ['u_knob1', 'u_knob2', 'u_knob3', 'u_knob4', 'u_knob5', 'u_knob6', 'u_knob7', 'u_knob8'],
];

export const STINGER_DEFS = [
  { name: 'Invert', note: 'F4', key: 'Q' },
  { name: 'Flash', note: 'F#4', key: 'W' },
  { name: 'Zoom', note: 'G4', key: 'E' },
  { name: 'Glitch', note: 'G#4', key: 'R' },
  { name: 'Spin', note: 'A4', key: 'T' },
  { name: 'Strobe', note: 'A#4', key: 'Y' },
  { name: 'Solar', note: 'B4', key: 'U' },
  { name: 'Mosaic', note: 'C5', key: 'I' },
  { name: 'RGB', note: 'C#5', key: 'A' },
  { name: 'Mir X', note: 'D5', key: 'S' },
  { name: 'Mir Y', note: 'D#5', key: 'D' },
  { name: 'Smear', note: 'E5', key: 'F' },
  { name: 'Noise', note: 'F5', key: 'G' },
  { name: 'Hue', note: 'F#5', key: 'H' },
  { name: 'Drop', note: 'G5', key: 'J' },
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
    this.palettes = BUILTIN_PALETTES.map((p) => ({ name: p.name, stops: p.stops.map((c) => [...c]) }));
    this.frameCount = 0;
    this.lfoPhase = 0;
    this.horizon = new HorizonWorldEngine();
    this.customGlsl = DEFAULT_CUSTOM_GLSL;
    if (this.gl) this.compileCustomShader(this.customGlsl);
    this.resize();
  }

  // Enforce even pixel dimensions (Math.floor(dim / 2) * 2) for H.264 compatibility
  resize() {
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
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
    this.frameCount++;
    if (state.flags & VIZ_FLAG.LFO_DRIFT) this.lfoPhase = (this.lfoPhase + 0.03) % (Math.PI * 2);

    const ctx = this.ctx;
    const W = this.canvas.width;
    const H = this.canvas.height;
    const pal = this.palettes[state.paletteId % this.palettes.length];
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

    if (state.sceneId === 6 && this.gl && this.glProg) {
      this.renderCustomGlsl(bands, rms, beat, params, timeSec);
      ctx.drawImage(this.glCanvas, 0, 0, W, H);
    } else if (state.sceneId === 5) {
      this.horizon.render(ctx, W, H, (t) => paletteToCss(pal, t, 1), state, bands, beat, state.params, timeSec);
    } else {
      // Background fade / trails
      if (trails) {
        const fade = Math.max(0.04, 0.25 - params[3] * 0.18);
        ctx.fillStyle = `rgba(0,0,0,${fade})`;
        ctx.fillRect(0, 0, W, H);
      } else {
        ctx.fillStyle = paletteToCss(pal, 0, 1);
        ctx.fillRect(0, 0, W, H);
      }

      switch (state.sceneId % 5) {
        case 0: this.drawEyesy(ctx, W, H, pal, bands, energy, beat, params, timeSec, trails); break;
        case 1: this.drawScope(ctx, W, H, pal, bands, energy, beat, params, timeSec); break;
        case 2: this.drawAtari(ctx, W, H, pal, bands, energy, beat, params, timeSec); break;
        case 3: this.drawLzx(ctx, W, H, pal, bands, energy, beat, params, timeSec); break;
        case 4: this.drawDx7(ctx, W, H, pal, bands, energy, beat, params, timeSec); break;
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

  drawEyesy(ctx, W, H, pal, bands, energy, beat, p, t, trails) {
    const cx = W / 2, cy = H / 2, S = Math.min(W, H);
    if (trails && p[4] > 0.05) {
      // Subtle feedback zoom burst driven by K5 (Zoom) and music energy
      const z = 0.006 + p[4] * 0.022 + energy * 0.015;
      ctx.save();
      ctx.globalAlpha = 0.88;
      ctx.drawImage(this.canvas, W * z, H * z, W * (1 - z * 2), H * (1 - z * 2), 0, 0, W, H);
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
      const col = paletteToCss(pal, (i / count + p[6] + b * 0.45) % 1, 0.96);
      ctx.strokeStyle = col;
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
        ctx.fillStyle = paletteToCss(pal, (i / count + 0.5) % 1, 0.22 + b * 0.35);
        ctx.fill();
      }
    }
    // Center energy core + connecting polygon web
    const coreR = S * (0.02 + energy * 0.08 + beat * 0.04);
    ctx.strokeStyle = paletteToCss(pal, 0.92, 0.85);
    ctx.beginPath(); ctx.arc(cx, cy, coreR, 0, Math.PI * 2); ctx.stroke();
    ctx.beginPath();
    pts.forEach(([x, y], i) => (i === 0 ? ctx.moveTo(x, y) : ctx.lineTo(x, y)));
    ctx.closePath();
    ctx.strokeStyle = paletteToCss(pal, 0.72 + energy * 0.25, 0.72);
    ctx.stroke();
  }

  drawScope(ctx, W, H, pal, bands, energy, beat, p, t) {
    const cx = W / 2, cy = H / 2, S = Math.min(W, H);
    // Subtle CRT graticule
    ctx.strokeStyle = paletteToCss(pal, 0.28, 0.25);
    ctx.lineWidth = 1;
    const step = S / 10;
    for (let x = cx % step; x < W; x += step) {
      ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, H); ctx.stroke();
    }
    for (let y = cy % step; y < H; y += step) {
      ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(W, y); ctx.stroke();
    }

    const fx = 1 + Math.floor(p[0] * 7);
    const fy = 1 + Math.floor(p[1] * 7);
    const ph = p[2] * Math.PI * 2 + t * (0.6 + p[4] * 3.0);
    const amp = S * (0.2 + energy * 0.26);

    ctx.save();
    ctx.shadowBlur = 14 + p[6] * 24;
    ctx.shadowColor = paletteToCss(pal, 0.85, 0.9);
    ctx.strokeStyle = paletteToCss(pal, 0.96, 1);
    ctx.lineWidth = Math.max(2, S * 0.0045 + beat * 2);
    ctx.beginPath();
    const N = 240;
    for (let i = 0; i <= N; i++) {
      const u = (i / N) * Math.PI * 2;
      const bLo = bands[i & 7], bHi = bands[8 + (i & 7)];
      const x = cx + Math.sin(u * fx + ph + bLo * p[5] * 2.5) * amp;
      const y = cy + Math.sin(u * fy + bHi * p[5] * 2.5) * amp;
      if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    }
    ctx.stroke();
    ctx.restore();
  }

  drawAtari(ctx, W, H, pal, bands, energy, beat, p, t) {
    const cx = W / 2, cy = H / 2, S = Math.min(W, H);
    const ax = 0.5 + p[0], ay = 0.5 + p[1];
    const rings = 6 + Math.floor(p[2] * 8);
    ctx.lineWidth = Math.max(2, S * (0.005 + p[6] * 0.008));

    const satOff = S * (0.14 + energy * 0.18);
    const satR = S * (0.04 + bands[12] * 0.09);
    ctx.strokeStyle = paletteToCss(pal, (0.5 + t * 0.2) % 1, 0.9);
    for (const [dx, dy] of [[-1, -1], [1, -1], [-1, 1], [1, 1]]) {
      const sx = cx + dx * satOff, sy = cy + dy * satOff;
      ctx.beginPath();
      ctx.moveTo(sx, sy - satR); ctx.lineTo(sx + satR, sy); ctx.lineTo(sx, sy + satR); ctx.lineTo(sx - satR, sy);
      ctx.closePath(); ctx.stroke();
    }

    for (let i = 0; i < rings; i++) {
      const b = bands[Math.floor((i * 16) / rings)];
      const r = S * (0.04 + (i / rings) * 0.42 + b * 0.08 + beat * 0.04);
      const rx = r * ax, ry = r * ay;
      ctx.strokeStyle = paletteToCss(pal, (i / rings + t * (0.2 + p[4]) + b * 0.3) % 1, 0.95);
      ctx.beginPath();
      if ((i & 1) === 0 || p[5] < 0.5) {
        ctx.moveTo(cx, cy - ry); ctx.lineTo(cx + rx, cy); ctx.lineTo(cx, cy + ry); ctx.lineTo(cx - rx, cy);
        ctx.closePath();
      } else {
        ctx.ellipse(cx, cy, rx, ry, 0, 0, Math.PI * 2);
      }
      ctx.stroke();
    }
  }

  drawLzx(ctx, W, H, pal, bands, energy, beat, p, t) {
    const rows = 48;
    const rh = Math.ceil(H / rows);
    const warp = (0.02 + p[0] * 0.2) * W;
    const vfreq = 0.12 + p[1] * 0.45;
    const poster = 3 + Math.floor(p[2] * 7);
    for (let y = 0; y < rows; y++) {
      const b = bands[Math.floor((y * 16) / rows)];
      const shift = Math.sin(y * vfreq + t * (2 + p[5] * 6)) * warp * (0.4 + b);
      const segs = 12;
      const sw = Math.ceil(W / segs);
      for (let x = 0; x < segs; x++) {
        const phase = ((x / segs) * (1 + p[6] * 3) + y / rows + t * 0.4 + shift / W) % 1;
        const tri = phase < 0.5 ? phase * 2 : (1 - phase) * 2;
        const luma = Math.min(1, tri * 0.65 + b * 0.45 + energy * 0.2);
        const quant = Math.floor(luma * poster) / poster;
        ctx.fillStyle = paletteToCss(pal, quant, 0.9);
        const tear = (beat > 0.55 && (y & 1)) ? beat * 40 : 0;
        ctx.fillRect(x * sw + tear, y * rh, sw + 2, rh + 1);
      }
    }
  }

  drawDx7(ctx, W, H, pal, bands, energy, beat, p, t) {
    const cx = W / 2, S = Math.min(W, H);
    // Perspective horizon grid
    const horizon = H * 0.72;
    ctx.strokeStyle = paletteToCss(pal, 0.3, 0.35);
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
    ctx.shadowBlur = p[7] * 16;
    for (let z = slices - 1; z >= 0; z--) {
      const b = bands[(z * 2) & 15];
      const depth = 1 - z * 0.085;
      const baseY = H * 0.66 - z * (H * spread) + tilt * (z / slices);
      const strokeCol = paletteToCss(pal, 0.95 - z * 0.08, 0.92);
      ctx.strokeStyle = strokeCol;
      ctx.shadowColor = strokeCol;
      ctx.lineWidth = Math.max(1.5, (1 - z / slices) * (2.6 + p[7] * 1.4));
      ctx.beginPath();
      for (let i = 0; i < pts; i++) {
        const u = (i / (pts - 1)) * Math.PI * 4 + t * (1 + p[4] * 4) + z * 0.4;
        const fm = Math.sin(u + Math.sin(u * ratio) * modIdx);
        const x = cx + ((i / (pts - 1) - 0.5) * W * 0.85) * depth;
        const y = baseY - fm * (H * (0.04 + b * 0.12 + energy * 0.04) * depthGain) * depth;
        if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
      }
      ctx.stroke();
    }
    ctx.restore();
  }

  applyStingers(ctx, W, H, pal, mask) {
    if (!mask) return;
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
    if (mask & (1 << 4)) { // 5: Camera spin 180
      ctx.save(); ctx.translate(W, H); ctx.scale(-1, -1); ctx.drawImage(this.canvas, 0, 0); ctx.restore();
    }
    if (mask & (1 << 7)) { // 8: 4x4 mosaic pixelate
      const mw = Math.max(16, (W / 16) | 0), mh = Math.max(16, (H / 16) | 0);
      this.pvCtx.drawImage(this.canvas, 0, 0, Math.min(60, mw), Math.min(60, mh));
      ctx.save();
      ctx.imageSmoothingEnabled = false;
      ctx.drawImage(this.pvCanvas, 0, 0, Math.min(60, mw), Math.min(60, mh), 0, 0, W, H);
      ctx.restore();
    }
    if (mask & (1 << 8)) { // 9: RGB chromatic split
      ctx.save();
      ctx.globalCompositeOperation = 'lighter';
      ctx.globalAlpha = 0.45;
      ctx.drawImage(this.canvas, -10, 0);
      ctx.drawImage(this.canvas, 10, 0);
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
    if (mask & (1 << 6)) { // 7: Solarize fold
      ctx.save(); ctx.globalCompositeOperation = 'exclusion';
      ctx.fillStyle = paletteToCss(pal, 0.75, 0.85); ctx.fillRect(0, 0, W, H);
      ctx.restore();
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
