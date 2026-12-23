// Caltrop's sound model: something struck (Under), loose things lying on it (Loose), and a lid on a press above them.
// The lid's height is the whole of open and closed: shut, it pins the loose things and stills the plate; open, both ring.
// The same file runs in the browser preview and in Node for test renders.
const DEF = { under: 0, loose: 1, tip: .5, spot: .4, tune: 0, bend: 3, ring: .5, amount: .6, gap: .6, smooth: .4, drive: .2, tail: 0, tailT: 1, roll: 0, rate: 8, bpm: 104, wash: .5, noise: 1, shut: .5, low: .6, volume: 1, note: 60 };
const TAU = 2 * Math.PI;
function rng(s) { let x = s >>> 0 || 1; return () => { x ^= x << 13; x >>>= 0; x ^= x >>> 17; x ^= x << 5; x >>>= 0; return x / 4294967296; }; }
// a dense plate: modes evenly spread in frequency, each pushed off its place, so that no chord can be heard in them
function plate(n, f0, f1, seed, t0, t1, tilt, pow) { const r = rng(seed), o = []; for (let i = 0; i < n; i++) { const u = (i + .15 + .7 * r()) / n, f = f0 + (f1 - f0) * Math.pow(u, pow), q = Math.log(f / f0) / Math.log(f1 / f0); o.push([f, (.55 + .45 * r()) * Math.pow(f / 1000, tilt), t0 * Math.pow(t1 / t0, q) * (.75 + .5 * r())]); } return o; }
const SKIN = [[1, 1, .42, 1], [1.594, .75, .3, 0], [1.83, .5, .22, 1], [2.136, .55, .22, 0], [2.296, .5, .2, 1], [2.653, .42, .17, 0], [2.918, .4, .16, 0], [3.156, .32, .14, 0], [3.5, .34, .13, 0], [3.6, .3, .12, 1], [4.06, .28, .11, 0], [4.23, .24, .1, 0], [4.6, .22, .09, 0], [4.9, .2, .085, 1], [5.13, .2, .08, 0], [5.55, .18, .07, 0], [6.15, .16, .06, 0], [6.75, .14, .055, 0], [7.4, .12, .05, 1], [8.3, .1, .045, 0]];
// name, modes, reference frequency, high-pass, what the lid is, how far shut stills it (s), cascade
const UNDER = [
  { n: 'Skin', f: 182, hp: 95, m: SKIN.map(([q, g, d, c]) => [182 * q, g, d, c]), lid: plate(9, 190, 1500, 5, .09, .03, -.4, 1.4), shut: .11, casc: 0, out: 1.0, rat: 1 },
  { n: 'Bronze', f: 420, hp: 330, m: plate(84, 330, 16500, 11, 1.7, .5, .42, 1.12), lid: plate(56, 365, 16200, 23, 1.5, .45, .42, 1.12), shut: .055, casc: 1, wob: .85, out: .15, rat: 1 },
  { n: 'Iron', f: 510, hp: 260, m: plate(34, 390, 11500, 31, 1.5, .28, -.12, 1.55), lid: plate(22, 440, 10800, 47, 1.1, .24, -.1, 1.5), shut: .06, casc: .45, wob: .7, out: .27, rat: 1 },
  { n: 'Glass', f: 1150, hp: 420, m: plate(15, 1150, 12500, 71, .7, .16, -.05, 1.35), lid: plate(10, 1420, 11800, 83, .5, .13, -.05, 1.35), shut: .05, casc: .1, wob: .6, out: .36, rat: 1.2 },
  { n: 'Bone', f: 620, hp: 240, m: [[620, 1, .07], [985, .8, .06], [1480, .75, .05], [2210, .6, .036], [2890, .5, .03], [3760, .42, .024], [4920, .34, .018], [6400, .26, .014]], lid: plate(6, 520, 2600, 5, .05, .02, -.3, 1.3), shut: .035, casc: 0, out: .75, rat: 1 },
  { n: 'Six irons', f: 263, hp: 420, m: plate(10, 2600, 12800, 91, .35, .16, 0, 1.2), lid: plate(8, 3100, 11200, 97, .3, .12, 0, 1.2), shut: .05, casc: .2, wob: .3, out: .5, rat: 1, irons: [1, 1.342, 1.483, 1.823, 2.247, 2.734, 3.51] }];
// name, how many, bounce, their own ring, hiss level and band, weight
const LOOSE = [
  { n: 'None', k: 0, e: 0, m: [], h: 0, lo: 1000, hi: 8000, w: 1 },
  { n: 'Gut', k: 16, e: .22, m: [[1750, .5, .02], [2900, .55, .018], [4300, .5, .016], [6100, .4, .012], [8200, .3, .01]], h: 1, lo: 1500, hi: 9500, w: 1 },
  { n: 'Caltrops', k: 9, e: .5, m: [[2350, .4, .026], [3670, .6, .034], [5120, .6, .03], [6890, .6, .026], [9150, .55, .022], [11900, .4, .018]], h: .22, lo: 3000, hi: 13000, w: .7 },
  { n: 'Teeth', k: 12, e: .42, m: [[1190, .7, .016], [1830, .9, .014], [2740, .8, .011], [4080, .5, .008]], h: .16, lo: 1200, hi: 6000, w: .8 },
  { n: 'Coins', k: 7, e: .55, m: [[2870, .35, .09], [4390, .5, .11], [6130, .6, .1], [7720, .55, .09], [10350, .5, .07], [12600, .35, .05]], h: .1, lo: 4000, hi: 14000, w: .55 },
  { n: 'Sand', k: 16, e: .06, m: [[5200, .15, .006], [8700, .15, .004]], h: 1.25, lo: 4200, hi: 14500, w: 1.15 }];
const ROLLS = ['Off', 'Flam', 'Drag', 'Bounce', 'Ratchet', 'Shake'];
class Bank { // a set of ringing modes; `d` is extra damping a sample, shared by all of them
  constructor(l, sr, tune = 1, ring = 1) { l = l.filter(q => q[0] * tune < sr * .46); const n = this.n = l.length; for (const k of ['c', 'r', 'g', 'y1', 'y2', 'w', 'f']) this[k] = new Float64Array(n); this.edge = l.map(q => q[3] === undefined ? -1 : q[3]); l.forEach(([f, g, t], i) => { this.f[i] = f * tune; this.w[i] = TAU * f * tune / sr; this.r[i] = Math.pow(10, -3 / (t * ring * sr)); this.c[i] = 2 * Math.cos(this.w[i]); this.g[i] = g * Math.sin(this.w[i]); }); }
  bend(m) { for (let i = 0; i < this.n; i++) this.c[i] = 2 * Math.cos(Math.min(3, this.w[i] * m)); }
  still() { this.y1.fill(0); this.y2.fill(0); }
}
class CaltropEngine {
  constructor(sr, seed = 1) { this.sr = sr; this.p = { ...DEF }; this.U = rng(seed * 7919 + 13); this.t = 0; this.k = 0; this.ev = []; this.q = []; this.z = new Float64Array(18); this.v = new Float64Array(18); this.a = new Float64Array(18).map(() => Math.pow(3.4, 2 * this.U() - 1)); this.side = 0; this.h = new Float64Array(18).map(() => .55 + .5 * this.U());
    this.zl = 1; this.vl = 0; this.gapT = 1; this.con = 0; this.damp = 0; this.pulses = []; this.y = this.yo = 0; this.env = 0; this.hE = 0; this.dc = 0; this.s = new Float64Array(24); this.ph = new Float64Array(8); this.ienv = 0; this.be = 0; this.lx = 0; this.lF = 0; this.pin = 0; this.shk = 0; this.shA = 0; this.x = [0, 1, 0]; this.Js = [0, 0, 0]; this.build(); }
  set(o) { const a = this.p, k = q => [q.under, q.loose, q.tune, q.ring, q.note].join(); const b = k(a); Object.assign(a, o); if (k(a) !== b) this.dirty = true; }
  build() { const p = this.p, U = this.B = UNDER[p.under], sr = this.sr, tn = Math.pow(2, (p.tune + (p.note - 60)) / 12), rg = Math.pow(8, p.ring * 2 - 1), L = this.L = LOOSE[p.loose], old = this.key; this.dirty = false; this.tn = tn; this.wr = TAU * U.f * tn / sr;
    const nb = new Bank(U.m, sr, tn, rg), nl = new Bank(U.lid, sr, tn, rg), no = new Bank([0, 1, 2].flatMap(k => L.m.map(([f, g, t], i) => [f * [.905, 1, 1.113][k] * (1 + .021 * Math.sin(7.3 * i + 5 * k)), g, t * (1 - .12 * k)])), sr, Math.pow(tn, .35), 1); this.on3 = L.m.length;
    if (old === p.under + ',' + p.loose) { for (const [a, b] of [[nb, this.b], [nl, this.l], [no, this.o]]) if (a.n === b.n) { a.y1.set(b.y1); a.y2.set(b.y2); } } else { this.zl = Math.max(this.zl, 0); this.env = 0; this.ienv = 0; }
    this.key = p.under + ',' + p.loose; this.b = nb; this.l = nl; this.o = no; const spl = nb.f; this.nlow = 0; for (let i = 0; i < nb.n; i++) if (spl[i] < 1500 * Math.max(1, tn) || i < 3) this.nlow = i + 1; let s = 0; for (let i = 0; i < this.nlow; i++) s += nb.g[i] / Math.sin(nb.w[i]); this.yn = (p.under === 0 ? 1.25 : p.under === 1 ? 3 : 1.8) / s; if (p.under === 5) this.yn = 1;
    const F = (f, q = .707) => { const w = TAU * Math.min(f, sr * .45) / sr, a = Math.sin(w) / 2 / q, c = Math.cos(w); return { w, a, c }; }; let f = F(U.hp * Math.pow(tn, .6)); this.hp = [(1 + f.c) / 2 / (1 + f.a), -(1 + f.c) / (1 + f.a), (1 + f.c) / 2 / (1 + f.a), -2 * f.c / (1 + f.a), (1 - f.a) / (1 + f.a)];
    f = F(4100, .75); this.bp = [f.a / (1 + f.a), 0, -f.a / (1 + f.a), -2 * f.c / (1 + f.a), (1 - f.a) / (1 + f.a)]; this.nlo = 1 - Math.exp(-TAU * L.lo / sr); this.nhi = 1 - Math.exp(-TAU * Math.min(L.hi, sr * .4) / sr); }
  // how: 0 shut, 1 half, 2 open, 3 foot (the lid falls shut, no stick), 4 rim
  play(how, vel = 1, note, single) { const p = this.p; if (note !== undefined && note !== p.note) { p.note = note; this.dirty = true; } if (this.dirty) this.build(); this.how = how; const T = { 0: -.5 - .9 * p.shut, 1: .05 + .12 * p.gap, 2: .25 + 1.9 * p.gap, 3: -.9 }[how === 4 ? 2 : how]; this.gapT = T; this.lF = how === 3 ? 3.2 : how === 0 ? 1.4 : 1; if (how === 3) { if (this.zl < .7) this.zl = .7; this.ev.push([this.k, 1, vel, 0]); this.fv = vel; this.shA = 0; return; }
    this.fv = .35; const t = this.k, S = this.sr, st = 60 / p.bpm; this.q = this.q.filter(q => q.k <= t); const add = (dt, v, s) => this.q.push({ k: t + Math.round(dt * S), v, s });
    if (single) add(0, vel, this.side ^= 1); else if (p.roll === 1) { add(0, vel * .32, 1); add(.024, vel, 0); } else if (p.roll === 2) { add(0, vel * .28, 1); add(.034, vel * .36, 1); add(.07, vel, 0); } else if (p.roll === 3) { let d = .02 + .9 / p.rate, a = 0, v = vel; for (let i = 0; i < 26 && d > .009; i++) { add(a, v, i & 1); a += d; d *= .84; v *= .86; } } else if (p.roll === 4) { this.rat = { k: t, d: st / (p.rate / 4), i: 0, v: vel }; } else if (p.roll === 5) { this.shA = vel; this.shk = 0; } else add(0, vel, this.side ^= 1); }
  release() { this.rat = null; this.shA = 0; }
  // the press held in the hand: null lets go of it
  lidTo(g) { if (g === null) return; this.gapT = g; this.lF = 1.4; this.how = g > 0 ? 2 : 0; }
  // one stick landing: a short push, shorter for a hard tip and a hard blow
  land(v, s) { const p = this.p, T = Math.max(3, this.sr * .0026 * Math.pow(.02, p.tip) * Math.pow(Math.max(.1, v), -.2)); this.pulses.push({ i: 0, T, v: v * (.94 + .12 * this.U()), a: .8 + .4 * this.U() }); this.ev.push([this.k, 0, v, s]); this.be = Math.max(this.be, v); this.sp = p.spot * (.94 + .12 * this.U()); if (this.pulses.length > 6) this.pulses.shift(); }
  process(out, off, n) {
    const { p, sr, z, v, s, U } = this; if (this.dirty) this.build(); const B = this.B, L = this.L, b = this.b, l = this.l, o = this.o, am = p.amount, K = am > .01 ? Math.max(1, Math.round(L.k * (.35 + .65 * am))) : 0, wr = this.wr, w2 = wr * wr, irons = B.irons, dk = Math.pow(10, -3 / (B.shut * Math.pow(3, .5 - p.shut) * sr)), g0 = w2 * L.w * .009 * Math.pow(6, 1 - am), sm = p.smooth, dr = 1 + 7 * p.drive * p.drive, dg = 1 / Math.pow(dr, .62), kb = p.under === 0 ? .0016 : .0011;
    for (let q = 0; q < n; q++) {
      const k = this.k; if (this.rat && k >= this.rat.k) { const R = this.rat; this.q.push({ k: R.k, v: R.v * (R.i % 4 ? .62 + .2 * (R.i % 2 === 0) : 1), s: R.i & 1 }); R.k += Math.round(R.d * sr); R.i++; }
      for (let i = 0; i < this.q.length; i++) if (this.q[i].k <= k) { const e = this.q.splice(i, 1)[0]; this.land(e.v, e.s); i--; }
      // the stick
      let fs = 0, tk = 0; for (let i = 0; i < this.pulses.length; i++) { const u = this.pulses[i]; if (u.i >= u.T) { this.pulses.splice(i--, 1); continue; } const a = Math.sin(Math.PI * (u.i + .5) / u.T); fs += a * u.v * Math.PI / 2 / u.T; u.i++; }
      // the lid: hung on the press, free to be knocked, pushed down by the lever
      const y = this.y, vy = y - this.yo; this.yo = y; const wl = wr * (this.gapT < 0 ? .16 : .06) * this.lF, sp = Math.max(Math.min(wl, TAU * 160 / sr), TAU * (this.lF > 3 ? 34 : this.gapT < 0 ? 50 : 17) / sr); let zl = this.zl, vl = this.vl; vl += sp * sp * (this.gapT - zl) - 1.1 * sp * vl; zl += vl; let jl = 0;
      if (zl < y) { const r = vl - vy; if (r < 0) { jl = Math.max(0, -r / wr - 1.7 * sp * sp * Math.abs(this.gapT - zl) / wr); vl = vy - .18 * r; } zl = y + 1e-9; } this.zl = zl; this.vl = vl; const touch = zl - y < .3 && this.gapT < 0 ? 1 : 0; this.con += (touch - this.con) * (touch ? 260 : 700) / sr; const C = this.con; const D = 1 - (1 - dk) * C, D2 = D * D; this.pin += ((this.gapT < 0 ? 1 : this.how === 1 ? .12 : 0) - this.pin) * 300 / sr;
      // the loose things: each one falls, is thrown up again, and rings when it lands
      const G = g0 * (1 + 11 * this.pin * p.shut * 1.6); let J = 0, Jn = 0; const Js = this.Js; Js[0] = Js[1] = Js[2] = 0; const rest = 1.6 * G / wr; if (this.shA > .001) { this.shk += TAU * p.rate / 2 * (p.bpm / 60) / 4 / sr; const c = Math.sin(this.shk); const F = Math.pow(Math.max(0, Math.abs(c) - .35), 2) * 2.2 * this.shA; if (U() < F * 900 / sr * (.4 + am)) { const a = F * (.2 + U()) * .22; J += a; Js[k % 3] += a; Jn += a * 1.6; } Jn += F * .010 * (L.h > .5 ? 1.8 : .5); }
      const top = zl; for (let i = 0; i < K; i++) { let zi = z[i], vi = v[i] - G * this.a[i]; zi += vi; const yi = y * this.h[i], vyi = vy * this.h[i]; if (zi < yi) { const r = vi - vyi; if (r < 0) { const j = -r / wr - rest * this.a[i]; if (j > .003) { const a = j * (U() < .5 ? -1 : 1); J += a; Js[i % 3] += a; Jn += j; } vi = vyi - L.e * r * (.7 + .6 * U()); } zi = yi; } else if (zi > top && top > yi) { if (vi > vl) { const j = (vi - vl) / wr * .35; if (j > .004) { const a = j * (U() < .5 ? -1 : 1); J += a; Js[i % 3] += a; Jn += j * .6; } vi = vl - .3 * (vi - vl); } zi = top; } z[i] = zi; v[i] = vi; }
      if (K) { const c = 1 / Math.sqrt(K); J *= c; Jn *= c; Js[0] *= c; Js[1] *= c; Js[2] *= c; }
      this.hE += (Jn > this.hE ? (Jn - this.hE) * .5 : (Jn - this.hE) * (1 / (.0035 * sr))); const w = U() * 2 - 1; s[0] += this.nhi * (w - s[0]); s[1] += this.nhi * (s[0] - s[1]); s[2] += this.nlo * (s[1] - s[2]); const hiss = (s[1] - s[2]) * this.hE * L.h * 17 * p.noise;
      // what is struck
      const spt = this.sp === undefined ? p.spot : this.sp, ctr = Math.max(0, 1 - spt * 1.15), edg = .25 + spt; let ylow = 0, hi = 0; const cas = B.casc * p.wash * this.env * this.env * w * .10; const inb = fs * .95 + (jl * .5 + J * .25) * kb * 30 * (U() * 2 - 1), nl = this.nlow, bf = p.bend > 0 && B.irons === undefined;
      if (bf && (k & 15) === 0) { this.be *= Math.exp(-16 / (sr * .028)); if (this.be > .0005 || this.bw) { b.bend(Math.pow(2, p.bend / 12 * this.be)); this.bw = this.be > .0005; } }
      { const { c, r, g, y1, y2, edge } = b; for (let i = 0; i < b.n; i++) { const e = edge[i], x = inb * (e < 0 ? (i < nl ? ctr * .9 + .35 : edg * .9 + .1) : e ? ctr + .12 : edg * .95) + (i >= nl ? cas : 0), rr = r[i] * D, a = g[i] * x + c[i] * rr * y1[i] - rr * rr * y2[i]; y2[i] = y1[i]; y1[i] = a; if (i < nl) ylow += a; else hi += a; } }
      let lo = 0; { const { c, r, g, y1, y2 } = l, x = jl * (p.under === 0 || p.under === 4 ? .5 : .16) * (this.lF > 3 ? 1.6 : 1) + fs * (B.casc ? .28 : 0) * (.3 + .7 * C) + cas * .6; for (let i = 0; i < l.n; i++) { const rr = r[i] * D, a = g[i] * x + c[i] * rr * y1[i] - rr * rr * y2[i]; y2[i] = y1[i]; y1[i] = a; lo += a; } }
      let lz = 0; { const { c, r, g, y1, y2 } = o, on3 = this.on3; for (let i = 0; i < o.n; i++) { const a = g[i] * Js[i / on3 | 0] * (.4 + 1.2 * U()) + c[i] * r[i] * y1[i] - r[i] * r[i] * y2[i]; y2[i] = y1[i]; y1[i] = a; lz += a; } }
      let ir = 0; if (irons) { this.ienv = Math.max(this.ienv * Math.pow(10, -3 / (.5 * Math.pow(8, p.ring * 2 - 1) * sr)) * D, 0) + fs * 1.0; if (this.ienv > 1.4) this.ienv = 1.4; const e = this.ienv; for (let i = 0; i < 7; i++) { const d = irons[i] * wr / TAU * (1 + s[17] * (i & 1 ? .22 : -.22)); let f = this.ph[i] + d; if (f >= 1) f -= 1; this.ph[i] = f; const bl = t => t < d ? (t /= d, t + t - t * t - 1) : t > 1 - d ? (t = (t - 1) / d, t * t + t + t + 1) : 0; ir += (f < .5 ? 1 : -1) + bl(f) - bl((f + .5) % 1); } s[3] += .55 * (ir - s[3]); const h1 = ir - s[3]; s[4] += .55 * (h1 - s[4]); ir = (h1 - s[4]) * e * 1.9; ylow += Math.sin(TAU * this.ph[0]) * e * .5; }
      s[16] += .022 * (w - s[16]); s[17] += .022 * (s[16] - s[17]); lz *= .7 + s[17] * 7; if (B.wob) { const m = B.wob; hi *= 1 - .55 * m + m * s[17] * 13; lo *= 1 - .55 * m - m * s[17] * 13; } this.y = ylow * this.yn; const ay = Math.abs(this.y); this.env += (ay - this.env) * (ay > this.env ? .02 : 1 / (.02 * sr)); if (this.env > 1.2) this.env = 1.2;
      let x = (ylow * p.low * (irons ? .15 : p.under ? .7 : 1) + hi) * B.out + ir * B.out + lo * B.out * .8 + lz * 2.5 * am * p.noise * (p.under === 1 ? .55 : 1) + hiss * (.35 + .65 * am) + fs * .8 * p.tip * p.tip;
      { const h = this.hp, a = h[0] * x + h[1] * s[5] + h[2] * s[6] - h[3] * s[7] - h[4] * s[8]; s[6] = s[5]; s[5] = x; s[8] = s[7]; s[7] = a; x = a; }
      // Smooth: listens to the band where the ear is sorest and turns down only what sticks out of it
      { const h = this.bp, a = h[0] * x + h[2] * s[10] - h[3] * s[11] - h[4] * s[12]; s[10] = s[9]; s[9] = x; s[12] = s[11]; s[11] = a; const e1 = Math.abs(a), e2 = Math.abs(x); s[13] += (e1 - s[13]) * (e1 > s[13] ? .03 : .002); s[14] += (e2 - s[14]) * (e2 > s[14] ? .03 : .002); const over = Math.max(0, s[13] / (s[14] + 1e-6) - .28); x -= a * Math.min(.85, sm * (.25 + over * 2.4)); s[15] += (1 - .45 * sm * sm) * (x - s[15]); x = s[15]; }
      { const u = x * dr * 1.3, d = u - this.lx, F = Math.abs(u) - .6931471805599453 + Math.log1p(Math.exp(-2 * Math.abs(u))); x = Math.abs(d) < 1e-5 ? Math.tanh((u + this.lx) * .5) : (F - this.lF2) / d; this.lx = u; this.lF2 = F; x *= dg / 1.3 * 1.25; }
      if (p.tail > 0 || this.wetE > 1e-5) x += this.yard(x); out[off + q] = x * p.volume; this.k++;
    }
    this.x[0] = this.y; this.x[1] = this.zl; this.x[2] = this.hE; if (!isFinite(out[off + n - 1]) || !isFinite(this.y)) { this.nan = (this.nan || 0) + 1; this.y = this.yo = 0; this.z.fill(0); this.v.fill(0); this.s.fill(0); this.zl = 1; this.vl = 0; this.lx = 0; this.lF2 = 0; this.key = ''; this.build(); out.fill(0, off, off + n); }
  }
  yard(i) { if (!this.yl) { this.yl = [.0113, .0167, .0211, .0263, .0319, .0397, .0451, .0523].map(q => { const l = Math.round(q * this.sr * 1.2); return { b: new Float32Array(l), i: 0, l, lp: 0 }; }); this.wetE = 0; this.pl = 0; }
    this.pl += (i - this.pl) * .5; let sum = 0; const o = this.yl.map(q => q.b[q.i]); for (const q of o) sum += q; sum *= 2 / o.length; let w = 0; for (let n = 0; n < 8; n++) { const q = this.yl[n], g = Math.pow(10, -3 * q.l / (this.p.tailT * this.sr)); q.lp += ((o[n] - sum) * g - q.lp) * .6; q.b[q.i] = this.pl * (n & 1 ? -.4 : .4) + q.lp; if (++q.i === q.l) q.i = 0; w += o[n] * (n & 2 ? -1 : 1); } this.wetE = this.wetE * .9999 + w * w * .0001; return w * .42 * this.p.tail; }
}
CaltropEngine.prototype.lF2 = 0;
// play: which pad a preset is meant for (0 shut, 1 half, 2 open); kind: 0 snare, 1 hat, 2 shaken or rolled
const PRESETS = {
  'War snare': { volume: 0.99, kind: 0, play: 2, under: 0, loose: 1, tip: .55, spot: .35, bend: 4, ring: .42, amount: .75, gap: .5, low: .42, tail: .12, tailT: .7 },
  'Tight snare': { volume: 0.88, kind: 0, play: 0, under: 0, loose: 1, tip: .72, spot: .45, tune: 5, bend: 6, ring: .3, amount: .85, shut: .06, low: .45, noise: 1.1 },
  'Strewn iron': { volume: 1.15, kind: 0, play: 2, under: 0, loose: 2, tip: .6, spot: .3, tune: -2, bend: 5, ring: .45, amount: .7, gap: .7, low: .4, smooth: .55, tail: .15 },
  'Tooth drum': { volume: 1.05, kind: 0, play: 2, under: 0, loose: 3, tip: .5, spot: .2, tune: -5, bend: 7, ring: .5, amount: 1, gap: .8, low: .4, noise: 1.5, drive: .3 },
  'Sand drum': { volume: 1.15, kind: 0, play: 1, under: 0, loose: 5, tip: .3, spot: .5, tune: 2, bend: 2, ring: .35, amount: .8, gap: .6, low: .35, tail: .2 },
  'Bone snap': { volume: 0.82, kind: 0, play: 0, under: 4, loose: 1, tip: .75, spot: .6, tune: 3, ring: .4, amount: .8, shut: .2, smooth: .5, tail: .1 },
  'Three hands': { volume: 0.71, kind: 0, play: 1, under: 4, loose: 5, tip: .55, spot: .5, tune: -3, ring: .45, amount: 1, gap: .7, roll: 2, noise: 1.6, tail: .3, tailT: .6 },
  'Glass snare': { volume: 0.52, kind: 0, play: 2, under: 3, loose: 1, tip: .5, spot: .3, tune: -9, ring: .35, amount: .9, gap: .4, low: .8, smooth: .55, tail: .25 },
  'Plate hats': { volume: 0.59, kind: 1, play: 0, under: 1, loose: 0, tip: .85, spot: .9, ring: .47, gap: .6, bend: 0, smooth: .45 },
  'Sizzle hats': { volume: 0.56, kind: 1, play: 0, under: 1, loose: 2, tip: .7, spot: .8, ring: .5, amount: .3, gap: .5, bend: 0, smooth: .55, noise: .6 },
  'Six irons': { volume: 0.44, kind: 1, play: 0, under: 5, loose: 0, tip: .8, spot: .8, ring: .5, gap: .6, bend: 0, smooth: .35 },
  'Iron hats': { volume: 0.55, kind: 1, play: 0, under: 2, loose: 5, tip: .75, spot: .8, tune: 5, ring: .4, amount: .5, gap: .5, bend: 0, smooth: .5, drive: .35 },
  'Glass hats': { volume: 0.48, kind: 1, play: 0, under: 3, loose: 4, tip: .85, spot: .9, tune: 7, ring: .45, amount: .35, gap: .6, bend: 0, smooth: .6, tail: .1, noise: .7 },
  'Trap roll': { volume: 0.31, kind: 2, play: 0, under: 1, loose: 5, tip: .9, spot: .9, tune: 3, ring: .4, amount: .4, shut: .7, bend: 0, smooth: .45, roll: 4, rate: 32 },
  'Falling stick': { volume: 1.15, kind: 2, play: 2, under: 2, loose: 2, tip: .72, spot: .8, tune: 7, ring: .12, amount: .4, gap: .7, bend: 0, smooth: .6, roll: 3, rate: 7, tail: .25 },
  'Sand shaker': { volume: 0.80, kind: 2, play: 2, under: 4, loose: 5, tip: .5, amount: .9, gap: 1, bend: 0, smooth: .4, roll: 5, rate: 16, noise: 1.2 }
};
if (typeof module !== 'undefined') module.exports = { CaltropEngine, PRESETS, DEF, UNDER, LOOSE, ROLLS };
