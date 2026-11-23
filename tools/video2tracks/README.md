# video2tracks

Companion tool for a future "emitters from video" spatialiser. It reads a video,
finds and follows objects (RT-DETR) and estimates their depth (Depth Anything V2
Small), then writes a track file: per object, azimuth, elevation and distance
from the camera over time. The camera is the listener, so no camera pose is needed.

    pip install torch torchvision transformers pillow numpy timm   # and ffmpeg
    python3 tools/video2tracks/video2tracks.py clip.mp4 -o clip.tracks.json --hfov 70

Options: `--hfov` (lens field of view, degrees), `--near-m` (metres to the nearest
thing; distance is relative depth scaled by this), `--labels person,car`,
`--fps`, `--smooth`, `--min-seconds`, `--max-tracks`.

Track file (`sk-tracks` v1): `emitters[]` with `id`, `label`, `samples[]` of
`{t, az, el, dist}` (az right +, el up +, dist metres). A track has samples only
while the object was seen; the plugin should hold or fade outside them.

Status (2026-11-23): tested only on a panned still photo (7 emitters; azimuth
sweeps the right way, distances steady; about 1 s per frame on 4 CPU cores).
Not tried on real footage; the metric scale is a guess. Models are Apache-2.0.
