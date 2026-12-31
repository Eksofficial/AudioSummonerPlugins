// The controls of the fourth island: the one-time download, choosing a picture, and changing the pieces.
export function makeYoursUI(ctx, yours) {
  const { canvas, send, THREE } = ctx;
  const el = (tag, id, html, parent = document.body) => { const e = document.createElement(tag); if (id) e.id = id; if (html) e.innerHTML = html; parent.append(e); return e; };
  const box = el('div', 'pic'); box.className = 'panel'; box.hidden = true;
  const modal = el('div', 'get'); modal.className = 'panel'; modal.hidden = true;
  const file = el('input', 'file'); file.type = 'file'; file.accept = 'image/png,image/jpeg,image/webp,image/bmp'; file.hidden = true;
  const ring = new THREE.Mesh(new THREE.RingGeometry(.88, 1, 48), new THREE.MeshBasicMaterial({ color: 0xffe9b0, transparent: true, opacity: .9, depthTest: false }));
  ring.rotation.x = -Math.PI / 2; ring.renderOrder = 9; ring.visible = false; ctx.scene.add(ring);

  let on = false, editing = false, chosen = -1, models = { have: false }, reading = false, note = '', stopped = false;
  const options = (list, value) => Object.entries(list).map(([k, v]) => `<option value="${k}"${k === value ? ' selected' : ''}>${Array.isArray(v) ? v[0] : v}</option>`).join('');
  const mark = () => { const g = chosen >= 0 ? yours.group(chosen) : null; ring.visible = editing && !!g; if (g) { const it = yours.scene.items[chosen]; ring.position.set(it.x, g.position.y + .12, it.z); ring.scale.setScalar(Math.max(.7, yours.PIECES[it.k][1] * it.s)); } };
  const keep = () => send({ t: 'scene', json: yours.save() });

  function draw() {
    box.hidden = !on; document.body.classList.toggle('editing', on && editing); mark();
    if (!on) return;
    const s = yours.scene, it = chosen >= 0 ? s.items[chosen] : null;
    if (!editing) {
      box.innerHTML = `<h2>Your picture</h2>${s.items.length ? '' : '<p>Choose a screenshot of a place, and it is built here from pieces.</p>'}
        <button id="pick">${s.items.length ? 'Another picture…' : 'Choose a picture…'}</button>
        ${s.items.length ? '<button id="edit">Edit pieces</button>' : '<button id="edit">Build by hand</button>'}
        <label class="m">Colours <select id="pal">${options(yours.PALETTE_NAMES, s.pal)}</select></label>${note ? `<p>${note}</p>` : ''}`;
      box.querySelector('#pick').onclick = () => { if (models.have) file.click(); else offer(); };
      box.querySelector('#edit').onclick = () => { editing = true; ctx.editing(true); draw(); };
      box.querySelector('#pal').onchange = e => { s.pal = e.target.value; ctx.rebuild(); keep(); draw(); };
      return;
    }
    box.innerHTML = `<h2>Edit pieces</h2>${it ? `<label class="m">Piece <select id="kind">${options(yours.PIECES, it.k)}</select></label>
        <label class="s">Size <input id="size" type="range" min="0.4" max="1.8" step="0.02" value="${it.s}"></label>
        <label class="s">Turn <input id="turn" type="range" min="-3.15" max="3.15" step="0.05" value="${Math.atan2(Math.sin(it.r), Math.cos(it.r))}"></label>
        <button id="gone">Delete piece</button>` : '<p>Drag a piece to move it. Click one to change it.</p>'}
      <label class="m">Add <select id="more"><option value="">a piece…</option>${options(yours.PIECES, '')}</select></label><button id="done">Done</button>`;
    box.querySelector('#done').onclick = () => { editing = false; chosen = -1; ctx.editing(false); draw(); };
    box.querySelector('#more').onchange = e => { if (!e.target.value) return; const t = ctx.target(); chosen = yours.add(e.target.value, t.x, t.z); keep(); draw(); };
    if (!it) return;
    box.querySelector('#kind').onchange = e => { yours.swap(chosen, e.target.value); keep(); draw(); };
    box.querySelector('#size').oninput = e => { yours.size(chosen, +e.target.value); mark(); }; box.querySelector('#size').onchange = keep;
    box.querySelector('#turn').oninput = e => yours.turn(chosen, +e.target.value); box.querySelector('#turn').onchange = keep;
    box.querySelector('#gone').onclick = () => { yours.remove(chosen); chosen = -1; keep(); draw(); };
  }

  function show(html) { modal.hidden = !html; modal.innerHTML = html || ''; modal.dataset.busy = ''; }
  const bar = f => `<div class="prog"><i style="width:${Math.round(100 * f)}%"></i></div>`;
  function offer() {
    if (models.busy) {
      const of = `${Math.round(models.done / 1e6)} of ${Math.round(models.total / 1e6)} MB`;
      // built once, then only the bar and the figure change: a button that is made anew 20 times a second cannot be clicked
      if (modal.dataset.busy !== '1') {
        show(`<h2>Downloading</h2>${bar(0)}<p></p><button id="no">Stop</button>`); modal.dataset.busy = '1';
        modal.querySelector('#no').onclick = () => { stopped = true; send({ t: 'stop' }); show(''); };
      }
      modal.querySelector('.prog i').style.width = `${Math.round(100 * models.done / models.total)}%`; modal.querySelector('p').textContent = of;
      return;
    }
    show(`<h2>One download first</h2><p>Reading a picture needs two small models, ${Math.round((models.total || 120500000) / 1e6)} MB. They are kept on this computer and used for every project.
      Your picture is not sent anywhere.</p>${models.error ? `<p class="bad">${models.error}</p>` : ''}<button id="yes">Download</button> <button id="no">Not now</button>`);
    modal.querySelector('#yes').onclick = () => send({ t: 'download' });
    modal.querySelector('#no').onclick = () => show('');
  }

  file.onchange = async () => {
    const f = file.files[0]; file.value = '';
    if (!f || reading) return;
    reading = true; note = '';
    const step = (i, text) => show(`<h2>Reading your picture</h2>${bar((i + .3) / 3)}<p>${text}. This can take a minute.</p>`);
    step(0, 'Starting');
    try {
      const next = await yours.import(f, step);
      yours.set(next); chosen = -1; ctx.rebuild(); keep(); show('');
      note = `${next.items.length} pieces, ${yours.PALETTE_NAMES[next.pal].toLowerCase()} colours. Press Island layout to set sounds out to match.`;
    } catch (x) {
      console.error(x); show(`<h2>That did not work</h2><p>${String(x && x.message || x).slice(0, 160)}</p><button id="no">Close</button>`); modal.querySelector('#no').onclick = () => show('');
    }
    reading = false; draw();
  };

  // dragging a piece comes before turning the camera
  let drag = null;
  canvas.addEventListener('pointerdown', e => {
    if (!on || !editing) return;
    const i = yours.pick(ctx.ray(e));
    if (i < 0) { drag = { miss: [e.clientX, e.clientY] }; return; }
    e.stopImmediatePropagation(); canvas.setPointerCapture(e.pointerId);
    const hit = ctx.hit(e), it = yours.scene.items[i];
    drag = { i, dx: hit ? it.x - hit.x : 0, dz: hit ? it.z - hit.z : 0, moved: false, from: [e.clientX, e.clientY] };
    if (chosen !== i) { chosen = i; draw(); }
  }, true);
  canvas.addEventListener('pointermove', e => {
    if (!drag || drag.i === undefined) return;
    e.stopImmediatePropagation();
    if (!drag.moved && Math.hypot(e.clientX - drag.from[0], e.clientY - drag.from[1]) < 4) return;
    const hit = ctx.hit(e); if (hit) { drag.moved = true; yours.move(drag.i, hit.x + drag.dx, hit.z + drag.dz); mark(); }
  }, true);
  canvas.addEventListener('pointerup', e => {
    if (!drag) return;
    if (drag.i !== undefined) { e.stopImmediatePropagation(); if (drag.moved) keep(); }
    else if (Math.hypot(e.clientX - drag.miss[0], e.clientY - drag.miss[1]) <= 4 && chosen >= 0) { chosen = -1; draw(); }
    drag = null;
  }, true);

  return {
    open(v) { if (on === v) return; on = v; if (!v) { editing = false; chosen = -1; show(''); ctx.editing(false); } draw(); },
    scene(json) { if (json === yours.save()) return; yours.load(json); chosen = -1; ctx.rebuild(); draw(); },
    models(m) { const was = models; models = m; if (!m.busy) stopped = false;
      if (!on || reading || stopped) return;   // the download goes on; its box belongs to this island only
      if (was.busy && !m.busy && m.have) show('<h2>Ready</h2><p>Now choose your picture.</p><button id="go">Choose a picture…</button>'), modal.querySelector('#go').onclick = () => { show(''); file.click(); }; else if (m.busy || (was.busy && m.error)) offer(); else if (was.busy && !m.busy) show(''); },
    draw };
}
