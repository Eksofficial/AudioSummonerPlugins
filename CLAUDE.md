# Audio Summoner plugins

JUCE 8.0.6 VST3 effects (C++17), most built on the Summoner Kit in
`Common/Source/SummonerKit`. Read `docs/KIT.md` for how the kit fits together
before opening its headers; open only the parts a task needs.

## Rules (always)
- Push to `main` (a cloud session may be limited to its own `claude/...` branch: then push there and ask me before touching `main`). Never trigger GitHub builds: every workflow is
  `workflow_dispatch` only, and new ones must stay that way.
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
- No local JUCE/VST3 builds, screenshots or headless UI runs unless I ask.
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
- Builds: workflows `Build All` (matrix of every plugin: add a new plugin to it), `Build Selected` (type names), `Build Set 1`, `2`, `3` (20 plugins each, oldest first; run `python3 tools/gen-build-sets.py` after adding a plugin), the group workflows, and `Clean Artifacts` (one click to delete old artifacts and runs). Artifacts expire after 7 days (`build-plugin.yml`). Offline test recipe: `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/<group>/<Plugin>/Source plugins/<group>/<Plugin>/tests/<test>.cpp`.
- Keep answers short; list only what I need to act on.

## Open items
- Review pass (2026-11-11): Alembic, Hearth, Incant, Inferno, ItsComing, Polymorph, Distance, Haunt, Weathercaller and Sporedom, and on 2026-11-16 Leviathan and Thalassa, are retired: they live in `retired/` (see its README), in no CMake line or workflow. Farcall still includes Haunt's and Weathercaller's engines and Conjure's rack includes Polymorph's and ItsComing's. Waiting on: samples for Legion/Siegecraft/Plate (Plate takes your own recordings now), the window mockups (published artifact; Book II option A chosen) before the shared UI is rebuilt. Ignored for now: Legion arm input, Tongues. See VERSIONS.md "Review pass 1 and 2".
- Leyline 1.0.0 (2026-11-16, was Plumb, group `cantrips`, docs in `CANTRIPS.md`): a simplified look-ahead voice leveler (Level, Strength, Range, Speed; Herald without the performance model). Engine tested offline on synthetic voices; editor not compiled (no JUCE here). To do: a first build, then audition on real voices (breaths, whispers, shouts, noisy rooms) and tune from notes.
- Channel layouts (2026-11-17): every kit plugin, Loudmark, Apothecary, Warband and (quad output) Masonry/Hollow/Pan71 now take LFE only, mono, stereo, quad, 5.0, 5.1 and 7.1 placed by type (VERSIONS.md "Channel layouts"); 51 plugins bumped MINOR. Engines tested offline; the JUCE side (SkProcessor.h, the standalone processors) is not compiled: expect a possible compile error on the first build. Stereo effects still write only the front pair on any multichannel track (as on 5.1). Left alone: Matterize. (Upmix71 1.6.0 takes quad and 5.1 input; QuickSolo71 1.4.0 and DownmixCheck 1.4.0 take 5.1; JUCE side not compiled.)
- Hallmark 1.0.0 (2026-11-17, group `cantrips`, docs in `CANTRIPS.md`): the master-bus export guard (peak -1 dBFS, loudness floor max (Mix + 3, -16) MM, MEASURE passes, verdict and seal; 1, 2, 6, 8 channels). Engine tested offline on synthetic sounds; editor not compiled (no JUCE here). To do: a first build, then audition on real assets in REAPER (does the limiter's work at the floor sound clean? does the pass end on transport stop in a render-less play?) and tune from notes.
- Bell of Silence 1.0.0 (2026-11-16, group `cantrips3`, a Rite; docs in `CANTRIPS.md`): swallows the wearer's footsteps, cloth and steel, with a Silence switch and a muffled bell. The look is from a picture you sent (stipple hand and bell on a black card with a gold border). Engine tested offline on synthetic foley; editor not compiled (no JUCE here). To do: a first build, then audition on real foley and tune from notes.
- Rework 2026-11-18, none built or seen (send compile errors in one batch and screenshots): Slumber 0.6.0, Reaver 1.4.0, Vessel 1.9.0 and Farcall 2.4.0 are wide Hand on a card; Loot 2.0.0 is a Rite (SOUND and LAYERS buttons, 11 dials).
- Retired 2026-11-18: Behemoth (its engine stays for Conjure's rack) and Ring-song, both in `retired/`.
- Forge-fire 1.5.0 (2026-11-17, reworked after a note that 1.1.0 sounded worse: the metal is additive, the band stage no longer filters the sound, every Mix defaults to 100 % and gentle, new Wet; group `cantrips3`, a Rite; docs in `CANTRIPS.md`): a hit split into Attack / Pump / Sustain and then into Low / Mid / High, six slots, each with an effect: a modal metal bank, Saturate (seven flavors), Squash (an over-the-top compressor) and Pitch Drop; ARM INPUT or a dropped file feeds a stem export (the three bands or the three layers, mono files to drag out). Engine tested offline on synthetic sounds; editor not compiled (no JUCE here). New opt-in kit header `SkCard.h` and Node hooks. To do: a first build, audition on real foley, then choose the next effects (a gate, bit crush, a spring or plate, a delay).
- Shroom 1.0.0 (2026-11-18, was Loom, group `cantrips3`, a Rite, free; docs in `CANTRIPS.md`): an EQ, compressor and transient shaper as one grid (8 bands x the 3 phases of a hit, a Gain and a Squeeze per cell, ordinary EQ filters in series, no multiband split); Bell of Silence's card with a spotted mushroom (the gills are the control). Engine tested offline on synthetic sounds; editor not compiled (no JUCE here). To do: a first build, then audition on real drums, voices and a mix and tune from notes.
- Slumber 0.2.0 (2026-11-17, group `alternative`, effect only; docs in `docs/SLUMBER.md`): an ambience bed from any sound (drone, 5 s looper, filter, resonator, Tape/BBD/Digital echo, Freeze, Fog). Engine tested offline on synthetic sounds; the Rite editor (a red-on-black card with a sleeper under 16 eyes, from a picture you sent) is written and wired into CMake and the workflows but not compiled (no JUCE here). To do: a first build (send compile errors in one batch), then audition on real material and tune from notes; the website file.
- Canopy 1.0.0 (2026-11-17, group `alternative`, a Rite, free; docs in `docs/CANOPY.md`): a live stereo or quad to 5.1 / 7.1 upmixer for film and games (centre, ambience behind you, a room, LFE; Slumber's card in moss green with eight speaker lights). Engine tested offline on synthetic mixes; editor not compiled (no JUCE here). To do: a first build, then audition on real dialogue, score and ambience and tune from notes.
- Folder pick (2026-11-17, UCS first 2026-11-18, official list 2026-11-18): Siegecraft 1.19.0 and Legion 2.13.0 can fill their banks from a folder of your own sounds (FOLDER... / RESHUFFLE; `SkFolder.h`, `SkFolderUI.h`); UCS-named files (CRWDWalla_, DSGNStngr_) are placed by CatID first. The CatIDs come from the official UCS v8.2.1 list (`SkUcs.h`); the bank-to-CatID choices are mine and the category ranges are first guesses, untried on a real library; editor not compiled.
- Bonecrawl and It's Coming may become paid (they'd need license products; never commit keys).
- Warband polish pass offered (parameter smoothing, click-free bypass and preset switches first); not started. Keep Warband's current art.
- **New or reworked 2026-11-16, none built or heard yet (editors syntax-checked only; expect a few compile errors on the first build, send them in one batch):** Aether 1.1.0 (live pitch and formant shifter, group `alternative`; Weight and Punch for pitching down), Reaver 1.1.0 (melee swing designer, an effect only; `cantrips3`), Revenant 1.1.0 (reversed-reverb swell before phrases: Render mode = ARM INPUT, play once, drag out; Live mode = look-ahead latency; `alternative`), Farcall 2.0.0 (Crypt folded in: Material, Opening, Jitter; new wide Hand window), Masquerade 1.2.0 (Pitch Steadiness, then Glide, Pitch Tracking, Sibilance and Plosives from a note about pitch jumping too fast; unproven on a real voice), Conflux 1.13.0 (Match Loudness on by default; every Manifestation has a fuller ring and lane; 20 new). Docs: `docs/AETHER.md`, `REAVER.md`, `REVENANT.md`.
- Known and not fixed: Revenant Live mode "stops in the middle" in a DAW could not be reproduced offline (ask which host); Conflux "effects sound like nothing" is subjective: tune from notes on which Manifestations are too plain.
- Website: manuals, readmes and covers exist for Aether, Reaver and Revenant (cover shown until a real window screenshot is at `website/screens/<Name>.png`); the Farcall 2.0, Masquerade 1.1 and Conflux 1.13 manuals are not updated; Exorcist and Apothecary have no website file. `website/out/` (50 MB of generated files) is tracked.
- Repo cleanup: `*.f64` test dumps are ignored now (140 MB is still in history; rewriting history is a force-push, not done); 15 old `ccr-...` remote branches and a few finished `claude/...` branches can be deleted.
- Vessel (EQ + compressor + transient shaper in one liquid vessel, with Storm; loudness side after BOOM Library Uberloud; group `alternative`, docs in `CANTRIPS.md`): 1.0.0 written (engine tested offline; editor syntax-checked only). To do: a first build, Link, then audition. It overlaps Sieve at high Focus.

- The Hand (2026-11-12): two layouts, both at 900 x 624 on `frame = 3` (`skc::wideHand`; see VERSIONS.md "The Hand" and docs/design-system). Wide Hand (a plate over a row of cards, each with a picture that follows its settings; extras in a gear popup): Beastiary, Siegecraft, Castbound, Gauntlet, Portal, Legion, Liturgy, Farcall (plate on a card), Vessel, Slumber and Reaver (on the rite card). Grand Hand (plate + three macro cards + a big card for the selected layer or module, `wideCard(..., span = 2)`): Lich, Harbinger, Conjure, and Conflux's Ritual tab (its other tabs stay, in a plate). Cantrips (pixel scene kept; corner dot, wax seal, drawer cards) and Rites (Aether, Revenant, Loot, Canopy...) have the family marks only. Classic is gone from every kit plugin (standalones keep it). All text is `sk::kTextScale` (Common/Source/SkText.h, 1.10) times its design size, in the kit and the standalones, and windows open at `sk::kDefaultUiScale` (1.15); change those two numbers to scale them. Several windows are syntax-checked only; send screenshots, fixes in batches.

## Where things are
- UI look: `docs/design-system/README.md` (tokens in `tokens.json`, a page per control in `components/`). Read it before any editor or UI work and use its token names. Don't restyle existing plugins unprompted.
- Docs in `docs/`: `NEW_PLUGINS.md` (Batch I: Beastiary, Siegecraft, Haunt,
  Incant, Hearth, Weathercaller), `BATCH2_PLUGINS.md`, `BATCH3_PLUGINS.md`
  (Legion; Inferno retired), `BATCH4_PLUGINS.md` (Liturgy, Harbinger), `EXORCIST.md` (Exorcist - Voice: design, API, verdict rules), `HERALD.md` (Herald - Voice: the dialogue rider, design, API, verdict rules), `COVEN.md` (Coven - SFX: layer-stack coordinator, design, API, verdict rules), `MASQUERADE.md` (Masquerade - Voice: NPC variants of one voice, design, API, verdict rules), `AETHER.md` (Aether: the pitch engine and why it was rewritten), `REAVER.md`, `REVENANT.md` (the look-ahead and the render path), `DAW_SETUP.md` (VST3 categories, descriptions, REAPER tags file, Live tags), `STANDALONES.md` (Downmix Check, Loudmark, Apothecary, Masonry, Pan71, Hollow, Ambience Bed), `APOTHECARY.md` (Apothecary - Mix), `CONJURE.md` (Conjure, the instrument: plan, decisions and status), `CANTRIPS.md` (the small ones, and Cantrips II:
  Corruption, Congregation, ONO, Grindstone, Tongues, Ouroboros, Farcall, Penrose, Changeling, Wayfarer, and Cantrips III: Quarrel, Plate, Undercroft; Alembic and Distance are retired but still described), `KIT.md`, `CANOPY.md` (Canopy: the upmix design), `CONFLUX.md` (Conflux, the modular ritual host: plan and what was built; `conflux-mockup.html` is its UI mockup, `conflux2-mockup.html` the planned Conflux 2 window), `REWORK_GAUNTLET_DESCENT.md` (designs for Gauntlet 1.3 and Descent 1.2; built, not compiled yet). `VERSIONS.md` (versions and
  changelog) stays at root. The React studio app lives in `web/`.
- Retired plugins live in `retired/<Plugin>/` (never built). Plugins live in `plugins/<group>/<Plugin>/`; groups: `standalones`,
  `batch1`, `batch2`, `batch3`, `batch4`, `cantrips`, `cantrips2`, `cantrips3` (Quarrel, Plate, Undercroft, Reaver, BellOfSilence, ForgeFire, Shroom), `alternative` (Conflux, Vessel, Exorcist, Herald, Masquerade, Coven, Aether, Revenant, Slumber, Canopy), `instruments`.
- Each plugin: `plugin.cmake`, `VERSION`, `Source/` with
  `*Params.h` (parameters, presets, help), `*Dsp.h` (engine), `*Processor.h`
  (traits), `*Editor.h/.cpp` (UI). Add a plugin: its folder, a line in
  `CMakeLists.txt`, an input in its group's `.github/workflows/build-<group>.yml`, its name in `build-all.yml` (then `python3 tools/gen-build-sets.py`), a `VERSIONS.md` row, its doc section, its VST3 categories and a line in `Common/descriptions.cmake` (see `docs/DAW_SETUP.md`).
- Warband, Upmix71, Matterize, QuickSolo71, DownmixCheck, Loudmark, Masonry, Pan71, Hollow and Apothecary do not use the kit and have their
  own code (Warband's `WarbandUI.h`, `WarbandDsp.h`).
- Website (`website/`): a manual (PDF), a readme and a cover per plugin from `website/plugins/<Name>.json` (`website/README.md`; `NODE_PATH=$(npm root -g) node website/build.mjs <Name>`, one name at a time).
- `tools/keygen.py`: license key generator (never run it with real secrets here).
