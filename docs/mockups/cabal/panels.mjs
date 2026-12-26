// The six instrument panels, mock-ups (nothing in the plugin draws these). node panels.mjs writes <instrument>-dark.png and -light.png.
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
const Y = '#d9b94c', B = '#62a0e0', P = '#f08fb0', G = '#62bd7c', O = '#d9622e';
const cols = [Y, B, P, G], names = ['Impact', 'Whoosh', 'Creature', 'Machine', 'Magic', 'World'];
// ---- the picture of the sound: each instrument draws its own, in the colours of its four parts
let seed = 1; const R = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
const shape = (col, op, fn, rough = .45) => { let t = '', b = ''; for (let i = 0; i <= 600; i++) { const x = 40 + i * 1.95, a = Math.max(.6, fn(i / 600) * (1 - rough + rough * R())); t += `${x},${116 - a} `; b = `${x},${116 + a} ` + b; } return `<polygon points="${t}${b}" fill="${col}" fill-opacity="${op}"/>`; };
const mark = (x, t, col = O) => `<line x1="${x}" y1="14" x2="${x}" y2="218" stroke="${col}" stroke-width="2"/><text x="${x + 8}" y="24" fill="${col}" font-family="Plex" font-size="12">${t}</text>`;
const handle = (x, y, t) => `<circle cx="${x}" cy="${y}" r="6" fill="#e9eaed"/><text x="${x + 12}" y="${y - 12}" fill="#e9eaed" font-family="Plex" font-size="12">${t}</text>`;
const ticks = (l) => l.map(([t, x]) => `<line x1="${x}" y1="14" x2="${x}" y2="218" stroke="#e9eaed" stroke-opacity=".08"/><text x="${x + 5}" y="220" fill="#b9bcc2" font-family="Plex" font-size="11">${t}</text>`).join('');
const secs = (n, unit = 1) => ticks(Array.from({ length: n }, (_, i) => [`${(i + 1) * unit} s`, 40 + (i + 1) * 1170 / (n + .5)]));
const bump = (t, at, l, r) => Math.exp(-Math.pow((t - at) / (t < at ? l : r), 2));
const screens = {
  Impact: () => shape(P, .45, t => 98 * Math.exp(-t * 2.3)) + shape(B, .6, t => 78 * Math.exp(-t * 5)) + shape(G, .55, t => 34 * Math.min(1, t * 10) * Math.exp(-t * 2)) + shape(Y, .95, t => 100 * Math.exp(-t * 43))
    + mark(40, 'HIT') + ticks([['0.5 s', 290], ['1 s', 540], ['1.5 s', 790], ['2 s', 1040]]) + handle(1010, 116, 'drag to set the tail'),
  Whoosh: () => shape(B, .5, t => 92 * bump(t, .55, .2, .16)) + shape(Y, .7, t => 66 * bump(t, .55, .11, .09)) + shape(P, .6, t => 40 * bump(t, .5, .25, .22), .1) + shape(G, .55, t => t < .55 ? 1 : 46 * Math.exp(-(t - .55) * 7))
    + secs(2, .5) + mark(40 + .55 * 1170, 'PASS') + handle(40 + .55 * 1170, 190, 'drag to move the pass')
    + `<path d="M70 52C420 40 560 96 684 98C800 96 900 44 1180 50" fill="none" stroke="#e9eaed" stroke-opacity=".7" stroke-dasharray="3 5" stroke-width="1.5"/><text x="70" y="44" fill="#b9bcc2" font-family="Plex" font-size="12">left</text><text x="1155" y="42" fill="#b9bcc2" font-family="Plex" font-size="12">right</text>`,
  Creature: () => { const say = (t, at, w) => t < at || t > at + w ? 0 : Math.pow(Math.sin(Math.PI * (t - at) / w), .5);
    const all = t => say(t, .02, .14) + say(t, .2, .09) + 1.25 * say(t, .36, .5);
    return shape(P, .5, t => 74 * all(t)) + shape(Y, .65, t => 46 * all(t), .25) + shape(B, .4, t => 88 * say(t, .36, .5), .6) + shape(G, .7, t => 20 * (say(t, .17, .05) + say(t, .3, .07) + say(t, .87, .11)))
      + secs(3) + `<path d="M64 120C110 84 140 96 200 112M280 104C300 90 330 96 372 118M462 130C560 30 660 46 760 70C860 96 920 80 1045 150" fill="none" stroke="#e9eaed" stroke-width="2"/>`
      + handle(660, 46, 'drag to bend the call') + `<text x="64" y="24" fill="#b9bcc2" font-family="Plex" font-size="12">grunt</text><text x="280" y="24" fill="#b9bcc2" font-family="Plex" font-size="12">huff</text><text x="462" y="24" fill="#b9bcc2" font-family="Plex" font-size="12">roar</text>`; },
  Machine: () => { const run = t => t < .2 ? t / .2 : t > .8 ? Math.max(0, (1 - t) / .2) : 1;
    return shape(B, .5, t => 48 * run(t), .15) + shape(P, .5, t => 66 * run(t) * bump((t * 9) % 1, .1, .1, .35), .4) + shape(Y, .9, t => t > .02 && t < .97 && (t * (t < .2 ? 24 : 36)) % 1 < .12 ? 80 * run(t) + 8 : 0) + shape(G, .55, t => 30 * run(t) * (R() > .8 ? 1.7 : .4))
      + mark(40, 'START') + mark(40 + .2 * 1170, 'RUN · loops') + mark(40 + .8 * 1170, 'STOP') + `<rect x="${40 + .2 * 1170}" y="14" width="${.6 * 1170}" height="204" fill="#e9eaed" fill-opacity=".05"/>` + handle(40 + .8 * 1170, 190, 'drag to set the loop'); },
  Magic: () => { const c = .42; let s = shape(B, .55, t => t < c ? 70 * Math.pow(t / c, 2.2) : 30 * Math.exp(-(t - c) * 6)) + shape(Y, .9, t => t < c ? .6 : 104 * Math.exp(-(t - c) * 22)) + shape(P, .5, t => t < c ? 24 * t / c : 80 * Math.exp(-(t - c) * 3.4), .2) + shape(G, .5, t => t < c ? .6 : 44 * Math.min(1, (t - c) * 14) * Math.exp(-(t - c) * 1.9), .8);
    for (let i = 0; i < 70; i++) { const t = R(); const x = 40 + 1170 * (c + t * .57), y = 116 + (R() - .5) * 170 * (1 - t * .6); s += `<circle cx="${x}" cy="${y}" r="${1 + 2 * R()}" fill="#e9eaed" fill-opacity="${.8 * (1 - t)}"/>`; }
    return s + secs(3) + mark(40 + c * 1170, 'RELEASE') + `<text x="48" y="24" fill="#b9bcc2" font-family="Plex" font-size="12">charge</text>` + handle(40 + c * 1170, 190, 'drag to set the charge'); },
  World: () => { let s = shape(B, .55, t => 34 + 6 * Math.sin(t * 17), .3) + shape(P, .4, t => 38 + 36 * bump(t, .3, .1, .14) + 44 * bump(t, .74, .12, .1), .2);
    [[.08, 46, Y], [.17, 30, Y], [.41, 70, G], [.47, 34, Y], [.58, 52, G], [.66, 26, Y], [.83, 62, G], [.92, 38, Y]].forEach(([t, a, c]) => { const x = 40 + 1170 * t; s += shape(c, .9, u => Math.abs(u - t) < .012 ? a * (1 - Math.abs(u - t) / .012) + 8 : 0); });
    return s + ticks([['10 s', 275], ['20 s', 510], ['30 s', 745], ['40 s', 980]]) + mark(40, 'LOOP') + mark(1210, '') + handle(1210, 116, '') + `<text x="1060" y="104" fill="#e9eaed" font-family="Plex" font-size="12">drag to set the loop</text>`; },
};
// ---- the six instruments: preset, four parts (name, job, toy, source, two knobs), six big controls, foot
const two = (a, va, b, vb, shown = '') => [[a, va, shown], [b, vb, '']];
const inst = {
  Impact: { preset: 'Stone Slam', dist: '2 m', parts: [
    ['Crack', 'The first instant', 'iron', 'Testudo · roof clap', two('Edge', .72, 'Level', .6, '72')],
    ['Body', 'What was struck', 'legion-low', 'Springald · saw pit', two('Ring', .45, 'Level', .68)],
    ['Boom', 'The weight under it', 'idol', 'Deadfall · let it fall', two('Depth', .82, 'Level', .75)],
    ['Debris', 'What falls after', 'legion-debris', 'Palisade · stones', two('Amount', .4, 'Level', .35, '40')]],
    big: [['Size', .7], ['Hardness', .55], ['Weight', .85], ['Brutality', .4], ['Scatter', .3], ['Tail', .6]] },
  Whoosh: { preset: 'Blade Past the Ear', dist: '1 m', parts: [
    ['Air', 'The rush of it', 'fx-reverb', 'Noise · wind', two('Colour', .65, 'Level', .72, '65')],
    ['Object', 'What is moving', 'iron', 'Iron · thin blade', two('Ring', .3, 'Level', .5)],
    ['Tone', 'What it hums', 'strings', 'Strings · bowed wire', two('Pitch', .55, 'Level', .3)],
    ['Wake', 'What it leaves', 'fx-delay', 'Dust · grains', two('Amount', .45, 'Level', .4, '45')]],
    big: [['Speed', .8], ['Size', .35], ['Closeness', .75], ['Doppler', .6], ['Turbulence', .4], ['Tail', .3]] },
  Creature: { preset: 'Cellar Hound', dist: '4 m', parts: [
    ['Voice', 'What it cries with', 'fx-chorus', 'Choir · low', two('Pitch', .3, 'Level', .7, '30')],
    ['Throat', 'The shape of its mouth', 'fx-eq', 'Witness · vowels', two('Open', .6, 'Level', .65)],
    ['Chest', 'How big it is', 'idol', 'Gurdy · bellows', two('Depth', .7, 'Level', .55)],
    ['Breath', 'Between the cries', 'fx-reverb', 'Breath · wet', two('Wet', .5, 'Level', .35, '50')]],
    big: [['Size', .75], ['Anger', .65], ['Pitch', .35], ['Mouth', .55], ['Wetness', .4], ['Length', .5]] },
  Machine: { preset: 'Rusted Winch', dist: '3 m', parts: [
    ['Motor', 'What drives it', 'legion-low', 'Legion · engine', two('Revs', .45, 'Level', .6, '45')],
    ['Teeth', 'The regular clicks', 'legion-crack', 'Forged · ratchet', two('Sharp', .7, 'Level', .65)],
    ['Strain', 'Metal under load', 'strings-big', 'Gurdy · wheel', two('Groan', .55, 'Level', .5)],
    ['Rattle', 'What has come loose', 'legion-debris', 'Geiger · loose parts', two('Amount', .35, 'Level', .3, '35')]],
    big: [['Speed', .45], ['Size', .65], ['Load', .7], ['Wear', .6], ['Looseness', .35], ['Rhythm', .5]] },
  Magic: { preset: 'Frost Ward', dist: '2 m', parts: [
    ['Charge', 'The gathering', 'fx-grain', 'Codex · rising', two('Rise', .7, 'Level', .55, '70')],
    ['Release', 'The moment it goes', 'fx-transient', 'Relic · glass', two('Snap', .65, 'Level', .7)],
    ['Aura', 'What hangs in the air', 'fx-chorus', 'Choir · high', two('Air', .5, 'Level', .5)],
    ['Sparkle', 'What it scatters', 'fx-delay', 'Dust · crystals', two('Amount', .6, 'Level', .4, '60')]],
    big: [['Power', .6], ['Purity', .7], ['Charge', .5], ['Sparkle', .65], ['Darkness', .25], ['Tail', .75]] },
  World: { preset: 'Flooded Crypt', dist: '12 m', foot: '−23 LUFS · seamless loop', parts: [
    ['Bed', 'What never stops', 'fx-reverb', 'Noise · deep room', two('Colour', .3, 'Level', .5, '30')],
    ['Weather', 'What comes and goes', 'fx-tapestop', 'Breath · draught', two('Gusts', .55, 'Level', .45)],
    ['Near', 'Small things close by', 'fx-drive', 'Geiger · drips', two('Often', .4, 'Level', .5, '40')],
    ['Far', 'Big things far off', 'iron', 'Deadfall · distant', two('Often', .2, 'Level', .35)]],
    big: [['Space', .8], ['Density', .4], ['Weather', .5], ['Life', .35], ['Unease', .6], ['Length', .5]] },
};
function panel(me) {
  const I = inst[me]; seed = 7;
  let h = `<div class="f" style="left:24px;top:8px;font-size:12px" >Audio Summoner . Rite</div><div class="f" style="left:22px;top:19px;font-size:36px">CABAL</div>`;
  names.forEach((n, i) => h += `<div class="f" style="left:${232 + i * 112}px;top:18px;width:108px;height:36px;font-size:22px;text-align:center;color:${n === me ? 'var(--accent)' : 'var(--muted)'};${n === me ? 'border-bottom:3px solid var(--accent)' : ''}">${n}</div>`);
  h += `<div class="btn" style="left:1022px;top:16px;width:178px;height:36px">Open the Workshop</div><div class="btn" style="left:1212px;top:16px;width:46px;height:36px;font-family:Plex;font-size:20px">⚙</div>`;
  h += `<div class="btn" style="left:20px;top:70px;width:36px;height:34px">‹</div><div class="btn" style="left:62px;top:70px;width:250px;height:34px;font-size:19px">${I.preset}</div><div class="btn" style="left:318px;top:70px;width:36px;height:34px">›</div><div class="btn" style="left:362px;top:70px;width:80px;height:34px">Save</div><div class="btn" style="left:448px;top:70px;width:110px;height:34px">Surprise me</div>`;
  h += `<div style="left:20px;top:114px;width:1240px;height:232px;background:var(--screen);border-radius:14px"><svg width="1240" height="232">${screens[me]()}</svg></div>`;
  I.parts.forEach(([n, what, img, src, ks], i) => {
    const x = 20 + i * 312, col = cols[i];
    h += `<div class="box" style="left:${x}px;top:358px;width:304px;height:250px;border-top:3px solid ${col}"></div>
    <div class="f" style="left:${x + 16}px;top:370px;font-size:24px">${n}</div><div class="dim" style="left:${x + 16}px;top:400px;font-size:13px">${what}</div>
    <div class="btn" style="left:${x + 230}px;top:372px;width:26px;height:26px;font-size:13px">M</div><div class="btn" style="left:${x + 262}px;top:372px;width:26px;height:26px;font-size:13px">S</div>
    <div style="left:${x + 14}px;top:422px;width:276px;height:80px;background:var(--screen);border-radius:10px;display:flex;align-items:center;justify-content:center"><img src="${toy(img)}" style="height:72px"></div>
    <div class="btn" style="left:${x + 14}px;top:508px;width:24px;height:26px">‹</div><div class="btn" style="left:${x + 42}px;top:508px;width:220px;height:26px;font-family:Plex;letter-spacing:0;font-size:14px">${src}</div><div class="btn" style="left:${x + 266}px;top:508px;width:24px;height:26px">›</div>`;
    ks.forEach(([kn, v, val], j) => h += knob(x + 92 + j * 120, 558, 17, v, kn, col, val));
  });
  h += `<div class="box" style="left:20px;top:620px;width:1240px;height:136px"></div>`;
  I.big.forEach(([n, v], i) => h += knob(128 + i * 205, 678, 36, v, n, [O, Y, P, O, G, B][i], Math.round(v * 100), true));
  const far = parseInt(I.dist) / 20;
  return h + `<div class="btn on" style="left:20px;top:766px;width:150px;height:40px;font-size:19px">▶ &nbsp;Play</div><div class="btn" style="left:180px;top:766px;width:110px;height:40px">8 Takes</div>
  <div class="dim f" style="left:322px;top:777px;font-size:15px">Distance</div><div style="left:400px;top:785px;width:240px;height:4px;background:var(--line);border-radius:2px"></div><div style="left:400px;top:785px;width:${24 + 216 * far}px;height:4px;background:var(--accent)"></div><div style="left:${416 + 216 * far}px;top:779px;width:16px;height:16px;border-radius:8px;background:var(--text)"></div>
  <div style="left:654px;top:778px;font-family:Num;font-size:13px">${I.dist}</div><div style="left:760px;top:778px;width:250px;text-align:right;font-family:Num;font-size:13px" class="dim">${I.foot || '−7 LUFS · peak −1 dB'}</div>
  <div class="btn" style="left:1020px;top:766px;width:110px;height:40px">Drag WAV</div><div class="btn" style="left:1140px;top:766px;width:120px;height:40px">Export</div>`;
}
const browser = await chromium.launch(), page = await browser.newPage({ viewport: { width: 1280, height: 820 }, deviceScaleFactor: 2 });
for (const me of names) for (const theme of ['dark', 'light']) {
  await page.setContent(`<html><head><style>${css}</style></head><body class="${theme}">${panel(me)}</body></html>`);
  await page.evaluate(() => document.fonts.ready); await page.screenshot({ path: path.join(here, `${me.toLowerCase()}-${theme}.png`) });
}
await browser.close();
