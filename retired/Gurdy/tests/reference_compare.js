// Compares two float32 renders: node reference_compare.js <a.f32> <b.f32> <sampleRate>
"use strict";
const fs = require("fs");
const rd = f => { const b = fs.readFileSync(f); return new Float32Array(b.buffer, b.byteOffset, b.length / 4); };
const a = rd(process.argv[2]), b = rd(process.argv[3]), sr = +process.argv[4];
if (a.length !== b.length) { console.log(`length differs: ${a.length} vs ${b.length}`); process.exit(1); }
let peak = 0, maxd = 0, at = 0, se = 0, ss = 0, nan = 0;
for (let i = 0; i < a.length; i++) {
  if (!isFinite(b[i])) nan++;
  const d = Math.abs(a[i] - b[i]); if (d > maxd) { maxd = d; at = i; }
  peak = Math.max(peak, Math.abs(a[i])); se += (a[i] - b[i]) ** 2; ss += a[i] ** 2;
}
const db = x => (20 * Math.log10(x)).toFixed(1);
console.log(`${sr} Hz: peak ${peak.toFixed(3)}, largest difference ${maxd.toExponential(2)} (${db(maxd)} dBFS) at ${(at / 2 / sr).toFixed(3)} s, ` +
  `difference energy ${(10 * Math.log10(se / ss)).toFixed(1)} dB below the signal, non-finite samples ${nan}`);
process.exit(maxd < 1e-3 && nan === 0 ? 0 : 2);
