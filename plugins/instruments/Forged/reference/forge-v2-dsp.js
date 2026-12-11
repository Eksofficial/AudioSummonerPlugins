function DSP() {
  "use strict";
  // FORGE v2: cinematic sound design synth. Every sound is synthesized; no samples.
  // Generators: Whoosh (aeroacoustic core + designed air, zing and thrum layers), Impact (crack, flams,
  // dense modal body, FM metal, thump, sub drop, boom and crackle, debris), Braam (lip-scooped supersaw
  // brass with FM growl, blat and screech), Sweep (riser / downer / reverse suck / Shepard).
  // Every voice can be driven into its own saturation ("Grit"). Output is stereo, quad or 5.1 with
  // per-layer angle, spread and motion paths, a surround FDN hall, a 3-band "Smash" compressor, glue
  // compressor, drive and a look-ahead limiter. Triggers carry a seed: the same seed renders the same sound.
  const TAU = Math.PI * 2, CR = 16, BLK = 128, DEG = Math.PI / 180;
  const clamp = (x, a, b) => x < a ? a : x > b ? b : x;
  const mtof = m => 440 * Math.pow(2, (m - 69) / 12);
  const sstep = x => { x = clamp(x, 0, 1); return x * x * (3 - 2 * x); };
  const dec = (t, sr) => Math.exp(-6.9 / (Math.max(0.002, t) * sr));

  function RNG(seed) {
    let s = seed >>> 0;
    return () => { s = (s + 0x6D2B79F5) >>> 0; let t = s; t = Math.imul(t ^ (t >>> 15), t | 1); t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
  }
  // asymmetric saturation that turns into odd-harmonic folding when pushed
  function sat(x, a) {
    if (a < 0.005) return x;
    const g = 1 + a * a * 22, b = 0.3 * a;
    let y = Math.tanh(g * x + b) - Math.tanh(b);
    if (a > 0.5) { const f = (a - 0.5) * 2; y += f * 0.4 * Math.sin(3.1 * y); }
    return y * (1.15 / (1 + a * 0.9));
  }

  class SVF {
    constructor() { this.ic1 = 0; this.ic2 = 0; this.a1 = 1; this.a2 = 0; this.a3 = 0; this.k = 1; }
    set(sr, f, q) { const g = Math.tan(Math.PI * clamp(f, 10, sr * 0.48) / sr); this.k = 1 / q; this.a1 = 1 / (1 + g * (g + this.k)); this.a2 = g * this.a1; this.a3 = g * this.a2; return this; }
    tick(v0) { const v3 = v0 - this.ic2, v1 = this.a1 * this.ic1 + this.a2 * v3, v2 = this.ic2 + this.a2 * this.ic1 + this.a3 * v3; this.ic1 = 2 * v1 - this.ic1; this.ic2 = 2 * v2 - this.ic2; this.v1 = v1; this.v2 = v2; }
    bp(x) { this.tick(x); return this.k * this.v1; }
    lp(x) { this.tick(x); return this.v2; }
    hp(x) { this.tick(x); return x - this.k * this.v1 - this.v2; }
  }
  class Biq {
    constructor() { this.b0 = 1; this.b1 = 0; this.b2 = 0; this.a1 = 0; this.a2 = 0; this.z1 = 0; this.z2 = 0; }
    hp(sr, f, q) { const w = TAU * clamp(f, 10, sr * 0.45) / sr, c = Math.cos(w), a = Math.sin(w) / (2 * q), n = 1 / (1 + a); this.b0 = (1 + c) / 2 * n; this.b1 = -(1 + c) * n; this.b2 = this.b0; this.a1 = -2 * c * n; this.a2 = (1 - a) * n; return this; }
    lp(sr, f, q) { const w = TAU * clamp(f, 10, sr * 0.45) / sr, c = Math.cos(w), a = Math.sin(w) / (2 * q), n = 1 / (1 + a); this.b0 = (1 - c) / 2 * n; this.b1 = (1 - c) * n; this.b2 = this.b0; this.a1 = -2 * c * n; this.a2 = (1 - a) * n; return this; }
    run(x) { const y = this.b0 * x + this.z1; this.z1 = this.b1 * x - this.a1 * y + this.z2; this.z2 = this.b2 * x - this.a2 * y; return y; }
  }
  function blep(t, dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1; }
    if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
    return 0;
  }
  class Ring {   // re-triggerable two-pole resonator (debris, chain links)
    constructor() { this.c = 0; this.r2 = 0; this.y1 = 0; this.y2 = 0; this.side = 0; }
    hit(sr, f, t60, amp, side) { const w = TAU * clamp(f, 20, sr * 0.45) / sr, r = Math.exp(-6.9 / (Math.max(0.003, t60) * sr)); this.c = 2 * r * Math.cos(w); this.r2 = r * r; this.y2 = this.y1; this.y1 += amp * Math.sin(w); this.side = side; }
    run() { const y = this.c * this.y1 - this.r2 * this.y2; this.y2 = this.y1; this.y1 = y; return y; }
  }
  class Bank {   // modal bank driven by one exciter
    constructor(sr) { this.sr = sr; this.c = []; this.r2 = []; this.g = []; }
    add(f, amp, t60) { if (f < 20 || f > this.sr * 0.45) return; const w = TAU * f / this.sr, r = Math.exp(-6.9 / (Math.max(0.005, t60) * this.sr)); this.c.push(2 * r * Math.cos(w)); this.r2.push(r * r); this.g.push(amp * Math.sin(w)); }
    done() { this.n = this.c.length; this.c = Float64Array.from(this.c); this.r2 = Float64Array.from(this.r2); this.g = Float64Array.from(this.g); this.y1 = new Float64Array(this.n); this.y2 = new Float64Array(this.n); return this; }
    run(x) { const c = this.c, r2 = this.r2, g = this.g, y1 = this.y1, y2 = this.y2; let s = 0; for (let k = 0; k < this.n; k++) { const y = c[k] * y1[k] - r2[k] * y2[k] + g[k] * x; y2[k] = y1[k]; y1[k] = y; s += y; } return s; }
  }
  class Comb {
    constructor(n) { this.b = new Float32Array(Math.max(2, n)); this.i = 0; this.s = 0; }
    run(x, fb, d) { const y = this.b[this.i]; this.s = y * (1 - d) + this.s * d; this.b[this.i] = x + this.s * fb; if (++this.i >= this.b.length) this.i = 0; return y; }
  }
  class Delay {  // fractional delay line (flangers, swept combs)
    constructor(n) { let N = 2; while (N < n) N <<= 1; this.b = new Float32Array(N); this.m = N - 1; this.w = 0; }
    rd(D) { const p = this.w - D, i = Math.floor(p), f = p - i, a = this.b[i & this.m]; return a + (this.b[(i + 1) & this.m] - a) * f; }
    wr(x) { this.b[this.w & this.m] = x; this.w++; }
  }
  class AP {
    constructor(n) { this.b = new Float32Array(Math.max(2, n)); this.i = 0; }
    run(x, g) { const b = this.b[this.i], y = b - g * x; this.b[this.i] = x + g * y; if (++this.i >= this.b.length) this.i = 0; return y; }
  }

  // ---------- speaker layouts and panning ----------
  // Channel order follows WAV/SMPTE: stereo L R; quad L R Ls Rs; 5.1 L R C LFE Ls Rs.
  const FMT = [
    { name: "Stereo", n: 2, az: [-30, 30], lfe: -1, names: ["L", "R"] },
    { name: "Quad", n: 4, az: [-45, 45, -135, 135], lfe: -1, names: ["L", "R", "Ls", "Rs"] },
    { name: "5.1", n: 6, az: [-30, 30, 0, null, -110, 110], lfe: 3, names: ["L", "R", "C", "LFE", "Ls", "Rs"] }
  ];
  for (const f of FMT) {
    f.ring = f.az.map((a, i) => [a, i]).filter(x => x[0] != null).sort((a, b) => a[0] - b[0]);
    f.main = f.ring.length;
  }
  const wrap = a => { a = ((a + 180) % 360 + 360) % 360 - 180; return a; };
  // constant-power pairwise panning on the speaker ring, with spread toward all speakers
  function panTo(fmt, az, spread, out) {
    out.fill(0); az = wrap(az);
    if (fmt.n === 2) {
      const p = clamp(Math.sin(az * DEG) / 0.6, -1, 1), a = (p + 1) * Math.PI / 4; out[0] = Math.cos(a); out[1] = Math.sin(a);
      if (Math.abs(az) > 90) { out[0] *= 0.85; out[1] *= 0.85; }
    } else {
      const R = fmt.ring, n = R.length;
      for (let k = 0; k < n; k++) {
        const [a1, i1] = R[k], [a2r, i2] = R[(k + 1) % n], a2 = k === n - 1 ? a2r + 360 : a2r;
        let x = az; if (x < a1) x += 360;
        if (x >= a1 && x <= a2) { const t = (x - a1) / (a2 - a1); out[i1] = Math.cos(t * Math.PI / 2); out[i2] = Math.sin(t * Math.PI / 2); break; }
      }
    }
    if (spread > 0.001) { const u = 1 / fmt.main; for (const [, i] of fmt.ring) out[i] = Math.sqrt((1 - spread) * out[i] * out[i] + spread * u); }
    return out;
  }
  const MOVES = ["Static", "Fly-by left to right", "Fly-by right to left", "Front to back", "Back to front", "Orbit", "Orbit reverse"];
  // motion path: returns [azimuth offset in degrees, distance gain]
  function motion(m, ph) {
    ph = clamp(ph, 0, 1);
    if (m === 1 || m === 2) { const x = (2 * ph - 1) * 3, r = Math.sqrt(x * x + 1); return [(m === 1 ? 1 : -1) * Math.atan2(x, 1) / DEG, 0.55 + 0.45 / r]; }
    if (m === 3 || m === 4) { const y = (m === 3 ? 1 - 2 * ph : 2 * ph - 1) * 3, r = Math.sqrt(y * y + 0.5); return [Math.atan2(0.7, y) / DEG, 0.55 + 0.45 * 0.7 / r]; }
    if (m === 5) return [360 * ph, 1];
    if (m === 6) return [-360 * ph, 1];
    return [0, 1];
  }

  // ---------- generator metadata ----------
  const TYPES = {
    whoosh: {
      name: "Whoosh", modes: ["Blade", "Staff", "Chain", "Arrow", "Cloth", "Heavy"],
      knobs: [["speed", "Speed", .65], ["length", "Length", .4], ["size", "Size", .4], ["tone", "Whistle", .5], ["pass", "Pass-by", .2], ["spin", "Spins", 0], ["zing", "Zing", .4], ["grit", "Grit", .25]]
    },
    impact: {
      name: "Impact", modes: ["Metal", "Armor", "Wood", "Stone", "Flesh", "Glass"],
      knobs: [["force", "Force", .8], ["size", "Size", .5], ["hard", "Hardness", .65], ["weight", "Weight", .55], ["punch", "Punch", .6], ["grit", "Grit", .35], ["debris", "Debris", .25], ["tail", "Ring", .45]]
    },
    braam: {
      name: "Braam", modes: ["Brass", "Horn", "Machine"],
      knobs: [["root", "Root", .43], ["swell", "Swell", .2], ["length", "Length", .4], ["brass", "Brass", .75], ["growl", "Growl", .45], ["stack", "Stack", .75], ["drop", "Drop", 0], ["res", "Screech", .35], ["grit", "Grit", .5]]
    },
    sweep: {
      name: "Sweep", modes: ["Riser", "Downer", "Suck", "Shepard"],
      knobs: [["length", "Length", .4], ["range", "Range", .6], ["noise", "Noise", .5], ["pulse", "Pulse", .35], ["tension", "Tension", .5], ["tone", "Brightness", .55], ["grit", "Grit", .3]]
    }
  };

  // ---------- voice base: four emitters (main, wide left, wide right, sub) panned per block ----------
  class Ev {
    constructor(e, L, seed) {
      this.e = e; this.sr = e.sr; this.rng = RNG(seed); this.ns = (seed ^ 0x9E3779B9) >>> 0 || 1;
      this.L = L; this.P = L.p; this.vel = L.vel; this.wait = Math.round(L.dly * 0.001 * e.sr);
      this.t = 0; this.cr = 0; this.done = false; this.g = L.lvl; this.pm = Math.pow(2, L.pitch / 12); this.send = L.send;
      this.y0 = 0; this.y1 = 0; this.y2 = 0; this.y3 = 0; this.wide = false; this.sub = false; this.azOff = 0; this.dg = 1;
      this.len = e.sr; this.pk = 0; this.minT = e.sr * 0.1; this.max = e.sr * 20;
      this.GN = new Float64Array(24); this.GD = new Float64Array(24); this.tmp = new Float64Array(6); this.first = true;
    }
    nz() { this.ns = (Math.imul(this.ns, 1664525) + 1013904223) >>> 0; return this.ns / 2147483648 - 1; }
    gains() {
      const f = this.e.fmt, L = this.L, [mo, dg] = motion(L.move | 0, this.t / this.len), az = L.az + mo + this.azOff, sp = L.spread, w = 35 + sp * 70, tg = this.tmp, G = this.GN, D = this.GD, d = this.dg * dg;
      const put = (k, a, s, gain) => { panTo(f, a, s, tg); for (let c = 0; c < 6; c++) { const v = (c < f.n ? tg[c] : 0) * gain; if (this.first) G[k * 6 + c] = v; D[k * 6 + c] = (v - G[k * 6 + c]) / CR; } };
      put(0, az, sp * 0.7, d);
      if (this.wide) { put(1, az - w, sp * 0.5, d); put(2, az + w, sp * 0.5, d); }
      if (this.sub) {
        if (f.lfe >= 0) { for (let c = 0; c < 6; c++) { const v = c === f.lfe ? 1 : 0; if (this.first) G[18 + c] = v; D[18 + c] = (v - G[18 + c]) / CR; } }
        else put(3, az, 0.6, 1);
      }
      this.first = false;
    }
    render(B, S, n) {
      let i = 0;
      if (this.wait > 0) { if (this.wait >= n) { this.wait -= n; return; } i = this.wait; this.wait = 0; }
      const g = this.g, s = this.send, nc = this.e.fmt.n, G = this.GN, D = this.GD;
      while (i < n) {
        if (this.cr <= 0) { this.ctl(); this.gains(); this.cr = CR; }
        const m = Math.min(n - i, this.cr);
        for (let j = 0; j < m; j++, i++) {
          this.tick();
          const y0 = this.y0 * g, y1 = this.y1 * g, y2 = this.y2 * g, y3 = this.y3 * g;
          for (let c = 0; c < nc; c++) {
            G[c] += D[c]; let v = y0 * G[c];
            if (this.wide) { G[6 + c] += D[6 + c]; G[12 + c] += D[12 + c]; v += y1 * G[6 + c] + y2 * G[12 + c]; }
            B[c][i] += v; S[c][i] += v * s;
            if (this.sub) { G[18 + c] += D[18 + c]; B[c][i] += y3 * G[18 + c]; }
          }
          const a = Math.abs(y0) + Math.abs(y1) + Math.abs(y2) + Math.abs(y3); this.pk = a > this.pk ? a : this.pk * 0.9995;
          this.t++;
        }
        this.cr -= m;
      }
      if ((this.t > this.minT && this.pk < 2e-5) || this.t > this.max) this.done = true;
    }
  }

  // ---------- 1. WHOOSH ----------
  // Core: aeroacoustic swing model after Selfridge/Reiss (2017): Aeolian tone f = 0.2*u/d from five sources
  // along the blade, intensity rising steeply with speed, brown-noise wake, Doppler pass-by.
  // Designed layers on top, as in library whooshes: resonant "air" sweep, jet flanger and metal comb "zing",
  // rotational thrum, mode extras (blade sheen, chain rattle, arrow flutter, cloth flap), then saturation.
  const WM = [
    { dur: 1.0, spd: 1.0, d: 0.7, Q: 22, h3: .35, ring: .3, rat: 0, flut: 0, flap: 0, thr: .15, air: 1, zf: 4200, g: 6 },     // Blade
    { dur: 1.35, spd: .8, d: 3.2, Q: 9, h3: .15, ring: 0, rat: 0, flut: 0, flap: 0, thr: .45, air: .8, zf: 900, g: 2.6 },     // Staff
    { dur: 1.1, spd: .9, d: 1.6, Q: 5, h3: .1, ring: 0, rat: .7, flut: 0, flap: 0, thr: .2, air: .9, zf: 3100, g: 2.8 },      // Chain
    { dur: .6, spd: 1.5, d: .5, Q: 14, h3: .2, ring: .1, rat: 0, flut: .6, flap: 0, thr: 0, air: .6, zf: 5600, g: 9 },        // Arrow
    { dur: 1.2, spd: .7, d: 6, Q: 1.5, h3: 0, ring: 0, rat: 0, flut: 0, flap: .9, thr: .2, air: 1.2, zf: 700, g: 2.2 },       // Cloth
    { dur: 1.45, spd: .9, d: 3.2, Q: 6, h3: .1, ring: 0, rat: 0, flut: 0, flap: 0, thr: .8, air: 1.1, zf: 600, g: 2.8 }       // Heavy
  ];
  class Whoosh extends Ev {
    constructor(e, L, seed) {
      super(e, L, seed); const P = this.P, M = this.M = WM[L.mode] || WM[0], sr = this.sr;
      this.dur = Math.max(0.04, (0.07 + Math.pow(P.length, 1.6) * 1.5) * M.dur) * sr; this.len = this.dur;
      this.umax = (8 + P.speed * 52) * (0.55 + 0.45 * this.vel) * M.spd;
      this.d = 0.003 * Math.pow(18, P.size) * M.d;
      this.N = 1 + Math.round(P.spin * 5);
      this.ex = Math.log(0.5) / Math.log(0.6);
      this.R = [1, .87, .73, .58, .44];
      let w = this.R.map(r => r * r * r), ws = w.reduce((a, b) => a + b); this.w = w.map(x => x / ws);
      this.bp = this.R.map(() => new SVF()); this.h3 = new SVF(); this.whp = new SVF(); this.wlp = new SVF();
      this.sh = [new SVF().set(sr, 3650 * this.pm, 45), new SVF().set(sr, 5400 * this.pm, 55)];
      this.fb = new SVF().set(sr, 1900, 0.9);
      this.ai = [new SVF(), new SVF()]; this.fl = new Delay(Math.ceil(sr * 0.012)); this.zc = new Delay(Math.ceil(sr / 200)); this.zl = 0; this.flD = 1; this.zD = 10;
      this.br = 0; this.a = 0; this.da = 0; this.wk = 0; this.dwk = 0; this.nq = 1; this.fph = 0; this.fdt = 0; this.tph = 0; this.tdt = 0; this.ta = 0; this.ua = 0; this.dua = 0;
      this.flap = 0; this.flapT = 0; this.flapG = 0;
      this.rings = M.rat ? Array.from({ length: 10 }, () => new Ring()) : null; this.ri = 0; if (this.rings) this.wide = true;
      this.loud = 0.9 * M.g * (0.45 + 0.55 * this.vel);
      this.minT = this.dur; this.max = this.dur + sr * 0.6;
    }
    ctl() {
      const sr = this.sr, P = this.P, M = this.M, ph = this.t / this.dur;
      let u;
      if (ph >= 1) u = 0;
      else if (this.N > 1) u = Math.pow(Math.sin(Math.PI * ph), 0.5) * Math.pow(Math.abs(Math.sin(Math.PI * this.N * ph)), 1.3);
      else u = Math.pow(Math.sin(Math.PI * Math.pow(ph, this.ex)), 1.4);
      const pass = P.pass, x = (2 * Math.min(ph, 1) - 1) * pass * 3, r = Math.sqrt(x * x + 1);
      const dop = 1 / (1 + 0.32 * pass * x / r); this.dg = 0.55 + 0.45 / r;
      this.azOff = (this.L.move ? 0 : pass * Math.atan2(x, 1) / DEG);
      const fl = Math.max(25, 0.2 * u * this.umax / this.d * this.pm * dop), Q = M.Q * (0.45 + P.tone);
      for (let k = 0; k < 5; k++) this.bp[k].set(sr, fl * this.R[k], Q);
      this.h3.set(sr, fl * 3, Q * 1.3);
      this.whp.set(sr, Math.max(fl * 0.6, 30), 0.7); this.wlp.set(sr, Math.min(Math.max(fl * 10, 1500), 16000), 0.7);
      // designed air: two resonant bands riding the speed curve
      const fa = 220 * Math.pow(2, u * 3.6) * Math.pow(2, (0.5 - P.size) * 1.2) * this.pm * dop;
      this.ai[0].set(sr, fa, 2.2 + P.tone * 3); this.ai[1].set(sr, fa * 2.4, 3 + P.tone * 4);
      this.flD = (0.0006 + (1 - u) * 0.006) * sr; this.zD = sr / (M.zf * this.pm * dop * (0.75 + 0.25 * u));
      this.nq = Math.sqrt(Q * 700 / Math.max(fl, 60));
      const at = Math.pow(u, 2.5), wt = (1 - 0.75 * P.tone) * Math.pow(u, 1.5);
      this.da = (at - this.a) / CR; this.dwk = (wt - this.wk) / CR; this.dua = (u - this.ua) / CR;
      this.fdt = (55 + 85 * u) / sr;
      this.tdt = Math.max(28, fl * 0.35) / sr; this.ta = M.thr * u * u * u;
      if (M.flap) { this.flapT -= CR; if (this.flapT <= 0) { this.flapT = (0.015 + this.rng() * 0.04) * sr; this.flapG = Math.pow(this.rng(), 0.6); } }
      if (this.rings) {
        let k = M.rat * 700 * u * u * (0.5 + 0.5 * this.vel) * CR / sr;
        while (this.rng() < k) { k -= 1; this.rings[this.ri++ % 10].hit(sr, (2200 + this.rng() * 5200) * this.pm, 0.02 + this.rng() * 0.07, (0.3 + 0.7 * this.rng()) * 0.06 * u, this.rng() < 0.5 ? 1 : 2); }
      }
    }
    tick() {
      const M = this.M, P = this.P, n = this.nz();
      this.a += this.da; this.wk += this.dwk; this.ua += this.dua;
      this.br = 0.99 * this.br + 0.1 * n;
      let s = 0; for (let k = 0; k < 5; k++) s += this.w[k] * this.bp[k].bp(n);
      s = (s + this.h3.bp(n) * M.h3 * 0.5) * this.nq * P.tone * 0.6;
      let y = s * this.a + this.wlp.lp(this.whp.hp(this.br)) * this.wk * 0.5;
      // designed air + jet flanger + metallic zing comb
      const air = (this.ai[0].bp(n) * 1.2 + this.ai[1].bp(n) * 0.7) * M.air * this.ua * this.ua * 0.55;
      this.fl.wr(air); const flg = this.fl.rd(this.flD);
      this.zc.wr(air * 0.5 + this.zl * 0.86); this.zl = this.zc.rd(this.zD);
      y += (air + flg * P.zing * 0.9 + this.zl * P.zing * 0.6) / M.g * 2.2;
      if (M.ring) y += (this.sh[0].bp(n) + this.sh[1].bp(n) * 0.7) * M.ring * 2.2 * this.a;
      if (M.flap) { this.flap += 0.02 * (this.flapG - this.flap); y = y * (1 - M.flap * 0.4) + this.fb.bp(n) * M.flap * this.flap * 1.8 * this.a; }
      if (M.flut) { this.fph += this.fdt; if (this.fph >= 1) this.fph -= 1; y *= 1 - M.flut * 0.5 * (1 + Math.sin(TAU * this.fph)); }
      this.tph += this.tdt; if (this.tph >= 1) this.tph -= 1;
      y += Math.sin(TAU * this.tph) * this.ta / M.g * 1.4;
      y = sat(y * this.loud, P.grit) ;
      this.y0 = y;
      if (this.rings) { let l = 0, r = 0; for (const rg of this.rings) { const v = rg.run(); if (rg.side === 1) l += v; else r += v; } this.y1 = l * this.loud; this.y2 = r * this.loud; }
    }
  }

  // ---------- 2. IMPACT ----------
  // Built like a trailer hit: crack transient (noise snap + chirp) with micro-flams, dense modal body
  // (material modes plus inharmonic clutter), FM metal clang, punchy thump (80-200 Hz pitch-dropping sine),
  // all through the Grit saturator; then a clean sub drop (30-60 Hz, 250 ms sweep, sent to LFE in 5.1),
  // boom with explosion crackle, and debris scattered left and right.
  const PLATE = [1, 1.59, 2.14, 2.30, 2.65, 2.92, 3.16, 3.50, 4.06, 4.57, 5.40, 6.20, 7.10, 8.90];
  const MAT = [
    { f0: 380, T: 2.4, r: PLATE, a: [1, .8, .7, .6, .55, .5, .45, .42, .38, .32, .28, .22, .18, .14], hfd: .07, twin: 1, clut: 14, fm: [1, 1.414, .9], thump: 110, click: .7, sub: 1, boom: .55, crunch: 0, slap: 0, deb: 0, db: .05, flam: 2, g: .55 },
    { f0: 640, T: .4, r: PLATE.slice(0, 10), a: [1, .9, .8, .8, .7, .7, .6, .6, .5, .5], hfd: .15, twin: 1, clut: 16, fm: [1, 2.76, .8], thump: 150, click: 1, sub: .6, boom: .35, crunch: .3, slap: 0, deb: 0, db: .15, flam: 3, rat: 1, g: .8 },
    { f0: 165, T: .22, r: [1, 2.57, 4.2, 5.5, 7.1, 9.3], a: [1, .6, .45, .3, .2, .12], hfd: .25, twin: 0, clut: 6, fm: null, thump: 120, click: .8, sub: .7, boom: .45, crunch: .35, slap: 0, deb: 2, db: .05, flam: 2, g: .8 },
    { f0: 250, T: .14, r: [1, 1.71, 2.53, 3.33, 4.48, 5.6, 7.2], a: [1, .8, .7, .55, .45, .35, .25], hfd: .3, twin: 0, clut: 12, fm: null, thump: 95, click: 1, sub: 1, boom: 1, crunch: 1, slap: 0, deb: 2, db: .2, flam: 3, g: .8 },
    { f0: 82, T: .08, r: [1, 1.7, 2.4], a: [1, .5, .3], hfd: .2, twin: 0, clut: 0, fm: null, thump: 85, click: .35, sub: 1, boom: .4, crunch: 0, slap: .9, deb: -1, db: 0, flam: 1, g: .85 },
    { f0: 1150, T: .8, r: [1, 2.32, 4.25, 6.63, 9.38, 12.6], a: [1, .7, .5, .4, .3, .2], hfd: .1, twin: 1, clut: 10, fm: [1, 3.17, .5], thump: 160, click: .9, sub: .3, boom: .15, crunch: .2, slap: 0, deb: 1, db: .6, flam: 2, g: 1.5 }
  ];
  class Impact extends Ev {
    constructor(e, L, seed) {
      super(e, L, seed); const P = this.P, M = this.M = MAT[L.mode] || MAT[0], sr = this.sr, rng = this.rng;
      this.wide = true; this.sub = true;
      const F = this.F = (0.35 + 0.65 * P.force) * (0.4 + 0.6 * this.vel);
      const f0 = this.f0 = M.f0 * Math.pow(2, (0.5 - P.size) * 2.5) * this.pm;
      const tm = this.tm = 0.3 + P.tail * 2.4, T = M.T * tm * Math.pow(2, (P.size - 0.5));
      const b = this.bank = new Bank(sr);
      M.r.forEach((r, i) => {
        const f = f0 * r * (1 + (rng() - .5) * 0.03), amp = M.a[i] * Math.pow(r, -(1.2 - P.hard) * 0.8), t60 = T / (1 + M.hfd * (r - 1));
        b.add(f, amp, t60); if (M.twin) b.add(f * (1.0025 + rng() * 0.003), amp * 0.6, t60 * 0.9);
      });
      for (let k = 0; k < M.clut; k++) { const r = 1.3 + rng() * 11, f = f0 * r; b.add(f, (0.15 + 0.35 * rng()) * Math.pow(r, -0.5 - (1 - P.hard) * 0.6), T * (0.15 + 0.4 * rng()) / (1 + M.hfd * r)); }
      b.done();
      // exciter: impulse + noise burst, re-struck by flams
      this.exN = Math.max(2, Math.round((0.0003 + (1 - P.hard) * 0.004) * sr)); this.exNz = Math.round((0.002 + P.hard * 0.008) * sr);
      this.exLP = new SVF().set(sr, 1500 + P.hard * 14000, 0.7); this.ex0 = 0;
      const nf = M.flam; this.flams = [[0, 1]]; let ft = 0;
      for (let k = 1; k < nf; k++) { ft += (0.006 + rng() * 0.018) * sr; this.flams.push([Math.round(ft), (0.35 + rng() * 0.35) / k]); }
      this.fi = 1; this.fg = 1;
      // crack transient
      this.crN = Math.round((0.004 + P.punch * 0.008) * sr); this.crHP = new SVF().set(sr, 1800, 0.7); this.crA = 2.2 * F * (0.35 + P.hard) * (0.4 + P.punch) * M.click; this.chph = 0;
      // FM metal clang
      this.fm = M.fm; if (this.fm) { this.fc = f0 * this.fm[0] * 1.5; this.fmr = this.fc * this.fm[1]; this.fI = 1.5 + P.hard * 6; this.fIt = dec(0.05 + P.hard * 0.12, sr); this.fA = F * this.fm[2] * 0.5; this.fD = dec(T * 0.35, sr); this.fcp = 0; this.fmp = 0; }
      // thump: the 80-200 Hz punch
      this.thF = M.thump * Math.pow(2, (0.5 - P.size) * 0.9) * this.pm; this.thA = F * P.punch * 0.9; this.thD = dec((0.12 + P.size * 0.2) * Math.sqrt(tm), sr); this.thE = 1; this.thp = 0; this.thDrop = dec(0.035, sr); this.thDe = 1;
      // sub drop
      const fs = (34 + P.weight * 22) * Math.pow(2, (0.5 - P.size) * 0.7) * this.pm;
      this.sF0 = fs * 3; this.sF1 = fs; this.sTau = (0.07 + P.weight * 0.1) * sr; this.sph = 0; this.sdt = 0;
      const subT = (0.35 + P.weight * 1.6) * Math.pow(tm, 0.6);
      this.sA = P.weight * F * M.sub * 1.1; this.sD = dec(subT, sr); this.sE = 1;
      // boom + crackle
      const boomT = (0.3 + P.weight * 1.8) * Math.pow(tm, 0.6);
      this.bA = P.weight * F * M.boom * 4.2; this.bD = dec(boomT, sr); this.bE = 1; this.br = 0; this.bLP = new SVF().set(sr, 110 + F * 300, 0.8);
      this.ckA = P.weight * F * M.boom * 0.9 * (0.3 + P.grit); this.ckBP = new SVF().set(sr, 900, 0.9); this.ckE = 0; this.ckDur = boomT * 0.6 * sr;
      // crunch / slap
      this.cA = F * M.crunch * 1.1; this.cD = dec(0.07, sr); this.cE = 1; this.cBP = new SVF().set(sr, 1700 * this.pm, 0.8); this.cg = 1;
      this.slA = F * M.slap * 1.6; this.slD = dec(0.04, sr); this.slE = 1; this.slBP = new SVF().set(sr, 1150 * this.pm, 1.1);
      // debris
      this.D = clamp(P.debris + M.db, 0, 1) * (M.deb < 0 ? 0 : 1);
      this.dTau = (0.15 + this.D * 0.8 + P.tail * 0.3) * sr; this.dT0 = 0.02 * sr;
      this.rings = Array.from({ length: 14 }, () => new Ring()); this.ri = 0;
      this.ratT = M.rat ? 0.1 * sr : 0;
      this.bodyG = 0.07 * F; this.g *= M.g;
      this.len = Math.max(0.5, boomT) * sr;
      this.minT = Math.max(T * 1.2, subT, boomT, this.D > 0 ? this.dTau * 4 / sr : 0) * sr * 0.6; this.max = this.minT * 2 + sr * 2;
    }
    grain(f, t60, amp) { this.rings[this.ri++ % 14].hit(this.sr, f, t60, amp, this.rng() < 0.5 ? 1 : 2); }
    ctl() {
      const sr = this.sr, t = this.t, rng = this.rng, M = this.M;
      const f = this.sF1 + (this.sF0 - this.sF1) * Math.exp(-t / this.sTau); this.sdt = f / sr;
      if (this.cA > 0) this.cg = rng() < 0.55 ? 1 : 0.15;
      if (this.ckA > 0 && t < this.ckDur) { this.ckE = rng() < 0.2 * (1 - t / this.ckDur) ? 1 : this.ckE * 0.3; }
      if (this.ratT && t < this.ratT) { let k = 420 * CR / sr * this.F; while (rng() < k) { k -= 1; this.grain(this.f0 * (2 + rng() * 6), 0.02 + rng() * 0.05, 0.3 * this.F); } }
      if (this.D > 0 && t > this.dT0) {
        let k = this.D * 190 * Math.exp(-(t - this.dT0) / this.dTau) * CR / sr;
        while (rng() < k) {
          k -= 1; const a = (0.12 + 0.45 * rng()) * this.F * Math.exp(-(t - this.dT0) / this.dTau * 0.7);
          if (M.deb === 2) this.grain((700 + rng() * 3800) * this.pm, 0.006 + rng() * 0.02, a * 2);
          else if (M.deb === 1) this.grain((2600 + rng() * 6500) * this.pm, 0.05 + rng() * 0.2, a * 0.9);
          else this.grain(this.f0 * (2 + rng() * 9), (0.06 + rng() * 0.3) * this.tm, a * 0.7);
        }
      }
    }
    tick() {
      const t = this.t, sr = this.sr, P = this.P;
      if (this.fi < this.flams.length && t === this.flams[this.fi][0]) { this.ex0 = t; this.fg = this.flams[this.fi++][1]; }
      const te = t - this.ex0; let ex = 0;
      if (te < this.exN) ex += Math.sin(Math.PI * te / this.exN) * this.fg;
      if (te < this.exNz) ex += this.nz() * (1 - te / this.exNz) * 0.5 * P.hard * this.fg;
      ex = this.exLP.lp(ex);
      let y = this.bank.run(ex) * this.bodyG;
      if (te < this.crN) {
        const k = 1 - te / this.crN, kk = k * k;
        this.chph += (400 + 3600 * kk) / sr; if (this.chph >= 1) this.chph -= 1;
        y += (this.crHP.hp(this.nz()) * 1.2 + Math.sin(TAU * this.chph) * 0.6) * kk * this.crA * this.fg;
      }
      if (this.fm) { const I = this.fI; this.fI *= this.fIt; this.fmp += this.fmr / sr; this.fcp += this.fc / sr; if (this.fmp >= 1) this.fmp -= 1; if (this.fcp >= 1) this.fcp -= 1; y += Math.sin(TAU * this.fcp + I * Math.sin(TAU * this.fmp)) * this.fA; this.fA *= this.fD; }
      this.thDe *= this.thDrop; this.thp += this.thF * (1 + 0.9 * this.thDe) / sr; if (this.thp >= 1) this.thp -= 1;
      y += Math.sin(TAU * this.thp) * this.thE * this.thA * (t < 48 ? t / 48 : 1); this.thE *= this.thD;
      if (this.cA > 0) { y += this.cBP.bp(this.nz()) * this.cE * this.cA * this.cg; this.cE *= this.cD; }
      if (this.slA > 0) { y += this.slBP.bp(this.nz()) * this.slE * this.slA; this.slE *= this.slD; }
      if (this.bA > 0) { this.br = 0.995 * this.br + 0.05 * this.nz(); y += this.bLP.lp(this.br) * this.bE * this.bA; y += this.ckBP.bp(this.nz()) * this.ckE * this.ckA * this.bE; this.bE *= this.bD; }
      this.y0 = sat(y, P.grit);
      this.sph += this.sdt; if (this.sph >= 1) this.sph -= 1;
      this.y3 = this.sA > 0 ? Math.sin(TAU * this.sph) * this.sE * this.sA * (t < 96 ? t / 96 : 1) : 0; this.sE *= this.sD;
      let l = 0, r = 0; for (const rg of this.rings) { const v = rg.run(); if (rg.side === 1) l += v; else r += v; }
      this.y1 = sat(l, P.grit * 0.5); this.y2 = sat(r, P.grit * 0.5);
    }
  }

  // ---------- 3. BRAAM ----------
  // Low brass pushed hard: per stack layer a five-saw choir with a lip scoop into pitch and a brightness
  // overshoot at the attack (the "blat"), brightness that tracks loudness, FM growl (tongue flutter),
  // asymmetric drive, "aw" formants, a noise-excited metal screech comb (the industrial edge), and a sub
  // an octave below for weight (LFE in 5.1). Stack layers spread across the room.
  const BM = [{ form: 1, pul: 0, grit: .6 }, { form: 1.5, pul: .45, grit: .5 }, { form: .3, pul: .3, grit: 1 }];
  const STACKS = [[0], [0, -12], [0, -12, 12], [0, -12, 12, 7], [0, -12, 12, 7, -24]];
  class Braam extends Ev {
    constructor(e, L, seed) {
      super(e, L, seed); const P = this.P, M = this.M = BM[L.mode] || BM[0], sr = this.sr, rng = this.rng;
      this.wide = true; this.sub = true;
      this.f = mtof(24 + Math.round(P.root * 21)) * this.pm;
      this.att = (0.02 + Math.pow(P.swell, 1.5) * 1.6) * sr; this.hold = Math.max(this.att + 0.1 * sr, (0.5 + P.length * 5.5) * sr);
      this.rel = (0.6 + P.length * 1.3) * sr; this.len = this.hold + this.rel * 0.5;
      const st = STACKS[Math.round(P.stack * 4)], cents = 7 + P.growl * 16;
      this.lay = st.map((iv, i) => ({
        f: this.f * Math.pow(2, iv / 12), ph: [0, 1, 2, 3, 4].map(() => rng()), dm: [-1, -.5, 0, .5, 1].map(k => Math.pow(2, (k * cents + (rng() - .5) * 3) / 1200)),
        lp: new SVF(), side: i === 0 ? 0 : 1 + (i % 2), gain: iv === 0 ? 1 : iv < 0 ? 0.9 : iv === 7 ? 0.5 : 0.55, dt: 0, gr: 27 + rng() * 14, gp: rng()
      }));
      this.fm1 = new SVF().set(sr, 620 * M.form, 2.2); this.fm2 = new SVF().set(sr, 1050 * M.form, 3); this.fm3 = new SVF().set(sr, 2500 * M.form, 4);
      this.sc = new Delay(Math.ceil(sr / 60)); this.scl = 0; this.scD = sr / (this.f * 8); this.scBP = new SVF().set(sr, this.f * 8, 1.5);
      this.combs = [1, 2, 3].map(h => new Comb(Math.round(sr / (this.f * h))));
      this.a = 0; this.da = 0; this.bl = 0; this.am = 1; this.dam = 0; this.sph = 0;
      this.lvl = (0.5 + 0.5 * this.vel) * 0.9 / Math.sqrt(st.length);
      this.drive = clamp(0.25 + P.grit * 0.75 * M.grit + P.brass * 0.15, 0, 1);
      this.minT = this.hold + this.rel; this.max = this.hold + this.rel * 4;
    }
    ctl() {
      const sr = this.sr, P = this.P, t = this.t, ts = t / sr;
      let a;
      if (t < this.att) a = Math.pow(t / this.att, 1.6);
      else if (t < this.hold) a = 1 - 0.1 * (t - this.att) / (this.hold - this.att);
      else a = 0.9 * Math.exp(-(t - this.hold) / (this.rel / 4.6));
      this.da = (a - this.a) / CR;
      this.bl = 1 + 2.2 * P.brass * Math.exp(-Math.max(0, t - this.att * 0.5) / (0.14 * sr));
      const scoop = Math.pow(2, -1.6 * Math.exp(-ts / 0.09) / 12);
      const semis = P.drop * 12 * sstep((t - this.att * 0.6) / Math.max(0.2 * sr, this.hold - this.att * 0.6));
      const am = 1 - P.growl * 0.35 * (0.5 + 0.5 * Math.sin(TAU * (ts * 31))); this.dam = (am - this.am) / CR;
      const pm = Math.pow(2, -semis / 12) * scoop;
      for (const ly of this.lay) {
        ly.gp += ly.gr * CR / sr; const fmv = 1 + P.growl * 0.022 * Math.sin(TAU * ly.gp);
        const f = ly.f * pm * fmv; ly.dt = f / sr;
        ly.lp.set(sr, Math.min(16000, f * (1.2 + P.brass * 16 * Math.pow(a, 1.5) * this.bl) + 70), 0.9 + P.brass * 0.7);
      }
      this.sdt = this.f * 0.5 * pm / sr;
      this.scD = sr / (this.f * 8 * pm);
    }
    tick() {
      const P = this.P, M = this.M; this.a += this.da; this.am += this.dam;
      const o = [0, 0, 0];
      for (const ly of this.lay) {
        let s = 0;
        for (let k = 0; k < 5; k++) {
          const dt = ly.dt * ly.dm[k]; let p = ly.ph[k] + dt; if (p >= 1) p -= 1; ly.ph[k] = p;
          s += 2 * p - 1 - blep(p, dt);
          if (M.pul && k === 2) { let q = p + 0.5; if (q >= 1) q -= 1; s -= M.pul * 2 * (2 * q - 1 - blep(q, dt)); }
        }
        o[ly.side] += ly.lp.lp(s) * ly.gain * 0.4;
      }
      const a = this.a, d = this.drive;
      let m = sat(o[0] * a, d), l = sat(o[1] * a, d), r = sat(o[2] * a, d);
      const mix = (m + l + r) * 0.5, fo = (this.fm1.bp(mix) * 1.2 + this.fm2.bp(mix) * 0.8 + this.fm3.bp(mix) * 0.35) * M.form * 0.7;
      const n = this.nz(); this.sc.wr(this.scBP.bp(n) * a * 0.3 + mix * 0.05 + this.scl * 0.9); this.scl = this.sc.rd(this.scD);
      let c = 0; for (let k = 0; k < 3; k++) c += this.combs[k].run(mix * 0.1, 0.94, 0.35);
      const scr = (this.scl * 0.8 + c * 0.6) * P.res;
      const k = this.am * this.lvl;
      this.y0 = (m + fo + scr) * k; this.y1 = (l + fo * 0.5 + scr * 0.5) * k; this.y2 = (r + fo * 0.5 + scr * 0.5) * k;
      this.sph += this.sdt; if (this.sph >= 1) this.sph -= 1;
      this.y3 = Math.sin(TAU * this.sph) * a * this.lvl * 0.9;
    }
  }

  // ---------- 4. SWEEP ----------
  // Riser: five-saw stack, noise band and a rising flanged comb whine, accelerating tremolo, hard stop.
  // Downer: the mirror, diving into a sub (LFE in 5.1). Suck: exponential reverse swell with metal shimmer.
  // Shepard: endless-rise tone cloud. All through Grit.
  class Sweep extends Ev {
    constructor(e, L, seed) {
      super(e, L, seed); const P = this.P, sr = this.sr, rng = this.rng; this.mode = L.mode | 0;
      this.sub = this.mode === 1; this.wide = true;
      this.dur = (0.4 + Math.pow(P.length, 1.4) * 7.6) * sr; this.len = this.dur;
      this.f0 = (this.mode === 1 ? 55 : 110) * this.pm;
      this.ph = [0, 1, 2, 3, 4, 5].map(() => rng()); this.dm = [1, 1.007, 0.9935, 1.013, 0.988, 0.5];
      this.lp = new SVF(); this.lp2 = new SVF(); this.nb = new SVF(); this.nl = new SVF(); this.cmb = new Delay(Math.ceil(sr / 30)); this.cl = 0; this.cD = 100;
      this.sh = Array.from({ length: 7 }, () => ({ ph: rng(), dt: 0, w: 0 }));
      this.a = 0; this.da = 0; this.tph = 0; this.tdt = 0; this.dt = 0;
      this.lvl = (0.5 + 0.5 * this.vel) * [2.4, 2.1, 2.6, 2.3][this.mode]; this.minT = this.dur; this.max = this.dur + sr * 0.3;
    }
    ctl() {
      const sr = this.sr, P = this.P, ph = Math.min(1, this.t / this.dur), mode = this.mode;
      const ex = 0.4 + P.tension * 3, rate0 = 2, rate1 = 2 + P.pulse * 38;
      const tail = ph >= 1 ? 0 : Math.min(1, (1 - ph) * this.dur / (0.008 * sr));
      let a, c, rate;
      if (mode === 1) { c = 1 - Math.pow(ph, 1 / ex); a = Math.pow(1 - ph, 0.6 + P.tension) * Math.min(1, this.t / (0.004 * sr)); rate = rate1 + (rate0 - rate1) * ph; }
      else if (mode === 2) { const k = 3 + P.tension * 6; c = Math.pow(ph, ex); a = (Math.exp(k * ph) - 1) / (Math.exp(k) - 1) * tail; rate = rate0 + (rate1 - rate0) * c; }
      else { c = Math.pow(ph, ex); a = (0.12 + 0.88 * Math.pow(ph, 1.2)) * tail * Math.min(1, this.t / (0.02 * sr)); rate = rate0 * Math.pow(rate1 / rate0, c); }
      const oct = P.range * 3;
      this.dt = this.f0 * Math.pow(2, oct * c) / sr;
      const fc = 250 * Math.pow(2, c * (2.5 + P.tone * 4.5)), fn = 350 * Math.pow(2, c * (2 + P.tone * 4.5));
      this.lp.set(sr, Math.min(fc, 17000), 1 + P.tension * 2); this.lp2.set(sr, Math.min(fc * 1.5, 17000), 0.7);
      this.nb.set(sr, Math.min(fn, 16000), 1.6); this.nl.set(sr, Math.min(fn * 1.6, 17000), 0.7);
      this.cD = sr / Math.min(6000, 300 * Math.pow(2, c * (2 + P.tone * 3)) * this.pm);
      this.tdt = rate / sr;
      if (mode === 3) { const pos = (oct * c) % 1, fcen = 440 * Math.pow(2, P.tone * 2 - 1); this.sh.forEach((s, i) => { const f = 27.5 * this.pm * Math.pow(2, i + pos), z = Math.log2(f / fcen); s.dt = f / sr; s.w = Math.exp(-z * z / 2.9); }); }
      this.da = (a - this.a) / CR;
    }
    tick() {
      const P = this.P, mode = this.mode, n = this.nz(); this.a += this.da;
      this.tph += this.tdt; if (this.tph >= 1) this.tph -= 1;
      const trem = 1 - P.pulse * 0.55 * (1 + Math.sin(TAU * this.tph)) * 0.9;
      let tone = 0, subv = 0;
      if (mode === 3) { for (const s of this.sh) { s.ph += s.dt; if (s.ph >= 1) s.ph -= 1; tone += Math.sin(TAU * s.ph) * s.w; } tone *= 0.5; }
      else {
        for (let k = 0; k < 5; k++) { const dt = this.dt * this.dm[k]; let p = this.ph[k] + dt; if (p >= 1) p -= 1; this.ph[k] = p; tone += 2 * p - 1 - blep(p, dt); }
        let p = this.ph[5] + this.dt * 0.5; if (p >= 1) p -= 1; this.ph[5] = p;
        tone = this.lp2.lp(this.lp.lp(tone)) * 0.28; subv = Math.sin(TAU * p);
        if (mode !== 1) tone += subv * 0.3;
      }
      let nse = this.nb.bp(n) * 1.3 + this.nl.lp(n) * 0.35;
      this.cmb.wr(nse * 0.4 + this.cl * 0.88); this.cl = this.cmb.rd(this.cD);
      nse += this.cl * (mode === 2 ? 0.9 : 0.5) * (1 - P.noise * 0.5);
      const y = (tone * (1 - P.noise) + nse * P.noise * 1.3) * this.a * trem * this.lvl * 0.5;
      this.y0 = sat(y, P.grit);
      this.y1 = sat(this.cl * this.a * this.lvl * 0.2 * trem, P.grit * 0.5); this.y2 = -this.y1 * 0.8;
      this.y3 = mode === 1 ? subv * this.a * this.lvl * 0.45 : 0;
    }
  }

  const GEN = { whoosh: Whoosh, impact: Impact, braam: Braam, sweep: Sweep };

  // ---------- master: surround FDN hall ----------
  class Hall {
    constructor(sr) {
      this.sr = sr; const k = sr / 44100;
      this.base = [1031, 1327, 1523, 1789, 2039, 2311, 2609, 2903].map(x => x * k * 1.5);
      const mx = Math.max(...this.base) * 1.3 + 64; let N = 1; while (N < mx) N <<= 1; this.N = N; this.m = N - 1;
      this.buf = this.base.map(() => new Float32Array(N)); this.w = 0;
      this.D = new Float64Array(8); this.gn = new Float64Array(8); this.lpz = new Float64Array(8); this.ph = this.base.map((_, i) => i * 0.77);
      this.v = new Float64Array(8); this.o = new Float64Array(8); this.x = new Float64Array(4);
      let P = 1; while (P < sr * 0.32) P <<= 1; this.pb = [0, 1, 2, 3].map(() => new Float32Array(P)); this.pm = P - 1; this.pw = 0; this.pre = 0;
      this.ap = [0, 1, 2, 3].map(c => [142, 107, 379, 277].map(n => new AP(Math.round((n + c * 13) * k))));
      this.set(0.6, 0.3);
    }
    set(size, pre) {
      const s = this.s = 0.55 + size * 0.65, T = 1.2 + size * 7.5;
      for (let i = 0; i < 8; i++) this.gn[i] = Math.pow(10, -3 * this.base[i] * s / (T * this.sr));
      this.dc = 0.55 - size * 0.25; this.pre = Math.round(pre * 0.25 * this.sr);
    }
    blk() { for (let i = 0; i < 8; i++) { this.ph[i] += TAU * (0.11 + i * 0.023) * CR / this.sr; this.D[i] = this.base[i] * this.s + 6 * Math.sin(this.ph[i]); } }
    // in: up to 4 input groups (front L, front R, rear L, rear R); out: 8 line taps in this.o
    run(x0, x1, x2, x3) {
      const m = this.m, v = this.v, pw = this.pw, pr = (pw - this.pre) & this.pm, X = this.x;
      this.pb[0][pw] = x0; this.pb[1][pw] = x1; this.pb[2][pw] = x2; this.pb[3][pw] = x3; this.pw = (pw + 1) & this.pm;
      for (let c = 0; c < 4; c++) { let x = this.pb[c][pr]; const a = this.ap[c]; x = a[0].run(x, 0.6); x = a[1].run(x, 0.6); x = a[2].run(x, 0.6); X[c] = a[3].run(x, 0.6); }
      for (let i = 0; i < 8; i++) {
        const p = this.w - this.D[i], j = Math.floor(p), f = p - j, b = this.buf[i], a = b[j & m], y = a + (b[(j + 1) & m] - a) * f;
        this.lpz[i] += (1 - this.dc) * (y - this.lpz[i]); v[i] = this.lpz[i] * this.gn[i]; this.o[i] = v[i];
      }
      let a0 = v[0] + v[1], a1 = v[0] - v[1], a2 = v[2] + v[3], a3 = v[2] - v[3], a4 = v[4] + v[5], a5 = v[4] - v[5], a6 = v[6] + v[7], a7 = v[6] - v[7];
      let b0 = a0 + a2, b1 = a1 + a3, b2 = a0 - a2, b3 = a1 - a3, b4 = a4 + a6, b5 = a5 + a7, b6 = a4 - a6, b7 = a5 - a7;
      v[0] = b0 + b4; v[1] = b1 + b5; v[2] = b2 + b6; v[3] = b3 + b7; v[4] = b0 - b4; v[5] = b1 - b5; v[6] = b2 - b6; v[7] = b3 - b7;
      const w = this.w & m, sc = 0.35355339;
      for (let i = 0; i < 8; i++) this.buf[i][w] = v[i] * sc + X[i & 3] * (i & 4 ? -0.5 : 0.5);
      this.w++;
    }
  }

  // ---------- master: 3-band upward/downward "Smash" compressor (OTT-style), linked across channels ----------
  class Smash {
    constructor(sr) {
      this.sr = sr; this.lo = []; this.hi = []; for (let c = 0; c < 6; c++) { this.lo.push(new SVF().set(sr, 160, 0.7)); this.hi.push(new SVF().set(sr, 2600, 0.7)); }
      this.env = new Float64Array(3); this.g = new Float64Array([1, 1, 1]); this.tg = new Float64Array([1, 1, 1]);
      this.at = 1 - Math.exp(-1 / (0.002 * sr)); this.rl = 1 - Math.exp(-1 / (0.09 * sr)); this.gs = 1 - Math.exp(-1 / (0.004 * sr)); this.b = new Float64Array(3);
    }
    upd(amt) {   // per block: band level -> gain toward -16 dBFS, up to +14 dB up and -18 dB down
      for (let k = 0; k < 3; k++) {
        const lv = 20 * Math.log10(this.env[k] + 1e-9), gate = clamp((lv + 62) / 12, 0, 1);
        const d = clamp((-16 - lv) * 0.65, -18, 14) * amt * (lv < -16 ? gate : 1); this.tg[k] = Math.pow(10, d / 20);
      }
    }
    // process one sample frame of nc channels in place
    run(fr, nc, lfe) {
      const b = this.b; b[0] = b[1] = b[2] = 0;
      for (let c = 0; c < nc; c++) { if (c === lfe) continue; const x = fr[c], l = this.lo[c].lp(x), h = this.hi[c].hp(x), m = x - l - h; fr[c] = l * this.g[0] + m * this.g[1] + h * this.g[2]; const al = Math.abs(l), am = Math.abs(m), ah = Math.abs(h); if (al > b[0]) b[0] = al; if (am > b[1]) b[1] = am; if (ah > b[2]) b[2] = ah; }
      for (let k = 0; k < 3; k++) { this.env[k] += (b[k] > this.env[k] ? this.at : this.rl) * (b[k] - this.env[k]); this.g[k] += (this.tg[k] - this.g[k]) * this.gs; }
    }
  }

  // ---------- engine ----------
  class Engine {
    constructor(sr, post) {
      this.sr = sr; this.post = post || (() => { }); this.voices = [];
      this.p = { rv: 0.35, size: 0.65, pre: 0.2, smash: 0.35, glue: 0.4, drive: 0.25, width: 0.6, cut: 0.12, lfe: 0.3, vol: 0.85, fmt: 0 };
      this.fmt = FMT[0]; this.mon = false;
      const z = () => new Float32Array(BLK); this.B = [0, 1, 2, 3, 4, 5].map(z); this.S = [0, 1, 2, 3, 4, 5].map(z);
      this.hall = new Hall(sr); this.sm = new Smash(sr); this.hp = [0, 1, 2, 3, 4, 5].map(() => new Biq()); this.lfeLP = [new Biq(), new Biq()]; this.rearLP = [new Biq().lp(sr, 5500, 0.7), new Biq().lp(sr, 5500, 0.7)];
      this.fr = new Float64Array(6); this.upd();
      const la = this.la = Math.round(sr * 0.0015); this.lb = [0, 1, 2, 3, 4, 5].map(() => new Float32Array(la + 1)); this.li = 0;
      this.lg = 1; this.lt = 1; this.lrel = Math.exp(-1 / (0.1 * sr)); this.latt = 1 - Math.exp(-1 / (la / 3));
      this.ce = 0; this.cg = 1; this.cat = 1 - Math.exp(-1 / (0.008 * sr)); this.crl = 1 - Math.exp(-1 / (0.15 * sr));
      this.mpk = new Float64Array(6); this.mgr = 1; this.mc = 0; this.bc = 0; this.pc = 0;
    }
    upd() {
      const p = this.p; this.fmt = FMT[p.fmt | 0] || FMT[0]; this.hall.set(p.size, p.pre);
      for (const f of this.hp) f.hp(this.sr, 12 + p.cut * p.cut * 180, 0.7);
      for (const f of this.lfeLP) f.lp(this.sr, 110, 0.6);
    }
    msg(d) {
      switch (d.t) {
        case "trig": this.trig(d.pad, d.vel == null ? 0.85 : d.vel, d.seed >>> 0); break;
        case "p": this.p[d.k] = d.v; this.upd(); break;
        case "ps": Object.assign(this.p, d.v); this.upd(); break;
        case "mon": this.mon = !!d.v; break;
        case "panic": this.voices.length = 0; break;
      }
    }
    trig(pad, vel, seed) {
      const rng = RNG(seed), va = pad.vary || 0;
      for (const ly of pad.layers) {
        const T = TYPES[ly.type]; if (!T) continue;
        const vs = Math.floor(rng() * 4294967296), j = () => (rng() * 2 - 1) * va, p = {};
        for (const [k, , dv] of T.knobs) p[k] = clamp((ly.p[k] == null ? dv : ly.p[k]) + j() * 0.12, 0, 1);
        const jl = j(), jd = j(), jp = j(), jn = j();
        if (!ly.on) continue;
        const L = { type: ly.type, mode: ly.mode | 0, p, vel, lvl: ly.lvl * (1 + jl * 0.15), dly: Math.max(0, ly.dly + (ly.dly > 0 ? jd * 25 : 0)), pitch: ly.pitch + jp * 1.2, az: (ly.az || 0) + jn * 12, spread: ly.spread || 0, move: ly.move | 0, send: ly.send };
        this.voices.push(new GEN[ly.type](this, L, vs));
      }
      while (this.voices.length > 40) this.voices.shift();
    }
    // out: array of channel buffers (2 when monitoring a fold-down, else fmt.n)
    process(out, n) { for (let o = 0; o < n; o += BLK) this.block(out, o, Math.min(BLK, n - o)); }
    block(out, off, n) {
      const B = this.B, S = this.S, p = this.p, h = this.hall, f = this.fmt, nc = f.n, lfe = f.lfe, fr = this.fr, sm = this.sm;
      for (let c = 0; c < 6; c++) { B[c].fill(0, 0, n); S[c].fill(0, 0, n); }
      for (const v of this.voices) v.render(B, S, n);
      if (this.voices.some(v => v.done)) this.voices = this.voices.filter(v => !v.done);
      const rv = p.rv * 1.6, drv = 1 + p.drive * 5, dn = Math.tanh(drv), wd = p.width * 1.6, la = this.la, lb = this.lb, thr = 0.5 - p.glue * 0.38;
      // reverb input groups: front left/right and rear left/right
      const gi = nc === 2 ? [0, 1, 0, 1] : nc === 4 ? [0, 1, 2, 3] : [0, 1, 4, 5];
      const out2 = this.mon && nc > 2;
      for (let i = 0; i < n; i++) {
        if ((this.bc++ & (CR - 1)) === 0) { h.blk(); sm.upd(p.smash); }
        let c2 = nc === 6 ? S[2][i] * 0.5 : 0;
        h.run(S[gi[0]][i] + c2, S[gi[1]][i] + c2, S[gi[2]][i], S[gi[3]][i]);
        const o = h.o;
        if (nc === 2) { fr[0] = B[0][i] + (o[0] + o[2] + o[4] + o[6]) * 0.6 * rv; fr[1] = B[1][i] + (o[1] + o[3] + o[5] + o[7]) * 0.6 * rv; }
        else if (nc === 4) { fr[0] = B[0][i] + (o[0] + o[4]) * 0.8 * rv; fr[1] = B[1][i] + (o[1] + o[5]) * 0.8 * rv; fr[2] = B[2][i] + (o[2] + o[6]) * 0.8 * rv; fr[3] = B[3][i] + (o[3] + o[7]) * 0.8 * rv; }
        else { fr[0] = B[0][i] + (o[0] + o[4]) * 0.8 * rv; fr[1] = B[1][i] + (o[1] + o[5]) * 0.8 * rv; fr[2] = B[2][i] + (o[0] - o[1]) * 0.2 * rv; fr[3] = B[3][i]; fr[4] = B[4][i] + (o[2] + o[6]) * 0.8 * rv; fr[5] = B[5][i] + (o[3] + o[7]) * 0.8 * rv; }
        if (nc === 2) { const mi = (fr[0] + fr[1]) * 0.5, si = (fr[0] - fr[1]) * 0.5 * wd; fr[0] = mi + si; fr[1] = mi - si; }
        // LFE: bass-managed sub bus plus a send of the low end of the mains
        if (lfe >= 0) { let s = 0; for (let c = 0; c < nc; c++) if (c !== lfe) s += fr[c]; fr[lfe] = this.lfeLP[0].run(this.lfeLP[1].run(fr[lfe] + s * p.lfe * 0.5)); }
        sm.run(fr, nc, lfe);
        // glue compressor (linked, 8 ms attack lets the transient through)
        let pk = 0; for (let c = 0; c < nc; c++) { const a = Math.abs(fr[c]); if (a > pk) pk = a; }
        this.ce += (pk > this.ce ? this.cat : this.crl) * (pk - this.ce);
        const cgt = this.ce > thr ? Math.pow(thr / this.ce, 0.7) : 1; this.cg += (cgt - this.cg) * 0.01;
        const mk = 1 + p.glue * 0.9, gain = this.cg * mk * p.vol * 1.3;
        let lp = 0;
        for (let c = 0; c < nc; c++) {
          let x = fr[c];
          if (c !== lfe) { if (p.drive > 0.01) x = Math.tanh(x * drv) / dn; x = this.hp[c].run(x); }
          x *= gain; fr[c] = x; const a = Math.abs(x); if (a > lp) lp = a;
        }
        // look-ahead limiter at -0.5 dBFS, linked
        const tg = lp > 0.944 ? 0.944 / lp : 1;
        if (tg < this.lt) this.lt = tg; else this.lt = 1 - (1 - this.lt) * this.lrel;
        this.lg += (this.lt - this.lg) * this.latt;
        const k = this.li; this.li = k >= la ? 0 : k + 1;
        for (let c = 0; c < nc; c++) { const d = lb[c][k]; lb[c][k] = fr[c]; let y = d * this.lg; y = y > 0.97 ? 0.97 + 0.03 * Math.tanh((y - 0.97) / 0.03) : y < -0.97 ? -0.97 - 0.03 * Math.tanh((-y - 0.97) / 0.03) : y; fr[c] = y; const a = Math.abs(y); if (a > this.mpk[c]) this.mpk[c] = a; }
        if (out2) {
          // stereo fold-down for listening on two speakers or headphones; rears dulled for a "behind" cue
          let l = fr[0], r = fr[1];
          if (nc === 4) { l += this.rearLP[0].run(fr[2]) * 0.75; r += this.rearLP[1].run(fr[3]) * 0.75; }
          else { l += fr[2] * 0.707 + fr[3] * 0.5 + this.rearLP[0].run(fr[4]) * 0.75; r += fr[2] * 0.707 + fr[3] * 0.5 + this.rearLP[1].run(fr[5]) * 0.75; }
          out[0][off + i] = Math.tanh(l * 0.75); out[1][off + i] = Math.tanh(r * 0.75);
        } else for (let c = 0; c < out.length; c++) out[c][off + i] = c < nc ? fr[c] : 0;
      }
      this.mgr = Math.min(this.mgr, this.lg);
      if ((this.mc += n) >= this.sr / 30) {
        const pos = []; for (const v of this.voices) if (v.wait <= 0 && v.pk > 1e-3) { const [mo] = motion(v.L.move | 0, v.t / v.len); pos.push([wrap(v.L.az + mo + v.azOff), Math.min(1, v.pk), v.L.type]); }
        this.post({ t: "lvl", ch: Array.from(this.mpk.subarray(0, nc)), gr: this.mgr, n: this.voices.length, pos });
        this.mc = 0; this.mpk.fill(0); this.mgr = 1;
      }
    }
  }

  // Offline render: same engine, same seed -> same audio. Returns one Float32Array per channel of the format.
  Engine.render = function (pad, vel, seed, params, sr, maxSec) {
    const e = new Engine(sr || 48000); if (params) { Object.assign(e.p, params); e.upd(); }
    const nc = e.fmt.n; e.trig(pad, vel, seed);
    const max = Math.round((maxSec || 14) * e.sr), out = [], bl = 512, tmp = [];
    for (let c = 0; c < nc; c++) { out.push(new Float32Array(max)); tmp.push(new Float32Array(bl)); }
    let n = 0, quiet = 0;
    while (n < max) {
      e.process(tmp, bl); const m = Math.min(bl, max - n);
      let pk = 0; for (let c = 0; c < nc; c++) { out[c].set(tmp[c].subarray(0, m), n); for (let i = 0; i < m; i++) { const a = Math.abs(tmp[c][i]); if (a > pk) pk = a; } }
      n += m;
      if (e.voices.length === 0 && pk < 2e-4) { quiet += m; if (quiet > e.sr * 0.25) break; } else quiet = 0;
    }
    return out.map(a => a.subarray(0, n));
  };
  // device channel map for live monitoring: which device outputs carry each format channel, or null to fold down to stereo
  Engine.devMap = function (n, dc) {
    if (n === 2) return [0, 1];
    if (n === 4 && dc >= 6) return [0, 1, 4, 5];
    if (n === 4 && dc >= 4) return [0, 1, 2, 3];
    if (n === 6 && dc >= 6) return [0, 1, 2, 3, 4, 5];
    return null;
  };
  Engine.TYPES = TYPES; Engine.FMT = FMT; Engine.MOVES = MOVES; Engine.RNG = RNG;

  // ---------- factory pads ----------
  const ly = (type, mode, p, o) => {
    const k = {}; for (const [n, , d] of TYPES[type].knobs) k[n] = p[n] == null ? d : p[n];
    return Object.assign({ type, mode, on: 1, lvl: 0.8, dly: 0, pitch: 0, az: 0, spread: 0.1, move: 0, send: 0.25, p: k }, o || {});
  };
  Engine.layer = ly;
  Engine.FACTORY = [
    { name: "Sword slash", vary: .35, layers: [ly("whoosh", 0, { speed: .75, length: .3, size: .35, tone: .6, pass: .3, zing: .6, grit: .3 }), ly("whoosh", 4, { speed: .6, length: .25, size: .45, tone: .2, pass: .3, zing: .1, grit: .2 }, { lvl: .45, spread: .3 })] },
    { name: "Sword clash", vary: .3, layers: [ly("impact", 0, { force: .9, size: .3, hard: .95, weight: .3, punch: .7, grit: .45, debris: .15, tail: .5 }, { send: .3 }), ly("impact", 1, { force: .8, size: .4, hard: .85, weight: .1, punch: .5, grit: .5, debris: .1, tail: .2 }, { lvl: .6, spread: .3 }), ly("whoosh", 0, { speed: .8, length: .12, size: .3, tone: .5, zing: .7, grit: .3 }, { lvl: .5 })] },
    { name: "Staff twirl", vary: .3, layers: [ly("whoosh", 1, { speed: .6, length: .75, size: .45, tone: .45, pass: 0, spin: .55, zing: .3, grit: .25 }, { move: 5, spread: .2 })] },
    { name: "Chain whip", vary: .35, layers: [ly("whoosh", 2, { speed: .8, length: .35, size: .4, tone: .3, pass: .3, zing: .5, grit: .35 }), ly("impact", 1, { force: .8, size: .15, hard: 1, weight: .1, punch: .8, grit: .6, debris: .4, tail: .2 }, { dly: 240, lvl: .7 })] },
    { name: "Arrow flyby", vary: .3, layers: [ly("whoosh", 3, { speed: .75, length: .45, size: .35, tone: .55, pass: .85, zing: .4, grit: .2 }, { send: .35, move: 3 })] },
    { name: "Arrow into wood", vary: .3, layers: [ly("whoosh", 3, { speed: .75, length: .2, size: .35, tone: .5, pass: .3, zing: .4, grit: .2 }, { lvl: .6 }), ly("impact", 2, { force: .9, size: .35, hard: .95, weight: .35, punch: .8, grit: .4, debris: .2, tail: .3 }, { dly: 130, lvl: 1 })] },
    { name: "Axe heavy swing", vary: .3, layers: [ly("whoosh", 5, { speed: .6, length: .5, size: .55, tone: .35, pass: .2, zing: .25, grit: .4 }), ly("whoosh", 4, { speed: .55, length: .45, size: .6, tone: .15, pass: .2, zing: 0, grit: .2 }, { lvl: .4, spread: .4 })] },
    { name: "Body blow", vary: .35, layers: [ly("whoosh", 4, { speed: .65, length: .12, size: .5, tone: .2, pass: 0, zing: 0, grit: .3 }, { lvl: .5 }), ly("impact", 4, { force: .95, size: .5, hard: .5, weight: .7, punch: .9, grit: .45, debris: 0, tail: .3 }, { dly: 70, send: .15 }), ly("impact", 2, { force: .6, size: .8, hard: .4, weight: .3, punch: .6, grit: .3, debris: 0, tail: .2 }, { dly: 72, lvl: .45, pitch: -5 })] },
    { name: "Shield bash", vary: .3, layers: [ly("impact", 1, { force: .95, size: .6, hard: .75, weight: .55, punch: .8, grit: .5, debris: .15, tail: .3 }), ly("impact", 2, { force: .8, size: .7, hard: .5, weight: .5, punch: .7, grit: .35, debris: 0, tail: .3 }, { lvl: .7, pitch: -3, spread: .3 })] },
    { name: "Stone smash", vary: .35, layers: [ly("impact", 3, { force: 1, size: .55, hard: .85, weight: .8, punch: .8, grit: .5, debris: .7, tail: .45 }, { send: .35, spread: .3 }), ly("impact", 0, { force: .6, size: .9, hard: .5, weight: .2, punch: .4, grit: .6, debris: 0, tail: .3 }, { lvl: .35, pitch: -7 })] },
    { name: "Glass shatter", vary: .4, layers: [ly("impact", 5, { force: .9, size: .45, hard: .95, weight: .25, punch: .5, grit: .3, debris: .75, tail: .45 }, { send: .3, spread: .5 }), ly("impact", 3, { force: .6, size: .3, hard: .9, weight: .2, punch: .6, grit: .3, debris: .2, tail: .2 }, { lvl: .45 })] },
    { name: "Trailer hit", vary: .2, layers: [ly("impact", 0, { force: 1, size: .85, hard: .75, weight: 1, punch: .85, grit: .55, debris: .2, tail: .85 }, { send: .5, spread: .25 }), ly("impact", 3, { force: .9, size: .9, hard: .65, weight: .9, punch: .9, grit: .5, debris: .35, tail: .6 }, { lvl: .65, spread: .4 }), ly("impact", 4, { force: 1, size: .9, hard: .5, weight: .6, punch: 1, grit: .4, debris: 0, tail: .4 }, { lvl: .55, pitch: -4, send: .1 })] },
    { name: "Braam", vary: .15, layers: [ly("braam", 0, { root: .43, swell: .15, length: .45, brass: .8, growl: .5, stack: .75, drop: 0, res: .4, grit: .6 }, { send: .45, spread: .4 }), ly("impact", 3, { force: .85, size: .95, hard: .4, weight: 1, punch: .7, grit: .4, debris: 0, tail: .55 }, { lvl: .6, send: .3 })] },
    { name: "Braam drop", vary: .15, layers: [ly("braam", 2, { root: .5, swell: .15, length: .55, brass: .9, growl: .75, stack: 1, drop: .55, res: .6, grit: .8 }, { send: .5, spread: .5 }), ly("sweep", 1, { length: .45, range: .55, noise: .25, pulse: .3, tension: .4, tone: .4, grit: .4 }, { lvl: .5, send: .3 })] },
    { name: "Riser to hit", vary: .15, layers: [ly("sweep", 0, { length: .38, range: .65, noise: .55, pulse: .6, tension: .55, tone: .6, grit: .45 }, { send: .4, move: 5, spread: .3 }), ly("impact", 0, { force: 1, size: .8, hard: .75, weight: 1, punch: .9, grit: .55, debris: .15, tail: .75 }, { dly: 2800, send: .5, spread: .3 }), ly("impact", 3, { force: 1, size: .9, hard: .6, weight: .9, punch: .9, grit: .5, debris: .3, tail: .5 }, { dly: 2800, lvl: .6 })] },
    { name: "Suck to boom", vary: .2, layers: [ly("sweep", 2, { length: .18, range: .5, noise: .6, pulse: 0, tension: .5, tone: .7, grit: .4 }, { send: .35, move: 4 }), ly("impact", 3, { force: 1, size: .95, hard: .55, weight: 1, punch: .9, grit: .55, debris: .4, tail: .75 }, { dly: 1250, send: .45, spread: .35 }), ly("sweep", 1, { length: .3, range: .55, noise: .2, pulse: .2, tension: .4, tone: .4, grit: .4 }, { dly: 1250, lvl: .6, send: .3 }), ly("braam", 2, { root: .4, swell: 0, length: .15, brass: .9, growl: .6, stack: .75, res: .5, grit: .8 }, { dly: 1250, lvl: .5, send: .4, spread: .5 })] }
  ];
  return Engine;
}
