# Audio Summoner plugins

JUCE 8.0.6 VST3 effects (C++17), most built on the Summoner Kit in
`Common/Source/SummonerKit`. Read `docs/KIT.md` for how the kit fits together
before opening its headers; open only the parts a task needs.

## Rules (always)
- Push to `main`. Never trigger GitHub builds: every workflow is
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

## How we work (to save usage)
- No local JUCE/VST3 builds, screenshots or headless UI runs unless I ask.
- Test engines offline: each `*Dsp.h` is plain C++ (no JUCE), so compile a
  small test with `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I <Plugin>/Source`
  and render every mode and preset: check for NaN, levels, CPU, and that
  seeds repeat. A quick `-fsyntax-only` check of UI code is fine if JUCE is
  already present.
- Read only the files and line ranges a task needs; don't re-read files
  already seen in the conversation.
- The existing plugins have been auditioned in a DAW; new ones start unauditioned. I tune from listening notes.
- Keep answers short; list only what I need to act on.

## Open items
- Review pass (2026-11-11): Alembic, Hearth, Incant, Inferno, ItsComing, Polymorph, Distance, Haunt and Weathercaller are retired: they live in `retired/` (see its README), in no CMake line or workflow. Farcall still includes Haunt's and Weathercaller's engines and Conjure's rack includes Polymorph's and ItsComing's. Waiting on: samples for Legion/Siegecraft/Plate (Plate takes your own recordings now), the window mockups (published artifact; Book II option A chosen) before the shared UI is rebuilt. Ignored for now: Legion arm input, Tongues. See VERSIONS.md "Review pass 1 and 2".
- Bonecrawl and It's Coming may become paid (they'd need license products;
  never commit keys).
- Warband polish pass offered (parameter smoothing, click-free bypass and
  preset switches first); not started. Keep Warband's current art.

- Vessel (EQ + compressor + transient shaper in one liquid vessel, with Storm; loudness side after BOOM Library Uberloud; group `alternative`, docs in `CANTRIPS.md`): 1.0.0 written (engine tested offline; editor syntax-checked only). To do: a first build, Link, then audition. It overlaps Sieve at high Focus.

- Thalassa (2026-11-16, group `alternative`, docs in `docs/THALASSA.md`): underwater ambience and propagation, new to replace Leviathan for that use. 1.0.0 written (engine tested offline; editor not compiled, no JUCE here). To do: a first build, send screenshots, audition; tune `kAbsBoost`, `kLossScale` and levels from listening notes.

- The Hand (2026-11-12): two layouts, both at 900 x 624 on `frame = 3` (`skc::wideHand`; see VERSIONS.md "The Hand" and docs/design-system). Wide Hand (a plate over a row of cards, each with a picture that follows its settings; extras in a gear popup): Beastiary, Siegecraft, Castbound, Gauntlet, Leviathan, Loot, Portal, Legion, Inferno (retired), Liturgy. Grand Hand (plate + three macro cards + a big card for the selected layer or module, `wideCard(..., span = 2)`): Lich, Harbinger, Conjure, and Conflux's Ritual tab (its other tabs stay, in a plate). All syntax-checked only; none seen in a build yet (send screenshots, fixes in batches). Cantrips (pixel scene kept; corner dot, wax seal, drawer cards) and Rites (Vessel included) have the family marks only. Classic is gone from every kit plugin (standalones keep it). All text is `sk::kTextScale` (Common/Source/SkText.h, 1.10) times its design size, in the kit and the standalones, and windows open at `sk::kDefaultUiScale` (1.15); change those two numbers to scale them.

## Where things are
- UI look: `docs/design-system/README.md` (tokens in `tokens.json`, a page per control in `components/`). Read it before any editor or UI work and use its token names. Don't restyle existing plugins unprompted.
- Docs in `docs/`: `NEW_PLUGINS.md` (Batch I: Beastiary, Siegecraft, Haunt,
  Incant, Hearth, Weathercaller), `BATCH2_PLUGINS.md`, `BATCH3_PLUGINS.md`
  (Legion, Inferno), `BATCH4_PLUGINS.md` (Liturgy, Harbinger), `EXORCIST.md` (Exorcist - Voice: design, API, verdict rules), `HERALD.md` (Herald - Voice: the dialogue rider, design, API, verdict rules), `THALASSA.md` (Thalassa: underwater ambience), `COVEN.md` (Coven - SFX: layer-stack coordinator, design, API, verdict rules), `MASQUERADE.md` (Masquerade - Voice: NPC variants of one voice, design, API, verdict rules), `DAW_SETUP.md` (VST3 categories, descriptions, REAPER tags file, Live tags), `STANDALONES.md` (Downmix Check, Loudmark, Apothecary, Masonry, Pan71, Hollow, Ambience Bed), `APOTHECARY.md` (Apothecary - Mix), `CONJURE.md` (Conjure, the instrument: plan, decisions and status), `CANTRIPS.md` (the small ones, and Cantrips II:
  Corruption, Congregation, ONO, Grindstone, Tongues, Ouroboros, Farcall, Penrose, Changeling, Wayfarer, Alembic, and Cantrips III: Distance, Quarrel, Plate, Undercroft), `KIT.md`, `CONFLUX.md` (Conflux, the modular ritual host: plan and what was built; `conflux-mockup.html` is its UI mockup, `conflux2-mockup.html` the planned Conflux 2 window), `REWORK_GAUNTLET_DESCENT.md` (designs for Gauntlet 1.3 and Descent 1.2; built, not compiled yet). `VERSIONS.md` (versions and
  changelog) stays at root. The React studio app lives in `web/`.
- Retired plugins live in `retired/<Plugin>/` (never built). Plugins live in `plugins/<group>/<Plugin>/`; groups: `standalones`,
  `batch1`, `batch2`, `batch3`, `batch4`, `cantrips`, `cantrips2`, `cantrips3`, `alternative` (Conflux, Vessel, Exorcist, Herald, Masquerade, Coven), `instruments`.
- Each plugin: `plugin.cmake`, `VERSION`, `Source/` with
  `*Params.h` (parameters, presets, help), `*Dsp.h` (engine), `*Processor.h`
  (traits), `*Editor.h/.cpp` (UI). Add a plugin: its folder, a line in
  `CMakeLists.txt`, an input in its group's `.github/workflows/build-<group>.yml`, a `VERSIONS.md` row, its doc section, its VST3 categories and a line in `Common/descriptions.cmake` (see `docs/DAW_SETUP.md`).
- Warband, Upmix71, Matterize, QuickSolo71, DownmixCheck, Loudmark, Masonry, Pan71, Hollow and Apothecary do not use the kit and have their
  own code (Warband's `WarbandUI.h`, `WarbandDsp.h`).
- `tools/keygen.py`: license key generator (never run it with real secrets here).
