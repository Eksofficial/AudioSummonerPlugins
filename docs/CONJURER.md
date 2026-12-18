# Audio Summoner Conjurer (REAPER script)

Type what you want ("epic UI sound", "dark creature growl", "tight punchy drums") and the Conjurer builds a chain of **3 to 7** of your installed
Audio Summoner plugins on a track, one after another, with the settings filled in. Offline: no internet, no AI service. REAPER only.

## Install
1. Copy `tools/reaper/AudioSummoner Conjurer.lua` and the folder `tools/reaper/AudioSummoner/` (side by side) into REAPER's `Scripts` folder.
2. Actions > Show action list > New action > Load ReaScript, pick `AudioSummoner Conjurer.lua`, run it.
3. For the window install **ReaImGui** (ReaPack: ReaTeam Extensions). Without it a plain dialog appears instead.

## Use
- **Conjure** reads the prompt, picks the best recipe, adds the plugins in order and sets them. **Another take** undoes it and builds a new one from the same recipe: the settings are picked from ranges, so each take differs (it can also borrow an effect from a second matching recipe).
- **Best match / Make a new sound / Change the selected sound**: a *make* recipe starts with a source (ReaSynth, Forged, Carrion, Pestilence, Gurdy or Reaver) and writes a short MIDI item at the edit cursor on a new track; an *fx* recipe is put on the track of the selected item (or the selected track) and works on the sound already there.
- Words that lean the settings: small / huge, dark / bright, dry / wet, clean / dirty, short / long, subtle / aggressive, normal / weird.
- Plugins that are not installed are left out and the chain is topped up; under three plugins it says so instead.
- **Undo** is REAPER's own undo (one step per conjuring).

## What is in it
- `AudioSummoner/engine.lua`: the words, the scoring, the value picking (plain Lua, tested offline).
- `AudioSummoner/recipes.lua`: 34 recipes (15 make, 19 fx): epic UI, clean UI, sci-fi blips, power-up, coin, error, retro chip, magic, ethereal swell, cinematic impact, explosion, horror stinger, creature growl, swarm, medieval tavern, weapon swing, dark drone, glitch hits, robot / alien / choir / radio / underwater voices, lo-fi, drums, sub weight, vocal polish, glitch destroyer, slow-motion dread, haunted space, gunshot, mix glue. Plain data: add or change recipes by hand.
- `AudioSummoner/catalog.lua`: every parameter of 32 plugins (name, range, skew, choices), generated from the plugins' own `*Params.h` by `python3 tools/reaper/dump_params.py` (rerun it when a plugin gains parameters).
- `AudioSummoner/host.lua`: the REAPER side.
- Test: `lua5.4 tools/reaper/test_engine.lua` (every recipe, 40 seeds each, in range, 3 to 7 plugins, repeatable per seed, against a fake REAPER).

## Known limits
- Not run in REAPER yet: the engine and the REAPER calls are tested against a fake REAPER only. Nothing has been heard; every setting is a first guess.
- Settings are matched to REAPER's parameter names; one it cannot find is skipped and listed. ReaSynth's parameter names are matched loosely (attack, release, square, saw, triangle).
- Loot is used with Trigger = Input Hits after a source, and Reaver with Trigger = Loop: how they behave there is untested.
- Output levels are not matched across chains: finishing slots use Vessel's ceiling and Warden's limiter, but check the meter.
- A prompt with none of the known words gets a random recipe and says so.
