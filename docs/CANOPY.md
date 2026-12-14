# Canopy: a live stereo or quad to 5.1 / 7.1 upmixer for film and games

**Retired 2026-12-14** (`retired/Canopy`, not built): the engine below stays in use by Upmix71's Canopy mode and Conflagration's Nave.

Group `alternative`, a Rite (Slumber's card in matte moss green). Free (no licence key). Zero latency. Engine: `plugins/alternative/Canopy/Source/CanopyDsp.h` (namespace `cny`, plain C++); test `tests/t_cny.cpp`.

## The window (1.11.0)
A Grand Hand look in Grimoire (`CanopyEditor.cpp`). Header: undo, redo, Source, Track, Bypass, help, presets. Plate: the band display (glows for LFE, Centre, Surround, Room; crossovers at 180, 900, 4500 Hz; the input's silhouette) with the response curves of the surrounds and the LFE and three draggable nodes (Surround low-cut, Bass crossover, Rear dark); at its right the Source chips and the eight speaker lights. Under it three ring cards (Centre, Surround, Room) and a tabbed detail card (Centre, Surround, Room, Low) with the other dials. The Room and Low power buttons set the dial to 0 and back.

## Use
Put it on a **5.1 or 7.1 track** with the stereo or quad file on it (a track that is not 5.1 or 7.1 passes the sound through: there is nothing to upmix into). **Source**: Auto notices a quad file (its rears on channels 3 and 4 of a 5.1 / 7.1 track; on a true quad track, L R Ls Rs); Stereo and Quad force it; Mono uses the left channel only. A 5.1 or 7.1 file already on the track is not an upmix job: it is read as a quad or stereo one.

## How it works
1. **Four bands** (180, 900, 4500 Hz; split by subtraction, so they add back exactly). In each, left and right are measured over 120 / 80 / 50 / 40 ms: the correlation `c` and the balance `b = 2 sqrt(eL eR) / (eL + eR)`.
2. **Centre-ness** `max(c,0)^2 b^2` (a quarter of that below 180 Hz, so bass stays in L R and the LFE). **Ambience-ness** `(1 - max(c,0)) b^2`. A hard-panned instrument has a low `b`, so it is neither: it stays in the front. A decorrelated pad has `c` near 0 and `b` near 1: all ambience.
3. **Centre**: `C = sqrt(2) k m w`, taken out of L and R as `k m w` (`m` = (L+R)/2, `w` the centre-ness, `k` the Centre dial). Folding C back at -3 dB gives the original, so the stereo fold-down keeps its level.
4. **Ambience** goes to the surrounds as `Surround x gate x a`; the front keeps `1 - 0.55 x Surround x gate x w_amb` of it. **Punch**: a fast follower over a slow one ducks `gate` on attacks (hits, steps stay in front). A quad source halves the ambience send (it has real rears).
5. **Surrounds**: side channels delayed 6 to 24 ms and rears 14 to 50 ms (Depth), an all-pass chain blended in by Decorrelation, a low-cut (Surround Low-cut), a low-pass that is darker for the rears (Rear Darkness, Depth), and a very slow level drift (Movement).
6. **Room**: Fdn8 (the kit's 8-line reverb) fed with the ambience plus 28 % of the direct sound, two lines to each surround speaker; normalised so Room 100 % is the drive minus 3 dB whatever the size and decay.
7. **LFE**: a 4th-order low-pass of (L+R)/2 at the crossover, times Bass (up to +2.9 dB). The front pair keeps its bass.
8. **Layouts**: 7.1 has sides and rears; 5.1 folds `0.7 x rears` into Ls Rs; the quad source's rears go to Ls Rs at 0.9 and to the rears at 0.55.

## What has and has not been tested
Synthetic mixes only (a centred voice, a hard-panned guitar, a wide noise pad, a bass sine): where each goes, the fold-down, mono, quad (on a 7.1 and a true quad track), 5.1, a stereo bus, Punch, all presets (no NaN, level, repeat), CPU. Not tested: real film and game material, what a real reverb tail or a dense orchestral mix does to the correlation measure, how audible the ducking and the band-wise gains are on sustained material. Expect to tune the measures (the 0.55 front move, the Punch thresholds, the band times) from listening notes.

## Ideas not built
A headphone (binaural) monitor of the result; a voice-aware centre that locks onto speech; a height-style rear tilt; an offline file render.
