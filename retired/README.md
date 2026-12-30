# Retired plugins

Source kept, **not built**. Nothing in this folder is listed in `CMakeLists.txt` or in any workflow, so none of it can be built by accident.

| Folder | Was | Why it is here |
|---|---|---|
| Alembic | Cantrips II | review pass 2026-11-11 |
| Hearth | Book I | review pass |
| Incant | Book I | review pass |
| Inferno | Book III | review pass (its editor is already on the wide Hand) |
| ItsComing | cantrip | review pass; its engine is still used by Conjure's rack |
| Polymorph | cantrip | review pass; its engine is still used by Conjure's rack |
| Distance | Cantrips III | merged into Farcall |
| Haunt | Book I | merged into Farcall; Farcall includes its engine |
| Weathercaller | Book I | merged into Haunt; Haunt includes its engine |
| Leviathan | alternative | 2026-12-02: retired again (was Book II, then a Rite); `website.json` is in its folder |
| Thalassa | alternative | 2026-11-16: retired before any build; its doc is `THALASSA.md` here |
| Behemoth | cantrip | 2026-11-18: retired; its engine (`BehemothDsp.h`) is still used by Conjure's rack |
| Visage | Cantrips III | 2026-11-21: retired. Its licence product (43 `visage`) stays in `SkLicense.h` and `tools/keygen.py`; its art is `Source/VisageArt.h`; docs in `docs/CANTRIPS.md`; website file `website/plugins/Visage.json` not built |
| Sporedom | cantrip | 2026-11-13: very boring, does almost nothing; its sim (`SporedomSim.h`) and art stay for reference |

**Engines that live plugins still include** (do not delete them): `Haunt/Source/HauntDsp.h` and `Weathercaller/Source/WeathercallerDsp.h` (Farcall), `Polymorph/Source/PolymorphDsp.h`, `ItsComing/Source/ItsComingDsp.h` and `Behemoth/Source/BehemothDsp.h` (Conjure's rack), `Canopy/Source/CanopyDsp.h` and `CanopyParams.h` (Upmix71's Canopy mode and its presets, Conflagration's Nave).

**To bring one back:** `git mv retired/<Name> plugins/<group>/<Name>`, add its line to `CMakeLists.txt`, an input to its group's workflow, a row in `VERSIONS.md`, and fix the include paths in Farcall or Conjure if it is one of the four engines above (for Canopy: `plugins/standalones/Upmix71/plugin.cmake` and `plugins/alternative/Conflagration/Source/ConflagrationSurround.h`). Offline tests still compile with the commands in their first line (paths in those lines now start `retired/`).
| HollowB, MasonryB, AtlasB | (was `plugins/versionb`) | 2026-11-20 retired: version B of the room plugins, built to compare with the originals; the originals (Hollow 1.10.0, Masonry 1.12.0, Atlas 1.2.0) now have every fix, so B was the same sound |
| Whorl | alternative | 2026-11-23 merged into Slumber (0.10.0): its engine and parameter table are Slumber's second stage (`plugins/cantrips/Slumber/Source/WhorlDsp.h`, `WhorlParams.h`: copies, the retired folder keeps the old plugin and its test) |
| TemperOld | cantrip | 2026-11-23 the three-band transient shaper (Temper 1.1.8: its engine, editor and tests), replaced by Temper 2.0.0, a spectral splitter; never built from here |
| Augur | alternative | 2026-12-02: retired; docs in `retired/Augur/AUGUR.md` |
| Fracture | Cantrips III | 2026-12-02: retired; docs in `docs/CANTRIPS.md` |
| Gauntlet | Book II | 2026-12-02: retired |
| Delve | alternative | 2026-12-21: retired; docs in `DELVE.md` here, website file `website.json`, offline test in `tests/` (paths now start `retired/`) |
| Legion | Book III | 2026-12-02: reworked into Biome (`plugins/alternative/Biome`): an ambience made of your own sounds instead of an army |
| Plate | Cantrips III | 2026-12-02: retired |
| Quarrel | Cantrips III | 2026-12-02: retired (the shared export code `SkRiteExport.h` stays in the kit) |
| Rift | Cantrips III | 2026-12-02: retired |
| Tumbler | Cantrips III | 2026-12-02: retired |
| Undercroft | Cantrips III | 2026-12-02: retired |
| Conjure | instrument | 2026-12-02: retired; the instrument layer (`SkInstrument.h`, `summoner_add_instrument`) stays in the kit |
| Hallmark | cantrip | 2026-12-26: retired (was 1.7.3, free, code `Hlmk`, the master-bus export guard); its doc stays in `docs/CANTRIPS.md`, `website.json` is in its folder. It was what covered Loudmark's export guard, so that job now falls to Apothecary and Downmix Check |
| Loudmark | standalone | 2026-12-02: retired: Hallmark (export guard, exact passes), Apothecary (Spec Master, loudness, LRA) and Downmix Check cover it; its meters and match are in its folder |
| Portal | Book II | 2026-12-02: retired: no clear use; Atlas (doors between rooms) and Farcall (through a wall or a corner) do the job |
| Shroom | Cantrips III | 2026-12-02: folded into Vessel 2.0.0 (per-zone Splash and Pool) and retired |
| Penrose | cantrips2 | 2026-12-15: retired (was 1.x, endless Shepard pitch; its idea lives on in Grindstone's Stairs, Ouroboros's Climb and Conflagration's Stair, which share the kit's `SkShepard.h`; nothing includes Penrose's code) |
| Canopy | alternative | 2026-12-14: retired (was 1.13.1, licence product 45 `canopy`, which stays in `SkLicense.h` and `tools/keygen.py`); its engine stays in use: Upmix71's Canopy mode and Conflagration's Nave include `retired/Canopy/Source/CanopyDsp.h`. Docs in `docs/CANOPY.md`; website file `website/plugins/Canopy.json` not built |
| Shellshock | cantrips3 | 2026-12-21: retired (was 1.x, free; the listener-is-hurt effect: Concussion, Underwater, Drunk, Panic, Dying); Dwindling's Failing Radio / Machine live on in the other plugins that took them; nothing includes its engine |
| Harbinger | batch4 | 2026-12-23: retired (was 1.24.3, free; the rise-and-impact generator); docs in `retired/Harbinger/HARBINGER.md`; website file `website/plugins/Harbinger.json` not built; nothing includes its engine |
| CabalFX | instruments | 2026-12-26: retired (was 1.3.1; Cabal as an effect on a track); its code stays in `plugins/instruments/Cabal/Source` behind `CABAL_FX` and is no longer built; website file `website.json` is in its folder |
| Bramble | cantrips | 2026-12-28: retired (was 1.11.1, free; bush foley from synthesized leaf contacts): not good enough to release; docs in `docs/CANTRIPS.md`, `website.json` is in its folder; nothing includes its engine |
| BellOfSilence | cantrips3 | 2026-12-28: retired (was 1.8.1, free; the hush for foley): not useful enough to release, Anvil's transient shaping does most of its job; docs in `docs/CANTRIPS.md`, `website.json` is in its folder; nothing includes its engine |
| Changeling | cantrips2 | 2026-12-28: retired (was 1.17.1, paid; the live repetition killer). Its licence product `changeling` stays in `SkLicense.h` and `tools/keygen.py`; docs in `docs/CANTRIPS.md`, `website.json` is in its folder; nothing includes its engine |
| Effigy | cantrips3 | 2026-12-28: retired (was 0.4.0, free; a sound performed with the mouth, heard in another material); docs in `docs/CANTRIPS.md`; nothing includes its engine |
| Chantry | console | 2026-12-28: retired (was 1.31.0, paid, code `Chnt`; chorus, flanger, comb, choir and reverb on one Density axis): it did not do enough while a sound plays. Replaced by Chantry 2 (`plugins/console/Chantry2`, its own plugin id, the same licence product 57). Docs in `docs/CANTRIPS.md`, `website.json` is in its folder; nothing includes its engine |
| Conflux | alternative | 2026-12-28: retired (was 1.23.4, paid, code `Cnfx`; the modular ritual of nineteen effects). Eight of its engines live on, copied and cut down, in Chantry 2 (`ChantryFx.h`). Its licence product 13 stays in `SkLicense.h` and `tools/keygen.py`; docs in `docs/CONFLUX.md`, `website.json` is in its folder; nothing includes its engine |
| Masquerade | alternative | 2026-12-28: retired (was 2.5.1, paid, code `Mumr`; one voice line into up to 16 character takes, or live): the weakest of the three voice changers beside Aether and Lich. It includes Aether's engine (`plugins/alternative/Aether/Source/AetherEngine.h`), not the other way round. Its licence product 26 stays in `SkLicense.h` and `tools/keygen.py`; docs in `docs/MASQUERADE.md`, `website.json` is in its folder; only `plugins/alternative/layouts_test.cpp` can still include its engine |
| Castbound | batch2 | 2026-12-28: retired (was 1.22.0, paid, code `Cstb`; a whole spell from one sound): it is Reaver's Spell mode since Reaver 2.5.0 (`plugins/cantrips3/Reaver/Source/Spell*.h`). Its licence product 11 stays in `SkLicense.h` and `tools/keygen.py`, and its key opens Reaver; docs in `docs/BATCH2_PLUGINS.md`, `website.json` is in its folder; only Reaver's test (`plugins/cantrips3/Reaver/tests/t_modes.cpp`) still includes its engine |
| Throng | cantrips3 | 2026-12-29: retired (was 1.3.1, free, code `Thro`; any voice becomes a choir, a chant or a crowd of up to sixteen people); it had no licence product and no website file; docs in `docs/CANTRIPS.md`; nothing includes its engine |
| Ashes | instruments | 2026-12-29: retired (was 0.8.0, free, code `Ashe`; a resynth that takes a sound apart and plays it from MIDI, with Afterimage). Its FFT stays in use: Cabal, Cabal Bench and Cabal Bench FX include `retired/Ashes/Source/AshesAnalysis.h`, so don't delete it. No licence product, no website file; docs in `docs/ASHES.md` |
| AshesFX | instruments | 2026-12-29: retired (was 0.8.0, free, code `AshX`; Afterimage as an effect). Built from `retired/Ashes/Source` (`../Ashes`), so move the two back together. No licence product, no website file; docs in `docs/ASHES.md` |
| Carrion | instruments | 2026-12-29: retired (was 0.9.0, free, code `Crrn`; creature bodies in motion from physical models). No licence product, no website file; docs in `docs/CARRION.md`; nothing includes its engine |
| Pestilence | instruments | 2026-12-29: retired (was 0.8.0, free, code `Pstl`; swarms round the listener). No licence product, no website file; docs in `docs/PESTILENCE.md`; nothing includes its engine |
| Gurdy | instruments | 2026-12-29: retired (was 0.8.0, free, code `Grdy`; a medieval groovebox, every sound synthesized). Its engine stays in use: Cabal, Cabal Bench and Cabal Bench FX play its Hurdy-gurdy, Shawm and Old lute from `retired/Gurdy/Source/GurdyEngine.h`, so don't delete it. No licence product, no website file; docs in `docs/GURDY.md` |
| Tongues | cantrips2 | 2026-12-30: retired (was 1.17.1, paid, code `Tngs`; your voice re-spoken in an invented language): it is Ono's Talk since Ono 2.1.0 (its engine, unchanged, is `plugins/cantrips2/Ono/Source/OnoTongues.h`, played by Retro). Its licence product 39 stays in `SkLicense.h` and `tools/keygen.py`, and its key opens Ono; docs in `docs/CANTRIPS.md`, `website.json` is in its folder; only Ono's test (`plugins/cantrips2/Ono/tests/t_talk.cpp`) still includes its engine |
