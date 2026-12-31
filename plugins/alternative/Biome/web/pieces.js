// Scenery pieces for picture import: each is a THREE.Group standing on y=0, facing +z.
// makeKit(THREE, palette name, seed) -> { piece: fn(opts), animate: fn(seconds) for the flames, reseed: fn(n), drop: fn(group) }.

export const PALETTES = {
  green: { wall:0xcfb48a, wood:0x8a5a34, woodDark:0x4c2f1c, woodLight:0xab7c4a, roof:[0x9a4a32,0xb05a3a,0x86402c], stone:[0x8f8a7e,0xa49d8c,0x77736b], cap:0x6f8f3a,
           leaf:[0x47702e,0x5f8a34,0x7ca03e], pine:[0x1f4a32,0x2c5c38,0x3f7240], cloth:0xa8382c, trim:0xd8b25a, grass:0x7f9a3c, ground:0x647a34 },
  snow:  { wall:0x9a8f86, wood:0x6b4a36, woodDark:0x37261d, woodLight:0x8c684a, roof:[0x3f4c66,0x4b5a78,0x35405a], stone:[0x8b93a4,0xa3abbb,0x6f7689], cap:0xeef3fb,
           leaf:[0x4a6456,0x587464,0x688470], pine:[0x1d3b42,0x28505a,0x356670], cloth:0x2f5f8a, trim:0xb9d8ee, grass:0xbdb394, ground:0xd7deea },
  sand:  { wall:0xdcbc86, wood:0x9a6a3c, woodDark:0x5a3a20, woodLight:0xc0925a, roof:[0xb8683a,0xc87c46,0x9e5630], stone:[0xc49a6c,0xd4ad7c,0xa87f56], cap:0xe4c690,
           leaf:[0x6c7a34,0x86903e,0xa3a24a], pine:[0x4c5c2c,0x627034,0x78843c], cloth:0x1f7a78, trim:0xf0cc66, grass:0xc8a24e, ground:0xd0a868 },
  autumn:{ wall:0xbfa078, wood:0x7a4c2e, woodDark:0x42291a, woodLight:0x9c6c42, roof:[0x5a4a44,0x6c5a50,0x4a3c38], stone:[0x8c8780,0xa09a90,0x716c68], cap:0x9a7a2c,
           leaf:[0xb8561e,0xd08a22,0x99401c], pine:[0x2c4a30,0x3b5c36,0x53703a], cloth:0x2e6a52, trim:0xe0a840, grass:0xc58a30, ground:0x86702e },
};

export function makeKit(THREE, name = 'green', seed0 = 11) {
  const P = PALETTES[name];
  let seed = seed0;
  const rnd = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
  const R = (a, b) => a + rnd() * (b - a);
  const pick = a => a[(rnd() * a.length) | 0];
  const C = h => new THREE.Color(h);
  const shade = (h, a = .9, b = 1.1) => C(h).multiplyScalar(R(a, b));

  const mats = new Map();
  const mat = h => { const k = h.getHexString ? h.getHexString() : h.toString(16);
    if (!mats.has(k)) mats.set(k, new THREE.MeshStandardMaterial({ color: h, roughness: .92, flatShading: true })); return mats.get(k); };
  const faceted = new THREE.MeshStandardMaterial({ vertexColors: true, roughness: .95, flatShading: true });
  const glow = (h, i = 1.6) => new THREE.MeshStandardMaterial({ color: h, emissive: h, emissiveIntensity: i, flatShading: true });

  const kit = {};
  const G = () => new THREE.Group();
  const add = (p, geo, m, x = 0, y = 0, z = 0, rx = 0, ry = 0, rz = 0) => {
    const o = new THREE.Mesh(geo, m.isMaterial ? m : mat(m)); o.position.set(x, y, z); o.rotation.set(rx, ry, rz); o.castShadow = o.receiveShadow = true; p.add(o); return o; };
  const box = (p, w, h, d, col, x, y, z, rx, ry, rz) => add(p, new THREE.BoxGeometry(w, h, d), col, x, y, z, rx, ry, rz);
  const cyl = (p, r0, r1, h, col, x, y, z, seg = 7, rx, ry, rz) => add(p, new THREE.CylinderGeometry(r0, r1, h, seg), col, x, y, z, rx, ry, rz);
  // a beam between two points
  const beam = (p, a, b, r, col, seg = 5) => { const va = new THREE.Vector3(...a), vb = new THREE.Vector3(...b), d = vb.clone().sub(va), o = cyl(p, r, r, d.length(), col, 0, 0, 0, seg);
    o.position.copy(va).addScaledVector(d, .5); o.quaternion.setFromUnitVectors(new THREE.Vector3(0, 1, 0), d.normalize()); return o; };

  // a jittered solid, painted face by face; faces that look up can take the cap colour (moss, snow, sand)
  const hash = (x, y, z) => { const s = Math.sin(x * 127.1 + y * 311.7 + z * 74.7 + seed0) * 43758.5453; return s - Math.floor(s); };
  function lumpy(geo, jit, base, cap = null, capAt = .62, capShare = 1) {
    const g = geo.index ? geo.toNonIndexed() : geo, p = g.attributes.position, v = new THREE.Vector3();
    for (let i = 0; i < p.count; i++) { v.fromBufferAttribute(p, i); const k = [Math.round(v.x * 40), Math.round(v.y * 40), Math.round(v.z * 40)];
      v.x *= 1 + (hash(k[0], k[1], k[2]) - .5) * jit; v.y *= 1 + (hash(k[1], k[2], k[0]) - .5) * jit; v.z *= 1 + (hash(k[2], k[0], k[1]) - .5) * jit; p.setXYZ(i, v.x, v.y, v.z); }
    const col = [], a = new THREE.Vector3(), b = new THREE.Vector3(), c = new THREE.Vector3(), n = new THREE.Vector3();
    for (let i = 0; i < p.count; i += 3) { a.fromBufferAttribute(p, i); b.fromBufferAttribute(p, i + 1); c.fromBufferAttribute(p, i + 2);
      n.subVectors(c, b).cross(a.clone().sub(b)).normalize();
      const f = (cap !== null && n.y > capAt && (capShare >= 1 || rnd() < capShare)) ? shade(cap, .93, 1.07) : shade(Array.isArray(base) ? pick(base) : base, .9, 1.1);
      for (let j = 0; j < 3; j++) col.push(f.r, f.g, f.b); }
    g.setAttribute('color', new THREE.Float32BufferAttribute(col, 3)); g.computeVertexNormals(); return g;
  }
  const stone = (p, r, x, y, z, sx = 1, sy = .75, sz = 1, cap = P.cap) => { const geo = new THREE.IcosahedronGeometry(r, 1); geo.scale(sx, sy, sz);
    geo.rotateY(R(0, 6)); return add(p, lumpy(geo, .38, P.stone, cap), faceted, x, y, z); };

  const soft = (inner, outer) => { const c = document.createElement('canvas'); c.width = c.height = 64; const g = c.getContext('2d'), gr = g.createRadialGradient(32, 32, 1, 32, 32, 31);
    gr.addColorStop(0, inner); gr.addColorStop(1, outer); g.fillStyle = gr; g.fillRect(0, 0, 64, 64); const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace; return t; };
  const spark = t => new THREE.Sprite(new THREE.SpriteMaterial({ map: t, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending }));
  const hot = soft('rgba(255,238,180,1)', 'rgba(255,120,20,0)'), red = soft('rgba(255,120,30,.95)', 'rgba(200,40,0,0)'), halo = soft('rgba(255,160,70,.4)', 'rgba(255,100,30,0)');
  let flames = [];
  function flame(p, x, y, z, s = 1) {
    const tongues = Array.from({ length: 16 }, (_, i) => { const o = spark(i < 8 ? red : hot); p.add(o); return { o, k: i < 8 ? 1 : .6, ph: rnd(), dx: R(-1, 1), dz: R(-1, 1) }; });
    const glowing = spark(halo); glowing.position.set(x, y + .35 * s, z); glowing.scale.setScalar(1.7 * s); p.add(glowing);
    const light = new THREE.PointLight(0xff8a35, 9 * s, 7 * s, 1.6); light.position.set(x, y + .6 * s, z); p.add(light);
    flames.push({ p, x, y, z, s, tongues, light, ph: rnd() * 9 });
  }
  kit.reseed = n => { seed = n % 2147483646 + 1; };   // the same number draws the same piece again
  kit.drop = group => { flames = flames.filter(f => f.p !== group); };
  kit.animate = t => { for (const f of flames) { for (const q of f.tongues) { const u = (t * 1.5 + q.ph) % 1, w = (1 - u) * f.s * q.k;
        q.o.position.set(f.x + q.dx * .11 * w + Math.sin(t * 6 + q.ph * 9) * .05 * u * f.s, f.y + .04 * f.s + u * .72 * f.s * q.k, f.z + q.dz * .11 * w);
        q.o.scale.set((.12 + .34 * (1 - u)) * f.s * q.k, (.18 + .46 * (1 - u)) * f.s * q.k, 1); q.o.material.opacity = Math.min(1, u * 8) * (1 - u * u); }
      f.light.intensity = 9 * f.s * (1 + .16 * Math.sin(t * 11 + f.ph) + .1 * Math.sin(t * 23 + f.ph * 2)); } };

  // ---------- roofs: a saddle-shaped pitched roof laid in shingles
  function roof(p, w, d, rise, y0, sag = .28, over = .35) {
    const halfW = w / 2 + over, len = d + over * 2, rows = Math.max(5, Math.round(Math.hypot(halfW, rise) / .26)), cols = Math.max(5, Math.round(len / .3));
    const at = (t, u) => { const lift = sag * (2 * u - 1) ** 2;                       // ends of the ridge turn up
      return [halfW * t, y0 + rise * (1 - t) + lift * (1 - t * .5) - .12 * Math.sin(Math.PI * t), -len / 2 + u * len]; };
    for (const side of [-1, 1]) for (let r = 0; r < rows; r++) { const t = (r + .5) / rows, t2 = Math.min(1, t + .5 / rows), t1 = t - .5 / rows, col = pick(P.roof);
      for (let c = 0; c < cols; c++) { const u = (c + .5 + (r % 2) * .35) / cols; if (u > 1) continue;
        const a = at(t1, u), b = at(t2, u), slope = Math.atan2(a[1] - b[1], b[0] - a[0]), m = at(t, u);
        box(p, Math.hypot(b[0] - a[0], a[1] - b[1]) * 1.35, .07, len / cols * .92, shade(col, .85, 1.15), side * m[0], m[1] + .035 * (r % 2), m[2], 0, 0, -side * slope);
        if (name === 'snow' && r < 2) box(p, .34, .09, len / cols * 1.05, shade(P.cap, .96, 1.03), side * m[0], m[1] + .08, m[2], 0, 0, -side * slope); } }
    for (let i = 0; i < 10; i++) { const a = at(0, i / 10), b = at(0, (i + 1) / 10); beam(p, [0, a[1] + .06, a[2]], [0, b[1] + .06, b[2]], .09, P.woodDark); }
    for (const u of [0, 1]) for (const side of [-1, 1]) { let prev = at(0, u);                  // carved barge boards
      for (let i = 1; i <= 5; i++) { const n = at(i / 5, u); beam(p, [side * prev[0], prev[1], prev[2]], [side * n[0], n[1], n[2]], .085, P.woodDark); prev = n; }
      const tip = at(0, u); beam(p, [side * .02, tip[1], tip[2]], [side * -.42, tip[1] + .55, tip[2] + (u ? .12 : -.12)], .06, P.trim); }
  }
  function gable(p, w, h, rise, z, y0) { const s = new THREE.Shape(); s.moveTo(-w / 2, 0); s.lineTo(w / 2, 0); s.lineTo(0, rise); add(p, new THREE.ExtrudeGeometry(s, { depth: .08, bevelEnabled: false }), P.wall, 0, y0, z - .04); }
  function windowAt(p, x, y, z, s = 1) { box(p, .42 * s, .52 * s, .08, P.woodDark, x, y, z); add(p, new THREE.BoxGeometry(.3 * s, .4 * s, .04), glow(0xffbe5c, .9), x, y, z + .04);
    box(p, .03, .4 * s, .03, P.woodDark, x, y, z + .07); box(p, .3 * s, .03, .03, P.woodDark, x, y, z + .07); box(p, .55 * s, .07, .16, P.woodLight, x, y - .3 * s, z + .05); }
  function walls(p, w, h, d, y0) {
    for (const [z, k] of [[d / 2, 1], [-d / 2, -1]]) for (let x = -w / 2 + .13; x < w / 2; x += .26) box(p, .245, h, .1, shade(P.wall, .86, 1.08), x, y0 + h / 2, z - k * .03);
    for (const [x, k] of [[w / 2, 1], [-w / 2, -1]]) for (let z = -d / 2 + .13; z < d / 2; z += .26) box(p, .1, h, .245, shade(P.wall, .82, 1.02), x - k * .03, y0 + h / 2, z);
    for (const x of [-w / 2, w / 2]) for (const z of [-d / 2, d / 2]) box(p, .2, h + .1, .2, P.woodDark, x, y0 + h / 2, z);
    for (const y of [y0 + .06, y0 + h - .04]) { for (const z of [-d / 2, d / 2]) box(p, w + .24, .13, .14, P.woodDark, 0, y, z); for (const x of [-w / 2, w / 2]) box(p, .14, .13, d + .24, P.woodDark, x, y, 0); }
  }
  const footing = (p, w, d, h) => { for (let x = -w / 2; x <= w / 2 + .01; x += .42) for (const z of [-d / 2, d / 2]) stone(p, R(.2, .29), x, h * .4, z, 1.15, .8, 1, null);
    for (let z = -d / 2 + .42; z < d / 2; z += .42) for (const x of [-w / 2, w / 2]) stone(p, R(.2, .29), x, h * .4, z, 1, .8, 1.15, null); };

  // ---------- pieces
  kit.longhouse = ({ w = 2.6, d = 3.8, h = 1.5 } = {}) => { const p = G(); footing(p, w + .1, d + .1, .42); walls(p, w, h, d, .34);
    const y = .34 + h; gable(p, w, h, 1.55, d / 2, y); gable(p, w, h, 1.55, -d / 2, y); roof(p, w, d, 1.6, y - .06);
    box(p, .72, 1.1, .1, P.woodDark, 0, .89, d / 2 + .06); box(p, .56, .98, .1, P.woodLight, 0, .85, d / 2 + .09); add(p, new THREE.TorusGeometry(.05, .016, 5, 8), P.trim, .16, .85, d / 2 + .16);
    for (const x of [-.85, .85]) windowAt(p, x, 1.15, d / 2 + .05, .9); windowAt(p, 0, y + .5, d / 2 + .06, .7);
    for (const z of [-.9, .7]) { const s = G(); windowAt(s, 0, 0, 0, .85); s.position.set(w / 2 + .05, 1.15, z); s.rotation.y = Math.PI / 2; p.add(s); }
    for (let i = 0; i < 9; i++) box(p, .26, .14, .26, shade(pick(P.stone)), -w * .24, y + .3 + i * .14, -d * .22, 0, i % 2 * .2, 0);
    for (let i = 0; i < 2; i++) box(p, 1.1 - i * .2, .12, .3, pick(P.stone), 0, .26 - i * .13, d / 2 + .3 + i * .26);
    return p; };
  kit.hall = () => { const p = G(); footing(p, 3, 2.6, .5); walls(p, 2.9, 1.35, 2.5, .42); walls(p, 3.2, 1.1, 2.8, 1.8); gable(p, 3.2, 0, 1.7, 1.4, 2.9); gable(p, 3.2, 0, 1.7, -1.4, 2.9); roof(p, 3.2, 2.8, 1.75, 2.84, .42, .45);
    for (let x = -1.55; x <= 1.56; x += .31) box(p, .3, .08, .6, shade(P.woodLight), x, 1.76, 1.62); for (let x = -1.55; x <= 1.56; x += .39) cyl(p, .035, .035, .42, P.woodDark, x, 2.0, 1.88, 5); box(p, 3.25, .08, .09, P.woodDark, 0, 2.22, 1.88);
    for (const x of [-1.5, 1.5]) beam(p, [x, 1.2, 1.28], [x, 1.74, 1.85], .07, P.woodDark);
    box(p, .8, 1.15, .1, P.woodDark, 0, 1.0, 1.3); box(p, .64, 1.04, .1, P.woodLight, 0, .96, 1.33);
    for (const x of [-.98, .98]) { windowAt(p, x, 1.15, 1.3); windowAt(p, x, 2.35, 1.45); } windowAt(p, 0, 2.35, 1.45); windowAt(p, 0, 3.4, 1.46, .8); return p; };
  kit.watchtower = () => { const p = G();
    for (const sx of [-1, 1]) for (const sz of [-1, 1]) { beam(p, [sx * .9, 0, sz * .9], [sx * .66, 3, sz * .66], .11, P.woodDark, 6); stone(p, .26, sx * .92, .1, sz * .92, 1.2, .8, 1.2); }
    for (const y of [.5, 1.7]) for (const s of [-1, 1]) { const a = .9 - y * .08, b = .9 - (y + 1.1) * .08; beam(p, [-a, y, s * a], [b, y + 1.1, s * b], .045, P.wood); beam(p, [s * a, y, a], [s * b, y + 1.1, -b], .045, P.wood); }
    for (let x = -.95; x <= .96; x += .24) box(p, .23, .1, 2, shade(P.woodLight, .85, 1.1), x, 3.03, 0);
    for (const s of [-1, 1]) for (let t = -.95; t <= .96; t += .38) { cyl(p, .035, .035, .5, P.woodDark, t, 3.33, s * .97, 5); cyl(p, .035, .035, .5, P.woodDark, s * .97, 3.33, t, 5); }
    for (const s of [-1, 1]) { box(p, 2.05, .09, .1, P.woodDark, 0, 3.6, s * .97); box(p, .1, .09, 2.05, P.woodDark, s * .97, 3.6, 0); }
    for (const sx of [-1, 1]) for (const sz of [-1, 1]) cyl(p, .07, .07, 1.3, P.woodDark, sx * .72, 3.7, sz * .72);
    gable(p, 1.6, 0, .9, .74, 4.3); gable(p, 1.6, 0, .9, -.74, 4.3); roof(p, 1.6, 1.5, .95, 4.26, .3, .35);
    for (let y = .25; y < 3; y += .3) box(p, .5, .06, .06, P.wood, 0, y, 1.02 - y * .08); for (const x of [-.27, .27]) beam(p, [x, 0, 1.04], [x, 3, .8], .04, P.woodDark);
    flame(p, .72, 3.6, .97, .55); return p; };
  kit.wheel = () => { const p = G(), w = G(); w.position.set(0, 1.75, .25); p.add(w);
    for (const z of [-.3, .3]) { for (const r of [1.55, 1.2]) add(w, new THREE.TorusGeometry(r, .075, 5, 20), P.woodDark, 0, 0, z);
      for (let i = 0; i < 10; i++) { const a = i / 10 * 6.283; beam(w, [0, 0, z], [Math.cos(a) * 1.55, Math.sin(a) * 1.55, z], .055, P.wood); } }
    for (let i = 0; i < 18; i++) { const a = i / 18 * 6.283; box(w, .5, .07, .72, shade(P.woodLight, .8, 1.1), Math.cos(a) * 1.48, Math.sin(a) * 1.48, 0, 0, 0, a); }
    cyl(p, .14, .14, 1.3, P.woodDark, 0, 1.75, .25, 8, Math.PI / 2);
    for (const z of [-.45, .9]) { beam(p, [-.7, 0, z], [0, 1.75, z], .1, P.woodDark, 6); beam(p, [.7, 0, z], [0, 1.75, z], .1, P.woodDark, 6); }
    for (const s of [-1, 1]) for (let x = -1.7; x < 1.8; x += .42) stone(p, R(.24, .32), x, .08, s * .8 + .25, 1.1, .7, 1);
    add(p, new THREE.BoxGeometry(3.4, .08, 1.1), new THREE.MeshStandardMaterial({ color: 0x3f7f96, roughness: .15, metalness: .2 }), 0, .1, .25);
    for (let i = 0; i < 14; i++) add(p, new THREE.IcosahedronGeometry(R(.04, .1), 0), glow(0xdff6ff, .35), R(-.9, .9), R(.15, .35), R(0, .6)); return p; };
  kit.deck = ({ w = 3.2, d = 2.4, h = 1.1 } = {}) => { const p = G();
    for (let x = -w / 2 + .14; x < w / 2; x += .28) box(p, .26, .11, d + R(-.08, .12), shade(P.woodLight, .8, 1.12), x, h, R(-.03, .03));
    for (const z of [-d / 2 + .15, d / 2 - .15]) { box(p, w, .16, .14, P.woodDark, 0, h - .13, z); for (let x = -w / 2 + .15; x <= w / 2; x += (w - .3) / 3) { cyl(p, .1, .12, h, P.woodDark, x, h / 2, z); stone(p, .2, x, .05, z); }
      beam(p, [-w / 2 + .15, .15, z], [-w / 2 + .15 + (w - .3) / 3, h - .2, z], .045, P.wood); beam(p, [w / 2 - .15, .15, z], [w / 2 - .15 - (w - .3) / 3, h - .2, z], .045, P.wood); }
    const posts = []; for (let x = -w / 2 + .08; x <= w / 2; x += (w - .16) / 5) posts.push([x, -d / 2 + .06]); for (let z = -d / 2 + .5; z <= d / 2; z += .55) posts.push([-w / 2 + .08, z]);
    for (const [x, z] of posts) { cyl(p, .055, .06, .7, P.woodDark, x, h + .38, z, 6); add(p, new THREE.OctahedronGeometry(.09), P.trim, x, h + .78, z); }
    box(p, w, .08, .08, P.wood, 0, h + .66, -d / 2 + .06); box(p, .08, .08, d, P.wood, -w / 2 + .08, h + .66, 0);
    const n = Math.round(h / .22); for (let i = 0; i < n; i++) box(p, .9, .08, .28, shade(P.wood), w / 2 - .7, h - (i + 1) * h / (n + 1), d / 2 + .14 + i * .24);
    return p; };
  kit.walkway = ({ len = 4, w = 1.5 } = {}) => { const p = G(); for (let z = -len / 2; z < len / 2; z += .24) box(p, w + R(-.1, .15), .09, .215, shade(P.woodLight, .72, 1.12), R(-.05, .05), .1 + R(-.015, .015), z, 0, R(-.05, .05), R(-.02, .02));
    for (const x of [-w / 2, w / 2]) { box(p, .12, .1, len, P.woodDark, x, .04, 0);
      for (let z = -len / 2; z <= len / 2 + .01; z += len / 3) { cyl(p, .07, .085, .7, P.woodDark, x * 1.15, .35, z, 6); add(p, new THREE.TorusGeometry(.085, .025, 5, 8), P.trim, x * 1.15, .6, z, Math.PI / 2);
        if (z < len / 2 - .1) { const z1 = z + len / 3; beam(p, [x * 1.15, .62, z], [x * 1.15, .46, (z + z1) / 2], .02, 0xc7a66a); beam(p, [x * 1.15, .46, (z + z1) / 2], [x * 1.15, .62, z1], .02, 0xc7a66a); } } }
    return p; };
  kit.boat = () => { const p = G();
    const ring = (y, sx, sz) => Array.from({ length: 17 }, (_, i) => { const u = i / 16 * 2 - 1; return [Math.max(0, 1 - Math.abs(u) ** 2.4) * sx, y + Math.abs(u) ** 3 * .45 * (y > .1 ? 1 : .5), u * sz]; });
    const rows = [ring(.08, .2, 1.4), ring(.26, .62, 1.72), ring(.48, .82, 1.92), ring(.72, .9, 2.1)];
    for (const s of [-1, 1]) { rows.forEach((row, k) => { for (let i = 0; i < 16; i++) { const a = row[i], b = row[i + 1]; beam(p, [s * a[0], a[1], a[2]], [s * b[0], b[1], b[2]], k === 3 ? .075 : .13, k === 3 ? P.woodDark : k === 2 ? P.cloth : shade(P.wood, .85, 1.1), 5); } });
      for (let i = 2; i < 15; i += 3) rows.slice(0, 3).forEach((row, k) => beam(p, [s * row[i][0], row[i][1], row[i][2]], [s * rows[k + 1][i][0], rows[k + 1][i][1], rows[k + 1][i][2]], .09, P.wood)); }
    for (let z = -1.3; z <= 1.31; z += .22) box(p, 1.1 * (1 - (z / 1.9) ** 2), .07, .2, shade(P.woodLight, .75, 1.05), 0, .2, z);
    for (const z of [-.75, .15, .95]) box(p, 1.55 * (1 - (z / 2.2) ** 2), .09, .28, P.woodLight, 0, .55, z);
    for (const k of [-1, 1]) { beam(p, [0, .5, k * 2.0], [0, 1.5, k * 2.3], .09, P.woodDark); add(p, new THREE.OctahedronGeometry(.16), P.trim, 0, 1.6, k * 2.33); beam(p, [k * .8, .75, -.2], [k * 1.75, .25, .9], .035, P.woodLight); box(p, .28, .04, .6, P.woodLight, k * 1.82, .2, 1.0, 0, k * .7, 0); }
    p.rotation.z = .05; return p; };
  kit.statue = () => { const p = G(), s = [0x8f9a94, 0xa3ada5, 0x7b8780], robe = [0x3f7266, 0x4c8274, 0x335f57];
    for (let i = 0; i < 16; i++) { const a = i / 16 * 6.283; stone(p, R(.42, .62), Math.cos(a) * 1.25, .22, Math.sin(a) * 1.25, 1, .85, 1); }
    add(p, lumpy(new THREE.CylinderGeometry(1.05, 1.3, .7, 10, 2), .08, P.stone, P.cap), faceted, 0, .75, 0); add(p, lumpy(new THREE.CylinderGeometry(.85, .95, .3, 10), .03, P.stone, P.cap), faceted, 0, 1.25, 0);
    add(p, lumpy(new THREE.CylinderGeometry(.46, .82, 2.5, 12, 6, true), .11, robe), faceted, 0, 2.65, 0);
    for (let i = 0; i < 11; i++) { const a = i / 11 * 6.283; beam(p, [Math.sin(a) * .48, 3.6, Math.cos(a) * .48], [Math.sin(a) * .86, 1.42, Math.cos(a) * .86], .05, shade(robe[2], .8, 1)); }
    for (const [y, r] of [[1.5, .84], [3.0, .6]]) add(p, new THREE.TorusGeometry(r, .05, 5, 20), P.trim, 0, y, 0, Math.PI / 2);
    add(p, lumpy(new THREE.CylinderGeometry(.62, .5, .8, 9, 2), .08, robe), faceted, 0, 4.25, 0);
    for (const k of [-1, 1]) { add(p, lumpy(new THREE.IcosahedronGeometry(.3, 1), .2, s), faceted, k * .66, 4.5, 0); beam(p, [k * .68, 4.45, 0], [k * .72, 3.55, .22], .17, shade(robe[0]), 7); beam(p, [k * .72, 3.55, .22], [k * .14, 3.4, .66], .13, shade(robe[1]), 7); add(p, new THREE.IcosahedronGeometry(.13, 0), s[1], k * .09, 3.4, .68); }
    add(p, lumpy(new THREE.IcosahedronGeometry(.36, 1), .1, [0xc2b7a4, 0xb3a794]), faceted, 0, 4.95, .02);
    add(p, lumpy(new THREE.ConeGeometry(.27, .66, 7, 2), .25, s), faceted, 0, 4.6, .24, Math.PI, 0, 0);
    box(p, .09, .1, .08, 0x9a8f7e, 0, 4.95, .37); for (const k of [-.12, .12]) { box(p, .1, .035, .05, 0x55605c, k, 5.04, .34); }
    add(p, new THREE.SphereGeometry(.4, 9, 6, 0, 6.283, 0, 1.25), s[2], 0, 4.99, -.06, -.3);
    add(p, new THREE.TorusGeometry(.34, .045, 5, 16), P.trim, 0, 5.18, 0, Math.PI / 2 - .1); for (let i = 0; i < 7; i++) { const a = i / 7 * 6.283; add(p, new THREE.ConeGeometry(.05, .2, 4), P.trim, Math.sin(a) * .34, 5.29, Math.cos(a) * .34); }
    beam(p, [0, 3.55, .7], [0, 1.45, .78], .06, 0xc9d2da, 4); box(p, .6, .09, .12, P.trim, 0, 3.58, .7); return p; };
  kit.rocks = ({ n = 7, s = 1 } = {}) => { const p = G(); stone(p, .85 * s, 0, .42 * s, 0, 1.1, .85, 1); for (let i = 1; i < n; i++) { const a = i / (n - 1) * 6.283 + R(-.4, .4), r = R(.3, .55) * s; stone(p, r, Math.cos(a) * R(.75, 1.2) * s, r * .45, Math.sin(a) * R(.6, 1) * s); }
    for (let i = 0; i < 9; i++) stone(p, R(.07, .15) * s, R(-1.6, 1.6) * s, .05, R(-1.3, 1.3) * s); tufts(p, 10, 1.7 * s); return p; };
  kit.cliff = () => { const p = G(); for (let i = 0; i < 6; i++) { const x = -2.5 + i + R(-.3, .3), h = R(1.8, 3.6) * (1 - Math.abs(i - 2.5) * .12);
      add(p, lumpy(new THREE.CylinderGeometry(R(.45, .7), R(.75, 1), h, 7, 4), .26, P.stone, P.cap), faceted, x, h / 2 - .1, R(-.35, .35));
      if (rnd() < .7) { const t = kit.pine({ s: R(.35, .55) }); t.position.set(x, h - .2, 0); p.add(t); } }
    for (let i = 0; i < 12; i++) stone(p, R(.18, .45), R(-3, 3), .12, R(.5, 1.3)); return p; };
  kit.pine = ({ s = 1 } = {}) => { const p = G(); cyl(p, .1 * s, .19 * s, 1.1 * s, P.woodDark, 0, .55 * s, 0, 7);
    for (let i = 0; i < 6; i++) add(p, lumpy(new THREE.ConeGeometry((1.2 - i * .16) * s, (1.05 - i * .07) * s, 11, 2), .22, P.pine[Math.min(2, i >> 1)]), faceted, R(-.04, .04), (1.05 + i * .46) * s, R(-.04, .04));
    if (name === 'snow') for (let i = 0; i < 6; i++) { const r = (1.2 - i * .16) * s, h = (1.05 - i * .07) * s;          // a band of snow along each tier's rim
      add(p, lumpy(new THREE.CylinderGeometry(r * .68, r * 1.04, h * .28, 11, 1, true), .14, P.cap), faceted, 0, (1.05 + i * .46) * s - h * .3, 0); }
    return p; };
  kit.tree = ({ s = 1 } = {}) => { const p = G(); beam(p, [0, 0, 0], [.08 * s, 1.3 * s, 0], .17 * s, P.woodDark, 7);
    const crowns = [[0, 2.35, 0, .85], [-.75, 1.95, .2, .6], [.8, 2.05, -.15, .65], [.25, 2.9, .1, .55], [-.35, 2.6, -.5, .55], [.3, 2.0, .65, .5]];
    for (const [x, y, z, r] of crowns) { beam(p, [.06 * s, 1.1 * s, 0], [x * s * .8, y * s * .9, z * s * .8], .055 * s, P.woodDark);
      add(p, lumpy(new THREE.IcosahedronGeometry(r * s, 1), .34, pick(P.leaf)), faceted, x * s, y * s, z * s);
      if (name === 'snow') { const g = new THREE.SphereGeometry(r * s * .92, 9, 3, 0, 6.283, 0, .85); add(p, lumpy(g, .2, P.cap), faceted, x * s, y * s + r * s * .2, z * s); } }
    for (let i = 0; i < 4; i++) beam(p, [0, .25 * s, 0], [Math.cos(i * 1.7) * .4 * s, 0, Math.sin(i * 1.7) * .4 * s], .07 * s, P.woodDark); return p; };
  kit.deadTree = () => { const p = G(), bark = 0x4a3c34; const limb = (a, dir, len, r, depth) => { const b = [a[0] + dir[0] * len, a[1] + dir[1] * len, a[2] + dir[2] * len]; beam(p, a, b, r, bark, 6);
      if (depth) for (let i = 0; i < 3; i++) limb(b, [dir[0] + R(-.8, .8), dir[1] + R(-.2, .5), dir[2] + R(-.8, .8)].map((v, _, q) => v / Math.hypot(...q)), len * R(.55, .75), r * .55, depth - 1); };
    limb([0, 0, 0], [.1, .99, 0], 1.4, .2, 3); for (let i = 0; i < 4; i++) beam(p, [0, .25, 0], [Math.cos(i * 1.6) * .55, 0, Math.sin(i * 1.6) * .55], .08, bark); return p; };
  function tufts(p, n, r) { for (let i = 0; i < n; i++) { const x = R(-r, r), z = R(-r, r); for (let j = 0; j < 7; j++) add(p, new THREE.ConeGeometry(.03, R(.2, .45), 3), shade(P.grass, .8, 1.25), x + R(-.12, .12), .14, z + R(-.12, .12), R(-.35, .35), 0, R(-.35, .35)); } }
  kit.plants = () => { const p = G(); tufts(p, 16, 1.1); for (let i = 0; i < 4; i++) add(p, lumpy(new THREE.IcosahedronGeometry(R(.22, .38), 1), .4, pick(P.leaf), name === 'snow' ? P.cap : null), faceted, R(-.9, .9), .2, R(-.8, .8));
    for (let i = 0; i < 14; i++) { const x = R(-1.1, 1.1), z = R(-1, 1); cyl(p, .012, .012, .25, P.leaf[0], x, .12, z, 4); add(p, new THREE.OctahedronGeometry(.055), pick([P.trim, 0xf0ece0, P.cloth]), x, .27, z); } return p; };
  kit.torch = () => { const p = G(); for (let i = 0; i < 6; i++) stone(p, R(.11, .17), Math.cos(i) * .22, .05, Math.sin(i) * .22); cyl(p, .07, .1, 1.7, P.woodDark, 0, .85, 0, 6);
    cyl(p, .2, .12, .24, 0x35302c, 0, 1.78, 0, 8); for (const y of [.5, 1.35]) add(p, new THREE.TorusGeometry(.095, .025, 5, 8), 0x35302c, 0, y, 0, Math.PI / 2); flame(p, 0, 1.88, 0, .95); return p; };
  kit.campfire = () => { const p = G(); for (let i = 0; i < 11; i++) { const a = i / 11 * 6.283; stone(p, R(.17, .24), Math.cos(a) * .72, .1, Math.sin(a) * .72, 1, .8, 1, null); }
    for (let i = 0; i < 6; i++) { const a = i / 6 * 6.283; beam(p, [Math.cos(a) * .55, .08, Math.sin(a) * .55], [0, .6, 0], .075, P.woodDark, 6); }
    flame(p, 0, .2, 0, 1.5); for (const [x, z, ry] of [[1.5, .2, 1.5], [-.3, 1.45, .2]]) { cyl(p, .2, .2, 1.3, P.wood, x, .2, z, 9, Math.PI / 2, 0, ry); } return p; };
  const barrel = (p, x, z, s = 1) => { add(p, new THREE.LatheGeometry([[0, 0], [.24, 0], [.3, .2], [.31, .34], [.29, .5], [.24, .68], [0, .68]].map(q => new THREE.Vector2(q[0] * s, q[1] * s)), 11), shade(P.wood), x, 0, z);
    for (const y of [.1, .34, .58]) add(p, new THREE.TorusGeometry((y === .34 ? .312 : .275) * s, .022 * s, 4, 14), 0x45403a, x, y * s, z, Math.PI / 2); cyl(p, .2 * s, .2 * s, .03, P.woodLight, x, .69 * s, z, 11); };
  const crate = (p, x, y, z, s, ry) => { const c = G(); c.position.set(x, y, z); c.rotation.y = ry; p.add(c); box(c, s, s, s, shade(P.woodLight), 0, s / 2, 0);
    for (const k of [-1, 1]) for (const j of [-1, 1]) { box(c, s * .1, s * 1.04, s * .1, P.woodDark, k * s * .47, s / 2, j * s * .47); box(c, s * 1.04, s * .1, s * .1, P.woodDark, 0, s / 2 + k * s * .47, j * s * .47); box(c, s * .1, s * .1, s * 1.04, P.woodDark, k * s * .47, s / 2 + j * s * .47, 0); }
    beam(c, [-s * .42, s * .08, s * .51], [s * .42, s * .92, s * .51], s * .035, P.woodDark, 4); };
  kit.cargo = () => { const p = G(); barrel(p, -.65, .1); barrel(p, -.15, -.35, .85); barrel(p, -.2, .35, .7); crate(p, .5, 0, -.1, .66, .2); crate(p, .55, .66, -.1, .46, .65); crate(p, .75, 0, .6, .45, -.4);
    for (const [x, z] of [[-.7, .75], [-.35, .85]]) add(p, lumpy(new THREE.IcosahedronGeometry(.22, 1), .2, [0xbda06a, 0xa88c58]), faceted, x, .18, z); return p; };
  kit.banner = () => { const p = G(); cyl(p, .07, .09, 2.8, P.woodDark, 0, 1.4, 0, 6); stone(p, .24, 0, .08, 0); beam(p, [-.1, 2.66, 0], [.95, 2.66, 0], .045, P.woodDark); add(p, new THREE.OctahedronGeometry(.12), P.trim, 0, 2.9, 0);
    const s = new THREE.Shape(); s.moveTo(0, 0); s.lineTo(.78, 0); s.lineTo(.78, -1.35); s.lineTo(.39, -1.05); s.lineTo(0, -1.35); add(p, new THREE.ExtrudeGeometry(s, { depth: .04, bevelEnabled: false }), P.cloth, .12, 2.62, -.02);
    add(p, new THREE.OctahedronGeometry(.17), P.trim, .51, 2.1, .03).scale.set(1, 1.3, .2); box(p, .78, .07, .06, P.trim, .51, 2.52, 0); return p; };
  kit.fence = ({ len = 3 } = {}) => { const p = G(); for (let x = -len / 2; x <= len / 2 + .01; x += len / 6) { cyl(p, .06, .08, R(.7, .85), P.woodDark, x, .38, 0, 5, 0, 0, R(-.07, .07)); add(p, new THREE.ConeGeometry(.08, .14, 5), P.wood, x, .84, 0); }
    for (const y of [.3, .6]) beam(p, [-len / 2, y + R(-.04, .04), .05], [len / 2, y + R(-.04, .04), .05], .04, P.wood); return p; };
  kit.stall = () => { const p = G(); box(p, 1.7, .12, .8, P.woodLight, 0, .75, 0); box(p, 1.7, .5, .06, P.wood, 0, .42, .38);
    for (const x of [-.8, .8]) { cyl(p, .05, .06, 1.75, P.woodDark, x, .87, .35, 6); cyl(p, .05, .06, 2, P.woodDark, x, 1, -.35, 6); }
    for (let i = 0; i < 8; i++) box(p, .23, .05, 1.15, i % 2 ? P.cloth : 0xe8dcc0, -.805 + i * .23, 1.86, .02, .24, 0, 0);
    for (let i = 0; i < 24; i++) add(p, new THREE.IcosahedronGeometry(R(.07, .1), 0), pick([0xd8502c, 0xe8a830, 0x7a9c34, 0x8a3a5c]), R(-.72, .72), .87, R(-.25, .25)); barrel(p, 1.15, .1, .8); crate(p, -1.15, 0, .1, .45, .3); return p; };
  kit.runestone = () => { const p = G(); add(p, lumpy(new THREE.CylinderGeometry(.36, .55, 2, 6, 4), .14, P.stone, P.cap), faceted, 0, .98, 0, 0, 0, .06);
    for (let i = 0; i < 5; i++) box(p, R(.1, .26), .05, .04, glow(0x6fd8ff, 1.5), R(-.08, .08) - .05, .55 + i * .27, .55 - i * .035, 0, 0, R(-.7, .7));
    for (let i = 0; i < 8; i++) stone(p, R(.12, .24), Math.cos(i * .8) * .75, .06, Math.sin(i * .8) * .75); tufts(p, 8, 1); return p; };
  // ---------- desert pieces
  const plaster = (p, w, h, d, x, y, z, ry = 0) => { const geo = new THREE.BoxGeometry(w, h, d, Math.ceil(w * 2), Math.ceil(h * 2), Math.ceil(d * 2)); return add(p, lumpy(geo, .012, P.wall), faceted, x, y, z, 0, ry); };
  const parapet = (p, w, d, x, y, z) => { for (const k of [-1, 1]) { plaster(p, w + .12, .22, .16, x, y, z + k * d / 2); plaster(p, .16, .22, d, x + k * w / 2, y, z); }
    for (let t = -w / 2 + .15; t <= w / 2; t += .42) for (const k of [-1, 1]) plaster(p, .2, .16, .18, x + t, y + .18, z + k * d / 2); };
  const beams = (p, w, x, y, z) => { for (let t = -w / 2 + .25; t < w / 2 - .1; t += .42) cyl(p, .055, .055, .34, P.woodDark, x + t, y, z + .1, 6, Math.PI / 2); };
  const archDoor = (p, x, y, z, s = 1) => { box(p, .56 * s, .72 * s, .08, P.woodDark, x, y + .36 * s, z); add(p, new THREE.CylinderGeometry(.28 * s, .28 * s, .08, 12, 1, false, Math.PI / 2, Math.PI), P.woodDark, x, y + .72 * s, z, Math.PI / 2);
    box(p, .42 * s, .68 * s, .1, P.woodLight, x, y + .34 * s, z + .01); add(p, new THREE.TorusGeometry(.33 * s, .05, 5, 12, Math.PI), P.trim, x, y + .72 * s, z + .05); };
  const awning = (p, x, y, z, w) => { for (let i = 0; i < 6; i++) box(p, w / 6, .045, .8, i % 2 ? P.cloth : 0xf0e2c0, x - w / 2 + (i + .5) * w / 6, y, z + .38, .3); for (const k of [-1, 1]) cyl(p, .03, .03, y - .12, P.woodDark, x + k * w / 2, (y - .12) / 2, z + .72, 5); };
  kit.adobe = () => { const p = G(); plaster(p, 2.8, 1.5, 2.3, 0, .75, 0); parapet(p, 2.8, 2.3, 0, 1.6, 0); plaster(p, 1.5, 1.15, 1.4, -.55, 2.08, -.35); parapet(p, 1.5, 1.4, -.55, 2.75, -.35);
    beams(p, 2.8, 0, 1.28, 1.15); beams(p, 1.5, -.55, 2.42, .35); archDoor(p, -.5, 0, 1.18); awning(p, -.5, 1.22, 1.12, 1.1); windowAt(p, .75, .9, 1.17, .8); windowAt(p, -.55, 2.1, .37, .75);
    for (let i = 0; i < 8; i++) box(p, .6, .07, .2, shade(P.woodLight), 1.66, .2 + i * .19, .75 - i * .2); return p; };
  kit.domeHouse = () => { const p = G(); plaster(p, 2.2, 1.35, 2.2, 0, .68, 0); parapet(p, 2.2, 2.2, 0, 1.44, 0);
    add(p, lumpy(new THREE.SphereGeometry(.86, 14, 7, 0, 6.283, 0, Math.PI / 2), .012, P.roof), faceted, 0, 1.45, 0); cyl(p, .9, .9, .14, P.trim, 0, 1.46, 0, 14); cyl(p, .03, .03, .4, P.woodDark, 0, 2.46, 0, 5); add(p, new THREE.OctahedronGeometry(.12), P.trim, 0, 2.72, 0);
    archDoor(p, 0, 0, 1.13, 1.1); for (const x of [-.72, .72]) { windowAt(p, x, .85, 1.12, .7); add(p, new THREE.TorusGeometry(.18, .04, 5, 10, Math.PI), P.trim, x, 1.04, 1.16); } return p; };
  kit.spire = () => { const p = G(); add(p, lumpy(new THREE.CylinderGeometry(.62, .82, 3, 10, 5), .025, P.wall), faceted, 0, 1.5, 0); for (const y of [1.1, 2.2]) cyl(p, .78 - y * .05, .78 - y * .05, .1, P.trim, 0, y, 0, 10);
    cyl(p, .92, .7, .28, P.stone[1], 0, 3.12, 0, 10); for (let i = 0; i < 8; i++) { const a = i / 8 * 6.283; cyl(p, .05, .05, .7, P.woodDark, Math.sin(a) * .68, 3.6, Math.cos(a) * .68, 5); }
    add(p, lumpy(new THREE.SphereGeometry(.8, 12, 6, 0, 6.283, 0, Math.PI / 2), .012, P.roof), faceted, 0, 3.95, 0); add(p, new THREE.ConeGeometry(.08, .6, 6), P.trim, 0, 4.98, 0); archDoor(p, 0, 0, .83, .9); windowAt(p, 0, 1.65, .74, .7); flame(p, 0, 3.3, 0, .8); return p; };
  kit.arch = () => { const p = G(); for (const k of [-1, 1]) { for (let i = 0; i < 6; i++) add(p, lumpy(new THREE.BoxGeometry(.75 - i % 2 * .06, .4, .75, 2, 2, 2), .09, P.stone), faceted, k * 1.15, .2 + i * .4, 0, 0, R(-.08, .08)); }
    for (let i = 0; i <= 8; i++) { const a = i / 8 * Math.PI; add(p, lumpy(new THREE.BoxGeometry(.56, .46, .72, 2, 2, 2), .09, P.stone), faceted, Math.cos(a) * 1.15, 2.42 + Math.sin(a) * .98, 0, 0, 0, a - Math.PI / 2); }
    for (let i = 0; i < 9; i++) stone(p, R(.12, .3), R(-2, 2), .1, R(-.8, .8), 1, .7, 1, null); return p; };
  kit.palm = ({ s = 1 } = {}) => { const p = G(); let at = [0, 0, 0]; const lean = R(.05, .12);
    for (let i = 0; i < 9; i++) { const b = [at[0] + lean * s * i * .28, at[1] + .34 * s, at[2]]; beam(p, at, b, (.17 - i * .008) * s, i % 2 ? P.wood : P.woodLight, 7); add(p, new THREE.TorusGeometry((.17 - i * .008) * s, .025 * s, 4, 8), P.woodDark, b[0], b[1], b[2], Math.PI / 2); at = b; }
    for (let i = 0; i < 9; i++) { const a = i / 9 * 6.283 + R(-.2, .2), col = shade(pick([0x3f8a3a, 0x58a040, 0x7ab044]), .85, 1.1), len = R(1.6, 2.0) * s, v = [], dx = Math.cos(a), dz = Math.sin(a);
      const pt = (u, side) => { const r = u * len, w = Math.sin(Math.PI * Math.min(1, u * .9 + .06)) * .36 * s * (side ? 1 - .28 * (Math.round(u * 8) % 2) : 0);
        return [at[0] + dx * r - dz * w * side, at[1] + .75 * s * u - 1.15 * s * u * u - (side ? .13 * s : 0), at[2] + dz * r + dx * w * side]; };
      for (let k = 0; k < 8; k++) for (const side of [-1, 1]) { const m0 = pt(k / 8, 0), m1 = pt((k + 1) / 8, 0), e0 = pt(k / 8, side), e1 = pt((k + 1) / 8, side); v.push(...m0, ...e0, ...m1, ...m1, ...e0, ...e1); }
      const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(v, 3)); g.computeVertexNormals();
      add(p, g, new THREE.MeshStandardMaterial({ color: col, roughness: .9, flatShading: true, side: THREE.DoubleSide })); beam(p, at, pt(.5, 0), .025 * s, P.pine[0], 4); }
    for (let i = 0; i < 4; i++) add(p, new THREE.IcosahedronGeometry(.11 * s, 0), 0x8a5a2a, at[0] + Math.cos(i * 1.6) * .14 * s, at[1] - .1 * s, at[2] + Math.sin(i * 1.6) * .14 * s); return p; };
  kit.cactus = () => { const p = G(), green = 0x4f7f4a; const arm = (a, b, r) => { beam(p, a, b, r, shade(green), 8); add(p, new THREE.IcosahedronGeometry(r, 1), green, ...b); };
    arm([0, 0, 0], [0, 1.9, 0], .26); arm([0, .8, 0], [.62, .95, 0], .15); arm([.62, .95, 0], [.64, 1.6, 0], .15); arm([0, 1.1, 0], [-.55, 1.2, .05], .13); arm([-.55, 1.2, .05], [-.57, 1.75, .05], .13);
    for (const [x, y] of [[0, 2.14], [.64, 1.78]]) add(p, new THREE.OctahedronGeometry(.09), 0xe0568a, x, y, 0); for (let i = 0; i < 5; i++) stone(p, R(.1, .2), Math.cos(i * 1.3) * .6, .05, Math.sin(i * 1.3) * .5, 1, .7, 1, null); return p; };
  const pot = (p, x, z, s, col) => { add(p, new THREE.LatheGeometry([[0, 0], [.16, 0], [.3, .18], [.3, .34], [.17, .5], [.12, .6], [.18, .66], [.14, .68]].map(q => new THREE.Vector2(q[0] * s, q[1] * s)), 12), shade(col), x, 0, z); add(p, new THREE.TorusGeometry(.29 * s, .022 * s, 4, 14), P.trim, x, .28 * s, z, Math.PI / 2); };
  kit.pots = () => { const p = G(); box(p, 1.7, .04, 1.1, P.cloth, 0, .03, 0); for (const x of [-.82, .82]) box(p, .06, .05, 1.14, P.trim, x, .04, 0);
    for (const [x, z, s, c] of [[-.5, -.15, 1.15, 0xb45a32], [.05, -.3, .9, 0xc97840], [.5, -.05, 1.3, 0x9a4a30], [-.15, .25, .7, 0xd09050], [.3, .35, .6, 0x2f7a76]]) pot(p, x, z, s, c); return p; };
  kit.well = () => { const p = G(); for (let r = 0; r < 3; r++) for (let i = 0; i < 12; i++) { const a = (i + r * .5) / 12 * 6.283; add(p, lumpy(new THREE.BoxGeometry(.34, .2, .22), .1, P.stone), faceted, Math.sin(a) * .66, .11 + r * .2, Math.cos(a) * .66, 0, a); }
    cyl(p, .58, .58, .05, 0x2f6f8a, 0, .42, 0, 16); for (const k of [-1, 1]) cyl(p, .06, .07, 1.5, P.woodDark, k * .72, .75, 0, 6); cyl(p, .05, .05, 1.6, P.wood, 0, 1.3, 0, 7, 0, 0, Math.PI / 2);
    for (let i = 0; i < 7; i++) box(p, 1.9, .05, .17, i % 2 ? P.cloth : 0xf0e2c0, 0, 1.78 - Math.abs(i - 3) * .09, -.48 + i * .16, (i - 3) * .17);
    cyl(p, .012, .012, .55, 0xc7a66a, 0, 1.03, 0, 4); cyl(p, .13, .1, .2, P.woodLight, 0, .68, 0, 9); return p; };
  return kit;
}
