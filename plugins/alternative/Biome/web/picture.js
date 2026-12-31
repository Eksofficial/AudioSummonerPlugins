// What the two models saw, turned into an island: which pieces, where. Plain arithmetic, no three.js, so it can be tested in node.
// In: {W,H, depth (bigger = nearer), seg (segment per pixel, -1 none), segs:[{label}], rgba}. Out: a scene, small enough to keep with the project:
// {v:1, pal, items:[{k,x,z,r,s,o?}], path:[[x,z]], pond:{x,z,r}|null}

export const PALETTE_NAMES = { green: 'Green', snow: 'Snow', sand: 'Desert', autumn: 'Autumn' };

// the pieces a person can add or swap to, with the room each takes (m, radius) at size 1
export const PIECES = {
  longhouse: ['Longhouse', 2.4], hall: ['Hall', 2.4], watchtower: ['Watchtower', 1.6], adobe: ['Flat-roofed house', 1.9], domeHouse: ['Domed house', 1.9], spire: ['Tower', 1.3],
  stall: ['Market stall', 1.4], arch: ['Arch', 1.6], well: ['Well', 1], wheel: ['Water wheel', 1.9], statue: ['Statue', 1.6], runestone: ['Rune stone', .9],
  pine: ['Pine', 1], tree: ['Broad tree', 1.3], deadTree: ['Bare tree', 1], palm: ['Palm', 1], cactus: ['Cactus', .7], plants: ['Plants', .6],
  rocks: ['Rocks', 1.1], cliff: ['Cliff', 2.6], boat: ['Boat', 2.2], deck: ['Wooden deck', 2], walkway: ['Plank walk', 1.2], fence: ['Fence', 1.5],
  torch: ['Torch', .4], campfire: ['Campfire', .9], cargo: ['Crates and barrels', .9], banner: ['Banner', .5], pots: ['Pots', .9] };

const GROUP = {};
const put = (g, list) => list.split(',').forEach(n => GROUP[n] = g);
put('tree', 'tree,bush,leaves,branch,plant-other,potted plant');
put('house', 'building,building-other,house,roof,skyscraper');
put('tent', 'tent'); put('rock', 'rock,stone'); put('hill', 'mountain,hill'); put('water', 'water-other,river,sea,waterdrops');
put('boat', 'boat'); put('fence', 'fence,railing'); put('wall', 'wall,wall-brick,wall-concrete,wall-stone,wall-wood,wall-other');
put('wood', 'floor-wood,platform,bridge,wood,stairs');
put('ground', 'floor,floor-other,floor-stone,floor-tile,pavement,road,dirt,grass,mud,gravel,playingfield,ground-other');
put('sand', 'sand'); put('snow', 'snow'); put('sky', 'sky,sky-other,clouds,fog');
put('banner', 'banner,kite'); put('stall', 'umbrella'); put('cargo', 'chair,bench,table,dining table,couch,suitcase');

const hsv = (r, g, b) => { const mx = Math.max(r, g, b), mn = Math.min(r, g, b), d = mx - mn;
  let h = d === 0 ? 0 : mx === r ? ((g - b) / d) % 6 : mx === g ? (b - r) / d + 2 : (r - g) / d + 4;
  return [(h * 60 + 360) % 360, mx ? d / mx : 0, mx / 255]; };
const quantile = (list, q) => { const s = Float32Array.from(list).sort(); return s.length ? s[Math.min(s.length - 1, Math.floor(q * s.length))] : 0; };
const median = list => quantile(list, .5);
const round = v => Math.round(v * 100) / 100;

// connected patches of the pixels where mask is set, the large ones
function patches(mask, W, H, min) {
  const seen = new Uint8Array(W * H), out = [], stack = [];
  for (let start = 0; start < W * H; start++) {
    if (!mask[start] || seen[start]) continue;
    const px = []; stack.push(start); seen[start] = 1;
    while (stack.length) {
      const i = stack.pop(); px.push(i); const x = i % W;
      for (const j of [i - W, i + W, x > 0 ? i - 1 : -1, x < W - 1 ? i + 1 : -1]) if (j >= 0 && j < W * H && mask[j] && !seen[j]) { seen[j] = 1; stack.push(j); }
    }
    if (px.length >= min) out.push(px);
  }
  return out;
}

export function paletteOf(rgba, group, W, H) {
  let land = 0, pale = 0, snow = 0, sand = 0, warm = 0, leaves = 0, turned = 0, all = 0;
  for (let i = 0; i < W * H; i += 3) {
    const g = group[i]; all++;
    if (g === 'snow') snow++; if (g === 'sand') sand++;
    if (g === 'ground' || g === 'hill' || g === 'rock' || g === 'snow' || g === 'sand') {
      const [h, s, v] = hsv(rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]); land++;
      if (v > .62 && s < .22) pale++;
      if (h > 18 && h < 48 && s > .3 && v > .45) warm++;
    } else if (g === 'tree') {
      const [h, s] = hsv(rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]); leaves++;
      if ((h < 45 || h > 345) && s > .35) turned++;
    }
  }
  if (snow > all * .06 || (land > all * .05 && pale > land * .25)) return 'snow';
  if (sand > all * .08 || (land > all * .1 && warm > land * .5 && leaves < all * .08)) return 'sand';
  if (leaves > all * .03 && turned > leaves * .3) return 'autumn';
  return 'green';
}

export function sceneFrom({ W, H, depth, seg, segs, rgba }) {
  const N = W * H, area = N / 100;                                             // one per cent of the picture
  const group = new Array(N);
  const bySeg = segs.map(s => GROUP[s.label] || '');
  for (let i = 0; i < N; i++) group[i] = seg[i] < 0 ? '' : bySeg[seg[i]];
  const pal = paletteOf(rgba, group, W, H);

  // nearness 0 (far) .. 1 (near), over everything but the sky
  const sample = []; for (let i = 0; i < N; i += 17) if (group[i] !== 'sky') sample.push(depth[i]);
  const far = quantile(sample, .03), near = quantile(sample, .98), span = Math.max(1e-6, near - far);
  const nearness = d => Math.min(1, Math.max(0, (d - far) / span));
  // image column and nearness -> a spot on the island (the far side is wider, and squeezed, as a lens would see it)
  const spot = (col, d) => { const t = Math.pow((1 / (nearness(d) * .9 + .1) - 1) / 9, .6); return [(col - W / 2) / (W / 2) * (7.5 + 5.5 * t), 10 - 21 * t]; };

  const found = [];                                                            // {g, x, z, px, w, h, cx, col}
  const comps = (g, min, strip) => {
    const mask = new Uint8Array(N); let any = false; for (let i = 0; i < N; i++) if (group[i] === g) { mask[i] = 1; any = true; }
    if (!any) return;
    for (const patch of patches(mask, W, H, min)) {
      let x0 = W, x1 = 0; for (const i of patch) { const x = i % W; if (x < x0) x0 = x; if (x > x1) x1 = x; }
      const n = strip ? Math.max(1, Math.round((x1 - x0 + 1) / (W * strip))) : 1, step = (x1 - x0 + 1) / n;
      for (let k = 0; k < n; k++) {
        const q = n === 1 ? patch : patch.filter(i => { const x = i % W - x0; return x >= k * step && x < (k + 1) * step; });
        if (q.length < min) continue;
        const ys = q.map(i => (i / W) | 0), xs = q.map(i => i % W), low = quantile(ys, .75);
        const d = median(q.filter((_, j) => ys[j] >= low).map(i => depth[i]));   // where it meets the ground
        let y0 = H, y1 = 0, a = W, b = 0, sum = 0; for (let j = 0; j < q.length; j++) { y0 = Math.min(y0, ys[j]); y1 = Math.max(y1, ys[j]); a = Math.min(a, xs[j]); b = Math.max(b, xs[j]); sum += xs[j]; }
        const cx = sum / q.length, [x, z] = spot(cx, d);
        const mid = ch => median(q.filter((_, j) => j % 7 === 0).map(i => rgba[i * 4 + ch]));
        found.push({ g, x, z, px: q.length / area, w: (b - a + 1) / W, h: (y1 - y0 + 1) / H, cx, d, col: [mid(0), mid(1), mid(2)] });
      }
    }
  };
  // the landmark: a narrow part of the buildings standing well above what is beside it (cut out, so it is not also a house)
  let landmark = null;
  {
    const top = new Array(W).fill(H);
    for (let x = 0; x < W; x++) for (let y = 0; y < H * .6; y++) if (group[y * W + x] === 'house') { top[x] = y; break; }
    let best = null;
    const side = Math.round(W * .08);
    for (const wide of [.06, .09, .12]) for (let u = side; u + Math.round(W * wide) + side < W; u += Math.max(1, Math.round(W / 140))) {
      const w = Math.round(W * wide), t = median(top.slice(u, u + w));
      const beside = Math.min(quantile(top.slice(u - side, u), .25), quantile(top.slice(u + w, u + w + side), .25)), rise = beside - t;
      if (rise > H * .12 && (!best || rise > best.rise)) best = { rise, u, w };
    }
    if (best) {
      const q = []; for (let y = 0; y < H * .6; y++) for (let x = best.u; x < best.u + best.w; x++) if (group[y * W + x] === 'house') q.push(y * W + x);
      if (q.length > area * .3) {
        const low = quantile(q.map(i => (i / W) | 0), .7), d = median(q.filter(i => ((i / W) | 0) >= low).map(i => depth[i]));
        const [x, z] = spot(best.u + best.w / 2, d), mid = ch => median(q.filter((_, j) => j % 7 === 0).map(i => rgba[i * 4 + ch]));
        landmark = { x, z, col: [mid(0), mid(1), mid(2)], h: best.rise / H };
        for (const i of q) group[i] = '';
      }
    }
  }
  comps('house', area * .5, .2); comps('tent', area * .3); comps('tree', area * .35, .14); comps('rock', area * .4, .16); comps('hill', area * 1, .22);
  comps('water', area * .5); comps('boat', area * .3); comps('fence', area * .25, .2); comps('wall', area * .5, .2);
  comps('banner', area * .1); comps('stall', area * .15); comps('cargo', area * .15);
  comps('wood', area * 2, .25);

  let seed = 7 + Math.round(found.reduce((s, f) => s + f.px * 31 + f.cx, 0)) % 100000;
  const rnd = () => (seed = (seed * 16807) % 2147483647) / 2147483647, R = (a, b) => a + rnd() * (b - a);

  const items = [];
  const add = (k, x, z, s = 1, r = null, o = null) => { const it = { k, x, z, s: round(s), r: round(r === null ? Math.atan2(-x, 16 - z) * .7 + R(-.15, .15) : r) }; if (o) it.o = o; items.push(it); return it; };
  const size = (px, typical, lo, hi) => Math.min(hi, Math.max(lo, Math.sqrt(px / typical)));
  const houses = found.filter(f => f.g === 'house').sort((a, b) => b.px - a.px).slice(0, 8);
  const skyline = f => f.h > f.w * W / H * 1.3 && f.h > .2;
  // a statue when it is stone or weathered, a tower when it has colour
  if (landmark) add(pal === 'sand' ? 'spire' : hsv(...landmark.col)[1] < .35 ? 'statue' : 'watchtower', landmark.x, Math.max(-11, Math.min(landmark.z, -3)), 1.25 + Math.min(.45, landmark.h));
  let halls = 0;
  for (const f of houses) {
    const s = size(f.px, 6, .75, 1.25);
    if (pal === 'sand') add(rnd() < .65 ? 'adobe' : 'domeHouse', f.x, f.z, s);
    else if (f.px > 9 && halls < 1) { halls++; add('hall', f.x, f.z, s); }
    else if (skyline(f)) add('watchtower', f.x, f.z, s);
    else add('longhouse', f.x, f.z, s, null, { w: round(2.2 + R(0, .7)), d: round(2.8 + R(0, 1.2)), h: round(1.3 + Math.min(.6, f.h)) });
  }
  for (const f of found.filter(f => f.g === 'tent')) add('stall', f.x, f.z, size(f.px, 3, .8, 1.3));
  for (const f of found.filter(f => f.g === 'stall')) add('stall', f.x, f.z, .9);

  let trees = 0;
  for (const f of found.filter(f => f.g === 'tree').sort((a, b) => b.px - a.px)) {
    const n = Math.min(5, 1 + Math.round(f.px / 1.5));
    for (let i = 0; i < n && trees < 34; i++, trees++) {
      const roll = rnd(), k = pal === 'snow' ? (roll < .9 ? 'pine' : 'deadTree') : pal === 'sand' ? (roll < .65 ? 'palm' : 'cactus')
        : pal === 'autumn' ? (roll < .55 ? 'tree' : roll < .9 ? 'pine' : 'deadTree') : (roll < .55 ? 'tree' : 'pine');
      add(k, f.x + R(-1.7, 1.7), f.z + R(-1.3, 1.3), size(f.px, 4, .75, 1.2) * R(.85, 1.1), R(0, 6.28));
    }
  }
  for (const f of found.filter(f => f.g === 'rock').sort((a, b) => b.px - a.px).slice(0, 9)) add('rocks', f.x, f.z, size(f.px, 4, .6, 1.6), R(0, 6.28));
  for (const f of found.filter(f => f.g === 'hill').sort((a, b) => b.px - a.px).slice(0, 5)) add('cliff', f.x, Math.min(f.z, -6), size(f.px, 6, .7, 1.4), Math.atan2(-f.x, 14) * .8);

  const water = found.filter(f => f.g === 'water').sort((a, b) => b.px - a.px)[0];
  let pond = water ? { x: round(Math.max(-8, Math.min(8, water.x))), z: round(Math.max(-6, Math.min(8, water.z))), r: round(Math.min(4.6, 1.6 + Math.sqrt(water.px) * .5)) } : null;
  for (const f of found.filter(f => f.g === 'boat').sort((a, b) => b.px - a.px).slice(0, 2)) add('boat', f.x, f.z, size(f.px, 4, .7, 1.1), Math.atan2(-f.x, 8) + .6);
  for (const f of found.filter(f => f.g === 'fence').slice(0, 6)) add('fence', f.x, f.z, 1, 0, { len: round(1.5 + Math.min(3, f.w * 14)) });
  for (const f of found.filter(f => f.g === 'wall').slice(0, 5)) add(pal === 'sand' || f.h > .25 ? 'arch' : 'fence', f.x, f.z, 1, 0);
  for (const f of found.filter(f => f.g === 'banner').slice(0, 4)) add('banner', f.x, f.z, 1);
  for (const f of found.filter(f => f.g === 'cargo').slice(0, 4)) add('cargo', f.x, f.z, .9);

  // the way through: the middle of the ground, row by row, from near to far
  const walk = g => g === 'ground' || g === 'wood' || g === 'sand' || g === 'snow';
  const path = [];
  for (const row of [.94, .82, .72, .64, .58]) {
    const y = Math.floor(H * row), cols = [], ds = [];
    for (let x = Math.floor(W * .15); x < W * .85; x++) if (walk(group[y * W + x])) { cols.push(x); ds.push(depth[y * W + x]); }
    if (cols.length < W * .06) continue;
    const [x, z] = spot(median(cols), median(ds));
    if (!path.length || z < path[path.length - 1][1] - 1) path.push([round(Math.max(-5, Math.min(5, x))), round(z)]);
  }
  if (path.length < 2) path.splice(0, path.length, [0, 11], [0, 5], [.5, -1]);
  if (path[0][1] < 8) path.unshift([path[0][0], 11.5]);

  // wooden floors are planks: along the way, and a deck where they are wide
  let wood = 0; for (let i = 0; i < N; i += 5) if (group[i] === 'wood') wood += 5;
  if (wood > area * 3) {
    for (let i = 0; i + 1 < path.length && i < 3; i++) {
      const [ax, az] = path[i], [bx, bz] = path[i + 1], len = Math.hypot(bx - ax, bz - az);
      add('walkway', (ax + bx) / 2, (az + bz) / 2, 1, Math.atan2(bx - ax, bz - az), { len: round(Math.max(2, len)), w: 1.7 });
    }
  }

  for (const f of found.filter(f => f.g === 'wood').sort((a, b) => b.px - a.px).filter(f => pathDistance(path, f.x, f.z) > 3).slice(0, 3))
    add('deck', f.x, f.z, size(f.px, 6, .8, 1.15), Math.atan2(-f.x, 14) * .5, { w: round(2.4 + R(0, 1)), d: round(1.8 + R(0, .8)), h: .5 });

  // flames: small bright orange spots above the lower third
  const hot = new Uint8Array(N);
  for (let i = 0; i < W * Math.floor(H * .68); i++) { const r = rgba[i * 4], g = rgba[i * 4 + 1], b = rgba[i * 4 + 2]; hot[i] = r > 215 && g > 120 && b < 170 && r - b > 85 ? 1 : 0; }
  for (const q of patches(hot, W, H, Math.max(8, N / 40000)).filter(q => q.length < area * 1.5).sort((a, b) => b.length - a.length).slice(0, 4)) {
    const [x, z] = spot(median(q.map(i => i % W)), median(q.map(i => depth[i])));
    if (!items.some(i => (i.k === 'torch' || i.k === 'campfire') && Math.hypot(i.x - x, i.z - z) < 2.5)) add(q.length > area * .25 ? 'campfire' : 'torch', x, z, 1);
  }

  // dressing: what makes it a lived-in place
  for (const it of items.slice()) {
    if (it.k === 'longhouse' || it.k === 'hall' || it.k === 'adobe' || it.k === 'domeHouse') {
      const side = it.x < 0 ? 1 : -1;
      add(pal === 'sand' ? 'pots' : 'cargo', it.x + side * 2.3 * it.s, it.z + R(.6, 1.6), R(.75, .95));
      if (rnd() < .6 && pal !== 'snow') add('plants', it.x - side * 2.1 * it.s, it.z + R(1, 2), R(.6, .8), R(0, 6));
    }
  }
  if (!items.some(i => i.k === 'torch')) for (let i = 1; i < path.length && i < 3; i++) add('torch', path[i][0] + (i % 2 ? 1.4 : -1.4), path[i][1], 1);
  if (!items.some(i => i.k === 'campfire')) add('campfire', path[0][0] + 3.2, 5.5, .75);
  if (pal === 'sand' && houses.length) add('well', path[0][0] - 3, 3, 1);
  for (let i = 0; i < 5; i++) add('plants', R(-10, 10), R(-6, 10), R(.55, .8), R(0, 6));
  for (let i = 0; i < 3; i++) add('rocks', R(-11, 11), R(-7, 10), R(.35, .55), R(0, 6));
  // an island needs something at its back and sides even where the picture showed only sky
  if (items.filter(i => i.k === 'pine' || i.k === 'tree' || i.k === 'palm' || i.k === 'cliff').length < 6)
    for (let i = 0; i < 7; i++) { const a = Math.PI * (1.08 + i * .14); add(pal === 'sand' ? 'palm' : pal === 'green' ? 'tree' : 'pine', Math.cos(a) * R(9, 12), Math.sin(a) * R(9, 12), R(.75, 1.05), R(0, 6)); }

  if (pond) for (let i = 0; i < items.length; i++) if (items[i].k === 'boat') { items[i].x = pond.x; items[i].z = pond.z; }
  if (!pond && items.some(i => i.k === 'boat')) { const b = items.find(i => i.k === 'boat'); pond = { x: round(b.x), z: round(b.z), r: 3.4 }; }

  space(items, path, pond);
  return { v: 1, pal, items, path, pond };
}

export const pathDistance = (path, x, z) => { let d = 99; for (let i = 0; i + 1 < path.length; i++) { const [ax, az] = path[i], [bx, bz] = path[i + 1], t = Math.max(0, Math.min(1, ((x - ax) * (bx - ax) + (z - az) * (bz - az)) / ((bx - ax) ** 2 + (bz - az) ** 2 || 1))); d = Math.min(d, Math.hypot(x - ax - (bx - ax) * t, z - az - (bz - az) * t)); } return d; };

// push apart what overlaps, keep it on the island, off the way and out of the water
function space(items, path, pond) {
  const radius = it => PIECES[it.k][1] * it.s;
  const big = k => ['longhouse', 'hall', 'watchtower', 'adobe', 'domeHouse', 'spire', 'statue', 'cliff', 'stall'].includes(k);
  const flat = k => k === 'walkway' || k === 'deck';
  const weight = it => big(it.k) ? 4 : it.k === 'boat' ? 99 : 1;
  for (let pass = 0; pass < 60; pass++) {
    for (let i = 0; i < items.length; i++) {
      const a = items[i]; if (flat(a.k)) continue;
      for (let j = i + 1; j < items.length; j++) {
        const b = items[j]; if (flat(b.k)) continue;
        const dx = b.x - a.x, dz = b.z - a.z, d = Math.hypot(dx, dz) || .01, need = (radius(a) + radius(b)) * .85;
        if (d >= need) continue;
        const push = (need - d) * .5, wa = weight(a), wb = weight(b), ux = dx / d, uz = dz / d;
        a.x -= ux * push * wb / (wa + wb); a.z -= uz * push * wb / (wa + wb); b.x += ux * push * wa / (wa + wb); b.z += uz * push * wa / (wa + wb);
      }
    }
    for (const it of items) {
      if (flat(it.k)) continue;
      const clear = it.k === 'torch' ? 1.1 : it.k === 'plants' ? 1 : radius(it) + .7, off = pathDistance(path, it.x, it.z);
      if (off < clear && it.k !== 'arch') it.x += (it.x >= path[0][0] ? 1 : -1) * (clear - off) * .6;
      if (pond && it.k !== 'boat') { const dx = it.x - pond.x, dz = it.z - pond.z, d = Math.hypot(dx, dz) || .01, need = pond.r + radius(it) * .7; if (d < need) { it.x = pond.x + dx / d * need; it.z = pond.z + dz / d * need; } }
      const r = Math.hypot(it.x, it.z), limit = it.k === 'cliff' ? 12 : 13.4 - radius(it) * .5;
      if (r > limit) { it.x *= limit / r; it.z *= limit / r; }
    }
  }
  for (const it of items) { it.x = round(it.x); it.z = round(it.z); }
}
