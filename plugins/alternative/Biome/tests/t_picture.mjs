// Picture import's layout rules on a made-up picture: node plugins/alternative/Biome/tests/t_picture.mjs
import { sceneFrom, PIECES } from '../web/picture.js';

let checks = 0, failed = 0;
const check = (ok, what) => { checks++; if (!ok) { failed++; console.log('FAIL', what); } };
const W = 480, H = 270, N = W * H;
function picture(groundColour, groundLabel) {
  const depth = new Float32Array(N), seg = new Int16Array(N).fill(0), rgba = new Uint8ClampedArray(N * 4);
  const segs = [{ label: 'sky' }, { label: groundLabel }, { label: 'building' }, { label: 'tree' }];
  const fill = (x0, y0, x1, y1, s, c) => { for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) { seg[y * W + x] = s; rgba.set([...c, 255], (y * W + x) * 4); } };
  fill(0, 0, W, H, 0, [150, 180, 230]); fill(0, 130, W, H, 1, groundColour);
  fill(40, 90, 150, 170, 2, [130, 90, 60]); fill(350, 20, 380, 150, 2, [110, 110, 112]); fill(200, 80, 280, 150, 3, [60, 120, 50]);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) depth[y * W + x] = seg[y * W + x] === 0 ? 0 : 1 + Math.max(0, y - 100) / 20;
  return { W, H, depth, seg, segs, rgba };
}
const scene = sceneFrom(picture([90, 120, 60], 'grass'));
const count = k => scene.items.filter(i => i.k === k).length;
check(scene.pal === 'green', 'grass is green, got ' + scene.pal);
check(count('statue') === 1, 'a tall grey building is the statue');
check(count('longhouse') + count('hall') >= 1, 'a low building is a house');
check(count('tree') + count('pine') >= 1, 'trees');
check(count('campfire') >= 1, 'there is a fire');
check(scene.items.length <= 160 && scene.items.every(i => PIECES[i.k] && Number.isFinite(i.x + i.z + i.r + i.s) && Math.hypot(i.x, i.z) <= 14.3), 'every piece is known and on the island');
check(scene.path.length >= 2, 'a way through');
check(JSON.stringify(scene) === JSON.stringify(sceneFrom(picture([90, 120, 60], 'grass'))), 'the same picture gives the same island');
check(JSON.stringify(scene).length < 20000, 'small enough to keep in a project');
check(sceneFrom(picture([235, 238, 245], 'snow')).pal === 'snow', 'snow');
check(sceneFrom(picture([215, 170, 100], 'sand')).pal === 'sand', 'sand');
const blank = picture([90, 120, 60], 'grass'); blank.seg.fill(-1);
check(sceneFrom(blank).items.length > 5, 'a picture with nothing named still makes an island');
console.log(`${checks} checks, ${failed} failed`); process.exit(failed ? 1 : 0);
