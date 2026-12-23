// Renders the browser preview's engine (reference/engine.js): node reference_render.js <outdir>
// Each line of cases.txt is what machine_reference.cpp plays; <n>.f32 holds the stereo sound.
const fs = require('fs'), { TestudoEngine, PRESETS, sound, ALL, ONE } = require('../reference/engine.js');
const D = process.argv[2], sr = 48000, A = ['spot', 'smooth', 'drive', 'shut', 'yard', 'yardT', 'wide'], O = ['wall', 'by', 'hands', 'spread', 'tune', 'bend', 'ring'];
const cases = Object.entries(PRESETS).map(([n, p]) => [n, sound(p)]);
for (let w = 0; w < 6; w++) cases.push(['wall ' + w, { all: { ...ALL, yard: 0 }, s: Array.from({ length: 5 }, (_, i) => ({ ...ONE, wall: w, by: i, hands: 1, bend: .7, tune: i * 3 - 6 })) }]);
fs.writeFileSync(D + '/cases.txt', cases.map(([n, q], i) => {
  const e = new TestudoEngine(sr, 1); e.set({ all: { ...q.all, volume: 1 }, s: q.s }); e.s.forEach(s => s.build()); const N = sr * 3, L = new Float32Array(N), R = new Float32Array(N);
  for (let k = 0; k < N; k += 16) { if (k % 24000 === 0 && k < 120000) e.strike(k / 24000, .9); if (k === 132000) e.shutNow(); e.process(L, R, k, 16); }
  const a = new Float32Array(N * 2); for (let k = 0; k < N; k++) { a[2 * k] = L[k]; a[2 * k + 1] = R[k]; } fs.writeFileSync(`${D}/${i}.f32`, Buffer.from(a.buffer));
  return n.replace(/ /g, '_') + ' ' + A.map(k => +q.all[k]).join(' ') + ' ' + q.s.map(s => O.map(k => +s[k]).join(' ')).join(' ');
}).join('\n') + '\n');
