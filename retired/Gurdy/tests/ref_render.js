// Renders reference_script.txt through the prototype engine (../reference/dsp.js) with Math.random replaced by
// the same seeded generator the C++ port uses, and writes interleaved float32 stereo.
// node ref_render.js <sampleRate> <seed> <out.f32>
"use strict";
const fs = require("fs"), path = require("path");
const [sr, seed, out] = [+process.argv[2], +process.argv[3] >>> 0, process.argv[4]];
let a = seed;
Math.random = () => { a = a + 0x6D2B79F5 | 0; let t = Math.imul(a ^ a >>> 15, 1 | a); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
const DSP = new Function(fs.readFileSync(path.join(__dirname, "../reference/dsp.js"), "utf8") + "\nreturn DSP;")();
const Engine = DSP();
const e = new Engine(sr);
const ev = fs.readFileSync(path.join(__dirname, "reference_script.txt"), "utf8").split("\n").filter(l => l && l[0] !== "#").map(l => {
  const w = l.split(" "); return { blk: Math.round((+w[0] / 32) * sr / 48000), w: w.slice(1) };
});
function apply(w) {
  const n = w.slice(1).map(Number);
  switch (w[0]) {
    case "on": e.msg({ t: "on", id: n[0], midi: n[1], vel: n[2] }); break;
    case "off": e.msg({ t: "off", id: n[0] }); break;
    case "drum": e.msg({ t: "drum", pad: n[0], vel: n[1] }); break;
    case "inst": e.msg({ t: "inst", v: n[0] }); break;
    case "macro": e.msg({ t: "macro", inst: n[0], k: n[1], v: n[2] }); break;
    case "p": e.msg({ t: "p", k: w[1], v: +w[2] }); break;
    case "scale": e.msg({ t: "scale", root: n[0], mode: Engine.MODES[n[1]], oct: n[2] }); break;
    case "pat": e.msg({ t: "pat", drums: w.slice(1, 13).map(r => r.split("").map(c => c === "x" ? 1 : 0)), mel: w[13].split(",").map(Number) }); break;
    case "play": e.msg({ t: "play", on: !!n[0] }); break;
    case "punch": e.msg({ t: "punch", i: n[0], on: !!n[1] }); break;
    case "panic": e.msg({ t: "panic" }); break;
    default: throw new Error("unknown event " + w[0]);
  }
}
const blocks = Math.ceil(46 * sr / 32), L = new Float32Array(32), R = new Float32Array(32), o = new Float32Array(blocks * 64);
let k = 0;
for (let b = 0; b < blocks; b++) {
  while (k < ev.length && ev[k].blk <= b) apply(ev[k++].w);
  e.process(L, R, 32);
  for (let i = 0; i < 32; i++) { o[(b * 32 + i) * 2] = L[i]; o[(b * 32 + i) * 2 + 1] = R[i]; }
}
fs.writeFileSync(out, Buffer.from(o.buffer));
