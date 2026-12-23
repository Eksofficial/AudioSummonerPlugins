// Renders the browser preview's engine (reference/engine.js): node reference_render.js <outdir>
// Each line of cases.txt is what machine_reference.cpp plays; <n>.f64 holds the sound as raw doubles.
const fs = require('fs'), { CaltropEngine, PRESETS, DEF } = require('../reference/engine.js');
const D = process.argv[2], sr = 48000, keys = ['under', 'loose', 'roll', 'tip', 'spot', 'tune', 'bend', 'ring', 'amount', 'gap', 'smooth', 'drive', 'rate', 'bpm', 'wash', 'noise', 'shut', 'low', 'play', 'tail', 'tailT'];
const cases = Object.entries(PRESETS); cases.push(['Foot', { under: 1, loose: 2, play: 3 }], ['Half', { under: 2, loose: 3, play: 1, tune: 3 }], ['Flam', { under: 0, loose: 4, play: 2, roll: 1 }], ['Low', { under: 5, loose: 1, play: 2, tune: -7 }]);
fs.writeFileSync(D + '/cases.txt', cases.map(([n, q], i) => {
  const p = { ...DEF, ...q, volume: 1 }, e = new CaltropEngine(sr, 1); e.set(p); const N = sr * 2 | 0, a = new Float64Array(N); e.play(p.play, .9); const r = 1.2 * sr; for (let k = 0; k < N; k += 64) { if (k === r) e.release(); e.process(a, k, 64); }
  fs.writeFileSync(`${D}/${i}.f64`, Buffer.from(a.buffer)); return keys.map(k => +p[k]).join(' ') + ' ' + n.replace(/ /g, '_');
}).join('\n') + '\n');
