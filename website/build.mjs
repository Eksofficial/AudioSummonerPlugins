// Website assets for every plugin: a 1024 x 1024 cover (PNG), a User Manual (PDF) and a ReadMe (PDF + README.md).
//   node website/build.mjs            all plugins that have website/plugins/<Name>.json
//   node website/build.mjs Matterize  one plugin
// Output: website/out/<Name>/<Name>_Cover.png, <Name>_Manual.pdf, README.md
// Content lives in website/plugins/<Name>.json (see website/README.md). Screenshots (optional) in website/screens/<Name>.png.
// Needs Playwright (Chromium) only; no plugin builds.
import fs from 'fs';
import path from 'path';
import { fileURLToPath } from 'url';
import { createRequire } from 'module';
const require = createRequire(import.meta.url);
const { chromium } = require('playwright');
const here = path.dirname(fileURLToPath(import.meta.url));
const ROMAN = ['', 'I', 'II', 'III', 'IV', 'V', 'VI', 'VII', 'VIII', 'IX', 'X', 'XI', 'XII','XIII','XIV','XV','XVI','XVII','XVIII','XIX','XX'];
const esc = s => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
const inline = s => esc(s).replace(/\*\*(.+?)\*\*/g, '<b>$1</b>').replace(/\*(.+?)\*/g, '<i>$1</i>');
const fontUrl = f => 'file://' + path.join(here, 'fonts', f);

// ------------------------------------------------------------------ cover art
function rng(seed) { let s = seed >>> 0 || 1; return () => (s = (s * 1664525 + 1013904223) >>> 0) / 4294967296; }
const C = 512, ORANGE = '#dd6030', GREY = '#5a5550', BG = '#130f10';
const P = (r, a) => [C + Math.cos(a) * r, C + Math.sin(a) * r];
const f1 = n => n.toFixed(1);

function frame(seed) {
  const r = rng(seed); let s = '';
  s += `<circle cx="${C}" cy="${C}" r="427" fill="none" stroke="${GREY}" stroke-width="3"/><circle cx="${C}" cy="${C}" r="342" fill="none" stroke="${GREY}" stroke-width="3"/>`;
  // cells between the two rings, irregular like an engraved dial
  let a = r() * 0.3;
  for (let i = 0; i < 18; i++) {
    const [x1, y1] = P(342, a), [x2, y2] = P(427, a);
    s += `<line x1="${f1(x1)}" y1="${f1(y1)}" x2="${f1(x2)}" y2="${f1(y2)}" stroke="${GREY}" stroke-width="3"/>`;
    const step = 0.28 + r() * 0.14, m = a + step / 2, len = 28 + r() * 40, rr = 342 + 20 + r() * 20;
    const [t1x, t1y] = P(rr, m), [t2x, t2y] = P(rr + len, m);
    s += `<line x1="${f1(t1x)}" y1="${f1(t1y)}" x2="${f1(t2x)}" y2="${f1(t2y)}" stroke="${GREY}" stroke-width="3"/>`;
    a += step;
  }
  s += `<circle cx="${C}" cy="${C}" r="157" fill="none" stroke="${GREY}" stroke-width="3"/>`;
  return s;
}
function star(R = 205, alpha = 0.38, rot = -Math.PI / 2) {
  const pts = [0, 2, 4, 1, 3, 0].map(k => P(R, rot + k * 2 * Math.PI / 5));
  return `<polyline points="${pts.map(p => p.map(f1).join(',')).join(' ')}" fill="none" stroke="${ORANGE}" stroke-opacity="${alpha}" stroke-width="3"/>`;
}
function waveRing(seed, R = 270, amp = 28, w = 9, comps = [[3, 1], [7, .6], [11, .35], [17, .2]]) {
  const r = rng(seed); const ph = comps.map(() => r() * 6.28);
  let d = '';
  for (let i = 0; i <= 360; i++) {
    const a = i / 360 * 6.2832; let m = 0;
    comps.forEach(([k, g], j) => { m += Math.sin(a * k + ph[j]) * g; });
    const [x, y] = P(R + m * amp / 1.6, a); d += (i ? 'L' : 'M') + f1(x) + ' ' + f1(y);
  }
  return `<path d="${d}Z" fill="none" stroke="${ORANGE}" stroke-width="${w}" stroke-linejoin="round"/>`;
}
const motifs = {
  wave: seed => star() + waveRing(seed),
  army(seed) { // a host: many points on rings, a few giants
    const r = rng(seed); let s = star(205, .3);
    for (let i = 0; i < 230; i++) { const rr = 200 + r() * 140, a = r() * 6.2832, [x, y] = P(rr, a); s += `<circle cx="${f1(x)}" cy="${f1(y)}" r="${(3 + r() * 5).toFixed(1)}" fill="${ORANGE}" fill-opacity="${(.45 + r() * .5).toFixed(2)}"/>`; }
    for (let i = 0; i < 6; i++) { const [x, y] = P(235 + r() * 90, r() * 6.2832); s += `<circle cx="${f1(x)}" cy="${f1(y)}" r="15" fill="none" stroke="${ORANGE}" stroke-width="5"/>`; }
    return s;
  },
  speakers(seed) { // eight speakers on a ring, the listener in the middle
    let s = star(205, .3);
    const names = [-90, -45, 0, 45, 90, 135, 180, 225];
    names.forEach((d, i) => { const a = d * Math.PI / 180, [x, y] = P(268, a), [ax, ay] = P(268, a - .22), [bx, by] = P(268, a + .22);
      s += `<path d="M${f1(ax)} ${f1(ay)}A268 268 0 0 1 ${f1(bx)} ${f1(by)}" fill="none" stroke="${ORANGE}" stroke-width="8" stroke-linecap="round"/><circle cx="${f1(x)}" cy="${f1(y)}" r="${i === 3 ? 17 : 21}" fill="${BG}" stroke="${ORANGE}" stroke-width="5"/>`; });
    return s + `<circle cx="${C}" cy="${C}" r="14" fill="${ORANGE}"/>`;
  },
  solo(seed) { // eight channel strips round the ring, two lit
    let s = star(205, .22);
    for (let i = 0; i < 8; i++) { const a = -Math.PI / 2 + i * Math.PI / 4, [x, y] = P(268, a), lit = i === 2 || i === 3;
      s += `<g transform="translate(${f1(x)} ${f1(y)}) rotate(${(a * 180 / Math.PI + 90).toFixed(1)})"><rect x="-22" y="-52" width="44" height="104" rx="4" fill="${lit ? ORANGE : 'none'}" fill-opacity="${lit ? .9 : 0}" stroke="${ORANGE}" stroke-width="5" stroke-opacity="${lit ? 1 : .55}"/></g>`; }
    return s;
  },
  impact(seed) { // a ring of spikes: heavy transients
    const r = rng(seed); let d = '';
    for (let i = 0; i <= 720; i++) { const a = i / 720 * 6.2832, spike = (i % 30 < 3) ? 40 + r() * 70 : r() * 12;
      const [x, y] = P(250 + spike, a); d += (i ? 'L' : 'M') + f1(x) + ' ' + f1(y); }
    return star(205, .3) + `<path d="${d}Z" fill="none" stroke="${ORANGE}" stroke-width="7" stroke-linejoin="round"/><circle cx="${C}" cy="${C}" r="94" fill="${ORANGE}" fill-opacity=".18" stroke="${ORANGE}" stroke-width="6"/>`;
  },
  hollow(seed) { // echo rings fading outward from an off-centre source
    let s = star(205, .2);
    for (let i = 0; i < 9; i++) s += `<circle cx="${C - 40 + i * 4}" cy="${C + 10}" r="${40 + i * 31}" fill="none" stroke="${ORANGE}" stroke-width="${(8 - i * .6).toFixed(1)}" stroke-opacity="${(1 - i * .1).toFixed(2)}"/>`;
    return s + `<circle cx="${C - 40}" cy="${C + 10}" r="12" fill="${ORANGE}"/>`;
  },
  meter(seed) { // a loudness gauge
    let s = star(205, .22); const a0 = Math.PI * 0.8, a1 = Math.PI * 2.2;
    for (let i = 0; i <= 40; i++) { const a = a0 + (a1 - a0) * i / 40, big = i % 5 === 0, [x1, y1] = P(262, a), [x2, y2] = P(big ? 318 : 298, a);
      s += `<line x1="${f1(x1)}" y1="${f1(y1)}" x2="${f1(x2)}" y2="${f1(y2)}" stroke="${ORANGE}" stroke-width="${big ? 7 : 4}" stroke-opacity="${i > 30 ? 1 : .7}"/>`; }
    const na = a0 + (a1 - a0) * .62, [nx, ny] = P(250, na);
    return s + `<line x1="${C}" y1="${C}" x2="${f1(nx)}" y2="${f1(ny)}" stroke="${ORANGE}" stroke-width="9" stroke-linecap="round"/><circle cx="${C}" cy="${C}" r="20" fill="${ORANGE}"/>`;
  },
  flame(seed) { // a ring of tongues of fire round a struck match
    const r = rng(seed); let s = star(205, .2), n = 30;
    const ring = (R, lo, hi, op, w) => { let d = ''; for (let i = 0; i < n; i++) { const a0 = i / n * 6.2832, a1 = (i + 1) / n * 6.2832, h = lo + r() * (hi - lo), lean = .05 + r() * .09;
      const [x0, y0] = P(R, a0), [tx, ty] = P(R + h, (a0 + a1) / 2 + lean), [x1, y1] = P(R, a1), [c0x, c0y] = P(R + h * .45, a0 - .03), [c1x, c1y] = P(R + h * .35, a1 + .05);
      d += (i ? 'L' : 'M') + f1(x0) + ' ' + f1(y0) + `Q${f1(c0x)} ${f1(c0y)} ${f1(tx)} ${f1(ty)}Q${f1(c1x)} ${f1(c1y)} ${f1(x1)} ${f1(y1)}`; }
      return `<path d="${d}Z" fill="${ORANGE}" fill-opacity="${op}" stroke="${ORANGE}" stroke-width="${w}" stroke-linejoin="round"/>`; };
    s += ring(214, 45, 122, .16, 6) + ring(214, 18, 52, .55, 3) + `<circle cx="${C}" cy="${C}" r="211" fill="${BG}"/>` + star(196, .3);
    s += `<line x1="${C - 62}" y1="${C + 112}" x2="${C + 8}" y2="${C - 14}" stroke="#c89a5e" stroke-width="13" stroke-linecap="round"/>`;
    return s + `<path d="M${C + 14} ${C + 14}C${C - 48} ${C - 8} ${C - 30} ${C - 66} ${C + 2} ${C - 94}C${C + 6} ${C - 120} ${C + 2} ${C - 134} ${C - 6} ${C - 150}C${C + 58} ${C - 122} ${C + 82} ${C - 12} ${C + 14} ${C + 14}Z" fill="${ORANGE}"/><path d="M${C + 14} ${C + 2}C${C - 14} ${C - 12} ${C - 4} ${C - 44} ${C + 14} ${C - 66}C${C + 42} ${C - 40} ${C + 40} ${C - 8} ${C + 14} ${C + 2}Z" fill="#f0c890"/>`;
  },
  room(seed) { // a plan of a room, a source and a reflection path
    let s = star(205, .18); const x0 = 280, y0 = 340, w = 464, h = 344;
    s += `<rect x="${x0}" y="${y0}" width="${w}" height="${h}" fill="none" stroke="${ORANGE}" stroke-width="9"/>`;
    s += `<polyline points="360,600 470,${y0} 640,${y0 + h} 700,420 560,${y0 + h}" fill="none" stroke="${ORANGE}" stroke-width="5" stroke-opacity=".75" stroke-dasharray="14 10"/>`;
    return s + `<circle cx="360" cy="600" r="16" fill="${ORANGE}"/><path d="M700 420l-18 30h36z" fill="none" stroke="${ORANGE}" stroke-width="6"/>`;
  },
  pan(seed) { // a source orbiting the listener, with its trail
    let s = star(205, .2);
    s += `<circle cx="${C}" cy="${C}" r="268" fill="none" stroke="${ORANGE}" stroke-width="3" stroke-opacity=".35" stroke-dasharray="4 14"/>`;
    s += `<path d="M${f1(P(268, -2.3)[0])} ${f1(P(268, -2.3)[1])}A268 268 0 0 1 ${f1(P(268, -.55)[0])} ${f1(P(268, -.55)[1])}" fill="none" stroke="${ORANGE}" stroke-width="11" stroke-linecap="round"/>`;
    const [x, y] = P(268, -.55);
    for (let i = 3; i > 0; i--) s += `<circle cx="${f1(x)}" cy="${f1(y)}" r="${14 + i * 14}" fill="${ORANGE}" fill-opacity="${.08 * (4 - i)}"/>`;
    return s + `<circle cx="${f1(x)}" cy="${f1(y)}" r="18" fill="${ORANGE}"/><circle cx="${C}" cy="${C}" r="10" fill="none" stroke="${ORANGE}" stroke-width="5"/>`;
  },
  fold(seed) { // eight channels folding down into two
    let s = star(205, .2);
    for (let i = 0; i < 8; i++) { const a = -Math.PI / 2 + i * Math.PI / 4, [x, y] = P(300, a), tx = i < 4 ? C - 60 : C + 60, ty = C;
      s += `<line x1="${f1(x)}" y1="${f1(y)}" x2="${tx}" y2="${ty}" stroke="${ORANGE}" stroke-width="5" stroke-opacity=".7"/><circle cx="${f1(x)}" cy="${f1(y)}" r="14" fill="${BG}" stroke="${ORANGE}" stroke-width="5"/>`; }
    return s + `<circle cx="${C - 60}" cy="${C}" r="22" fill="${ORANGE}"/><circle cx="${C + 60}" cy="${C}" r="22" fill="${ORANGE}"/>`;
  },
  beast(seed) { // pairs of eyes in the dark
    const r = rng(seed); let s = star(205, .22) + waveRing(seed, 270, 14, 5);
    for (let i = 0; i < 7; i++) { const a = -Math.PI / 2 + i * 6.2832 / 7 + (r() - .5) * .2, rr = 255 + r() * 40, [x, y] = P(rr, a), sz = 10 + r() * 12, rot = a * 180 / Math.PI + 90;
      s += `<g transform="translate(${f1(x)} ${f1(y)}) rotate(${rot.toFixed(1)})"><ellipse cx="${-sz * 1.2}" cy="0" rx="${sz}" ry="${sz * .55}" fill="${ORANGE}"/><ellipse cx="${sz * 1.2}" cy="0" rx="${sz}" ry="${sz * .55}" fill="${ORANGE}"/></g>`; }
    return s;
  },
  siege(seed) { // ranks marching in a wedge behind a shield
    let s = star(205, .18);
    for (let row = 0; row < 7; row++) for (let k = -row; k <= row; k += 2) s += `<circle cx="${C + k * 30}" cy="${400 + row * 38}" r="9" fill="${ORANGE}" fill-opacity="${(1 - row * .09).toFixed(2)}"/>`;
    return s + `<path d="M${C - 90} 300 Q${C} 250 ${C + 90} 300 L${C + 90} 360 Q${C} 410 ${C - 90} 360Z" fill="none" stroke="${ORANGE}" stroke-width="9" stroke-linejoin="round"/><line x1="${C}" y1="262" x2="${C}" y2="${C + 50}" stroke="${ORANGE}" stroke-width="6"/>`;
  }
};
function coverSvg(spec) {
  const m = motifs[spec.motif] || motifs.wave, seed = spec.seed || 7;
  return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024" width="1024" height="1024"><rect width="1024" height="1024" fill="${BG}"/>${frame(seed + 11)}${m(seed)}</svg>`;
}

// ------------------------------------------------------------------ manual / readme html
const css = fs.readFileSync(path.join(here, 'template.css'), 'utf8').replace(/\{\{font:([^}]+)\}\}/g, (_, f) => fontUrl(f));
function statsHtml(st) { return `<div class="stats">${st.map(([a, b]) => `<div><b>${inline(a)}</b><span>${inline(b)}</span></div>`).join('')}</div>`; }
function pageHtml(title, body, foot) { return `<!doctype html><meta charset="utf-8"><title>${esc(title)}</title><style>${css}:root{--foot:"${foot} · "}</style><div class="frame"></div><div class="corner tl">✦</div><div class="corner tr">✦</div><div class="corner bl">✦</div><div class="corner br">✦</div><main>${body}</main>`; }
function head(p, kind) {
  return `<header><div class="eyebrow"><i></i>Audio Summoner<i></i></div><h1>${esc(p.display || p.name)}</h1><h2>${kind}</h2><p class="tag">${inline(p.tagline)}</p></header>${statsHtml(p.stats || [])}`;
}
function sectionHtml(sec, n) {
  let h = `<section>${sec.title ? `<h3><span>${ROMAN[n]}</span> ${inline(sec.title)}</h3>` : ''}`;
  (sec.paras || []).forEach(t => { h += `<p>${inline(t)}</p>`; });
  if (sec.steps) h += `<ol>${sec.steps.map(t => `<li>${inline(t)}</li>`).join('')}</ol>`;
  if (sec.bullets) h += `<ul>${sec.bullets.map(t => `<li>${inline(t)}</li>`).join('')}</ul>`;
  if (sec.flow) h += `<div class="flow">${sec.flow.map(t => `<span>${inline(t)}</span>`).join('<em>→</em>')}</div>`;
  if (sec.table) h += `<table><thead><tr>${sec.table.cols.map(c => `<th>${inline(c)}</th>`).join('')}</tr></thead><tbody>${sec.table.rows.map(r => `<tr>${r.map((c, i) => `<td${i === 0 ? ' class="k"' : ''}>${inline(c)}</td>`).join('')}</tr>`).join('')}</tbody></table>`;
  if (sec.note) h += `<p class="note">${inline(sec.note)}</p>`;
  (sec.figures || []).forEach(f => { h += `<figure class="part"><img src="data:image/png;base64,${fs.readFileSync(path.join(here, 'screens', f.src)).toString('base64')}"><figcaption>${inline(f.caption)}</figcaption></figure>`; });
  return h + '</section>';
}
function manualHtml(p, coverB64, shotB64) {
  const fig = shotB64 ? `<figure><img src="data:image/png;base64,${shotB64}"><figcaption>${inline(p.caption || p.name)}</figcaption></figure>`
                      : `<figure class="coverfig"><img src="data:image/png;base64,${coverB64}"><figcaption>${inline(p.caption || p.name)}</figcaption></figure>`;
  return pageHtml(p.name + ' manual', head(p, 'User Manual') + fig + numbered(p.sections), (p.display || p.name) + ' · User Manual · audiosummoner.com');
}
function numbered(list) { let n = 0; return list.map(s => sectionHtml(s, s.title ? ++n : n)).join(''); }
function readmeSections(p) {
  const r = p.readme || {}; const out = [];
  out.push({ title: 'What it is', paras: [r.intro || p.tagline] });
  out.push({ title: 'Install', steps: r.install || [`Copy ${p.name}.vst3 into C:\\Program Files\\Common Files\\VST3.`, 'Rescan plugins in your DAW.', `Add ${p.name} to a track.`] });
  if (r.quickstart) out.push({ title: 'First minute', steps: r.quickstart });
  if (r.notes) out.push({ title: 'Good to know', bullets: r.notes });
  out.push({ title: 'More', paras: [`The full manual is in ${p.file || p.name}_Manual.pdf. Questions and updates: audiosummoner.com.`] });
  return out;
}
function readmeHtml(p) { return pageHtml(p.name + ' readme', head(p, 'ReadMe') + numbered(readmeSections(p)), (p.display || p.name) + ' · ReadMe · audiosummoner.com'); }
function readmeMd(p) {
  const sec = readmeSections(p); let m = `# ${p.name}\n\n*${p.tagline}*\n\n`;
  if (p.stats) m += p.stats.map(([a, b]) => `**${a}** ${b}`).join(' · ') + '\n\n';
  sec.forEach((s, i) => {
    m += `## ${s.title}\n\n`;
    (s.paras || []).forEach(t => { m += t + '\n\n'; });
    (s.steps || []).forEach((t, k) => { m += `${k + 1}. ${t}\n`; });
    (s.bullets || []).forEach(t => { m += `- ${t}\n`; });
    m += '\n';
  });
  return m + `Audio Summoner · audiosummoner.com\n`;
}

// pages are loaded from a file so the local fonts are allowed
const tmpHtml = path.join(here, '.tmp-' + process.pid + '.html');
async function show(page, html) { fs.writeFileSync(tmpHtml, html); await page.goto('file://' + tmpHtml, { waitUntil: 'load' }); }
// ------------------------------------------------------------------ run
const only = process.argv[2];
const names = fs.readdirSync(path.join(here, 'plugins')).filter(f => f.endsWith('.json')).map(f => f.slice(0, -5)).filter(n => !only || n === only);
const browser = await chromium.launch();
const ctx = await browser.newContext({ viewport: { width: 1024, height: 1024 } });
for (const name of names) {
  const p = JSON.parse(fs.readFileSync(path.join(here, 'plugins', name + '.json'), 'utf8'));
  p.file = name;   // the file name: a shown name may have a space (Chantry 2)
  const dir = path.join(here, 'out', name); fs.mkdirSync(dir, { recursive: true });
  const page = await ctx.newPage();
  await page.setContent(`<body style="margin:0;background:${BG}">${coverSvg(p.cover || { motif: 'wave' })}</body>`);
  const shot = path.join(here, 'screens', name + '.png');
  const shotB64 = fs.existsSync(shot) ? fs.readFileSync(shot).toString('base64') : null;
  // the emblem (ring and motif) is always made; it is the cover when there is no screenshot yet
  const emblemPath = path.join(dir, `${name}_Emblem.png`);
  await page.screenshot({ path: emblemPath, clip: { x: 0, y: 0, width: 1024, height: 1024 } });
  const coverB64 = fs.readFileSync(emblemPath).toString('base64');
  const coverPath = path.join(dir, `${name}_Cover.png`);
  if (shotB64) {
    // the cover shows the plugin: its window on the dark ground with the faint rings, 1600 x 1000
    const big = await ctx.newPage(); await big.setViewportSize({ width: 1600, height: 1000 });
    await big.setContent(`<body style="margin:0;width:1600px;height:1000px;overflow:hidden;background:radial-gradient(ellipse at 50% 35%,#2a1710 0%,#150e0d 45%,#0e0909 100%)">
      <svg style="position:absolute;inset:0" width="1600" height="1000" viewBox="0 0 1600 1000"><g fill="none" stroke="#8a3a22" stroke-opacity=".38" stroke-width="1.5"><circle cx="800" cy="520" r="640"/><circle cx="800" cy="520" r="470"/></g></svg>
      <img src="data:image/png;base64,${shotB64}" style="position:absolute;left:50%;top:50%;transform:translate(-50%,-50%);max-width:1340px;max-height:800px;box-shadow:0 30px 90px rgba(0,0,0,.75)"></body>`);
    await big.screenshot({ path: coverPath, clip: { x: 0, y: 0, width: 1600, height: 1000 } });
    await big.close();
  } else fs.copyFileSync(emblemPath, coverPath);
  const pdfOpts = { preferCSSPageSize: true, printBackground: true, displayHeaderFooter: false,
    headerTemplate: '<span></span>',
    footerTemplate: `<div style="width:100%;text-align:center;font-family:Georgia,serif;font-style:italic;font-size:8.5px;color:#9a8a78"><span>${esc(p.name)} · User Manual · audiosummoner.com · </span><span class="pageNumber"></span></div>` };
  await show(page, manualHtml(p, coverB64, shotB64));
  await page.evaluate(() => document.fonts.ready);
  await page.pdf({ ...pdfOpts, path: path.join(dir, `${name}_Manual.pdf`) });
  fs.writeFileSync(path.join(dir, 'README.md'), readmeMd(p));
  await page.close();
  console.log('built', name);
}
await browser.close();
try { fs.unlinkSync(tmpHtml); } catch (e) {}
