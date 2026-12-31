// Reads a picture with two models, both on this computer: how far each point is (Depth Anything V2 Small, Apache-2.0) and what it is
// (DETR ResNet-50 panoptic, Apache-2.0), run by onnxruntime-web (MIT). A module worker: post {bitmap}, get {step} messages, then {result}.
import * as ort from './ort.wasm.min.mjs';

const NAMES = ["","person","bicycle","car","motorcycle","airplane","bus","train","truck","boat","traffic light","fire hydrant","street sign","stop sign","parking meter","bench","bird","cat","dog","horse","sheep","cow","elephant","bear","zebra","giraffe","hat","backpack","umbrella","shoe","eye glasses","handbag","tie","suitcase","frisbee","skis","snowboard","sports ball","kite","baseball bat","baseball glove","skateboard","surfboard","tennis racket","bottle","plate","wine glass","cup","fork","knife","spoon","bowl","banana","apple","sandwich","orange","broccoli","carrot","hot dog","pizza","donut","cake","chair","couch","potted plant","bed","mirror","dining table","window","desk","toilet","door","tv","laptop","mouse","remote","keyboard","cell phone","microwave","oven","toaster","sink","refrigerator","blender","book","clock","vase","scissors","teddy bear","hair drier","toothbrush","hair brush","banner","blanket","branch","bridge","building-other","bush","cabinet","cage","cardboard","carpet","ceiling-other","ceiling-tile","cloth","clothes","clouds","counter","cupboard","curtain","desk-stuff","dirt","door-stuff","fence","floor-marble","floor-other","floor-stone","floor-tile","floor-wood","flower","fog","food-other","fruit","furniture-other","grass","gravel","ground-other","hill","house","leaves","light","mat","metal","mirror-stuff","moss","mountain","mud","napkin","net","paper","pavement","pillow","plant-other","plastic","platform","playingfield","railing","railroad","river","road","rock","roof","rug","salad","sand","sea","shelf","sky-other","skyscraper","snow","solid-other","stairs","stone","straw","structural-other","table","tent","textile-other","towel","tree","vegetable","wall-brick","wall-concrete","wall-other","wall-panel","wall-stone","wall-tile","wall-wood","water-other","waterdrops","window-blind","window-other","wood","","tree","fence","ceiling","sky","cabinet","table","floor","pavement","mountain","grass","dirt","paper","food","building","rock","wall","rug","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","","",""];
const MEAN = [.485, .456, .406], STD = [.229, .224, .225];

function tensor(bitmap, w, h) {
  const g = new OffscreenCanvas(w, h).getContext('2d'); g.drawImage(bitmap, 0, 0, w, h);
  const d = g.getImageData(0, 0, w, h).data, t = new Float32Array(3 * w * h);
  for (let i = 0; i < w * h; i++) for (let k = 0; k < 3; k++) t[k * w * h + i] = (d[i * 4 + k] / 255 - MEAN[k]) / STD[k];
  return new ort.Tensor('float32', t, [1, 3, h, w]);
}
// bilinear: a sw x sh plane (at offset in src) to w x h
function resize(src, offset, sw, sh, w, h, out) {
  for (let y = 0; y < h; y++) {
    const fy = Math.min(sh - 1, Math.max(0, (y + .5) * sh / h - .5)), y0 = fy | 0, y1 = Math.min(sh - 1, y0 + 1), ay = fy - y0;
    for (let x = 0; x < w; x++) {
      const fx = Math.min(sw - 1, Math.max(0, (x + .5) * sw / w - .5)), x0 = fx | 0, x1 = Math.min(sw - 1, x0 + 1), ax = fx - x0;
      const a = src[offset + y0 * sw + x0], b = src[offset + y0 * sw + x1], c = src[offset + y1 * sw + x0], d = src[offset + y1 * sw + x1];
      out[y * w + x] = (a * (1 - ax) + b * ax) * (1 - ay) + (c * (1 - ax) + d * ax) * ay;
    }
  }
  return out;
}
const session = name => ort.InferenceSession.create(new URL('./' + name, import.meta.url).href);

export async function read(bitmap, step) {
  ort.env.wasm.wasmPaths = { mjs: new URL('./ort-wasm-simd-threaded.mjs', import.meta.url).href, wasm: new URL('./ort-wasm-simd-threaded.wasm', import.meta.url).href };
  ort.env.logLevel = 'error';
  const W = Math.min(960, bitmap.width), H = Math.max(2, Math.round(bitmap.height * W / bitmap.width));

  step(0, 'Measuring how far everything is');
  const fourteen = v => Math.max(14, Math.round(v / 14) * 14);
  const ar = W / H, dw = ar >= 1 ? Math.min(1036, fourteen(518 * ar)) : 518, dh = ar >= 1 ? 518 : Math.min(1036, fourteen(518 / ar));
  let s = await session('depth.onnx');
  let o = (await s.run({ [s.inputNames[0]]: tensor(bitmap, dw, dh) }))[s.outputNames[0]];
  const depth = resize(o.data, 0, o.dims.at(-1), o.dims.at(-2), W, H, new Float32Array(W * H));
  await s.release();

  step(1, 'Naming what is there');
  const k = Math.min(800 / Math.min(W, H), 1333 / Math.max(W, H)), sw = Math.round(W * k), sh = Math.round(H * k);
  s = await session('seg.onnx');
  const feeds = { pixel_values: tensor(bitmap, sw, sh) };
  if (s.inputNames.includes('pixel_mask')) feeds.pixel_mask = new ort.Tensor('int64', new BigInt64Array(64 * 64).fill(1n), [1, 64, 64]);
  const out = await s.run(feeds);
  const logits = out.logits.data, masks = out.pred_masks.data, [, nq, nc] = out.logits.dims, mh = out.pred_masks.dims[2], mw = out.pred_masks.dims[3];
  await s.release();

  step(2, 'Putting it together');
  const seg = new Int16Array(W * H).fill(-1), best = new Float32Array(W * H), found = [], up = new Float32Array(W * H);
  for (let q = 0; q < nq; q++) {
    let top = 0, sum = 0, most = -1e9;
    for (let c = 0; c < nc; c++) most = Math.max(most, logits[q * nc + c]);
    for (let c = 0; c < nc; c++) { const e = Math.exp(logits[q * nc + c] - most); sum += e; if (logits[q * nc + c] === most) top = c; }
    const score = 1 / sum;
    if (top === nc - 1 || score <= .5) continue;
    resize(masks, q * mw * mh, mw, mh, W, H, up);
    const n = found.length; found.push({ label: NAMES[top] || '', score });
    for (let i = 0; i < W * H; i++) { const p = score / (1 + Math.exp(-up[i])); if (p > best[i]) { best[i] = p; seg[i] = p > .25 ? n : -1; } }
  }
  return { W, H, depth, seg, segs: found };
}

if (typeof WorkerGlobalScope !== 'undefined' && self instanceof WorkerGlobalScope)
  self.onmessage = async e => {
    try { const r = await read(e.data.bitmap, (i, text) => self.postMessage({ step: i, text })); self.postMessage({ result: r }, [r.depth.buffer, r.seg.buffer]); }
    catch (x) { self.postMessage({ error: String(x && x.message || x) }); }
  };
