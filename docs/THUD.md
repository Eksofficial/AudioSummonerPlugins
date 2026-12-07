# Thud (planned, not built)

Console II, group `console2`, paid 25 USD, in bundle `console2` (207). Same kit, slate skin, three pages (MAIN, EXTRAS, GAME), 7.1 support and 30 to 40
presets as the other consoles. This file is the plan so it can be built later; nothing here is written or heard.

## What it is
A hit-driven low-end designer. It finds the hits in the sound, and for each one it plays a short synthesized thump (a tuned, pitch-dropping sine) under it,
and clears the sound's own mud while the thump plays. The bread-and-butter job: footsteps, doors, UI hits, punches, gunshots, kick reinforcement and
anything that is all mid and top and needs weight.

**Overlap check (said plainly):**
- *Cataclysm 2.0* builds weight from the sound's own lows (octave-divider sub, harmonics, body). It needs lows to exist. Thud makes the lows from nothing,
  so it works on thin sources, and it is a small console rather than a wide-Hand instrument.
- *Anvil* shapes transients per band and saturates. Thud adds a new tuned layer; it does not reshape the existing hit.
- *Temper* splits transient / body. Thud does not split, it adds.
- *Gallows* has a blow with a sub drop, but only in Render mode on a built scene. Thud is live and per hit.
If a hit already has strong lows, use Cataclysm or Anvil. Thud is for the hit that has none.

## Signal path
```
input -> detector (band-limited, look-ahead) -> hit events (time, strength)
      -> thump voices (pitch sweep + shape) -> level by velocity curve
      -> Make Room (duck the dry below the thump pitch while it plays)
      -> blend -> optional second harmonic / click / air -> ceiling limiter -> out (placed by Route)
```
The dry sound is delayed by the look-ahead (1 to 5 ms, reported to the host) so the thump starts on the transient, not after it.

## Engine
**Detector.** A band-limited envelope follower (sidechain High-pass and Low-pass, defaults 60 Hz and 6 kHz) on the mono (or loudest-channel) sum. A hit is
a rise of the fast envelope over the slow one by Sensitivity (dB), with a Retrigger gap (ms) and a rearm when the envelope falls. The same differential
idea as Temper and Anvil, so there is no fixed threshold in dBFS. Strength of a hit = the peak of the fast envelope in the first 5 ms, in dB above the floor.

**Thump voice.** One voice per hit; up to 8 voices overlap, the oldest is stolen with a 3 ms fade. Frequency `f(t) = Pitch * 2^(Drop * e^(-t/DropTime) / 12)`
(Drop in semitones above Pitch at the start, 0 to 24; DropTime fixed at about a fifth of Length). Phase starts at 0 (sine) so the first peak is clean;
amplitude is an exponential decay to -60 dB over Length (20 to 1000 ms) with a 1 ms attack. Shape morphs sine, triangle, soft square (tanh of the sine,
then a low-pass at 4 x Pitch). No samples: every hit is computed, so it is always in tune and repeats exactly with the same Seed.

**Velocity.** Level = Mix-scaled `curve(strength)`. Curve is Soft (a quiet hit still gets a thump), Linear, or Hard (only loud hits). Fixed turns velocity off.

**Make Room.** A low-shelf cut on the dry sound (-3 to -18 dB, Depth) below Pitch * 2 while a thump plays, eased in 2 ms and out over Length. Phase Align
checks the polarity of the dry hit's first low-frequency half-wave in the first 10 ms and flips the thump if they oppose (cheap, per hit, not a live filter).

**Ceiling.** The same true-peak look-ahead limiter as Warden (shared code, copy rather than include), Safe Export on by default, plus a 4th-order
high-pass at 25 Hz on the thump only so it never wastes headroom on inaudible sub.

**Surround.** Route: Front pair, Centre, All round (slightly spread), or LFE only. LFE Send sets the level to the LFE channel (-inf to 0 dB, default -6),
and the thump is low-passed at 120 Hz there. A 5.1 / 7.1 track gets the detector from the front pair plus centre. Placement with `SkPlace.h`.

## Controls
**MAIN (about 12 dials and keys)**
| Control | Range | Default | Note |
|---|---|---|---|
| Sensitivity | 0 to 100 | 55 | how big a rise counts as a hit |
| Retrigger | 10 to 500 ms | 60 | minimum gap |
| Pitch | 25 to 120 Hz (or a note) | 55 Hz | Snap to Key on EXTRAS |
| Drop | 0 to 24 st | 7 | start of the sweep above Pitch |
| Length | 20 to 1000 ms | 220 | decay to -60 dB |
| Shape | sine / tri / soft square | sine | |
| Weight | 0 to 100 | 50 | macro: moves Pitch, Length, Drop together (Light to Colossal) |
| Velocity | Soft / Linear / Hard / Fixed | Linear | |
| Level | -24 to +6 dB | -6 | thump level |
| Make Room | 0 to 18 dB | 6 | |
| Mix | 0 to 100 | 100 | wet only is the thump; dry always plays |
| Output / Ceiling | | 0 / -1 | |

**EXTRAS (the key)**
Detector band (High-pass 20 to 500 Hz, Low-pass 1 to 12 kHz), Look-ahead (1 to 5 ms), Snap to Key (Root, Scale, Fine in cents), Small Speaker (adds a
second harmonic at 2 x Pitch, 0 to 100 %, so the thump is audible on laptops and phones), Click (a 1.5 ms band-passed noise tick, 0 to 100 %), Air (a
filtered noise burst for the tail, 0 to 100 %, Length follows), Humanize (random Pitch +-0 to 3 st and Level +-0 to 3 dB, with a Seed), Phase Align on/off,
Route, LFE Send, Listen Detector (plays only the thump, or only the detector's clicks).

**GAME (third page, same recipe as the other consoles)**
- *Detector scope:* the band envelope scrolling, the threshold line (fast over slow) and a marker where each hit fired.
- *Thump preview:* the waveform of the next thump drawn with its pitch-sweep curve under it; it redraws as Weight, Pitch, Drop and Length move.
- *Hit pad:* the last 8 hits as rings by strength, spreading out and fading; a FIRE key fires one from the game side.
- *Weight ladder:* a vertical gauge with named rungs (Mouse, Footstep, Door, Punch, Boot, Slam, Boss, Colossal) lit by the Weight value.
- *Distance:* 0 to 100 %: far hits lose Click and Air, shorten and roll off the top (the Vane / Prism idea of Distance for game audio).
- *Combo trace:* the last 8 seconds of hit strength and thump level, hit count per second.
- *7.1 meter strip* (the common `MeterState` strip) with the LFE bar lit.
- *Commands:* `cmdFire` (fire a thump now at Level), `cmdFireStrong` (fire at full strength). A game can drive Weight and Distance as automation.

## Parameters to add (append order, ids lower case)
`sens, retrig, pitch, drop, length, shape, weight, velocity, level, room, mix, output, ceiling, hpf, lpf, look, snap, root, scale, fine, small, click, air,
human, seed, align, route, lfesend, listen, distance` (30). Choices: Shape (3), Velocity (4), Route (4), Scale (reuse Chantry's list), Listen (3).

## Presets (about 34)
By job: Footstep Soft, Footstep Boot, Footstep Gravel, Door Slam, Door Creak Close, Wood Impact, Stone Impact, Metal Clang Weight, Punch Light, Punch Heavy,
Body Hit, Gunshot Pistol, Gunshot Rifle, Shotgun, Explosion Small, Explosion Large, UI Click Weighted, UI Confirm, Magic Impact, Sword Hit, Armour Fall,
Kick Reinforce Tight, Kick Reinforce Deep, Snare Body, Tom Floor, Laptop-Safe Thump, Sub Only LFE, Colossal Step, Boss Slam, Distant Thud, Mix Bus Glue,
Tuned Boom in Key, Init. Every preset: Output near 0 dB (Level set so the thump sits about 6 dB under the hit), Ceiling -1.

## Tests (offline, `tests/t_thd.cpp`)
- Detection: synthetic hits at known times (a click, a noise burst, a 200 Hz tone burst, a bandlimited hit) are found within 1 ms; a decaying ring-out does
  not double trigger; two hits closer than Retrigger give one thump; a steady noise bed gives none.
- Thump: DFT shows the thump at Pitch within 1 percent after the drop; the sweep starts at Pitch + Drop; Length gives -60 dB within 5 percent;
  Shape sine has no harmonic above -40 dB; soft square has the odd harmonics.
- Velocity: Hard gives a smaller thump on a quiet hit than Soft; Fixed gives the same level for every hit.
- Make Room: the dry sound below Pitch x 2 is down by Depth during a thump and back within Length; nothing changes outside it.
- Phase Align: a hit whose first low half-wave is negative gets an inverted thump; peak of the sum is larger than without it.
- Seeds repeat bit for bit; Mix 0 leaves the dry sound bit for bit (apart from the look-ahead delay); every preset renders finite with a peak at or under
  the Ceiling; surround: LFE Send routes only to channel 3, the LFE is untouched when the Route is Front.
- CPU: 8 simultaneous voices at 96 kHz well under 1 percent of a core.
Say, as with every plugin, that all of this is synthetic: how the Weight ladder, the Make Room depth and the Small Speaker harmonic sound on real footsteps
and real impacts can only be tuned from your listening notes.

## Build steps (when it is made)
Folder `plugins/console2/Thud/` (`plugin.cmake`, `VERSION` 1.0.0, `Source/` with `ThudParams.h`, `ThudDsp.h`, `ThudProcessor.h/.cpp`, `ThudEditor.h/.cpp`, `tests/`),
a line in `CMakeLists.txt`, an input in `build-console2.yml`, `python3 tools/gen-build-sets.py` (check the diff first), a `VERSIONS.md` row, a line in
`Common/descriptions.cmake`, VST3 categories (Fx|Dynamics, Fx|Distortion, sound design), licence product 64 (make its key with `tools/keygen.py`; never commit it),
the Summoner Link on, and `docs/CONSOLE2.md` gets a Thud section. Open question for you: a sidechain input for the detector (the kit has no sidechain bus yet).
