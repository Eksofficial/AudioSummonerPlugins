// Deadfall's sound model: a weight on a spring, struck by a hammer, braked and shoved by magnets, over a stone slab.
// The same file runs in the browser preview and in Node for test renders. x is the weight's position (down is +, 0 at rest).
class Mode { constructor(f, t60, G, sr) { this.y1 = this.y2 = 0; if (f > sr * .45) { this.g = this.a1 = this.a2 = 0; return; } const r = Math.pow(10, -3 / (t60 * sr)); this.a1 = 2 * r * Math.cos(2 * Math.PI * f / sr); this.a2 = -r * r; this.g = G * Math.sin(2 * Math.PI * f / sr); } run(x) { const y = this.g * x + this.a1 * this.y1 + this.a2 * this.y2; this.y2 = this.y1; this.y1 = Math.abs(y) < 1e-20 ? 0 : y; return this.y1; } }
const DEFAULTS = { decay: .5, drop: 12, settle: .03, stiff: .3, hard: .5, heft: .3, stone: 0, stack: 1, click: .5, frame: .3, rubble: .5, twang: .3, growl: 0, growlKind: 0, fall: 0, beat: .55, fallKind: 0, drive: 1.2, tail: 0, tailT: 1.5, body: 0, ground: 0, hold: 0, spring: 0, catchIt: true, tune: 0, volume: 1 };
// what hangs (0 iron, 1 bronze bell, 2 bone, 3 glass) and what lies below (0 stone, 1 water, 2 iron plate, 3 war drum skin)
const BELL = [[.5, 1, 1], [1, .8, .8], [1.183, .75, .6], [1.506, .4, .45], [2, 1, .42], [2.514, .5, .3], [2.662, .45, .28], [3.011, .5, .22], [4.166, .4, .14], [5.43, .3, .09], [6.79, .3, .07], [8.21, .25, .05], [10.9, .2, .035], [13.6, .15, .025]];
const BONE = [[236, .9, .07], [418, 1, .05], [873, .8, .035], [1342, .7, .026], [2110, .5, .018], [3180, .35, .012]];
const GLASS = [[1520, .6, .5], [2310, .8, .42], [3470, .9, .36], [4180, .5, .3], [5630, .7, .24], [7240, .5, .18], [9100, .4, .12]];
const PLATE = [[88, 1, 1.9], [131, .8, 1.7], [203, .9, 1.6], [287, .7, 1.5], [391, .8, 1.35], [523, .6, 1.2], [702, .7, 1.05], [911, .5, .9], [1190, .55, .8], [1523, .4, .66], [1987, .4, .55], [2630, .3, .42], [3410, .25, .32], [4520, .2, .22]];
const SKIN = [[1, 1, .55], [1.593, .8, .34], [2.136, .55, .24], [2.295, .5, .22], [2.653, .4, .17], [2.917, .35, .15], [3.5, .25, .1], [4.06, .2, .08]];
const LAM = [1, 1, .618034, .445042];
class DeadfallEngine {
  constructor(sr, os = 4, seed = 1) {
    this.sr = sr; this.os = os; this.fs = sr * os; this.h = 1 / this.fs; this.p = { ...DEFAULTS }; this.s = seed >>> 0 || 1; const U = () => this.U(), fs = this.fs;
    this.iron = [1, 1.62, 2.41, 3.37, 4.7, 6.3].map((q, i) => new Mode(310 * q, .12 / (1 + .3 * i) + .03, 1 / (1 + i * .5), fs));
    this.slabM = [96, 143, 221, 318, 467, 690, 1040, 1530].map((q, i) => new Mode(q, .28 / (1 + .35 * i) + .03, 1 / (1 + .25 * i), fs));
    this.wood = [118, 187, 262, 410, 640].map((q, i) => new Mode(q, .16 / (1 + .4 * i) + .02, 1 / (1 + .4 * i), fs));
    this.coils = Array.from({ length: 12 }, (_, i) => new Mode(210 * (i + 1) * Math.sqrt(1 + .011 * (i + 1) ** 2), .55 / (1 + .16 * i), 1 / (1 + .35 * i), fs)); // the spring's own coils surging
    this.x = [0, 0, 0]; this.v = [0, 0, 0]; this.N = 1; this.w0 = 2 * Math.PI * 49; this.wT = this.w0; this.t = 0; this.tHit = -9; this.gx = this.gv = 0; this.gT = -1; this.hx = -1; this.hv = 0; this.hammer = false; this.slab = 1e9; this.mode = 0; // 0 swinging, 1 held by the magnet, 2 falling
    this.fade = 1; this.vin = 1; this.touch = false; this.grains = []; this.d0 = this.d1 = 0; this.hp = 0; this.hum = 0; this.humPh = 0; this.ev = []; this.tw = 0; this.tap = null; this.lfo = 0; this.thunk = 0; this.lp = 0; this.fmS = this.fmH = 0;
  }
  U() { let x = this.s; x ^= x << 13; x >>>= 0; x ^= x >>> 17; x ^= x << 5; x >>>= 0; this.s = x; return x / 4294967296; }
  set(o) { Object.assign(this.p, o); }
  strike(note, vel = 1) {
    const p = this.p, N = p.stack, old = this.w0; this.N = N; this.vel = vel; this.w0 = 2 * Math.PI * 440 * Math.pow(2, (note + p.tune - 69) / 12); this.tuneBodies(); this.gate = true; this.hops = 0; this.dir = 1;
    if (p.catchIt || this.mode || p.fall) { this.x.fill(0); this.v.fill(0); } this.mode = 0; this.lift = false; this.hopping = false; this.fade = 1; this.tHit = this.t; this.touch = false; this.tw = 0; this.fired = false;
    this.slab = this.reach(); this.k = Math.round(this.t * this.fs); this.ev.push([this.t, 0, vel]);
    const hit = () => { this.hammer = true; this.hx = this.x[0] - .02; this.hv = this.v[0] + this.w0 * Math.pow(2, p.drop / 12 * .8) * (1 + p.heft) / p.heft * .62 * (.12 + .88 * vel); };
    if (!p.fall) { hit(); return; }
    // the drop: the magnet holds for beat minus fall time, then lets go, so the weight lands on the beat to the sample
    const nB = Math.round(p.beat * this.fs), nF = Math.round(Math.min(.14, p.beat * .4) * this.fs), H = 54.5 * nF / this.fs; this.kRel = this.k + nB - nF; this.kLand = this.k + nB; this.acc = 2 * H / (nF * (nF + 1) * this.h * this.h); this.H = H; this.slab = 0; this.mode = 1; this.hopping = false; this.hopLock = false; this.hopN = 0; this.hum = 0; this.humPh = 0; this.k0r = this.k;
    if (p.fallKind === 3) { this.kRel = this.k + 2; const nF3 = Math.round(Math.min(.16, p.beat * .4) * this.fs); this.kLand = this.kRel + nF3; this.H = 54.5 * nF3 / this.fs; this.acc = 2 * this.H / (nF3 * (nF3 + 1) * this.h * this.h); this.lift = false; this.x.fill(-this.H); } else if (p.fallKind === 1) { this.mode = 0; this.lift = true; hit(); this.slab = 1e9; } else { this.lift = false; this.x.fill(-H); if (p.fallKind === 2) this.thunk = 1; }
  }
  tuneBodies() { // the bell and the drum skin follow the note; the rest are what they are
    const p = this.p, n = this.w0 / (2 * Math.PI), fs = this.fs, key = p.body + ',' + p.ground + ',' + n.toFixed(3); if (key === this.bk) return; this.bk = key; let f = n; while (f < 150) f *= 2;
    const keep = (old, neu) => { if (old && old.length === neu.length) neu.forEach((m, i) => { m.y1 = old[i].y1; m.y2 = old[i].y2; }); return neu; };
    this.bodyM = p.body === 1 ? keep(this.bk1 === 1 && this.bodyM, BELL.map(([q, g, d]) => new Mode((f < 260 ? 2 * f : f) * q, 4.2 * d, g, fs))) : p.body === 2 ? BONE.map(([q, g, d]) => new Mode(q, d, g, fs)) : p.body === 3 ? GLASS.map(([q, g, d]) => new Mode(q, d, g, fs)) : null; this.bk1 = p.body;
    this.floorM = p.ground === 2 ? keep(this.bk2 === 2 && this.floorM, PLATE.map(([q, g, d]) => new Mode(q, d, g, fs))) : p.ground === 3 ? SKIN.map(([q, g, d]) => new Mode(f / (f > 260 ? 2 : 1) * q, d * 1.3, g, fs)) : null; this.bk2 = p.ground; }
  hopNext(k) { // the magnet snatches the weight up again and again, each time sooner and lower
    const d = Math.round(this.p.beat * this.fs * .5 * Math.pow(.74, this.hopN)); this.hopN++; this.hopLock = true; const nF = Math.max(48, Math.round(d * .42)); this.kLand = k + d; this.kRel = k + d - nF; const g = Math.pow(.86, this.hopN); this.Hn = 54.5 * g * nF / this.fs; this.accN = 2 * this.Hn / (nF * (nF + 1) * this.h * this.h); this.fired = false; this.hopping = true; }
  release() { this.gate = false; }
  reach() { const p = this.p; return p.slabAt !== undefined ? p.slabAt : p.stone > 0 ? 1 - p.stone : 1e9; }
  grab(to) { if (to === null) { if (this.mode === 3) { this.mode = 0; this.slab = this.reach(); } return; } if (this.mode !== 3) { this.mode = 3; this.fired = true; this.lift = false; this.hammer = false; this.tHit = this.t - 9; this.hops = 0; } this.fade = 1; this.to = to; }
  process(out, off, n) {
    if (this.mode === 0 && !this.lift) this.slab = this.reach();
    const { os, h, p, N, iron, slabM, wood, coils, x, v } = this, F = [0, 0, 0], w0 = this.w0, lam = LAM[N], k0 = w0 * w0 / (lam * lam), b = p.stiff * 4, s0 = 2.25, c = 2 * 6.91 / p.decay, TAU = 2 * Math.PI;
    // magnets: push back from below (0), from both sides (1), or a magnet switched on and off (2)
    const gA = .07, gD = .62 - .42 * p.growl, gR = p.growl > 0 ? .5 + 2.5 * p.growl : 0, wall = u => { const q = gA / (gA + Math.max(0, gD - u)); return q * q * q + (u > gD ? (u - gD) * 40 : 0); }, wall0 = wall(0), stiff0 = gR * 3 * wall0 / (gA + gD) * (p.growlKind === 1 ? 2 : 1), lin = p.growl > 0 && p.growlKind < 2 ? Math.max(.2, 1 - stiff0) : 1;
    for (let s = 0; s < n; s++) {
      let gr = 0; const t0 = this.t;
      for (let i = this.grains.length - 1; i >= 0; i--) { const q = this.grains[i], u = t0 - q.t; if (u > q.d * 7) this.grains.splice(i, 1); else if (u >= 0) gr += q.a * Math.sin(TAU * q.f * u * (q.up ? 1 + q.up * u : 1)) * Math.exp(-u / q.d); }
      for (let k = 0; k < os; k++) {
        const t = this.t, th = t - this.tHit, kk = this.k; let click = 0, twIn = 0, fm = 0, pay = Math.max(1, Math.pow(2, p.drop / 6 * Math.exp(-th / p.settle)));
        if (p.fall && kk === this.kRel && !this.fired) { this.fired = true; this.mode = 2; this.lift = false; if (this.hopping) { this.H = this.Hn; this.acc = this.accN; this.hopLock = false; this.touch = false; } for (let i = 0; i < N; i++) { x[i] = -this.H; v[i] = 0; } this.slab = 0; this.hammer = false; this.ev.push([t, 3, 1]); click = p.fallKind === 2 ? .35 : .9; twIn = p.fallKind === 2 ? 1.6 : .5; }
        if (this.lift) { const q = Math.min(1, (kk - (this.kRel - Math.round((this.kRel - 0) ? .75 * (this.kRel - (this.kLand - Math.round(p.beat * this.fs))) : 1))) / Math.max(1, .75 * (this.kRel - (this.kLand - Math.round(p.beat * this.fs))))); if (q > 0) pay *= Math.pow(2, 3.4 * q * q); } // hoisted: the spring is squeezed and its pitch climbs
        const K = k0 * pay * (lin), g = st => { const e = st - s0; return st <= 0 ? 0 : st + b * e * e * e * (e > 0 ? 1 : .6); }; F[0] = F[1] = F[2] = 0; let T0 = 0, rest = K * s0;
        if (this.mode === 0) {
          T0 = K * g(x[0] + s0); F[0] -= T0 - rest; for (let i = 1; i < N; i++) { const T = K * (x[i] - x[i - 1]); F[i] -= T; F[i - 1] += T; }
          for (let i = 0; i < N; i++) F[i] -= c * v[i] * (this.lift ? .25 : 1) + .04 * Math.abs(v[i]) * v[i] * .15;
          if (this.lift) { const a = Math.abs(v[0]) / (w0 * Math.sqrt(pay)); if (a < .75) F[0] += 34 * v[0] * (1 - a / .75); } // the magnet feeds the swing while it hoists
          if (p.hold > 0 && this.gate && !p.fall) { const a = v[0] / w0; F[0] += w0 * (c * .5 + w0 * .10) * 2.2 * p.hold * Math.tanh(a * 5) * (1 - Math.min(1.6, a * a * 1.4)); }
          if (p.growl > 0 && p.growlKind === 3) { const y = x[0], q = w0 * w0 * p.growl; const E3 = this.gate && p.hold > 0 ? 1 : Math.exp(-th * 4 / p.decay), f = q * (3.4 * y - 11 * y * y * y) + q * 1.5 * E3 * Math.sin(this.lfo += w0 * .73 * h); F[0] += f; fm = f / (w0 * w0) * 2.4; }
          else if (p.growl > 0) { const y = x[N - 1], q = w0 * w0 * pay * gR; if (p.growlKind < 2) { fm = -(wall(y) - wall0) * gR; F[N - 1] -= q * (wall(y) - wall0); if (p.growlKind === 1) { F[N - 1] += q * (wall(-y) - wall0); fm += (wall(-y) - wall0) * gR; } } else { this.lfo += w0 / 2 * h; const E = p.hold > 0 && this.gate ? .6 : Math.exp(-th * 5 / p.decay) * (.3 + .7 * (this.vel || 1)); const sq = Math.tanh(6 * Math.sin(this.lfo)); F[0] += w0 * w0 * p.growl * 1.1 * sq * E; fm = sq * E * 3 * p.growl; click += p.growl * .02 * E * (1 - sq * sq); } }
        } else if (this.mode === 2) for (let i = 0; i < N; i++) F[i] += this.acc;
        let fh = 0; if (this.hammer) { const pen = this.hx - x[0]; if (pen > 0) { fh = w0 * w0 * Math.pow(10, 1.6 + 3 * p.hard) * Math.pow(pen, 1.5) * (1 + .15 / w0 * Math.max(-2 * w0, this.hv - v[0])); if (fh < 0) fh = 0; } this.hv -= fh / p.heft * h; this.hx += this.hv * h; F[0] += fh; if (this.hx < x[0] - .5 || th > .05) this.hammer = false; }
        let fs1 = 0; const drop = this.mode === 2, pen = this.mode & 1 ? 0 : x[N - 1] - this.slab;
        if (pen > 0) {
          if (!this.touch) this.vin = Math.max(1, Math.abs(v[N - 1])); const ls = (drop ? 6 : 1.2) * v[N - 1] / this.vin; fs1 = w0 * w0 * 3000 * Math.pow(pen, 1.5) * (1 + Math.max(-.95, ls)); F[N - 1] -= fs1;
          if (!this.touch) { const imp = Math.abs(v[N - 1]) / w0; if (imp > .02) this.ev.push([t, 2, imp]); if (p.rubble > 0 && imp > .25) { const ng = p.rubble * imp * (drop ? 60 : 7) | 0; for (let q = 0; q < ng; q++) { const dt = -Math.log(1 - this.U()) * (drop ? .22 : .03); this.grains.push({ t: t + .004 + dt, f: 500 * Math.pow(2, 3.2 * this.U()), a: .035 * Math.min(imp, 2) * this.U() ** 2 * Math.exp(-dt * 3) * (drop ? 2.2 : 1), d: .004 + .02 * this.U() }); } } if (p.ground === 1 && imp > .03) { const n = Math.min(26, 3 + imp * (drop ? 34 : 9) | 0); for (let q = 0; q < n; q++) { const d = Math.pow(this.U(), .7) * (drop ? .5 : .16), f = 260 * Math.pow(2, 2.7 * this.U()); this.grains.push({ t: t + .006 + d, f, up: 4 + 14 * this.U(), a: .055 * Math.min(1.3, .3 + imp) * (1 - d * 1.4) * (.3 + this.U()), d: .012 + 16 / f * .7 }); } this.splash = Math.min(1.2, .25 + imp); }
            if (p.body === 3 && imp > .3 && p.rubble > 0) for (let q = 0; q < (drop ? 46 : 8); q++) { const d = Math.pow(this.U(), 2) * (drop ? .7 : .15); this.grains.push({ t: t + .002 + d, f: 2400 * Math.pow(2, 1.9 * this.U()), a: .02 * p.rubble * Math.min(1.4, imp) * this.U(), d: .02 + .05 * this.U() }); }
            if (drop && this.gT < this.tHit) this.gT = t; if (drop && p.fallKind === 3 && !this.hopLock && this.hopN < 7) this.hopNext(kk); this.touch = true; }
          if (drop) this.gv += fs1 * h * (p.ground === 1 ? .55 : 1);
        } else this.touch = false;
        if (this.mode === 1) { /* held still */ } else if (this.mode === 3) for (let i = 0; i < N; i++) { const a = (this.to - x[i]) * 60; v[i] += (a - v[i]) * .001; x[i] += v[i] * h; } else for (let i = 0; i < N; i++) { v[i] += F[i] * h; x[i] += v[i] * h; }
        if (this.gT >= 0) { const gp = Math.pow(2, p.drop * .7 / 6 * Math.exp(-(t - this.gT) / (p.settle * 2.2))); this.gv += (-w0 * w0 * gp * this.gx - c * this.gv) * h; this.gx += this.gv * h; }
        let nv = 0; for (let i = 0; i < N; i++) nv += v[i]; nv /= w0 * Math.sqrt(N); if (this.mode && this.mode < 3) this.fade *= Math.exp(-h / .004);
        const hn = fh * h / w0, sn = fs1 * h / w0; if (this.thunk) { click += 40; twIn += .8; this.thunk = 0; }
        let ig = 0, sg = 0, fg = 0, cg = 0; const iIn = hn * .9 + sn * .05 + click * .02, sIn = Math.min(sn, .05) * (drop ? 1.2 : 1), wIn = this.mode ? click * .02 : Math.max(-.05, Math.min(.05, (T0 - rest) * h / w0 * .35 * .35)), cIn = twIn * .05 + (p.fall && p.fallKind === 2 ? sn * .1 : 0);
        let bg = 0, pg = 0; if (this.bodyM) for (const m of this.bodyM) bg += m.run(hn * .9 + Math.min(sn, .05) * (drop ? .9 : .35) + click * .012); if (this.floorM) for (const m of this.floorM) pg += m.run(sIn); for (const m of iron) ig += m.run(iIn); for (const m of slabM) sg += m.run(sIn); for (const m of wood) fg += m.run(wIn); if (cIn || this.twOn > 0) { if (cIn) this.twOn = this.fs * 1.5; this.twOn--; for (const m of coils) cg += m.run(cIn); }
        // the magnet's hum: an iron core driven by current, in tune with the note, louder and brighter as it charges
        let hm = 0; if (p.fall && p.fallKind === 0) { const a = this.mode === 1 ? 1 - (this.kRel - kk) / Math.max(1, this.kRel - this.k0r) : 0; this.hum += ((this.mode === 1 ? .10 + .6 * a * a : 0) - this.hum) * (this.mode === 1 ? .002 : .02); this.humPh += w0 * 2 * h; const q = Math.sin(this.humPh); hm = this.hum * Math.tanh((1 + 9 * this.hum) * (q + .35 * Math.sin(this.humPh * 2 + .4) + .25 * Math.sin(this.humPh * 3.003))); }
        let y = .75 * (this.lift ? nv / Math.pow(pay, .5) * .8 : nv) * this.fade + p.click * .28 * ig * (p.body ? .35 : 1) + (p.body ? [0, .24, 1.0, .2][p.body] * bg : 0) + .45 * (drop ? 4 : 1) * sg * (p.ground ? [1, .12, .35, .2][p.ground] : 1) + (p.ground > 1 ? (p.ground === 2 ? .42 : .5) * (drop ? 1.5 : 1) * pg : 0) + p.frame * .3 * fg + gr * 3 + 2.6 * this.gx + p.twang * 1.6 * cg + .6 * hm; this.fmS += (fm - this.fmS) * .12; this.fmH += (this.fmS - this.fmH) * .004; y += .34 * Math.tanh(this.fmS - this.fmH);
        y = Math.tanh(y * p.drive); this.d0 += .45 * (y - this.d0); this.d1 += .45 * (this.d0 - this.d1); this.t += h; this.k++;
      }
      this.hp += (this.d1 - this.hp) * (TAU * 18 / this.sr); let o = this.d1 - this.hp;
      if (this.splash > .002) { const w = this.U() * 2 - 1; this.sl = (this.sl || 0) + (w - (this.sl || 0)) * (.08 + .3 * this.splash); o += (w - this.sl) * this.splash * this.splash * .16; this.splash *= 1 - 1 / (.09 * this.sr); }
      if (p.spring > 0 || this.spE > 1e-5) o += this.springs(o);
      if (p.tail > 0 || this.wetE > 1e-5) o += this.yard(o);
      out[off + s] = o * p.volume;
    }
    if (!isFinite(this.d1) || !isFinite(x[0])) { this.x.fill(0); this.v.fill(0); this.d0 = this.d1 = this.hp = this.gx = this.gv = 0; this.bk = ''; this.sp = null; this.nan = (this.nan || 0) + 1; }
  }
  springs(i) { // the machine's own spring as an echo: high notes travel slower down the wire, so every hit chirps
    if (!this.sp) this.sp = [[.047, .62, 58], [.0613, .58, 66]].map(([d, a, n]) => ({ a, n, q: 4, z: new Float32Array(n * 4), zi: 0, b: new Float32Array(Math.round(d * this.sr)), i: 0, lp: 0, l2: 0, dc: 0 })); let w = 0;
    for (const s of this.sp) { const fb = s.b[s.i]; let y = i * .5 - fb * .62; const { a, n, q, z } = s, base = s.zi; for (let k = 0; k < n; k++) { const j = k * q + base, u = z[j], v = y - a * u; z[j] = Math.abs(v) < 1e-18 ? 0 : v; y = a * v + u; } s.zi = (base + 1) % q; s.lp += (y - s.lp) * .42; s.l2 += (s.lp - s.l2) * .42; s.dc += (s.l2 - s.dc) * .016; const o = s.l2 - s.dc; s.b[s.i] = o; s.i = (s.i + 1) % s.b.length; w += o; }
    this.spE = (this.spE || 0) * .9999 + w * w * .0001; return w * 1.5 * this.p.spring; }
  yard(i) { // a small open-air tail: six damped feedback lines
    if (!this.y) { const L = [.0297, .0371, .0411, .0437, .0533, .0617].map(q => Math.round(q * this.sr * 1.35)); this.y = L.map(l => ({ b: new Float32Array(l), i: 0, l, lp: 0 })); this.wetE = 0; }
    this.lp += (i - this.lp) * .35; let sum = 0; const o = this.y.map(q => q.b[q.i]); for (const q of o) sum += q; sum *= 2 / o.length; let w = 0; this.y.forEach((q, n) => { const g = Math.pow(10, -3 * q.l / (this.p.tailT * this.sr)); q.lp += ((o[n] - sum) * g - q.lp) * .55; q.b[q.i] = this.lp * .5 + q.lp; q.i = (q.i + 1) % q.l; w += o[n] * (n & 1 ? -1 : 1); }); this.wetE = this.wetE * .9999 + w * w * .0001; return w * .32 * this.p.tail;
  }
}
const PRESETS = {
  'Tight kick': { note: 31, decay: .45, drop: 20, settle: .022, stiff: .25, hard: .55 },
  'Long 808': { note: 29, decay: 1.8, drop: 14, stiff: .15, hard: .35, drive: 1.6 },
  'Kick on stone': { note: 30, decay: .8, settle: .04, slabAt: .45, hard: .6, rubble: .7, tail: .25 },
  'Three weights': { note: 24, decay: 2.6, drop: 9, settle: .07, stack: 3, hard: .7, heft: .6, tail: .6, tailT: 2.4, drive: 1.8, frame: .5 },
  'Magnet growl': { note: 31, decay: .9, drop: 10, stiff: .5, hard: .6, growl: .7, frame: .5 },
  'Let it fall': { note: 26, decay: 2.4, drop: 16, settle: .05, hard: .8, heft: .5, fall: 1, beat: .577, rubble: 1, tail: .6, tailT: 2.4, drive: 1.8 },
  'War drum': { volume: .86, note: 29, decay: .7, drop: 7, settle: .04, stiff: .4, hard: .35, ground: 3, slabAt: .3, rubble: 0, tail: .45, tailT: 1.8, drive: 1.5 },
  'Siege bell': { volume: .9, note: 31, decay: 1.6, drop: 6, hard: .85, body: 1, heft: .5, tail: .5, tailT: 2.6, spring: .2 },
  'Drowned bell': { note: 28, decay: 1.8, drop: 10, hard: .7, body: 1, ground: 1, fall: 1, fallKind: 0, beat: .577, tail: .7, tailT: 2.6, spring: .35 },
  'Bone knock': { note: 34, decay: .28, drop: 16, settle: .016, hard: .75, body: 2, stiff: .5, frame: .5, spring: .12 },
  'Iron gate': { volume: .72, note: 26, decay: 1.4, drop: 9, hard: .9, ground: 2, slabAt: .22, rubble: .2, heft: .6, tail: .4, tailT: 2, drive: 1.6 },
  'Glass heart': { note: 33, decay: 1.1, drop: 12, hard: .9, body: 3, fall: 1, fallKind: 2, beat: .433, rubble: 1, tail: .5, spring: .25 },
  'Torn in two': { volume: .85, note: 26, decay: 2.2, drop: 5, stiff: .4, hard: .6, growl: .85, growlKind: 3, hold: .55, drive: 2.2, frame: .5 },
  'Held breath': { note: 24, decay: 1.2, drop: 7, stiff: .5, hard: .3, growl: .55, growlKind: 1, hold: .8, drive: 1.7, tail: .25 },
  'Tumbledown': { note: 28, decay: .5, drop: 12, hard: .8, fall: 1, fallKind: 3, beat: .577, rubble: .8, tail: .35, drive: 1.5 },
  'Spring ghost': { volume: .62, note: 36, decay: .35, drop: 24, settle: .02, hard: .8, spring: .9, tail: .3 }
};
if (typeof module !== 'undefined') module.exports = { DeadfallEngine, PRESETS, DEFAULTS };
