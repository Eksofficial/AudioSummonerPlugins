// Deathwatch engine. One self-contained function so the same code runs in the
// browser audio thread, on the page and in Node (offline renders).
function DeathwatchCore () {
  'use strict';

  // ---------- seeded randomness ----------
  function hash () {
    let h = 2166136261 >>> 0;
    for (let i = 0; i < arguments.length; i++) {
      h ^= arguments[i] | 0;
      h = Math.imul(h, 16777619) >>> 0;
      h ^= h >>> 13;
      h = Math.imul(h, 0x5bd1e995) >>> 0;
    }
    h ^= h >>> 15;
    return (h >>> 0) / 4294967296;
  }
  function rng (seed) {
    let s = (seed >>> 0) || 1;
    return function () {
      s ^= s << 13; s >>>= 0; s ^= s >>> 17; s ^= s << 5; s >>>= 0;
      return s / 4294967296;
    };
  }

  // ---------- the four beetles ----------
  const ROLES = [
    { name: 'The Elder',   habit: 'slow knocks on the beat', most: 0.45, lag: 6,
      w: [1.6, 0, 0.1, 0.2, 0.5, 0, 0.3, 0.1, 1.1, 0, 0.4, 0.3, 0.5, 0, 0.45, 0.1] },
    { name: 'The Watcher', habit: 'taps in flurries', most: 0.6, lag: 3,
      w: [0.3, 0.1, 0.5, 0.2, 1.2, 0, 0.4, 0.7, 0.3, 0.3, 0.8, 0.1, 1.2, 0.2, 0.4, 0.6] },
    { name: 'The Borer',   habit: 'scrapes between the knocks', most: 0.4, lag: 2,
      w: [0, 0.2, 0.3, 0.9, 0, 0.2, 0.8, 0.2, 0, 0.3, 0.4, 0.9, 0, 0.2, 0.7, 0.5] },
    { name: 'The Mite',    habit: 'small and busy', most: 0.9, lag: 1,
      w: [0.4, 0.5, 0.9, 0.5, 0.4, 0.6, 0.9, 0.4, 0.4, 0.5, 0.9, 0.6, 0.4, 0.6, 0.9, 0.7] }
  ];

  const FOODS = ['knock', 'tick', 'rasp', 'pin', 'sawdust', 'sigil', 'own'];

  // Which steps of one beetle's loop are bored, for one pass of the loop.
  // Returns an array of length b.steps: null, or {vel, burst, gap, pick, answer}.
  function basePattern (state, bi) {
    const b = state.beetles[bi], role = ROLES[bi], n = b.steps;
    const out = new Array(n).fill(null);
    const k = b.appetite <= 0 ? 0 : Math.max(1, Math.round(Math.pow(b.appetite, 1.35) * n * role.most));
    const order = [];
    for (let i = 0; i < n; i++)
      order.push([role.w[i % 16] * 0.9 + hash(b.seed, i, 1) * 1.15, i]);
    order.sort(function (x, y) { return y[0] - x[0]; });
    for (let j = 0; j < k; j++) {
      const i = order[j][1];
      out[i] = hit(b, i, 0.55 + 0.45 * Math.min(1, role.w[i % 16] * 0.55 + hash(b.seed, i, 2) * 0.6));
    }
    return out;
  }

  function hit (b, i, vel) {
    const flurry = hash(b.seed, i, 3) < b.flurry * 0.75;
    return {
      vel: vel,
      burst: flurry ? 3 + Math.floor(hash(b.seed, i, 4) * (2 + b.flurry * 4)) : 1,
      gap: [2, 2, 3, 4][Math.floor(hash(b.seed, i, 5) * 4)],
      pick: Math.floor(hash(b.seed, i, 6) * 4096),
      answer: false
    };
  }

  function pattern (state, bi, pass) {
    const b = state.beetles[bi], n = b.steps;
    const out = basePattern(state, bi);

    // Answer: a beetle repeats what the one above it just knocked, a little later.
    if (bi > 0 && state.answer > 0 && state.beetles[bi - 1].on && b.appetite > 0) {
      const lead = basePattern(state, bi - 1), lag = ROLES[bi].lag;
      for (let i = 0; i < lead.length; i++) {
        if (!lead[i] || hash(b.seed, i, 7) >= state.answer * 0.8) continue;
        const at = (i + lag) % n;
        if (out[at]) continue;
        const h = hit(b, at, lead[i].vel * 0.6);
        h.answer = true;
        out[at] = h;
      }
    }

    // Restless: later passes of the phrase wander. A sealed beetle never does.
    const v = pass % Math.max(1, state.phrase);
    if (v > 0 && !b.locked && state.restless > 0) {
      const src = out.slice();
      for (let i = 0; i < n; i++) {
        if (hash(b.seed, i, v, 11) >= state.restless * 0.45) continue;
        if (src[i]) {
          const to = (i + (hash(b.seed, i, v, 12) < 0.5 ? n - 1 : 1)) % n;
          if (!out[to]) { out[to] = src[i]; out[i] = null; }
          else out[i] = null;
        } else if (hash(b.seed, i, v, 13) < 0.3 && b.appetite > 0) {
          out[i] = hit(b, i + 64 * v, 0.4);
        }
      }
      if (v === state.phrase - 1) {            // last pass: a small scramble at the end
        for (let i = n - 4; i < n; i++)
          if (i >= 0 && out[i] && hash(b.seed, i, v, 14) < state.restless)
            out[i] = Object.assign({}, out[i], { burst: 3 + Math.floor(hash(b.seed, i, 15) * 3), gap: 3 });
      }
    }

    // Holes the person bored or filled by hand.
    const edits = b.edits || {};
    for (const key in edits) {
      const i = +key;
      if (i >= n) continue;
      if (edits[key]) { if (!out[i]) out[i] = hit(b, i, 0.85); }
      else out[i] = null;
    }
    return out;
  }

  // ---------- the food: tiny sounds ----------
  const VARS = 8;

  function normalise (buf, peak) {
    let m = 0, dc = 0;
    for (let i = 0; i < buf.length; i++) dc += buf[i];
    dc /= buf.length || 1;
    for (let i = 0; i < buf.length; i++) { buf[i] -= dc; m = Math.max(m, Math.abs(buf[i])); }
    if (m > 1e-6) for (let i = 0; i < buf.length; i++) buf[i] *= peak / m;
    const f = Math.min(buf.length >> 1, 96);
    for (let i = 0; i < f; i++) buf[buf.length - 1 - i] *= i / f;
    for (let i = 0; i < Math.min(8, buf.length); i++) buf[i] *= i / 8;
    return buf;
  }

  function bandpass (sr) {
    let z1 = 0, z2 = 0;
    return function (x, f, q) {
      const w = 2 * Math.PI * Math.min(f, sr * 0.45) / sr, al = Math.sin(w) / (2 * q), a0 = 1 + al;
      const b0 = al / a0, a1 = -2 * Math.cos(w) / a0, a2 = (1 - al) / a0;
      const y = b0 * x + z1;
      z1 = -a1 * y + z2;
      z2 = -b0 * x - a2 * y;
      return y;
    };
  }

  function makeFood (food, v, sr) {
    const r = rng(7919 + v * 104729 + FOODS.indexOf(food) * 31337);
    const TAU = Math.PI * 2;
    if (food === 'knock') {
      const out = new Float32Array(Math.floor(sr * 0.36));
      const f = 92 + r() * 34, lp = bandpass(sr);
      let p1 = 0, p2 = 0, p3 = 0;
      for (let i = 0; i < out.length; i++) {
        const t = i / sr, bend = 1 + 0.5 * Math.exp(-t / 0.008);
        p1 += TAU * f * bend / sr; p2 += TAU * f * 2.17 * bend / sr; p3 += TAU * f * 3.93 / sr;
        out[i] = Math.sin(p1) * Math.exp(-t / 0.085) + 0.5 * Math.sin(p2) * Math.exp(-t / 0.038)
               + 0.28 * Math.sin(p3) * Math.exp(-t / 0.018)
               + 2.2 * lp((r() * 2 - 1) * Math.exp(-t / 0.0025), 1500, 0.8);
      }
      return normalise(out, 0.95);
    }
    if (food === 'tick') {
      const out = new Float32Array(Math.floor(sr * 0.055));
      const f = 2100 + r() * 900, lo = 380 + r() * 160;
      let prev = 0;
      for (let i = 0; i < out.length; i++) {
        const t = i / sr, n = r() * 2 - 1;
        out[i] = 0.9 * (n - prev) * Math.exp(-t / 0.0009)
               + Math.sin(TAU * f * t) * Math.exp(-t / 0.0045)
               + 0.45 * Math.sin(TAU * f * 1.63 * t) * Math.exp(-t / 0.0022)
               + 0.6 * Math.sin(TAU * lo * t) * Math.exp(-t / 0.008);
        prev = n;
      }
      return normalise(out, 0.8);
    }
    if (food === 'rasp') {
      const len = 0.09 + r() * 0.14;
      const out = new Float32Array(Math.floor(sr * len));
      const bp = bandpass(sr), f0 = 800 + r() * 1400, f1 = 1200 + r() * 2200, teeth = 55 + r() * 90;
      let ph = 0;
      for (let i = 0; i < out.length; i++) {
        const u = i / out.length;
        ph += teeth * (1 + 0.5 * u) / sr;
        if (ph >= 1) ph -= 1;
        const env = Math.min(1, u * 9) * Math.pow(1 - u, 0.8);
        out[i] = bp((r() * 2 - 1) * Math.exp(-ph * 9), f0 + (f1 - f0) * u, 3.5) * env;
      }
      return normalise(out, 0.55);
    }
    if (food === 'pin') {
      const out = new Float32Array(Math.floor(sr * 0.16));
      const f = [2637, 3136, 3520, 4186, 4699, 5274, 2349, 3951][v % 8];
      for (let i = 0; i < out.length; i++) {
        const t = i / sr;
        out[i] = Math.sin(TAU * f * t) * Math.exp(-t / 0.032)
               + 0.4 * Math.sin(TAU * f * 1.506 * t) * Math.exp(-t / 0.014)
               + 0.2 * Math.sin(TAU * f * 2.41 * t) * Math.exp(-t / 0.006)
               + 0.5 * (r() * 2 - 1) * Math.exp(-t / 0.0004);
      }
      return normalise(out, 0.5);
    }
    // sawdust: a handful of tiny grains
    const out = new Float32Array(Math.floor(sr * 0.11));
    const grains = 5 + Math.floor(r() * 9);
    for (let g = 0; g < grains; g++) {
      const at = Math.floor(Math.pow(r(), 1.6) * out.length * 0.85), a = 0.25 + r() * 0.75;
      const bp = bandpass(sr), f = 1800 + r() * 6000, L = Math.floor(sr * (0.001 + r() * 0.004));
      for (let i = 0; i < L * 3 && at + i < out.length; i++)
        out[at + i] += a * bp((r() * 2 - 1) * Math.exp(-i / (L * 0.5)), f, 2);
    }
    return normalise(out, 0.6);
  }

  // A drawn sigil read as a waveform: the line's height is the speaker's position.
  function makeSigil (table, v, sr) {
    const freq = [196, 262, 330, 392, 523, 147, 660, 440][v % 8];
    const out = new Float32Array(Math.floor(sr * (0.07 + 0.025 * (v % 4))));
    const N = table.length;
    let ph = 0;
    for (let i = 0; i < out.length; i++) {
      const t = i / sr;
      ph += freq * (1 + 1.4 * Math.exp(-t / 0.006)) / sr;
      ph -= Math.floor(ph);
      const x = ph * N, a = Math.floor(x) % N, b = (a + 1) % N, fr = x - Math.floor(x);
      out[i] = (table[a] * (1 - fr) + table[b] * fr) * Math.exp(-t / (0.018 + 0.006 * (v % 4)));
    }
    return normalise(out, 0.6);
  }

  // Cut the person's own sound into small mouthfuls at its onsets.
  function sliceSample (data, sr) {
    const hop = Math.max(64, Math.floor(sr * 0.006));
    const env = [];
    for (let i = 0; i + hop <= data.length; i += hop) {
      let e = 0;
      for (let j = 0; j < hop; j++) e += data[i + j] * data[i + j];
      env.push(Math.sqrt(e / hop));
    }
    let top = 1e-9;
    for (const e of env) top = Math.max(top, e);
    const found = [];
    let last = -100;
    for (let i = 1; i < env.length; i++) {
      const rise = env[i] - env[i - 1];
      if (rise > top * 0.07 && i - last > 12) { found.push([rise, i * hop - hop]); last = i; }
    }
    found.sort(function (a, b) { return b[0] - a[0]; });
    const starts = found.slice(0, 16).map(function (f) { return Math.max(0, f[1]); });
    for (let k = 0; starts.length < 12 && k < 64; k++) {
      const at = Math.floor(hash(k, data.length, 99) * data.length * 0.95);
      let e = 0;
      for (let j = at; j < Math.min(data.length, at + hop); j++) e += Math.abs(data[j]);
      if (e / hop > top * 0.08) starts.push(at);
    }
    if (!starts.length) starts.push(0);
    return starts.map(function (s, k) {
      const len = Math.min(data.length - s, Math.floor(sr * [0.04, 0.07, 0.12, 0.2][k % 4]));
      return normalise(Float32Array.from(data.subarray(s, s + Math.max(64, len))), 0.8);
    });
  }

  // The tiny sounds are lifted so they are heard beside the knocks.
  const GAIN = { knock: 0.72, tick: 1.55, rasp: 1.8, pin: 2.3, sawdust: 1.9, sigil: 1.3, own: 1.2 };

  // ---------- the wood ----------
  const WOODS = {
    beam:  { name: 'Oak beam',   modes: [[118, 16], [247, 20], [433, 18], [712, 14]] },
    lid:   { name: 'Coffin lid', modes: [[84, 22], [151, 26], [268, 24], [397, 18], [615, 14]] },
    floor: { name: 'Floorboard', modes: [[167, 10], [322, 13], [548, 12], [904, 10]] },
    clock: { name: 'Clock case', modes: [[352, 26], [641, 30], [1178, 28], [1930, 22]] }
  };

  class Engine {
    constructor (sr, onEvent) {
      this.sr = sr;
      this.onEvent = onEvent || function () {};
      this.state = null;
      this.playing = false;
      this.foods = {};
      for (const f of ['knock', 'tick', 'rasp', 'pin', 'sawdust']) {
        this.foods[f] = [];
        for (let v = 0; v < VARS; v++) this.foods[f].push(makeFood(f, v, sr));
      }
      const tri = new Float32Array(256);
      for (let i = 0; i < 256; i++) tri[i] = Math.sin(i / 256 * Math.PI * 2) + 0.5 * Math.sin(i / 256 * Math.PI * 10);
      this.setSigil(tri);
      this.foods.own = this.foods.sawdust;
      this.voices = [];
      this.queue = [];
      this.step = 0;
      this.toNext = 0;
      this.now = 0;
      this.knockBar = false;
      this.noise = rng(4242);
      this.res = [];
      this.woodKey = '';
      // small stone room: four delay lines, mixed together
      this.lines = [0.0297, 0.0371, 0.0411, 0.0533].map(function (t) {
        return { b: new Float32Array(Math.floor(t * sr * 1.7)), i: 0, lp: 0 };
      });
      this.smooth = { hollow: 0, crypt: 0, level: 0.8 };
    }

    setSigil (table) {
      this.foods.sigil = [];
      for (let v = 0; v < VARS; v++) this.foods.sigil.push(makeSigil(table, v, this.sr));
    }

    setSample (data) { this.foods.own = sliceSample(data, this.sr); }

    handle (m) {
      if (m.type === 'state') this.state = m.state;
      else if (m.type === 'sigil') this.setSigil(m.data);
      else if (m.type === 'sample') this.setSample(m.data);
      else if (m.type === 'knock') this.threeKnocks(this.now + 64, Math.floor(this.sr * 0.42));
      else if (m.type === 'play') {
        this.playing = m.on;
        this.queue.length = 0;
        if (m.on) { this.step = 0; this.toNext = 0; this.knockBar = false; }
        this.onEvent({ type: 'pos', step: m.on ? 0 : -1, len: 1 });
      }
    }

    threeKnocks (from, gap) {
      for (let k = 0; k < 3; k++)
        this.queue.push({ at: from + k * gap, b: 0, step: -1, vel: 1, pick: 3, food: 'knock', tune: -3, omen: true });
    }

    scheduleStep (len) {
      const s = this.state, g = this.step, sr = this.sr;
      // Omen: the last bar of every N falls silent, then three knocks.
      const omen = s.omen > 0 && (Math.floor(g / 16) % s.omen) === s.omen - 1;
      if (omen && g % 16 === 4) this.threeKnocks(this.now, len * 4);
      this.knockBar = omen;
      if (omen) return;
      for (let bi = 0; bi < s.beetles.length; bi++) {
        const b = s.beetles[bi];
        if (!b.on) continue;
        const i = g % b.steps, h = pattern(s, bi, Math.floor(g / b.steps))[i];
        if (!h) continue;
        let late = 0;
        if (g % 2 === 1) late += s.swing * 0.36 * len;
        late += hash(b.seed, g % (16 * Math.max(1, s.phrase)), 21) * s.loose * 0.45 * len;
        const gap = len / h.gap;
        let t = 0;
        for (let k = 0; k < h.burst; k++) {
          let pick = h.pick + k, tune = b.tune + (h.answer ? 5 : 0), vel = h.vel * (1 - 0.09 * k), rev = false, cut = 1;
          // Rot: some taps land wrong in soft wood.
          if (s.rot > 0 && hash(b.seed, g, k, 31) < s.rot * 0.45) {
            const kind = hash(b.seed, g, k, 32);
            if (kind < 0.3) rev = true;
            else if (kind < 0.55) tune -= 12;
            else if (kind < 0.8) cut = 0.12;
            else vel = 0;
          }
          if (vel > 0.02)
            this.queue.push({ at: this.now + Math.floor(late + t), b: bi, step: i, vel: vel, pick: pick,
              food: b.food, tune: tune, rev: rev, cut: cut, first: k === 0 });
          t += gap * Math.pow(0.93, k);        // a flurry speeds up, like the real beetle
        }
      }
    }

    start (e) {
      const set = this.foods[e.food] || this.foods.tick;
      const buf = set[e.pick % set.length];
      const b = this.state.beetles[e.b];
      const pan = Math.max(-1, Math.min(1, (b.pan || 0) + (hash(e.pick, e.b, 41) - 0.5) * 0.3));
      const a = (pan + 1) * Math.PI / 4;
      const g = e.vel * e.vel * (e.omen ? 1 : b.level) * (GAIN[e.food] || 1);
      const rate = Math.pow(2, (e.tune + (hash(e.pick, 42) - 0.5) * 0.5) / 12);
      if (this.voices.length > 48) this.voices.shift();
      this.voices.push({ buf: buf, pos: 0, rate: rate, l: Math.cos(a) * g, r: Math.sin(a) * g,
        rev: !!e.rev, end: Math.floor(buf.length * (e.cut || 1)) });
      this.onEvent({ type: 'hit', b: e.b, step: e.step, vel: e.vel, omen: !!e.omen, first: e.first !== false });
    }

    wood (key) {
      this.woodKey = key;
      const sr = this.sr;
      this.res = (WOODS[key] || WOODS.beam).modes.map(function (m, i) {
        const w = 2 * Math.PI * m[0] / sr, al = Math.sin(w) / (2 * m[1]), a0 = 1 + al;
        return { b0: al / a0, a1: -2 * Math.cos(w) / a0, a2: (1 - al) / a0,
          z1: 0, z2: 0, l: i % 2 ? 0.45 : 1, r: i % 2 ? 1 : 0.55, g: 2.6 };
      });
    }

    render (L, R, n) {
      const s = this.state;
      L.fill(0, 0, n); R.fill(0, 0, n);
      if (!s) return;
      if (this.woodKey !== s.wood) this.wood(s.wood);
      const len = Math.floor(this.sr * 60 / s.tempo / 4);
      for (let i = 0; i < n; i++) {
        if (this.playing) {
          if (this.toNext <= 0) {
            this.scheduleStep(len);
            this.onEvent({ type: 'pos', step: this.step, len: len, omen: this.knockBar });
            this.step++;
            this.toNext = len;
          }
          this.toNext--;
        }
        for (let q = this.queue.length - 1; q >= 0; q--)
          if (this.queue[q].at <= this.now) { this.start(this.queue[q]); this.queue.splice(q, 1); }

        let l = 0, r = 0;
        for (let v = this.voices.length - 1; v >= 0; v--) {
          const vo = this.voices[v];
          const p = vo.pos, k = p | 0;
          if (k >= vo.end - 1) { this.voices.splice(v, 1); continue; }
          const top = vo.buf.length - 1;
          const x0 = vo.buf[vo.rev ? top - k : k], x1 = vo.buf[vo.rev ? top - k - 1 : k + 1];
          let x = x0 + (x1 - x0) * (p - k);
          if (vo.end < vo.buf.length && k > vo.end - 64) x *= (vo.end - k) / 64;
          l += x * vo.l; r += x * vo.r;
          vo.pos += vo.rate;
        }
        // Rot also sheds dust.
        if (this.playing && s.rot > 0 && this.noise() < s.rot * 22 / this.sr) {
          const d = (this.noise() - 0.5) * 0.5;
          l += d * this.noise(); r += d * this.noise();
        }

        this.smooth.hollow += (s.hollow - this.smooth.hollow) * 0.002;
        this.smooth.crypt += (s.crypt - this.smooth.crypt) * 0.002;
        this.smooth.level += (s.level - this.smooth.level) * 0.002;

        const mono = (l + r) * 0.5;
        let wl = 0, wr = 0;
        for (let m = 0; m < this.res.length; m++) {
          const f = this.res[m];
          const y = f.b0 * mono + f.z1;
          f.z1 = -f.a1 * y + f.z2;
          f.z2 = -f.b0 * mono - f.a2 * y;
          wl += y * f.g * f.l; wr += y * f.g * f.r;
        }
        l += wl * this.smooth.hollow; r += wr * this.smooth.hollow;

        const d0 = this.lines[0], d1 = this.lines[1], d2 = this.lines[2], d3 = this.lines[3];
        const a = d0.b[d0.i], b = d1.b[d1.i], c = d2.b[d2.i], d = d3.b[d3.i];
        const fb = 0.5 * (0.62 + 0.3 * this.smooth.crypt);
        const mix = [a + b + c + d, a - b + c - d, a + b - c - d, a - b - c + d];
        for (let m = 0; m < 4; m++) {
          const ln = this.lines[m];
          ln.lp += (mix[m] * fb - ln.lp) * 0.45;
          ln.b[ln.i] = ln.lp + (m % 2 ? r : l) * 0.45;
          if (++ln.i >= ln.b.length) ln.i = 0;
        }
        l += (a + c) * this.smooth.crypt * 0.7;
        r += (b + d) * this.smooth.crypt * 0.7;

        const gain = this.smooth.level * 1.9;
        L[i] = Math.tanh(l * gain);
        R[i] = Math.tanh(r * gain);
        this.now++;
      }
    }
  }

  // ---------- nests (presets) ----------
  function beetle (food, appetite, flurry, tune, steps, level, pan, seed, on) {
    return { on: on !== false, food: food, appetite: appetite, flurry: flurry, tune: tune, steps: steps,
      level: level, pan: pan, seed: seed, locked: false, edits: {} };
  }
  function nest (o, beetles) {
    return Object.assign({ tempo: 100, swing: 0, loose: 0.08, answer: 0.3, restless: 0.2, phrase: 4,
      wood: 'beam', hollow: 0.35, crypt: 0.2, rot: 0, omen: 0, level: 0.8, beetles: beetles }, o);
  }
  const NESTS = [
    ['Rafters', nest({ tempo: 104, swing: 0.2, answer: 0.35, restless: 0.25, hollow: 0.4, crypt: 0.18 }, [
      beetle('knock', 0.55, 0.05, 0, 16, 0.9, 0, 11), beetle('tick', 0.6, 0.45, 0, 16, 0.75, -0.35, 23),
      beetle('rasp', 0.45, 0.1, 0, 16, 0.6, 0.4, 37), beetle('pin', 0.35, 0.15, 0, 16, 0.4, 0.15, 41)])],
    ['Sickroom', nest({ tempo: 72, loose: 0.22, answer: 0.5, restless: 0.3, hollow: 0.6, crypt: 0.55, omen: 4 }, [
      beetle('knock', 0.3, 0, -4, 16, 0.85, 0, 5), beetle('tick', 0.35, 0.8, -2, 16, 0.8, -0.5, 8),
      beetle('tick', 0.3, 0.6, 7, 12, 0.4, 0.5, 13), beetle('sawdust', 0.25, 0, 0, 16, 0.3, 0.2, 21, false)])],
    ['Clock Case', nest({ tempo: 122, loose: 0, answer: 0.25, restless: 0.12, wood: 'clock', hollow: 0.45, crypt: 0.12 }, [
      beetle('knock', 0.4, 0, 7, 16, 0.5, 0, 61), beetle('tick', 0.85, 0.15, 3, 16, 0.7, -0.3, 62),
      beetle('pin', 0.4, 0.1, 0, 12, 0.45, 0.45, 63), beetle('tick', 0.45, 0.35, 12, 14, 0.45, 0.2, 64)])],
    ['Loose Boards', nest({ tempo: 96, swing: 0.55, loose: 0.3, answer: 0.2, restless: 0.35, wood: 'floor', hollow: 0.55 }, [
      beetle('knock', 0.6, 0.1, 2, 16, 0.9, 0, 71), beetle('tick', 0.5, 0.35, -5, 12, 0.75, -0.4, 72),
      beetle('rasp', 0.55, 0.2, -5, 11, 0.6, 0.45, 73), beetle('sawdust', 0.5, 0.2, 0, 7, 0.45, 0.1, 74)])],
    ['Coffin Lid', nest({ tempo: 88, answer: 0.6, restless: 0.2, wood: 'lid', hollow: 0.75, crypt: 0.35, omen: 8 }, [
      beetle('knock', 0.5, 0.15, -7, 16, 0.9, 0, 81), beetle('knock', 0.3, 0.2, 5, 16, 0.55, -0.45, 82),
      beetle('rasp', 0.5, 0.05, -12, 16, 0.7, 0.4, 83), beetle('tick', 0.35, 0.7, -7, 16, 0.55, 0.15, 84)])],
    ['Infestation', nest({ tempo: 136, swing: 0.1, loose: 0.12, answer: 0.55, restless: 0.65, phrase: 8, rot: 0.4, hollow: 0.3, crypt: 0.15 }, [
      beetle('knock', 0.65, 0.25, 0, 16, 0.85, 0, 91), beetle('tick', 0.8, 0.75, 0, 16, 0.65, -0.55, 92),
      beetle('rasp', 0.65, 0.4, 5, 13, 0.55, 0.55, 93), beetle('sigil', 0.55, 0.45, 0, 16, 0.45, 0.2, 94)])]
  ];

  return { hash: hash, rng: rng, ROLES: ROLES, FOODS: FOODS, WOODS: WOODS, NESTS: NESTS,
    pattern: pattern, Engine: Engine, sliceSample: sliceSample };
}
if (typeof module !== 'undefined') module.exports = DeathwatchCore;
