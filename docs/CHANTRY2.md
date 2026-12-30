# Chantry 2 (Pillars, group `console`, code `Chn2`)

A simple multi-effect: four places in a row, ten effects, one main dial each. It replaced Chantry (one Density axis; it did little while a sound
played) and Conflux (nineteen effects; too much to learn) on 2026-12-28. Both are in `retired/`. The build and file name is `Chantry2`; in a DAW it reads "Chantry 2 - MultiFX".

## How it works
- **Row:** in, place I to IV, Duck, Output, limiter (72 samples of latency at 48 kHz). At Amount 0 or Intensity 0 a place is exactly its input. An effect stands in one place at a time; picked for a second place, the two change places.
- **Effects** (`ChantryDsp.h`, `ChantryFx.h`): Reverb, Shimmer, Echo, Stutter, Grains, Dirt, Strings and Choir come from Conflux 1.23.4's engines, wet only and cut down; Sweep (a through-zero flanger) and Filter (24 dB an octave) are new.
- **Parameters** (`ChantryParams.h`, 87): every effect owns its five (Amount, two dials, Moves, Move Amount) wherever it stands, so an automation lane always means the same thing. Intensity, Duck, Key, Scale, Breath, Output, Ceiling and Distance are shared.
- **Moves:** Still; Breathes (a slow wave on the host's bars); Follows the sound; Answers (the effect before it).
- **Level:** `kHold` keeps the loudness along each Amount. After changing an effect's sound, run `tests/level.cpp` and paste the row it prints.
- **Dice** (`ChantryDice.h`): Roll and Nudge; the same number gives the same result; locked places are left alone, and so is a dial with a padlock.
- **Surround:** one engine a pair (`sk::PairMulti`), the LFE passes in line. No binaural monitor key.
- **Licence:** product `chantry` (57), so a Chantry or Pillars key opens it; a Conflux key does not (decided 2026-12-28).

## EXTRAS and GAME (2.2.0)
The first Chantry's two extra pages, fitted to this engine. All of it is at rest by default.
- **EXTRAS:** `pLowCut`, `pHighCut`, `pDiffuse`, `pRearLvl` act on what the row adds, never on the dry sound; `pEarly` adds six room taps; `pDuckRel`; the Journey (`pJ*`) moves Intensity and is run by `chy::Stage`, so every pair moves together.
- **GAME:** the crowd (`ChantryCrowd.h`, the first Chantry's voices) and Menace. It sits round the whole room, goes through Duck, Output and the limiter, and does not follow Intensity. Menace does nothing while Crowd is 0.

## Window
MAIN, EXTRAS and GAME (`ChantryEditor.cpp`, on `SkConsole.h`). MAIN: the row of arches on the glass (drag to reorder, click for on and off), a card for each place, a card for all four. Plates in `Assets/` (`tools/console3d/README.md`); render them again if a control moves.

## Tests (made-up sounds)
`g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/console/Chantry2/Source plugins/console/Chantry2/tests/<test>.cpp`
- `t_chantry2.cpp`: every effect finite, rising with Amount and dying away; no clicks on any change; seeds; Duck; 7.1; 200 dice rolls.
- `t_presets.cpp`: levels, how much each preset changes the sound, no two alike, CPU at 96 kHz.
- `level.cpp`: the loudness table (`level hold` checks it).

## Known
Filter's loudness depends most on the sound (about 10 dB between the five test sounds), then Strings (9 dB).
