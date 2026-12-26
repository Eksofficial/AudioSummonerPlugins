# Cabal 1.16.0: handoff (2026-12-26)

Read this, `CLAUDE.md` and only the parts of `docs/CABAL.md` a task needs. Do not reopen the old chat.

## State
- On `main`. No GitHub build was started. To try it: **Build Selected**, type `Cabal`.
- The full plugin has not been compiled for Windows or macOS; the Linux window harness and offline engine tests pass.

## What changed
| Where | Change | Code |
|---|---|---|
| Transient, Reverb, front room | simplified Anvil; Vault | `FxDynamics.h`, `FxSpace.h`, `CabalVault.h` |
| Output limiter | Warden's true peak | `console2/Warden/Source/WardenLimiter.h` |
| Weight knob | one-knob OTT (Crema), hard above 25 % | `CabalOtt.h`, `CremaBands.h` |
| Delay | 16 "Stones" patterns (Hailstone) | `FxTime.h` |
| Analog (Idol) | Body: Springald strings/supersaw/sync/FM/tables, Deadfall | `SpiritIdolBody.h` |
| Grains (Dust) | Horde (Gnomicide's voice) | `GnomicideVoice.h` |
| Whoosh | dragged path through Reaver | `ImpactEngine.h`, `ImpactView.cpp` |
| Cards | drum machines animate with their part | `art/impact_machines.py` |
| Presets | 12 per instrument; 14 per source and effect (Legion 48); 323 factory | `ImpactEngine.h`, `CabalModuleData.h`, `CabalPresets*.h` |

## Listen for
- All presets: they were written and checked offline only (they load, sound and do not clip). Levels are not matched between source presets: Noise, Idol, Flame and Geiger run hot; Sparks Sorcery, Backward Abyss, Wire Scream are quiet.
- OTT at 100 and its default of 25.
- Reverb and transient on old sounds; Plate and Spring differ most.
- Whoosh: path, Doppler amount. Cards: whether the movement reads well.

## Known weak
- A normalised export, and overlapping played notes on the instrument tabs, can go slightly over -1 dBTP.
- Anvil's transient uses much more CPU than the old effect (up to about 29 % of a core in 7.1 with drive).
- Horde costs about twice plain grains. A sound with a machine Body uses more memory (about 7 MB for 20 voices).
- Spring reverb is weaker. Dust "Joy" has no source preset.
- The full `presets_test` musical checks were not run on the final presets.

## Left to do
1. The owner's listening notes: tune presets and levels.
2. Borrow more from Pillars (Temper's split, Vane in surround, Fray's drives).
3. The older Cabal open items in `CLAUDE.md` and `docs/cabal/HANDOFF.md`.

## Working cheaply
One chat per change. Spawn agents only for independent work, with a cheaper model for preset chores.
