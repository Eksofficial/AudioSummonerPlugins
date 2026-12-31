// The fourth island: built from a picture. Reading the picture (reader.js), choosing pieces (picture.js), drawing them (pieces.js),
// and changing them by hand. The plugin keeps the scene (a short list) and the model files; the picture itself is not kept.
import { makeKit, PALETTES } from './pieces.js';
import { sceneFrom, PIECES, PALETTE_NAMES } from './picture.js';

const LOOK = {   // the island itself: ground, path, grass, under
  green:  { ground: [0x56652f, 0x7d7c42], path: 0x8a7350, grass: [0x55702f, 0xa8a052], n: 11000, under: [0x6a5138, 0x2a1c16], rock: 0x8f8a7e },
  snow:   { ground: [0xc8d4e6, 0xeef2fa], path: 0x9a8f86, grass: [0x8a8468, 0xbdb394], n: 2500, under: [0x59505a, 0x1f1b26], rock: 0x8d93a4 },
  sand:   { ground: [0xc79a5c, 0xe0bd7c], path: 0xa87c48, grass: [0x8f8448, 0xc9ae62], n: 1500, under: [0x8a5a38, 0x3a2418], rock: 0xb08a60 },
  autumn: { ground: [0x5f6b36, 0x8a7c48], path: 0x7a5c3c, grass: [0x7a6a2e, 0xd08a34], n: 7000, under: [0x6a5138, 0x2a1c16], rock: 0x8d8880 } };

export const emptyScene = () => ({ v: 1, pal: 'green', items: [], path: [[0, 11], [0, 4], [.5, -2]], pond: null });

// a piece's many boxes and stones become one mesh for each material
function bake(THREE, piece) {
  piece.updateMatrixWorld(true);
  const back = piece.matrixWorld.clone().invert(), by = new Map(), gone = [];
  piece.traverse(o => { if (!o.isMesh) return; if (!by.has(o.material)) by.set(o.material, []); by.get(o.material).push(o); gone.push(o); });
  for (const [material, list] of by) {
    const colored = material.vertexColors, pos = [], nrm = [], col = [];
    for (const o of list) {
      const g = o.geometry.index ? o.geometry.toNonIndexed() : o.geometry.clone();
      g.applyMatrix4(new THREE.Matrix4().multiplyMatrices(back, o.matrixWorld));
      for (const v of g.attributes.position.array) pos.push(v);
      for (const v of g.attributes.normal.array) nrm.push(v);
      if (colored) for (const v of g.attributes.color.array) col.push(v);
      g.dispose(); o.geometry.dispose();
    }
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
    g.setAttribute('normal', new THREE.Float32BufferAttribute(nrm, 3));
    if (colored) g.setAttribute('color', new THREE.Float32BufferAttribute(col, 3));
    const m = new THREE.Mesh(g, material); m.castShadow = m.receiveShadow = true; piece.add(m);
  }
  gone.forEach(o => o.removeFromParent());
}

export function makeYours(ctx) {
  const { THREE, C, fbm, smooth } = ctx;
  let scene = emptyScene(), built = null, kit = null, groups = [];

  const height = (k, x, z) => k === 'boat' && scene.pond && Math.hypot(x - scene.pond.x, z - scene.pond.z) < scene.pond.r + 1 ? -.28 : Math.max(ctx.ground(x, z), -.3) - .04;
  function setUp(group, it) { group.position.set(it.x, height(it.k, it.x, it.z), it.z); group.rotation.y = it.r; group.scale.setScalar(it.s); }
  function make(i) {
    const it = scene.items[i];
    it.d ??= 11 + Math.floor(Math.random() * 1e6);
    kit.reseed(it.d);
    const g = kit[it.k](it.o ? { ...it.o } : undefined);
    bake(THREE, g); setUp(g, it); g.userData.item = i; return g;
  }
  // a handful of flames light the ground; more would only slow the drawing
  function lights() { let n = 0; for (const g of groups) g.traverse(o => { if (o.isLight) o.visible = ++n <= 6; }); }

  // called by the page with its new, empty group as ctx.root()
  function build() {
    const look = LOOK[scene.pal] || LOOK.green, root = ctx.root();
    const top = ctx.land(v => { const c = C(look.ground[0]).lerp(C(look.ground[1]), fbm(v.x * .3, v.z * .3)); c.lerp(C(look.path), 1 - smooth(.9, 2.6, ctx.pathDist(v.x, v.z) + (fbm(v.x, v.z) - .5))); return c; }, look.under[0], look.under[1]);
    const grass = ctx.blades(look.n, look.grass[0], look.grass[1], (x, z) => ctx.pathDist(x, z) < 1.5 || (scene.pond && ctx.pondDist(x, z) < scene.pond.r + .5)); root.add(grass);
    const water = ctx.water(); water.visible = !!scene.pond;
    ctx.rocks(30, look.rock);
    kit = makeKit(THREE, scene.pal, 23);
    groups = scene.items.map((_, i) => make(i)); groups.forEach(g => root.add(g)); lights();
    built = { top, water, grass, anim: t => kit.animate(t) };
    return built;
  }

  // ---- changes by hand
  const api = {
    PIECES, PALETTE_NAMES, PALETTES,
    get scene() { return scene; },
    load(json) { try { const s = json ? JSON.parse(json) : null; scene = s && s.v === 1 && Array.isArray(s.items) ? s : emptyScene(); scene.items = scene.items.filter(it => PIECES[it.k]).slice(0, 160); if (!PALETTES[scene.pal]) scene.pal = 'green'; } catch { scene = emptyScene(); } },
    set(next) { scene = next; },
    save: () => JSON.stringify(scene),
    build,
    pick(ray) { const hit = ray.intersectObjects(groups, true).find(h => h.object.isMesh); if (!hit) return -1; let o = hit.object; while (o && o.userData.item === undefined) o = o.parent; return o ? o.userData.item : -1; },
    group: i => groups[i],
    move(i, x, z) { const it = scene.items[i], r = Math.hypot(x, z); if (r > 14.2) { x *= 14.2 / r; z *= 14.2 / r; } it.x = Math.round(x * 100) / 100; it.z = Math.round(z * 100) / 100; setUp(groups[i], it); },
    turn(i, radians) { scene.items[i].r = radians; setUp(groups[i], scene.items[i]); },
    size(i, s) { scene.items[i].s = s; setUp(groups[i], scene.items[i]); },
    swap(i, k) { const it = scene.items[i]; it.k = k; delete it.o; const old = groups[i]; kit.drop(old); old.removeFromParent(); groups[i] = make(i); ctx.root().add(groups[i]); lights(); },
    add(k, x, z) { if (scene.items.length >= 160) return -1; scene.items.push({ k, x, z, r: 0, s: 1 }); groups.push(make(scene.items.length - 1)); ctx.root().add(groups.at(-1)); api.move(scene.items.length - 1, x, z); lights(); return scene.items.length - 1; },
    remove(i) { kit.drop(groups[i]); groups[i].removeFromParent(); groups.splice(i, 1); scene.items.splice(i, 1); groups.forEach((g, n) => g.userData.item = n); lights(); },

    // picture file -> scene. step(i, text) reports how far it is
    async import(file, step) {
      const bitmap = await createImageBitmap(file);
      const W = Math.min(960, bitmap.width), H = Math.max(2, Math.round(bitmap.height * W / bitmap.width));
      const g = new OffscreenCanvas(W, H).getContext('2d'); g.drawImage(bitmap, 0, 0, W, H);
      const rgba = g.getImageData(0, 0, W, H).data;
      const seen = await new Promise((ok, no) => {
        let worker = null;
        const inPage = async () => { try { const { read } = await import('./reader.js'); ok(await read(await createImageBitmap(file), step)); } catch (x) { no(x); } };
        try { worker = new Worker(new URL('./reader.js', import.meta.url), { type: 'module' }); }
        catch { inPage(); return; }
        worker.onmessage = e => { if (e.data.result) { worker.terminate(); ok(e.data.result); } else if (e.data.error) { worker.terminate(); no(new Error(e.data.error)); } else step(e.data.step, e.data.text); };
        worker.onerror = () => { worker.terminate(); inPage(); };      // a web view without module workers: the window waits
        createImageBitmap(file).then(b => worker.postMessage({ bitmap: b }, [b]));
      });
      return sceneFrom({ ...seen, rgba });
    },
    // where this island's own sounds go: [kind, x, z, more]
    layout() {
      const at = k => scene.items.filter(it => k.includes(it.k)), first = (k, x, z) => at(k)[0] || { x, z };
      const fire = first(['campfire', 'torch'], 2, 4), tree = first(['tree', 'pine', 'palm'], -7, -5), house = first(['longhouse', 'hall', 'adobe', 'domeHouse', 'stall'], -4, -1), high = first(['watchtower', 'spire', 'statue', 'cliff'], 3, -8);
      return [['fire', fire.x, fire.z], ['water', scene.pond ? scene.pond.x : -8, scene.pond ? scene.pond.z : 3], ['wind', high.x, high.z], ['birds', tree.x, tree.z],
              ['insects', -9, 6], ['own', house.x, house.z, { cat: 11 }]];
    } };
  return api;
}
