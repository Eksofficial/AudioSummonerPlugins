# The first Sanctum (retired 2026-12-30)

Replaced by Sanctum 2 (`plugins/rack/Sanctum2`). Only its 3D renders are kept here; nothing in this folder is built. The code, presets and tests are in
the git history: last version 0.16.0, `git show d95f4b6:plugins/rack/Sanctum/...`.

- `renders/`: the 22 cards' faceplates, knobs, switches, needles, lamps and moving parts, at 2x (a knob is a strip of frames, one below the other).
- `SanctumArt.h`: where each of them stands on its 219 x 500 plate, and how many frames it has.
- `art/`: the scripts that made them (Blender and numpy). `art/sigils.py` also makes Sanctum 2's emblems (`plugins/rack/Sanctum2/art/emblems.py`).
- `SANCTUM.md`: the old design notes, with how to render a plate again.
- `window2/`: Sanctum 2's own 3D window from 2.0.0 (dark, lit, dials, keys), and its scripts.
