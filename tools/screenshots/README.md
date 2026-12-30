# Screenshots of every plugin's window

`run.sh` draws each plugin's real editor to a PNG on Linux, with no DAW and no audio: one small program per plugin
(`shot_<Name>`), a virtual display (Xvfb) and JUCE's own snapshot. The images are the same size as a Windows screenshot
(2x of the window at its default scale) and have the real fonts and the plugin's current version in the footer.

```
tools/screenshots/run.sh                 all plugins  -> build-shots/png/<Name>.png
tools/screenshots/run.sh Liturgy Farcall only these
tools/screenshots/run.sh --install       also copy them to website/screens/, then:
NODE_PATH=$(npm root -g) node website/build.mjs      # covers and manuals use the new screenshots
```

- **On request only** (your rule: no local JUCE builds or screenshots unless asked). The first run compiles JUCE once and every
  plugin (about 15 minutes on 4 cores); later runs only what changed.
- It also walks each editor's component tree and writes `<Name>.faults.txt`: a child that sticks out of its parent (`OUTSIDE`) or two
  siblings that partly overlap (`OVERLAP`). Many are by design (the Rites' ring nodes over their stage); the list of known harmless
  ones is in VERSIONS.md ("Window screenshots of every plugin"). It cannot see text drawn over text: look at the images too.
- Only the default window is drawn (default preset, no sound). `--page2 Name` also draws the second page of a plugin whose corner
  button opens one (Liturgy, by default; it finds the button by its tooltip starting with "Page 2").
- Because each plugin is its own program, the kit's inline functions are not shared between plugins (one program for all 62 made the
  standalones' Classic style win over the kit's Grimoire one, and put another plugin's version in the footer).
- Needs cmake, ninja, g++, Xvfb and JUCE's Linux libraries (see the top of `run.sh`). `FETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE`
  uses a JUCE checkout you already have.
- Nothing here is part of the plugin build or the workflows.

## Recording the animations (`record.sh`, on request only)
`tools/screenshots/record.sh Legion Sieve` runs each plugin's real window for 13 s under Xvfb, driven by the program itself (switches flipped, values swept, choices changed, a tab or button row clicked, a preset loaded, then noise at a rising and then full level), saves JPEG frames with real time stamps and encodes `build-shots/rec/<Name>.mp4` (about 100 KB each; needs ffmpeg). `SHOT_GRIMOIRE=1` records a standalone in its Grimoire style. Values are set in code, not dragged, so slider detent flashes are not in the clips. The caption times are in `<Name>.events.txt`.

## A looping clip for a website page (`hero`, on request only)
`HERO_SCALE=2` renders the frames at twice the window size (default 0.85) for close-up crops; `SK_START_PAGE=n` and `SK_DARK=1` (consoles) pick the page and the other skin.
`build-shots/build/shot_<Name> <outdir> <Name> hero "Squash,Sub" 8` sweeps the named parameters (exact name first, else part of one; several separated by commas, each on its own phase) up and down in a seamless 8 s loop while a pulsed noise plays through the real processor, and saves JPEG frames and `times.txt` in `<outdir>/<Name>_hero`. `HERO_BLOCKS=1` puts less audio in each frame for a heavy engine. Encode with ffmpeg from the real frame times (an ffconcat list with each frame's duration); a window that draws slowly (Beastiary, about 7 frames a second) can go through `minterpolate` to 24 fps. The site's `tools/add_clip.py` puts the clip on a page.

Works with every mode: `SHOT_71=1` (a 7.1 track), `HERO_INPUTS=n` (only the first n channels carry sound), `SHOT_PRESET=n`, `SHOT_SET2=id=value,...` (parameters in their own units, after the preset), `SHOT_CLICK="x,y;x,y>x2,y2"` (real clicks and drags in window pixels first; `!` after a drag keeps the button down; needs `xatoms.c`). In `hero`, `HERO_RECT="x,y,w,h"` films a part of the window (many more frames a second), `HERO_PLAY=1` gives the plugin a host that is playing, and `Name:lo:hi` sweeps a part of the travel (0 to 1).

## Removing a plugin over and over (`churn`, on request only)
`build-shots/build/shot_Castbound out Castbound churn 150` opens and removes the plugin 150 times the way a host does: the audio thread runs, the window opens, parameters move, the window closes, the processor is deleted; every third round a second instance lives alongside (the Summoner Link). Run it under `valgrind -q` for memory errors. Window deleted after its processor crashes in `ChoiceGrid::~ChoiceGrid` (JUCE's rule is window first). 2026-11-24, Castbound: 360 rounds, no crash.

## A preset menu open (`presetmenu`, on request only)
`build-shots/build/shot_<Name> <outdir> <Name> presetmenu [x,y]` clicks the preset selector (found by its class name; a console's preset screen needs `x,y` in window pixels, e.g. `405,39` on Chantry) and saves `<Name>_presetmenu.png` with the menu drawn over the window. It puts the window on the desktop, which under a bare Xvfb fails on missing window-manager atoms: start `Xvfb :96 -noreset ...` and run `xatoms.c` once against it first.

## Checking that the controls work (on request only)
- A console window's EXTRAS or GAME page: `shot_<Name> out <Name> "view:The extras page:extras"` (the key is found by the start of its tooltip; the GAME key starts "The GAME page").
- `shot_<Name> out <Name> dragtest`: real mouse events through the window's native peer on every slider (press, drag, release); lists the ones that did not move a parameter.
- `... slidertest`: sets every slider through its own range and checks a parameter followed (is it wired). `... hittest` (with `HIT_LIST=1` to list everything): is any slider or button covered by another component.
- `... audiotest <Parameter name> <0..1>`: runs the real processor on a voiced test tone with Mode = Live (when it has one), at the default and with that parameter set; prints the pitch and level out.
