# The consoles' 3D look (the consoles' only look since 2026-12-14)

Blender-rendered plates under the live parts of a Summoner Kit console (`SkConsole.h`: `enable3D`). Per console and page, in both skins:

1. Layouts: run the screenshot tool with `SK_START_PAGE=<n>` (and `SK_DARK=1` for the dark skin) and `SK_LAYOUT=<dir>/<skin>_p<n>.json`
   (delete `~/.config/AudioSummoner/console-skin.txt` before each run, so the skin starts light).
2. Renders: `python3 -I render_all.py <layouts dir> <renders dir>` (needs `pip install bpy`; about 2 min a plate on 4 cores).
3. Assets: `python3 -I make_plates.py <renders dir> <layouts dir> plugins/<group>/<Plugin>/Assets dark_back_grey.json`.
   A window with tabs (`Console::tabPages`) can keep only the part that differs: render the rest once, then `--region` for each tab, and `make_plates.py ... --band <top>,<height> <pages>` with `bandPage` / `bandTop` set in the window (Chisel: `--band 410,135 0,4,5,6,7`).
4. Check: the screenshot tool on every page in both skins (the look is on wherever the plates are; `SK_3D=0` shows the flat drawing).

The look is Prism's (2.27.0): clean materials, four soft area lights and a rim, no cast shadows, AgX; the dark skin's back is the plain grey
in `dark_back_grey.json`.
