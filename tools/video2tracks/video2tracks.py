#!/usr/bin/env python3
"""video2tracks: estimate where things are in a video, for spatial audio.

Reads a video, finds and follows objects, estimates how far away each one is
and writes a track file (JSON): per object, its azimuth, elevation and distance
from the camera over time. The camera is the listener, so camera moves are
already inside the numbers (no camera pose needed).

    python3 video2tracks.py clip.mp4 -o clip.tracks.json --hfov 70

Needs: ffmpeg, and  pip install torch torchvision transformers pillow numpy timm
Models (Apache-2.0): RT-DETR (objects), Depth Anything V2 Small (depth).
First run downloads the weights.

Distance is a guess: the depth model gives relative depth only. --near-m says
how many metres away the nearest thing in the clip is (default 1.5); everything
else scales from it. Fix it by ear or by editing "near_m" scale in the plugin.
"""
import argparse, json, math, os, subprocess, sys, tempfile, glob

import numpy as np

FORMAT = "sk-tracks"
VERSION = 1


# ---------------------------------------------------------------- geometry ---
def focal_px(width, hfov_deg):
    return (width / 2.0) / math.tan(math.radians(hfov_deg) / 2.0)


def pixel_to_angles(x, y, width, height, hfov_deg):
    """Pixel -> (azimuth, elevation) in degrees. Right and up are positive."""
    f = focal_px(width, hfov_deg)
    tx = (x - width / 2.0) / f
    ty = (height / 2.0 - y) / f
    az = math.degrees(math.atan(tx))
    el = math.degrees(math.atan(ty / math.sqrt(1.0 + tx * tx)))
    return az, el


def radial_factor(x, y, width, height, hfov_deg):
    """Depth along the lens axis -> straight-line distance from the camera."""
    f = focal_px(width, hfov_deg)
    tx = (x - width / 2.0) / f
    ty = (height / 2.0 - y) / f
    return math.sqrt(1.0 + tx * tx + ty * ty)


# ----------------------------------------------------------------- tracker ---
def iou(a, b):
    ax0, ay0, ax1, ay1 = a
    bx0, by0, bx1, by1 = b
    iw = max(0.0, min(ax1, bx1) - max(ax0, bx0))
    ih = max(0.0, min(ay1, by1) - max(ay0, by0))
    inter = iw * ih
    ua = (ax1 - ax0) * (ay1 - ay0) + (bx1 - bx0) * (by1 - by0) - inter
    return inter / ua if ua > 0 else 0.0


class Tracker:
    """Greedy IoU tracker with a constant-velocity guess and a short memory."""

    def __init__(self, iou_min=0.2, max_gap=8):
        self.iou_min = iou_min
        self.max_gap = max_gap
        self.tracks = []      # dicts: id, label, box, vel, last, hits(list)
        self.next_id = 1

    @staticmethod
    def _predict(tr, frame):
        dt = frame - tr["last"]
        vx, vy = tr["vel"]
        x0, y0, x1, y1 = tr["box"]
        return (x0 + vx * dt, y0 + vy * dt, x1 + vx * dt, y1 + vy * dt)

    def update(self, frame, dets):
        """dets: list of (label, score, box). Returns nothing; fills tracks."""
        live = [t for t in self.tracks if frame - t["last"] <= self.max_gap]
        pairs = []
        for ti, tr in enumerate(live):
            pb = self._predict(tr, frame)
            for di, (lab, sc, box) in enumerate(dets):
                if lab != tr["label"]:
                    continue
                v = iou(pb, box)
                if v >= self.iou_min:
                    pairs.append((v, ti, di))
        pairs.sort(reverse=True)
        used_t, used_d = set(), set()
        for v, ti, di in pairs:
            if ti in used_t or di in used_d:
                continue
            used_t.add(ti)
            used_d.add(di)
            tr = live[ti]
            lab, sc, box = dets[di]
            dt = max(1, frame - tr["last"])
            cx0 = (tr["box"][0] + tr["box"][2]) / 2
            cy0 = (tr["box"][1] + tr["box"][3]) / 2
            cx1 = (box[0] + box[2]) / 2
            cy1 = (box[1] + box[3]) / 2
            nv = ((cx1 - cx0) / dt, (cy1 - cy0) / dt)
            tr["vel"] = (0.6 * tr["vel"][0] + 0.4 * nv[0],
                         0.6 * tr["vel"][1] + 0.4 * nv[1])
            tr["box"] = box
            tr["last"] = frame
            tr["hits"].append((frame, box, sc))
        for di, (lab, sc, box) in enumerate(dets):
            if di in used_d:
                continue
            self.tracks.append({"id": self.next_id, "label": lab, "box": box,
                                "vel": (0.0, 0.0), "last": frame,
                                "hits": [(frame, box, sc)]})
            self.next_id += 1


# --------------------------------------------------------- track -> samples ---
def median_filter(v, k):
    if k <= 1 or len(v) < 3:
        return list(v)
    h = k // 2
    out = []
    for i in range(len(v)):
        w = sorted(v[max(0, i - h): i + h + 1])
        out.append(w[len(w) // 2])
    return out


def ema_zero_phase(v, alpha):
    """Forward and backward smoothing: no lag, so sound lines up with picture."""
    if not v:
        return v
    f = [v[0]]
    for x in v[1:]:
        f.append(f[-1] + alpha * (x - f[-1]))
    b = [f[-1]]
    for x in reversed(f[:-1]):
        b.append(b[-1] + alpha * (x - b[-1]))
    return list(reversed(b))


def build_samples(hits, depth_by_frame, fps, width, height, hfov, near_m,
                  d_ref, max_m, smooth):
    """hits: [(frame, box, score)]; depth_by_frame: {frame: disparity}."""
    frames = [h[0] for h in hits]
    az, el, dist = [], [], []
    for (fr, box, sc) in hits:
        cx = (box[0] + box[2]) / 2
        cy = (box[1] + box[3]) / 2
        a, e = pixel_to_angles(cx, cy, width, height, hfov)
        disp = max(depth_by_frame.get(fr, d_ref), 1e-6)
        z = near_m * d_ref / disp                    # depth along the lens axis
        d = z * radial_factor(cx, cy, width, height, hfov)
        az.append(a)
        el.append(e)
        dist.append(min(max_m, max(0.3, d)))
    logd = [math.log(d) for d in median_filter(dist, 5)]
    az = median_filter(az, 3)
    el = median_filter(el, 3)
    if smooth > 0:
        a = min(0.95, max(0.05, 1.0 - smooth))
        logd = ema_zero_phase(logd, a * 0.5)         # depth is the noisy one
        az = ema_zero_phase(az, a)
        el = ema_zero_phase(el, a)
    out = []
    for i, fr in enumerate(frames):
        out.append({"t": round(fr / fps, 4), "az": round(az[i], 2),
                    "el": round(el[i], 2), "dist": round(math.exp(logd[i]), 2)})
    return out


# ------------------------------------------------------------------ video ---
def probe(path):
    r = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0",
                        "-show_entries", "stream=width,height:format=duration",
                        "-of", "json", path], capture_output=True, text=True)
    if r.returncode:
        sys.exit("ffprobe failed: " + r.stderr.strip())
    j = json.loads(r.stdout)
    s = j["streams"][0]
    return int(s["width"]), int(s["height"]), float(j["format"]["duration"])


def extract_frames(path, fps, max_side, outdir):
    vf = "fps=%g,scale='if(gt(iw,ih),min(%d,iw),-2)':'if(gt(iw,ih),-2,min(%d,ih))'" % (
        fps, max_side, max_side)
    r = subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", path, "-vf", vf,
                        os.path.join(outdir, "f%06d.jpg")], capture_output=True,
                       text=True)
    if r.returncode:
        sys.exit("ffmpeg failed: " + r.stderr.strip())
    return sorted(glob.glob(os.path.join(outdir, "f*.jpg")))


# ----------------------------------------------------------------- models ---
def load_models(device, det_name, depth_name):
    import torch
    from transformers import (AutoImageProcessor, AutoModelForObjectDetection,
                              AutoModelForDepthEstimation)
    dp = AutoImageProcessor.from_pretrained(det_name)
    dm = AutoModelForObjectDetection.from_pretrained(det_name).to(device).eval()
    zp = AutoImageProcessor.from_pretrained(depth_name)
    zm = AutoModelForDepthEstimation.from_pretrained(depth_name).to(device).eval()
    return torch, dp, dm, zp, zm


def detect(torch, proc, model, img, device, min_score):
    inputs = proc(images=img, return_tensors="pt").to(device)
    with torch.no_grad():
        out = model(**inputs)
    res = proc.post_process_object_detection(
        out, target_sizes=torch.tensor([[img.height, img.width]]),
        threshold=min_score)[0]
    dets = []
    for sc, lab, box in zip(res["scores"], res["labels"], res["boxes"]):
        dets.append((model.config.id2label[int(lab)], float(sc),
                     tuple(float(v) for v in box)))
    return dets


def disparity(torch, proc, model, img, device):
    inputs = proc(images=img, return_tensors="pt").to(device)
    with torch.no_grad():
        d = model(**inputs).predicted_depth            # bigger = closer
    d = torch.nn.functional.interpolate(d.unsqueeze(1), size=(img.height, img.width),
                                        mode="bilinear", align_corners=False)
    return d[0, 0].cpu().numpy()


def box_disparity(dmap, box):
    x0, y0, x1, y1 = [int(round(v)) for v in box]
    h, w = dmap.shape
    # the middle half of the box: less background, less edge bleed
    cx0 = x0 + (x1 - x0) // 4
    cx1 = x1 - (x1 - x0) // 4
    cy0 = y0 + (y1 - y0) // 4
    cy1 = y1 - (y1 - y0) // 4
    cx0, cx1 = max(0, cx0), min(w, max(cx0 + 1, cx1))
    cy0, cy1 = max(0, cy0), min(h, max(cy0 + 1, cy1))
    patch = dmap[cy0:cy1, cx0:cx1]
    return float(np.median(patch)) if patch.size else 0.0


# ------------------------------------------------------------------- main ---
def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("video")
    ap.add_argument("-o", "--out", help="track file (default: <video>.tracks.json)")
    ap.add_argument("--fps", type=float, default=10.0, help="analysis rate (default 10)")
    ap.add_argument("--hfov", type=float, default=70.0,
                    help="horizontal field of view of the lens, degrees (default 70)")
    ap.add_argument("--near-m", type=float, default=1.5,
                    help="metres to the nearest thing in the clip (default 1.5)")
    ap.add_argument("--max-m", type=float, default=200.0, help="distance ceiling")
    ap.add_argument("--labels", help="only these classes, comma separated (person,car,dog)")
    ap.add_argument("--min-score", type=float, default=0.5)
    ap.add_argument("--min-seconds", type=float, default=0.8,
                    help="drop tracks shorter than this (default 0.8)")
    ap.add_argument("--max-tracks", type=int, default=16)
    ap.add_argument("--smooth", type=float, default=0.5, help="0 none .. 0.9 heavy")
    ap.add_argument("--max-side", type=int, default=640, help="analysis frame size")
    ap.add_argument("--device", default="cpu")
    ap.add_argument("--det-model", default="PekingU/rtdetr_r18vd")
    ap.add_argument("--depth-model", default="depth-anything/Depth-Anything-V2-Small-hf")
    a = ap.parse_args()

    out_path = a.out or os.path.splitext(a.video)[0] + ".tracks.json"
    want = set(s.strip() for s in a.labels.split(",")) if a.labels else None
    torch, dproc, dmodel, zproc, zmodel = load_models(a.device, a.det_model, a.depth_model)
    from PIL import Image

    with tempfile.TemporaryDirectory() as tmp:
        frames = extract_frames(a.video, a.fps, a.max_side, tmp)
        if not frames:
            sys.exit("no frames decoded")
        W, H = Image.open(frames[0]).size
        tracker = Tracker(max_gap=int(round(a.fps * 0.8)))
        disp_by_frame = {}                  # frame -> {track_id: disparity}
        all_disp = []
        pending = []
        for fi, fp in enumerate(frames):
            img = Image.open(fp).convert("RGB")
            dets = detect(torch, dproc, dmodel, img, a.device, a.min_score)
            if want:
                dets = [d for d in dets if d[0] in want]
            tracker.update(fi, dets)
            dmap = disparity(torch, zproc, zmodel, img, a.device)
            all_disp.append(float(np.percentile(dmap, 98)))
            pending.append((fi, dets, dmap))
            # keep each detection's disparity until we know its track
            disp_by_frame[fi] = [(box, box_disparity(dmap, box)) for _, _, box in dets]
            sys.stderr.write("\rframe %d/%d" % (fi + 1, len(frames)))
        sys.stderr.write("\n")

    d_ref = float(np.percentile(all_disp, 90))     # the nearest thing in the clip
    emitters = []
    ranked = sorted(tracker.tracks, key=lambda t: -len(t["hits"]))
    for tr in ranked:
        if len(tr["hits"]) / a.fps < a.min_seconds:
            continue
        per_frame = {}
        for fr, box, sc in tr["hits"]:
            for b, d in disp_by_frame[fr]:
                if b == box:
                    per_frame[fr] = d
                    break
        samples = build_samples(tr["hits"], per_frame, a.fps, W, H, a.hfov,
                                a.near_m, d_ref, a.max_m, a.smooth)
        emitters.append({"id": tr["id"], "label": tr["label"], "samples": samples,
                         "first": samples[0]["t"], "last": samples[-1]["t"]})
        if len(emitters) >= a.max_tracks:
            break
    emitters.sort(key=lambda e: e["first"])

    doc = {"format": FORMAT, "version": VERSION, "source": os.path.basename(a.video),
           "fps": a.fps, "duration": round(len(frames) / a.fps, 3),
           "hfov_deg": a.hfov, "near_m": a.near_m, "width": W, "height": H,
           "note": "az: degrees, right positive. el: degrees, up positive. "
                   "dist: metres from the camera (a guess scaled by near_m).",
           "emitters": emitters}
    with open(out_path, "w") as f:
        json.dump(doc, f, indent=1)
    print("%d emitters -> %s" % (len(emitters), out_path))
    for e in emitters:
        print("  #%d %-12s %6.1fs - %6.1fs" % (e["id"], e["label"], e["first"], e["last"]))


if __name__ == "__main__":
    main()
