// The Impact panel, a mock-up (nothing in the plugin draws this). node impact.mjs writes impact-dark.png and impact-light.png.
import { createRequire } from 'module'; const { chromium } = createRequire(import.meta.url)('playwright');
import fs from 'fs'; import path from 'path'; import { fileURLToPath } from 'url';
const here = path.dirname(fileURLToPath(import.meta.url)), root = path.join(here, '../../..');
const font = (f) => `url(data:font/ttf;base64,${fs.readFileSync(path.join(root, 'Common/Fonts', f)).toString('base64')})`;
const toy = (f) => `data:image/png;base64,${fs.readFileSync(path.join(here, 'toys', f + '.png')).toString('base64')}`;
const css = `
@font-face{font-family:Fell;src:${font('IMFellEnglishSC.ttf')}}
@font-face{font-family:Plex;src:${font('IBMPlexSansCondensed-Regular.ttf')}}
@font-face{font-family:Plex;font-weight:600;src:${font('IBMPlexSansCondensed-SemiBold.ttf')}}
@font-face{font-family:Num;src:${font('IBMPlexMono-Medium.ttf')}}
:root{--bg:#120d0f;--panel:#1f171a;--line:#3a2a26;--text:#e8dfcd;--muted:#a8977c;--accent:#d9622e;--screen:#0b0809;--on:#171113}
.light{--bg:#f2ebda;--panel:#f8f2e3;--line:#d6c8a6;--text:#2b2018;--muted:#66553f;--accent:#d85a22;--screen:#2a2f36;--on:#fff}
*{box-sizing:border-box;margin:0;padding:0}
body{width:1280px;height:820px;background:var(--bg);color:var(--text);font-family:Plex;position:relative;overflow:hidden}
div{position:absolute}
.f{font-family:Fell;letter-spacing:.06em}
.box{background:var(--panel);border:1px solid var(--line);border-radius:14px}
.btn{border:1px solid var(--line);border-radius:6px;font-family:Fell;letter-spacing:.08em;display:flex;align-items:center;justify-content:center;font-size:15px}
.btn.on{background:var(--accent);border-color:var(--accent);color:var(--on)}
.k{text-align:center}
.k svg{display:block;margin:0 auto}
.k b{display:block;font-family:Fell;font-weight:400;letter-spacing:.14em;margin-top:2px}
.dim{color:var(--muted)}
`;
function knob(x, y, r, v, name, col, val, big) {
  const a0 = 135, a1 = a0 + 270 * v, c = r + 8, pt = (a, rr) => [c + rr * Math.cos(a * Math.PI / 180), c + rr * Math.sin(a * Math.PI / 180)];
  const arc = (from, to) => { const [x0, y0] = pt(from, r), [x1, y1] = pt(to, r); return `M${x0} ${y0}A${r} ${r} 0 ${to - from > 180 ? 1 : 0} 1 ${x1} ${y1}`; };
  const [dx, dy] = pt(a1, r);
  return `<div class="k" style="left:${x - 60}px;top:${y - c}px;width:120px"><svg width="${2 * c}" height="${2 * c}">
  <circle cx="${c}" cy="${c}" r="${r - 5}" fill="${col}" fill-opacity=".10"/><path d="${arc(a0, a0 + 270)}" fill="none" stroke="var(--line)" stroke-width="${big ? 5 : 3}"/>
  <path d="${arc(a0, a1)}" fill="none" stroke="${col}" stroke-width="${big ? 5 : 3}"/><circle cx="${dx}" cy="${dy}" r="${big ? 5 : 3.5}" fill="var(--text)"/>
  <text x="${c}" y="${c + 4}" text-anchor="middle" fill="var(--text)" font-family="Num" font-size="${big ? 15 : 11}">${val}</text></svg><b style="font-size:${big ? 15 : 12}px">${name}</b></div>`;
}
const parts = [
  ['Crack', 'The first instant', '#d9b94c', 'iron', 'Iron · stone plate', [['Edge', .72, '72'], ['Level', .6, '−4 dB']]],
  ['Body', 'What was struck', '#62a0e0', 'legion-low', 'Scrap metal', [['Ring', .45, '1.8 s'], ['Level', .68, '−3 dB']]],
  ['Boom', 'The weight under it', '#f08fb0', 'idol', 'Sliding sub · 31 Hz', [['Depth', .82, '31 Hz'], ['Level', .75, '0 dB']]],
  ['Debris', 'What falls after', '#62bd7c', 'legion-debris', 'Shakers · gravel', [['Amount', .4, '40'], ['Level', .35, '−14 dB']]],
];
let h = `<div class="f" style="left:24px;top:8px;font-size:12px" >Audio Summoner . Rite</div><div class="f" style="left:22px;top:19px;font-size:36px">CABAL</div>`;
['Impact', 'Whoosh', 'Creature', 'Machine', 'Magic', 'World'].forEach((n, i) => h += `<div class="f" style="left:${232 + i * 112}px;top:18px;width:108px;height:36px;font-size:22px;text-align:center;color:${i ? 'var(--muted)' : 'var(--accent)'};${i ? '' : 'border-bottom:3px solid var(--accent)'}">${n}</div>`);
h += `<div class="btn" style="left:1022px;top:16px;width:178px;height:36px">Open the Workshop</div><div class="btn" style="left:1212px;top:16px;width:46px;height:36px;font-family:Plex;font-size:20px">⚙</div>`;
// the preset row
h += `<div class="btn" style="left:20px;top:70px;width:36px;height:34px">‹</div><div class="btn" style="left:62px;top:70px;width:250px;height:34px;font-size:19px">Stone Slam</div><div class="btn" style="left:318px;top:70px;width:36px;height:34px">›</div><div class="btn" style="left:362px;top:70px;width:80px;height:34px">Save</div><div class="btn" style="left:448px;top:70px;width:110px;height:34px">Surprise me</div>`;
// the hit: one picture of the sound, parts in their colours
h += `<div style="left:20px;top:114px;width:1240px;height:232px;background:var(--screen);border-radius:14px"><svg width="1240" height="232">`;
const env = (col, amp, dec, att, seed, op) => { let t = '', b = ''; let s = seed; for (let i = 0; i <= 600; i++) { s = (s * 16807) % 2147483647; const x = 40 + i * 1.95, a = amp * Math.min(1, i / att) * Math.exp(-i / dec) * (.55 + .45 * s / 2147483647); t += `${x},${116 - a} `; b = `${x},${116 + a} ` + b; } return `<polygon points="${t}${b}" fill="${col}" fill-opacity="${op}"/>`; };
h += env('#f08fb0', 98, 260, 6, 7, .45) + env('#62a0e0', 78, 120, 2, 11, .6) + env('#62bd7c', 34, 300, 60, 23, .55) + env('#d9b94c', 100, 14, 1, 5, .95);
h += `<line x1="40" y1="14" x2="40" y2="218" stroke="#d9622e" stroke-width="2"/><text x="48" y="24" fill="#d9622e" font-family="Plex" font-size="12">HIT</text>`;
[['0.5 s', 290], ['1 s', 540], ['1.5 s', 790], ['2 s', 1040]].forEach(([t, x]) => h += `<line x1="${x}" y1="14" x2="${x}" y2="218" stroke="#e9eaed" stroke-opacity=".08"/><text x="${x + 5}" y="220" fill="#b9bcc2" font-family="Plex" font-size="11">${t}</text>`);
h += `<circle cx="1010" cy="116" r="6" fill="#e9eaed"/><text x="1022" y="104" fill="#e9eaed" font-family="Plex" font-size="12">drag to set the tail</text></svg></div>`;
// the four parts
parts.forEach(([n, what, col, img, src, ks], i) => {
  const x = 20 + i * 312;
  h += `<div class="box" style="left:${x}px;top:358px;width:304px;height:250px;border-top:3px solid ${col}"></div>
  <div class="f" style="left:${x + 16}px;top:370px;font-size:24px">${n}</div><div class="dim" style="left:${x + 16}px;top:400px;font-size:13px">${what}</div>
  <div class="btn" style="left:${x + 230}px;top:372px;width:26px;height:26px;font-size:13px">M</div><div class="btn" style="left:${x + 262}px;top:372px;width:26px;height:26px;font-size:13px">S</div>
  <div style="left:${x + 14}px;top:422px;width:276px;height:80px;background:var(--screen);border-radius:10px;display:flex;align-items:center;justify-content:center"><img src="${toy(img)}" style="height:72px"></div>
  <div class="btn" style="left:${x + 14}px;top:508px;width:24px;height:26px">‹</div><div class="btn" style="left:${x + 42}px;top:508px;width:220px;height:26px;font-family:Plex;letter-spacing:0;font-size:14px">${src}</div><div class="btn" style="left:${x + 266}px;top:508px;width:24px;height:26px">›</div>`;
  ks.forEach(([kn, v, val], j) => h += knob(x + 92 + j * 120, 558, 17, v, kn, col, val === '−4 dB' || val.length > 3 ? '' : val));
});
// six big controls
h += `<div class="box" style="left:20px;top:620px;width:1240px;height:136px"></div>`;
[['Size', .7, '#d9622e'], ['Hardness', .55, '#d9b94c'], ['Weight', .85, '#f08fb0'], ['Brutality', .4, '#d9622e'], ['Scatter', .3, '#62bd7c'], ['Tail', .6, '#62a0e0']].forEach(([n, v, c], i) => h += knob(128 + i * 205, 678, 36, v, n, c, Math.round(v * 100), true));
// foot
h += `<div class="btn on" style="left:20px;top:766px;width:150px;height:40px;font-size:19px">▶ &nbsp;Play</div><div class="btn" style="left:180px;top:766px;width:110px;height:40px">8 Takes</div>
<div class="dim f" style="left:322px;top:777px;font-size:15px">Distance</div><div style="left:400px;top:785px;width:240px;height:4px;background:var(--line);border-radius:2px"></div><div style="left:400px;top:785px;width:50px;height:4px;background:var(--accent)"></div><div style="left:443px;top:779px;width:16px;height:16px;border-radius:8px;background:var(--text)"></div>
<div style="left:654px;top:778px;font-family:Num;font-size:13px">2 m</div><div style="left:850px;top:778px;font-family:Num;font-size:13px" class="dim">−7 LUFS · peak −1 dB</div>
<div class="btn" style="left:1020px;top:766px;width:110px;height:40px">Drag WAV</div><div class="btn" style="left:1140px;top:766px;width:120px;height:40px">Export</div>`;
const browser = await chromium.launch(), page = await browser.newPage({ viewport: { width: 1280, height: 820 }, deviceScaleFactor: 2 });
for (const theme of ['dark', 'light']) {
  await page.setContent(`<html><head><style>${css}</style></head><body class="${theme}">${h}</body></html>`);
  await page.evaluate(() => document.fonts.ready); await page.screenshot({ path: path.join(here, `impact-${theme}.png`) });
}
await browser.close();
