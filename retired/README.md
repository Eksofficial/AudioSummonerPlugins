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
| Leviathan | Book II | 2026-11-16 retired, 2026-11-17 brought back as `plugins/alternative/Leviathan` (cantrip-style Rite window); its website file is `website.json` there |
| Thalassa | alternative | 2026-11-16: retired before any build; its doc is `THALASSA.md` here |
| Behemoth | cantrip | 2026-11-18: retired; its engine (`BehemothDsp.h`) is still used by Conjure's rack |
| RingSong | cantrips3 | 2026-11-18 retired (never built or heard); 2026-11-19 taken out of retirement as `plugins/cantrips3/Aeolus`, rewritten from scratch (a ten-band Calm/Gale frequency shaper); only the card style and the licence product were kept |
| Sporedom | cantrip | 2026-11-13: very boring, does almost nothing; its sim (`SporedomSim.h`) and art stay for reference |

**Engines that live plugins still include** (do not delete them): `Haunt/Source/HauntDsp.h` and `Weathercaller/Source/WeathercallerDsp.h` (Farcall), `Polymorph/Source/PolymorphDsp.h`, `ItsComing/Source/ItsComingDsp.h` and `Behemoth/Source/BehemothDsp.h` (Conjure's rack).

**To bring one back:** `git mv retired/<Name> plugins/<group>/<Name>`, add its line to `CMakeLists.txt`, an input to its group's workflow, a row in `VERSIONS.md`, and fix the include paths in Farcall or Conjure if it is one of the four engines above. Offline tests still compile with the commands in their first line (paths in those lines now start `retired/`).
