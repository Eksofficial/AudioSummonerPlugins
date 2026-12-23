// Renders the browser preview's engine (reference/engine.js): node reference_render.js <outdir>
// Each line of cases.txt is what machine_reference.cpp plays; <n>.f64 holds the sound as raw doubles.
const fs = require('fs'), path = require('path'), { DeadfallEngine, PRESETS, DEFAULTS } = require('../reference/engine.js');
const D = process.argv[2], sr = 48000, keys = ['decay', 'drop', 'settle', 'stiff', 'hard', 'heft', 'click', 'frame', 'rubble', 'twang', 'growl', 'hold', 'drive', 'slabAt', 'beat', 'growlKind', 'stack', 'body', 'ground', 'fallKind', 'fall'];
const cases = Object.entries(PRESETS).map(([n, p]) => [n, p]);
for (const k of [1, 2]) cases.push(['Growl ' + k, { note: 31, decay: 1.2, growl: .8, growlKind: k, hard: .6 }]);
cases.push(['Hoist', { note: 28, decay: 1.5, fall: 1, fallKind: 1, beat: .7, hard: .8, body: 1, ground: 2 }], ['Skin roll', { note: 33, decay: .6, fall: 1, fallKind: 3, beat: .5, body: 2, ground: 3 }], ['Ice', { note: 38, decay: 1, body: 3, ground: 1, slabAt: .3 }], ['Two', { note: 26, decay: 2, stack: 2, hard: .9, slabAt: .6 }]);
fs.writeFileSync(D + '/cases.txt', cases.map(([n, q], i) => {
  const p = { ...DEFAULTS, ...q, spring: 0, tail: 0, volume: 1 }; if (p.slabAt === undefined) p.slabAt = 1e9;
  const e = new DeadfallEngine(sr, 4, 1); e.set(p); const N = sr * 2.4 | 0, a = new Float64Array(N); e.strike(p.note, .9); const r = 1.5 * sr; e.process(a, 0, r); e.release(); e.process(a, r, N - r);
  fs.writeFileSync(`${D}/${i}.f64`, Buffer.from(a.buffer)); return [p.note, ...keys.map(k => +p[k])].join(' ') + ' ' + n.replace(/ /g, '_');
}).join('\n') + '\n');
