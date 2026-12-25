# Rebuilding Cabal's factory presets (shared brief)

Repo /home/user/AudioSummonerPlugins, folder plugins/instruments/Cabal. Read CLAUDE.md rules, docs/cabal/AUDIT_2026-12-25.md,
the header comment of Source/CabalPresets.h (the preset language) and docs/CABAL.md where you need engine options.
Do NOT commit, push, or edit anything but the preset files you are given. Other agents edit other preset files and the window at the same time.

## What the owner wants
Cabal is a sound-design synth for video games. The presets feel weak and generated; they should feel like a boom library:
**epic, with bass**. The owner said the trouble is mostly how the layers are composed: good sources used badly. A first try at
"more drive" was judged "sometimes too much distortion". Keeping old projects working or sounding the same does not matter.

## Rules of composition
- Every layer has ONE job, one register and one time: lead-in, crack/transient, punch (60-150 Hz), body (150-600 Hz), sub,
  material ring, debris (starts 100-300 ms later), tail. Drop or mute layers that do nothing you can hear (presets_test -layers).
- Use time: things happen one after another. A layer's `delay` now moves its whole hit (engine and envelope start then);
  you no longer need a muted clock and a strike tie to strike late. (A tie into a layer that has not started yet does nothing.)
- Give impacts a body and a tail after the spike; give the low end length (0.6 s and more for big things).
- Keep each preset's name, identity, kind and its eight macros (they must still do something clear). Update the description line if it no longer fits.
- Ties are welcome where they make a real difference; do not keep ties that do nothing.
- Variety: do not give every preset the same finishing recipe (Drive + Reverb + Drift + Analog on everything). Use Drive sparingly.
- Legion picks that worked: punch = Bass drum octave -2; sub = Bass drum octave -3 or an Idol sine with a pitch drop; low body =
  Hand drum or Scrap metal down one or two octaves; gravel = Shakers; rumble = Falling grains or Tuned noise down two or three
  octaves; Droplets with Blend 100 for glitter; the second outputs (Blend) of Two-tone FM and Chip give a sub octave.
  Legion has a low-pass gate (`Ping` or `Held`, `Gate decay 0..100`, `Gate colour 0..100`) that nothing uses yet: use it where it helps.
  Legion's Strike now defaults to 80.
- No recordings: only engines that make their own sound.

## New controls (global; write them on a `set` line, e.g. `set Epic 70, Bass 60, Drop 18, Length 1.6, Scale 5`)
These names CHANGED after the pause; there is no `Sub` or `Sub drop` any more.
- **Bass** 0..100 (default 0): how much of a pitched boom under each note (very strong: 30-70 is plenty); also scales Punch.
  Shaped by: Sub tune 25..90 Hz, Drop 0..36 st, Grit 0..100 (rounder to squarer), Length 0.1..8 s, Punch 0..100 (default 60: lifts the attack below 180 Hz).
- **Epic** 0..100 (default 0): how much of a long dark tail that ducks under the hit, and of a soft clipper.
  Shaped by: Tail 0..100 (default 60), Scale 0.5..12 s (tail length), Clip 0..100 (default 40). Width (already there) is its third slider in the window.
- Set Epic and Bass in the presets: they are what the player sees on the main page. A macro can move them (`macro Weight: Bass to 90, Epic to 70`).
- Use them with taste: big impacts, whooshes, creatures, weapons and magic want both; interface sounds mostly want neither.

## Tools
A built test program is at /tmp/claude-0/s/306369452277/scratchpad/pp/presets_test (do not rebuild it). It reads the headers as
they are now with `-from Source`, so there is nothing to compile. From plugins/instruments/Cabal:

    P=/tmp/claude-0/s/306369452277/scratchpad/pp/presets_test
    $P "Vault Door" -from Source -jobs 1 -v            # measure one preset (a kind name such as "Impacts" measures the whole list)
    $P "Vault Door" -from Source -jobs 1 -layers       # how loud each layer is, and what is missed without it
    $P "Vault Door" -from Source -jobs 1 -clips <dir>  # WAV files, to measure timeline, bands, crest yourself (python + numpy)
    $P "Vault Door" -from Source -jobs 1 -balance      # sets each layer's level from its `mix` number
    $P "Vault Door" -from Source -jobs 1 -calibrate    # writes the `main` line for -18 LUFS (always do this last, after -balance)

Keep to `-jobs 1`: several agents share four cores. -balance and -calibrate rewrite your header file, so do not edit it while they run.
First measure your list as it is (save the output), then rework, then `-balance`, `-calibrate`, and check again.
Aim: fewer flagged presets than you started with and none that reads badly (not finite, far off level, a macro that does nothing,
a tie that does not matter). Do not spoil a sound to satisfy a flag; say which flags remain and why.

Work list by list and write your changes to the file as you go. Final report, short: what you changed in general, flagged counts
before and after, anything you could not fix, and any engine fault you noticed (do not edit engine code).
