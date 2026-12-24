// Renders the preview's engine (reference/engine.js): node reference_render.js <outdir>
// Each line of cases.txt is what machine_reference.cpp plays; <n>.f64 holds both sides as raw doubles, <n>.ev the shots.
const fs = require('fs'), { SpringaldEngine, PRESETS, DEF, sound, steps } = require('../reference/engine.js'), D = process.argv[2], sr = 48000, N = sr * 4;
const KEYS = ['kind', 'strung', 'lands', 'filter', 'draw', 'spot', 'buzz', 'twist', 'range', 'bright', 'bite', 'swoop', 'drive', 'yard', 'yardT', 'drift', 'glide', 'knock', 'wide', 'low', 'vary', 'hit'];
const line = [[0, 0, 1], [3, 5, .7], [6, 7, .9], [9, 3, .5], [12, 10, 1]], extra = {
  'Gut buzz and twist': { root: 40, scale: 0, st: line, kind: 0, buzz: .7, twist: .4, strung: 3, range: .8 }, 'Wire held': { root: 52, scale: 0, st: line, kind: 1, range: 1, buzz: .3 }, 'Band skein': { root: 45, scale: 0, st: line, kind: 3, filter: 1, bright: .7, bite: .5, strung: 4, twist: .3 },
  'High sinew': { root: 45, scale: 0, st: line, kind: 2, filter: 2, bright: .4, bite: .7, spot: .3, buzz: .3 }, 'Throat held glide': { root: 40, scale: 1, st: line, kind: 4, range: 1, glide: .5, strung: 8, spot: .8 }, 'Glass twist': { root: 57, scale: 0, st: line, kind: 5, twist: .6, buzz: .4, strung: 5, lands: 3, range: .3, bend: 1.1 } };
const bpm = 104, all = { ...PRESETS, ...extra };
fs.writeFileSync(D + '/cases.txt', Object.entries(all).map(([n, q], i) => {
  const e = new SpringaldEngine(sr, 5), p = { ...sound(q), volume: 1 }, log = [], shoot = e.shoot, rel = e.release; e.bend = q.bend || 1; e.set(p); e.seq.steps = steps(q); e.seq.bpm = bpm;
  e.shoot = function (a, v, s) { log.push([this.k, a, v]); return shoot.call(this, a, v, s); }; e.release = function (a) { log.push([this.k, -1, 0]); return rel.call(this, a); };
  const L = new Float64Array(N), R = new Float64Array(N); e.play(true); e.process(L, R, 0, N); const o = new Float64Array(2 * N); for (let k = 0; k < N; k++) { o[2 * k] = L[k]; o[2 * k + 1] = R[k]; }
  fs.writeFileSync(`${D}/${i}.f64`, Buffer.from(o.buffer)); fs.writeFileSync(`${D}/${i}.ev`, log.map(a => a.join(' ')).join('\n') + '\n'); return KEYS.map(k => +p[k]).join(' ') + ' ' + e.bend + ' ' + n.replace(/ /g, '_');
}).join('\n') + '\n');
