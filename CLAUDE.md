# Audio Summoner plugins

JUCE 8.0.6 VST3 effects (C++17), most built on the Summoner Kit in
`Common/Source/SummonerKit`. Read `docs/KIT.md` for how the kit fits together
before opening its headers; open only the parts a task needs.

## Rules (always)
- Push to `main` (a cloud session may be limited to its own `claude/...` branch: then push there and ask me before touching `main`). Never trigger GitHub builds unless I ask for one in
  that same request (an earlier "build it" does not carry over to later changes, and no scheduled check may start one).
  Every workflow is `workflow_dispatch` only, and new ones must stay that way.
- When I ask for ideas, give them before writing any code, and wait.
- Commit messages end with the Claude co-author lines.
- Never commit license keys or signing secrets (`tools/keygen.py` makes them;
  `.gitignore` covers `*PRIVATE*` and `keys_*.txt`). The public key in
  `SkLicense.h` is fine.
- Any change to a plugin bumps its `plugins/<group>/<Plugin>/VERSION` and adds a line to
  `VERSIONS.md` in the same commit (rules at the top of that file). A kit
  change bumps every plugin whose sound or behaviour it changes.
- Kit changes are opt-in: existing plugins must look and sound the same.
- An engine's `process()` fills the 8-channel output buffer; the kit now clears it (`SkProcessor.h`), but write silence to the channels you do not use anyway.

## How we work (to save usage)
- Screenshots and headless UI runs (`tools/screenshots/run.sh`) are fine to take on your own to check a window; no full local JUCE/VST3 plugin builds unless I ask.
- Test engines offline: each `*Dsp.h` is plain C++ (no JUCE), so compile a
  small test with `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I <Plugin>/Source`
  and render every mode and preset: check for NaN, levels, CPU, and that
  seeds repeat. A quick `-fsyntax-only` check of UI code is fine if JUCE is
  already present.
- Read only the files and line ranges a task needs; don't re-read files
  already seen in the conversation.
- The existing plugins have been auditioned in a DAW; new ones start unauditioned. I tune from listening notes. Say so when a number comes from a synthetic test and cannot show a real-voice or real-DAW problem is fixed.
- Gemini bundles are idea sources only: its engines have not held up (Aether's pitch engine did not shift correctly), so rewrite and test them.
- A fresh clone is shallow: `git fetch --unshallow` before anything that needs history (dates, who added what).
- Builds: workflows `Build All` (builds only plugins changed since its last successful run; an edit under `Common/` rebuilds all, but adding a plugin to `CMakeLists.txt` or its description line to `Common/descriptions.cmake` builds only that plugin; tick "all" for every one; new plugins are picked up from CMakeLists.txt), `Build Selected` (type names), `Build Site Plugins` (the plugins released on the site or within 7 days, read from the live `plugins.json`; Windows + macOS), `Build Set 1`, `2`, `3`, `4`, `5` (oldest first; add a new plugin to the last set by hand, because `tools/gen-build-sets.py` reorders every set: don't run it without checking its diff), the group workflows, and `Clean Artifacts` (one click to delete old artifacts and runs). Artifacts expire after 7 days (`build-plugin.yml`). Offline test recipe: `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/<group>/<Plugin>/Source plugins/<group>/<Plugin>/tests/<test>.cpp`.
- Assume I test every plugin myself before I comment: never give "not tested" or "nobody has heard it" as a reason something is not done or not 1.0; name only what is missing or known to be weak.
- Keep answers short by leaving out what I don't need to act on, not by clipping the wording: write full, plain sentences.
- Before you start, tell me in a sentence or two what you plan to do. While you work, give me a short update alongside your next tool call whenever you start a major new part of the work, change your plan, or launch something slow.
- Before you give a number, work the calculation out step by step, in your thinking or with a tool, even when I ask for the number only.
- Make slow commands finish sooner, but still run every test and check you normally would, just as often. Split slow ones (engine tests, preset renders, screenshots) into parts that don't depend on each other and run them at the same time in one tool call, without overloading the machine. When you write a script to check or measure something, make it finish in about a minute, unless a reliable answer needs a longer run.

## Open items
One line each, two at most; detail goes in `docs/OPEN_ITEMS.md` (search it by plugin name, don't read it whole), `VERSIONS.md` or the plugin's doc. Delete a line when it is done.

Tune from my listening notes:
- **Rooms** (Masonry, Hollow, Atlas): Masonry 1.28.0's quieter Room (10 dB), materials, After Masonry's amount, the surface tone, Coupling, the drier object scenes. Atlas CPU at 96 kHz: `docs/ATLAS_CPU_HANDOFF.md`. After Masonry does not read Masonry's Mix, Exaggerate or Reflect.
- **Pillars** (Anvil, Nimbus, Prism, Chisel, Vane) and **Pillars II** (Fray, Temper, Thud, Vault, Warden): the 2026-12-22 audits, Distance, shimmer level, the auto keys.
- **Thud** 1.18.0 (`docs/THUD.md`): Size and its layers on real impacts and whooshes, the 20 new presets and their levels, Wind-up in a DAW.
- **Chantry 2** 2.2.0 (`docs/CHANTRY2.md`): the ten effects, the 33 presets and their levels, the Moves, the dice, the crowd and the journey by ear. It replaced Chantry and Conflux.
- **Instruments** (Caltrop, Deadfall, Forged, Springald, Testudo): levels and presets; Testudo's bronze; Deadfall's, Caltrop's, Springald's and Testudo's drawing speed on Windows.
- **The Muster** (`docs/MUSTER.md`): Deadfall, Caltrop, Springald, Testudo and Palisade play together; name to be picked, Play without the host in a real DAW, how strong the reactions are.
- **Palisade** 0.1.0 (`docs/PALISADE.md`): preset levels, the stones against the hands, Buzz, the yard; its name and moss green are proposals.
- **Acolyte** 0.2.0 (`docs/ACOLYTE.md`): the 56 melodies against Cabal's presets by ear.
- **Deathwatch** 0.1.1 (`docs/DEATHWATCH.md`): preset levels, the food sounds and the four woods by ear; free for now.
- **Crone** 0.7.0 (`docs/CRONE.md`): tune both machines (Hearth and Thicket), the spring and the 46 presets from my notes; left for release: manual, website page, price.
- **Cabal Bench** 0.1.0 (`docs/CABAL_BENCH.md`): test each source, filter and effect in it, then fix Cabal from my notes.
- **Cabal** 1.27.0: the six front instruments' sounds by ear (presets, controls, loops, Epic without its hit, how far Surprise me goes); a knob on World takes a few seconds to redraw. Workshop: tune the sounds (100 are new), the swell, the Chant and Wail voices, the composer, Fire/Cloth/Tech/Deep in Flight and CPU with many notes;
  check drag-out in a DAW; state and render tests don't build in one go. 1.1 list: `docs/cabal/HANDOFF.md`.
- **Aether** 1.24.0 (`docs/AETHER.md`): the new Voice on real singers (against PSOLA with Keep Formants), its consonants, and Listen on real guitar and amp.
- **Liturgy** 1.22.0 (`docs/BATCH4_PLUGINS.md`): the wavetable voice, the finishing tools and the 100 presets (48 reworked) on a real voice; its manual and site text still describe 1.18.
- **Prism** 4.2.0 (`docs/PRISM.md`): the new stone by ear (surfaces, Shape, the eight terrain presets), preset levels, Feedback and Reverse.
- **Nimbus** 1.26.0 (`docs/CANTRIPS.md`): Notes and In a Key on a real voice or lead, how hard Rhythm pulses (12 dB on the dry sound), Follow's Auto Range.
- **Gradient** 0.1.1 (`docs/GRADIENT.md`): pitch reading, New Steps and preset levels on real recordings; one export rebuilt in Wwise or FMOD.
- **Glacier** 0.1.0 (`docs/GLACIER.md`): preset levels, the five built-in ices, Freeze and the Current by ear; name of its website page and price.
- **Crema** 2.3.0 (`docs/CANTRIPS.md`): the 16 presets, Follow Level and Roast on real recordings.
- **Biome** 2.8.0 (`docs/BIOME.md`): Undo of sounds and Load files in a DAW, far loops and loops overhead by ear, the download and picture import in a DAW on Windows (never run there), more screenshots, habits and night air by ear; the island window (speed, drag), Room and reflections by ear.
- **Tank** 0.3.0 (`docs/TANK.md`): the twang of a pull (level, and against the kick), the kick's force curve and level, the six spring sets, Heat's howl, preset levels.
- **Ono** 2.1.0 (`docs/CANTRIPS.md`): Talk on your own line and without one, the seven tongues, the Elf, Dwarf and Critter and the 16 Talk presets by ear; Your Voice on real grunts, Auto Voice's throat; grunts of its own for Auto Voice (about 60, recorded by you).
- **Forsaken** 0.4.0 (`docs/FORSAKEN.md`): Best spot and By itself on real recordings, the 0.4 s between two sounds; the ten endings, preset levels (Overload is about +7 dB), and how the endings sit in surround.
- **Horizon** 1.7.0 (`docs/CANTRIPS.md`): the live fall on real tracks: how it starts and lands, the last echo's level over the returning track, Repeat While Falling on loops.
- **Reaver** 2.6.0 (`docs/REAVER.md`): the two modes in a DAW, and its price now that it holds Castbound too (retired 2026-12-28). The gear pop-ups of the other kit plugins still open without `GearPopup` (`docs/KIT.md`).
- **Reach** 2.0.0 (`docs/CANTRIPS.md`): The Core on real voices, the five new presets and their levels, the gap when you change machine. Release it together with Liturgy: MORE IN LITURGY opens the home page until Liturgy has its own.
- **Loot** 3.2.0 (`docs/BATCH2_PLUGINS.md`): the eight melodies of each Kind by ear, with your own sounds loaded too.
- **Farcall** 4.0.0 (`docs/CANTRIPS.md`): the angle in stereo, headphones and surround, how far the place leans, The Abyss without its storm.
- **Gnomicide** 1.16.0 and **Bonecrawl** 1.19.0 (`docs/CANTRIPS.md`): preset levels, now that Mood works (up to 10 dB quieter) and Battle Sounds is 10 dB lower.
- **Lich** 4.1.0 (`docs/LICH.md`): the twelve creature voices a pick now sets, the new voice on your own recordings, the four growls, the 30 presets and their levels, how strong Under and Pack are.
- **Cataclysm** 3.0.0 (`docs/CATACLYSM.md`): the one dial by ear on real hits, voices and full mixes, and an old 2.x session opened in a DAW.
- **Coven** 1.12.0 (`docs/COVEN.md`): Match and Glue on real layers, how fast the memory lets go; next: one Amount for the whole stack. Its PDF manual and picture still show 1.11.
- **Puppeteer** 2.0.0 (`docs/PUPPETEER.md`): the new window, a duplicated track and a reopened project in a DAW; Masonry, Hollow and Pan71 moved by ear.
- **Sanctum 2** 2.1.0 (`docs/SANCTUM2.md`): the dials, the 49 presets and their levels, Movement and the chain's order by ear. The first Sanctum's 3D renders are in `retired/Sanctum`.
- **Slumber** 1.0.0 (`docs/SLUMBER.md`): the 16 presets, how wild a dream is, the six accidents and how loud they are; its price, or free.
- **Scour, Trim, Warband's Recruits**: on real microphones, noise, bleed, voices and recordings. Trim 0.6.0: how soon Auto Balance locks, and on what.

Still to build or decide:
- **The grimoire look** (`docs/design-system/grimoire-skin.md`): done; the Pillars stay 3D with its lettering. Covers and manuals show the new windows, except Cabal (its manual text is behind too); 19 more manuals still describe an older version (`docs/OPEN_ITEMS.md`, "Manuals behind").
- Cabal, later: borrow more from Pillars' own code (Anvil transients, Temper's split, Vault's reverb, Vane in surround, Fray's drives, Warden's limiter).
- **The five drum machines' rework** (`docs/MACHINES_REWORK.md`): all four parts built; tune the songs, the dice's taste and their levels from my notes. Cabal: a similar workflow later.
- Thud 1.15.0 (Click and Air follow the hit, a new Tube curve) and Warden 1.10.0 (presets set the Ceiling).
- Blinkstep 0.7.1 (redesigned; `docs/BLINKSTEP.md`): tune the failures, Ticks, preset levels and the Damage curve. Crema: a sidechain.
- The kit has no sidechain bus yet (wanted by the Prism duck, the Chisel detector and Crema).
- Glacier is free for now. Free or paid: Cabal, Caltrop, Colosseum, Deadfall, Scour, Forged, Palisade, Springald, Testudo. Sanctum 2: price, bundle, licence product 65 not wired. Bonecrawl may become paid.
- **Conflagration** 0.29.0 (`docs/CONFLAGRATION.md`): the new look, dice, Noise and Tone, the Drive modes and the 32 rebuilt presets; tune Fire, the match, the window, the 24 transition and 25 burn patches from my notes; left for release: price, bundle, its key and a build.
- Conflagration is meant to be paid (product 54), but its key is off while testing: restore the `product` line in `ConflagrationProcessor.h`.
- Marks for Puppeteer's movement on sliders, choices and switches (only knobs show it now): a later round.
- Warband (keep its current art): a polish pass was offered (parameter smoothing, click-free bypass and preset switches first), and its manual PDF needs a rebuild for Recruits.

Known and left:
- Vault is about 5 dB wetter in 7.1 than in stereo, on purpose. Scour's and Atlas's limits are in their docs.
- Loading several files one by one with `sk::render::loadFileToSlot` can keep only the last: decode them all and call `setMemorySlots` once, as Starchaser does.
- Revenant's Live mode "stops in the middle" was never reproduced offline: ask which host.
- After changing a Conflagration preset, run `tests/gen_layouts.cpp write .../ConflagrationLayouts.h`, then run it again to check, and redo `ConflagrationTrims.h` with `tests/gen_trims.cpp`.

## Where things are
- UI look: `docs/design-system/README.md` (and `light-skin.md` for the parchment Light skin) (tokens in `tokens.json`, a page per control in `components/`). Read it before any editor or UI work and use its token names. Don't restyle existing plugins unprompted.
- Docs in `docs/`: most plugins have `<NAME>.md` (design, API, verdict rules); small ones are in `CANTRIPS.md`, the ones without the kit in `STANDALONES.md`, Pillars II in `CONSOLE2.md`, older books in `NEW_PLUGINS.md`, `BATCH2_PLUGINS.md` and `BATCH4_PLUGINS.md`. Also `KIT.md`, `DAW_SETUP.md` (VST3 categories, descriptions, REAPER and Live tags), `AUDIT_ROOMS.md`. `VERSIONS.md` (versions and changelog) stays at root. The React studio app lives in `web/`.
- Preset lists (all but Pillars and Cabal) open as one 640 x 720 two-column panel: build a `juce::PopupMenu` and hand it to `sk::presetPanel::show` (`SkPresetPanel.h`). The kit selectors already do.
- Text size and window size: `sk::kTextScale` (`Common/Source/SkText.h`) and `sk::kDefaultUiScale` scale every window.
- Plugins live in `plugins/<group>/<Plugin>/` (list the folder for what is in a group); each group has a workflow `Build <group>`. `console` is sold as Pillars (bundle key `console` 206), `console2` as Pillars II (`console2` 207), both 25 USD a plugin. Retired plugins live in `retired/<Plugin>/`, are never built, and some engines there are still included by live plugins (Farcall, Upmix71, Conflagration, Cabal), so don't delete them.
- Cabal FX is retired; its `CABAL_FX` code is still in `Cabal/Source` and is not built.
- Cabal's Impact plays Testudo, Caltrop, Palisade, Springald and Deadfall (`Cabal/Source/ImpactEngine.h`): a change to their sound bumps `Cabal`.
- Cabal also plays Forged's models and the retired Gurdy's (`retired/Gurdy/Source/GurdyEngine.h`), in `Cabal/Source/SpiritOrganic.h`: a change that alters their sound bumps `Cabal` too.
- Cabal also runs Anvil, Vault, Warden's limiter, Crema (`CremaBands.h`), Hailstone's patterns (`retired/Hailstone`), Ashes' FFT (`retired/Ashes`), Gnomicide's voice (`GnomicideVoice.h`), Reaver and the Springald and Deadfall machines: a change that alters their sound bumps `Cabal` too.
- Reach plays Liturgy's engine (`rch::Machines` in `ReachDsp.h`): a change to Liturgy's sound bumps `Reach`.
- Each plugin: `plugin.cmake`, `VERSION`, `Source/` with
  `*Params.h` (parameters, presets, help), `*Dsp.h` (engine), `*Processor.h`
  (traits), `*Editor.h/.cpp` (UI). Add a plugin: its folder, a line in
  `CMakeLists.txt`, an input in its group's `.github/workflows/build-<group>.yml`, an entry added by hand to the last `build-set-N.yml`, a `VERSIONS.md` row, its doc section, its VST3 categories and a line in `Common/descriptions.cmake` (see `docs/DAW_SETUP.md`).
- Warband, Upmix71, Matterize, QuickSolo71, DownmixCheck, Masonry, Pan71, Hollow, Scribe and Apothecary do not use the kit and have their
  own code (Warband's `WarbandUI.h`, `WarbandDsp.h`).
- Website (`website/`): a manual (PDF), a readme and a cover per plugin from `website/plugins/<Name>.json` (`website/README.md`; `NODE_PATH=$(npm root -g) node website/build.mjs <Name>`, one name at a time).
- `tools/keygen.py`: license key generator (never run it with real secrets here).
- `tools/screenshots/`: draws every plugin's real window to a PNG on Linux (no DAW; `run.sh`, on request only, about 15 minutes the first time) and lists layout faults; `--install` copies the images to `website/screens/` (then `node website/build.mjs`). See its README.
