// The browser prototype's holes for its six nests, four passes each, in the form `deathwatch_test --patterns` writes.
//   node reference/reference.js > a.txt && ./dw --patterns > b.txt && diff a.txt b.txt
const DW = require('./engine.js')();
for (const [name, state] of DW.NESTS)
  for (let pass = 0; pass < 4; pass++)
    for (let bi = 0; bi < 4; bi++) {
      const p = DW.pattern(state, bi, pass);
      let line = `${name}|${pass}|${bi}|`;
      p.forEach((h, i) => { if (h) line += `${i}:${h.burst}:${h.gap}:${h.pick}:${h.answer ? 1 : 0}:${h.vel.toFixed(3)} `; });
      console.log(line);
    }
