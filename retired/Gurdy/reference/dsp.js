function DSP() {
  "use strict";
  const TAU = Math.PI * 2;
  const rnd = () => Math.random() * 2 - 1;
  const mtof = m => 440 * Math.pow(2, (m - 69) / 12);
  const T60 = (t, sr) => Math.exp(-6.9 / (Math.max(0.002, t) * sr));

  // ---------- primitives ----------
  class Biq {
    constructor() { this.b0 = 1; this.b1 = 0; this.b2 = 0; this.a1 = 0; this.a2 = 0; this.z1 = 0; this.z2 = 0; }
    _w(sr, f, q) { const w = TAU * Math.min(Math.max(f, 10), sr * 0.45) / sr; return [Math.cos(w), Math.sin(w) / (2 * q)]; }
    bp(sr, f, q) { const [c, a] = this._w(sr, f, q), n = 1 / (1 + a); this.b0 = a * n; this.b1 = 0; this.b2 = -a * n; this.a1 = -2 * c * n; this.a2 = (1 - a) * n; return this; }
    lp(sr, f, q) { const [c, a] = this._w(sr, f, q), n = 1 / (1 + a); this.b0 = (1 - c) / 2 * n; this.b1 = (1 - c) * n; this.b2 = this.b0; this.a1 = -2 * c * n; this.a2 = (1 - a) * n; return this; }
    hp(sr, f, q) { const [c, a] = this._w(sr, f, q), n = 1 / (1 + a); this.b0 = (1 + c) / 2 * n; this.b1 = -(1 + c) * n; this.b2 = this.b0; this.a1 = -2 * c * n; this.a2 = (1 - a) * n; return this; }
    run(x) { const y = this.b0 * x + this.z1; this.z1 = this.b1 * x - this.a1 * y + this.z2; this.z2 = this.b2 * x - this.a2 * y; return y; }
  }
  function blep(t, dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1; }
    if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
    return 0;
  }
  class Env {
    constructor(sr, a, d, s, r) { this.sr = sr; this.v = 0; this.st = 1; this.set(a, d, s, r); }
    set(a, d, s, r) { this.ai = 1 / Math.max(1, a * this.sr); this.dc = Math.exp(-1 / (Math.max(0.001, d) * this.sr)); this.s = s; this.rc = Math.exp(-1 / (Math.max(0.001, r) * this.sr)); }
    off() { this.st = 3; }
    next() {
      if (this.st === 1) { this.v += this.ai; if (this.v >= 1) { this.v = 1; this.st = 2; } }
      else if (this.st === 2) this.v = this.s + (this.v - this.s) * this.dc;
      else this.v *= this.rc;
      return this.v;
    }
    get done() { return this.st === 3 && this.v < 1e-4; }
  }
  const panG = p => [Math.cos((p + 1) * Math.PI / 4), Math.sin((p + 1) * Math.PI / 4)];

  class Voice {
    constructor(e, vel, pan) { this.e = e; this.sr = e.sr; this.vel = vel; this.t = 0; this.gate = true; this.done = false; [this.gl, this.gr] = panG(pan); this.pk = 0; }
    out(L, R, i, y) { L[i] += y * this.gl; R[i] += y * this.gr; const a = y < 0 ? -y : y; this.pk = a > this.pk ? a : this.pk * 0.9997; }
    quiet() { return this.t > this.sr * 0.05 && this.pk < 1e-4; }
    off() { this.gate = false; if (this.env) this.env.off(); }
  }

  // ---------- melodic voices ----------
  // 0 Lute: double-course Karplus-Strong with pluck position and body resonances
  class Lute extends Voice {
    constructor(e, f, vel, m) {
      super(e, vel, (Math.random() - .5) * .5); this.m = m;
      this.ring = 0.5 + m[3] * 6;
      this.str = [this.mk(f, 0), this.mk(f * (1 + m[2] * 0.007), 0.7)];
      this.setG();
      const sr = this.sr; this.b1 = new Biq().bp(sr, 116, 3); this.b2 = new Biq().bp(sr, 247, 3); this.b3 = new Biq().bp(sr, 530, 2.5);
    }
    mk(f, lvl) {
      const sr = this.sr, m = this.m, N = sr / f; let size = 4; while (size < N + 4) size <<= 1;
      const buf = new Float32Array(size), n = Math.ceil(N), s = 0.5 - m[0] * 0.4;
      const pos = Math.max(1, Math.round(N * (0.09 + 0.16 * (1 - m[0])))), raw = new Float32Array(n), a = 0.12 + 0.85 * m[0];
      let lp = 0; for (let i = 0; i < n; i++) { lp += a * (rnd() - lp); raw[i] = lp; }
      for (let i = 0; i < n; i++) buf[i] = (raw[i] - (i >= pos ? raw[i - pos] : 0)) * (lvl || 1);
      return { buf, mask: size - 1, w: n, D: N - s, s, prev: 0, f, g: 1 };
    }
    setG() { for (const st of this.str) { const T = this.gate ? this.ring * Math.pow(220 / st.f, 0.35) : 0.15; st.g = Math.pow(10, -3 / (T * st.f)); } }
    off() { this.gate = false; this.setG(); }
    render(L, R, n) {
      const body = this.m[1], g = this.vel * 0.75;
      for (let i = 0; i < n; i++) {
        let y = 0;
        for (let k = 0; k < 2; k++) {
          const st = this.str[k], r = st.w - st.D, j = Math.floor(r), fr = r - j;
          const a = st.buf[j & st.mask], b = st.buf[(j + 1) & st.mask], v = a + (b - a) * fr;
          st.buf[st.w & st.mask] = ((1 - st.s) * v + st.s * st.prev) * st.g; st.prev = v; st.w++; y += v;
        }
        y = y + body * (this.b1.run(y) * 2.2 + this.b2.run(y) * 1.6 + this.b3.run(y) * 1.1);
        this.out(L, R, i, y * g); this.t++;
      }
      if (this.quiet()) this.done = true;
    }
  }

  // 1 Hurdy-gurdy: rosined-wheel bowed string, body formants, trompette buzz
  class Gurdy extends Voice {
    constructor(e, f, vel, m) {
      super(e, vel, (Math.random() - .5) * .3); const sr = this.sr; this.m = m; this.f = f; this.ph = Math.random();
      this.env = new Env(sr, 0.06, 0.3, 0.85, 0.2);
      this.f1 = new Biq().bp(sr, 480, 2.2); this.f2 = new Biq().bp(sr, 1150, 2.5); this.f3 = new Biq().bp(sr, 2700, 3);
      this.lp = new Biq().lp(sr, 900 + m[0] * 7000, 0.7); this.bz = new Biq().bp(sr, 2300, 3); this.j = 0; this.dog = 0;
    }
    render(L, R, n) {
      const m = this.m, sr = this.sr, dt = this.f / sr, g = this.vel * 0.3;
      for (let i = 0; i < n; i++) {
        const ev = this.env.next();
        this.j += 0.003 * (rnd() - this.j);
        this.ph += dt * (1 + this.j * m[2] * 0.8); if (this.ph >= 1) this.ph -= 1;
        let x = 2 * this.ph - 1 - blep(this.ph, dt) + rnd() * m[2] * 0.15;
        if (m[3] > 0.01) {
          this.dog += (6 + m[3] * 8) / sr; if (this.dog >= 1) this.dog -= 1;
          const gate = this.dog < 0.3 ? 1 : 0.1;
          x += m[3] * this.bz.run(Math.tanh(x * 8) * gate) * 2.2;
        }
        const y = this.lp.run(x) * 0.5 + (this.f1.run(x) * 1.3 + this.f2.run(x) * 1.0 + this.f3.run(x) * 0.6) * (0.3 + m[1]);
        this.out(L, R, i, y * ev * g); this.t++;
      }
      if (this.env.done) this.done = true;
    }
  }

  // 2 Shawm / 3 Bagpipe chanter: double-reed pulse source, nasal formants
  class Reed extends Voice {
    constructor(e, f, vel, m, pipe) {
      super(e, vel, pipe ? 0 : (Math.random() - .5) * .3); const sr = this.sr; this.m = m; this.pipe = pipe;
      this.cf = f; this.tf = f; this.ph = 0; this.sub = 0; this.dr = 0; this.grace = 0;
      this.env = new Env(sr, pipe ? 0.012 : 0.035, 0.2, 0.92, pipe ? 0.06 : 0.09);
      const q = 2 + m[1] * 9;
      this.fa = new Biq().bp(sr, pipe ? 950 : 1150, q); this.fb = new Biq().bp(sr, pipe ? 1900 : 2500, q * 0.7); this.fc = new Biq().bp(sr, 3400, 3);
      this.lp = new Biq().lp(sr, 1800 + m[0] * 9000, 0.7); this.br = new Biq().bp(sr, 2100, 1.2);
    }
    legato(f, gf) { this.tf = f; if (gf) { this.cf = gf; this.grace = Math.round(this.sr * (0.012 + 0.035 * this.m[2])); } }
    render(L, R, n) {
      const m = this.m, sr = this.sr, pw = this.pipe ? 0.42 : 0.3, g = this.vel * (this.pipe ? 0.45 : 0.42);
      for (let i = 0; i < n; i++) {
        const ev = this.env.next();
        if (this.grace > 0) { if (--this.grace === 0) this.cf = this.tf; } else this.cf += (this.tf - this.cf) * 0.004;
        let fr = this.cf;
        if (this.pipe) { this.dr += 0.0004 * (rnd() - this.dr); fr *= 1 + this.dr * m[3] * 0.6; }
        else fr *= 1 + Math.sin(TAU * 5.3 * this.t / sr) * 0.002 * Math.min(1, this.t / sr);
        const dt = fr / sr;
        this.ph += dt; if (this.ph >= 1) this.ph -= 1;
        const p2 = (this.ph + 1 - pw) % 1;
        let x = (this.ph < pw ? 1 : -1) + blep(this.ph, dt) - blep(p2, dt);
        if (!this.pipe && m[3] > 0.01) { this.sub += dt / 2; if (this.sub >= 1) this.sub -= 1; x += (this.sub < 0.5 ? 1 : -1) * m[3] * 0.35; }
        if (!this.pipe) x += this.br.run(rnd()) * m[2] * 1.2;
        const y = this.lp.run(x) * 0.35 + this.fa.run(x) * (1 + m[1] * 1.5) + this.fb.run(x) * 0.8 + this.fc.run(x) * 0.45;
        this.out(L, R, i, y * ev * g); this.t++;
      }
      if (this.env.done) this.done = true;
    }
  }

  // 4 Recorder: near-sine with breath noise, onset chiff, delayed vibrato
  class Flute extends Voice {
    constructor(e, f, vel, m) {
      super(e, vel, (Math.random() - .5) * .4); const sr = this.sr; this.m = m; this.f = f; this.ph = 0; this.vph = Math.random() * TAU;
      this.env = new Env(sr, 0.045, 0.15, 0.9, 0.1); this.bb = new Biq().bp(sr, f, 7); this.bc = new Biq().bp(sr, Math.min(f * 3.2, 9000), 1.5); this.ce = 1; this.cd = T60(0.05, sr);
    }
    render(L, R, n) {
      const m = this.m, sr = this.sr, g = this.vel * 0.75;
      for (let i = 0; i < n; i++) {
        const ev = this.env.next(), ts = this.t / sr;
        let vib = 0; if (ts > 0.25) { this.vph += TAU * 5.2 / sr; vib = Math.sin(this.vph) * m[3] * 0.009 * Math.min(1, (ts - 0.25) / 0.4); }
        this.ph += this.f * (1 + vib) / sr; if (this.ph >= 1) this.ph -= 1;
        const p = TAU * this.ph, x = Math.sin(p) + m[0] * (0.35 * Math.sin(2 * p) + 0.2 * Math.sin(3 * p) + 0.08 * Math.sin(4 * p));
        const nz = rnd(), br = this.bb.run(nz) * m[1] * 1.6 + nz * m[1] * 0.025, ch = this.bc.run(nz) * this.ce * m[2] * 3;
        this.ce *= this.cd;
        this.out(L, R, i, ((x * 0.5 + br) * ev + ch) * g); this.t++;
      }
      if (this.env.done) this.done = true;
    }
  }

  // 5 Herald horn: natural trumpet, brightness follows loudness, lip scoop
  class Horn extends Voice {
    constructor(e, f, vel, m) {
      super(e, vel, (Math.random() - .5) * .3); const sr = this.sr; this.m = m; this.f = f; this.ph = 0; this.vph = 0;
      this.env = new Env(sr, 0.07, 0.3, 0.8, 0.12); this.lp = new Biq(); this.sc = 1 - Math.pow(2, -m[1] * 3 / 12); this.scc = T60(0.12, sr); this.lp.lp(sr, f * 2, 0.9);
    }
    render(L, R, n) {
      const m = this.m, sr = this.sr, g = this.vel * 0.42;
      for (let i = 0; i < n; i++) {
        const ev = this.env.next(), ts = this.t / sr;
        if ((this.t & 15) === 0) this.lp.lp(sr, Math.min(16000, this.f * (1.2 + (2 + 11 * m[0]) * ev * ev)), 0.9);
        this.sc *= this.scc;
        let vib = 0; if (ts > 0.3) { this.vph += TAU * 5 / sr; vib = Math.sin(this.vph) * m[3] * 0.007 * Math.min(1, (ts - 0.3) / 0.5); }
        const dt = this.f * (1 - this.sc) * (1 + vib) / sr;
        this.ph += dt; if (this.ph >= 1) this.ph -= 1;
        const x = Math.tanh((2 * this.ph - 1 - blep(this.ph, dt)) * 1.8) + rnd() * m[2] * 0.25 * ev;
        this.out(L, R, i, this.lp.run(x) * ev * g); this.t++;
      }
      if (this.env.done) this.done = true;
    }
  }

  // 6 Chant: three glottal sources through a morphing vowel formant bank
  const VOW = [[350, 600, 2400, 2675, 0, -20, -32, -28], [400, 750, 2400, 2600, 0, -11, -21, -20], [600, 1040, 2250, 2450, 0, -7, -9, -9], [400, 1620, 2400, 2800, 0, -12, -9, -12], [270, 1850, 2600, 3050, 0, -24, -16, -22]];
  const BW = [80, 90, 120, 130];
  function vowelAt(v) { const x = Math.max(0, Math.min(0.9999, v)) * 4, i = Math.floor(x), f = x - i, a = VOW[i], b = VOW[i + 1]; return a.map((q, k) => q + (b[k] - q) * f); }
  class Formants {
    constructor(sr, scale) { this.sr = sr; this.sc = scale || 1; this.f = [0, 1, 2, 3].map(() => new Biq()); this.g = [1, 1, 1, 1]; }
    set(v) { const p = vowelAt(v); for (let k = 0; k < 4; k++) { const fr = p[k] * this.sc; this.f[k].bp(this.sr, fr, fr / BW[k]); this.g[k] = Math.pow(10, p[k + 4] / 20); } }
    run(x) { const f = this.f, g = this.g; return f[0].run(x) * g[0] + f[1].run(x) * g[1] + f[2].run(x) * g[2] + f[3].run(x) * g[3]; }
  }
  class Choir extends Voice {
    constructor(e, f, vel, m) {
      super(e, vel, (Math.random() - .5) * .6); const sr = this.sr; this.m = m; this.f = f;
      this.ph = [0, 0.3, 0.6]; this.vp = [0, 1, 2].map(() => Math.random() * TAU); this.vr = [4.6, 5.1, 5.5]; this.tl = 0;
      this.env = new Env(sr, 0.22, 0.4, 0.9, 0.45); this.fm = new Formants(sr); this.fm.set(m[0]);
    }
    render(L, R, n) {
      const m = this.m, sr = this.sr, g = this.vel * 1.25, sp = m[1] * 0.012;
      for (let i = 0; i < n; i++) {
        if ((this.t & 63) === 0) this.fm.set(m[0]);
        const ev = this.env.next(); let s = 0;
        for (let k = 0; k < 3; k++) {
          this.vp[k] += TAU * this.vr[k] / sr;
          const dt = this.f * (1 + (k - 1) * sp + Math.sin(this.vp[k]) * m[3] * 0.012) / sr;
          let p = this.ph[k] + dt; if (p >= 1) p -= 1; this.ph[k] = p;
          s += 2 * p - 1 - blep(p, dt);
        }
        this.tl += 0.35 * (s - this.tl);
        const x = this.tl + rnd() * m[2] * 0.6;
        this.out(L, R, i, this.fm.run(x) * ev * g); this.t++;
      }
      if (this.env.done) this.done = true;
    }
  }

  // 7 Bells: additive inharmonic partials (hum, prime, tierce, quint, nominal...)
  const BR = [0.5, 1, 1.19, 1.5, 2, 2.51, 2.66, 3.01, 4.17, 5.43], BA = [0.5, 1, 0.55, 0.35, 0.6, 0.3, 0.22, 0.18, 0.12, 0.08], BT = [1.4, 1, 0.8, 0.7, 0.6, 0.45, 0.4, 0.35, 0.25, 0.18];
  class Bell extends Voice {
    constructor(e, f, vel, m) {
      super(e, vel, (Math.random() - .5) * .6); const sr = this.sr; this.p = [];
      for (let i = 0; i < BR.length; i++) {
        const fr = f * Math.pow(BR[i], 1 + 0.05 * m[2]); if (fr > sr * 0.45) continue;
        const a = BA[i] * (i === 0 ? m[1] * 1.6 : 1) * (i >= 4 ? 0.25 + m[0] * 1.2 : 1);
        const T = (0.6 + m[3] * 7) * BT[i] * Math.pow(440 / f, 0.4), w = TAU * fr / sr;
        this.p.push({ re: 1, im: 0, c: Math.cos(w), s: Math.sin(w), a, d: T60(T, sr) });
      }
      this.click = 0.2 + m[0] * 0.5; this.cd = T60(0.006, sr); this.pn = 0;
    }
    off() { this.gate = false; }
    render(L, R, n) {
      const g = this.vel * 0.22;
      for (let i = 0; i < n; i++) {
        let y = 0;
        for (const q of this.p) { const r = q.re * q.c - q.im * q.s; q.im = q.re * q.s + q.im * q.c; q.re = r; y += q.im * q.a; q.a *= q.d; }
        const nz = rnd(); y += (nz - this.pn) * this.click; this.pn = nz; this.click *= this.cd;
        this.out(L, R, i, y * g); this.t++;
      }
      if (this.quiet()) this.done = true;
    }
  }

  // Bourdon: open-fifth drone strings
  class Drone {
    constructor(sr) { this.sr = sr; this.a = 0; this.ph = [0, 0.33, 0.66]; this.f = [73, 110, 146]; this.tf = this.f.slice(); this.lp = [new Biq().lp(sr, 1600, .7), new Biq().lp(sr, 1600, .7)]; this.bp = new Biq().bp(sr, 520, 2); this.j = 0; }
    tune(midi) { this.tf = [mtof(midi - 12), mtof(midi - 5), mtof(midi)]; }
    render(L, R, n, on, lvl) {
      const tgt = on ? lvl : 0; if (!on && this.a < 1e-5) { this.a = 0; return; }
      const sr = this.sr;
      for (let i = 0; i < n; i++) {
        this.a += (tgt - this.a) * 0.00025; this.j += 0.002 * (rnd() - this.j);
        let l = 0, r = 0;
        for (let k = 0; k < 3; k++) {
          this.f[k] += (this.tf[k] - this.f[k]) * 0.001;
          const dt = this.f[k] * (1 + this.j * 0.15) / sr; let p = this.ph[k] + dt; if (p >= 1) p -= 1; this.ph[k] = p;
          const s = (2 * p - 1 - blep(p, dt)) * (k === 2 ? 0.35 : 1);
          if (k === 0) l += s; else if (k === 1) r += s; else { l += s * .5; r += s * .5; }
        }
        const b = this.bp.run(l + r) * 0.6;
        L[i] += (this.lp[0].run(l) + b) * this.a * 0.22; R[i] += (this.lp[1].run(r) + b) * this.a * 0.22;
      }
    }
  }

  // ---------- percussion ----------
  // spec: m modes [f, amp, t60], drop (start pitch ratio), dt (drop time), n noise [f, q, amp, t60], hits [[sec, gain]]
  const KIT = [
    { name: "Frame drum", m: [[68, 1, .5], [109, .5, .32], [149, .35, .25], [186, .25, .2]], drop: 1.3, dt: .04, n: [[120, 1, .35, .04], [1800, .8, .12, .03]] },
    { name: "Frame slap", m: [[340, .5, .09], [530, .4, .07]], n: [[2600, 1.2, 1.1, .04]] },
    { name: "Battle tom", m: [[92, 1, .7], [150, .45, .45], [203, .3, .35]], drop: 1.7, dt: .09, n: [[420, 1, .3, .06]] },
    { name: "Tabor", m: [[185, .8, .16], [296, .4, .12]], drop: 1.15, dt: .02, n: [[3600, .7, .9, .16]] },
    { name: "Tambourine", m: [[6400, .22, .2], [8100, .18, .18], [9600, .16, .15], [11200, .13, .13]], n: [[9000, .8, .7, .1]], hits: [[0, 1], [.009, .6], [.019, .4], [.031, .25]] },
    { name: "Clapper", m: [[1150, .7, .045], [1880, .45, .035]], n: [[1500, 2, .9, .014]], hits: [[0, 1], [.013, .7]] },
    { name: "Hooves", m: [[620, .8, .055], [1040, .45, .045]], n: [[900, 1.5, .5, .012]], hits: [[0, 1], [.085, .7]] },
    { name: "Handbell", m: [[1046, 1, 1.8], [2520, .45, 1.1], [2830, .3, .9], [4210, .18, .55], [5420, .1, .35]], n: [[6000, 1, .4, .004]] },
    { name: "Anvil", m: [[1520, 1, 1.3], [3870, .6, 1], [4520, .5, .85], [6910, .3, .55]], n: [[5000, 1, .8, .006]] },
    { name: "Sword clash", m: [[2350, .6, 1], [3410, .5, .8], [4980, .4, .65], [6220, .35, .55], [8090, .25, .45]], n: [[6200, .6, .9, .14]], hits: [[0, 1], [.055, .55]] },
    { name: "Huzzah", special: "shout" },
    { name: "Dragon", special: "dragon" }
  ];
  class Drum extends Voice {
    constructor(e, spec, vel, tune, dec) {
      super(e, vel, spec.pan || 0); const sr = this.sr;
      this.modes = spec.m.map(([f, a, t]) => ({ w: TAU * f * tune / sr, a0: a * vel, a: 0, d: T60(t * dec, sr), ph: 0 }));
      this.nz = (spec.n || []).map(([f, q, a, t]) => ({ bq: new Biq().bp(sr, f * tune, q), a0: a * vel, a: 0, d: T60(t * dec, sr) }));
      this.drop = (spec.drop || 1) - 1; this.de = 1; this.dc = T60(spec.dt || .01, sr) ;
      this.hits = (spec.hits || [[0, 1]]).map(([s, g]) => [Math.round(s * sr), g]); this.hi = 0;
    }
    off() { }
    render(L, R, n) {
      for (let i = 0; i < n; i++) {
        if (this.hi < this.hits.length && this.t === this.hits[this.hi][0]) {
          const g = this.hits[this.hi++][1]; for (const m of this.modes) m.a = m.a0 * g; for (const z of this.nz) z.a = z.a0 * g; this.de = 1;
        }
        const r = 1 + this.drop * this.de; this.de *= this.dc;
        let y = 0; for (const m of this.modes) { m.ph += m.w * r; y += Math.sin(m.ph) * m.a; m.a *= m.d; }
        const w = rnd(); for (const z of this.nz) { y += z.bq.run(w) * z.a; z.a *= z.d; }
        this.out(L, R, i, y * 0.6); this.t++;
      }
      if (this.hi >= this.hits.length && this.quiet()) this.done = true;
    }
  }
  class Shout extends Voice {
    constructor(e, vel, tune) {
      super(e, vel, 0); const sr = this.sr; this.f = [0, 1, 2, 3].map(() => 190 * tune * (1 + rnd() * 0.07)); this.ph = [0, .2, .5, .7];
      this.fa = new Formants(sr); this.fa.set(0.5); this.env = new Env(sr, 0.02, 0.32, 0, 0.1); this.tl = 0; this.gl2 = 1;
    }
    off() { }
    render(L, R, n) {
      const sr = this.sr;
      for (let i = 0; i < n; i++) {
        const ev = this.env.next(), ts = this.t / sr, bend = 1 - 0.22 * Math.min(1, ts / 0.4);
        if ((this.t & 63) === 0) this.fa.set(0.5 - 0.22 * Math.min(1, ts / 0.35));
        let s = 0; for (let k = 0; k < 4; k++) { const dt = this.f[k] * bend / sr; let p = this.ph[k] + dt; if (p >= 1) p -= 1; this.ph[k] = p; s += 2 * p - 1 - blep(p, dt); }
        this.tl += 0.4 * (s - this.tl);
        this.out(L, R, i, this.fa.run(this.tl + rnd() * 0.8) * ev * this.vel * 1.1); this.t++;
      }
      if (this.env.done || this.t > sr * 1.2) this.done = true;
    }
  }
  class Dragon extends Voice {
    constructor(e, vel, tune) {
      super(e, vel, 0); const sr = this.sr; this.tune = tune; this.ph = 0; this.am = 0; this.j = 0;
      this.fa = new Formants(sr, 0.55); this.fa.set(0.22); this.lp = new Biq(); this.lp.lp(sr, 1400, 0.8);
    }
    off() { }
    render(L, R, n) {
      const sr = this.sr, dur = 1.9;
      for (let i = 0; i < n; i++) {
        const ts = this.t / sr, ev = ts < 0.22 ? ts / 0.22 : ts < 0.8 ? 1 : Math.max(0, 1 - (ts - 0.8) / (dur - 0.8));
        if ((this.t & 31) === 0) this.lp.lp(sr, 250 + 1300 * Math.max(0, 1 - ts / 1.4), 0.8);
        this.j += 0.02 * (rnd() - this.j);
        const f = 52 * this.tune * (1 + this.j * 1.5) * (ts < 0.25 ? 0.85 + 0.6 * ts : 1);
        const dt = f / sr; this.ph += dt; if (this.ph >= 1) this.ph -= 1;
        this.am += TAU * 27 / sr;
        const rough = 0.6 + 0.4 * Math.sin(this.am + this.j * 6);
        const nz = rnd(), src = (2 * this.ph - 1) * 0.8 + nz * 0.5;
        const y = this.fa.run(src) * rough * 1.6 + this.lp.run(nz) * 0.35;
        this.out(L, R, i, Math.tanh(y * 1.5) * ev * this.vel * 0.7); this.t++;
      }
      if (this.t > sr * dur) this.done = true;
    }
  }

  // ---------- effects ----------
  class Comb { constructor(n) { this.b = new Float32Array(n); this.i = 0; this.s = 0; } run(x, fb, d) { const y = this.b[this.i]; this.s = y * (1 - d) + this.s * d; this.b[this.i] = x + this.s * fb; if (++this.i >= this.b.length) this.i = 0; return y; } }
  class AP { constructor(n) { this.b = new Float32Array(n); this.i = 0; } run(x) { const b = this.b[this.i], y = b - x; this.b[this.i] = x + b * 0.5; if (++this.i >= this.b.length) this.i = 0; return y; } }
  class Crypt {
    constructor(sr) {
      const k = sr / 44100, C = [1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617], A = [556, 441, 341, 225];
      this.cl = C.map(n => new Comb(Math.round(n * k))); this.cr = C.map(n => new Comb(Math.round((n + 23) * k)));
      this.al = A.map(n => new AP(Math.round(n * k))); this.ar = A.map(n => new AP(Math.round((n + 23) * k))); this.l = 0; this.r = 0;
    }
    run(xl, xr, fb, d) {
      const x = (xl + xr) * 0.015; let l = 0, r = 0;
      for (let i = 0; i < 8; i++) { l += this.cl[i].run(x, fb, d); r += this.cr[i].run(x, fb, d); }
      for (let i = 0; i < 4; i++) { l = this.al[i].run(l); r = this.ar[i].run(r); }
      this.l = l * 3; this.r = r * 3;
    }
  }
  class Well {
    constructor(sr) { this.sr = sr; this.n = 1 << Math.ceil(Math.log2(sr * 3)); this.bl = new Float32Array(this.n); this.br = new Float32Array(this.n); this.w = 0; this.lo = 0; this.fl = 0; this.fr = 0; this.l = 0; this.r = 0; }
    rd(b, D) { const p = this.w - D, i = Math.floor(p), f = p - i, m = this.n - 1, a = b[i & m]; return a + (b[(i + 1) & m] - a) * f; }
    run(xl, xr, D, fb) {
      this.lo += TAU * 0.35 / this.sr; const d = Math.min(this.n - 4, D * (1 + 0.002 * Math.sin(this.lo)));
      const yl = this.rd(this.bl, d), yr = this.rd(this.br, d);
      this.fl += 0.35 * (yl - this.fl); this.fr += 0.35 * (yr - this.fr);
      const m = this.n - 1; this.bl[this.w & m] = (xl + xr) * 0.5 + this.fr * fb; this.br[this.w & m] = this.fl * fb; this.w++;
      this.l = yl; this.r = yr;
    }
  }
  class Consort {
    constructor(sr) { this.sr = sr; this.n = 4096; this.b = new Float32Array(this.n); this.w = 0; this.p = [0, 2, 4]; this.l = 0; this.r = 0; }
    run(x) {
      const sr = this.sr, m = this.n - 1; this.b[this.w & m] = x; const t = [];
      for (let k = 0; k < 3; k++) {
        this.p[k] += TAU * [0.53, 0.79, 1.13][k] / sr;
        const D = sr * (0.014 + k * 0.004 + 0.0022 * Math.sin(this.p[k])), q = this.w - D, i = Math.floor(q), f = q - i, a = this.b[i & m];
        t.push(a + (this.b[(i + 1) & m] - a) * f);
      }
      this.w++; this.l = (t[0] + t[1]) * 0.5; this.r = (t[1] + t[2]) * 0.5;
    }
  }

  // ---------- engine ----------
  const MODES = { Dorian: [0, 2, 3, 5, 7, 9, 10], Phrygian: [0, 1, 3, 5, 7, 8, 10], Lydian: [0, 2, 4, 6, 7, 9, 11], Mixolydian: [0, 2, 4, 5, 7, 9, 10], Aeolian: [0, 2, 3, 5, 7, 8, 10], Ionian: [0, 2, 4, 5, 7, 9, 11] };
  const B = 32;

  class Engine {
    constructor(sr, post) {
      this.sr = sr; this.post = post || (() => { }); this.voices = [];
      this.macros = [[.5, .6, .5, .5], [.5, .5, .3, .3], [.6, .5, .3, .2], [.6, .5, .5, .3], [.4, .4, .5, .5], [.6, .5, .3, .3], [.4, .5, .2, .4], [.5, .5, .3, .5]];
      this.inst = 0; this.root = 2; this.mode = MODES.Dorian; this.oct = 0;
      this.p = { bpm: 120, swing: 0, rv: 0.3, size: 0.6, ec: 0.15, fb: 0.35, cons: 0.25, drive: 0.15, kpitch: 0.5, kdec: 0.5, klvl: 0.8, vol: 0.8, drone: 0, dlvl: 0.5 };
      this.pat = { drums: Array.from({ length: 12 }, () => new Uint8Array(16)), mel: new Int8Array(16) };
      this.playing = false; this.step = -1; this.ctr = 0;
      const z = () => new Float32Array(B); this.mL = z(); this.mR = z(); this.dL = z(); this.dR = z();
      this.drone = new Drone(sr); this.drone.tune(this.base());
      this.crypt = new Crypt(sr); this.well = new Well(sr); this.cons = new Consort(sr);
      this.rn = 1 << Math.ceil(Math.log2(sr * 8)); this.rl = new Float32Array(this.rn); this.rr = new Float32Array(this.rn); this.rw = 0;
      this.pk = new Uint8Array(8); this.st = -1; this.stS = 0; this.stL = 1; this.stP = 0; this.ts = 0; this.tsR = 1; this.tsOn = false;
      this.lpC = 20000; this.hpC = 15; this.flp = [new Biq(), new Biq()]; this.fhp = [new Biq(), new Biq()]; this.cr = [0, 0]; this.crc = 0;
    }
    base() { return 48 + this.root + 12 * this.oct; }
    deg2midi(d) { const i = d - 1, o = Math.floor(i / 7), k = ((i % 7) + 7) % 7; return this.base() + 12 * o + this.mode[k]; }
    stepLen() { return this.sr * 60 / this.p.bpm / 4; }
    msg(d) {
      switch (d.t) {
        case "on": this.noteOn(d.id, d.midi != null ? d.midi : this.deg2midi(d.deg), d.vel || 0.85); break;
        case "off": this.noteOff(d.id); break;
        case "drum": this.drum(d.pad, d.vel || 0.9); break;
        case "inst": this.inst = d.v; break;
        case "macro": this.macros[d.inst][d.k] = d.v; break;
        case "macros": this.macros = d.v.map(a => a.slice()); break;
        case "p": this.p[d.k] = d.v; break;
        case "scale": this.root = d.root; this.mode = MODES[d.mode] || MODES.Dorian; this.oct = d.oct || 0; this.drone.tune(48 + this.root); break;
        case "pat": d.drums.forEach((r, i) => { for (let s = 0; s < 16; s++) this.pat.drums[i][s] = r[s] ? 1 : 0; }); for (let s = 0; s < 16; s++) this.pat.mel[s] = d.mel[s] | 0; break;
        case "play": if (d.on && !this.playing) { this.playing = true; this.step = -1; this.ctr = 0; } else if (!d.on) { this.playing = false; this.noteOff("seq"); this.post({ t: "step", s: -1 }); } break;
        case "punch": this.punch(d.i, d.on); break;
        case "panic": this.voices.length = 0; break;
      }
    }
    noteOn(id, midi, vel, inst) {
      if (inst == null) inst = this.inst; const f = mtof(midi), m = this.macros[inst];
      if (inst === 3) {
        const v = this.voices.find(v => v.pipe && v.gate);
        if (v) { v.legato(f, mtof(midi + 2)); v.id = id; return; }
      }
      let v;
      switch (inst) {
        case 0: v = new Lute(this, f, vel, m); break;
        case 1: v = new Gurdy(this, f, vel, m); break;
        case 2: v = new Reed(this, f, vel, m, false); break;
        case 3: v = new Reed(this, f, vel, m, true); v.legato(f, mtof(midi + 2)); break;
        case 4: v = new Flute(this, f, vel, m); break;
        case 5: v = new Horn(this, f, vel, m); break;
        case 6: v = new Choir(this, f, vel, m); break;
        default: v = new Bell(this, f, vel, m);
      }
      v.id = id; v.kind = 0; this.add(v);
    }
    noteOff(id) { for (const v of this.voices) if (v.id === id && v.gate) { v.off(); v.id = null; } }
    drum(pad, vel) {
      const s = KIT[pad]; if (!s) return; const tune = Math.pow(2, (this.p.kpitch - 0.5) * 14 / 12), dec = 0.4 + this.p.kdec * 1.2;
      for (const v of this.voices) if (v.pad === pad && v.t > this.sr * 0.03 && (pad === 10 || pad === 11)) v.done = true;
      const v = s.special === "shout" ? new Shout(this, vel, tune) : s.special === "dragon" ? new Dragon(this, vel, tune) : new Drum(this, s, vel, tune, dec);
      v.kind = 1; v.pad = pad; this.add(v);
    }
    add(v) { this.voices.push(v); if (this.voices.length > 32) { const i = this.voices.findIndex(x => !x.gate || x.kind === 1); this.voices.splice(i < 0 ? 0 : i, 1); } }
    punch(i, on) {
      this.pk[i] = on ? 1 : 0;
      if (i <= 2) {
        if (on) { this.stL = Math.max(64, Math.round(this.stepLen() * [2, 1, 0.5][i])); this.stS = (this.rw - this.stL + this.rn) % this.rn; this.stP = 0; this.st = i; }
        else if (this.st === i) this.st = -1;
      }
      if (i === 5) { if (on) { this.tsOn = true; this.ts = this.rw; this.tsR = 1; } else this.tsOn = false; }
    }
    doStep(s) {
      for (let p = 0; p < 12; p++) if (this.pat.drums[p][s]) this.drum(p, s % 4 === 0 ? 0.95 : 0.8);
      const v = this.pat.mel[s];
      if (v !== -1) { if (!(v > 0 && this.inst === 3)) this.noteOff("seq"); if (v > 0) this.noteOn("seq", this.deg2midi(v), 0.85); }
      this.post({ t: "step", s });
    }
    process(L, R, n) {
      for (let off = 0; off < n; off += B) { const len = Math.min(B, n - off); this.block(L, R, off, len); }
    }
    block(L, R, off, n) {
      if (this.playing) {
        this.ctr -= n;
        while (this.ctr <= 0) { this.step = (this.step + 1) % 16; this.doStep(this.step); const sw = this.p.swing * 0.6; this.ctr += this.stepLen() * (this.step % 2 === 0 ? 1 + sw : 1 - sw); }
      }
      const mL = this.mL, mR = this.mR, dL = this.dL, dR = this.dR, sr = this.sr, p = this.p;
      mL.fill(0); mR.fill(0); dL.fill(0); dR.fill(0);
      for (const v of this.voices) { if (v.kind) v.render(dL, dR, n); else v.render(mL, mR, n); }
      this.voices = this.voices.filter(v => !v.done);
      this.drone.render(mL, mR, n, p.drone > 0, p.dlvl);
      // punch-in filter targets
      this.lpC = this.pk[3] ? Math.max(260, this.lpC * Math.pow(0.996, n)) : Math.min(20000, this.lpC * Math.pow(1.02, n));
      this.hpC = this.pk[4] ? Math.min(2600, this.hpC * Math.pow(1.004, n)) : Math.max(15, this.hpC * Math.pow(0.97, n));
      if (this.lpC < 19000) for (const f of this.flp) f.lp(sr, this.lpC, 1.4);
      if (this.hpC > 20) for (const f of this.fhp) f.hp(sr, this.hpC, 1.2);
      const cath = this.pk[6], fb = cath ? 0.985 : 0.7 + p.size * 0.27, damp = cath ? 0.1 : 0.2 + (1 - p.size) * 0.3, rv = cath ? 1 : p.rv;
      const D = this.stepLen() * 3, kl = p.klvl, drv = 1 + p.drive * 6, dn = Math.tanh(drv);
      for (let i = 0; i < n; i++) {
        this.cons.run((mL[i] + mR[i]) * 0.5);
        let ml = mL[i] + this.cons.l * p.cons * 1.4, mr = mR[i] + this.cons.r * p.cons * 1.4;
        const dl = dL[i] * kl, dr = dR[i] * kl;
        this.crypt.run(ml + dl * 0.5, mr + dr * 0.5, fb, damp);
        this.well.run(ml + dl * 0.3, mr + dr * 0.3, D, p.fb);
        let l = ml + dl + this.crypt.l * rv + this.well.l * p.ec * 1.3, r = mr + dr + this.crypt.r * rv + this.well.r * p.ec * 1.3;
        if (p.drive > 0.01) { l = Math.tanh(l * drv) / dn; r = Math.tanh(r * drv) / dn; }
        // capture ring for stutter and tape stop
        const m = this.rn - 1, w = this.rw & m; this.rl[w] = l; this.rr[w] = r; this.rw = (this.rw + 1) & m;
        if (this.st >= 0) {
          const j = (this.stS + this.stP) & m, e = Math.min(1, Math.min(this.stP, this.stL - this.stP) / 48);
          l = this.rl[j] * e; r = this.rr[j] * e; this.stP = (this.stP + 1) % this.stL;
        } else if (this.tsOn) {
          this.tsR = Math.max(0, this.tsR - 1 / (sr * 1.1)); this.ts += this.tsR;
          const q = this.ts, k = Math.floor(q), f = q - k, a = k & m, b = (k + 1) & m, g = Math.sqrt(this.tsR);
          l = (this.rl[a] + (this.rl[b] - this.rl[a]) * f) * g; r = (this.rr[a] + (this.rr[b] - this.rr[a]) * f) * g;
        }
        if (this.lpC < 19000) { l = this.flp[0].run(l); r = this.flp[1].run(r); }
        if (this.hpC > 20) { l = this.fhp[0].run(l); r = this.fhp[1].run(r); }
        if (this.pk[7]) { if (++this.crc >= 6) { this.crc = 0; this.cr[0] = Math.round(l * 16) / 16; this.cr[1] = Math.round(r * 16) / 16; } l = this.cr[0]; r = this.cr[1]; }
        L[off + i] = Math.tanh(l * p.vol); R[off + i] = Math.tanh(r * p.vol);
      }
    }
  }
  Engine.KIT = KIT.map(k => k.name);
  Engine.MODES = Object.keys(MODES);
  return Engine;
}
