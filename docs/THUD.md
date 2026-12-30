# Thud (1.8.0: a bass impact and whoosh designer)

**1.18.0 (2026-12-30): Size.** `ThudSize.h` (plain C++, `thd::big`) adds the layers that make a hit huge or a whoosh organic; the thump is untouched.
- **Size 0 runs nothing.** `scaleOf (Set)` gives every layer's level and character at a Size: the dials are what a layer is at 100, a lower Size takes it back toward the hit itself (Slow nearer its own speed, a shorter Tail, Shocks only from 30 up).
- **Hit layers** (4 voices): Slow plays a kept copy (1.7 s) of the hit's own sound at Slow Speed; Rumble is band noise with an uneven, slow gate; Shocks play the same copy again, slower and duller by chance; Ring is the thump's note, an octave down at Size 100. All die with `twoStage()`: fast at first, then hanging. An older hit makes way in 0.3 s only for one of comparable strength, so a pebble after a slam does not cut its tail.
- **Whoosh layers**: `blow` (0 to 1 between Whoosh Floor and Top) drives Wind (two moving bands of noise a side, Low to High), Push (a resonance near 50 Hz) and Slow (the whoosh's own air in overlapping reads, lower). Held Note scales the old steady tone.
- **Wind-up** delays the dry sound (as Pre-roll does), so a hit the detector took is known that long before it is heard; Wind rises into it. Not used in Whoosh alone. Puppeteer still offers it (its list of controls that change the delay names only Look-ahead for Thud).
- **The picture** (`ThudPicture.cpp`, arithmetic in `ThudGraph.h`) draws from the same `scaleOf` and `twoStage`, on `kHitAxis` (a strip of 1 s before the hit, then a log scale to 11 s). SOUND keeps the thump alone on `kThumpAxis`. The tabs' dials sit in panes of their own, so they are drawn flat over the 3D plate; the two rows under Thump are the nine dials the TONE AND MOVEMENT card had, and Ring.
- New parameters go at the end of `ThudParams.h`; a new layer dial needs a line in `liveBig()`, in `setParams` and in the tab.
- Verdict rules: the 76 older presets must hash the same as 1.17.1; t_thd and t_audit judge the thump with Size at 0.

**1.17.1 (2026-12-30)**: the graph's axes are fixed and its mouse arithmetic is in `ThudGraph.h` (never read the engine's view while dragging: it is a block old). A longer Length or Attack needs a larger `kLongest` there (`tests/t_graph.cpp` checks it).

**1.8.0 (2026-12-12)** gives Thud Prism's path pad window (900 x 624): a glass screen with three cells down each side (MAIN: Listen, Auto Sens, Velocity |
Shape, Key, Note; SOUND: Route, Phase Align, LFE Send | Shape, Humanize, Seed), the graphs in the middle (MAIN: the detector and the next thump, with the mode
and fire keys on the glass; SOUND: the Weight graphs and the next thump; GAME: the combo and the hits), a row of cards under it (TRIGGER, TONE AND MOVEMENT,
BLEND; SHAPE, COLOUR, TRY IT; WEIGHT, EVERY SPEAKER) and Mix, Wet Only and Output at the foot of every page. The status line is gone. The sound is the same.

**1.7.0 (2026-12-10)** changed what is below in these ways: Level is relative to the hit's own peak (0 dB = as loud as the hit; Velocity is the exponent:
Soft 0.6, Linear 1, Hard 1.6, Fixed 0); Punch (a +24 st x Punch pitch kick, 11 ms, with the Low-End Lock following it up); Gate, Whoosh Floor and Whoosh Top
are parameters; Make Room is scaled by Mix; the modes are Impact / Whoosh / Whoosh + Impact; the window has no popovers (MAIN: mode bar, TRIGGER > TONE >
MOVEMENT > BLEND; SOUND: shape dials, Colour, route, Weight graphs; GAME). See VERSIONS.md "Thud 1.7.0".

## The 1.0.0 plan

Console II, group `console2`, paid 25 USD, in bundle `console2` (207). Same kit, slate skin, three pages (MAIN, EXTRAS, GAME), 7.1 support and 30 to 40
presets as the other consoles. This file is the plan so it can be built later; nothing here is written or heard.

## What it is
A low-end designer. It finds the hits in the sound, and for each one it plays a short synthesized thump (a tuned, pitch-moving low tone) under it,
and clears the sound's own mud while the thump plays. A second mode, **Swell**, lets the thump rise with a sound instead (a whoosh, a riser, an approaching
enemy). The tone can be a sine, triangle, soft square, pulse (with pulse width modulation) or a super saw, and **everything is locked to the low end**.
The bread-and-butter job: footsteps, doors, UI hits, punches, gunshots, kick reinforcement, whooshes and anything that is all mid and top and needs weight.

**Overlap check (said plainly):**
- *Cataclysm 3.0* is one dial that makes any sound heavier, thin ones too (a thump from the sound's own hits), and decides the rest itself. Thud is the
  console for the same job by hand: a tuned thump whose pitch, shape and length you choose.
- *Anvil* shapes transients per band and saturates. Thud adds a new tuned layer; it does not reshape the existing hit.
- *Temper* splits transient / body. Thud does not split, it adds.
- *Gallows* has a blow with a sub drop, but only in Render mode on a built scene. Thud is live and per hit.
If a hit already has strong lows, or you want it done for you, use Cataclysm or Anvil. Thud is for the hit that has none and a thump you want to tune.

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
(Drop in semitones, **signed, -24 to +24**: positive starts above Pitch and falls into it, negative starts below and **rises** into it, for a whoosh;
DropTime is about a fifth of Length, or the Attack time when Drop is negative). Amplitude is an attack ramp then an exponential decay to -60 dB over Length
(20 to 1000 ms). **Attack** runs 1 ms to 800 ms (a raised-cosine ramp, so a slow one is soft with no click). No samples: every hit is computed, so it is
always in tune and repeats exactly with the same Seed.

**Shapes (all low end only).** Sine (starts at phase 0 so the first peak is clean), Triangle, Soft Square (tanh of the sine), **Pulse** and **Super Saw**.
- *Pulse:* Width 5 to 95 % (50 is a square), with **PWM** (Rate 0.1 to 8 Hz, Depth 0 to 45 % of the width). Built with PolyBLEP, then through the Lock.
- *Super Saw:* 7 saws (a centre and three pairs) at fixed detune ratios, **Detune** 0 to 100 cents across the outer pair, start phases taken from the Seed so
  it repeats and the voices do not all peak together. **Spread** pans the outer saws left and right (stereo) or round the room (5.1 / 7.1); the centre saw
  stays in front and carries the LFE.
- **Low-End Lock (always on):** every shape goes through a 4th-order low-pass that follows the pitch at `4 x Pitch` (Lock 2x to 8x, never above 400 Hz) and the
  25 Hz high-pass, so a saw or a pulse gives a thick, buzzy low note, never a bright one. Only Click and Air (both off by default, EXTRAS) go above the low end.

**Modes.** *Hit* (above) plays a thump per detected hit. *Swell* follows the sound: the thump's level is the smoothed band envelope of the input, rising over
Attack and falling over Length, so a whoosh that builds gets a thump that builds with it; with a negative Drop the pitch rises with it. In Swell mode the detector still
runs and adds a normal hit thump on the impact at the end of the whoosh (Swell + Hit, a key on MAIN). **Pre-roll** (0 to 250 ms, costs that much reported latency)
delays the dry sound so the swell can start before the whoosh peaks. Swell can also be driven by a game: a `Swell` value 0 to 100 (automatable) sets the
level directly, with Attack as its smoothing.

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
| Drop | -24 to +24 st | 7 | + falls into Pitch, - rises into it |
| Attack | 1 to 800 ms | 1 | soft attack for whooshes |
| Length | 20 to 1000 ms | 220 | decay to -60 dB |
| Mode | Hit / Swell / Swell + Hit | Hit | Swell follows the sound |
| Shape | sine / tri / soft square / pulse / super saw | sine | the picture on the key shows it |
| Width, PWM | 5 to 95 %, rate and depth | 50, 0 | for Pulse |
| Detune, Spread | 0 to 100 cents, 0 to 100 % | 25, 60 | for Super Saw |
| Weight | 0 to 100 | 50 | macro: moves Pitch, Length, Drop together (Light to Colossal) |
| Velocity | Soft / Linear / Hard / Fixed | Linear | |
| Level | -24 to +6 dB | -6 | thump level |
| Make Room | 0 to 18 dB | 6 | |
| Mix | 0 to 100 | 100 | wet only is the thump; dry always plays |
| Output / Ceiling | | 0 / -1 | |

**EXTRAS (the key)**
Pre-roll (0 to 250 ms), Lock (2x to 8x Pitch), Detector band (High-pass 20 to 500 Hz, Low-pass 1 to 12 kHz), Look-ahead (1 to 5 ms), Snap to Key (Root, Scale, Fine in cents), Small Speaker (adds a
second harmonic at 2 x Pitch, 0 to 100 %, so the thump is audible on laptops and phones), Click (a 1.5 ms band-passed noise tick, 0 to 100 %), Air (a
filtered noise burst for the tail, 0 to 100 %, Length follows), Humanize (random Pitch +-0 to 3 st and Level +-0 to 3 dB, with a Seed), Phase Align on/off,
Route, LFE Send, Listen Detector (plays only the thump, or only the detector's clicks).

**GAME (third page, same recipe as the other consoles)**
- *Detector scope:* the band envelope scrolling, the threshold line (fast over slow) and a marker where each hit fired.
- *Thump preview:* the waveform of the next thump drawn with its pitch-sweep curve under it, including the attack ramp, the pulse width moving and the
  seven saws drifting apart; it redraws as Weight, Pitch, Drop, Attack, Shape and Length move.
- *Whoosh test:* a SWELL key plays a synthetic rising noise whoosh (a built-in test signal, off the output unless pressed) so you can see the swell follow it
  and hear the thump rise with it; a slider sets the whoosh length.
- *Hit pad:* the last 8 hits as rings by strength, spreading out and fading; a FIRE key fires one from the game side.
- *Weight ladder:* a vertical gauge with named rungs (Mouse, Footstep, Door, Punch, Boot, Slam, Boss, Colossal) lit by the Weight value.
- *Distance:* 0 to 100 %: far hits lose Click and Air, shorten and roll off the top (the Vane / Prism idea of Distance for game audio).
- *Combo trace:* the last 8 seconds of hit strength and thump level, hit count per second.
- *7.1 meter strip* (the common `MeterState` strip) with the LFE bar lit.
- *Commands:* `cmdFire` (fire a thump now at Level), `cmdFireStrong` (fire at full strength). A game can drive Weight and Distance as automation.

## Parameters to add (append order, ids lower case)
`sens, retrig, pitch, drop, length, shape, weight, velocity, level, room, mix, output, ceiling, hpf, lpf, look, snap, root, scale, fine, small, click, air,
human, seed, align, route, lfesend, listen, distance, attack, mode, swell, preroll, lock, pwidth, pwmrate, pwmdepth, detune, sawspread` (40). Choices: Shape (5),
Mode (3), Velocity (4), Route (4), Scale (reuse Chantry's list), Listen (3).

## Presets (about 34)
By job: Footstep Soft, Footstep Boot, Footstep Gravel, Door Slam, Door Creak Close, Wood Impact, Stone Impact, Metal Clang Weight, Punch Light, Punch Heavy,
Body Hit, Gunshot Pistol, Gunshot Rifle, Shotgun, Explosion Small, Explosion Large, UI Click Weighted, UI Confirm, Magic Impact, Sword Hit, Armour Fall,
Kick Reinforce Tight, Kick Reinforce Deep, Snare Body, Tom Floor, Laptop-Safe Thump, Sub Only LFE, Colossal Step, Boss Slam, Distant Thud, Mix Bus Glue,
Tuned Boom in Key, Whoosh Swell, Riser Thump (negative Drop), Sword Whoosh + Hit, Fly-by Swell, Super Saw Slam, Super Saw Drone Step, Pulse Thud, PWM Boss Step, Init. Every preset: Output near 0 dB (Level set so the thump sits about 6 dB under the hit), Ceiling -1.

## Tests (offline, `tests/t_thd.cpp`)
- Detection: synthetic hits at known times (a click, a noise burst, a 200 Hz tone burst, a bandlimited hit) are found within 1 ms; a decaying ring-out does
  not double trigger; two hits closer than Retrigger give one thump; a steady noise bed gives none.
- Thump: DFT shows the thump at Pitch within 1 percent after the drop; the sweep starts at Pitch + Drop; Length gives -60 dB within 5 percent;
  Shape sine has no harmonic above -40 dB; soft square has the odd harmonics.
- Attack: the thump's 10 to 90 percent rise time is within 10 percent of Attack from 1 to 800 ms, with no click (the first-difference stays below the ramp's own slope).
- Swell: for a synthetic rising noise whoosh the thump level follows the input's band envelope within 2 dB after the Attack; a negative Drop rises into Pitch;
  Swell + Hit adds one extra thump at the end; Pre-roll shifts the dry by exactly the reported latency; a game `Swell` value sets the level.
- Shapes: Pulse at 50 percent has no even harmonics (below -40 dB) and moving Width brings them in; PWM moves the width at the set rate; Super Saw shows
  seven close peaks around Pitch whose spacing follows Detune, repeats for the same Seed and differs for another; the thump-only render has no energy above
  `4 x Lock` (below -45 dB) for every shape, every preset and Pitch 25 to 120 Hz (Low-End Lock holds); PolyBLEP aliasing is below -60 dB.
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
