/* Shared mockup behaviour: header, footer, dials, sliders, keys, theme, scaling. No audio. */
(() => {
const q = new URLSearchParams(location.search);
const SCREENS = [['main','Main'],['spirits','Spirits'],['grimoire','Grimoire'],['ties','Ties'],['crypt','Crypt'],['forces','Forces'],['rites','Rites'],['sheets','Sheets']];   // add a screen here as it is made
const el = (html) => { const t = document.createElement('template'); t.innerHTML = html.trim(); return t.content.firstChild; };
const clamp = v => Math.min(1, Math.max(0, v));

/* data-v 0..1, data-text shown as is until moved, then data-min/max/unit/dec. */
function fmt(n, v) {
  const d = n.dataset, min = +(d.min ?? 0), max = +(d.max ?? 100);
  return (min + v * (max - min)).toFixed(+(d.dec ?? 0)) + (d.unit ? ' ' + d.unit : '');
}
function drag(n, horiz, set) {
  let p = null, start = 0; const def = +n.dataset.v;
  const get = () => +n.dataset.now;
  n.tabIndex = 0; n.setAttribute('role','slider'); n.setAttribute('aria-label', n.dataset.label || n.title || 'value');
  n.addEventListener('pointerdown', e => { p = horiz ? e.clientX : -e.clientY; start = get(); n.setPointerCapture(e.pointerId); });
  n.addEventListener('pointermove', e => { if (p !== null) set(clamp(start + ((horiz ? e.clientX : -e.clientY) - p) / 170)); });
  n.addEventListener('pointerup', () => p = null);
  n.addEventListener('wheel', e => { e.preventDefault(); set(clamp(get() - Math.sign(e.deltaY) * .03)); }, { passive:false });
  n.addEventListener('dblclick', () => set(def));
  n.addEventListener('keydown', e => { const k = {ArrowUp:.02,ArrowRight:.02,ArrowDown:-.02,ArrowLeft:-.02}[e.key]; if (k) { e.preventDefault(); set(clamp(get()+k)); } });
}

function dial(n) {
  const s = +(n.dataset.size || 70), r = s / 2 - 8, c = s / 2, a0 = 126, sweep = 288;
  const col = n.dataset.color || 'var(--accent)';
  const pt = (a, rr) => [c + rr * Math.cos(a * Math.PI / 180), c + rr * Math.sin(a * Math.PI / 180)];
  const arc = (v) => { const [x1,y1] = pt(a0, r), [x2,y2] = pt(a0 + v * sweep, r); return `M${x1} ${y1}A${r} ${r} 0 ${v * sweep > 180 ? 1 : 0} 1 ${x2} ${y2}`; };
  let ticks = ''; for (let i = 0; i < 24; i++) { const [x1,y1] = pt(i*15, r+3), [x2,y2] = pt(i*15, r + (i%2 ? 5 : 7.5)); ticks += `M${x1} ${y1}L${x2} ${y2}`; }
  const big = s > 110;
  let pent = ''; if (big) for (let i = 0; i <= 5; i++) { const [x,y] = pt((i*2%5)*72 - 90, (r-10)*.82); pent += (i?'L':'M') + x + ' ' + y; }
  n.innerHTML = `<svg width="${s}" height="${s}"><path d="${ticks}" stroke="var(--tick)"/>
    <path d="${arc(1)}" fill="none" stroke="var(--line)" stroke-width="${big?4:2.5}"/><path class="v" fill="none" stroke="${col}" stroke-width="${big?4:2.5}" stroke-linecap="round"/>
    <circle cx="${c}" cy="${c}" r="${r-(big?9:5)}" fill="var(--raised)" stroke="var(--edge)"/>${big?`<path d="${pent}" fill="none" stroke="${col}" opacity=".25"/>`:''}
    <line class="p" stroke="var(--fg)" stroke-width="2"/><text x="${c}" y="${c}" text-anchor="middle" dominant-baseline="central" fill="var(--fg)" font-size="${big?34:s<56?14:15}" font-family="${big?"'Fell SC'":"Spectral"}"></text></svg>`
    + (n.dataset.label ? `<label>${n.dataset.label}</label>` : '');
  const set = (v, first) => {
    n.dataset.now = v; n.querySelector('.v').setAttribute('d', v > .004 ? arc(v) : '');
    const [x1,y1] = pt(a0 + v*sweep, r - (big?20:9)), [x2,y2] = pt(a0 + v*sweep, r - (big?10:5));
    const l = n.querySelector('.p'); l.setAttribute('x1',x1); l.setAttribute('y1',y1); l.setAttribute('x2',x2); l.setAttribute('y2',y2);
    const t = first && n.dataset.text ? n.dataset.text : fmt(n, v); n.querySelector('text').textContent = t; n.setAttribute('aria-valuetext', t);
  };
  set(+n.dataset.v, true); drag(n, false, set);
}

function slider(n) {
  if (n.dataset.color) n.style.setProperty('--c', n.dataset.color);
  n.innerHTML = `<label>${n.dataset.label}</label><span class="t"><span class="f"></span><span class="d"></span></span><output></output>`;
  const set = (v, first) => {
    n.dataset.now = v; n.querySelector('.f').style.width = v*100 + '%'; n.querySelector('.d').style.left = v*100 + '%';
    const t = first && n.dataset.text ? n.dataset.text : fmt(n, v); n.querySelector('output').textContent = t; n.setAttribute('aria-valuetext', t);
  };
  set(+n.dataset.v, true); drag(n, true, set);
}

/* Helpers for pages made in script. */
const init = root => { root.querySelectorAll('.dial').forEach(n => { if (!n.querySelector('svg')) dial(n); }); root.querySelectorAll('.sl').forEach(n => { if (!n.querySelector('.t')) slider(n); }); };
/* list: [name, () => html, afterFn?]. Extra strips stay clickable; body below. */
function tabs(box, list, start = 0) {
  box.innerHTML = '<div class="ptabs" role="tablist"></div><div class="pbody"></div>';
  const strip = box.firstChild, body = box.lastChild;
  const open = i => { [...strip.children].forEach((b, k) => b.setAttribute('aria-selected', k === i)); body.innerHTML = list[i][1](); init(body); list[i][2] && list[i][2](body); };
  list.forEach((l, i) => { const b = el(`<button role="tab">${l[0]}</button>`); b.onclick = () => open(i); strip.appendChild(b); });
  open(start);
}
const dials = (rows, color, size = 66) => rows.split('|').map(r => { const [l, v, ...tx] = r.split(':'); return `<div class="dial" data-label="${l}" data-v="${v}" data-text="${tx.join(':')}" data-color="${color}" data-size="${size}"></div>`; }).join('');
const seg = (opts, on = 0) => `<span class="seg">${opts.split(',').map((o, i) => `<button aria-pressed="${i === on}">${o}</button>`).join('')}</span>`;
const SOURCES = 'VEL KEY AT SLD MW ENV1 ENV2 ENV3 ENV4 LFO1 LFO2 LFO3 LFO4 LFO5 LFO6 RND1 RND2 SEQ1 SEQ2 ANG L1 L2 L3 L4 L5 L6 L7 L8 G1 G2 G3 G4 DIST SPD NEAR PL1 PL2 PL3 PL4'.split(' ');
const fam = s => /^ENV/.test(s) ? 'var(--s6)' : /^LFO/.test(s) ? 'var(--s5)' : /^RND/.test(s) ? 'var(--s1)' : /^SEQ|^PL/.test(s) ? 'var(--s8)' : /^L\d/.test(s) ? `var(--s${s[1]})` : /^G\d/.test(s) ? 'var(--s3)' : 'var(--s2)';
/* The pop-up over MAIN: title, close and the modulator strip. Returns the pop. */
function popup(title, sub, extra = '') {
  const win = document.getElementById('win');
  win.insertAdjacentHTML('beforeend', `<div class="scrim" style="top:66px"></div><div class="pop"><div class="abs title"><span class="h" style="font-size:25px">${title}</span> <span class="hint">${sub}</span></div>${extra}
    <a class="abs key sq" style="left:1162px;top:8px;text-decoration:none" href="main.html" aria-label="Close">✕</a>
    <section class="abs card" id="mods"></section></div>
    <footer><span>${title}: ${sub}.</span><span style="margin-left:auto"></span><button class="key">Undo: change</button><span>v1.10.1</span></footer>`);
  strip(win.querySelector('#mods'), +(new URLSearchParams(location.search).get('strip') || 0));
  return win.querySelector('.pop');
}
/* Modulators | Macros | Keyboard, at the foot of every pop-up and of Spirits. */
function strip(box, start = 0) {
  box.innerHTML = '<div class="tabs">' + ['MODULATORS','MACROS','KEYBOARD'].map(n => `<button role="tab">${n}</button>`).join('') + '</div><div class="sbody"></div>';
  const tb = [...box.querySelectorAll('[role=tab]')], body = box.querySelector('.sbody');
  const keys = () => { let h = ''; for (let i = 0; i < 43; i++) { h += `<rect x="${i*18}" y="0" width="17" height="52" fill="#e8dfcd"/>`; if (i % 7 === 0) h += `<text x="${i*18+3}" y="49" font-size="11" fill="#1a0e08">C${1+i/7}</text>`; } for (let i = 0; i < 42; i++) if (![2,6].includes(i % 7)) h += `<rect x="${i*18+12}" y="0" width="11" height="32" style="fill:var(--key-black)"/>`; return h; };
  const pages = [
    () => `<div class="cells">${SOURCES.map(s => `<button style="--c:${fam(s)}" title="Drag onto a dial">${s}</button>`).join('')}</div>`,
    () => `<div class="flex around macros">${'Creak|Planks|Barn|Hollow|Dry rot|Trunk|Dust|Snap'.split('|').map(n => `<div class="dial" data-label="${n}" data-v="0" data-text="0" data-size="38" data-color="var(--s4)"></div>`).join('')}</div>`,
    () => `<div class="flex keys"><span class="flex">${['Chord','Arp','Steps','Stutter'].map(n => `<button class="key" aria-pressed="false">${n}</button>`).join('')}</span><svg width="700" height="52" viewBox="0 0 774 52" preserveAspectRatio="none">${keys()}</svg><span style="display:grid;gap:3px">${seg('All,Split,Rotate,Random')}<span class="flex" style="gap:3px">${[1,2,3,4,5,6,7,8].map(n => `<button class="lay" style="--c:var(--s${n})" aria-pressed="true">${n}</button>`).join('')}</span></span></div>`];
  const open = i => { tb.forEach((b, k) => b.setAttribute('aria-selected', k === i)); body.innerHTML = pages[i](); init(body); };
  tb.forEach((b, i) => b.onclick = () => open(i)); open(start);
}

window.Cabal = { dial, slider, init, tabs, dials, seg, popup, strip };

function chrome(win) {
  const page = document.body.dataset.page;
  if (page !== 'none') {
    const tabs = ['Main','Spirits','Grimoire'].map(t => `<a href="${t.toLowerCase()}.html" aria-selected="${t.toLowerCase() === page}">${t.toUpperCase()}</a>`).join('');
    win.prepend(el(`<header>
      <div class="abs brand"><small>Audio Summoner · Rite</small><b>CABAL</b></div>
      <div class="abs preset"><button aria-label="Previous preset">‹</button><button aria-label="Favourite">☆</button><div class="n"><b>Timber Crash</b><small>Impacts, factory</small></div><button aria-label="Next preset">›</button></div>
      <nav class="tabs">${tabs}</nav>
      <button class="abs key play" aria-pressed="true">▶ Play</button>
      <div class="abs dial" style="left:980px;top:2px" data-size="50" data-v=".36" data-text=" " title="Weight"></div><span class="abs sc" style="left:980px;top:47px;width:50px;text-align:center;font-size:14px">Weight</span>
      <div class="abs dial" style="left:1040px;top:2px" data-size="50" data-v=".82" data-text=" " title="Main level"></div><span class="abs sc" style="left:1040px;top:47px;width:50px;text-align:center;font-size:14px">Main</span>
      <div class="abs meters"><b>-24.8 LUFS</b><br><span class="muted">sub -6 dB · 5 %</span><br><span class="muted">0 voices</span></div>
      <button class="abs key sq gear" aria-label="Settings" title="Capture, Render, Surround, Variations, Settings">⚙</button></header>`));
  }
}

document.addEventListener('DOMContentLoaded', () => {
  const win = document.getElementById('win');
  chrome(win);
  document.querySelectorAll('.dial').forEach(dial);
  document.querySelectorAll('.sl').forEach(slider);
  document.addEventListener('click', e => {
    const s = e.target.closest('.seg button');
    if (s) { s.parentNode.querySelectorAll('button').forEach(b => b.setAttribute('aria-pressed', b === s)); return; }
    const k = e.target.closest('[aria-pressed]:not(#bar button)');
    if (k) k.setAttribute('aria-pressed', k.getAttribute('aria-pressed') !== 'true');
  });

  const bar = el(`<div id="bar"><button data-t="dark">Dark</button><button data-t="light">Light</button>${SCREENS.map(s => `<a href="${s[0]}.html">${s[1]}</a>`).join('')}<span>Mockup only, no sound</span></div>`);
  document.body.appendChild(bar);
  const theme = t => { document.body.classList.toggle('light', t === 'light'); bar.querySelectorAll('button').forEach(b => b.setAttribute('aria-pressed', b.dataset.t === t)); try { localStorage.cabalTheme = t; } catch {} };
  bar.querySelectorAll('button').forEach(b => b.onclick = () => theme(b.dataset.t));
  let saved; try { saved = localStorage.cabalTheme; } catch {}
  theme(q.has('light') ? 'light' : q.has('dark') ? 'dark' : saved || 'dark');

  const fit = () => { const s = Math.min(1, innerWidth / 1280); win.style.transform = `scale(${s})`; const f = document.getElementById('fit'); f.style.width = 1280*s + 'px'; f.style.height = 820*s + 'px'; };
  addEventListener('resize', fit); fit();
});
})();
