# Versions

Every plugin has its own version, in `plugins/<group>/<Plugin>/VERSION` (one line, `MAJOR.MINOR.PATCH`).
CMake stamps it into the plugin (DAWs and Windows file properties show it), and
the build downloads are named `<Plugin>-v<version>-VST3-<OS>`. A missing or
malformed VERSION file stops the build.

## The rule
Any change to a plugin bumps its version in the same commit, and adds a line
to its section below. A change to shared code (`Common/`, the Summoner Kit)
bumps every plugin it changes the sound or behaviour of.

- **PATCH** (1.0.0 -> 1.0.1): fixes and small tweaks; sessions and presets sound the same.
- **MINOR** (1.0.0 -> 1.1.0): new features, new presets, changed sound or UI;
  old sessions still open.
- **MAJOR** (1.x -> 2.0.0): old sessions or presets no longer load the same
  (parameters removed, renamed or re-ranged).

Short form in conversation: v1.0 = 1.0.0.

Until the first public release, removing or renaming a parameter bumps MINOR
(nothing has shipped yet that it could break); after it, it's MAJOR.

## Current versions

| Plugin | Version | Plugin | Version |
|---|---|---|---|
| QuickSolo71 | 1.3.2 | Gauntlet | 1.11.0 |
| Upmix71 | 1.4.3 | Castbound | 1.9.3 |
| Matterize | 1.3.3 | Leviathan | 1.9.3 |
| Warband | 1.6.3 | Loot | 1.8.1 |
| Beastiary | 1.10.0 | Lich | 1.14.0 |
| Siegecraft | 1.15.0 | | |
| Haunt | 1.4.1 | Portal | 1.12.0 |
| Incant | 1.3.1 | Gnomicide | 1.6.4 |
| Hearth | 1.5.1 | Mimic | 1.8.3 |
| Weathercaller | 1.4.1 | Bonecrawl | 1.9.3 |
| | | ItsComing | 1.4.1 |
| | | GoblinGate | 1.5.4 |
| | | Bramble | 1.3.3 |
| | | Polymorph | 1.10.1 |
| | | SirLongbody | 1.6.0 |
| Legion | 2.9.0 | Corruption | 1.6.3 |
| Inferno | 1.6.0 | Congregation | 1.7.3 |
| Liturgy | 1.6.2 | Ono | 1.5.3 |
| Harbinger | 1.13.1 | Grindstone | 1.5.3 |
| | | Tongues | 1.5.4 |
| | | Ouroboros | 1.7.1 |
| | | Farcall | 2.0.0 |
| | | Penrose | 1.4.3 |
| | | Changeling | 1.5.3 |
| | | Wayfarer | 1.4.1 |
| | | Alembic | 1.3.1 |
| | | Distance | 1.3.0 |
| | | Quarrel | 1.7.1 |
| | | Plate | 1.5.3 |
| | | Undercroft | 1.5.1 |
| | | Conflux | 1.13.0 |
| | | Vessel | 1.5.1 |
| | | Exorcist | 1.0.0 |
| | | Herald | 1.0.0 |
| | | Coven | 1.1.0 |
| | | Masquerade | 1.2.1 |
| | | Aether | 1.2.0 |
| | | Reaver | 1.1.0 |
| | | Revenant | 1.3.0 |
| | | Slumber | 0.1.0 |
| | | Leyline | 1.0.0 |
| | | BellOfSilence | 1.0.1 |
| | | RingSong | 1.0.1 |
| | | ForgeFire | 1.1.0 |
| | | Thalassa | 1.1.0 |
| DownmixCheck | 1.3.0 | Behemoth | 1.9.2 |
| Loudmark | 1.4.0 | | |
| Apothecary | 1.0.0 | | |
| Masonry | 1.7.1 | | |
| Hollow | 1.4.1 | | |
| Pan71 | 1.2.4 | Sieve | 1.6.3 |
| Conjure | 1.12.2 | | |

## Changelog

### Slumber 0.1.0: the engine, nothing else (2026-11-17; tested offline, no editor, not wired into CMake or the workflows, not built or auditioned)
- New, group `alternative`, an effect only: an ambience bed from any sound (docs `docs/SLUMBER.md`, plan from the Oneiroi + Sealegs idea, written fresh). `Source/SlumberDsp.h` and `SlumberParams.h` (28 parameters, 12 presets): Drone (sine + two saws), a 5 s stereo looper (speed -2..2, record the input or the output), a filter (Sweep, LP, HP, BP, comb), a tuned-string resonator, an echo (Tape, BBD, Digital; Ping-Pong, Dual, Wide; six wobble shapes; drive, noise, HP, LP), Freeze (echo and fog held), Fog (kit `Fdn8`), Drift, Mix. Latency 0.
- `tests/t_slumber.cpp` (synthetic buzz, noise and tones only): every preset on every model, and every spread x filter x wobble, is finite and under 1.0 (worst preset peak 0.85); Mix 0 is the input exactly; silence in gives silence out and a phrase's tail drains; the drone follows Pitch within 4 %; Freeze holds the tail within 3 dB over 16 s and releasing lets it drain; the loop repeats, plays backwards, stops at Speed 0 and has no clicks; seeds repeat; 30 random parameter sets at 44.1, 48 and 96 kHz are finite; automating Tone, Time and Pitch does not click; about 1.2 % of a core. This cannot show how the Tape, BBD and Digital models, the drone or the resonator sound: every level is a guess until you listen.

### Forge-fire 1.1.0: Saturate, Squash and Pitch Drop, and a stem export (2026-11-17; engine tested offline, editor not compiled, not built or auditioned)
- **Three new effects** for any of the six slots (the old Tune, Ring, Bright and Material are now generic knobs A, B, C and Type, named by the slot's effect; the parameter table changed, so 1.0.0 sessions do not carry over (nothing had shipped)):
  - **Saturate** (Drive 0 to 36 dB, Tone dark to bright, Edge, and seven flavors, each its own shape, 2x oversampled with a half-band FIR, nothing noisy added): **Ember** (a biased tanh: warm, even harmonics), **Slag** (a sine wavefolder), **Cinder** (a rectifier: octave-up grit), **Quench** (sticky: the drive backs off while it is loud and returns after), **Rust** (Chebyshev: made-up 3rd and 5th harmonics), **Hammerhead** (a hard asymmetric clip), **Molten** (a slew limiter: edges smeared into triangles).
  - **Squash**, an over-the-top compressor: one knob sets threshold (-3 to -60 dB) and ratio (2:1 to infinity) together, with automatic make-up; Attack 0.02 to 50 ms, Release 10 ms to 2 s; modes **Brickwall**, **Pump** (the detector hears only below 150 Hz, so the bass ducks everything), **Upward** (lifts what is quiet by up to 30 dB), **Crush** (attack and release shortened until it distorts).
  - **Pitch Drop**: the part is read through a delay that grows while the pitch falls (0 to 36 semitones over 30 ms to 2 s); every hit restarts it, old and new reads cross over in 4 ms; curves **Drop**, **Dive**, **Snap** (down and back), **Tumble**; Wobble adds a 6.5 Hz waver. No pitch tracking, no latency.
- **Stem export**: ARM INPUT (or drop a file on the card, or LOAD FILE in the gear) keeps a sound (up to 10 s, saved with the session); the chip at the bottom holds three mono files that follow every setting: **STEMS: BANDS** (Low, Mid, High: the whole chain, so they add up to the plugin's sound) or **STEMS: LAYERS** (Attack, Pump, Sustain: after their effects, before the bands). The switch is on the card and in the gear (Export stems). The files end where the sound and its tails die away and are scaled together, if need be, to stay under the Ceiling.
- Every slot's output is now 15 samples late (the oversampler's latency) so the slots stay aligned: plugin latency 2.5 ms + 30 samples + the limiter's 1.5 ms (222 samples at 48 kHz). Everything off is still the input delayed, bit for bit. 50 parameters (six slots x 7 and 8 globals). 28 presets (the 12 modal ones, 7 saturation, 4 squash, 4 pitch, Everything Is Metal).
- New opt-in kit hooks: `Node::labelFn` and `Node::valueFn` (a dial whose name and value text change with another setting; null = as before). No other plugin changes.
- Offline (`tests/t_ffr.cpp`, synthetic sines, noise-burst hits and a short recorded burst only): the oversampler is aligned with the dry part (Saturate at 0 dB drive is within -25 dB of the dry sound); every flavor is finite, keeps its level within 8 dB at 24 dB of drive, leaves no DC, makes no noise from silence and adds harmonics, and no two are the same sound (the closest pair, Quench and Ember on a steady sine, differ by -16 dB of error; Quench differs more on hits); Brickwall at 90 % squeezes a 40 dB range to 2 dB, Upward lifts a quiet sine 17 dB and leaves a loud one alone, Pump ducks a 2 kHz tone 35 dB under an 80 Hz bass; Pitch Drop (12 semitones over 0.4 s) goes 1000 Hz, then 520 Hz at 0.2 s and 500 Hz at 0.4 s, and with no hit in the sound it is the dry sound to -120 dB; the three layer stems add up to the plugin's sound exactly (before the bands) and the three band stems have the same level; ARM INPUT records a 0.5 s burst as 0.81 s (with its tail); every preset and all six slots on every effect at 44.1, 48 and 96 kHz are finite, under 1.0 and repeatable; 3.3 % of a core worst case. This cannot show how any of it sounds on real foley, or whether the new flavors really sound different from each other on real material: audition them and send notes. Editor syntax-unchecked (no JUCE here): expect a few compile errors on the first build.

### Forge-fire 1.0.0: new, a sound taken apart two ways with an effect on every part, a Rite (2026-11-16; engine tested offline, editor not compiled, not built or auditioned)
- **Forge-fire** (`plugins/cantrips3/ForgeFire`, free, Cantrips III, docs in `CANTRIPS.md`): six slots. **The hit**: Attack, Pump and Sustain (a fast follower over a slow one finds hits; each starts a timer: Attack for **Attack Length**, Pump for **Pump Length**, then Sustain; **Sense** = how readily a sound is a hit; weights sum to 1). **The bands**: Low, Mid, High (4th-order Linkwitz-Riley at **Low** and **High Crossover**, the low band all-passed to add back flat). Each slot: **Effect** (Off, Modal Bank), **Mix**, **Level** (with no effect, a transient shaper and band gains), **Tune**, **Ring**, **Bright**, **Material** (Anvil, Blade, Bell, Plate, Pipe, Coins). Modal Bank = ten resonators per channel at the partials of the metal, driven by the part, so a hit rings like struck metal. More effects are planned: each slot's Tune, Ring, Bright and Material knobs are generic. 12 presets. 49 parameters.
- Look: the Bell of Silence card with an anvil in verdigris stipple, sparks on every hit, hot-iron glow while metal rings, six tabs along the bottom (the three hit tabs light with how much of the sound is in each part now); the seven dials on the ring belong to the selected part. New opt-in kit header `SkCard.h` (the card and the stipple drawing, for new rites); Bell of Silence and Ring-song keep their own copies. Editor syntax-unchecked (no JUCE here): expect a few compile errors on the first build.
- Offline (`tests/t_ffr.cpp`, synthetic noise-burst hits, sines and noise only): everything off is the input delayed bit for bit (latency 192 samples at 48 kHz: 2.5 ms + 1.5 ms limiter); Attack Level +12 dB lifts a hit by 12 dB and leaves a steady pad unchanged (+0.00 dB); Sustain -24 dB moves a pad -24.0 dB; Low -24 dB takes 80 Hz down 21 dB and leaves 1 kHz and 6 kHz alone (High likewise); Modal rings at the partials (40 to 50 dB over between them); Ring 0.2 s against 2 s decays 26 against 6 dB over 100 to 400 ms; a hit rings about 11 dB under the hit for every material and Ring, steady noise through a Sustain slot comes out within 1 dB of its level; Mix 0 is bit-clean; every preset and all six slots ringing at 44.1, 48 and 96 kHz are finite, under 1.0 and repeatable, and retuning while running is finite; 2.7 % of a core with all six rings. This cannot show how it sounds on real foley (real footsteps and clangs are not noise bursts, and whether a modal bank sounds like struck metal or like a comb is for your ears): audition it and send notes.

### Bell of Silence 1.0.1, Ring-song 1.0.1: slider centres fixed (2026-11-16)
- The last argument of `sk::cont` is the value at the middle of the slider, not an exponent: Bell of Silence's Absorb, Close Time and Toll and Ring-song's Pitch had exponents (2.0, 3.0) that lie outside or beside their ranges. Now 120 ms, 1.0 s, 250 Hz and 125 Hz. Sounds the same; sessions open the same.

### Ring-song 1.0.0: new, a whispering choir grown from your voice, a Rite (2026-11-16; engine tested offline, editor not compiled, not built or auditioned)
- **Ring-song** (`plugins/cantrips3/RingSong`, free, Cantrips III, docs in `CANTRIPS.md`): a band vocoder with no pitch tracking. The voice goes through 16 bands (120 Hz to 7.5 kHz); only the band envelopes are kept (half a second of history). Up to 8 voices each read that history late (**Stagger**), bend it across the bands and blur it (**Tongue**), let it fall slowly (**Swell**) and mumble it, and speak it on their own carrier: breath, plus (**Chant**) a pulse train at a fixed drifting note of their own (fifths and octaves of **Pitch**, never following the voice). **Chorus** (voices), **Choir** level, **Duck** (the choir steps back while you speak), **Spread**, **Dry**. NEW CHOIR re-rolls the voices' traits (seeded; Lock Randomness keeps them). 11 presets.
- Look: the Bell of Silence card (black, worn gold border) with a hooded figure in verdigris stipple, a hollow for a face with two lights; each voice is a curl of dots drifting out of the hood. Editor syntax-unchecked (no JUCE here): expect a few compile errors on the first build.
- Offline (`tests/t_rsg.cpp`, synthetic buzz-through-formants speech and noise only): choir power = input power at Choir 0 dB (calibrated on noise); the choir follows speech (+37 dB over silence), falls silent 1.5 s after it, Stagger delays it, Swell hangs on after it (+10 dB at 0.5 s), Duck steps it back 22 dB while speaking; Chant does not change the level; silence in is silence out; Dry 100 with Choir -30 is the dry voice; every preset at 44.1, 48 and 96 kHz is finite, under 1.0 and repeatable; a new seed gives a different choir; about 3.6 % of a core. This cannot show how the choir sounds on a real voice (whether it reads as a murmuring crowd or as a vocoder): audition it and send notes.

### Bell of Silence 1.0.0: new, a Rite for swallowing the wearer's own sounds (2026-11-16; engine tested offline, editor not compiled, not built or auditioned)
- **Bell of Silence** (`plugins/cantrips3/BellOfSilence`, free, Cantrips III, docs in `CANTRIPS.md`): an effect for foley and game audio. **The wearer**: sharp sounds (footsteps, buckles, cloth, steel) are pulled down by **Hush** before they are heard (2 ms look-ahead; **Wearer** sets how readily a sound counts as sharp; **Radius** how far down the spectrum it reaches, 3 kHz down to the whole sound; **Absorb** how long it holds so the body goes too; **Muffle** leaves a dull felted remnant instead of dead air). Steady sound is untouched. **The bell**: **Silence** (switch, SILENCE button, double-click the card, automatable) closes the silence over everything over **Close Time** with a muffled toll (**Bell**, **Toll** pitch) and opens it again with a softer one; TOLL, or a click on the bell, strikes it by hand. 11 presets.
- Look: an old black card with a worn gold border, a hand and bell in verdigris stipple taken from a reference picture (the bell swings when it tolls; rings of sound come in and are pulled into the bell while it swallows; the dark closes in with Silence). Editor syntax-unchecked (no JUCE here): expect a few compile errors on the first build.
- Offline (`tests/t_bos.cpp`, synthetic noise-burst footsteps, clinks and a pad only): footsteps -10 dB and clinks -11 dB at the peak with the defaults (the onset before the gain arrives; the body is down about 16 dB); a steady pad changes 0.00 dB; Hush 0 and Wearer 0 are the input delayed bit for bit (latency 168 samples at 48 kHz: 2 ms + 1.5 ms limiter); Silence closes over a pad to under -100 dB in 1 s and reopens to the same level; the bell peaks near -8 dBFS at Bell 100 % with a soft strike and dies away within 5 s; every preset at 44.1, 48 and 96 kHz is finite, under 1.0 and repeatable; about 1.7 % of a core. This cannot show how it sounds on real foley (real footsteps are not noise bursts): audition it and send notes.

### Aether 1.2.0: cleaner shifting, Voice and PSOLA modes, Body, Formant Tracking, Low Detail (2026-11-17; engine tested offline on synthetic signals, editor not compiled, not built or auditioned)
- Fixes that change the default sound (Spectral mode): every region now moves by its exact fractional number of bins (zero-phase frames, 6-point interpolation, the interpolator's level loss undone) instead of a whole number, so a partial no longer wobbles in level with its position between bins; peaks are judged against sidelobes only beyond the main lobe (2-4 bins, 28 dB), so a weak harmonic next to a loud one is kept; on a hit every region is turned by the phase slope that keeps the hit at its own time; regions that land on each other add (pitch down) instead of the louder bin winning; Stereo Link uses L - R while the channels are out of phase (an anti-phase pair came out silent); no peak search above the Tonality Limit; 0 st is now the delayed input bit for bit (it was -136 dB). Also fixed: Weight and Punch were never passed to the engine (1.1.0 ignored them), so their defaults (50 / 40 %) now act when pitching down.
- Four new parameters at the end of the table, defaults keep the Spectral sound: **Mode** (Spectral; Voice: a YIN pitch tracker with a confidence gate and octave protection locks a single voice's harmonics to n f0 ratio with their own phases, falling back to Spectral frame by frame; PSOLA: pitch-synchronous grains for one voice, marks on the waveform peaks, unvoiced sound passes through, 33.5 ms at any Quality), **Body** (0 %: the gaps pitching up leaves between harmonics are filled from the residual noise read at the stretched position), **Formant Tracking** (off: the formant envelope's detail follows the tracked pitch, rests on the harmonic peaks, +-30 dB smoothed), **Low Detail** (off: partials below 1 kHz go to a second STFT twice as long; latency doubles). Five presets (23 in all): Voice Up (Locked), Voice Down (Grains), Singer Up (Grains), Bass Octave Down, Airy Fifth Up. Latency per mode in `docs/AETHER.md`. No allocation after prepare (1.1.0 re-allocated its tables when Quality changed).
- Editor (syntax not checked, no JUCE here): a MODE button on the bottom row cycles Spectral / Voice / PSOLA; Mode, Body, Formant tracking and Low detail are rows in the settings; the status line shows the mode, the latency and the tracked voice pitch; the About text and the website manual describe the modes.
- Offline before / after (`tests/t_quality.cpp`, Balanced unless said; synthetic signals only, they cannot show that a real voice or a real DAW session sounds better): sine level error over 8 fractional bin positions 2.6 dB -> 0.01 dB, hop-rate sidebands -45 -> -54 dB (Ultra -83 -> -89); 110 Hz harmonic tone (1/n, formants) mean harmonic error 0.5-1.6 dB -> 0.0 dB, RMS change up to -1.4 dB -> within 0.1 dB; click train peak 0.15-0.18 -> 0.20-0.74 (of 0.8), energy within 1 ms of the peak 35-68 % -> 58-79 %; anti-phase L/R with Link -146 dB (silent) -> 0.0 dB; 3-note chord G3 B3 D4 (partials 2 bins apart at Balanced): 50-82 % of the energy within 10 Hz of the targets -> 47-78 % (mixed: better at -12, worse at +7 / +12; pitch error 15-67 -> 13-72 cents), and 99.8 % with Low Detail, as at Ultra; Body 100 % brings the valleys between harmonics from 16-49 dB under the input's to within 2.4 dB (no ghosts on a clean tone, -68 dB); Formant Tracking at 250 Hz with Keep Formants: harmonic ripple about the true envelope 10.0 / 9.4 / 14.1 dB -> 2.5 / 3.6 / 3.6 dB at +7 / -5 / -12 st (but 1.1 -> 4.2 dB at +12, where the old envelope happened to sit on the harmonics); tracker within 0.5 % on 82-800 Hz voices, with or without the fundamental, noise unvoiced; PSOLA lands on pitch, unvoiced noise passes at -145 dB. CPU (one core, -O2): Spectral 3-6 %, Voice 4-7 %, Low Detail up to 13 %, PSOLA 1 %. Voice and Spectral measure the same on these tones (they are already easy to track): whether Voice is steadier on a real singer needs a listen.

### Revenant 1.3.0: the Aether 1.2.0 engine fixes (2026-11-17; tested offline)
- Revenant pitches its swell source with Aether's engine (Spectral mode, Live quality), so it picks up 1.2.0's fixes: fractional-bin placement (no level wobble), sidelobe-safe peak picking, hits kept at their time, colliding regions add. The swell sounds a little cleaner; nothing else changes. `tests/t_revenant.cpp` passes.

### Leviathan and Thalassa retired; Plumb renamed Leyline (2026-11-16)
- Leviathan (1.9.3) and Thalassa (1.1.0) moved to `retired/` (never built from there; out of CMake, every workflow, names, descriptions, DAW tags and the build sets, now 53 plugins). Nothing includes their engines. Leviathan's website cover, manual and screenshot were removed; its `website.json` is kept in `retired/Leviathan`. Plumb, written earlier today and never built, is now **Leyline** (same 1.0.0).

### Leyline 1.0.0: new look-ahead voice leveler, a cantrip (2026-11-16; engine tested offline, editor not compiled, not built or auditioned)
- A very simplified Herald (docs in `docs/CANTRIPS.md`): set a **Level** (LUFS) and every voice is brought to it before it plays. It listens 150, 300 (default) or 600 ms ahead, so the gain has already moved when a phrase starts; it cuts fast, lifts slowly under speech but at once in a pause, and holds through pauses and noise. Params: Level, Strength, Range, Speed, Output, Ceiling, Look-ahead, Hear Original (presets leave the last two alone). 7 presets. Group `cantrips`, VST3 categories Dynamics, Tools, code `Lyln`; free.
- Offline (`plugins/cantrips/Leyline/tests/t_lyl.cpp`, synthetic voices only): lines from -40 to -12 LUFS all land within 0.6 dB of Level at every Look-ahead and at Levels -30, -20 and -16; Range and Strength do what they say; the gain is within 2.5 dB of its final value 20 ms before each line plays and moves under 1.4 dB inside a steady line; noise only and a 4 s pause leave the gain alone; Strength 0 and Hear Original are the input delayed bit for bit; latency = Look-ahead + 72 samples at 48 kHz; every preset at 44.1, 48 and 96 kHz, extremes, DC, Nyquist and switching Look-ahead while running are finite; repeats are identical; 0.3 % of a core. This cannot show how it behaves on a real voice (breaths, sibilants, shouts, a very noisy room): audition it and send notes.

### Conflux 1.13.0: Match Loudness, fuller Manifestations, 20 new ones (2026-11-16; tested offline, not auditioned)
- **Match Loudness** (new parameter at the end, on by default; a lamp on the Master page): the ring and lane lose level (reverbs, filters, compressors). Measured over the 50 factory Manifestations on speech and a kick, 24 were more than 6 dB quieter than the input and the worst -14.6 dB. Now the output is brought back to the input's loudness (0.4 s measure, 0.3 s follow, at most -6 / +15 dB, held while the input is silent, exact when the ring is empty or Mix is 0). All 70 Manifestations now come out within 1.8 dB of the input. Switch it off for the old behaviour.
- **Fuller Manifestations**: most of the 49 factory ones ran three or four Invocations and no lane. Every one now has a ring of at least five or six and a lane of two (Invocations that suit its category, added at their own settings, Lane Level 55 where it had none), and their order and settings are otherwise as before. **20 new Manifestations** with a full ring (8) and a full lane (3): Throne of Bone, Choir of the Drowned, Cathedral Collapse, Frozen Sanctum, Machine Hymn, Seance, Tidal Hex, Black Mass, Glass Cathedral, Wraith Chorus, Ashen Procession, Void Engine, Shrine of Static, Moonlit Ritual, Grave Bells, Hollow Crown, Dead Signal, Wide Heaven, Subterranean Choir, Prayer Machine (70 in all).
- Offline (`conflux_test.cpp`): the structure tests run with Match off and still pass; new check: a Void + Echo + Veil ring is -10.1 dB against the input without Match Loudness and +2.1 dB with it. Honest limits: the added Invocations are unauditioned, and the 'effects sound like nothing' impression is not measured here; tell me which Manifestations are still too plain and I will tune them.

### Reaver 1.1.0: Sweep, Whip, Edge and Weight now clearly audible (2026-11-16; tested offline, not auditioned)
- Why they were faint: the speed-driven effects divided the speed by a fixed 25 m/s, but a normal swing peaks around 10 m/s, so Edge, Whip and Sweep only ever reached about a third of their range, and Weight (+1.6 dB) barely moved. Now speed is measured against the fastest point of the swing's own path (so any path reaches the full effect at its fastest point, and a path or Swing change keeps it so), and the ranges are bigger: **Edge** -14 dB at rest to +12 dB at full speed; **Weight** up to +16 dB of lows at the closest point; **Sweep** up to +18 dB, from 400 Hz to 7 kHz; **Whip** is mostly present from the start (25 % of its amount at rest) and grows with speed.
- Safety: the wet is soft-clipped past 1.0 (it bends toward 2 and never beyond) so big settings stacked together cannot run away.
- Offline (`t_reaver.cpp` check 9): Edge 100 % vs 0: +6.7 dB at 3.5-9 kHz; Weight 100 % vs 0: +7.9 dB at 50-160 Hz (before: +1.7); Sweep adds +2.7 dB across 0.6-6 kHz as a whole (a narrow +18 dB band); Whip 100 % changes the signal by -4.6 dB of itself. All earlier checks pass.

### Revenant 1.2.1: the recipe's numbers (2026-11-16)
- The classic recipe (duplicate the track, reverse it, a 3-4 s reverb, reverse it back, about -12 dB under the voice) is what 1.2.0 does; now its numbers are the defaults: Tail Length 3.5 s, Look-ahead 6 s (Live holds the whole tail). New preset **Lich King Pre-Echo** (3.5 s, big room, -12 dB, wide). Render is unchanged: 100 % wet at the Swell Level you set.

### Revenant 1.2.0: the classic reverse reverb, on the whole sound, 100 % wet (2026-11-16; tested offline, not auditioned)
- Rewritten to be what it says: reverse the sound, reverb it, let the reverb ring out, reverse it back. The old engine only fed the first Source seconds into the reverb and shaped it with a fixed curve, a gap and a level guess, so it was quiet and ended where the dry began. Now the whole phrase goes through; the swell starts Tail Length before the sound, builds into it and carries on under all of it. Offline check: the engine matches an independent reverse -> reverb -> reverse render (correlation 1.0000, level ratio 1.000).
- Render mode: one take, 100 % wet (no dry), N + Tail long; the file name says where the sound belongs (the Tail Length in). It always renders the whole file (any length).
- Louder: the swell's loudest point is matched to the sound's loudest point at Swell Level 0 dB (default was -3 dB and a quieter RMS match); the output has a soft limit above -1.4 dB so layered peaks stay under 1.0.
- Seamless: defaults are now Pitch 0, Curve 0 (natural build), Gap 0 and Tone 6 kHz; no envelope cuts the start or the join. The old character is the preset "The Lich King" (pitch -12, a bigger room).
- Parameters (ids unchanged, so sessions open): Swell Length is now Tail Length (0.3-6 s, the reverb time); Source Length is now Longest Phrase (0.5-6 s: Live takes a phrase whole up to this); Look-ahead is 2.5 / 4 / 6 / 8 s. Live finds the end of each phrase (Pause of quiet) and shortens the tail or the longest phrase if the look-ahead cannot hold them. Audition and Live handle sounds up to about 10 s including the tail; the render has no limit.
- Test: `tests/t_revenant.cpp` (rewritten): classic equivalence, build-up and under-the-sound levels, Live phrases, Swell Only, every preset and look-ahead, Render capture and audition.

### Thalassa 1.1.0: bubbles that sound like water, a quieter ship, and your own ambience loops (2026-11-16; tested offline, not auditioned)
- Listening note: the bubbles and the other generated sounds were not usable. Bubbles now come in breaths (3-12 bubbles, quick then thinning) instead of single pings, with sizes log-normal around 4 mm (about 200 Hz to 2.7 kHz, large ones louder and bluntly "blooping", a small splash at each start); hits on the input throw 1-5 bubbles at most, not clouds. Ships lose most of the organ-like engine harmonics (1/k^1.7), gain a low rumble and a drifting engine speed.
- New: **Ambience loops** (4 more memory slots, 12 in all; slots 8-11): your own underwater recordings loop seamlessly (1.5 s crossfade at the join) all the time, placed round you, through the water's murk and your perspective (Hull, Diver, Swimmer). New parameter **Loops** (0-100 %, default 70, no effect until a loop is loaded). RECORDINGS now shows the creature bank and the loop bank. Real recordings are the most believable bed; the synthesised parts stay as accents.
- Layout: Enclosure moved to the plate (under Perspective), Width to the gear; the Small Things card gets Loops. Memory is 15 s per slot.
- Offline: all 21 presets in stereo, 7.1 and binaural clean; a loaded loop plays at all times with no click (largest sample step 0.01); 70 % bubbles are audible 17 % of the time, peak -9 dB.

### Thalassa 1.0.0: new underwater ambience and propagation designer (2026-11-16; engine tested offline, editor not compiled, not auditioned)
- New kit plugin (`plugins/alternative/Thalassa`, wide Hand with six cards, dark palette; group `alternative`; VST3 categories Reverb, Spatial; docs in `docs/THALASSA.md`): puts your input in the sea at a Range and depth (Thorp absorption, spherical-to-cylindrical spreading, surface and seabed echoes, Channel, Murk, Waver), with Swimmer / Hull / Diver perspectives, a synthesised bed (ocean, ships, ice, vents, shrimp, sonar, Minnaert bubbles) and creatures called from far away (8 recording slots, saved with the session, plus four fantastical voices).
- 20 presets. Offline (`tests/thalassa_test.cpp`): every preset in stereo, 7.1 and binaural, all parameters at both extremes and in every perspective: no NaN, peaks under the ceiling, 2-5 % of one core, seeds repeat.

### Aether 1.1.0: Weight and Punch for pitching down (2026-11-16; tested offline, not auditioned)
- Pitching down thinned the sound and softened hits. Two new parameters at the end of the table, both on the ring, both active only when the pitch goes down: **Weight** (default 50 %): a low shelf below about 200 Hz, up to +9 dB at an octave down (scaled by how far down you go); **Punch** (default 40 %): the lows (below about 400 Hz) of every frame that holds a hit are lifted by up to 6 dB, so kicks and impacts keep their thump. Presets Octave Down, Giant and Ogre set them higher. Pitching up and 0 st are exactly as before.
- Offline: a kick at -7 st gains 3.8 dB of low energy with Weight 70 and Punch 60 (the peak grows by less than 6 dB); pitching up is untouched; the older checks (pitch accuracy, purity, unity null, stereo phase, transients, formants, no NaN, 18 presets) pass.

### Masquerade 1.2.1: Sibilance goes much further (2026-11-16; tested offline, not auditioned)
- From a listening note ("a bit subtle"): Sibilance below 0 now reaches -30 dB at -100 % (it was -12 dB; linear in dB, so -50 % is -15 dB). Above 0 it is still +6 dB, and Plosives are unchanged (-12 dB .. +6 dB). Offline: S sounds -100 % come down 30.0 dB, -50 % about 15 dB, vowels untouched (`t_mum.cpp`, 226 checks, the same 3 old failures). A gain on the S grains cannot thin out an S that overlaps a vowel; say if -30 is still not enough or sounds like a hole in the word.

### Masquerade 1.2.0: Glide, Pitch Tracking, Sibilance and Plosives (2026-11-16; tested offline on synthetic speech, not auditioned)
- From a listening note: the pitch changed unnaturally fast and Pitch Steadiness did little. Four new parameters at the end of the table (presets leave all of them alone; defaults give exactly the 1.1.0 output, checked bit for bit on four renders): **Glide** (0-100 %, row on THE PACE): the output pitch can no longer move faster than a smoothing of the voice's own period (time constant 5 ms + 450 ms x glide^1.5, about 20 ms at 10 %, 160 ms at 50 %, 455 ms at 100 %), so sudden jumps become glides; **Pitch Tracking** (toggle on THE PACE, on): off, the output spacing follows only the 1 s mean of the voice's period, so there is no fast tracking at all (flatter; Intonation and Drift still apply); **Sibilance** and **Plosives** (-100..+100 %, rows on THE BREATH): S / SH / F sounds and plosive bursts from -12 dB (Sibilance went to -30 dB in 1.2.1) to +6 dB, as a gain on the unvoiced grains (a burst = an onset that dies away within 15 ms, plus 25 ms after it). The Pace picture rounds its melody with Glide, the Breath picture shows S and P marks.
- Offline (`t_mum.cpp`, 225 checks, the same 3 old failures): a synthetic voice with an 11 Hz, 5 % pitch flutter comes out at 32 cents RMS flutter with Glide 0, 2.0 at 50 %, 0.8 at 100 %, 1.0 with tracking off, with the median pitch within 2 cents of where Pitch put it; Sibilance -100 / +100 moves the S sounds -12.0 / +6.0 dB with the vowels unchanged (0.0 dB); Plosives -100 / +100 moves the T bursts -4.8 / +4.8 dB (the burst and the aspiration after it) and leaves the S sounds alone; live mode finite. Honest limits: the test voice is synthetic and clean, so it cannot say whether Glide fixes the real jumps you heard (they may come from the detector, which Glide also rounds off, or from the voice itself); an S that overlaps a vowel is a voiced grain and is not touched; the burst test is a level-drop heuristic and may miss soft or voiced plosives (B, D, G).

### Masquerade 1.1.0: Pitch Steadiness (2026-11-16; tested offline, not auditioned)
- New parameter **Pitch Steadiness** (0-100 %, default 50, last in the table; presets leave it alone like Live Take and Mode; row 'Steady' on THE WOBBLE card). Warble in a pitch-shifted voice comes from the pitch marks following the detector's flicker, so each mark's period is now slewed toward the detector's value (up to 60 % slower at 100 %) and the waveform-match search window shrinks (up to half), which smooths how fast the output pitch can change. 0 is exactly the 1.0 behaviour (bit-identical).
- Honest limit: on the test speech (a clean synthetic voice) the detector does not flutter at all (0.22 cents RMS at 0, 50 and 100 %), so the test shows the control does no harm (0.27 cents at 100 %), not that it cures a real warble. If a real voice still warbles, check Pitch Drift (some Characters set it), Intonation and Timing Jitter first; send me a listening note and I will tune the range.
- Test: `t_mum.cpp` (208 checks; the 3 older failures are unchanged and not from this: formant -30 % F2 ratio, jitter bounded, and a 96 kHz finite check).

### Revenant 1.1.0: record, render, drag out (the way it was meant to work) (2026-11-16; engine tested offline, editor syntax-checked only)
- New **Mode** parameter at the end (Render, the default; Live). **Render**: press ARM INPUT, play your sound once on the track, and it is recorded (the kit's input capture, stops when you stop playing), rendered in the background into two takes (voice and swell, swell only) and ready on DRAG THE RENDER; AUDITION plays it on the track (the engine runs ahead at the start, so it begins at once). The track passes straight through in Render mode and the plugin reports 0 latency. **Live** is the 1.0 behaviour (look-ahead latency on the track). Dropping a file or LOAD FILE still works, and now auditions it.
- Louder swell: it is levelled to the phrase (the swell's loud end matches the source's loudness, then Swell Level). Before, it was about a tenth of the voice (RMS 0.025 against 0.37 in a test); now about a quarter, with the peak unchanged. Live mode's voice was checked over 60 s of phrases: output equals the delayed input all the way through, with swells between.
- Offline (`tests/t_revenant.cpp`) passes, with new checks: Render mode has no latency, ARM INPUT records a played phrase (1.22 s) while the track passes through, the audition starts within 1.5 s with a swell then the voice.

### Aether, Reaver, Revenant 1.0.1: no noise on 7.1 tracks (2026-11-16)
- With the track's channel set to 8, the kit hands an engine an 8-channel output buffer that is not cleared, and these three engines wrote only left and right, so the other six channels carried whatever was left in memory (Revenant muted the track; the host saw something very loud). Each now writes silence to channels 3 to 8. Stereo tracks are unchanged. The kit itself now clears that buffer too (`SkProcessor.h`: `double out[sk::MaxOut] = {};`), so an engine that forgets cannot make noise. Checked: every other stereo-only engine (Behemoth, Changeling, Sieve, Vessel) already wrote silence to channels 3 to 8 and every surround engine writes all eight, so no other plugin's sound changes and none needs a version bump.

### Revenant 1.0.0: new reversed-reverb swell (2026-11-16; engine tested offline, editor syntax-checked only, not built or auditioned)
- New kit plugin (`plugins/alternative/Revenant`, a Rite; VST3 categories Reverb, Modulation; docs in `docs/REVENANT.md`): the Lich King rise. In front of every phrase it puts the reverb of the phrase's own first moments, played backwards, so it builds and breaks into the voice. It works from a **Look-ahead** (1.5 / 2.5 / 3.5 / 5 s) that is reported as latency: the host moves the other tracks, so in playback and bounce the plugin hears each phrase before it is played (not for monitoring while recording). Per phrase: onset after a Pause of quiet (Sensitivity) -> the first Source seconds are pitched (Aether engine; down an octave by default, formants follow) with an optional octave-up Shimmer copy -> an 8-line reverb (Size) rings for Swell seconds -> reversed, Curve-shaped, Tone-filtered, Width-set, ending a Gap before the phrase. The work is spread over a few samples per call (no spike; worst single call 0.4 ms), the Swell is shortened if the Look-ahead cannot hold it, one phrase is handled at a time. Voice, Swell Level, Swell Only (a bed to layer), Output. 12 presets.
- File render (the window's disc takes a dropped sound, or LOAD FILE): the same engine runs over the file with a lead-in of silence, in the background, and gives two takes to drag out: voice and swell, and swell only (`TakeSet`, `DragSet`, saved with the session).
- Offline (`tests/t_revenant.cpp`) passes: a swell before each phrase and nothing before it, it builds (last third 20 x the first), the gap is quiet, the voice comes through, Swell Only removes the voice, every preset and look-ahead clean, no NaN, CPU 0.65 %. The render path was checked by a small offline run (lead-in swell, no voice in swell only).

### Farcall 2.0.0: Crypt folded in (materials, an opening, jittered reflections) and a new window (2026-11-16; engine tested offline, editor syntax-checked only, not built or auditioned)
- **New parameters at the end of the table** (old sessions and presets load unchanged; ids `material`, `opening`, `jitter`): **Material** (Off, Stone, Iron, Oak, Flesh, Mist, Stained Glass), **Opening** (0-100 %), **Jitter** (0-100 %). Ported to plain C++ from the Gemini Crypt draft (its JUCE code and UI are not used): per material a mass-law low-pass pair, three modal rings that loud hits shake up to 7.5 dB, a 240 Hz low/mid split with a squashed low band, an edge-diffraction path (lower corner, grazing high shelf) and a Woodworth ITD from the pan; Opening is a pinhole high-pass leak plus a slit-whistle band-pass; Jitter is 12 seeded early-reflection taps (timing nudged up to 3 ms) into the place. All three are opt-in: with Material Off, Opening 0 and Jitter 0 the engine path is the 1.9 one.
- **8 new presets** (37 in all): Dungeon Wall, Iron Portcullis, Oak Door Ajar, Through the Hide, Eldritch Veil, Cathedral Window, Keyhole Whistle, Crack in the Stone. The first 29 are unchanged.
- **New editor**: the wide Hand (frame 3, 900 x 624, Book II): a plate (Space, Motion + GO, Haunted, Barrier, Material lists; your sound card; PLAY / LOAD / FORGET; DRAG THE SET; the field with a draggable bell) over three cards: I WHERE, II WHAT'S BETWEEN, III WHAT HEARS IT, each with a picture that follows its settings; the gear opens Closest, Doppler, Ground, Scatter, Match levels, Output, Ceiling, headphones, LFE, Lock Randomness. The ritual circle (SkRite Stage/Editor) is gone from Farcall; the take renderer, DRAG THE SET and the sound box (SkRiteSound.h) are kept.
- Offline: `tests/t_fcl_compat.cpp` (the 29 old presets render bit-identical to 1.9: checksums match), `tests/t_fcl_material.cpp` (every Material at Amount 20/60/100 lands within -3.2 and +1.3 dB of Open at the same distance; no NaN; the Opening lets more through, also with Material Off; same seed = same reflections, another seed differs, Jitter 0 adds nothing; switching Material and Amount while playing is stable; worst CPU 9.5% of a core with material + opening + jitter + haunted, default 2.5%); the five older Farcall tests still pass.

### Reaver 1.0.0: new melee swing designer, an effect only (2026-11-16; engine tested offline, editor syntax-checked only, not built or auditioned)
- New kit plugin (`plugins/cantrips3/Reaver`, a Rite; VST3 categories Spatial, Modulation; docs in `docs/REAVER.md`). From Specter in the Gemini bundle, with its rule kept and tightened: it only processes the input (summed to mono) and generates nothing, no synth, no noise. Your sound flies a cubic Bezier through four draggable nodes round the listener (or an orbit for the Flail): true Doppler from a Hermite-read delay, Woodworth interaural delay, head shadow and level difference, a 3-band split (weight under 180 Hz that swells as it comes close, edge over 2.2 kHz that opens with speed), a four-stage all-pass whip chirp, a speed-swept bright band, Kinetic (loudness follows speed), Suction (a swell before the hit) and Gap (a raised-cosine hole before the hit). Swings: Cleaver, Rapier, Polearm (two passes), Flail (orbit with flutter), Riser. Triggers: Loop (tempo sync locks to song position, Rest), On Hit (a transient in the input starts one swing; Holdoff), Scrub (Position). Latency 0. 14 presets.
- Dropped from Specter: the reversed 'suction' (a live effect cannot reverse its input) is a swell and brightening instead; the analytic-velocity Bezier is a finite-difference speed (same result, handles Scrub).
- Offline (`tests/t_reaver.cpp`) passes: left-to-right pan, silent rest and silent before a hit, one swing per hit, Doppler +4.5 % rising toward you, bands recombine within 1.1 dB, the gap is a hole (>20 dB down), no NaN in any swing x trigger, all 14 presets clean, renders repeat, CPU 2.3 % of a core worst case.

### Aether 1.0.0: new live pitch and formant shifter (2026-11-16; engine tested offline, editor syntax-checked only, not built or auditioned)
- New kit plugin (`plugins/alternative/Aether`, a Rite; group `alternative`; VST3 categories Pitch Shift, Tools; docs in `docs/AETHER.md`). Made from a Gemini draft (AetherShift + Crypt + Specter bundle): that draft's engine did not shift correctly (+12 st came out at the input pitch, levels swung -27 to +5 dB), so the engine is new: Laroche-Dolson peak shifting with tracked-peak phase continuity (between-frame and between-bin coherence), the same rotation on both channels (stereo phase difference kept), a spectral-flux transient reset, a Tonality Limit, true-envelope formant control (Keep Formants / Formant), 4x overlap (8x at Ultra), one FFT for both channels. Latency = one frame: 1024 / 2048 / 4096 samples (Live / Balanced / Ultra), reported to the host.
- Offline (`tests/t_aether.cpp`, `tests/t_presets.cpp`): pitch exact (+-0.01 Hz) from -24 to +24 st, tone purity 1.000, level within -1.7 dB (Balanced), 0 st is the input delayed bit-exactly (-136 dB), stereo phase difference 60.0 -> 60.0 deg, click keeps its crest, Keep Formants holds a vowel's centroid (ratio 0.86 against 1.41 without), no NaN in any quality / link / shift, 18 presets ok, worst CPU about 10% of a core (offline, -O2, a formant shift on). Known limit: partials closer than about 2 bins (50 Hz at Balanced) merge, so low close chords need Ultra.
- Build: added to CMakeLists, the `alternative` workflow and Build All. New workflows: **Build Selected** (type plugin names) and **Build Set 1, 2, 3** (20 plugins each, oldest first; `tools/gen-build-sets.py` rewrites them).

### Portal, Lich, Coven, Farcall: listening-note fixes (2026-11-15, not auditioned)
- **Portal 1.12.0**: the crossing no longer synthesises sound; with silent input the output is silent in every realm, mode and preset (130 cases). The old noise, boom and whoosh are an opt-in 'Generated Layer' (default off). 'Burning Riser' is now 'Burning Ascent', 'Stinger on Every Hit' is 'Gate on Every Hit'.
- **Lich 1.14.0**: 'Pitch Tracking' On/Off (default On, presets unchanged). Off skips the detector; pitch, harmony and doubles become fixed semitone offsets.
- **Coven 1.1.0**: 'Role Shape' (0-100 %, default 0: each role band-limits and compresses its layer to the role's typical range) and 'Make-up' (-12..+12 dB); card V is now The Shape, card VI shows lost and made-up dB; role presets use Role Shape.
- **Farcall 1.9.0**: 'Barrier Body' (default 60 %): a low shelf and make-up per barrier so a barrier muffles the highs but keeps the low end, within about 1.4 dB of Open; Body 0 is the old sound. Old sessions sound fuller and louder behind a barrier.

### Coven 1.0.0: new SFX layer-stack coordinator (2026-11-14; editor added 2026-11-14, not built as a VST3 and not auditioned)
- New kit plugin "Coven - SFX" (`plugins/alternative/Coven`, design and editor API in `docs/COVEN.md`): one instance per layer of a sound effect (Role: Impact, Body, Tail, Air, Sub, Texture, Custom; or Master on the SFX bus) in a Group (1-16). The layers hear each other through a lock-free same-process registry or a sidechain input (Link: Auto, Same process, Sidechain; both give the same result), analysed 8 frames back on the host timeline so the host's processing order and block sizes never change the result. Modules: spectral carving in 24 bands by a role ownership table (Depth, Max Cut, Speed) with same-loudness make-up in the bands the role owns; low-end ownership (only Sub / Body keep the sub region; Auto or Manual high-pass); time alignment by transients inside a fixed latency (1024 samples at 44.1 / 48 kHz) and polarity (Auto / Invert); a coherence check; a Weight macro that keeps the stack's loudness. Plain verdict (Phase, Timing, Low end, Mud) with idempotent fixes; the Master lists every layer's problems and can capture a hit for a drag-out (API only). 16 parameters, 22 presets. Mono, stereo, 5.1, 7.1. Bit exact with every module off, and when alone.
- Offline test `tests/t_cov.cpp`: 145 checks pass (seeds 7, 3, 19): planted overlap -1.55 dB (Max Cut 6) / -2.42 dB (12) at sum loudness within 0.3 dB, sub removed from a non-owner (-36 dB) and kept in the Sub, a 7 ms delay found as 6.84 ms, an inverted layer flipped (+3.6 dB at 70-130 Hz), both transports identical (null under -94 dB), bit-identical across orders and block sizes, random join / leave / jump stress, verdict and fixes, CPU about 2 % per instance.
- Kit (opt-in, no other plugin changes): `SkProcessor` gives an engine with `sidechain (sc, numSc)` a second, optional "Sidechain" input bus (mono / stereo) and hands it the samples; the main input counts bus 0 only for such engines. Syntax-checked against JUCE only.
- Editor (`CovenEditor.h/.cpp`, wide Hand, frame 3, six cards: Carve, Low End, Time, Phase, Weight, Out): plate with the coloured Role list, Group, Link and Sidechain Holds, THE STACK (every layer's 24-band spectrum overlaid in its role colour, this one bright, the sum, carve notches and the gap it takes, the mud bands, the low cut, a tag per layer with its shift and polarity), the verdict with fix buttons, CAPTURE with a drag-out chip for the stack bounce (Master), the mud meter and the gear (reset, relearn, clear). Kit (opt-in): `SkProcessor::engineForUi()`, a read-only engine accessor for the capture. Rendered headless with a synthetic 5-layer stack (registry), alone, Master and sidechain; syntax and layout checked, not built as a VST3. Wired into CMakeLists, build-alternative, build-all, names, descriptions, DAW_SETUP and the REAPER tags.

### Masquerade 1.0.0: new NPC-variants voice processor (2026-11-14; editor added 2026-11-14, not built as a VST3 and not auditioned)
- New kit plugin "Masquerade - Voice" (`plugins/alternative/Masquerade`, design and editor API in `docs/MASQUERADE.md`): one voice actor becomes many background characters. A recorded line (slot 0, up to 8 s, loaded or ARM INPUT) is rendered into 1-16 seeded variant TAKES (slots 1-16, saved with the session) to audition and drag out, or the character is applied live as an insert (Mode Live; latency 2696 samples / 56 ms at 48 kHz, constant). Phase vocoder (N 2048, hop N/4) with Laroche-Dolson peak shifting (fractional, phase-locked) for formant-preserving Pitch, a cepstral envelope (max-filtered, liftered at 0.75 of the pitch period) for Formant, Rate by the analysis hop (vowels stretch, consonants keep their length; takes only), unvoiced frames (S, T, breaths) passed with their own phases above 1.5 kHz (S Follow moves them a share of the formant shift), Breath (envelope-shaped noise, softer upper harmonics), Tone, Intonation (monotone to sing-song), bounded seeded Timing Jitter (12 ms) and Pitch Drift (25 cents), loudness matched to the line, 1.5 ms limiter at the Ceiling. 15 characters (Old man ... Robot-ish, Custom; `characterFix`), Variation and Seed (Kronecker offsets: distinct, bounded, bit-exact repeats), `renderTake` / `renderTakes`, `analyseLine` (waveform, f0, segments, envelope, F1-F3), plain verdict with bounded fixes. 18 parameters, 27 presets (crowd sets: Tavern Walla 8 / 16, Guards Shout, Village Gossip, Goblin Horde, ...). Mono, stereo, 5.1, 7.1. Bit-exact when nothing is asked.
- Offline test `tests/t_mum.cpp`: 206 checks pass (pitch within 4.4 cents at +-6 st, envelope correlation >= 0.99 at +-4 st; formants within 0.5 % of the request with f0 within 1 cent; rate exact, pitch kept; S / T energy within 0.4 dB; loudness 0.00 dB takes, 0.02 dB live; takes distinct and repeatable; block sizes identical; latency and bit-exact transparency in 1 / 2 / 6 / 8 channels; CPU 5.0 % stereo 48 kHz; 15 characters and 27 presets; verdict and fixes; 44.1 / 96 kHz).
- Editor (`MasqueradeEditor.h/.cpp`, wide Hand, frame 3, six cards: Voice, Pace, Breath, Wobble, Crowd, Out): plate with the two-column Character list (writes `characterFix`), THE LINE (waveform by voiced / unvoiced / quiet, f0 contour and where Pitch and Intonation take it; live history in Live mode; click to play), THE TAKES (up to 16 cards with pitch / formant / rate, click to play, drag out as WAV, right-click save / Live Take), the verdict with fix buttons, Mode, ARM INPUT, DROP A LINE (drop anywhere on the plate or click to choose), Seed dice, RENDER TAKES with progress (takes also follow changes after 0.6 s in Takes mode), a gear (stop, reset live, clear takes, forget line, open file, about: background and minor characters, not hero close-ups). Wired into CMakeLists, build-alternative / build-all, names, descriptions, DAW_SETUP, REAPER tags, CLAUDE.md. Seen in the headless harness only (website/screens/Masquerade.png); manual in website/plugins/Masquerade.json. Version stays 1.0.0 (not yet released).

### Herald 1.0.0: new dialogue rider (2026-11-14; editor added 2026-11-14, not built as a VST3 and not auditioned)
- New kit plugin "Herald - Voice" (`plugins/alternative/Herald`, design and editor API in `docs/HERALD.md`): rides the recording, not the acting. Lines are found with a speech detector (voicing, whisper, S and pop frames, a stationary-noise floor, Line gap), each line gets one gain from its meter-like loudness (BS.1770 blocks, S and pop frames left out) plus a slow ride from its voiced frames; pauses never lift (Pause lift). Keep Performance reads each line's effort (brightness and pitch against the voice's normal lines, whisper or not) and keeps that part of its loudness. Live (look-ahead 250 ms / 600 ms / 1.5 s, latency 252 / 602 / 1502 ms) and Scanned (play once with Scan on: a map of the lines keyed by host timeline position, saved with the session, played back exactly; nudges, delete, clear). Target, Spec (Game / Broadcast -24, Streaming -16, Cinema -27, Custom), Character (Hero, Villain, Narrator, Whisperer, Crowd, NPC, Custom), Max boost / cut, true-peak Ceiling, Output. Plain verdict (ALL EVEN / N LINES OFF, up to five lines, bounded fixes), MATCH LINE, `renderTake()` for a drop-a-take chip. 16 parameters, 21 presets. Mono, stereo, 5.1, 7.1 (centre-led, linked). Bit-exact at Level 0 and Ride 0.
- Offline test `tests/t_hrl.cpp`: 107 checks pass (latency, transparency, layouts, CPU about 0.9 % stereo, line spread 5.2 -> 0.1 dB, Keep 0 / 100, pauses, bursts, Live convergence and slew, Scanned repeatable across block sizes, save / load, jumps and loops, renderTake, verdict and its fixes, presets, 44.1 / 96 kHz).
- Kit (opt-in, no other plugin changes): `SkProcessor` calls an engine's optional `setPlayhead (samplePos, valid)` with the host's timeline position of each block (not compiled yet: no JUCE here).
- Editor (`HeraldEditor.h/.cpp`, wide Hand, frame 3, six cards): plate with the Character list (writes `characterFix`) and Anchor box, THE LINES (blocks by length and loudness, LUFS and gain numbers, status colours, whisper stripes, target line, current-line glow, playhead, scan coverage; Scanned drag / wheel nudges, double-click reset, right-click delete or clear; Live shows the recent lines), the verdict with fix buttons, Mode, Scan (turns off when a pass ends), Look-ahead, MATCH LINE, CLEAR MAP (two clicks), a gear (clear map, clear nudges, reset analysis, forget take) and a drop-a-take chip (`renderTake`, lines shown read-only, re-render 0.6 s after a change, drag-out). Wired into CMakeLists, build-alternative / build-all, names, descriptions, DAW_SETUP, REAPER tags, CLAUDE.md. Seen in the headless harness only (website/screens/Herald.png); manual in website/plugins/Herald.json.

### Sir Longbody 1.6.0: the armoury (2026-11-14, not auditioned)
- New picture (the bakery is gone): the royal armoury. Sir Longbody is a dachshund knight (great helm with a red plume, red tabard with a bone) whose body is a row of steel plates: about 5 per 1x, up to 22 drawn, one small-helmed plate below 1x. Two tailor mice hold a tape measure from his nose to his tail with its number (2.6 KNIGHTS), a ladder for the tailor above 6x. A blacksmith mouse strikes an anvil by the forge: the speed follows Keep Attacks (at 0 he files and hums). Smear = forge sparks, steam and a fog over the whole scene (full at 100 %). Wag = the tail sweeping and helmets shaken off the shelf with CLANG (more of them with more Wag). A rendered result ready = the sword at his side; while it plays the forge burns high and the plates light up along it.
- Controls moved with the picture: click the forge (was the oven) to listen, drag the brass slider on the measuring rod on the floor (was the rolling pin) to set Stretch. The scroll, status messages, preset bar, ARM INPUT, chip and bars are unchanged. Help text rewritten. Sound, parameters, presets and engine unchanged. Hash in the scene is unsigned. Syntax-checked and rendered with the headless UI harness only.

### Liturgy, Harbinger, patch: the 'BOOK IV' ribbon fits its text (2026-11-14)
- Kit `SkUI.h`: the ribbon beside the title grows when its (now larger) text would not fit; 'BOOK IV' had its V under the flag. Only ribbons that overflowed change. No sound change.

### Wayfarer, Tongues, Farcall, patch: layout fixes (2026-11-14)
- Wayfarer 1.4.1: the ground below the horizon was drawn black (the ground palette had no alpha, so every surface rendered transparent-black); it now shows its colours, grain, snow and footprints. Tongues 1.5.4: tablets are wider (60 x 28) on a slightly larger ring so names like Dwarvish and Draconic fit and tablets no longer overlap; the language blurb moved above the take cards (clear of the Rasp and Mumble dials); the cards are shorter; the busy arc moved in so it no longer crosses the Pitch and Lilt labels. Farcall 1.8.2: Motion's value fits ('Approach'); the bell stands a little more upright so it no longer lands on the Range label at long range; the middle ring's metres label moved to the top so the readout does not overprint it. Kit `SkRite.h`: Node gained opt-in `choiceFont` and `choiceBoxW` (defaults unchanged, so no other plugin changes). Syntax-checked and rendered headless only.

### Conjure 1.12.2: leftovers of the 1.12.0 removals (2026-11-14)
- The footer no longer shows `MODE` (there is no Kit mode), and the RENDER > OTHER tab no longer has the SWITCHES button (its message pointed to a page that no longer exists). Editor only.

### Exorcist 1.0.0: new voice cleanup plugin (2026-11-13; editor added 2026-11-14, not built as a VST3 and not auditioned)
- New kit plugin "Exorcist - Voice" (`plugins/alternative/Exorcist`, design and editor API in `docs/EXORCIST.md`): recorded-voice cleanup for game and film VO. Hum notches on tracked 50/60 Hz mains (8 harmonics), spectral hiss reduction with a learned profile, Floor and Keep air, mouth-click repair (LSAR / band cut), breath reduction (Natural), de-ess and de-plosive, light dereverb (Tail / Early), slow level evener, look-ahead ceiling; Voice type (Warm male, Bright female, Child, Whisper, Creature); Listen to what is removed; `renderTake()` for the Render Clean chip. 18 parameters, 23 presets. Mono, stereo, 5.1, 7.1 with linked detection. Latency 1776 samples at 48 kHz, bit-exact with every amount at 0.
- Editor (`ExorcistEditor.h/.cpp`, wide Hand, frame 3, six cards): plate with WHAT IT HEARS (found / left per haunting), THE TAKE picture with coloured marks (dim once removed), the verdict headline and up to five lines with their fix buttons, Voice type list, Listen switch, a gear (relearn noise, reset analysis, forget take) and a drop-a-take chip: drop an audio file (first 2 channels, 10 min) and it is rendered clean with `renderTake` in the background, again after each settings change, to drag out (Listen renders what was removed). Wired into CMakeLists, build-alternative / build-all, names, descriptions, DAW_SETUP and the REAPER tags. Seen in the headless harness only (website/screens/Exorcist.png).
- Analysis and verdict (`ExorcistAnalysis.h`): counts and levels per haunting, a 25 s take picture with marks, ALL CLEAN / HAUNTED / N HAUNTINGS REMAIN with up to five lines and idempotent fixes.
- Offline test `tests/t_exo.cpp`: 97 checks pass (transparency, latency, layouts, CPU about 2 % stereo, each module, clean voice ALL CLEAN, counts, fixes, presets, 44.1/96 kHz, render, parameter jumps).
- Kit (opt-in, no other plugin changes): `SkProcessor` calls an engine's optional `processMulti (in, numIn, out)` with every input channel in kit order instead of the stereo fold.

### Conjure 1.12.1: Windows build fix (2026-11-13)
- ConjureEditor.cpp: the delayed note-off in playNote and playLayer used a nested init-capture of `this` that MSVC reads as the outer lambda (errors C2440, C2119, C2660 in the Windows build). The inner lambda now reuses the outer SafePointer. No behaviour change.

### Masonry, Hollow, patch: label crowding fixed (2026-11-13)
- Masonry: the twelve-knob strip's labels shrink to fit their slot (Exaggerate no longer cut off), and the echogram title no longer touches its legend row. Hollow: the Coupled Room sliders sit clear of the Chamber buttons. `FabUI.h` knob labels gained an opt-in minimum scale (other standalones unchanged). No sound change.

### Behemoth, Gnomicide, Goblin Gate, Loot, patch: layout fixes found in real renders (2026-11-13)
- Kit `SkCantrip.h`: a cantrip with four or more rows (Behemoth with Slam, Gnomicide, Goblin Gate) now uses tighter rows so the last one no longer runs into the footer line. Loot: RESET LAYERS moved down so it no longer covers the 'layer holds your sound' diamonds. No sound change.

### Rites (Conflux, Vessel, Changeling, Congregation, Corruption, Farcall, Grindstone, Ono, Ouroboros, Penrose, Tongues, Plate, Quarrel, Undercroft), patch: footer and label fixes found in real renders (2026-11-13)
- Kit `SkRite.h`: the footer (preset name, output mode) moved up so the right-hand output label no longer overprints the credit line; node labels now shrink to fit their slot (Clean Bleed, Remove / Add, Ghost Choir, Approach were clipped). No sound change.
- Conflux: fixed a compile error in the 1.12.0 drag-a-Sigil code (`itemDragMove`, the JUCE callback name). Farcall: the barrier readout showed Glass and Pipe as Water (index clamped to 3, now 5).

### Liturgy 1.6.1: cards I and IV fit their fourth row (2026-11-13)
- Found in a real render: Voice and Might sat under the card title because the Intone and Metal dials were too tall. Both dials are now the smaller size; sound unchanged.

### Conjure 1.12.0: no Rack, no Switches, no Kit mode (2026-11-13, not built or seen)
- The RACK and SWITCH chips are gone (eleven chips now: four layers, then Spell, Evolve, Vary, Chain, Lanes, Mods, Render, in three rows like Conflux's plate). Their pages are no longer reachable; the engine code stays so old sessions still load, but a rack effect or switch override saved in an old session is not editable (the rack effects still sound).
- Kit mode is gone from the window: the Mode selector, the Kit low key setting, the kit-key numbers and the per-key chain picker. An old session saved in Kit mode opens as Chromatic. The engine's kit code is untouched.
- Era now has the plate's whole left width. Editor not compiled: send a screenshot.

### Conjure 1.11.0: a simpler Generator menu (2026-11-13, not built or seen)
- The layer's Generator menu now leads with twelve essential generators (Click, Burst, Thwack, Osc, FM, Formant, Whoosh, Shimmer, Rumble, Sparkle, Wind, Electric) under their four roles; the other seven (Blip, Crack, Arp, Dust, Fizz, Bubbles, Feed) wait under "More generators". The one a layer plays now always shows. Sound, parameters and presets are unchanged. Editor not compiled.
- Only the first part of the Conjure rework. The deeper "reworked possibilities" (what Conjure can do beyond the layer stack) was never specified and is not started: tell me what you want (for instance: fewer layer FX types, or Rune / Evolve / Hum reworked) and I will do it.

### Conflux 1.12.0: drag a Sigil onto a dial, no Grimoire, reworked Patterns (2026-11-13, not built or seen)
- **Drag a Sigil onto a control.** Drag a Sigil from the list on the Ritual plate (or from card II) onto any continuous dial of the selected place (card IV): the dials a Sigil can move light up, the one under the pointer glows, and dropping binds the Sigil to it (the first free target slot of its three, depth 50 % if it had none; if all three are taken the last is replaced; a bound dial keeps its depth). Hold on a dial to read what it will do in the status line.
- **The Grimoire tab is gone.** Four tabs now: RITUAL, SIGILS, PERFORM, MASTER. Manifestations load from the Codex on the Ritual page and the preset chip as before. (The panel's code is still in `ConfluxPanels.cpp`, unused.)
- **The three 16-step Patterns reworked** (SIGILS page): each gets **Length** (1 to 16: a 12-step pattern drifts against the bar), **Rotate**, **Chance** (a fixed hash per step, so a song repeats the same way every run) and **Shape** (Gate, Rise, Fall, Pulse; for a Pattern driving a control). Right-click the steps for Clear, Fill, Dice (random) or Euclid (2 to 9 hits over the Length). Length and Rotate also reshape the steps a Pattern lends to the Stammer, Halt and Tremor. Steps past the Length are dimmed; clicks edit the step you see.
- Defaults (16, 0, 100, Gate) leave every old session bit-identical (53 factory and pattern setups hash-checked). Test `tests/t_patterns.cpp`; `conflux_test.cpp` all passed. Editor not compiled: the drag code, the new controls on the pattern rows (steps now 250 px wide) and the four-tab header need a screenshot.

### Farcall 1.8.0: the field itself, and the hidden settings on the ring (2026-11-13, not built or seen)
- **Ground** (0 to 100): the ground reflection, a hair late and out of phase, so the highs get the swept comb of a sound heard across open grass, stronger with distance. **Scatter** (0 to 100): wind and heat flutter the whole sound (the place with it) unevenly, more the farther away it is. Both default 0 (old sound bit-identical: all 25 old presets); 4 new presets. Test `tests/t_fcl_field.cpp`.
- **On the ring now:** Motion, Speed and Haunted (the haunted place) are dials on the ring with the old seven (ten, 36 degrees apart). Closest, Doppler, Ground and Scatter are on the first settings page; Echoes, Whispers, Presence and Weather on the second. Editor not compiled: the ten 84 px dials may touch, send a screenshot.
- Still free-standing: GO, drag the set, drop a sound. Needs your ears for Ground and Scatter at 100 to 700 m.

### Portal 1.11.0: three stranger realms and Strange (2026-11-13, not built or seen)
- **Realms 6 to 8:** Shattered (grains of the sound thrown at random pitches and places, then bit-crushed), Inverted (the spectrum turned upside down: lows cut, a ringing modulation, an inharmonic echo) and Dreaming (a warbling tape drift, a shadow at a quarter-second, a very long soft tail). The realm list is two columns now; each has its own colour and portal swirl.
- **Strange** (0 to 100, under the realm list): works in every realm, old and new: a slipping, drifting tape plus a ring modulator wandering 60 to 560 Hz, so the sound goes inharmonic and bell-like. 0 is off.
- All 40 old presets render bit-identical (hash check, 40 old presets); 10 new presets. Test `tests/t_realms.cpp` (every realm x Strange: no NaN, repeatable, about 3 to 5 % CPU). Editor not compiled; send a screenshot of the plate. Needs your ears: these are meant to be strange.

### Harbinger 1.13.0: Thick (2026-11-13, not built or seen)
- **Thick** (0 to 100, in THE HIT): a master stage on the whole render, live and in the dragged file: a linked parallel squash (8:1) brought back under the original, warm saturation of everything under 300 Hz, and a low shelf. About +5 dB RMS at 100 under the same peaks, so it sounds fuller and more cinematic, not just louder. 0 is the old sound (all 38 golden hashes bit-identical). Stems are exported without it so they still add up.
- Two presets (Trailer Thick, Dark Thick Stinger). Test `tests/t_thick.cpp`. The new row in THE HIT may crowd the card (editor not compiled): send a screenshot. Needs your ears.

### Liturgy 1.6.0: voice types and Might (2026-11-13, not built or seen)
- **Voice Type** (Any, Low Voice, High Voice, Child / Falsetto, Whisper): moves the 20 vocoder bands to suit the speaker (Low reaches down to 55 Hz, Child starts at 170 Hz and reaches 10.5 kHz), adds breath to the carrier and lowers the gate for Whisper. Any is the old layout.
- **Might** (0 to 100): the kit's Slam stage (three-band squash, punch, crunch, push) on the machine voice only, plus more sub weight. Level stays matched to the input. 0 is off.
- All 16 old presets render bit-identical (hash check); 5 new presets. Tests: `tests/t_voice_might.cpp` (no NaN, live switching safe). Editor: Voice row in THE NOTE, Might row in THE METAL; syntax not compiled. Needs your ears on a deep male, a female, a child and a whisper.

### Legion 2.9.0, Siegecraft 1.15.0: less writing on the map, and a map you can blow up (2026-11-13, not built or seen)
- **Much less text on the plate.** The distance labels, the legend, the foe's two-line label, the campaign strip's names, the pace and place line, the hint boxes, the walk and tide box (Legion) and the TIDE, DRUMS, HORNS, ROAR words and the hint sentence (Siegecraft) now show only when the map is blown up. Small, Legion keeps the scene name, the listening note and a one-line "no sounds yet" note; Siegecraft keeps the caption, the wave phase, the Fury gauge and "No sounds yet: click to load."
- **A button in the map's corner blows the map up to fill the window** (everything below the header), with all the writing, and the same button shrinks it back. In Legion the field grows to the whole map; in Siegecraft you stand lower and the rings grow. Everything still works in either size (drag banners, regiments, the route).
- Kit (opt-in, nothing else changes): `sk::ui::MapBase::enableExpand()` adds the button and `isExpanded()`; the wide Hand editor lays an expanded map over the whole window (`mapBoundsFor`) and shrinks it back under the lists. Only these two plugins call it. Editors not compiled (no JUCE here): brace and bracket counts balance, but please send a screenshot of both sizes.

### Gauntlet 1.11.0: layers that change over time, and colour (2026-11-13, not built or seen)
- The Familiar plays perfectly, so every effect sat at full strength for ever and arrived at once. Six new controls act on **everything the effects add** (the chain output minus your own delayed sound), in the gear's pop-up under TIME AND COLOUR; all 0 gives exactly the old Gauntlet (the 38 older presets render bit-identical to 1.10.3): **Ease In** (0 to 8 s: after a quiet stretch the effects rise over this long instead of at once), **Relax** (0 to 100 %, with **Relax Time** 2 to 90 s: the layers sink by up to 18 dB the longer they have been playing, and return after a quiet moment or when the transport restarts), **Wet Tilt** (the effects darker or brighter by up to 9 dB each way, your sound untouched), **Duck** (the effects dip under your own hits and come back between them, like a pump) and **Drift** (the effects wander slowly from side to side).
- Eight new presets that use them, so the presets stop sounding alike: Slow Burn, Breathing Ghosts, Drowning Pad, Pumping Pyre, Glass Rain, Tidal Stutter, The Long Descent, Held Breath (46 in all).
- New offline test `tests/t_gnt.cpp` (there was none): every preset finite and bounded; Ease In 6 s brings the first seconds in at 12 % of the plain wet level and matches it later; Relax 100 over 8 s is 14 % of plain after 24 s and hardly touches the first seconds; Tilt, Duck and Drift each move what they should; everything at the extremes stays bounded. The editor change (six rows in the gear's pop-up) is not compiled (no JUCE here).

### Downmix Check 1.3.0: a plain verdict with fix buttons (2026-11-13, not built or seen)
- The ANALYSIS panel now starts with the verdict for the mode you are listening to: **ALL CLEAR**, **WORTH A LOOK** or **N PROBLEMS TO FIX**, then one line per issue in plain words (the clip peak in dBFS, the correlation and the channels that cancel, how many dB the mono sum loses, a lost LFE, a quiet fold-down), each with up to two **buttons that apply the fix in the plugin**: NORMALISE, TRIM -n dB / +n dB, FLIP LFE, FOLD LFE IN, DOLBY STYLE, SURROUNDS -9 dB (custom coefficients). Problems with no fix in the plugin say so ("fix it in your mix"). The four numbers stay, smaller; the four lights and the tip text are replaced by the verdict.
- The logic is plain C++ in `DownmixVerdict.h` (`makeVerdict`, `fixTargets`) with `tests/verdict_test.cpp` (13 checks: all clear, each issue and the fixes it offers, fixes that are already applied are not offered again, several problems at once). The engine and `downmix_test.cpp` are unchanged. Editor not compiled (no JUCE here).

### Lich 1.13.0: Bark removed, Creature bypass, Clarity and the Slam stage (2026-11-13, not built or seen)
- **Bark is gone** (the Bark stepper, its Intensity, the FIRE button and the parameters); the six game presets that used it (Minion Attack, Elite Pain, Boss Death, Colossal Roar, Distant Banshee Alert, Gremlin Taunt) keep their creature settings without it. The gesture code stays dormant in the engine. Sessions that stored Bark simply ignore it.
- **Creature** (0 to 100 %, default 100, on the Creature page): a crossfade between the creature voice and your own voice (latency aligned) in front of the layers. At 0 the creature is **bypassed** and your own voice goes through, while Sub, Doubles, The Dead, Spells, the Second Voice and the rest keep working, so you can A/B it or keep your words and add only the creature's layers.
- **Clarity** (0 to 100 %, default 0, same page): your own consonants (everything above about 2.4 kHz) come back over the creature, so words stay understandable instead of dissolving into the creature.
- **Slam, Squash, Punch and Crunch** (in the gear's pop-up, all 0): the Matterize-style stage now shared as the kit's opt-in `SkSlam.h` (three-band squash, punch, crunch, a push into the ceiling; after Behemoth 1.9), applied to the finished stereo output before the ceiling. At 0 it is skipped exactly.
- Offline: the 36 presets that never used Bark render bit-identical to 1.12.3; `tests/t_lch_new.cpp`: Creature 0 passes your voice through (best-lag correlation 1.0) and 100 does not (0.02); Clarity 100 raises the energy of a fricative by 1.5 times; Slam 100 is 2.5 times louder in RMS with a crest factor of 1.5 (from 3.7) and under the ceiling; Slam 0 is exactly the plain creature; all 12 creatures at the extremes are finite. `t_lch.cpp` still passes. Editor not compiled (no JUCE here).

### Behemoth 1.9.1, patch: the slam stage moved to the kit (2026-11-13)
- The Slam stage is now `sk::Slam` in the kit's new `SkSlam.h` (used by Lich 1.13 too); Behemoth's sound is unchanged (offline: bit-identical).

### Behemoth 1.9.0: Slam, Squash, Punch and Crunch (2026-11-13, not built or auditioned yet)
- Behemoth could only add weight and held the level back; it could not hit hard. A **Matterize-style stage** now sits after the Output trim and before the ceiling: a three-band squash (low below 140 Hz, mid to 2.4 kHz, high above; ratio up to 10:1 with the peak height kept, so it gets denser, not quieter), **Punch** (the front of each hit, detected on the mid and high so a steady bass does not ripple), **Crunch** (an asymmetric saturation of the middle with its DC always taken out) and a soft push into the ceiling. **Slam** (0 to 100 %) is the one-knob version: it raises Squash (to 90 % of the Slam amount), Punch (70 %) and Crunch (60 %) together and pushes the level up to about +10 dB into the ceiling. **Squash**, **Punch** and **Crunch** are also on their own page. All at 0 is exactly the old Behemoth (the 11 older presets render bit-identical).
- Five new presets: Slam, Meteor Impact, Concrete Boom, Gore Hit, Cinematic Hammer. The main window gets a Slam bar; the Slam page holds Squash, Punch and Crunch.
- Offline (`tests/t_slam.cpp`): on a falling boom Slam 100 makes it 3.3 times louder in RMS (crest factor 4.3 to 1.5) and on a hit 3.9 times (8.5 to 2.2), under the ceiling (0.89); Squash alone makes it denser; silence stays silent; switching each on and off while playing is smooth; `behemoth_test.cpp` still passes (CPU about 1 % of a core). Not auditioned: please tell me whether it is intense enough or too much.

### Masonry 1.7.0: Exaggerate, Brightness and Giant, plus twelve ready-made rooms (2026-11-13, not built or seen)
- Three artistic controls on top of the geometry (the strip now has 12 knobs; all neutral at their defaults, so old rooms and sessions are unchanged): **EXAGGERATE** (0 to 1: the quiet reflections are lifted most and everything a little, so even a small or soft room reads as a space), **BRIGHTNESS** (-100 to +100: darker or brighter reflections by moving every tap's low-pass cutoff up to a factor 2.8, on top of the materials and the air) and **GIANT** (1 to 10 x: stretches every reflection's excess delay, so the same room sounds that many times bigger, an impossible hall or canyon, while the levels and the tail window stay as set).
- **Twelve ready-made rooms** in `docs/rooms/` (Closet, Tiled Bathroom, Stone Crypt, Dungeon, Bunker, Sewer Pipe, Wooden Hall, Throne Room, Cathedral, Warehouse, Canyon, Forest Clearing): `.room` files that Masonry and Hollow both load, so the early reflections and the tail are the same space. See `docs/rooms/README.md`.
- Offline (`tests/masonry_cinema_test.cpp`): defaults bit-identical; Giant x3 triples the delays; Exaggerate lifts the quietest eighth of the taps by 10 dB and the loudest by 3 dB; Brightness at the ends moves the high-frequency share down to 0.22 and up to 1.10 from 0.59; the extremes stay finite (peak 0.26). `masonry_test.cpp` still passes. Editor not compiled (no JUCE here).

### Hollow 1.4.0: cinematic overrides on top of the physical model (2026-11-13, not built or seen)
- Three new controls in the bottom strip (the strip has 11 knobs now), all neutral at their defaults so every old room and session is unchanged: **DECAY** (0.25 to 4 x, the whole tail rings longer or shorter than the room says, like a reverb's decay dial), **BRIGHTNESS** (-100 to +100: darker = the highs die sooner and the lows ring on, brighter = the highs ring and the lows die sooner; the mid band is untouched) and **ENDLESS** (0 to 100 %: every decay up to 6 times longer and the 30 s cap lifts to 120 s, for a hall that never really ends). They multiply the physical reverb times, so the room, its materials, openings, anisotropy and the chamber still decide the shape. Low and High Decay stay as they were.
- Offline (`tests/hollow_cinema_test.cpp`): defaults are bit-identical; Decay x0.5 and x2 scale all three bands exactly; Brightness at the ends moves the high and low reverb times the right ways with the mid unchanged; Endless is up to 120 s and a huge hard hall at the maximum is capped; the longest settings stay finite over 20 s. `hollow_test.cpp` and `hollow_new_test.cpp` still pass. Editor not compiled (no JUCE here). Please tell me which settings still do not behave like you expect from a film or a game.

### Quarrel 1.7.0: richer flybys and impacts (2026-11-13, not built or auditioned yet)
- **Flybys**: the whistle of an arrow, bolt, spear and star is now turbulent (its pitch wanders a little, its level flutters in gusts, it has an overtone, and it lifts with the speed) instead of a steady sine; arrows and bolts get a fast shallow fletching buzz; a bullet gets a thin falling zip riding on its hiss. Spell Bolt, Axe and Fireball keep their old voices.
- **Impacts**: an arrow, bolt or spear that sticks in wood, flesh or a shield keeps vibrating (a clamped beam: modes at 1, 6.3 and 17.5 times the first, 0.35 s long); stone, wood, ground and metal throw chips and grit a moment later (3 to 9 short ticks over up to 0.45 s); flesh gets a squelch of two short low modes. The impact voice holds 32 modes (was 16).
- Offline `t_qrl.cpp` still passes (every preset in every output mode, triggers, Doppler, crack, export; 1.7 % of real time for 6 shots in 7.1, peak 0.89, unchanged for the loudest shot). The change is in how it sounds, so please audition arrows into wood and flesh, bullets, and stone chips and tell me which of them are better or worse.

### Wayfarer 1.4.0: six footwear that really differ (2026-11-13, not built or auditioned yet)
- The six footwear were too alike (the same click and knock at slightly different pitches). The base table is spread much further apart and every footwear now has its own extra layer: **Barefoot** (a soft skin slap and the toes patting down, almost no click), **Soft Boot** (a dull felt scuff and now and then a cloth rustle), **Leather Boot** (a hard heel crack, the sole creasing on the toe), **Hobnail** (more and brighter nail ticks, nails scraping off the toe, a heavy chink), **Sandal** (the flap: the sole slaps back against the foot 70 to 130 ms later), **Plate Armour** (a deep gong, a longer rattle). Surfaces, gaits, presets and the engine's other layers are unchanged, so every preset still works but the shoes sound different.
- New offline test `tests/t_footwear.cpp`: same surface, gait and seed, each footwear's octave-band shape and hit shape compared in pairs. The closest pair was 3.3 on wood and 1.6 on dirt before; now 5.8 and 3.6. `t_wayfarer.cpp` still passes (worst CPU 5 % of a core). Not auditioned: please listen and tell me which pairs still feel alike.

### Ouroboros 1.7.0: Climb replaced by Breathe and Ghost (2026-11-13, not built or seen)
- **Climb** (the Shepard rise) and **Reach** are gone. In their place: **Breathe** (0 to 100 %): the loop sways like something alive, a slow swell of pitch and time with exactly one breath per pass (up to 35 ms), so it still joins perfectly; **Ghost** (0 to 100 %): a second copy half a loop away is mixed in, so the join is never alone. Both are applied to the finished loop and are periodic in the loop length, so the join stays a join. 0 and 0 give exactly the old plain loop (bit-identical).
- The dial on the ring that was Climb is Breathe; Ghost is in the settings drawer. The presets Endless Riser, Falling Forever, Slow Ascent and Tight Spiral are replaced by Breathing Bed, Seasick Drone, Ghost Loop and Slow Tide. (Removing parameters before the first release: MINOR.)
- Offline (`tests/t_our.cpp`): for a tone, noise and a chord, every Breathe / Ghost setting keeps the length, is finite, keeps the level within about 3 dB, wraps cleanly (jump at the join under 2x the typical step), differs from the plain loop, and 0 / 0 is exact; the live engine builds and plays (0.5 % of a core for 30 s). Editor not compiled (no JUCE here).

### Vessel 1.5.0: Remove / Add master control (2026-11-13, not built or seen)
- One bipolar **Remove / Add** (-100 to +100 %, default 0, an 11th dial on the ring and a parameter): **left removes** (Tone leans toward Tame by up to 85 points, Hush +60 %, Squash +20 %), **right adds** (Tone leans toward Emphasize by up to 85, Lift Cool Bands switches on past +30, Loudness +45 %, Sizzle +25 %). 0 changes nothing: the output is bit-identical to 1.4.2 with the same settings. It works on top of the other controls. Two presets: Take Away, Give Life.
- Test `tests/t_take.cpp`: 0 is exact; on pink noise with a standing-out 1 kHz tone, -100 drains the tone by 4 dB and +100 fills it by 12 dB and is 2 dB louder overall; -50 sits between; silence stays silent. `t_vsl.cpp` still passes. Editor not compiled (no JUCE here).

### Harbinger 1.12.4, patch: CLEAR SOUND button and a clearer timeline (2026-11-13, not built or seen)
- A visible **CLEAR SOUND** button joins the action column (AUDITION, ARM INPUT, CLEAR SOUND, NEW SEED, the drag chip, STEMS); it removes the sound you recorded or loaded and is dimmed when there is none. (The gear's FORGET SOUND is still there.)
- The timeline header now says **CLICK A ROW TO PICK A LAYER** (when it fits) and its tooltip says that clicking only chooses the layer (its route on the map, its controls on the big card): nothing is played or changed. Editor only.

### Undercroft 1.5.0: no more clicks, and four weird controls (2026-11-13, not built or seen)
- **Clicks fixed** (found with `tests/t_ucr_click.cpp`, which measures spikes in the second difference of the output): changing Chamber, a Slip, and moving Dim / Wrongness used to click (the worst spike was about 160 times the steady sound for a chamber change, 115 for a slip). Causes: the hall's lines were re-timed while still sounding, the slip's pop reset the hall while its output was still audible, the slip's hall boost stepped, and Dim / Wrongness stepped the hall every few milliseconds. Now the hall ducks (about 20 ms), is changed and cleared while silent, and comes back; the boost and Dim / Wrongness are smoothed. The worst spike is now about 6 times the steady sound for a chamber change and 2 for a slip (inaudible).
- **Four new controls** (all 0 by default, so the old sound stays; sessions made before still open): **Ghost Choir** (two ghosts of your sound, a fifth up and an octave down, drifting out of tune, sung into the walls), **Backwards** (your sound returns backwards as swells before the echo), **Warp** (your sound bends and drifts in pitch on its way into the hall, and the wobble grows), **Stuck** (the tail sometimes refuses to die for a few seconds, then lets go). Six new presets: Ghost Nave, Backwards Crypt, Warped Cistern, Stuck in the Between, Choir in the Walls, Everything Is Wrong. The editor puts the four dials on the ring between the first four.
- Offline: every chamber and preset finite and bounded, each new control changes the sound and is finite at 100, everything at 100 with chambers changing stays under 1.2, repeatable. Editor not compiled (no JUCE here).

### Conjure 1.10.5, patch: audition notes wait for the change (2026-11-13, not built or seen)
- Choosing an event or preset, evolving, a Rune and the other buttons that play a note used to start the note in the same moment as the change, so a hit could play the OLD sound. The editor now starts the audition note 90 ms later (and the layer audition too), after the change has reached the engine. Editor only; the engine is unchanged.

### Portal 1.10.0: a real-time effect only (2026-11-13, not built or seen)
- Removed **ARM INPUT**, **LOAD...**, **BUILT-IN DRONE**, the sound card and the **DRAG TRANSITION TO DAW** chip. Portal now only crosses what plays on the track. Removed the parameters Source, Loop Sound and the hidden Render Binaural, and the stored sound (`hasMemory` is off). Sessions made before still open (the three parameters are ignored).
- The map's left column is free now (the realm rework in the next Portal version uses it). The footer shows the gate distance instead of the sound name.
- Offline tests (`tests/t_transition.cpp` now feeds a chord as the track; `t_cross.cpp` unchanged) pass. Editor not compiled (no JUCE here).

### Loot 1.8.0: RESET LAYERS button, 15 more presets (2026-11-13, not built or seen)
- **RESET LAYERS** (right column under Chime / Sparkle / Shine): removes every sound you recorded or loaded into the three layers and returns them to their built-in sounds; dimmed while none holds your own sound. (Right-click or shift-click on one layer still resets just that one.)
- **15 new presets** (28 in all, Init included): Tiny Blip, Gold Hoard, Cursed Coin, Crystal Shard, Dragon Gem, Skill Unlocked, Boss Defeated, Menu Back, Toggle Click, Speed Boost, Shield Up, Mana Potion, Full Heal, Lockpick Success, Vault Door, Access Denied, Wrong Answer, 8-Bit Chest, 8-Bit Error (every one rendered offline: finite, audible, peak under 1). Engine unchanged.

### Apothecary 1.0.0: new standalone mix doctor (2026-11-13, not built or seen)
- New plugin "Apothecary - Mix" (`plugins/standalones/Apothecary`, design in `docs/APOTHECARY.md`): mono / stereo / 5.1 / 7.1 bus insert with a DOCTOR (analysis, verdict, one-press fixes, optional slow Auto), a surround bus chain (per-group tone, linked glue, width, dialogue lift, LFE management), a SPEC MASTER (rider + true-peak limiter for 8 specs and Custom) and four same-loudness macros (Weight, Air, Depth, Punch). 20 presets. Transparent at defaults (bit-exact, 193 samples latency at 48 kHz).
- Engine, analysis, verdict and parameters tested offline (`tests/apothecary_test.cpp`, all passing).
- Editor (`ApothecaryEditor.h/.cpp`, own code on FabUI, Classic | Grimoire, 1000 x 770 at the default 1.15 scale): header (presets with arrows, help, undo / redo, BYPASS, style); DOCTOR (verdict, up to 6 problem lines with severity bars and FIX buttons, AUTO DOCTOR); BALANCE (10 bands: output bars against the dashed target curve, input as a line, flagged bands marked); METERS (loudness, true peak, LRA, crest, correlation, width, fold-downs, LFE vs mains, dialogue, channel levels, RESET); four big MACROS with the loudness they keep and the punch gain; SPEC MASTER (spec menu, Custom fields, rider, hold, the report: rider gain, limiter GR, out loudness, integrated / LRA / TP, ON TARGET or "needs N dB more headroom"); GLUE; one strip per speaker group the layout has (trim, low / high shelf, glue depth, level, GR; EDIT opens all 13 group controls with the EQ curve); bus / LFE / space row with a MORE popup (Rumble Filter, Tilt, Surround Balance, Dialogue Depth, surround polarity). Every parameter is on screen or in a popup, each with its help as a tooltip. Seen in headless renders (stereo, 5.1 and 7.1 with a test signal); not built as a VST3 yet.
- Wired in: `plugin.cmake` (code Apth, VST3 Mastering / Dynamics / Analyzer), CMakeLists, names and descriptions, the standalones and Build All workflows (still workflow_dispatch only), DAW_SETUP and the REAPER tags file.

### Loudmark 1.4.0: average and max readings, quicker Ride (2026-11-13, not built or seen)
- The MOMENT. and SHORT columns now show the **average and the max** of what the meter read since the last RESET METERS (average is a power mean in LUFS; silence under -70 LUFS is left out). Editor only; the engine is unchanged apart from Ride.
- **Ride is quicker**: down over 0.8 s (was 1.5), up over 2.2 s (was 4), averaged over 1.6 s (was 3). Match and Meter unchanged. `tests/loudmark_test.cpp` has two older failures that were there before (a loud-master Match case that the limiter cannot reach, and the pass flag it feeds); no new ones.

### Sporedom: retired (2026-11-13)
- Moved to `retired/Sporedom` (review note: very boring, does almost nothing). Out of `CMakeLists.txt`, both workflows, names, descriptions, the REAPER tags file and the DAW setup table. Offline test commands in its files now start `retired/`.

### Beastiary 1.10.0: Answer Each Other, Charge / Flee and Fly-by (2026-11-13, not built or auditioned yet)
- Three new behaviours, all **off by default** (existing sessions and presets sound exactly the same: the 30 presets render bit-identical to 1.9.3 in the offline test). They live in the gear pop-up under PACK BEHAVIOUR.
- **Answer Each Other** (0 to 100 %): after you stop, the creatures answer your last note one after another, each starting a little after the one before; the answers thin out and fade along the chain. Uses the Howl Back machinery from 1.3 (removed in 1.4), now with a faster end-of-call detector.
- **Charge / Flee** (-100 to 100 %): a loud sound pulls the pack in and speeds it up (right) or sends it away (left); 0 is off and Follow Input still works as before. **Charge Cue** (automatable switch, and a CHARGE NOW button) fires a one-shot rush, toward you or away if Charge / Flee is below 0 (a plain Charge Cue with 0 rushes in).
- **Fly-by**: an automatable **Fly-by** switch (and a FLY-BY NOW button) sends the whole pack running past you, staggered, with a stronger doppler. **Fly-by Time** (0.5 to 8 s) and **Fly-by Path** (L to R, R to L, Over you). The switch fires when it turns on, never at load.
- New params appended at the end (Answer, Charge, FlyTime, FlyPath, Rush, Fly). Offline tests: `plugins/batch1/Beastiary/tests/t_bst_extras.cpp` (every mode finite and bounded, each feature audible only when on, repeatable, stereo/binaural/5.1/7.1) and the existing `t_bst.cpp`; 32 creatures with everything on is about 12 % of real time. Editor syntax not checked (no JUCE here).

### Hand plugins, Hollow, Loudmark, Pan71, Behemoth, patch: layout fixes found by the first real renders (2026-11-13)
- First headless renders of the editors (tools/uishot) fixed: the licence button on the Hand layouts moved from the footer to the header ('UNLICENSED', left of Undo); Siegecraft's map labels and note no longer overlap; Hollow, Loudmark and Pan71 text that collided at the larger text size; **Behemoth's picture could hang the plugin** (a signed integer overflow in its pixel hash that GCC at -O3 turned into an endless loop; now unsigned).

### Every plugin, patch: browser names 'Name - Category' (2026-11-13)
- Each plugin now shows as `Name - Category` in a host's plugin browser (for example `Lich - Pitch`, `Conflux - Multi`, `Downmix Check - Meter`). The names live in one file, `Common/names.cmake` (JUCE `PLUGIN_NAME`). The file name (`Lich.vst3`), the VST3 class id and the saved state do not change, so presets and automation load as before. A host that matches plugins by their name (REAPER: projects and FX chains that already use one) may show it as missing until you re-point it or rescan.

### Every plugin, patch: text 10% bigger, windows open 15% larger (2026-11-12, not built or seen)
- `Common/Source/SkText.h` has two numbers: `kTextScale = 1.10` (all text, kit and standalones; cantrip pixel-scene text is left alone) and `kDefaultUiScale = 1.15` (every window opens that much larger than its design size; projects that saved a size keep it). Fixed-width text in the standalones now squeezes to fit (`fab::fitText`, `drawFittedText`) instead of clipping. Layout is otherwise unchanged. The kit plugins' tightest rows (9 to 10 px labels) may clip at the larger size: send screenshots and I will fix them in one batch.

### Conflux 1.11.0: wide Hand and reactive card pictures (2026-11-12, not built or seen)
- The grand Hand (900 x 624): the Ritual tab has a Codex list of all 19 Invocations (grouped by discipline), the ring (8 places + 3 lane places, drawn smaller), 8 Sigil rows with live traces and Binding chips on the plate; three cards (Ritual, Sigil, Macros) with pictures that follow their settings, and a big card for the selected Invocation (controls, Omens, Bindings, Sigils reaching in). Sigils, Perform, Grimoire and Master tabs stay, in a framed plate. Window is now 900 x 624. Every control kept; no new controls (no on/off per place). Editor only; sound unchanged.

### Farcall, Conjure patch: retired plugins moved to `retired/` (2026-11-12)
- Haunt, Hearth, Incant, Weathercaller, Inferno, Polymorph, ItsComing, Alembic and Distance moved to `retired/` (never built; see its README). Farcall's and Conjure's include paths now point there. No behaviour change.

### Conjure 1.10.0: wide Hand and reactive card pictures (2026-11-12, not built or seen)
- The grand Hand (900 x 624): events, seal, keyboard and a board of 13 module chips with the transport row on the plate; three macro cards (Character, Space, Output) with pictures that follow their settings; a big Craft card that shows the picked module (layers, vary, evolve, chain, rack, lanes, mods, switch, render) with sub-pages. Every control kept (Stop and Panic one click away). Gear popup: headphones, LFE, lock randomness, reseed, plus room size/decay/damping, limiter ceiling, root and kit low key (parameters that had no control before). Editor only; sound unchanged.

### Harbinger 1.12.0: wide Hand and reactive card pictures (2026-11-12, not built or seen)
- The grand Hand (900 x 624): speaker map and timeline on the plate with a strip of 14 layer chips (name, colour, mute, solo, level bar; click to select), three macro cards (Rise, Hit, Seal) with pictures that follow their settings, and a big Layer card that swaps with the selection (route on the left, the new synth-style sound controls on the right, MORE for the rest). New: STEMS button renders Build, Hit, Tail, Synths and Own sound as separate files you drag out together. The timeline's in-row faders and M/S are gone (they live on the chips and the big card); Start with host, headphones, LFE, lock, trim tail, load/forget sound and Reset all routes are in the gear popup. Fix: the 1.10 mixer Level ids clashed with the Synth design Level ids (synA_level..synD_level used twice); the mixer ones are now synA_mixlevel..synD_mixlevel (they were never auditioned; saved Synth levels keep working). Sound unchanged at defaults.

### Lich 1.12.0: wide Hand and reactive card pictures (2026-11-12, not built or seen)
- The grand Hand (900 x 624): creature list, skull and a twelve-module signal chain (click to select, power dot to switch on/off) on the plate; three macro cards (Voice, Rot, Output) with pictures that follow their settings and a big Spell card that shows the selected module's controls; headphones, LFE, lock and reseed in the gear popup. Every control kept. Skull drag is a little more sensitive. Editor only; sound unchanged.

### Legion 2.8.0: wide Hand and reactive card pictures (2026-11-12, not built or seen)
- The wide Hand: field on the plate with Formation, Mood and Environment lists and Scene pills, six cards (Host, March, Ranks, Foe, Din, Seal) whose pictures follow their settings; campaign, walk, charge, air, banners (new bearing sliders) and listening in a gear popup, sound bank in a Sounds popup. Every control kept. Editor only; sound unchanged.

### Portal 1.9.0: wide Hand and reactive card pictures (2026-11-12, not built or seen)
- The wide Hand: arena, transition curve and Mode/Realm lists on the plate, six cards (Sound, Gate, Orbit, Passage, Crossing, Seal) whose pictures follow their settings; two gear popups (listening and exit options; transition options: unit, source, loop sound, start with host). Every control kept. Editor only; sound unchanged.

### Inferno 1.6.0: wide Hand and reactive card pictures (2026-11-12, not built or seen)
- The wide Hand (still out of the build): pit, spell and mod views reflowed onto the plate with Mode and Tempo lists, six cards (Fall, three circle cards with on/off chips, Web, Return) whose pictures follow their settings; the eight routing amounts behind a Routings button, Lock and Reseed in the gear popup. Every control kept. Editor only; sound unchanged.

### Liturgy 1.5.0: wide Hand and reactive card pictures (2026-11-12, not built or seen)
- The wide Hand: gearwork reflowed onto the plate with Scale, Glitch Sync, Carrier and Room lists and an Awakening slider, six cards (Note, Chant, Cant, Metal, Glitch, Vault) whose pictures follow their settings; Delta Solo and output options in the gear popup. Every control kept. Editor only; sound unchanged.

### Siegecraft 1.14.0: wide Hand and reactive card pictures (2026-11-12, not built or seen)
- The wide Hand: battle map reflowed onto the plate with Battle Flow and Route lists, six cards (Lines, Fury, Host, March, Field, Spoils) whose pictures follow their settings; places, route length, drums on tempo and output options in the gear popup, sound banks in a Your Sounds popup. Every control kept except that Journey no longer dims while Walk Time is above 0, and the first run no longer opens on the sounds tab. Editor only; sound unchanged.

### Gauntlet 1.10.0: wide Hand and reactive card pictures (2026-11-12, not built or seen)
- The wide Hand: the highway stage reflowed onto the plate, six cards (Wisp, Well, Brazier, Bones, Eye, Seal) whose pictures follow their settings; echo timing, Well type, Fire tone, output options in the gear popup, sensitivities and bands behind a Sensitivity button on the Eye card. Every control kept. Editor only; sound unchanged.

### Loot 1.7.0: wide Hand and reactive card pictures (2026-11-12, not built or seen)
- The wide Hand: Kind and Trigger lists, sound card, loot card and note ladder on the plate, three layer-arm buttons (Chime, Sparkle, Shine; right-click resets), four cards (Find, Body, Glint, Seal) whose pictures follow their settings; Width, Headphones, LFE, Lock and Reseed in the gear popup. Every control kept. Editor only; sound unchanged.

### Leviathan 1.9.0: wide Hand and reactive card pictures (2026-11-12, not built or seen)
- The wide Hand: sea plate with Space and Creature lists, five cards (Dive, Water, Song, Beast, Seal) whose pictures follow every setting on them; Headphones, LFE, Lock and Reseed in the gear popup. Every control kept. Editor only; sound unchanged.

### Beastiary 1.9.0, Castbound 1.9.0: card pictures follow the settings (2026-11-12, not built)
- Every picture on the wide Hand cards now reacts to all the parameters on its card (Beastiary: eyes, teeth, orbit, arches, howl; Castbound: charge spiral, rays, flight arc, impact star, aura ripples, seal). Kit repaints the card row when any parameter moves. A control-by-control check against the previous editors found nothing lost. Editor only; sound unchanged.

### Beastiary 1.8.1, Castbound 1.8.1: footer row lifted off the frame (2026-11-12, not built)
- On the wide Hand the footer row (labels, STEREO badge, values) sat 4 px too low and touched the window frame; it now sits 4 px higher. Kit change, wide Hand only.

### Beastiary 1.8.0: the wide Hand (2026-11-12, not built or auditioned yet)
Beastiary is on the kit's wide Hand (`EditorSpec::frame = 3`, the layout of the "Hand in Two Sizes" mockup): a wide plate (860 x 212) with Formation as a list on the left, the pack drawn as a top view in the middle (creatures are dark bodies with a pair of glowing eyes that light as they answer; drag up and down for distance, sideways for prowl, double-click to reset) and Harmony as a list on the right; under it a row of five cards with a small picture each (The Pack, The Hunger, The Hunt, The Den, The Howl). A gear button on the plate opens a popup with Headphones, LFE Send, Lock Randomness and REROLL CREATURES. One page, no tabs. Dials are about 42 px (the cards are tight). No parameters or sound changed. Kit: the wide Hand's card spacing is a little tighter (rows 33 px apart, dial block smaller, picture starts 4 px higher). Look at: Cards I and V against the name foot, the notes of II and IV, the plate glow (the plate is filled by the map, so Beastiary paints its own warm pool), the gear in the gilt corner.

### Castbound 1.8.0: the wide Hand (2026-11-12, not built or auditioned yet)
Castbound is the first plugin on the kit's new wide Hand (`EditorSpec::frame = 3`, the layout of the "Hand in Two Sizes" mockup): a wide plate across the top (860 x 212) and a row of six cards under it. **Plate:** Element as a list on the left, the sound card (waveform, click to load, X to forget) with LOAD and BUILT-IN SPARK under it; the casting field in the middle with the stage timeline under it; Direction and Trigger lists, the DRAG SPELL TO DAW chip, CAST and ARM INPUT on the right. **Cards:** The Charge, The Cast, The Flight, The Impact, The Aura, The Seal, each with a small picture in the element's colour, a dial, rows and (where there is room) a note. A gear button on the plate opens a popup with Target Distance, Target Angle, Headphones, LFE Send, Lock Randomness and RESEED; Distance and Angle are still dragged on the field. One page, no tabs. Element colours and the red/cyan fringes are kept. No parameters or sound changed. Look at: the three note cards (Charge, Impact, Aura) against the card foot, the packed left column, the gear icon against the gilt corner.

### Conjure 1.9.0: the shared window, STOP and PANIC (2026-11-12, not built or auditioned yet)
- **On the Hand frame** (the kit's editor, book II, 900 x 624 at scale 1.0, like the other plugins): the kit's text sizes, ring knobs, hairline sliders and choice grids replace Conjure's own widgets. The ten tabs are five: SUMMON (event list, era, mode, the seal and six macro knobs, master row, spell box, rune code, last hit), SOUND (LAYERS, VARY, EVOLVE as views), CHAIN (CHAIN, RACK), CONTROL (LANES, MODS, SWITCHES) and RENDER. Every control is bound to the same parameter as before; no parameter ids or saved state changed. Hover help is now tooltips; status messages are a short toast at the foot of the page.
- **A permanent transport row** at the foot of every tab: PLAY (audition; in Loop mode a second press ends the loop), STOP (fades every voice out in about 6 ms: loops, gate sounds, one-shots, waiting chain steps, held keys; the shared reverb tail rings out), LOOP (the Loop parameter, shows LOOPING while one is held), PANIC (cuts every voice and resets the reverb), and the keyboard. New engine commands 24 (stop) and 25 (panic); 23 (all notes off) stays. When the host stops, held Loop sounds are released.
- **Kit (opt-in, nothing else changes):** `EditorSpec::widePage` (the tab strip spans the window; no map or knob altar; `setHost()` gives an 860 x 432 area under the tabs; `setStrip()` a permanent 700 x 40 footer row; `onTab()`), and `Page::addCard (name, x, y, w, h)`.
- Offline test `tests/t_stop.cpp` (STOP, PANIC and host stop on all five loop presets, plus a one-shot STOP) passes. Not looked at on screen: the densest views (SOUND > LAYERS, CONTROL > MODS), the toast position, the Master card sits at the bottom edge of the SUMMON page.

### Portal 1.8.0: the crossing as a transition (2026-11-12, not built or auditioned yet)
- **Mode "Transition"** (appended as the fifth Mode; the old four are unchanged): CROSS (the old teleport button, same command) plays a one-shot crossing over **Transition Length** (0.5 to 30 s, or 1 to 16 **Bars** of the host tempo) along a **Curve** (Linear, Ease In, Ease Out, S-Curve, Slam) in a **Direction** (To the other world, Back to our world, There and back; **Time Inside** is the hold for There and back, capped at 80 % of the length). The spiral, realm colour, air, doppler, room, Crossing Sound and Wormhole all follow Crossing. After it ends Crossing rests at the end value.
- **Your sound:** a new **Source** (Input or Your sound) and **Loop Sound**. Your sound is a memory slot (drop a file on the map, click the card, or ARM; a finished ARM recording starts the crossing), saved with the session; the built-in fallback is a 2 s seamless drone. **Start with Host** runs the crossing when the host starts playing.
- **Drag-out:** a "DRAG TRANSITION TO DAW" chip renders your sound (or the drone) through Portal with the transition parameters (stereo; binaural when Headphones is on; 5.1 and 7.1 files are not possible with the kit's WAV writer; 60 s cap including the tail).
- **Window:** five tabs (CROSSING, PORTAL, WORLD, SOUND, OUTPUT); the map's top row is the sound card, the drag chip and one CROSS button, with a curve plot and the length along the bottom. 8 new presets: Gate Slam, Burning Riser, Drowned Cut, Mirror Flip, Void Fade Out, There and Back, Return to the Light, Eight Bar Ascent.
- New parameters, all appended: `tlen`, `tunit`, `tbars`, `tcurve`, `tdir`, `starthost`, `source`, `soundloop`, `renderbin` (hidden, render only). Sessions and presets load as before. Kit: `OneShot::touch()` in `SkRender.h` (three lines, nothing else changes). Offline tests `tests/t_transition.cpp` (75 runs: 5 realms, 5 curves, 3 directions; no NaN, end values, lengths, seeds, presets) and the old `t_cross.cpp` pass.

### Harbinger 1.11.0: synth-style generators, build shapes per Character, Hit kinds, loudness target (2026-11-12, engine only, no screens yet, not built or auditioned)
- **Engine:** every lane has its own synth-style parameters (defaults are bit-identical to 1.10), each Character has its own build shape (Cinematic unchanged; the other five now build differently, so their renders change), a Hit kind (Slam is the default), and a loudness target with final limiter and tail trim (`HarbingerLoud.h`).
- **Tests:** `t_golden` (every Character bit-identical with the new shapes off; Cinematic identical with them on), `t_shapes`, `t_design`, `t_loud`, `t_mix`; `t_harbinger` runs with the 1.0.0 shapes. The pages for these controls come next.

### Harbinger 1.10.0: mute, solo and level per layer; four calmer pages (2026-11-12, not built or auditioned yet)
- **Mute, Solo and Level for all 14 layers** (10 lanes and Synths A to D): 42 new parameters appended after `synD_time` (`noise_mute`, `noise_solo`, `noise_level` ... `synD_level`; Level -24 to +6 dB). If anything is soloed only the soloed layers sound (solo beats mute); a solo on a Synth whose source is Off is ignored; the gap wash and Own sound are silent under any solo. Muting skips no random draws, so the other layers are bit-identical with and without a mute (tested over all 14 layers in stereo and 7.1). The render, the audition and the dragged file all honour them. Existing parameter ids and order are unchanged, so sessions load.
- **Kit (opt-in, nothing else changes):** `kKeepFirst` / `kKeepLast` in a plugin's Traits name a run of parameters that presets leave alone. Harbinger uses it so loading a preset keeps your Mute and Solo; Level goes back to 0 dB.
- **Pages**: RISE (Character, Length and Gap, Surround), LAYERS (the timeline with M, S and a level slider on every row, a CLEAR button, and the chosen layer's Level), ROUTE (the route or Synth design for the chosen layer), SOUND (own sound, file and output, listening). HIT and TAIL are gone (their one control each now lives elsewhere); nothing was removed. One action row (AUDITION, ARM INPUT, NEW SEED, the drag chip) sits along the top of the map on every page; the map has only a one-line caption; five knobs (Length, Intensity, Brightness, Weight, Tail). RESET ALL leaves mute, solo and level alone.
- New offline test `tests/t_mix.cpp` (about 30 s): mute equals the render without that layer, solo isolates, level -6 dB is x0.501, seeds repeat, no NaN.

### Masonry 1.6.0: the surfaces matter; the room plan is interactive (2026-11-12, not built or auditioned yet)
- **Surfaces**: checked offline (12 x 9 x 4 m room, order 3). The wiring was right, but the material table was too narrow: Stone, Glass, Metal, Plaster, Flagstone and the like were within about 1 dB of each other, and a single wall is only one tap in about 60. New table (reflectance and cutoff): Wood 0.66 at 3.2 kHz, Tapestry 0.22 at 700 Hz, Carpet 0.16 at 600 Hz, Earth 0.42 at 1.4 kHz, Metal 1.0, Glass 0.90, Stone 0.92 at 8 kHz; Wood and Glass also lose bass (high-pass at 140 and 260 Hz) and each material has a scatter value that sets how much it smears its reflection. All walls Carpet is now about -29 dB against Stone (-8.5 dB for Wood, +3 dB for Metal); one wall changed moves its own reflection by 13 to 15 dB but the whole output by only 0.4 to 1.1 dB, which is physical. Parameter ids and ranges are unchanged. Presets with Wood, Tapestry, Carpet or Earth are darker and quieter than before.
- **Room plan**: hovering a wall lights it, its Surfaces tile and its stems in the plot (and the other way round); clicking a wall selects it and opens its material menu (right-click opens it at once); dragging a wall resizes the room (W/E walls change width, N/S walls depth) with a live W x D x H readout; Floor and Ceiling chips under the plan open their menus and drag up and down to change the height; the legend outlines the selected wall. Undo covers a drag as one step.
- Masonry's own offline test still passes; CPU unchanged (about 4% of a core).

### Conflux 1.10.3: the title fits (2026-11-12, not built or auditioned yet)
"CONFLUX" was cut off after "CONFLU" (its box ran into the tabs, which start at x = 190). The title is a little smaller with less letter-spacing so it fits between the mark and the tabs.

### Loot 1.6.0: the window follows the Kind; record your own layers (2026-11-12, not built or auditioned yet)
- **Colour**: the single yellow is gone; each Kind has its own four colours (Coin gold and cream, Gem cyan and violet, Level Up emerald and lime, Menu silver-blue, Power-Up magenta and orange, Heal rose and mint, Unlock amber and teal, Error red and orange) and the window re-tints when you change it. The loot card keeps the Rarity colour. A light red and cyan fringe (about 1 px, low alpha) sits behind the card outline, the kind icon, the note curve and its diamonds.
- **Layout**: ARM INPUT is gone from the map; one row along the top holds the sound card, the DRAG LOOT TO DAW chip and a single PLAY button, and the note staircase starts clear below it. While armed or recording, the sound card says so (and which layer).
- **Your own layers**: the three file-loading buttons are replaced by "ARM: CHIME", "ARM: SPARKLE" and "ARM: SHINE": arm one and the next sound on the input is recorded into exactly that layer (new commands `cmdArmChime`, `cmdArmSparkle`, `cmdArmShine`); arming it again cancels; right-click (or shift/ctrl-click) returns it to the built-in sound. Each shows ARMED, RECORDING or RECORDED. Lock Randomness still blocks recording. Layers no longer load files from the buttons. Sessions and presets are unchanged.

### Harbinger 1.9.3: overlapping and cut-off text (2026-11-12, not built or auditioned yet)
- The timeline header labels ("BUILD 8.0 S", "HIT", "TAIL 4.0 S") no longer overlap: each takes the longest wording that fits its own span and is clipped to it.
- The dimmed Bars row's note is shorter ("in Seconds") so it no longer runs into the slider.
- The map's readout box (layer, route, start, end, width) is no longer cut by the bottom of the map: it is placed inside the map and the layer list rows are 1 px closer. On the large map the box is narrower and taller, so its Auto note is not truncated.
- The layer list's mode tags ("Auto", "front") are right-aligned with a margin inside the selected row, and names are clipped before the tag.
- Nothing else changed: no parameters, routes or sound.

### Every plugin opens at the same size (2026-11-12)
Conflux, Siegecraft, Legion, Harbinger and Conjure opened at twice their design size (`kDefaultUiScale = 2.0`); that default is gone, so every plugin opens at its design size (900 x 624 for the kit's big plugins). Projects that saved a size keep it, and you can still resize any window. Conflux (880 x 620) and Conjure (1040 x 700) have their own design sizes.
- Conflux 1.10.2, Siegecraft 1.13.2, Legion 2.7.2, Conjure 1.8.1 Harbinger 1.9.2.

### Descent removed (2026-11-12)
Descent is dropped: its folder, its CMake line, its workflow input and job, its description, its REAPER and DAW_SETUP lines and its section in `BATCH3_PLUGINS.md` are gone (the source is in the git history). Book III is now Legion and Inferno (Inferno is out of the build). Build All now lists 45 plugins.

### Castbound 1.7.0: the window follows the Element; the map is clear (2026-11-12, not built or auditioned yet)
- **Colour**: the single blue is gone. Each Element has its own four colours (Arcane violet and cyan, Fire ember and gold, Frost ice and lilac, Shadow indigo and magenta, Storm yellow-white and violet, Holy pale gold and rose) and the whole window re-tints when you change it (checked every 10 Hz). On the map, a thin red and cyan ghost (about 1 px either side, low alpha) sits behind the spell trail, target, projectile, impact rings and the stage timeline: a light chromatic aberration. Not applied to the big knob arcs or the title (kit code). Two Castbound windows open at once share the colours and take turns re-tinting; the popup menus keep the tint from when the window opened.
- **Layout**: ARM INPUT is gone from the map (the SPELL page's "ARM: RECORD FROM THE TRACK" is the one arm button and now shows the armed and recording state). One row along the top of the map holds the sound's waveform card (click to load, X to forget, drop a sound), the DRAG SPELL TO DAW chip and a single CAST button; nothing sits over the field. No parameters or sound changed.

### Beastiary 1.7.0, Gauntlet 1.9.0: twice the presets (2026-11-12, not built or auditioned yet)
- **Beastiary 1.7.0**: 15 new presets (30 in all): Rat Swarm, Titan of the Deep, Behemoth Herd, Choir of Beasts, Fifths of the Fen, Dissonant Horde, Rooftop Watchers, Pack at the Gate, Whispering Dens, Night Hunt, Howling Cliffs, Gnashing Legion, Kennel of Imps, Wolf Under the Moon, Ghost Pack Overhead. Every formation and harmony is now used. The offline test renders all 30 with no NaN and repeating seeds.
- **Gauntlet 1.9.0**: 21 new presets (38 in all): one lane at a time, subtle and dense hit detection, band splits for bass, vocal, drum bus and full mix, and some extreme and themed ones. None sets Lookahead or Prediction, so loading a preset never changes the reported latency (the rule the existing presets follow). Not run offline: Gauntlet has no engine test.

### Lich 1.11.2: the OUT page fits (2026-11-12, not built or auditioned yet)
Kit (Hand frame only): a page whose cards are taller than the page now squeezes its card headers, gaps and row spacing in up to three steps until it fits (rows keep their height). Pages that already fit are unchanged. Lich's OUT page (INPUT, CLEAN INPUT, OUTPUT, LISTENING) was cut off at the bottom. Other Hand pages that overflowed are fixed the same way.

### Standalones: build fix (2026-11-12)
`FabUI.h` (shared by Upmix71, Masonry, Pan71, Loudmark, DownmixCheck and Hollow) and `WarbandUI.h` included `"SkSigilUI.h"` with no folder, which only compiled where the kit folder happened to be on the include path (Hollow). Now `"SummonerKit/SkSigilUI.h"`, like every other kit include in the standalones. Fixes the Windows build error "Cannot open include file: 'SkSigilUI.h'" in Masonry and DownmixCheck. No behaviour change.
- Upmix71 1.4.1, Masonry 1.5.1, Pan71 1.2.1, Loudmark 1.3.1, DownmixCheck 1.2.1, Hollow 1.3.1, Warband 1.6.1.

### Kit plugins: no Classic style; the Rites and Conjure get the family marks (2026-11-12, not built or auditioned yet)
- **No Classic in the kit plugins.** Every plugin built on the Summoner Kit (everything except the standalones) now opens in Grimoire only: `GRIMOIRE_NO_CLASSIC` is defined for the `SummonerKit` target, so the style is always Grimoire, nothing is read from or saved to the shared settings file, and the "Classic | Grimoire" switch is not shown. The standalones (Warband, Matterize, Upmix71, QuickSolo71, DownmixCheck, Loudmark, Masonry, Pan71, Hollow) link `AudioSummonerCommon` only and keep Classic. The Classic code is still in the source but unreachable in the kit plugins; a later cleanup can delete it.
- **Rites** (`SkRite.h`: Corruption, Congregation, ONO, Grindstone, Tongues, Ouroboros, Farcall, Penrose, Changeling, Distance, Plate, Quarrel, Undercroft, Vessel): the ritual circle is unchanged. Around it: gilt corners with the family's dot, a faint wax fill in the mark, and the settings drawer's rows now sit in a card (chamfered corners, diamond, numeral, name, hairline; a long page tightens its row spacing to fit).
- **Conjure**: the family's corner dot on its gilt frame; nothing else changed.
- Versions: plugins already bumped today get a patch bump; the Rites, Vessel and Conjure a minor bump.
- Conflux 1.10.1, Vessel 1.4.0, Beastiary 1.6.1, Haunt 1.4.1, Hearth 1.5.1, Incant 1.3.1, Siegecraft 1.13.1, Weathercaller 1.4.1, Castbound 1.6.1, Gauntlet 1.8.1, Leviathan 1.8.1, Lich 1.11.1, Loot 1.5.1, Portal 1.7.1, Descent 1.5.1, Inferno 1.5.1, Legion 2.7.1, Harbinger 1.9.1, Liturgy 1.4.1, Behemoth 1.8.1, Bonecrawl 1.9.1, Bramble 1.3.1, Gnomicide 1.6.1, GoblinGate 1.5.1, ItsComing 1.4.1, Mimic 1.8.1, Polymorph 1.10.1, Sieve 1.6.1, SirLongbody 1.5.1, Sporedom 1.4.1, Alembic 1.3.1, Changeling 1.5.0, Congregation 1.7.0, Corruption 1.6.0, Farcall 1.7.0, Grindstone 1.5.0, Ono 1.5.0, Ouroboros 1.6.0, Penrose 1.4.0, Tongues 1.5.0, Wayfarer 1.3.1, Distance 1.3.0, Plate 1.5.0, Quarrel 1.6.0, Undercroft 1.4.0, Conjure 1.8.0.

### Conflux 1.10.0: the family marks, lightly (2026-11-12, not built or auditioned yet)
Conflux keeps its own window (the ritual ring, the teal and violet ground, the gold line): it is a different kind of window from the kit's, so it does not take the Hand frame. Two small changes: each discipline in the Codex tray is now a card (chamfered corners, a hairline in the discipline's colour), and the gold brackets round the content area carry the family's corner dot. No parameters or sound changed.

### Lich 1.11.0, Harbinger 1.9.0: the layers as a hand (2026-11-12, not built or auditioned yet)
- **Lich 1.11.0**: a new CHAIN tab (the seventh): the signal chain at a glance, with the input, the creature, the twelve modules (Growl, Sub, Doubles, Harmony, Spirit, Chorus, Tremble, Hex, Grave Echo, Second Voice, Pre-whisper, Possession) each with a dot, an amount bar and its value or "off", then Mix and Output. Click a row to jump to the page that holds it. No parameters changed.
- **Harbinger 1.9.0**: on the LAYERS page, the layer list's chips are small cards of Book IV (leaf corners, the layer's colour along the top, the chosen one raised) in the Hand frame; the Classic and Codex looks are unchanged. The inspector under it is unchanged.
- Not done: the big "selected layer" card and the wide macro row of the mockups, which need the maps and pages re-laid out.

### Cantrips: the family marks and a drawer of cards (2026-11-12, not built or auditioned yet)
Kit (`SkCantrip.h`): the pixel scene, the controls under it and the window size are unchanged. Around them: a pixel-square dot in each gilt corner, a faint gold wax fill in the seal. The settings drawer (the gear) now groups its rows in cards with chamfered pixel corners, a small gold diamond, a roman numeral and the name in the pixel font. A page's rows share one card named after the page ("SETTINGS" when there are no pages); a cantrip can split them with the new opt-in `settingGroup (name)`, which none uses yet. Rites (`SkRite.h`) keep their ritual circle and are untouched.
- Behemoth 1.8.0, Bonecrawl 1.9.0, Bramble 1.3.0, Gnomicide 1.6.0, GoblinGate 1.5.0, ItsComing 1.4.0, Mimic 1.8.0, Polymorph 1.10.0, Sieve 1.6.0, SirLongbody 1.5.0, Sporedom 1.4.0, Alembic 1.3.0, Wayfarer 1.3.0.

### The Hand: Book I, II, III and IV windows (2026-11-12, not built or auditioned yet)
Kit: a new editor frame, `EditorSpec::frame = 2` ("the Hand"), opt-in; frames 0 and 1 are untouched (Descent, Inferno and every other plugin look the same). It is the Codex layout (pages left, map right, ring knobs under the map) with every heading drawn as a numbered card (pip, roman numeral, name, hairline) instead of a dotted rule, and rows kept inside their card. A plugin's own panels (`custom()`) keep the full page width. `EditorSpec::bookNo` (1 to 4) makes each book slightly different: page tone, wax colour of the seal and ribbon, ribbon end, gilt corners, card shape and pip.
| Book | Tone | Wax | Ribbon end | Corners | Cards | Pip |
|---|---|---|---|---|---|---|
| I | oxblood soot | blood | square | plain | small radius | round |
| II | slate soot | gold | swallow-tail | with a dot | arched top | diamond |
| III | olive soot | ember | pointed | double | square, double rule | triangle |
| IV | violet soot | bone | deep notch | diamonds | leaf corners | leaf |
- **Book III, frame 2**: Descent 1.5.0, Inferno 1.5.0 (out of the build, source kept), Legion 2.7.0 (was the war table; its map is now 540 x 340 beside the pages). Descent's pages are mostly its own panels, so only its OUTPUT page shows cards. Ribbon "BOOK III".
- **Book II, frame 2**: Gauntlet 1.8.0, Castbound 1.6.0, Leviathan 1.8.0, Loot 1.5.0, Lich 1.10.0, Portal 1.7.0 (ribbon "BOOK II").
- **Book I, frame 2**: Beastiary 1.6.0, Siegecraft 1.13.0 (were the war table; the map is now 540 x 340 beside the pages, the knobs sit under it). Audition the maps.
- **Book IV, frame 2**: Liturgy 1.4.0 (was the war table), Harbinger 1.8.0 (ribbon "BOOK IV").
- Only the window changed: no parameters, presets or sound. Syntax-checked against JUCE 8.0.6; not built, not auditioned.

Newest first.

### Review pass 2 (2026-11-11, not built or auditioned yet)
- **Warband 1.6.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Upmix71 1.4.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Pan71 1.2.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Masonry 1.5.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Loudmark 1.3.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Hollow 1.3.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **DownmixCheck 1.2.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Conjure 1.7.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Undercroft 1.3.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Quarrel 1.5.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Plate 1.4.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Distance 1.2.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Wayfarer 1.2.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Tongues 1.4.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Penrose 1.3.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Ouroboros 1.5.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Ono 1.4.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Grindstone 1.4.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Farcall 1.6.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Corruption 1.5.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Congregation 1.6.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Changeling 1.4.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Alembic 1.2.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Sporedom 1.3.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **SirLongbody 1.4.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Sieve 1.5.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Polymorph 1.9.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Mimic 1.7.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **ItsComing 1.3.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **GoblinGate 1.4.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Gnomicide 1.5.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Bramble 1.2.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Bonecrawl 1.8.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Behemoth 1.7.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Liturgy 1.3.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Harbinger 1.7.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Legion 2.6.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Inferno 1.4.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Descent 1.4.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Portal 1.6.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Loot 1.4.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Lich 1.9.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Leviathan 1.7.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Gauntlet 1.7.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Castbound 1.5.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Weathercaller 1.4.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Siegecraft 1.12.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Incant 1.3.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Hearth 1.5.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Haunt 1.4.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Beastiary 1.5.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Vessel 1.3.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Conflux 1.9.0**: a small sigil beside the preset name in the preset bar and in its menu, different for every preset (Matterize's idea, now shared; Sigil from SkSigil.h, drawn by SkSigilUI.h). Syntax-checked only.
- **Harbinger 1.6.1**: the Book ring knob gets the design system's 24 outer ticks.
- **Inferno 1.3.3**: the Book ring knob gets the design system's 24 outer ticks.
- **Descent 1.3.3**: the Book ring knob gets the design system's 24 outer ticks.
- **Portal 1.5.2**: the Book ring knob gets the design system's 24 outer ticks.
- **Loot 1.3.2**: the Book ring knob gets the design system's 24 outer ticks.
- **Lich 1.8.2**: the Book ring knob gets the design system's 24 outer ticks.
- **Leviathan 1.6.2**: the Book ring knob gets the design system's 24 outer ticks.
- **Gauntlet 1.6.2**: the Book ring knob gets the design system's 24 outer ticks.
- **Castbound 1.4.2**: the Book ring knob gets the design system's 24 outer ticks.
- **Distance 1.1.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Tongues 1.3.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Undercroft 1.2.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Quarrel 1.4.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Plate 1.3.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Penrose 1.2.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Ouroboros 1.4.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Ono 1.3.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Grindstone 1.3.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Farcall 1.5.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Corruption 1.4.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Congregation 1.5.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Changeling 1.3.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Vessel 1.2.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Conflux 1.8.0**: Rite look: IM Fell English SC and Spectral replace Cinzel and the system mono; the window ground is the shared soot colour (accents and the rest of the palette stay unique); the credit line (Made by Audio Summoner...) at the foot. Syntax-checked only.
- **Harbinger 1.6.0**: layer list and inspector: the LAYERS tab lists all fourteen layers (ten lanes, four Synth layers) as chips; click one and the inspector under it shows its route (lanes) or its sound design (Synth). The SYNTH tab is gone (it lives in the inspector); the status line names Synth layers. The timelines on BUILD, HIT and TAIL are unchanged. Syntax-checked only, not viewed.
- **Harbinger 1.5.1**: the SPACE tab is now LAYERS: the layer list (the lanes) with the chosen layer's route as its inspector; ring sweep matches the design system. A full list-plus-inspector rebuild is not done (the timeline already lists and selects layers). Syntax-checked only.
- **Conjure 1.6.1**: cards use the design system's 2px radius; the Chain page gets a card; ring sweep matches the design system. Syntax-checked only.
- **Inferno 1.3.2**: ring knob sweep matches the design system (288 degrees).
- **Descent 1.3.2**: ring knob sweep matches the design system (288 degrees).
- **Portal 1.5.1**: ring knob sweep matches the design system (288 degrees).
- **Loot 1.3.1**: ring knob sweep matches the design system (288 degrees).
- **Lich 1.8.1**: ring knob sweep matches the design system (288 degrees).
- **Leviathan 1.6.1**: ring knob sweep matches the design system (288 degrees).
- **Gauntlet 1.6.1**: ring knob sweep matches the design system (288 degrees).
- **Castbound 1.4.1**: ring knob sweep matches the design system (288 degrees).
- **Conjure 1.6.0**: cards: Layers, Vary, RTPC, Mod, Switch and Render pages now sit their sections on dark rounded cards (the Book look; ember accent, ring knobs already). Layout of the controls inside is unchanged. Syntax-checked only, not viewed.
- **Harbinger 1.5.0**: ring knobs replace the gem knobs in the Book frame; the knob row is taller (map 340, knobs 124). Opt-out: none, shared kit.
- **Inferno 1.3.1**: ring knobs replace the gem knobs in the Book frame; the knob row is taller (map 340, knobs 124). Opt-out: none, shared kit.
- **Descent 1.3.1**: ring knobs replace the gem knobs in the Book frame; the knob row is taller (map 340, knobs 124). Opt-out: none, shared kit.
- **Portal 1.5.0**: ring knobs replace the gem knobs in the Book frame; the knob row is taller (map 340, knobs 124). Opt-out: none, shared kit.
- **Loot 1.3.0**: ring knobs replace the gem knobs in the Book frame; the knob row is taller (map 340, knobs 124). Opt-out: none, shared kit.
- **Lich 1.8.0**: ring knobs replace the gem knobs in the Book frame; the knob row is taller (map 340, knobs 124). Opt-out: none, shared kit.
- **Leviathan 1.6.0**: ring knobs replace the gem knobs in the Book frame; the knob row is taller (map 340, knobs 124). Opt-out: none, shared kit.
- **Gauntlet 1.6.0**: ring knobs replace the gem knobs in the Book frame; the knob row is taller (map 340, knobs 124). Opt-out: none, shared kit.
- **Castbound 1.4.0**: ring knobs replace the gem knobs in the Book frame; the knob row is taller (map 340, knobs 124). Opt-out: none, shared kit.
- **Plate 1.2.0**: **sample based, if you want it**: three banks of up to four of your own recordings (LOAD CONTACTS, LOAD RUSTLE and LOAD CREAKS in the settings, CLEAR MY SOUNDS to go back) play instead of the synthesised sound: contacts are played at a pitch and level set by Weight, Effort and the gear; rustle is played as grains of your recordings under the movement; creaks are played whole. New parameter Your Sounds (default 100%) blends between your sounds and the built-in ones (0 is exactly as before; a bank with nothing loaded always uses the built-in sound). Your sounds are saved with the session and used in the exported variations. New test `tests/t_samples.cpp` (each bank is heard, Your Sounds 0 is the old sound, finite and bounded); the old test passes. Syntax-checked against JUCE. No recordings ship with it.
- **Masonry 1.4.0**: Open air walls (west, east, north, south) are no longer silent: they send back a faint, dull echo from a far wall, trees or buildings 24 m further out (reflectance 55%, rounded off above 3 kHz), so a courtyard or a cave mouth has an echo. The listener and source stay inside the room. New test (open air walls echo late and faintly; closed rooms unchanged); the old tests pass.
- **Conflux 1.7.1**: the Grimoire (preset browser) has no search box either; categories and favourites remain.
- **Haunt 1.3.1**: retired from the build (folded into Farcall 1.4.0, simplified). The source stays; Farcall includes its engine.
- **Farcall 1.4.0**: **Haunt is folded in** (simplified): new parameters Haunt (Off, Crypt, Cathedral, Cave, Flooded Tunnel, Catacombs, Abyss), Echoes, Whispers, Presence and Weather. Haunt's engine hears what you hear and only its wet sound is added; Off leaves Farcall as it was (the weather bed is Weathercaller's engine through Haunt). Five new presets. New test `tests/t_fcl_haunt.cpp` (every place adds a tail that Off lacks, bounded, finite); the motion test still passes. Syntax-checked against JUCE.
- **Portal 1.4.0**: the crossing makes its own sound and a wormhole (new parameters Pull Time, Crossing Sound, Wormhole, Exit Direction, Exit Distance). Press CROSS THE GATE (any mode, or Teleport on Hits): a **rise** (a swelling band of noise and a climbing tone, coloured by the realm) as the sound is pulled in, a **hit** (a falling boom and a crack, with the realm's tail) as it crosses, and an **arrival** (a whoosh falling through the spectrum and a thump) as it comes out. The **wormhole**: while it crosses the sound is pitched down, smeared and sent round a short tunnel, and it comes out at the Exit direction and distance, then drifts home over two seconds. Seven new presets. New test `tests/t_cross.cpp` (every realm: each part sounds, nothing is added when Crossing Sound is 0 and there is no input, bounded with input; the exit lands where set; hits trigger crossings). Syntax-checked against JUCE; not listened to.
- **Harbinger 1.4.1**: clicking a layer in a timeline on any page now takes you to that layer's settings (its route on the SPACE page). Syntax-checked against JUCE 8.0.6.
- **Loot 1.2.0**: the first two pages are reorganised so nothing is crowded or empty: LOOT now holds Kind, Tuning, Trigger with PLAY, and Another Take (Seed and RESEED); LAYERS holds Sub, Retro, your sound and your own layers; both have a short note saying what the big knobs do. This is a layout guess made without seeing the window: send a screenshot if it is still wrong.
- **Farcall 1.3.1**: fixed a compile error found by a syntax check of all 28 editors changed in this review pass against JUCE 8.0.6 (the Motion settings used a drawer call the Rite editor does not have). That was the only error; nothing was linked or run.
- **Behemoth 1.6.0**: engine change aimed at the rumble: a **purity** measure (how steadily the tracked phase turns) now holds the added notes back while the pitch is unsteady (a chord, a full mix, noise), so only a clear single note gets a sub; a pure tone is unchanged. All 75 offline checks pass; whether this fixes what you heard is for your ears (tell me what material).
- **Harbinger 1.4.0**: first step towards a synth and sample tool: **four Synth layers** (A to D, 44 new parameters) in the render, each with a source (noise, saw, square or your own sound), when it plays (rises to the hit, or starts with it and dies away), a low, band or high-pass filter that sweeps between two cutoffs, a pitch that glides between two frequencies, an angle round you, a level and a time; a new SYNTH tab with the four layers and their controls; four presets. New test `tests/t_synth.cpp` (every source, timing and filter makes sound, is bounded, your sound plays, the render repeats); the old engine test passes. Not done: clicking a layer in the timeline does not open its settings yet, the macro knobs and the buttons and tabs are not redone. The editor was not compiled.
- **Conflux 1.7.0**: the three step rows in the Sigils tab are now **Patterns**, independent of any Invocation (18 new parameters): each has 16 steps, a step length, and chooses what it drives: Off, the Stammer's steps, the Halt's stops, the Tremor's shape, or **any control** (target and depth, with smoothing). The old per-effect sequences still work when a Pattern is Off, so earlier presets are unchanged. New test group 10 passes (a Pattern swings Veil Hide 20 to 70; Patterns lend their steps to Halt, Stammer and Tremor). Editor not compiled.
- **Harbinger 1.3.0**: the window opens twice as large (kit trait). The rework into a synth and sample tool (click a layer to edit its source: filtered noise, saw or square, a dropped sample; new macro knobs; no tabs) is not started: it is a design job and waits for your answer to the proposal at the end of the session notes.
- **Conjure 1.5.0**: the window opens twice as large (kit trait); the preset name no longer goes stale or glitches when the preset changes (the editor now repaints the bar whenever the name changes); a **Play** button in the header, on every page; on the Layers page a play button beside each layer plays that layer alone (new engine event 41; new test `tests/t_solo.cpp`: each layer alone is quieter than all of them). The redo of the knobs and layouts of the other pages is not started: it needs your direction (see the end of the session notes). Engine test passes; the editor was not compiled.
- **Conflux 1.6.0**: review pass, part 2: a **Sigil Famine** (was Hunger) and **Augur** (was Omen) so no Sigil shares a name with an Omen; every Sigil card has a hover text saying what it does; the target menus list only the Invocations that are loaded (plus the one a control already drives); the four Macros and the pad now point at things by default (Wreck: Decay Drive and Rot, Morph: Disturbance Depth and Veil Hide, Mangle: Fragmentation Density and Rend Tear, Drown: Void Mix and Depth; the pad: Void Mix, Echo Mix, Many Mix, Disturbance Depth, Veil Hide), with the pad at rest in the corner so a fresh Ritual sounds the same; the knob glow is about a third as strong; **the bottom line is live**: it names the selected Invocation, says whether it stands in a place on the ring (in series) or in the lane (in parallel) and shows its two Omens with their live values, shows the Sigils' values, the Macros and the pad, and the level and tempo. Hover texts explain Place against Lane. Still open: the three step patterns (Stammer, Halt, Tremor) are not decoupled yet (need your call), the cleaner-sound pass is by numbers only (not auditioned).
- **Conflux 1.5.0**: review pass, part 1: the window opens twice as large (kit trait); the ring has **8 places** (was 12: parameters slot9 to slot12 are removed; Divination fills at most 8); the Codex has no search box; ROLL no longer jumps to the Ritual page; a new **Init** Manifestation with nothing in it, and 19 more (50 in all, the new ones with little or no distortion); Decay is gentler by default (Drive 20, Rot 12, Mix 55, Crush and Fold 30) and every factory Manifestation has its Decay Drive and Rot halved, Mix at 70%, Crush and Fold at 60%; **every control now has a hover tooltip** (164 were missing, mostly the time Invocations, Sigil curves, Macros, the pad and the master row; some of those texts are my reading of the code and need a check). Engine tests pass. Editor not compiled. Still to do from the review: decouple the three step patterns, Macro and pad defaults, quieter knob glow, Lane / Place and Omen explanations, targets limited to loaded Invocations, a more informative bottom line.
- **Changeling 1.2.0**: the variation is audible by default (Amount 80%, Pitch 350 ct, Tone 6 dB, Level 4 dB, Decay 55%, Stereo 35%, Timing 4 ms, Attack 45%); **Sensitivity** now behaves as it reads: 100% catches almost every hit (2 dB over the slow envelope), 50% about 8 dB (it was 11.5), 0% only the big ones (20 dB). Offline test passes.
- **Castbound 1.3.0**: easier to read: the stage labels (THE CASTER / TARGET, RECORDING, stage names, length) are about 30% bigger; 16 more spells (31 in all), including Incoming ones. New offline smoke test casts every preset (finite, bounded, repeatable).
- **Siegecraft 1.11.0**: the window opens twice as large (kit trait `kDefaultUiScale`).
- **Legion 2.5.0**: the window opens twice as large (new opt-in kit trait `kDefaultUiScale`; saved projects keep their own size, and you can still resize from 70% to 250%).
- **Weathercaller 1.3.1**: retired from the build (folded into Haunt 1.3.0 as the optional weather bed). The source stays in the repo; Haunt includes its engine.
- **Haunt 1.3.0**: **Weathercaller is folded in** as an optional weather bed (new parameters Weather, Wind, Rain, Thunder and a STRIKE button; Weather 0 is off and the reverb is as before): it is Weathercaller's engine on its default settings, its shelter follows the Space, and it hides the seams of the tail. Three presets use it (Storm Over the Crypt, Wind in the Abyss, Rain on the Cathedral). **Whispers are quieter and darker**: the noise vocoder is about half as loud and its noise is low-passed, so they whisper instead of hissing. New offline smoke test (all presets, and the weather bed makes sound with no input and nothing when off).
- **Distance 1.0.1**: retired from the build (merged into Farcall 1.3.0: Motion, GO, Doppler). The source stays in the repo.
- **Farcall 1.3.0**: Distance is merged into it: the confusing SWEEP button is replaced by **GO**, which sends the sound along a path (new parameters Motion: Still / Approach / Recede / Pass By, Speed in m/s, Closest, Doppler, and an automatable Go switch); the Distance dial is where the path starts, Pass By sweeps the pan, and the pitch bends with true Doppler from the changing distance; the sound stays where the path ended until you move the dial. Seven motion presets (Car Approaching, Car Passing By, Footsteps Leaving, Train Passing, Bullet Whizz, Monster Closing In, Behind the Wall, Moving). Tests: existing test passes; new `tests/t_fcl_motion.cpp` (approach gets louder with +8.7% pitch at 30 m/s, recede -8.7%, Doppler off keeps pitch, pass by sweeps L to R). Editor not compiled.
- **Vessel 1.1.0**: the liquid reacts more: hot bands pour in 1.4x harder, Speed defaults to 50%, and the water in the editor shimmers with the level. The always-on ripple I tried broke the neutral-is-transparent check, so ripples still come only from Storm. Offline test (18 groups) passes; the editor was not compiled.
- **Behemoth 1.5.0**: simplified: only Octave Up, Grit and Range (Tone page) and Level Lock, Weight Only, Delta, Output, Ceiling (Output page) are shown beside Weight, Sub and Deep; Bite, Shape, Sustain, Wobble, Drive, Floor, Low Fold, Gate and Phase are set by the presets only (parameters unchanged); Grit defaults to 10%. The engine itself is unchanged (its 75 offline checks pass): if it still sounds bad, tell me on what kind of material (voice, kick, mix) so I can work on that case.
- **Quarrel 1.3.0**: impacts reworked: each resonance is now a cluster of three inharmonic modes (instead of one pure tone, which beeped), with a stronger broadband knock; up to 16 modes per impact. Offline test passes; how it sounds is for your ears.
- **Congregation 1.4.0**: Your Voice is low and creepy: everyone sings at least an octave under the recording and nobody above it (before, the recording stayed near its own pitch, which made imported samples thin and high). Offline test passes.
- **Masonry 1.3.0**: an **ALL WALLS...** button sets all six surfaces to one material; 10 more room presets (Stone Stairwell, Library, Dungeon Cell, Chapel, Ship's Hold, Bathhouse, Cathedral Nave, Padded Booth, Warehouse, Marble Bath). Masonry has no openings or coupled room, so the Hollow changes for those (coupled room in the top view, sound in the chamber, opening echoes) do not apply; if you want them in Masonry as early reflections, say so. The editor was not compiled.
- **Hollow 1.2.0**: the top view now draws the coupled room beside the main one, with the doorway, the openings' gaps with arrows going out, and S / L markers (where the sound is made, where you listen); new switch **Sound In Chamber** (parameter `sourceRoom`): the sound is made in the coupled room and you listen from the main room, hearing it through the doorway; **openings add echoes**: open doors and windows throw back one echo per speaker (courtyard slapback, canyon late and far, forest close, open air faint), scaled by Openness and the outside level, faded when the type changes; the duplicated Axis, Occupancy and Open knobs are gone from the bottom strip (they stay in their panels); an **ALL WALLS...** button sets all six surfaces to one material; 11 more presets (Chapel Behind the Door, Party Next Door, Open Doors Courtyard, Window on the Canyon, Forest Cabin, Stone Stairwell, Library, Dungeon Cell, Throne Room, Ship's Hold, Bathhouse). Tests: existing engine test passes; new `tests/hollow_new_test.cpp` checks the echoes, the chamber source, and that switching it live does not click. The editor changes were not compiled.
- **Leviathan 1.5.0**: the window is reduced to three tabs (WATER, LIFE, OUTPUT) beside the five big knobs; sonar, answers, encounter, coil, surge, current and space sounds are left to the presets (parameters unchanged); 15 more presets (39 in all). New offline smoke test (all presets finite, bounded, repeatable).
- **Warband 1.5.0**: 20 more presets (51 in all): Night Watch Muster, Whispering Host, Roaring Stands, Small Mob, Gate Assault, Cavalry Thunder, Dwarven Hall Chant, Goblin Rabble, Distant Drums of Men, Sacred Procession, Pirate Crew, Rain-Soaked Camp, Cultists at Prayer, Border Patrol, Beast Riders, Rooftop Rebels, Cheering Village, Frozen March, Phantom Legion Close, Hordes Beyond the Hills. Made as variations of the existing ones. The polish pass (smoothing, click-free bypass) is not started. Art unchanged.
- **Loudmark 1.2.0**: twelve more loudness targets (Apple Music, Podcast, AES streaming, Netflix, Film, ARIB TR-B32, Audiobook, VR, Trailer, Quiet game, Loud master, Broadcast news), added after Custom so saved choices keep their meaning.
- **Lich 1.7.0**: cleaner: the Rasp, second-voice, Death Growl, Roar, Vocal Fry and Gargle saturators are driven about a third as hard as before; Rasp defaults to 15% and Rot to 6%; the Undead and Demonic presets use roughly half the Rasp, 60% of the Growl and half the Rot; 16 new "Clean:" presets. New offline smoke test (all 48 presets finite, bounded, repeatable); how much cleaner it sounds is for your ears.
- **Beastiary 1.4.0**: simplified into a wolf-circling effect: Breath, Wet Mouth, Gutter and Howl Back (the Savagery group) are removed; Distance is a big knob beside Pack, Size and Hunger; the tagline is "a pack circling you"; 15 new presets, all about circling, stalking, flanking and scattering. New offline test (all presets finite, bounded, repeatable).
- **Gauntlet 1.5.0**: the Familiar always plays at 100% skill and the player cannot play (strikes, steering and perk offers are ignored); the editor keeps four tabs (CHART, WISP, FIRE, OUT) and drops Run, Play, Fury and Perks. The parameters stay, so old sessions open.
- **Sieve 1.4.0**: more audible: mud cuts are 1.6x deeper and harsh-spot cuts 1.25x; Clean defaults to 70% and Max Cut to 10 dB (range now 3 to 24 dB). Offline guard tests pass.
- **QuickSolo71 1.3.0**: the editor goes back to the look before 1.1.0 (big channel buttons, no trim, groups, rename or help overlay); right-click on a channel only mutes it (shown as MUTE); the meters read the input, so channels silenced by a solo or a mute still show their level (they sat at zero). Trim and mute parameters stay for old sessions.
- **Liturgy 1.2.1**: Cant no longer fires noise bursts (the struck, snare-like sounds); only the vowels and the nasal hum are left. Offline test passes.
- **Undercroft 1.1.0**: no generated sounds: the drone, footsteps, doors, dragging, murmur (Presence, Nearness, Creep, Activity) and the slip's pressure and pop are removed, with Width and Seed; it is now only the chambers, Hall, Dim, Wrongness and Slip on your sound. Silent input stays silent in every chamber and preset (new test). Three presets that were only presences are removed.
- **Ouroboros 1.3.0**: Length is replaced by **End**: the place in the sound (5 to 100%, default 100) where the loop goes back to its start; Start is now an absolute place too. Presets converted. Offline test passes.

### Review pass 1 (2026-11-11, not built or auditioned yet)
- **Retired from the build** (source kept in `plugins/`, removed from `CMakeLists.txt`, the build workflows, descriptions, REAPER tags and `docs/DAW_SETUP.md`): Alembic, Hearth, Incant, Inferno, ItsComing, Polymorph.
- **Bonecrawl 1.7.0**: Battle Sounds defaults to 0; the Mute Combat SFX switch is removed (parameter removed, preset "Silent Dungeon Crawl" adjusted).
- **Gnomicide 1.4.0**: the Hit choice (weapon) is replaced by **Mix** (default 50%: 0 is only your track, 100 only the gnomes, 50 both at full level); Dry is removed; smashes always use the hammer. Preset "Catapult Practice" renamed "Fury Practice".
- **Sporedom 1.2.0**: above 70% Mix your own (serial) sound fades out, so at 100% only what the village adds is heard.
- **Goblin Gate 1.3.0**: Loop is a switch on the main page.

### Conflux 1.4.0: Clang, Aether, Orbit, Tremor, Resonators, Gate (2026-11-11, not built or auditioned yet)
- Six new Invocations: **Clang** (a ring modulator whose carrier is a struck bell: partials, colour, spread, decay; the Echo's ghosts can bend its pitch), **Aether** (shimmer reverb: an Fdn8 tail with a pitch shifter in its loop; Octave, Fifth, Octave + Fifth, Two Octaves; stable at Rise 100), **Orbit** (auto-pan, free or synced, four shapes), **Tremor** (tremolo, free or synced, four shapes, stereo offset, a 16-step pattern), **Resonators** (eight tuned resonators in a key and scale, three bodies: Bell, Chamber, Strings, struck by hits) and **Gate** (hold, release, range, up to 2 ms look-ahead, detector high-pass, flip, linked detector; the plugin reports the look-ahead as latency).
- Existing Invocations: **Decay** gets five modes (Curve, Bits, Circuit, Fold, Mangle) with Bias, Crush and Fold, and is silent for silent input in every mode (a rot offset used to leak through); **The Many** gets Harmonise (voices follow a key and scale), Key, Scale and Detune; **Fragmentation** gets Reverse, Freeze and Scramble; **The Echo**, **Disturbance** and **Displacement** can sync to the tempo.
- Ten more Bindings (22 in all, see 1.2.0), 14 new presets (30 in all) and 4 more Sacraments (12). Tests: `tests/t_more.cpp` 212 checks pass (stability of Aether and Resonators at maximum, Orbit period exact at the tempo, Gate range and look-ahead, regression against the 1.1.1 modules at default settings: bit-identical except Fragmentation at -158 dB and Decay's silent gaps).

### Conflux 1.3.0: The Halt, The Stammer, Rend, Stillness (2026-11-11, not built or auditioned yet)
- Four time Invocations (a new Time discipline): **The Halt** (tape varispeed on a 2 s buffer: tape stop and wind-up, reverse, forward-reverse, wow and flutter, a 16-step stop pattern), **The Stammer** (stutter: repeats the last slice on the beat, pitch step per repeat, gate, Always / On Hits / Switch, swing, up to 64 steps), **Rend** (a circuit-bent buffer mangler: seven zones, six modes, tear, a DJ scratch head, seeded) and **Stillness** (granular time-stretch 0.25x to 8x with pitch unchanged, freeze, clocked grains).
- Idle they are bit-exact transparent. Tests (`tests/t_time.cpp`): tape stop falls 1000 Hz to silence in the set time, repeat periods are exact at 93 and 120 bpm, Stillness holds 440 Hz at every stretch, freeze steady for 5 s, all finite at extremes. CPU 0.05 to 0.5 us per sample each.

### Conflux 1.2.0: the new window, clock, master row, Divination, Sigils (2026-11-11, not built or auditioned yet)
- **A new window** (880 x 620, scales 0.7x to 2.5x): tabs RITUAL, SIGILS, PERFORM, GRIMOIRE, MASTER; the RITUAL tab has the Codex tray (nineteen Invocations in four disciplines: Space, Time, Matter, Form, with search), a ring of **12 places** plus a **parallel lane of 3**, eight Sigil orbs on the outer ring and a drawer with six dials, a MORE page, Omen bars and the Binding switches. Visuals: an audio-reactive mist, rune rings, comets along the conduit and a pulse on every beat, ignition bursts, ROLL animation, Decay's rot as cracks. The mockup is `docs/conflux2-mockup.html`.
- **Clock**: tempo from the host (Sync To Host) or a free tempo; Echo, Disturbance, Displacement, Orbit, Tremor, Stammer, Rend, Stillness and the Sigils can lock to a beat division.
- **Master row** after the ring: 3-band EQ, pan, width (neutral is bit-exact), then Mix, Output, Ceiling. **L/R Link**.
- **Divination**: ROLL builds a Ritual from the seed (balanced over the disciplines, tame values); the same seed gives the same Ritual.
- **Sigils**: eight (Omen follows any Omen, Scribe plays a drawn 8-point curve), each drives up to three controls, with shapes (Smooth, Random, Step, Curve) and sync; Sigils can drive other Sigils' rates. **Four macros** (two targets each) and an **X/Y pad** with five destinations. Sequences for the Stammer, Halt and Tremor are saved as hidden parameters.
- Parameters grow from 93 to 327 (many hidden or automatable as the host likes); the new ones are appended in groups, sessions from 1.1.1 open with the ring and settings intact. Engine tests (`tests/conflux_test.cpp`, 125 checks pass): every Invocation, 30 presets, extremes, fuzz, seeds, tails, all 22 Bindings, Sigils, macros and pad, master row (+5.8 / +/-6 / +5.8 dB, neutral exact), Divination over 200 seeds, latency alignment (Mix 0 equals the input delayed by exactly the reported latency). Full ring plus lane: about 2 us per sample (about 10% of one core at 48 kHz).
- The editor was syntax-checked against JUCE 8.0.6 and has never been built, linked or looked at.

### Conflux 1.1.1: Corruption is now Decay (2026-11-11, name only)
- The Invocation, its controls (Decay Drive, Rot, Purify, Tone, Mix), its Bindings (Decay to Veil, Decay to Echo), Sigil targets, help and the About text are renamed from Corruption to **Decay**. The Echo's own "Decay" control is now **Wither** (so there is one Decay). Parameter IDs are unchanged, so sessions and presets open as before. Sound is identical. The Cantrips II plugin Corruption is not touched.
- Offline test re-run: all pass; editor syntax-checked.

### Conflux 1.1.0: the parallel lane, neighbour bleed, Eclipse gate, the Grimoire (2026-11-11, not built or auditioned yet)
- **Parallel lane** (new parameters `Lane 1`, `Lane 2`, `Lane Level`): two extra places below the middle of the ring. Their Invocations hear the input on their own, in order, and are added to the ring's sound at Lane Level. An Invocation already standing in the ring is ignored in the lane (and the editor shows it as empty). They take part in Omens, Bindings and Sigils like the others.
- **Neighbour bleed** (`Neighbour Bleed`, default 25%): each Invocation in the ring is nudged by the average first Omen of its two neighbours, on one control each (Void Depth, Echo Drift, Decay Drive, Many Unrest, Disturbance Depth, Displacement Depth, Veil Hide, Fragmentation Density, Suppression Restraint), by up to 40% of its range at 100%. 0 keeps them apart.
- **Eclipse gate** (`Eclipse Gate`, default 0): at 100% the other five Sigils only act while the Eclipse Sigil is open.
- **The Grimoire**: a GRIMOIRE button opens a browser over the ring: every Manifestation (factory and user), a search box (name or category), categories (Ruin, Choir, Space, Motion, Quiet, User), Starred, and a star to keep favourites (a text file `Conflux-favourites.txt` in the Audio Summoner folder of the user's application data). Click a row to load it. Two presets added: Two Rooms, Eclipsed Choir (16 in all).
- New parameters were appended (`Lane 1`, `Lane 2`, `Lane Level`, `Neighbour Bleed`, `Eclipse Gate`), so 1.0.0 sessions open as before except that Neighbour Bleed now defaults to 25%.
- Offline test passes with new groups: bleed 0 vs 100 differ; the lane adds sound and a ring Invocation in the lane is ignored; the Eclipse gate changes a gated Sigil; the earlier groups (every Invocation, all presets, extremes, fuzz, seeds, tail, Bindings, Sigils, Suppression) still pass. Full ring about 1.3 us per sample (about 6% of one core at 48 kHz). The editor was syntax-checked against JUCE 8.0.6, not built or run.
- Kit unchanged.

### Conflux 1.0.0 (2026-11-11, new, free; group `alternative`; not built or auditioned yet)
- **Conflux**: a modular FX plugin of nine occult Invocations on a radial ring of eight places; sound travels clockwise, in and out at the top. **The Void** (reverb that swallows the dry sound; Depth, Hunger, Hold, Bloom, Dark), **The Echo** (delay of ageing ghosts that spawn on hits; Time, Spawn, Lifespan, Drift, Decay), **Decay** (a transfer curve damaged by the sound; Drive, Rot, Purify, Tone; PURIFY button), **The Many** (a choir of up to 8 voices with personalities), **Disturbance** (a flanger comb with mass, dragged by an outside force), **Displacement** (a phaser that also moves sound between middle and sides), **The Veil** (a filter that conceals the loudest bands), **Fragmentation** (granular from the input or the Echo's ghosts) and **Suppression** (a compressor that restrains the whole Ritual or the effect of one Invocation). An Invocation stands in the ring once; each has its own Mix.
- **Omens**: every Invocation publishes two live values (shown as arcs round it). **Ten Bindings** read them when both Invocations stand in the ring (Echo to Void, Decay to Veil, Fragmentation to The Many, Suppression to Void, Echo to Fragmentation, Void to Disturbance, Decay to Echo, The Many to Displacement, Veil to Suppression, Displacement to Void); each is a switch (click its diamond on the ring). **Six Sigils** (Heartbeat, Hunger, Whisper, Eclipse, Pact, Tide) each push one chosen control up or down (Depth, Rate; click a Sigil twice to choose its target). **8 Sacraments** place a fixed pair or trio of Invocations with settings and their Bindings. 14 Manifestations (presets).
- The editor (a Rite, `SkRite.h`) is a custom radial Covenant: drag an Invocation to swap places, click an empty place to call one, right-click to send one away. Its mockup is `docs/conflux-mockup.html`.
- Offline test (`tests/conflux_test.cpp`) passes: each Invocation alone, all 14 presets, all controls at maximum and minimum with a full ring, 40 random Rituals (random rings, knobs, Bindings and Sigils): no NaN, peaks under the ceiling; seeds repeat and differ; the tail dies away in silence; every Binding changes the sound and does nothing with one side missing; Sigils move their control; Suppression's target changes the result. CPU: a full ring of 8 Invocations about 1.1 us per sample (about 5.6% of one core at 48 kHz).
- Kit unchanged. New group `plugins/alternative/` with `build-alternative.yml` (manual dispatch only). The engine is plain C++; the editor was syntax-checked against JUCE 8.0.6 but not built or run (first CI build is its first link). Not yet in: neighbours bleeding Omens into each other, Eclipse gating other Sigils, an export chip.

### Vessel 1.0.0: the plugin (2026-11-11, new, free; group `alternative`; not built or auditioned yet)
- The processor, editor and build are added around the 0.3.0 engine: a Rite window (`VesselEditor.h/.cpp`, `SkRite.h`) with the liquid vessel, its walls and the EQ strip, ten ring dials, pour / scoop / stir / level by hand, HEAR CHANGE, a two-page settings drawer, a black-wine-gold palette; `plugin.cmake` (VST3 code `Vssl`, categories EQ | Dynamics | Distortion), the `CMakeLists.txt` include, a `vessel` input in `build-alternative.yml` (manual dispatch only), a line in `descriptions.cmake` and `DAW_SETUP.md`. One engine addition: a `evFlatten` UI event.
- The editor is **not compiled**: there is no JUCE in this environment, so it was written against the Distance editor and the `SkRite.h` API and needs a first build to find any slip. Link is not built yet.
- Kit unchanged.

### Vessel 0.3.0: Heat styles, Sizzle, a capped boost (2026-11-11, engine only)
- **Heat Style** (new parameter): Ember (soft), Brand (hard knee), Chalice (lopsided, even harmonics). Heat is now level-neutral: unity small-signal gain and a threshold that falls as Heat rises, with a makeup fitted to hold a -15 dBFS rms signal within 0.3 dB (before, Heat added about 15 dB). **Sizzle** (new parameter): saturates only the highs (above about 4 kHz) relative to their own level and adds the new harmonics back. Presets Loud Guitar Solo (Chalice), Quicksilver Slam (Brand), Elixir Air and Loud Voice (a little Sizzle) use them.
- **Boost cap**: Loudness plus Zone Push is limited to +22 dB per zone; with everything pushed on -50 dBFS pink the most it adds is +25 dB (it was about +45).
- Offline test re-run (`tests/t_vsl.cpp`, new groups 13 and 13b / 13c): all pass. Parameters were added (nothing had shipped).
- Kit unchanged.

### Vessel 0.2.1: renamed from Tidepool; the liquids get cult names (2026-11-11, engine only)
- The plugin is now **Vessel** (folder, files, namespace `vsl`, parameter and preset names). The liquids are renamed to fit the cult theme: Font (was Water), Chrism (Oil), Mead (Honey), Quicksilver (Mercury), Elixir (Fizz), Ichor (Ferrofluid), Pitch (Tar). Presets renamed to match: Quicksilver Slam, Mead Bus, Elixir Air, The Pitch, The Vessel Overflows. The sound is unchanged; nothing had shipped. Earlier changelog entries below keep the new name.
- Offline test re-run (`tests/t_vsl.cpp`): all groups pass.
- Kit unchanged.

### Vessel 0.2.0: EQ + compressor + transient shaper, liquids, Storm (2026-11-11, engine only; not registered, not built, not auditioned)
- The engine is reworked from an EQ into three jobs that share one tank, each usable alone: Tone (the water EQ with Focus), three zones (Linkwitz-Riley 4, flat when summed) with Loudness, Squash, Splash and Pool (a level-independent transient shaper), Hush and a ceiling spill; Heat (2x tanh); and **Storm**, one macro that pushes everything. Seven **Liquids** (Water, Oil, Honey, Mercury, Fizz, Ferrofluid, Tar) set the tone tank's physics and the zones' attack, release and weight. New parameters (the table changed, nothing had shipped): Liquid, Zone 1 | 2, Zone 2 | 3, Extra Wall, Walls In Tank, Loudness, Squash, Squash Threshold, Splash, Pool, Hush, Zone 1/2/3 Push, Heat, Storm, Ceiling (the three Wall frequencies became the zone crossovers plus Extra Wall).
- Offline test (`tests/t_tpl.cpp`, 18 groups) passes; see `docs/CANTRIPS.md`. Bugs found and fixed by it along the way: the gain spring used the slow release speed for a transient boost (Splash/Pool came out backwards; they now have their own fast spring), a Pool boost stayed armed through the gap after a hit (it now fades when the tail is more than 24 dB under the pool), and a heavy liquid's fast attack carried its momentum into the slow release and over-reduced by 18 dB (the momentum is shed when the gain turns round).
- Kit unchanged.

### Vessel 0.1.0: engine only (2026-11-11, new, planned free; group `alternative`; not registered, not built, not auditioned)
- A spectrum EQ whose gains are the height of a tank of water that the incoming audio fills or drains: 32 or 64 band analysis, Focus (whole-spectrum balance to narrow resonances), Tame / Emphasize, walls with leak and rim, hand events, Hear Change, zero latency. Plain C++ in `plugins/alternative/Vessel/Source/` (`VesselParams.h`, `VesselDsp.h`) with an offline test (`tests/t_tpl.cpp`, passes: see `docs/CANTRIPS.md`). No processor, editor, `plugin.cmake`, workflow input or description line yet, so nothing builds; 1.0.0 comes with the editor.
- Overlaps Sieve's cleaning at high Focus; see the doc section for what it adds.
- Kit unchanged.

### Congregation 1.3.0: your voice sings (2026-11-10, not built or auditioned yet)
- **Your Voice**: drop a recording of a voice on the circle (or LOAD VOICE / FORGET VOICE in the settings) and the congregation sings it. In small background steps it reads the recording in 20 ms hops (level and YIN pitch), picks the steadiest, most voiced stretch (about 0.8 s), makes a seamless loop of it (an equal-power crossfade whose tail is slid in phase to the best match) and plays it into one ring. Every person reads the ring through their own pitch shifter, at the ratio of their note to the voice's pitch (folded to within about a fifth, then their own octave), with a slow chorus drift in delay; Fervour, Swell, Cadence, Distance, Discord, Key and Scale shape it as they do the invented voices (whisper stays breath, murmur is the voice in syllables, chant is it held). The recording is saved with the session (up to 20 s) and BIND LOOP renders with it. The voice ring is drawn round your heart.
- New parameter **Your Voice** (0 to 100%, default 100, appended): with no recording loaded nothing changes. Two presets appended: Your Voice, Choir; Your Voice, Hushed. Vowel does not apply to your voice.
- Offline test (`tests/t_cng.cpp`) passes: with no voice a 4-variant, 10 s render is bit-identical to 1.2.0 (checksum); the analysis finds a 180 Hz voice to 0.1 Hz and builds a 0.56 s loop (also while playing); a lone chanter lands on pitch classes of the scale in all 8 seeds; levels within 1.2 dB of the invented choir; seeds repeat; all presets and modes finite and under the ceiling; silent, tiny and noise recordings are safe. CPU 7.1 with 32 faithful: 8.7% (5.8% without a voice).
- Kit unchanged (the plugin now keeps memory like Grindstone and Ouroboros).

### Matterize 1.3.1: build fix (2026-11-10)
- `MatterizeUI.h` included `SkSigil.h` without its folder, which Matterize's include path does not have, so the Windows build stopped with C1083. It now includes `SummonerKit/SkSigil.h`, as its other kit headers do. No change to sound or look.

### Quarrel 1.2.0: a second settings page (2026-11-10, not built or auditioned yet)
- The settings drawer has a second page (a MORE / BACK button in its corner): **Height**, **Doppler**, **Dry** and Lock random are back. Sound, parameters and presets unchanged.
- Kit (opt-in, `SkRite.h`): `Editor::settingsPage()` starts a second drawer page. Plugins that never call it draw and behave exactly as before (one page, no button), so no other plugin changes.

### Quarrel 1.1.0, Plate 1.1.0: export chip (2026-11-10, not built or auditioned yet)
- A **DRAG VARIATIONS** chip under the circle renders the sound offline in the background (0.4 s after the last change) and drags the files into a DAW or game project; right-click saves copies. **Variations** (1 to 10) and **Length** (2 to 30 s) are new parameters (appended; old sessions load with 5 and 8 s). Variation k uses seed + k, so any file can be made again by typing its seed. Quarrel renders one shot per file (the Repeat sequence if Trigger is Repeat) and trims the quiet end; Plate walks for Length seconds, stops, and lets the last contacts ring out.
- Quarrel's settings drawer swaps Doppler and Dry for Variations and Length (the drawer holds 12 rows); both parameters stay saved and automatable and presets still set them.
- New kit header `SkRiteExport.h` (opt-in): `sk::rite::ExportSet`, the memory-less cousin of `TakeSet`. Nothing else uses it. Render functions are plain C++ (`QuarrelRender.h`, `PlateRender.h`) with checks added to each plugin's offline test (variations differ, a variation repeats, finite, trimmed and faded, cancel works).

### Undercroft 1.0.0 (2026-11-10, new, free; Cantrips III; not built or auditioned yet)
- **Undercroft**: a cult's catacomb stretched into something endless and dim (a Backrooms mood in a fantasy cult setting), in three parts. **The place**: six chambers (Crypt, Nave, Cistern, Catacomb, Ossuary, The Between) each with an Fdn8 hall, walls (Dim) and a cold drone (partials, brown air, a hum); **Wrongness** wobbles the hall, beats a partial a hair out of tune against the drone and lets the air go missing. **The presences**: seeded footsteps on stone, doors (creak, thud), dragging, chanting through the walls, placed by **Nearness** (far is faint, dull and mostly echo), **Creep** walks them slowly closer and back (never past 88%); Presence, Activity and a level per kind. **The slip**: Slip (automatable switch, SLIP button, double-click the circle) dives the sound dark and ducked under a swelling pressure, pops, and comes up in Slip To, and back when switched off. 14 presets.
- Offline test (`tests/t_ucr.cpp`) passes: no NaN and peaks under the ceiling in every preset and output mode, empty is silent, seeds repeat, every kind of happening fires and sits at a sane level, Nearness raises level about 20 dB, Creep walks 0 to 0.88 and falls back, chambers differ in tail (1.4 to 4.8 s), Wrongness makes the level dip, the slip darkens and ducks, arrives in the other chamber and returns. CPU about 3% in 7.1.
- Kit unchanged. Editor is a Rite (`SkRite.h`), not compiled here (no JUCE). No export chip.

### Distance 1.0.0, Quarrel 1.0.0, Plate 1.0.0 (2026-11-10, new, free; Cantrips III; not built or auditioned yet)
- **Distance**: a sound far away, on the move or behind a barrier. Inverse-distance level (Rolloff), air absorption, real travel time (a moving source gets true Doppler), a room tail that does not fall with distance, a stereo image that narrows to a point. **Motion** (Approach, Recede, Pass By; GO or the automatable Go switch; Loop) at a steady speed, with the pass sweeping across stereo / binaural / 5.1 / 7.1. **Barrier** (Door, Wall, Thick Wall, Glass, Underwater, Muffled) glides over Transition seconds. 14 presets. The map: drag the lamp to set Distance and Pan. Overlaps Farcall (a static distance and barrier with a render set); Distance is the moving-source, live version.
- **Quarrel**: projectile flyby and impact designer. 8 projectiles (Arrow, Crossbow Bolt, Bullet, Thrown Axe, Spear, Spell Bolt, Fireball, Throwing Star), 4 paths, Speed / Range / Closest / Height, Size, Spin, supersonic Crack; true Doppler, inverse-distance level, air, pan and elevation along the path; 7 impacts (Wood, Flesh, Stone, Metal, Shield, Water, Ground) that arrive after their own travel time; Fire button / Fire switch / Input Hits / Repeat; up to 6 shots at once; seeded Variation. 14 presets.
- **Plate**: armour, cloth and gear foley from small events. 8 gears (Plate Armour, Chainmail, Leather Armour, Cloth & Robes, Coin Purse, Chains & Shackles, Keys & Buckles, Satchel & Bottles), 6 movements (Walk, Sneak, Run, Fight, Idle Shifting, Ride); pulses shake loose clusters of modal pings spread by Looseness, a rustle layer swells with each movement, creaks from leather / old gear; Effort, Weight, Wear, Stagger, Width; feet alternate sides; plays while the song plays, on Move, per Step, or from Input Hits. 16 presets.
- Offline tests (each plugin's `tests/`) pass: no NaN, peaks under the ceiling in every output mode and every preset, seeds repeat; Distance: level law -6 dB per doubling, delay = distance / 343, Doppler direction and size match the geometry, pass pans left to right, barrier glides; Quarrel: Doppler fall, pan crossing, impact arrives at flight + travel time, Crack only above Mach, Input Hits and Repeat count shots; Plate: pace and run speed, feet alternate, gears differ, Weight lowers, Wear darkens. CPU 2 to 3% in 7.1.
- Kit unchanged. New group `plugins/cantrips3/` with `build-cantrips3.yml` (manual dispatch only). Editors are Rites (`SkRite.h`), not compiled here (no JUCE); first CI build is their first compile. No export / drag-out chip yet.

### Conjure 1.4.0: the other nine pages match the new look (2026-11-10, not auditioned yet)
Look only; sound, parameters and presets unchanged.
- Every knob is now a gem (dark bezel, gold ring, a glowing arc that grows from the top for bipolar ones); value bars are a thin glowing track with a round thumb; choices and switches are pills; dropdowns are rounded wells; Evolve tiles are cards; the Mod source meters and the render progress bar glow like the rest.
- Pages with nothing on them yet (Routes, Mods, an empty Rack) now say what to do.
- Layers' FX bars no longer waste space on their one-letter names.

### Conjure 1.3.0: the Summon page redesigned around a seal (2026-11-10, not auditioned yet)
Look only; sound, parameters and presets unchanged.
- **Summon page**: a seal in the middle. SUMMON is its round button; each hit is drawn round the ring (time runs clockwise, the ring spans the sound itself), with embers and a soft glow that fade with Decay. The six macros are gems on either side with lines to the seal; they change the picture: Weight (ring size and peaks), Sparkle (embers), Grit (rough edge), Size (glow), Decay (trail length), Magic (colour, gold to violet, which also tints the rest of the window).
- **Event cards** (ten, with glyphs; click loads the event's first preset and plays it), **Era** and **Mode** as pill choices, the **Master** strip as thin sliders, a slimmer keyboard, Spell name / Rune code as rounded wells in a right-hand column, a Last hit readout (take, voices, seed). The old Last hit bar scope is gone.
- **All pages**: layered dark backdrop with a gilt frame, bookmark tabs with a glowing underline, the preset bar as a pill with arrows, buttons as pills, section headings with a fading rule.
- Rendered and checked offscreen with JUCE 8.0.6 (all ten pages); not tried in a DAW.

### All plugins: motion, fine control, click-free presets (2026-11-09, not built or auditioned yet)
A MINOR bump for every plugin (new look-and-feel behaviour). Shared code: `Common/Source/SkMotion.h` (plain-C++ core, test `SummonerKit/tests/motion_test.cpp`). To undo it all: revert the three "Motion layer" commits, or set `sk::motion::kMaster = false`.
- **Kit big plugins** (war table, Codex, Grimoire): knobs and sliders glide to a new value in ~100 ms (presets, automation, double-click reset; they follow your hand exactly while you drag), glow under the mouse and send out a ring when they move by themselves. **Shift-drag = fine** (a tenth of the movement) on every slider; **click a value to type it**; double-click still resets. Pages fade in (90 ms). Quiet drifting motes and a breathing seal glow sit behind the frame and speed up a little with the sound. Maps get drifting dust, a ripple from the listener at each onset, and a frame that warms with the output level.
- **Conjure** (its own editor): knobs and bars glide to a new value, knobs glow on hover and ring when they move by themselves, bars ring too; quiet conjured glints drift behind the page (shift-fine was already there).
- **Standalones** (Hollow, Masonry, Pan71, Upmix71, Matterize, Warband): their sliders and knobs glide, glow and ring the same way; shift = fine on every slider; Warband rows take a typed value. Ambient motes in all but Warband (its map has its own dust).
- **Click-free presets (all kit plugins, cantrips and rites included)**: choosing a preset dips the wet output for ~20 ms (4 ms down, 2 ms low, 14 ms up) so a jump in the sound no longer clicks. Bypass was already smoothed. Instruments (Conjure) get the same dip.
- **Reduce motion**: right-click the logo or the credit line in any editor. Saved for the user (`AudioSummoner/motion.txt` in the user app-data folder), all plugins. With it on, everything snaps and nothing drifts.
- **Each plugin has its own animated graphics** (`sk::motion::lookFor` in `SkMotion.h`, one line per plugin; the map inside uses the same): Beastiary rising campfire embers, Siegecraft clashing steel sparks, Haunt slow ghost-light wisps, Incant glinting rune stars, Hearth fire-place embers, Weathercaller rain with a faint lightning flash now and then, Gauntlet dice in orbit, Castbound drifting comet stars, Leviathan rising bubbles, Loot glints on gold, Lich souls circling, Portal a fast swirl, Descent ash falling down the stairs, Inferno strong rising fire, Legion marching dust, Liturgy incense wisps, Harbinger cold ash, Hollow echo ripples, Masonry stone dust, Pan71 sources in orbit, Upmix71 stars, Matterize polish sparks, Loudmark pale ash, DownmixCheck faint wisps, QuickSolo71 sparks. Everything gets a little livelier and brighter with the sound.
- Not done yet: cantrip and rite editors (pixel scenes) have the preset dip and the Reduce-motion menu but no glide or motes; meters with peak-hold for the standalones.

### Conjure 1.1.0 (2026-11-09, not built or auditioned yet)
The v2 list in `docs/CONJURE.md` (all but paid Rack entries and real VST3 hosting), and a review pass.
- **Loop sounds**: a Loop (latch) switch; a key (or SUMMON / Trigger) starts the sound, the same key stops it, note-off is ignored. Five loop presets (Engine, Hum, Wind, Aura, Fire). **Loop render**: the sound held, cut and crossfaded into a seamless WAV with a loop marker.
- **Live Control**: a held sound (Gate or Loop) follows the RTPC lanes, the mods and its own controls while it plays (every 64 samples, levels glide); one-shots stay snapshots. The master (tone, room, width, occlude, ceiling) now follows the controls at once, not only at the next hit.
- **Mod page**: two LFOs and eight mods. Sources: Velocity, Note, Random, Take, Combo (hits in quick succession), Beat, LFO 1, LFO 2, Input level. Targets and curves as for routes; amount is a share of the target's range, either way.
- **Switch page**: two switches of four states (Switch A / B are automatable), eight overrides per state on any sound parameter, generators and FX types included. Ready-made state sets (Surface, Size, Element) built from the current sound, and Learn (change the sound, store the changes as a state). **Switch render**: one file per combination plus a json.
- **Feed generator**: a layer can play your own sound (record the plugin's input, or load a file; up to 6 s, saved with the session). Pitch, key follow, envelopes, filter and FX apply; Control 1 is the start point, Control 2 the scatter per hit.
- **Audio trigger**: a sharp start on the plugin's input plays the sound (threshold, velocity from level). **Auto-repeat**: free (Hz) or tempo-synced, with jitter, while a key or Trigger is held.
- **Kit mode**: a chain per kit key (a key can be followed by other keys).
- **Surround**: on a 5.1 / 7.1 track each layer's new Depth control moves it from the front pair to the surrounds (sides and rears in 7.1); the room spreads to the back; LFE from the kit's LFE amount. Stereo is unchanged and ignores Depth. The Rack processes the front pair only. Renders can be 5.1 / 7.1 (one file, or one per speaker).
- **Rune codes** are now `CNJ2-...` and loading one (or casting a name) also sets the plugin's seed, so the takes match where the code was made. 1.0 codes (`CNJ1`) are not read.
- **Presets**: 66 (was 31): six per event, five loops, Init.
- Fixes from the review: Lock Randomness no longer wipes the kit keys, chain, routes and Rack on every play start (the engine restarts, your setup stays); kit keys play their sound at its own pitch (they were transposed by the distance between the key and the Root Key); assigning the current sound to a kit key checks the key number; a layer's filter cutoff is kept under Nyquist; parameter changes no longer rebuild all 16 kit sounds on the audio thread (each hit's patch is built when it starts).
- Parameters: 190 (was 172); the session's extra state is version 5 (version 4, from 1.0.0, is not read: nothing has shipped).
- Rack: the built-in Behemoth is now its 1.3.0 engine (Shape, Sustain, Wobble, Drive).
- Kit: `SkProcessor::setSeed` (opt-in; nothing else uses it). Conjure now uses kit memory (one slot) for the Feed sample.
- Offline tests: the four from 1.0.0 updated, and `t_v2` (loops, live control, mods, switches, Feed, audio trigger, repeat, kit chains, surround, the new renders, repeatability; 8 held voices with 8 running mods in 7.1: about 30% of a core). Chromatic stereo output is bit-identical to 1.0.0 for every event. Editor and processor: syntax-checked against JUCE 8.0.6 only.
### Harbinger 1.1.0: full-frame editor and editable speaker routes (2026-11-09, not built or auditioned yet)
- New editor on the kit's big frame (`SkUI.h`, Grimoire in storm-blue and bone, Classic as dark ink). Pages BUILD, HIT, TAIL, SPACE, OUTPUT. A timeline of every layer (Noise sweep, Shepard rise, Pulses, Reverse swell, Scrape, Boom, Crack, Body, Tail) with the hit marker and a moving playhead; a circular 7.1 speaker map with a live dot per layer. Macro knobs (Length, Intensity, Brightness, Weight, Tail, Gap, Spread) sit under the map; Length swaps to Bars in Bars mode. Audition, ARM INPUT, NEW SEED and the drag-out chip on every page except SPACE.
- **Editable speaker routes (new parameters, appended, automatable):** for 8 routes (`noise`, `shep`, `pulse`, `rev`, `scrape`, `crack`, `body`, `tail`) a Motion (Auto, Static, Orbit cw, Orbit ccw, Converge, Diverge, Front-to-back, Back-to-front), start and end angle (-180..180) and distance (0..100%), and Width; plus `sub_width` and `boom_width`. Select a layer from the map, its timeline lane or the list; drag its START and END handles; double-click resets; RESET ROUTE and RESET ALL on SPACE. Sub swell and Boom stay on the front pair plus LFE and only take Width. Edits apply to the next audition or render.
- Defaults (Motion Auto) reproduce 1.0.0 exactly: 24 renders are bit-identical to the old engine. Live audition and file render now match exactly (two per-run weight arrays are reset at the start of a render).
- Offline test passes: moved routes shift the left/right and front/rear energy as expected for all 8 routes; across all Characters in 7.1, 5.1 and stereo with edited routes there is no NaN, the hit sample and onset are unchanged, the gap stays silent, fold-down stays within 3 dB, and no two channels exceed 0.85 correlation. Route distance below 100% blends toward a wide spread but is capped so no two speakers get the same signal.
- Not compiled here (no JUCE). Auto routes honour only Width. Front-to-back and Back-to-front differ only by easing plus the handles they set. The old about text is gone; tooltips remain.

### Liturgy 1.1.0: full-frame editor (2026-11-09, not built or auditioned yet)
- New editor on the kit's big frame (`SkUI.h`, Grimoire in verdigris and old gold, Classic as dark ink): a map of a large centre gear (AWAKE value and state) with four small gears turning with input level, twelve radial vocoder-band bars, Cant syllable flashes and glitch tears; drag or wheel on the map sets Awakening. Pages VOICE, CANT, GLITCH, DEPTH, CHAMBER, OUTPUT; a knob strip (Awakening, Vocoder, Cant, Rite Choir) above the tabs; footer with latency, Intone, Ceiling and KEY. Delta Solo on OUTPUT.
- Sound, parameters and presets unchanged (the offline test still passes). The Rite editor is gone. Not compiled here (no JUCE). Possible layout squeezes: the CHAMBER tab name and the full VOICE page.

### Liturgy 1.0.0, Harbinger 1.0.0 (2026-11-09, new, free; Batch IV; not built or auditioned yet)
- **Liturgy**: a deep, cold machine voice for games and film. It listens to your voice's loudness, bands and rhythm, ignores its pitch, and re-sings it intoned on a **Root** and **Scale**. Three voices: Vocoder (20 bands over a chant stack), Cant (seeded invented machine syllables fired by your rhythm) and Rite Choir. **Awakening** blends from your own voice (0, bit-exact pass-through) to full machine. Depth (sub-octave, root-tuned ring-mod and comb, crush), seeded Glitch (stutter, freeze, skip, bit-burst, dropout, optional tempo sync), a small metallic Chamber or a Cathedral, Delta Solo, 16 presets. No creature voices: it is not Lich. Latency 72 samples (reported).
- **Harbinger**: rise-and-impact designer. Build, optional Pre-hit gap, Hit, Tail; the hit lands at Length to the sample (seconds or host bars). Six Characters (Cinematic, Horror, Fantasy, Sci-fi, Epic Drums, Bass Drop). Surround is composed per layer, not copied: orbiting noise sweep, Shepard rise narrowing to the front, back-to-front pulses, a reverse swell with a different line in each speaker, sub on front L/R plus a separate LFE, a crack with a surround pressure burst, a modal body, and an Fdn8 tail with a different line in every speaker. Stereo, binaural, 5.1 and 7.1; renders in the background to a file you drag out (7.1 WAV order L R C LFE Lsr Rsr Lss Rss). 16 presets.
- Offline tests pass. Liturgy: no NaN, peaks <= 0.891, intoned pitch lands on the Root, CPU about 4%. Harbinger: hit timing exact, LFE >99% below 150 Hz, mono fold-down within -0.1 to +2.7 dB of stereo, highest channel correlation 0.73 (Cinematic 7.1 <= 0.25), CPU 3.5 to 5.4%. The editors are the Rite frame for now and could not be compiled here (no JUCE); a full-frame (SkUI) editor for both is planned (1.1.0). Levels were set by measurement only. Harbinger needs a 7.1 channel-order check by ear.
- Kit unchanged. New group `plugins/batch4/` with `build-batch4.yml` (manual dispatch only).

### Changeling 1.0.0, Wayfarer 1.0.0, Alembic 1.0.0 (2026-11-09, new, free; Cantrips II; not built or auditioned yet)
- **Changeling**: live repetition killer for game audio. A transient detector fires a seeded roll per hit (pitch, tone, level, tail, stereo, timing, attack) that never repeats either of the last two rolls. Modes Roll, Cycle (N variants) and Drift; Amount, look-ahead latency (0 to 24 ms, reported), Delta Solo. 14 presets. Hit N uses Seed + N, so renders repeat.
- **Wayfarer**: footstep generator. 12 surfaces, 6 footwear, 7 gaits; heel and toe contacts with alternating feet; loose surfaces are streams of tiny grain contacts, hard surfaces a few damped modes. Triggers Walk (with tempo sync), Input Hits and STEP; your own recorded step can replace the contacts; seeded variations render to files to drag out. 14 presets.
- **Alembic**: liquid and fire generator built from many small events. 11 sources (Drip, Brook, Pour, Splash, Boil, Crackle, Campfire, Torch, Blaze, Embers, Quench), an Element morph between water and fire, seamless loops, Input Hits trigger, your own drip or pop recording, seeded exports. 14 presets.
- Offline tests (each plugin's `tests/`) pass: no NaN, levels, seeds repeat, CPU 0.4% (Changeling), 3 to 7.5% (Wayfarer), up to 5.2% (Alembic). The editors could not be compiled here (no JUCE): the first CI build is their first compile. Wayfarer's and Alembic's per-surface and per-source levels are set by measurement only; tune from listening notes.
- Kit unchanged.

### QuickSolo71 1.1.0: mute, trim, groups, undo, peak hold (2026-11-09, not built or auditioned yet)
- **Mute** per channel (chip on each button; a muted channel stays silent even when soloed) and **Trim** per channel (-12 to +12 dB, mouse wheel, Shift for 0.1 dB, Alt+click resets). New saved, automatable parameters `mute0..7` and `trim0..7`; at their defaults the audio is unchanged, and old sessions open as before.
- **FRONT / SIDES / BACK** chips (keys F, S, B; Shift adds): solo L R C, Ls Rs or Lb Rb; pressing the same group again clears it. Each button is tinted by speaker group. Right-click a channel for mute, reset trim and **rename** (up to 8 characters, saved with the project).
- Meters: **peak hold** line (1.5 s) and a latched **clip light** on each strip; click a strip to clear the lights.
- **Undo / redo** (Ctrl/Cmd+Z, Ctrl/Cmd+Shift+Z or Ctrl+Y) for solos, mutes, trims and group presses, and a **?** help overlay. No presets (the project already saves the state). Exclusive mode was already a saved parameter, so it persists with the project; no change needed.
- Not compiled (no JUCE here); first CI build is its first compile.

### Hearth 1.3.0: crowd maker, and an Fx category (2026-11-09, not built or auditioned yet)
- Category is now **Fx|Spatial** (was Generator|Spatial), so hosts list Hearth with the effects for inserting on a bus (`plugin.cmake`, `docs/DAW_SETUP.md`, REAPER tags file, description).
- Crowd maker: crowd size up to **64** (was 40); big tables now hold more than one conversation, so large crowds are denser. New parameters (appended): **Voice Mix** (low voices to high voices; each person is low or high for good, from the seed), **Voice Variety** (how far the voices spread in pitch), **Crowd Distance** (quieter, duller, more room). They are on the CROWD page under CROWD MAKER. Defaults give a mixed crowd of similar spread to before.
- Four new presets: Crowd: Walla, Mixed / Men's Hall / Schoolyard / Distant Market (Dry 0, no ducking, for rendering a crowd on its own).
- Offline test (5 settings x 4 output modes, 64 people): no NaN, seeds repeat, Duck -14.0 dB, Speech Clear about -8 dB; Voice Mix 0 -> 100 raises the crowd's zero-crossing rate 2158 -> 2790 Hz; Distance 100 drops zero-crossing 2334 -> 1508 Hz and the level by about 3 dB; CPU about 3-5% of a core (stereo, 5.1, 7.1), 6-13% binaural.

### Hearth 1.2.0: reworked into an ambience bed that sits under your sound (2026-11-09, not built or auditioned yet)
- Hearth now listens to its input. **Follow Input**: while the input is active (above the Voice Gate) the crowd talks, clatters and murmurs less, and fills the pauses back in. **Duck**: the whole scene dips up to 14 dB under the input (the dry is never touched). **Speech Clear**: a 1-4 kHz cut on the crowd and murmur bed while the input is active, so dialogue stays clear. New parameters (appended): `follow`, `duck`, `clear`.
- New settings **Hall** (stone hall, long reverb) and **Street** (town street, walls throw it back); the map draws both. Dry now defaults to 100% so it works inline on a bus; six new presets (Dialogue Bed: Tavern / Street / Hall / Camp, Under Music: Campfire, Silence Filler: Low Crowd). Existing presets keep their values but now also get the new defaults.
- Offline test (all 5 settings x stereo/binaural/5.1/7.1): no NaN, Duck 100% = -14.0 dB, Speech Clear 100% = about -8 dB in the 1-4 kHz band, Follow 100% makes the pauses 1.6x louder than the speech, seeds repeat bit-identically; CPU about 4% of a core (stereo).

### Conjure 1.0.0 (new, free; Instruments) (2026-11-09, not built or auditioned yet)
- **A sound-effects instrument for game sound design** (design and decisions: `docs/CONJURE.md`). Every sound is four layers (Strike, Body, Tail, Texture) of 18 generators, each with its own envelopes, filter and four FX slots (Drive, Crush, Ring, Pitch, Comb, Chop, Smear, Slap), into a master chain (tone, punch, shared room, width, occlusion, limiter). 31 presets: the ten events (Hit, Pickup, Cast, Creature, UI, Door, Explosion, Whoosh, Power-up, Fail) with two variations each. Starting points to tune by ear.
- **Playing it**: Chromatic (the note is the pitch, velocity the hardness) or Kit (sixteen keys from Kit Low Key, each its own sound), Gate (hold) or one-shot, choke groups. No MIDI needed: the SUMMON button, the on-screen keyboard and an automatable Trigger parameter all fire it.
- **Macros** Weight, Sparkle, Grit, Size, Decay, Magic (-100 to +100) and **Era** (Native, 8-Bit, 16-Bit, 32-Bit, Modern, Cinematic).
- **Variation and takes**: every hit has a seed and the same seed is the same sound. Vary Pitch, Timing, Tone, Level, Swap; take modes Random, No-repeat, Sequence, Locked (1 to 32 takes).
- **Headline features**: Rune codes (a sound as a pasteable `CNJ1-...` text, about 220 characters) and Spell names ("Fireball of Doom" always makes the same sound); Evolve (eight mutations or crosses of the sound); Chain (up to five follow-up sounds after the main one); Hum-to-sound (record your voice or taps from the plugin's optional audio input: pitch contour, loudness shape, a click for a sharp start, a whoosh for breath); RTPC (eight automatable lanes, up to 16 routes onto sound parameters, applied when a hit starts); Rack (3 slots for Gnomicide, Mimic, Bonecrawl, Sieve, Behemoth, Polymorph and It's Coming, unlocked only on computers where that plugin is installed; paid entries would need a license); Render (batch of N takes to WAV 16/24/32f with trim, fade, normalise and a manifest, and a Ladder of one lane at 0/25/50/75/100 % with a JSON mapping).
- 172 parameters; only 33 are host-automatable (macros, Era, variation, master, Trigger, the eight lanes); the 132 layer and FX controls are saved but hidden from automation (new kit flag). Presets, undo and state work as in every kit plugin; kit keys, the chain, the routes and the Rack are saved in the session's extra state.
- Kit (opt-in): new `SkInstrument.h` (MIDI in, `Traits::isInstrument`, voice pool, kit-mode key map; `Dsp::midiEvent`), CMake `summoner_add_instrument()`, `ParamInfo::automatable`. Plugins that do not use them compile and behave as before (syntax-checked here against JUCE 8.0.6 for Sieve, Sporedom, Legion, Gauntlet, Ono and Beastiary); no other version changes.
- Offline tests (`plugins/instruments/Conjure/tests/`): `t_conjure` (every event, generator and FX alone at extremes, seeds repeat, MIDI, kit mode, choke, gate, CPU: worst case 8 voices x 16 FX about 25-35% of a core, a typical hit about 2-3%), `t_params` (table, presets, macros at +/-100, Era, take modes, kit state), `t_tools` (Rune codes round trip, names, Evolve, Hum, Chain, Trigger, keyboard, RTPC, Rack with every entry and preset), `t_render` (files, formats, repeatable, ladder). The editor and processor compile (syntax only) against JUCE 8.0.6; they have not been run: the first CI build and listening are the first real test.

### Behemoth 1.3.0: pedal character (2026-11-09, not built or auditioned yet)
- Four new opt-in controls (Notes page, after Grit), all 0% by default, so every preset and old session sounds the same (bit-identical in the test): **Shape** (Sub and Deep blend from sine toward a band-limited square: 3rd and 5th harmonics added, fundamental unchanged; the buzzy audible sub of an analog octave pedal), **Sustain** (Sub and Deep hold the note's peak, released over ~1.2 s, and still stop at the Gate; Level Lock can still hold them back), **Wobble** (seeded flutter plus occasional stumbles at note starts; renders repeat), **Drive** (dry and added notes saturated together, level-matched over ~100 ms so it adds colour, not loudness). Presets leave them alone.
- Test: new block in `behemoth_test.cpp` (neutral = bit-identical; each at 100% finite, under the ceiling and repeatable on six signals; Shape 3rd harmonic 0.0006 -> 0.148 with the 30 Hz fundamental unchanged; Sustain tail x3.5 and silent after the note; Drive rms unchanged; all four on about 1.3% of a core).

### Sieve 1.2.0, Behemoth 1.2.0, Corruption 1.2.0, Matterize 1.2.0: Delta Solo (2026-11-09, not built or auditioned yet)
- **Delta Solo** (new switch): plays only what the plugin is changing, its output minus your original lined up in time, so whatever it leaves alone is silent. Output level is not counted as a change (the dry is scaled by the plugin's own output gain). The switch is a 10 ms crossfade, so no click.
- Sieve: in the settings (Output page), "DELTA: ONLY WHAT CHANGES" in the scene; includes the boosts (Punch, Presence) and Heat, unlike Hear Removed, which still plays only the cuts. Delta wins if both are on. Behemoth: in the settings (Notes page), "DELTA" in the scene; wins over Weight Only. Corruption: in the settings, next to Output; the original is what the corruption is fed (your bound sound included). Matterize: a DELTA button at the bottom left; it follows Dry/Wet and the limiter, and goes silent when bypassed. For Sieve, Behemoth and Corruption, presets leave Delta Solo alone (a new last parameter); Matterize keeps it out of its preset table.
- Kit (opt-in): `SkDelta.h`, plain C++ (`sk::Delta`: latency-aligned dry ring, 10 ms crossfade). Only these three kit plugins use it; nothing else changes. Test: `Common/Source/SummonerKit/tests/delta_test.cpp` (the helper: a pure delay cancels exactly for latencies 0 to 4095, a +0.5x change comes out as exactly 0.5x; Sieve, Behemoth and Corruption: finite output, and neutral settings leave a delta at least 20 dB below the input (Sieve about -115 dB, Behemoth silent); Corruption keeps a little of its own DC filtering and pan law, and clean 55 Hz is filtered, which is a real change).

### Penrose 1.0.0, Grindstone 1.1.0, Ouroboros 1.1.0 (2026-11-06, pushed; not built or auditioned yet)
- **Penrose 1.0.0 (new, free; Cantrips II)**: makes any sound rise or fall forever, like a Shepard tone. A stair of 3 to 8 voices an octave apart (**Reach**) that climb together (**Climb**, 0 to 48 st/s; **Direction** up, down, or up and down), each loudest in the middle of the climb and silent at the ends (**Bell** narrows it), so a voice leaving the top is replaced by one arriving at the bottom. **Weave** blends two engines: *Stack* (each voice a pitch-shifted copy of the input: three-head delay-line shifters with the window sized to the shift, separate left and right banks, **Grain** tight to smooth) and *Sweep* (each voice a resonant band-pass climbing through the sound, so drums and noise keep their hits; **Sharpness**; **Notches** cuts instead of lifting). Also: **Centre** (moves the stair, +/-12 st), **Feedback** and **Echo** (the climbing sound goes round again, each repeat one step higher: echoes that rise forever; soft-clipped, up to 90%), **Spread** (left and right out of step), **Tone**, **Freeze** (stops writing the input; the stack granulates the last moment, the sweep reads a looping crossfaded copy), **Sync to tempo** with **Bars per octave** (the climb phase is the song position, so it repeats exactly each time the song does; Echo snaps to a note length), Mix, Output, Ceiling. 52 ms fixed delay, reported as latency, lines the dry, stack and sweep up. 15 presets. About 3% of a core.
- **Grindstone 1.1.0**: **Stairs** (0 to 100%, equal power with the plain slice), **Climb** (-24 to 24 st/s) and **Reach** (3 to 8 octaves, in the settings): the slice becomes an endless rise, one granulator per octave voice reading at the voice's gliding ratio, centred on the playhead. Stand still on one instant and it rises forever. Two new ring dials, a lit spiral of voices inside the ring, 4 presets (Endless Rise, Falling Forever, Stairwell Drone, Half a Staircase). Stairs at 0 is the plain slice (tested equal with other Climb and Reach); everything else, and the exact run at 100% speed, is unchanged.
- **Ouroboros 1.1.0**: **Climb** (-8 to 8 octaves per pass of the loop; 0 = off, and then the loop is bit-identical to before) and **Reach** (in the settings): the finished loop is re-rendered as a Shepard climb, circularly, so the end runs straight into the start and the loop rises (or falls) forever. Same length, loudness matched to the plain loop. The audition and the dragged-out file both use it. One new ring dial and 4 presets (Endless Riser, Falling Forever, Slow Ascent, Tight Spiral).
- Kit (opt-in): new `SkShepard.h` (plain C++): `layout`, `phaseOf`, `LoopRender`, `Svf`. `SkDsp.h` and every other plugin unchanged.
- Offline tests (in each plugin's `tests/`): the stack's peaks climb at the set rate (checked by spectrum); Penrose: Mix 0 is the input late by exactly the reported latency, every preset on a tone, noise, drums, a chord and clicks has no NaN, extremes (90% feedback, 48 st/s, reach 3 and 8) stay under 1.0, Freeze holds its level with the input gone (both engines), Sync gives the same climb whatever came before; Grindstone: steady level while it climbs (3 dB spread), the existing tests unchanged; Ouroboros: the climbing loop has the same length and loudness, a clean wrap, and the live engine builds it in slices. The editors could not be compiled here (no JUCE): the first CI build is their first compile.

### All plugins: the version number and a link to the website (2026-11-06, not built or auditioned yet)
- Sound and behaviour unchanged (a PATCH bump for every plugin). Every editor now shows its version number, and clicking **Audio Summoner**, the logo or the version opens https://audiosummoner.com in the browser (a pointing hand shows over them).
- Where: the small cantrips and the Rite plugins (Congregation, Corruption, Farcall, Grindstone, Ono, Ouroboros, Tongues) show `vX.Y.Z` in the top right of the header and link the seal and the "AUDIO SUMMONER" line; every other plugin shows it in the credit line at the bottom ("Made by Audio Summoner, with the help of AI  |  vX.Y.Z"), which is the link, and its seal is a link too. Loudmark gets that credit line (it had none); Matterize's logo glyph is a link.
- How: new `Common/Source/Brand.h` (the one place for the address, `brand::siteUrl()`, the version label, the credit text, a `brand::Hook` per editor). CMake stamps each plugin's `VERSION` into the build as `SK_PLUGIN_VERSION` (`summoner_add_plugin`, and one line in each standalone's `plugin.cmake`).
- New versions: Beastiary 1.2.4, Haunt 1.1.3, Hearth 1.1.3, Incant 1.1.3, Siegecraft 1.9.2, Weathercaller 1.2.3, Castbound 1.1.3, Gauntlet 1.3.3, Leviathan 1.3.3, Lich 1.5.3, Loot 1.0.3, Portal 1.2.3, Descent 1.2.2, Inferno 1.2.1, Legion 2.3.2, Behemoth 1.1.2, Bonecrawl 1.5.3, Bramble 1.0.3, Gnomicide 1.2.3, GoblinGate 1.1.3, ItsComing 1.1.4, Mimic 1.5.4, Polymorph 1.7.4, Sieve 1.1.1, SirLongbody 1.2.3, Sporedom 1.0.1, Congregation 1.1.2, Corruption 1.1.2, Farcall 1.1.3, Grindstone 1.0.3, Ono 1.1.3, Ouroboros 1.0.3, Tongues 1.1.2, DownmixCheck 1.0.6, Hollow 1.0.3, Loudmark 1.0.3, Masonry 1.1.4, Matterize 1.1.1, Pan71 1.0.4, QuickSolo71 1.0.2, Upmix71 1.2.2, Warband 1.3.2.

### Matterize 1.1.0 (2026-11-06, not built or auditioned yet)
- **Preset sigils** (a trial, Matterize only): the preset bar shows a small sigil, a pattern on a ring of 12 nodes drawn from the preset's name (a hub, three to seven spokes and a few chords, plus a hollow start node), and the preset menu shows one beside every name. The same name always draws the same sigil, so your own saved presets get one too. It takes 28 px from the bar's name area (names up to about 18 characters still fit). Sound unchanged.
- New kit header `SkSigil.h` (plain C++, `sk::sigil::fromName`); test `Common/Source/SummonerKit/tests/sigil_test.cpp` (repeatable, all valid over 20 000 names, all 20 Matterize presets differ). No other plugin uses it, so no other version changes.

### Inferno 1.2.0 (2026-11-06, not built or auditioned yet)
- **Spell** (new third Mode, with Descent and Abyss): you draw the route. The map's new **SPELL** view shows the input, the nine circles and the output on a ring; tap a node, then another, to draw (or erase) a line. A circle with two lines in sums them (scaled by 1/sqrt n), two lines out feed both, and Depth still opens the circles in order. A loop runs as feedback (one sample late, halved, soft-limited); nothing wired to the output passes dry. In Descent or Abyss the view shows the wiring that mode implies, and **EDIT AS SPELL** copies it into Spell. With the default wiring Spell is bit-identical to Descent (offline test).
- **Modulation** (new **MOD** page and map view): eight slots, each a source (LFO 1, LFO 2, Env, Rand, Beat, Hit) to a target (Depth, Torment, Mix, Output, Levels) with an amount of -100 to +100 % (100 % moves a target by half its range). Draw them on the MOD view (tap a source, then a target) and set the amounts on the page. Two LFO rates. Evaluated on the engine's 32-sample tick, so offline renders match.
- The wiring and the routings are ordinary parameters (a bitmask per circle; source, target and amount per slot), so presets, undo and automation work. 10 new presets: Fireball, Hex of Hoarding, Siren's Call, Echo Loop, Twin Pits, Full Coven (Spell), Slow Descent, Restless Pit, Plunge on the Beat, Wrath Answers (modulation).
- Old sessions: Descent presets are bit-identical to 1.1.0 (offline test, all 15). The first block of an Abyss preset no longer fades in from a short mode-change duck (a start-up fix; levels equal to within 0.4 %).
- Italian (Classic) and English (Grimoire) text for all of it; the map views, hints and the MOD page labels follow the style.

### Inferno 1.1.0 (2026-11-06, not built or auditioned yet)
- **Tempo Sync** (new, DESCENT page; Free, 1/2, 1/4, 1/8, 1/16): Greed's gate closes and opens on the host beat (with its burst), Violence's stutter steps once per division, and Fraud's glitches start on division boundaries and repeat that whole division (2 to 3 times). Free keeps the old random timing, so old sessions sound the same. New parameter, so presets and sessions still load.
- **Oversampling**: Wrath's fuzz and clipper and Violence's ring modulator and clipper run at 2x (4th-order low-pass), so their harmonics no longer fold back. Offline: a 9 kHz tone at 44.1 kHz through Wrath leaves its 900 Hz alias 17 dB lower (-28 to -45 dB). Wrath's bit-crush stays at the host rate on purpose. About 4 % of one core at 48 kHz (was 3.7 %).
- **Output** is smoothed (no steps when automated).

### Inferno 1.0.0 (2026-11-06, not built or auditioned yet)
- New plugin (free, Batch III, Codex frame): nine circles of processing (Limbo, Lust, Gluttony, Greed, Wrath, Heresy, Violence, Fraud, Treachery). **Descent** stacks them as you go down (Depth 0 to 9), **Abyss** runs all nine side by side with Depth tilting the blend from shallow to deep. Torment, Fall Time, Mix, Output, Ceiling, an on/off and a Level per circle, 20 presets. Details in `docs/BATCH3_PLUGINS.md`.
- **Languages**: Grimoire is English, Classic is Italian (labels, choices, tabs, headings, buttons, preset names, help, the map), switching with the style.
- Kit (`SkUI.h`, opt-in, no other plugin changes): `skc::translate` text hook and `Emblem::circles`. Plugins that leave the hook null paint exactly as before, so no other version is bumped.
- Offline test (`retired/Inferno/tests/t_inf.cpp`): every preset and each circle alone in both modes finite, peaks under 1, seeds repeat; about 3.7 % of one core at 48 kHz with all nine running (9 % at 96 kHz). The editor could not be compiled here (no JUCE): the first CI build is its first compile.

### Sporedom 1.0.0 (2026-11-06, not built or auditioned yet)
- New cantrip (free): a village of mushroom folk that grows only while audio plays; its buildings are the effect chain. Full village (35 buildings, 21 folk) after about an hour of audio at Growth 100% (25-400%); silence and audio under -58 dB never move it; **Pause Village** freezes everything that changes the sound (bit-identical parameters), the folk keep strolling on screen.
- Simulation (`SporedomSim.h`, deterministic, no allocation): prosperity, jobs, needs, moods, chemistry-based friends and rivals, seasons (Season Length 1-30 min of audio), storms from loud peaks (a building is damaged, builders repair it, nothing is lost), an autumn festival. The village is saved with the session (layout-independent text) and restored on load; a hostile or damaged save is refused or sanitised.
- Sound (`SporedomDsp.h`): mill tape wobble, farm filter and tremolo, bakery warmth, forge crunch on attacks, market width and chatter, season and mood tone; well echo, tavern room, chapel reverb; **Folk** (farmers play slow grains of your sound, builders tap); Mix, Mood Lean, Level Guard. A new village leaves the sound alone (dry path matched to the chain's 6 ms; Mix 0 is the input exactly).
- Picture (`SporedomArt.h`, plain C++, 448 x 252): three depth layers of buildings, eight crops, a market, the mycelium threads underneath carrying pulses of the sound, seasons that blend, night, storms, a festival.
- Kit (opt-in): `Scene` has a second constructor for its own pixel size and frame rate (`Scene (proc, w, h, fps)`); cantrips using the old constructor are unchanged.
- Offline tests (`plugins/cantrips/Sporedom/tests/`): sim (60 min to the full village, audio-only progress, determinism, save / restore, 12 h stability, storms, seasons, speed), audio chain and engine (every building alone, Pause, a full session within 0.6 dB of the input and under the ceiling, cosy vs gloomy, no clicks while buildings open and seasons turn, rates 44.1-192 kHz, extreme settings), art (renders frames to PPM, deterministic, 1.6 ms per frame, hostile views). Full village about 4% of a core; the picture about 3% at 20 fps.

### Sieve 1.1.0 (2026-11-06, not built or auditioned yet)
- **Mud reads the spectral envelope** (the loudest pair of bins in each band, the band widened to at least 200 Hz, the tilt taken out first) instead of the band average, and empty bands above a low-passed source are no longer a reference. A sparse harmonic series no longer looks like bumps, so the cut could be made stronger (1.5x). Offline test: clean 130 Hz comb 2.8 -> 0.2 dB off its harmonics, 220 Hz comb 2.7 -> 0.8, a comb that stops at 5.2 kHz 2.8 -> 0.6, a 180 Hz note over a bed 1.4 -> 0.4; the 9 dB hump at Clean 80% 2.0 -> 3.2 dB down, the same hump on a harmonic voice 0.7 -> 2.2 dB; pink noise unchanged (0.04 dB). A narrow resonance that spills over a band edge is now also seen by Mud (18 dB ringing at 3.2 kHz: 3.4 -> 6.3 dB down, the bands beside it 0.2 dB).
- Fix: switching Hear Removed with Heat on clicked (Heat started or stopped at the halfway point of the fade: 40x the steady signal's second difference, now 0.6-0.9x).

### Behemoth 1.1.1 (2026-11-06, not built or auditioned yet)
- Fix: after a sample-rate change (same settings) the Floor filters stayed tuned to the old rate (48 -> 96 kHz: Floor an octave low, output up to 0.28 off a fresh engine; now identical).
- Fix: Range, Floor, Low Fold and Phase jumped in one step and clicked (100-1200x the steady second difference of the added note); they now glide like the levels (8 ms; 1-9x). Settings that don't move sound the same as 1.1.0 (bit-identical renders).

### Sieve 1.0.0 (2026-11-06, pushed; not built or auditioned yet)
- New cantrip (free): an automatic many-band cleaner. A 75%-overlap STFT (2048 samples; 4096 / 8192 above 56 / 112 kHz) with real per-bin gains, so it cannot phase; mid / side with one gain, so the image does not move. With every control at zero it is the input delayed by 2047 samples (+ the limiter), exact to rounding.
- **Clean** (mud: 24 bands against the 40th percentile of the bands 4-8 away, tilt removed by the median pairwise slope; harshness: each bin against the local average power), **Punch** (per band rise / fall against its slow average), **Presence** (1-4 kHz, scaled by how much was cleaned), **Heat** (the removed material, 150 Hz-7 kHz, saturated to its own level and added back), **Mono Below**, **Narrow**, **Max Cut**, **Sensitivity**, **Speed**, **Match Loudness** (A-weighted, 0.4 s), **Hear Removed**.
- Offline test (`plugins/cantrips/Sieve/tests/`): neutral exact, a 9 dB hump 2 dB down and a ringing 18 dB resonance 3.4 dB down with the bands next to them unchanged, pink noise within 0.04 dB, Mono Below 79 dB on the side at 60 Hz, loudness within 0.2 dB, no NaN on every preset / rate / extreme setting / DC / Nyquist, bit-identical repeats, ASan / UBSan clean, about 1.4% of a core.
- Known limit: at 23 Hz per bin the bands under 400 Hz hold only a few bins, so a perfectly clean harmonic series (no noise between the harmonics) can lose up to about 3 dB on a few harmonics at the default settings. Real material is less extreme. Tune by ear with Hear Removed.

### Behemoth 1.1.0 (2026-11-06, pushed; not built or auditioned yet)
- **Level Lock no longer distorts the added notes.** It followed single samples, so its gain moved inside one cycle of a 30 Hz note (at 70% the added note was only 13 dB above its own distortion, at 100% 3 dB). It now follows ~30 ms envelopes of the dry and the added notes: 42 dB clean at 70%, 28 dB at 100%, 68 dB at 0%. The lock is a little more conservative (it assumes the notes can peak together).
- **Low Fold** (new, 70%): a sub that would land under the Floor (a 48 Hz kick, a bass E) fades out smoothly and its weight moves to the octave up and a new fifth (3/2, exact, from the same phase), which can be heard.
- **Grit is per note** (each note saturated on its own, scaled to its own level) instead of on the sum, so it no longer makes intermodulation between the notes.
- Measured and left alone: the sub reaches half level about one quarter of its own cycle plus ~8 ms after an onset (11 ms + 8 ms for a 45 Hz source). That is physical for a 22 Hz note, and delaying the dry would not fix it, so there is no delay compensation.
- New parameter (Low Fold) in the Notes page; old sessions open and sound the same except for the lock and grit changes above.

### Behemoth 1.0.0 (2026-11-06, pushed; not built or auditioned yet)
- New cantrip (free): weight for any sound, made from the sound itself. The low band (a low-pass that follows the pitch) becomes an analytic signal (IIR Hilbert pair, ~12 kHz); the added notes are its phase divided or multiplied: **Sub** (-1 oct, half-angle with sign tracking), **Deep** (-2 oct), **Octave Up**, **Bite** (3rd harmonic), so they stay locked in pitch, level and shape with no oscillator, pitch detector or divider. **Grit** (level-scaled saturation), **Range** (highest pitch followed), **Floor**, **Gate**, **Phase**, **Level Lock** (only the added notes are held back so dry + added never passes the dry's own recent peak), **Weight Only**.
- Offline test (`plugins/cantrips/Behemoth/tests/`): added notes 45-60 dB clean on steady sines, sub tracks a 30-150 Hz sweep, an 808 and a vibrato voice to within about 1%, Weight 0 = dry delayed by the latency, bit-identical repeats, all presets and 44.1-192 kHz, extreme settings, DC, Nyquist and silence without NaN; CPU under 1% of a core. 11 presets.

### Gauntlet 1.3.2 (2026-11-05, pushed; not built or auditioned yet)
- Idle view: four stale "PERFECT" popups no longer show before the first audio block; "waiting for audio" has a dark backing so the Lorenz trail does not cross it.

### Beastiary 1.2.3, Siegecraft 1.9.1, Haunt 1.1.2, Incant 1.1.2, Hearth 1.1.2, Weathercaller 1.2.2, Gauntlet 1.3.1, Castbound 1.1.2, Leviathan 1.3.2, Loot 1.0.2, Lich 1.5.2, Portal 1.2.2, Descent 1.2.1, Legion 2.3.1 (2026-11-05, pushed; not built or auditioned yet)
- Kit tab strip (`SkUI.h`): tab names are fitted inside their own cell (5 px margin; 2 px for the 7-8 tab rows) so long names (SOUNDS, CAMPAIGN, UNLOCKS) no longer touch the next tab. Names that already fit look the same.
- Siegecraft: the empty-bank help text is shorter so it is no longer cut off with "...".
- Descent: a dark panel behind the start-screen intro so the torch glow does not wash it out.

### Gauntlet 1.3.0, Descent 1.2.0 (2026-11-05, pushed; not built or auditioned yet)
Reworks from `docs/REWORK_GAUNTLET_DESCENT.md`. Parameters were removed and renamed (nothing has shipped, so MINOR); old Gauntlet sessions do not map onto the new lanes, old Descent sessions open but write rite Levels on first open.
- **Gauntlet**: a rhythm run on your own track. Four lanes (Wisp, Well, Brazier, Bones) fed by hit detection per band, lookahead delay reported as latency (or Prediction), strike with D F J K or the mouse; Familiar autoplayer on by default; four takes recorded against song position and replayed so renders match; streak and Fury tiers, the Fall, 8-bar rounds with trials and perks, score and stars, the ??? Rune as a boss. Removed: slot1..4, the four minigames. Offline: onsets within 10 ms, no doubles, latency exact, takes byte-identical.
- **Descent**: the enemies are mix problems. Eight curses (Boom, Mud, Harsh, Dull, Flat, Spiky, Narrow, Gated) are real effects on your track; the Ear measures output against the clean input and damage is how well you cure them. Intent one bar ahead, Resolve and Invoke, parry, boss phases, per-slot rite Levels (III adds a second voice), Curse Level and Quiet Fights, curses off in offline renders. Act I is the run; Acts II and III open as deeper descents. Saves are D2/M2 (D1/M1 still load). Offline: Cultist win rate 11.6% (simple bot); about half of fights end in an escape, to tune by ear.
- **New look**: amber ink blooms, Lorenz trails, marbled ground, thin monospace HUD (reference images), Descent keeps its sprites.
- **Kit (opt-in)**: new `SkInk.h`; `SkProcessor` saves an engine's `saveExtra()/loadExtra()` state (Gauntlet's takes). Other plugins unchanged.
- Untested: JUCE builds (none done), onset quality on real mixes, loudness (Familiar runs hot), curse strength, escape rate.

### Legion 2.3.0, Siegecraft 1.9.0 (2026-11-04, pushed; not built or auditioned yet)
- **Build From Input** (new, on by default; SOUNDS tab): both now listen to their track and build their banks from what they hear, live. The input is cut into hits, voices and textures, and each bank bends them toward what it is for. Legion: footsteps, mail, steel, drums, soldiers' voices, horns, camp life, and the beds (fire, talk, beasts, air). Siegecraft: steel, arrows in flight, impacts, hooves, siege booms, voices, drums, horns, the crowd's roar. Empty slots fill first; the takes keep being renewed as you play. **Loaded sounds always come first** and are never touched. Turn it off for loaded sounds only (the built takes are then silent).
- SOUNDS tab: built slots show as "from input" (steel); dropping or choosing a file takes them like an empty tile. Legion's footer shows INPUT (level, how many built) where CEILING was; Siegecraft's sound strip shows built slots paler and counts them. With nothing loaded the field says LISTENING.
- The built takes are saved with the session like loaded ones (so a session reopens with them).
- Kit (opt-in): new `SkForge.h` (plain C++; 8 s ring, onset detection, recipes, forging at three times real time a sample at a time, no threads, no allocation in process); `SkBank` `setForged()`. Other plugins unchanged.
- Old sessions with every bank loaded sound the same (Legion bit-identical in the offline test; Siegecraft's levels identical to 1.8.1). An old session with empty banks now fills them if its track has audio.
- Offline tests: a stand-in performance (thuds, clashes, a pitched voice, noise) with nothing loaded fills 26 of Legion's 28 slots and 23 of Siegecraft's 24 in 40 s; takes finite; loaded sounds untouched; off = silent; the same input and seed repeat. Not yet heard with real recordings.

### Legion 2.2.0 (2026-11-04, pushed; not built or auditioned yet)
- **Campaign** (the SCENE tab is now CAMPAIGN): **Campaign** Off / Patrol (mostly road and camp, now and then an alarm or an ambush) / Pursuit (hunted: ambush, battle, rout, a raid on the camp) / Siege (long camps and assaults) / Invasion (march, win, march on, Triumphant). Legion plans the legs from the seed (NEW ARMY rolls another campaign): each leg a scene with its own mood and the foe from its own side (Foe Bearing plus up to 52 degrees either way), scaled to **Campaign Length** (2 to 60 min; a short one keeps one whole turn of the story, squeezed, and the foe comes faster to fit its leg).
- **Campaign Clock**: Host Timeline (the song position picks the moment, so the same bar is always the same moment and bounces match; move the cursor to hear a moment) or Free Run. **Travel**: on the march the campaign moves on to new places (a road map of plausible neighbours: field, forest, pass, bridge, streets, swamp, snow...), starting from Environment.
- Choosing a Scene by hand takes over until the campaign's next leg.
- Field: the campaign as a strip of coloured legs along the bottom (tick marks where the place changes), a playhead, the time, and "SCENE TAKEN BY HAND". The walk / tide box moved to the top right.
- A Battle right after an Ambush keeps the foe where it is engaged (it no longer swings round to Foe Bearing).
- Old sessions sound the same (Campaign Off; bit-identical in the offline test). Presets: Campaign: Patrol, Campaign: Pursuit, Campaign: Siege, Campaign: Invasion.
- Offline test: every arc for 3 minutes, the host timeline starting at 100 s, a hand-chosen scene, campaign seeds repeat.

### Legion 2.1.0 (2026-11-04, pushed; not built or auditioned yet)
- **Camp** is a real camp now: over Change Time the soldiers leave their formation and settle round you (3 to 24 m), talk instead of shout, and play your **Camp** sounds now and then (new bank, 4 slots: tents, hammering, cooking, a horse); leaving camp they fall back in and a horn sounds. An Ambush strikes the camp fast.
- **Beds** (new bank, 4 slots, loops): **fire** (just ahead of you, a little left), **talk** (all around), **beasts** (behind you, right) in camp, and **air** in every scene, under everything. Each bed is two overlapping takes of your sound from random places, crossfaded (equal power), so a few seconds play endlessly without an audible loop. New levels on MIX: **Camp Sounds**, **Camp Beds**, **Ambience**.
- Field: in camp night falls, tents go up round you, the fire flickers where you hear it, the horses stand behind; the status line says MAKING CAMP / STRIKING CAMP.
- Kit (opt-in): `SkBank` `BankDef::tileNames` names a bank's empty tiles ("+ fire") instead of "+"; banks without it draw as before (no bumps).
- Old sessions sound the same (bit-identical in the offline test; their Camp and Beds banks are empty). Presets: Night Camp, Camp in the Pass.

### Legion 2.0.0 (2026-11-04, pushed; not built or auditioned yet)
- **The foe**: a second army of up to 16 bodies (**Foe Soldiers** 0 to 500, **Foe Bearing**, **Foe Distance**, **Approach Time**, **Foe Mood**, **Foe Voice**: your sounds transposed and a little harsher). Your army stays up to 32 bodies.
- **Scene** (new SCENE tab): March, Alert (the foe shows itself, the army tightens), Ambush (it springs out of a flank, close), Battle (it crosses the field, runs the last third with a horn and a chant, and the lines meet: the front ranks fight), Aftermath (it falls back), Rout (you flee, it chases at your pace), Camp (the army halts). **Change Time**: moods, pace and tone slide between scenes instead of snapping. Scene is a parameter, so automation tells a story.
- **New field, heading-up**: the way the army marches is up, you stand low on the field, and the ground scrolls by at the army's pace with each environment's own scenery (road, trees, rocks and cliff walls, houses, paving and walls, pillars, pools and reeds, snow, dunes, a bridge over water). Linear metres that zoom to fit both armies, labelled distance rings, the speakers as a small compass round you. The foe in crimson, with a wedge showing where you hear it from and a label (how many, how far, which o'clock, what it is doing); sparks where the lines meet; streaks behind anything on the move; dust behind the march. Removed the charge chevrons, the onset ring and the chant ring (the status line says CHANTING). Drag the foe's banner to place it (Alert, Battle).
- Tabs: ARMY, SCENE, FOE, MARCH, WALK, MIX, SOUNDS, OUTPUT. Weight, Pitch Spread and Variation moved to SOUNDS.
- Kit (opt-in): the war-table frame takes up to 8 tabs (`maxTabs`), squeezing tab names only when a tab is under 46 px wide; six-tab plugins draw exactly as before (no bumps).
- Old sessions and presets sound the same (bit-identical in the offline test: the default scene is March, which brings no foe). 5 new presets: Foe on the Ridge, Battle Line, Ambushed in the Forest, Rout, After the Battle.
- Offline test: every scene, a 64 s story through all of them, foe 0 / 500 / behind, CPU with denormals flushed (as in the plugin).

### All plugins: PATCH bump for metadata (2026-11-04, pushed; not built yet)
- Sound and behaviour unchanged. Every plugin now declares two or three VST3 categories (main one first: the folder Cubase, Studio One, Bitwig and REAPER file it under) and a one-line description (`Common/descriptions.cmake`, JUCE `DESCRIPTION`). `summoner_add_plugin` takes `"A|B"` categories. New `docs/DAW_SETUP.md` (per-host notes, the category table) and `docs/reaper-fxtags-audio-summoner.ini` (optional REAPER categories). New versions: Beastiary 1.2.2, Haunt 1.1.1, Hearth 1.1.1, Incant 1.1.1, Siegecraft 1.8.1, Weathercaller 1.2.1, Castbound 1.1.1, Gauntlet 1.2.1, Leviathan 1.3.1, Lich 1.5.1, Loot 1.0.1, Portal 1.2.1, Descent 1.1.1, Legion 1.5.1, Bonecrawl 1.5.2, Bramble 1.0.2, Gnomicide 1.2.2, GoblinGate 1.1.2, ItsComing 1.1.3, Mimic 1.5.3, Polymorph 1.7.2, SirLongbody 1.2.2, Congregation 1.1.1, Corruption 1.1.1, Farcall 1.1.2, Grindstone 1.0.2, Ono 1.1.2, Ouroboros 1.0.2, Tongues 1.1.1, DownmixCheck 1.0.4, Hollow 1.0.2, Loudmark 1.0.2, Masonry 1.1.2, Matterize 1.0.1, Pan71 1.0.2, QuickSolo71 1.0.1, Upmix71 1.2.1, Warband 1.3.1.

### Masonry 1.1.1, Pan71 1.0.1, Hollow 1.0.1, DownmixCheck 1.0.3, Loudmark 1.0.1 (2026-11-04, pushed; not built or auditioned yet)
- Code only, same sound and behaviour: the shared leylineing of the own-code standalones moved into the kit (opt-in). `SkOutStage.h` (plain C++, offline-tested bit-identical to the old per-plugin loop) does the Mix law, output trim, 7.1 / 5.1 / headphone-preview output for Masonry, Pan71 and Hollow; `SkStandalone.h` does the bus check, host transport, state save / load, the one-step undo for the room link, and `SK_STANDALONE_ENTRY` (defines `createPluginFilter()`). Downmix Check and Loudmark use the state helpers and the entry macro. About 280 lines removed.

### Hollow 1.0.0, Masonry 1.1.0 (2026-11-04, pushed; not built or auditioned yet)
- **Hollow** (new, free): geometry-driven late-reverb tail, the companion of Masonry (wet-only, 2-in / 8-out). Decay per band (low / mid / high) comes from the room size and wall materials (Eyring, with air absorption). A 16-line network split into x / y / z axis groups, velvet-noise decorrelated 7.1 outputs. **Coupled room**: a second chamber (size, material, decay, doorway) gives a double-slope decay. **Openings**: Openness dries the room and fades in an exterior tail (Courtyard, Canyon, Forest, Open air), with a slew so automation never clicks. **Anisotropy**: decay differs per axis, so a corridor rings front to back. **Occupancy**: people and furniture absorb. Energy-decay-curve display, 14 presets, Onset hand-off from Masonry's early reflections.
- **Masonry 1.1.0**: SAVE ROOM, LOAD ROOM and USE LAST ROOM share a `.room` file (and a `LastRoom.room` in the user's Audio Summoner app-data folder) with Hollow. Sound and presets unchanged.

### Pan71 1.0.0 (2026-11-04, pushed; not built or auditioned yet)
- New (free): angle-based 7.1 panner (mono or stereo in, 7.1 out). Drag the source on a top-down field of the speakers; Spread, Focus and Width shape the image; Distance adds level roll-off, air absorption and optional delay with Doppler; motion modes Line, Orbit, Figure-8, Wander and Sweep, free or tempo-synced; Dry/Mix, output trim and headphone preview. 14 presets.

### Masonry 1.0.0 (2026-11-03, pushed; not built or auditioned yet)
- New (free): early reflections and slapback from room geometry. ROOM mode: a shoebox room (size, source and listener positions, a material per surface), up to 64 image-source reflections (order 3) shown on an echogram you can drag, each panned to the 7.1 speaker it arrives from; Fade-out, Reflect, Diffuse and Seed; a moving source (Line, Orbit, Figure-8, Path, with optional Doppler) whose reflections glide. SLAPBACK mode: one wall and one echo (distance or tempo-synced), repeats, tone, width and an optional second wall. Wet engine with Mix; stereo in, 7.1 out.

### Masonry 1.1.1, Pan71 1.0.1 (2026-11-04, pushed; not built or auditioned yet)
- Masonry: the surface legend above the echogram no longer prints over the DIRECT label. Masonry and Pan71: the credit line no longer sits under the Headphone Preview switch.

### Bonecrawl 1.5.2, Bramble 1.0.2, Gnomicide 1.2.2, ItsComing 1.1.3, Polymorph 1.7.3, Mimic 1.5.3, GoblinGate 1.1.2, SirLongbody 1.2.2 (2026-11-04, pushed; not built or auditioned yet)
- Kit `PresetChip` (SkCantrip.h): a preset name too long for the chip is drawn at half size instead of being cut ("APPRENTIC.", "GARDEN SH."). Names that already fit look the same.

### DownmixCheck 1.0.3, Polymorph 1.7.2 (2026-11-04, pushed; not built or auditioned yet)
- **DownmixCheck 1.0.3**: layout fixes from a rendered screenshot: input-level footer no longer overprints the dB numbers; the LFE switches no longer run into the gain-reduction readout; "PHASE COLLAPSE" fits; undo/redo no longer collide with the style switch; disabled coefficient knobs are a little brighter.
- **Polymorph 1.7.2**: species legend no longer runs into itself (no bullet; herd shown by an underline); MENAGERIE / VOCALIZE labels no longer clipped.

### DownmixCheck 1.0.2 (2026-11-03, pushed; not built or auditioned yet)
- Fix: the plugin did not link (missing `createPluginFilter`).

### DownmixCheck 1.0.1 (2026-11-03, pushed; not built or auditioned yet)
- Fix: the first CI build failed (`removeFromTop` on a const rectangle in the analysis readouts).

### DownmixCheck 1.0.0 (2026-11-03, pushed; not built or auditioned yet)
- New (free): 7.1 in/out downmix checker. Listen to the 7.1, 5.1, stereo or mono fold (ITU, loud surrounds, Dolby style or custom coefficients) with level loss, correlation, mono-collapse and fold-peak analysis, flag lights for phase collapse, mono loss, clip risk and LFE lost, and an LFE Guard (bass management, 120 Hz low-pass, ceiling limiter, polarity, mute, fold-LFE, normalise, trim). About 1 ms latency.

### Loudmark 1.0.0 (2026-11-03, pushed; not built or auditioned yet)
- New (free): BS.1770-4 / EBU R128 loudness meter and auto-matcher for mono, stereo, 5.1 and 7.1: momentary, short-term, integrated, LRA and true peak; specs EBU R128, ATSC A/85, Console/TV game, Handheld/mobile, Streaming and Custom; modes Meter, Match (measure a pass, then one exact gain plus true-peak limiter) and Ride (slow gain rider). Pass / over / under badge. About 3 ms latency.

### Upmix71 1.2.0 (2026-11-03, pushed; not built or auditioned yet)
- New **Ambience Bed** mode (UPMIX / AMBIENCE BED switch on the sound field; parameter `mode`, default Upmix, so old sessions and presets are unchanged): a seeded, drifting, decorrelated 7.1 bed (`BedDsp.h`) with Side and Rear level and width, Drift and Rate, Dark and Seed; Front, Centre, LFE, Ceiling, Master, Mono Source and the preview and solos are shared. 4 new presets (Bed: Rain, Forest Wind, Crowd, Cave); the mode switch fades over 10 ms.

### Farcall 1.1.1 (2026-11-03, pushed; not built or auditioned yet)
- ARM INPUT and PERFORM removed. New **SWEEP** button: the bell travels out to the far end and back over six seconds so you can hear the distance (it plays a dropped sound too). PLAY SOUND moved to the settings.
- The corner stands further from you and its arms are short, so it clears both you and the bell (the bell's nearest position is further out again). The dotted line is now a solid line from you to the corner's edge, where the bent sound arrives from, brighter and thicker with the level, with a faint line on to the bell.

### ONO 1.1.1 (2026-11-03, pushed; not built or auditioned yet)
- Fix: the takes, their lengths and the creature name overlapped the bottom three creature sigils. The ten sigils now stand on 300 degrees of the ring (the bottom is clear) and the takes sit in two rows of four.

### Cantrips feedback pass (2026-11-03: Corruption, Congregation, ONO, Tongues, Farcall 1.1.0; all other cantrips and rites patched; not built or auditioned yet)
- **All cantrips and rites (kit)**: Headphones and LFE send are gone from the settings drawers (`SkCantrip.h`, `SkRite.h`); the parameters remain, so old sessions open. Patch bump for every cantrip and for Grindstone and Ouroboros.
- **Congregation 1.1.0**: **Follow** (new, settings): the congregation sounds only when your track does and swells with it (the opposite of Hush; a loop render ignores it). A **Loop** button in the settings cycles 8, 16, 32 and 64 s (the old slider row did not change it in use).
- **Corruption 1.1.0**: ARM INPUT and PERFORM removed from the bottom row (a dropped file still plays; **PLAY SOUND** and LOAD FILE are in the settings). **Hunger rebuilt**: the sub synth is gone; the sound is dragged two octaves down into a three-layer many-throated growl with a slow-moving three-formant throat, a rough growl in the amplitude, a slow breath, dark drive and a long black room, and the clean sound turns dull and far.
- **Farcall 1.1.0**: **Air** is much stronger (linear in the dial, about -11 dB at 5 kHz at 45 m with 50%, a dull thud at 100%). **Amount** builds slowly (ease-in curve, higher open cutoffs, smaller starting losses). Two new barriers: **Glass** (lows lost, thin highs ring, a window pane with a shine on the field) and **Pipe** (hollow, tinny, a metallic comb ring, a tube on the field). The Wall and Corner now stand at least 40 px from you and short of the bell (the corner no longer sits on the origin), and the bell's nearest position is a little further out. The rendered take set is unchanged (the dial as it is now covers Glass and Pipe).
- **ONO 1.1.0**: presets no longer change **Source** (kit: optional `Traits::kKeepParam`). **Your Voice** now follows the sound type: it draws the loudness (attack, sustain, release; short sounds get a punch and a noise burst), the pitch gesture (full strength, a little of your intonation), the voicing, a 30% vowel colour, and the length (a Hit is short, a Spawn is long). **Pitch Spread** reaches 12 semitones each way (it was 4.5) and takes also differ in throat; **Pitch** also moves the throat size; **Body** is 1.7x stronger and creatures without a body (Undead, Goblin, Wraith...) get one.
- **Tongues 1.1.0**: **Breath** replaced by **Chirp**: every syllable becomes a short pitched blip on its own pentatonic note with a gap after it (an Animalese-style babble), vowels held. New language **Critter** (tiny, bright, bubbly). Speech no longer has a breath control (the noise is fixed low). 5 new presets (Critter Chatter, Village Gossip, Tiny Elder, Goblin Blips, Orc Barks); presets that set Breath no longer do.
- Offline tests (scratchpad, not committed): all voice engines and DSPs render with no NaN.

### Tongues 1.0.1 (2026-11-02, pushed; not built or auditioned yet)
- Fix: the editor header used `wantsAudio` without including `SkRiteSound.h` (first CI build failed).

### Farcall 1.0.1 (2026-11-02, pushed; not built or auditioned yet)
- Fix: the first CI build failed on `juce::jmax` with a brace list in the editor; now a three-argument call. Other plugins from the last commit have not been built yet.

### Grindstone 1.0.0, Tongues 1.0.0, Ouroboros 1.0.0, Farcall 1.0.0 (2026-11-02, pushed; not built or auditioned yet)
- **Four new free plugins in Cantrips II (Rites frame)**, plus a new opt-in kit header, `SkRiteSound.h` (`SoundBox`: load / forget / thumbnail of "your sound"; `TakeSet`: a background render of a set of files that follows the sound and the settings, with the chip's keep-or-delete handling). Nothing existing changed.
- **Grindstone**: walk through a stored sound with your hand. A granular scrubber: Hann grains of the Slice length (10 to 400 ms) a quarter-window apart, each centred on the playhead and read at the Pitch ratio, so moving at exactly the sound's own speed gives back the recording sample for sample (tested: relative error 0.0000), standing still repeats the slice (with a little jitter so it shimmers instead of buzzing) and any other speed or direction reads the slice you are on. Pitch (+/-24 st) is independent of speed. **Moths** turn the slice into a drone: up to 12 extra streams, each with long soft grains, its own slow wander through the sound (Wander, up to 1.5 s each way), a small detune, a place in the stereo field and a slow breath. Run is a motor (Speed -200 to 200%; off returns to Position); Glide smooths the playhead. Drag round the ring to move the playhead; the moths hover on the ring where they read. 14 presets. 1 to 3.5% of a core.
- **Tongues**: your voice re-spoken in an invented language, for NPC chatter. Uses ONO's engine (`OnoVoice.h`, included from `../../Ono/Source`; a change there changes both): YIN pitch, loudness and voicing from your speech are kept (your timing; your melody scaled by Lilt), the loudness peaks become syllables with vowels from the language's inventory gliding into each other (Mumble slurs them toward a schwa), and every unvoiced stretch becomes one of the language's consonants (a spectral hump of its own). Six languages (Elvish, Dwarvish, Orcish, Goblin, Draconic, Spirit), each a voice (register, throat, grit, nasality, body, pace). Dials: Size, Pitch, Lilt, Mumble, Rasp, Breath, Variety (how different the takes are); 1 to 8 takes, click to hear, drag out as mono 24-bit WAVs. 14 presets.
- **Ouroboros**: any sound becomes a seamless loop. A coarse correlation search on a decimated copy, then a fine one at full rate, finds the best place to join the tail to the head (Length: whole sound or 1 to 30 s; Start; Match = how widely it hunts), and the join (Seam) fades the head into the tail's continuation with a correlation-adaptive law and level matching; Smear blurs the join in time (zero at both ends, level-held) so it cannot be heard as a join. The same builder runs in slices on the audio thread (audition) and to the end for the file. Tested on tones, noise, drums, chords: exact wrap, level within about 2 dB at the seam. 13 presets.
- **Farcall**: put a sound at a distance, behind a wall, around a corner or under water. Distance (a share of Range, 5 to 1000 m), level, air absorption (Air), the place (Room, Space: Open Field, Forest, Canyon with echoes, Hall, Cave), and a Barrier that fades in and out (Wall: dark and quiet; Corner: dull, off to one side, with reflections and more of the place; Water: very dark, a slow wobble, a low resonance) with Amount. Live on the track and on a stored sound. Renders the set Near, Mid, Far, Wall, Corner, Water and the dial's own setting, optionally level-matched to the original (Match levels) so the game engine does the fading. 13 presets.
- Offline tests (in each plugin's `tests/`): no NaN in any preset or extreme, seeds repeat, CPU well under 5% of a core (Tongues renders a batch in 0.4 to 2 s). The editors could not be compiled here (no JUCE): the first CI build is their first compile.

### Bonecrawl 1.5.0 (2026-11-02, pushed; not built or auditioned yet)
- **Bonecrawl 1.5.0**: New look and automatic play. The room is seen at an angle and lit only by torches, candles and fire, with drifting smoke and a soft glow. Painted figures (not pixels): a hooded cultist, skeletons, hunched fiends and a winged Pit Lord. The cultist fights on their own: fire bolts at range, a ring of fire that leaves the ground burning when crowded, stepping back when hurt, a potion when low, picking up loot and taking the stairs. The stairs sit behind a gate that rises when the floor is cleared. Life and fire orbs, names and health over elites and the boss, item names on the floor. Camp has a fire, a merchant, a chest and an anvil to click. The sound, gear, parameters and saved runs are unchanged. The game (`BonecrawlGame.h`) and the painter (`BonecrawlArt.h`) are plain C++ and were tested offline: every band, boss floors, camp and death, with no NaNs, repeatable with a fixed seed, about 8 ms a frame.

### Siegecraft 1.8.0, Legion 1.5.0 (2026-11-03, pushed; not built or auditioned yet)
- **Drag and drop only**: the listen-to-the-input idea (1.7.0 / 1.4.0) is gone, as asked. Drop sound files on a bank's row to fill its empty tiles, or right on a tile to fill that slot (or click a tile). Removed Siegecraft's Hit Sensitivity and Legion's Capture Sensitivity and the commands behind them; Legion no longer reads its input at all.
- **Opens on the SOUNDS tab when nothing is loaded**, and dragging files over the window (anywhere) switches to the SOUNDS tab.
- **Every play of a sound is its own** (the ONO way: evenly spread pitches plus a little random, different takes): new kit header `SkVary.h` (`sk::Vary`) rolls, each time a sound plays, its pitch (a golden-ratio walk over the **Pitch Spread** so neighbours differ evenly, plus random), where it starts, how long it lasts, how it fades in and out, level, a duller or thinner tone, and (voices, horns, crowd, flight) a slow pitch wobble. New dials **Pitch Spread** and **Variation** in both (Siegecraft: HOST tab; Legion: MIX tab). Strikes (steel, hooves, drums, steps, gear, fighting) keep their attack; sustained sounds (voices, horns, crowd) vary their start and length most.
- Offline tests: Variation 0 vs 100 differ; everything else as before.

### Siegecraft 1.7.0, Legion 1.4.0 (2026-11-03, pushed; not built or auditioned yet)
- **Listen per bank** (removed again in 1.8.0 / 1.5.0): on the SOUNDS tab, click a bank's name (it blinks red) and play things into the input; each sound it hears goes into the bank's next empty slot, and it stops listening when the bank is full (click the name again to stop sooner). Works for every bank in both plugins. `SoundBank` (kit `SkBank.h`) gains `onArm` / `setArmed`.
- **Siegecraft**: removed the Capture Hits toggle (pre-release, so MINOR); Hit Sensitivity stays. **Legion**: gains Capture Sensitivity (the plugin now listens to its input only while a bank is armed); fold-down commands renamed `cmdFoldOn/Off`.
- Offline tests for both: arming a bank fills exactly its slots, then stops.

### Siegecraft 1.6.0, Legion 1.3.0 (2026-11-03, pushed; not built or auditioned yet)
Both are now **bring your own sounds**: no generated sound is left in either. Parameters were removed and renamed (pre-release, so MINOR); old sessions open with defaults and, having no sounds loaded, are silent until you load some.
- **Kit**: adds `SkBank.h` (opt-in): `sk::ui::SoundBank<Proc>`, a page component showing an engine's memory slots in banks; click a tile or drop files on a row to load, click a loaded tile to replace or clear. `SkShout.h` stays in the kit but nothing uses it now.
- **Siegecraft 1.6.0**: removed every synthesised sound (the five starter hits, Forged Steel, the metallic ring, the synthetic voices, drums, horns and army roar, the arrow and shell noise, the blast and thunder rumble, the clamor bed). Sounds now come from nine banks on the new **SOUNDS** tab (24 slots, 3 s each, saved with the session): Steel, Flight, Impacts, Hooves, Siege, Voices, Drums, Horns, Crowd. Arrows and shells play your Flight sounds stretched over the arc (with doppler); the cavalry, siege fire, landings, cries, drums, horns and army roar (now slices of your Crowd sounds) play yours too; Capture Hits records into the Steel bank. A bank with nothing in it is silent, and the map says so until you load something. Removed: Forged Steel, the starter hits and RESTORE STARTER HITS, the map's CLEAR button (clear from the bank). NEW BATTLE moved to the BATTLE page. Battle Flow, Waves, Journey, Tide and the presets are unchanged (Forge of War removed).
- **Legion 1.3.0**: rebuilt as an **army on the march simulator** with you in the middle of it. The input is no longer processed: Legion plays your own sounds from six banks (Footsteps 5, Gear 3, Fighting 4, Voices 4, Drums 2, Horns 2) on the new **SOUNDS** tab. New: **Soldiers** (1 to 500, each of up to 32 bodies stands for several), **Speed** (steps a minute, or one a beat with Step to Tempo), **Fighting** (walking to melee), **Mood** (Calm, Weary, Grim, Eager, Fierce, Triumphant, Panicked: tightness, pitch, tone, tempo, shouting, chanting), **Environment** (Open Field, Forest, Mountain Pass, Courtyard, Stone Streets, Great Hall, Swamp, Snowfield, Desert, Bridge: ground, room, cliffs, air), Footsteps / Armour and Gear / Voices / War Drums / War Horns levels, Environment Amount, and a chant on one sound by everyone. Kept: Ragged (was Chaos), Spread, Formation, Distance, Depth, Frontage, Move Time, Banners and bearings, Wheel, Charge (now running, with a horn and a chant), Journey, Route, Walk, Tide, Ebb, Milling, Weight, Wind, Stereo Width, LFE (now the army's own low end), Fold-down check. Removed: Keep Marching, Battle Cry, Answer, Mail, Plate, Stagger and its order, time and division, Pace, Ground, Ground Bounce, Air, Reverb, Reverb Decay, Cliffs, Cliff Distance, Dry (the environment sets them). The field shows the beat, steps a minute, environment and WALKING / FIGHTING. 24 presets (all new).
- Offline tests (stand-in sounds, every preset, mood and environment, empty engine silent, seeds repeat, all output modes): `plugins/batch1/Siegecraft/tests/t_sgc.cpp`, `plugins/batch3/Legion/tests/t_lgn.cpp`. The editors could not be compiled here (no JUCE): the first CI build is their first compile.

### Siegecraft 1.5.0, Legion 1.2.0 (2026-11-02, pushed; not built or auditioned yet)
"Quite boring": both were spatially right but had nothing human in them and no shape over time. New parameters only (old sessions open; Siegecraft's open with Battle Flow on Waves and the host at its defaults), sound changes, so MINOR.
- **Kit**: adds `SkShout.h` (opt-in, nothing else uses it): `sk::Shout`, a synthetic human shout (roar, effort grunt, death scream, drilled chant, moan, two-syllable command, howl) from a band-limited glottal saw with a growl and jitter plus breath through four formants, with a pitch, vowel and loudness contour per kind; and `sk::polyBlep`.
- **Siegecraft: the host.** New HOST tab (tabs are now BATTLE, HOST, PLACES, MARCH, ARSENAL, OUTPUT):
  - **Battle Cries**: grunts in the Shield Wall's clashes, now and then a death scream, the archers' order before each volley ("loose!"), riders roaring through a charge, war cries in the melee, the wounded moaning out on the field when the fighting dies down. Every voice is its own pitch and size, from its own place, after its time of flight.
  - **Army Roar**: the whole army as one roar from where the fighting is (formant-shaped noise that opens from O to A with Fury), swelling with Fury and bursting at the clash.
  - **War Drums**: the enemy's drummers behind their lines (and yours behind you at the muster), a few drummers per beat never quite together; the pattern and tempo climb with Fury and stop in the lull. **Drums on Tempo** locks them to the host.
  - **War Horns**: the call to arms (theirs, then yours answering), your advance, the charge (cavalry sound it as they go), the clash, and the recall when they fall back; in an endless battle, a call now and then.
  - **Forged Steel**: the Shield Wall's hits are now mostly synthesised, each one different: blade on blade (an inharmonic ring with a beating twin, sometimes a scrape), blade on shield (a wooden thud and a short ring), axe or mace on a shield boss. Lower it to hear more of your captured hits.
- **Siegecraft: Battle Flow.** **Waves** (new default) gives the battle an arc of **Wave Length** (20 to 240 s) that repeats: muster (drums build, horns call and answer), clash (horns, a roar from both sides, every regiment at once), melee, falter, lull (silence but the wounded, then a slow drum before the next muster). **Endless** is the old behaviour (Fury and Swell). The map shows the phase and the drums, horns and roar; the footer shows the phase.
- **Siegecraft presets**: 7 new (The Battle Unfolds, War Drums at Dawn, Horns of the Host, Roar of Ten Thousand, Field of the Wounded, Drummers' Duel, Forge of War); Duel, Aftermath, Endless War, Tournament Melee, Ambush in the Forest, Arena Gladiators set Endless and their own host; others set their drums, horns and roar.
- **Legion: Keep Marching.** The legion goes on stamping by itself at the **Cadence** (40 to 200 steps a minute, or one per beat with Sync to Tempo): your last hit (every new hit on the input replaces it) or, until you play one, a synthesised boot. Patterns: Steady, L-R (left and right foot), Double (double time), Halt (three stamps and a rest), Shout (three stamps and a battle cry). Every copy stamps with its own place, timing, gear and ground.
- **Legion: Battle Cry.** Every copy shouts on your accents (or on the march's accent): **Hu!**, **Ha!**, **Roar**, **Howl** or **Grunt**, each voice its own pitch and size (Weight makes them bigger or smaller), from its own place, after its own reaction time (Chaos), through its own air and reverb.
- **Legion: Answer** (0 to 4 s): every copy repeats you that long after you, so you call and the legion answers (with Sync to Tempo, on whole beats).
- **Legion: every copy has a body.** Chaos now also gives each copy its own resonance (a peak somewhere from 280 Hz to 3.4 kHz), so a big legion stops sounding like one sound flanged.
- **Legion UI**: the MARCH page has Wheel, the Charge, Keep Marching (pattern, Cadence) and the Battle Cry; the banners' bearings are no longer rows (drag the banners on the field; they stay automatable). DRILL gains Answer. The field shows "MARCHING ON YOUR STEP / THE BOOT" with the footfall, and the cry ringing out from the ranks.
- **Legion presets**: 9 new (Legion Marches On, Left, Right, Spartan Chant, Haka, Call and Answer, Drill Sergeant, Roaring Host, Wolf Pack, Double Time Assault).
- Offline tests: `plugins/batch1/Siegecraft/tests/t_sgc.cpp`, `plugins/batch3/Legion/tests/t_lgn.cpp`. The editors could not be compiled here (no JUCE): the first CI build is their first compile.

### ONO 1.0.0 (2026-11-02, pushed; not built or auditioned yet)
- **New free plugin (Cantrip II, Rites frame)**: creature roars, grunts, snarls and breath for games, a different take on what Lich was for. Pick one of 10 creatures (Undead, Troll, Goblin, Orc, Ogre, Demon, Wraith, Beast, Dragon, Gargoyle) and one of 6 sounds (Spawn, Hit, Death, Attack Light, Attack Strong, Idle) and it renders 1 to 8 takes, each a different length and pitch, as mono 24-bit WAVs to drag out. Click a take to hear it; SUMMON renders a fresh batch.
- **Two sources**: Auto Voice (the engine writes the performance from the sound type: pitch, effort, loudness and vowel keyframes with wander) or Your Performance (ARM INPUT or drop a file: your own grunt is analysed and re-spoken, keeping your timing; take lengths are 0.7 to 1.35 of yours).
- **Engine** (new, `OnoVoice.h`, plain C++): WORLD-style source-filter resynthesis. YIN pitch tracking with octave repair, LPC spectral envelope, voicing; the creature re-speaks it with its own pitch contour, a warped envelope (formants scale with throat length, no slowed-down sound), minimum-phase glottal pulses placed pitch-synchronously with fractional timing, jitter, shimmer, period doubling (roar biphonation), vocal fry, growl flutter, chest resonance, nasal colour, noise shaped by the same envelope, and a second lower voice with its own throat for big creatures; tanh saturation scaled by Rasp. No fixed-rate vibrato, nothing bit-crushed.
- Dials: Size, Pitch, Pitch Spread, Length, Rasp, Body; drawer: Takes, Breath, Variation, Output, Ceiling. 16 presets.
- Window: the ten creatures stand on the ring (the chosen one fills the middle, its eye opens and its fur flickers with the sound), a wavy ring shows the live output, six sound chips, eight take cards with waveforms, a spinning arc while it renders.
- Builds: its own "Build ONO" workflow, a box in "Build Cantrips" and a box in "Build several plugins" (all manual).
- Offline tests: all 60 creature/sound pairs, both sources, 8 takes: no NaN, same seed repeats, 0.1 to 2 s to render a batch; tracker exact on clean tones from 70 to 400 Hz. The editor could not be compiled here (no JUCE): the first CI build is its first compile.

### Lich 1.5.0 (2026-11-02, pushed; not built or auditioned yet)
Game features and a new look (step 2 of the Lich rework). Engine tested offline (no NaN in 64 preset renders, both inputs; everything maxed 10 % of a core; with the new settings at their defaults every older preset renders bit-identical to 1.4.0). The editor could not be compiled here (no JUCE in this environment): the first CI build is its first compile.
- **GAME page** (new tab; tabs are now BODY, VOICES, SPELLS, BEYOND, GAME, OUT):
  - **Barks**: Attack (snap up, settle), Pain (a yelp that dips and shakes), Death (a 1-octave dive, throat falls open, rots away; holds until the voice stops), Alert (rise and hold), Taunt (slow wobble). They start when a word follows 0.3 s of silence, or on FIRE BARK; Intensity sets the strength.
  - **Variation**: each new phrase re-rolls pitch (+-1.2 st), throat and growl; the sequence follows the seed (RESEED), and is the same twice with the same seed.
  - **Size** (Small, Medium, Large, Colossal: pitch, throat, ribcage, sub, room size) and **Tier** (Minion, Elite, Boss: sub, the Dead, growl; Boss also doubles, a harmony and a second lower voice) add to the knobs, so presets keep working.
  - **Distance** (quieter by up to 14 dB after Auto Level, duller, more of the room) and **Environment** (Tomb = the original room, Cave, Hall, Forest, Open; the new rooms also send your voice into the room).
  - **Idle**: Breath, Wheeze, Purr, Snore while you are silent (fades in after 0.35 s of silence, ducks the moment you speak); runs through the throat, chest and rasp; Idle Level.
  - Nine "Game:" presets (Minion Attack, Elite Pain, Boss Death, Colossal Roar, Cave Troll Snoring, Crypt Breather, Distant Banshee Alert, Gremlin Taunt, Cat-Thing Purr).
- **Look**: a woodcut in black ink and one vermilion (both styles): a cowled figure with a burning eye between hatched hills in a halo of runes, replacing the skull, circle and candles. Twelve creature heads, fur that bristles with growl, the Dead as rings of runes, rot thins the fur and chips the halo, Distance walks the figure up the valley, Environment draws the cave, hall, forest or sun, barks make it rear up. New emblem: the eye.
- New parameters appended (`vary`, `bark`, `barkAmt`, `size`, `tier`, `distance`, `env`, `idle`, `idleLvl`); old sessions open unchanged.
- Kit: the editor tab strip takes up to 6 tabs (was 5); other plugins are unaffected.

### Lich 1.4.0 (2026-11-02, pushed; not built or auditioned yet)
Engine rebuild (step 1 of the Lich rework; UI and game features come next). Offline-tested only: no NaN across all creatures and presets in both input modes, same seed repeats, CPU 4 to 11 % of a core at 48 kHz.
- **Pitch and formants**: the voice is tracked pulse by pulse (a mark on every period) and every voice (main, Harmony, Sub, Spirit, Second Voice, the Dead, mouths, growl) re-speaks you from the same marks (PSOLA-style), so shifts stay clean and the copies no longer comb against each other. On a synthetic vowel the old shifter's pitch wobbled by about 90 cents; the new one stays under 4. Pitch now moves the formants 80 % of the way (a lower voice is a bigger creature); Throat resamples the grains, and the 20-band shifter only takes up whatever is left.
- **Fixed latency**: the engine reports 40 ms (plus the limiter), and the dry is delayed to match, so Mix is comb-free. Pre-Whisper still adds 0.4 s on top while it is on.
- **Input** (new, Clean Input page): Voice (default) or Instrument, for things that are not a single voice (plain overlapping grains).
- **Growls** are made in the pulses: Vocal Fry alternates and jitters them, Death Growl alternates them and adds a real octave-down voice, Roar and Gargle add shimmer and jitter. Growl amount follows how loud you are.
- **Creatures** open up as you get louder; their resonances are wider and gentler (15 % less at full level, more when quiet); Throat and creature changes are eased.
- **Ribcage** is now four damped chest resonances instead of two feedback combs (less metallic).
- **Smoothing**: Pitch, Throat, Mix, Output and the effect amounts glide, so knob moves, creature and preset changes no longer click.
- **Possession** now strikes when a syllable starts, not at random moments.
- **Auto Level** range narrowed (-12 to +11 dB) and a little slower.
- New parameter appended (`input`); old sessions open, but presets sound different (cleaner, less comb-like).

### Leviathan 1.3.0 (2026-11-02, pushed; not built or auditioned yet)
- **The creature really answers.** It listens for phrases (a phrase ends when you pause, or after 4 s of playing on), remembers the last one, and replies with it in its voice. New **Answer** (Always, Often, Sometimes, Rarely, On Command): it never leaves more than 2, 4 or 8 phrases unanswered. "Creature Answers" is now **Replies After You** (off: it joins in live). No more missed onsets on pads and quiet playing.
- **CALL IT and CALL A WHALE work with no input**: they use the last phrase (or the last 2.5 s). They also restart a call in progress.
- **Louder, clearer creature**: gentler distance law and a higher far-away filter floor; the Leviathan gains a one-octave-down voice you can hear on small speakers and a working growl (it was almost inaudible).
- **Whale Song rebuilt**: the whale is the last phrase drawn out tape-style (3 s or more) with its pitch gliding up and down, no longer three octaves down and band-passed to nothing. Louder; another whale answers.
- **Encounter** (new page): Lurking (as before), Stalking (it closes in while you play, drifts off in silence) or **World Serpent** (a cycle of Encounter Length: dormant, stirring, rising, surfacing with a roar, coiling, sinking). **Coil**: it circles you, its body trailing round you later and darker. **Surge**: at the surface the water snaps open, the mix ducks, the tail blooms, the roar is louder. The map shows the stage and the surfacing; SUMMON starts a cycle.
- Presets: 9 new (Call and Response, Jormungandr Stirs, The Eye Opens, Coil Closing, World Serpent Surfaces, Black Lake Boat, Sleeping Giant, Choir of the Drowned, Ragnarok Tide), the old creature presets are louder and answer; "Whispers Below" now has the Whispers creature (it had the Deep One). New params only on old sessions: they open with Answer Often, Lurking, Coil 0.
- Offline test: `plugins/batch2/Leviathan/tests/t_lvt.cpp`.

### Corruption 1.0.0, Congregation 1.0.0 (2026-11-02, pushed; not built or auditioned yet)
- **Cantrips II ("Rites")**: two new free plugins in a new vector frame, `SkRite.h`: a ritual circle, sigil dials standing on its ring, no pixels, smooth scaling. Palette and look are set per plugin with `sk::rite::pal()`.
- **Corruption 1.0.0**: takes any sound from clean to cursed in five stages (Wither: tape wow, a sagging pitch, dying highs; Whisper: a noise vocoder, a ghost voice made of the sound's own spectrum; Rot: bit and sample decay, dropouts, a crackle that needs sound; Hunger: a sub on the sound's pitch (YIN), a ghost an octave down, a dark room; Void: an eclipse gate, a backwards swell, a vast cavern). One dial (drag the eclipse), five stage strengths, Clean Bleed. Works live on the track and on a stored sound (ARM INPUT or a dropped file). Renders the sound at every stage (Clean and I to V), level-matched, plus the dial's own setting, and you drag the set out for your game's middleware to crossfade. 13 presets.
- **Congregation 1.0.0**: a cult of up to 32 formant voices around you (whispering, murmuring, chanting), in a key and scale you choose. Fervour moves each person from whisper to murmur to chant one by one; Distance sets level, brightness, reverb and how far around you they stand; Discord, Vowel, Cadence (swell time), Swell, Hush. Stereo, binaural, 5.1 and 7.1. BIND LOOP renders a seamless loop (8 to 64 s, the end faded into the start) to drag out. 13 presets.
- **Kit**: adds `SkRite.h`, and moves the YIN pitch tracker out of Myconid into `SkDsp.h` as `sk::Yin`.
- **Removed**: Myconid (1.2.0) and Forge (1.2.0), as requested, with their workflows, their entries in "Build several plugins", their doc sections and the Editor `tabChanged` hook that only Forge used. Corruption replaces Forge and Congregation replaces Myconid. (Their changelog entries below are kept as history.)

### Polymorph 1.7.0 (2026-11-02, pushed; not built or auditioned yet)
- **Presets now change the creatures.** New **Flock** parameter (drawer): Pasture (a balanced mix), Bullfrogs, Henhouse, Woolly, Snail Trail, Pigsty, Dragons (about three in four of one species, so the herd bonus is on), or Random. A fixed flock is the same creatures in the same places for any seed, so presets repeat. Choosing a flock (or a preset) lays it out; a zap or Backfire changes creatures until a flock is chosen again. Every preset sets one; two new presets (Woolly Choir, Random Zoo). Old sessions open on Pasture (they were random before).
- **Stronger and more distinct voices**: sheep bleat deeper and nasal, hens stutter (bok-bok gate) with a squawk formant and higher pitch, snails go two octaves down with a wet low resonance, pigs get a lot more drive and a bigger snort filter, drakes sizzle more; every voice is level-matched so no species is the quiet one. Vocalize defaults to 80 (was 65), and the presets are clearer.
- **Legend strip** along the top: the six species in their colour with what each does (WAVER, SUB, CHOP, DRAG, GRIT, SHINE), dimmed when not in the paddock. Each creature has a coloured **aura** that grows when it calls and glows brightest in the herd.
- Help texts and the ? panel rewritten to say what each creature does. Offline tests: `retired/Polymorph/tests/t_presets.cpp`.

### Siegecraft 1.4.0, Legion 1.1.0 (2026-11-02, pushed; not built or auditioned yet)
Movement and realism pass: "the panning isn't realistic, there is not enough feeling of movement". New parameters only (old sessions still open); sound changes, so MINOR.
- **Siegecraft: everything travels.** Every sound is a thing in the world: it is heard after its own time of flight, it is panned live as you and it move (panning glides, never jumps), and its pitch follows its real speed toward or away from you (true doppler). Arrows now fly a long physical arc (climbing over you, with elevation) and whistle with real doppler; the **siege fire** is now a launch thump, a **shell** that tumbles overhead with its pitch sinking, and a landing among the lines (or near you); the **cavalry charge** has doppler on every hoof and a swell of **thunder** carried along the sweep. Distance is applied as each sound plays, so a moving sound gets louder and quieter.
- **Siegecraft: Journey.** You walk a route through the fixed battlefield: **Journey** (0 - 100 %, automatable, or drag YOU along the dotted route on the map), **Route** (Advance, Flank Left, Flank Right), **Route Length**, **Walk Time** (walk it there and back by itself). The regiments stay put; you pass them with real parallax and doppler. Regiment Distance and Bearing are measured from where the route starts.
- **Siegecraft: Tide.** **Tide** pushes the whole battle toward you (+) or away (-) (automatable) and **Ebb and Flow** lets the front surge and fall back by itself. The map shows each regiment's pushed front. New MARCH tab; the big knobs are now Fury, Journey, Tide and Spread (Swell is a row). 5 new presets.
- **Legion: Journey, Tide, Milling.** The same **Journey** (Route, Route Length, Walk Time) and **Tide** / **Ebb and Flow**: you walk past a legion that stays where it is, or the whole legion surges closer and falls back. **Milling**: every copy walks its own slow meander about its place, so nothing stands still (gentle doppler and a drifting pan). New WALK tab. 5 new presets (the drilled presets keep Milling at 5 %).
- **Legion: the rear is shaded.** In stereo and surround (not binaural, which has its own head model) copies behind you are duller and a little quieter, so front and back read.
- Banners on the Legion map are drawn as seen from where you are; the field can't be dragged once you have walked away from the start.

### Siegecraft 1.3.0, Portal 1.2.0 (2026-11-02, pushed; not built or auditioned yet)
Concept pass: both plugins reorganised around one clear idea. Parameters were removed or renamed (pre-release, so MINOR); old sessions and presets do not carry over.
- **Siegecraft: Regiments.** The global scheduler is replaced by four regiments you place on the map (drag them): Shield Wall (steel flurries), Archers (volleys fired from their place), Cavalry (new: a charge of hoofbeats that sweeps across and closes in) and Siege Engines (siege fire). Each has a Level (0 = absent), Distance and Bearing. **Fury** (was Intensity), **Swell** (was Surge) and **Spread** are the big knobs. Removed: Front Line, Density, Battle Depth, Width, Steel, Arrows, Siege Fire, Distant Clamor, Steel Ring, Variation, Air Damping (the last three are fixed; the clamor follows Fury). The arsenal, capture, spatial rendering and starter hits are unchanged. 20 presets rewritten.
- **Portal: Crossing.** One macro, **Crossing** (0 = our world, 100 = deep in the realm, the sound spiralling in to the gate), is the star control and is automatable. **Mode** now says what moves it: Hold (stays where you set it), Loop (swings to 100 and back, free or tempo synced), Teleport (button), Teleport on Hits. The gate is one place (Gate Direction, Gate Distance) instead of a position plus a size; the sound is Direction, Distance, Height. **Orbit** (whole turns per Loop Time) spins it around you in any mode. Removed: Path, Path Size, Portal X/Y/Size, Left/Right and Back/Front (now Direction and Distance), Teleport On. Realms and Warp unchanged except **Burning**: the generated roar, crackles, wood pops and hiss are gone; it is your sound in the heat haze, saturated and flickering. A Crossing bar on the map shows how far across you are; rows that don't apply to the current mode dim. 25 presets remapped.

### Forge 1.2.0, Polymorph 1.6.0 (2026-11-02, pushed; not built or auditioned yet)
- **Forge 1.2.0**: engine and UI rewritten (same parameters, so old sessions and presets still load).
  - Ironclad: the noise that played on silence is gone (steam hisses only while there is sound); Pressure chugs gears in time with your sound and rings a bank of steel-plate resonators; Clunks are a thud plus two ringing plates on every hit (hits are found relative to the running level, not at a fixed threshold); Heat is a level-compensated asymmetric drive; Oil darkens and damps the plates.
  - Mycelium: Spores now really shift (octave and fifth, drifting, feeding back; the shifters were never set up before); Growth is allpass diffusion and stereo expansion that works on mono; Decay is the earthy muffle plus a warm low end; Parasite crackles only on what you play.
  - Crucible: Corrode now affects every material; Lead (dark, heavy), Mercury (a real drifting flange; it was a 38 Hz tremolo), Gold (warm tape with wow), Vitriol (bit and rate crush); material and engine changes crossfade; Melt/Shift blends are delay-matched.
  - Levels match your input within a few dB in every preset; the old Ironclad presets were up to +8.5 dB and noisy, Mercury/Vitriol -7 to -9 dB. Mode changes no longer step. Output ceiling default is -1 dB like the others.
  - The tabs are the engines: clicking IRONCLAD, MYCELIUM or CRUCIBLE chooses that engine (Mode is no longer a row), and a preset or automation moves the tab. The four knobs are Heat, Spores, Melt and Mix.
  - Map: a foundry floor that follows the engine. Ironclad: meshing gears that chug with your sound, a hydraulic hammer that falls on every Clunk with a shower of sparks, steam, a furnace from red to white with Heat, Oil and Pressure gauges. Mycelium: a hyphae tree that grows with Growth, pulses with your sound, spores rising from its tips, parasite crackles along the cords, rotting brown with Decay. Crucible: a cauldron of lead, mercury, gold or vitriol (click a chip), bubbling with your sound, bubbles smaller as Melt goes up, acid fumes. Drag the map to play two parameters; double-click resets them.
  - Kit: adds an opt-in `tabChanged(int)` hook to `Editor` in `SkUI.h` (does nothing unless a plugin overrides it).
- **Polymorph 1.6.0**: Output and Ceiling are in the drawer now (they had no UI); the Ceiling default is -1 dB; presets were up to +12.5 dB louder than your track, so the animals are now held to about 3 dB over it by a slow level guard; the chicken's pitch no longer wanders by up to 2.5 extra octaves (a radian value was used as 0..1); removed the Backfire toggle parameter, which did nothing (WAND BACKFIRE is a command and still works). Old sessions open with defaults for Backfire.

### Myconid 1.2.0 (2026-11-02, pushed; not built or auditioned yet)
- **Rewrite of the engine and the UI.** Parameters were removed and renamed (Cloud Level, Spore Size, Scatter, Swing, Ring Length, 16 step switches, Cavity Resonance, Cavern Level and Size are new; Spore Drift and the old Puff names are gone), which is MINOR until the first release. Old Myconid sessions open with defaults.
- **The spore cloud is real now.** Your sound goes into a 4 s memory and is released as up to 64 grains, each with its own pitch, direction, length and tone. The Spore Type chooses what a spore is: Rapport (clean echoes), Pacifying (slow, an octave down, dark), Hallucinogen (detuned, now and then a fifth), Animating (backwards, bright, in octaves). Before, the four castes only changed a label and Spores did almost nothing.
- **Puff Ejection**: Transient (your hits), Pattern (the Fairy Ring), Swarm (random drizzle), Drone (steady cloud). Clicking the forest on the map sows a puff in the engine, not just on screen.
- **Fairy Ring**: a 4 to 16 step pattern (16 saved, automatable switches) with Circle Dance divisions (1/4, 1/8, dotted 1/8, 1/16, 1/8 triplet, 1/16 triplet), Swing and Ring Length, locked to host tempo; free-runs at the host tempo while stopped. Buttons: Euclid, Random, Clear, rotate.
- **Animating Echo** rewritten: ghosts of what you played return three times, backwards, at 1x, a fifth and an octave up, fading, in note values at the host tempo. (It used to read garbage from a buffer holding one sample per trigger, and only sounded through Rapport.)
- **Melding**: YIN pitch tracker (the zero-crossing counter failed on low notes, chords and noise), glided three-voice drone choir, and it only sings while you play (before, it droned at 55 Hz on silence and was added twice).
- **Rapport**: always stereo (the old wet path was mono), hyphae counts fade instead of clicking, Hyphae Conduction glides, and Cavity Tuning/Resonance are new: each hypha rings at a harmonic of your tracked pitch.
- **Pacify** is a real transient melter with Euphoric Inertia setting how slowly it reacts. Moss Damping works on everything and Damp Character (Velvet, Lichen, Peat Moss) now changes the slope.
- **Rot**: fixed a DC offset (up to 0.23) and a filter shared by left and right; adds tape wow and flutter and crumbling dropouts. **Taint**: wavefolding, a true ring modulator on the tracked sub-octave, and stumbling stutters. **Bloom**: stereo octave shimmer.
- **Cavern**: reverb level and size are controls now (it was fixed). Output smoothing on Mix, Output and the main amounts: no zipper noise or clicks.
- **UI**: the cartoon cavern is gone. A night forest with a floor made of ~1,600 specks of light, the Fairy Ring of stones around the Sovereign, a beam that walks the ring in time (or rises from the Sovereign with your level), spores rising as glowing orbs (higher pitch, higher they float; echoes as rings), a monospace HUD (tempo, step, hits, spores, position, pitch, transport), caste colours (teal, moss, violet, ember; Taint turns it magenta). Click a stone to toggle it, drag to paint, click the floor to sow spores.
- The editor now calls `finish()`; before, it was never laid out or sized.
- 16 presets (was 12), each with its own pattern.
### Sir Longbody 1.2.0 (2026-11-02, pushed; not built or auditioned yet)
- Stretch, Smear, Wag (and Level, Ceiling, Keep Attacks) now change while it plays: the new setting is rendered in the background (faster re-render while he plays) and the head slides into it with a 50 ms crossfade at the same place in the sound. The change is heard after the render finishes (about half a second for a short sound; longer for a long one).
- Wag does something now: the speed wobble is about 5x stronger, and the sound also sways left and right and swells a little with it, so it is heard on a held note too (at 100%: about 5 dB of balance swing). Wag 0 is unchanged. Presets with Wag sound different.
- New baker: a black-and-tan dachshund in a chef's toque and a red scarf, floppy ear, blinking; sits further right so long dough doesn't run into him.
- The rolling pin rests on the end of the dough instead of beside it.
- The CANTRIP ribbon no longer sits under the preset chip (opt-in kit setting `Spec::ribbonUp`; no other plugin changes).
- Kit: adds `makeSpriteRows` (a sprite from a vector of rows) and `Spec::ribbonUp`, both opt-in.

### Sir Longbody 1.1.0 (2026-11-02, pushed; not built or auditioned yet)
- New look: a medieval bakery. The sound is dough on the bench: drag the
  rolling pin to roll it out (0.25x to 8x, same snapping, Shift and scroll),
  click the oven to listen (the dough turns golden as it plays). Sesame seeds
  sit on the attacks (Keep Attacks), flour is Smear, the dough wobbles with Wag.
  The dachshund is now the baker. Sound and parameters unchanged.

### Sir Longbody 1.0.0 (2026-11-02, pushed; not built or auditioned yet)
- New free cantrip: record a sound from the track (stereo, up to 30 s) or drop a
  file, stretch it from 0.25x to 8x without changing its pitch (drag the
  dachshund's back end), listen (click his head) and drag the result into your
  DAW. Smear (clean to ghostly) and Wag (a little speed wobble). 16 presets.
- The stretch: phase-locked phase vocoder in two window sizes (long for the
  lows, short for the highs); attacks kept at 1x with phase reset, so the whole
  still comes out Stretch x as long; tonal / percussive split (HPSS) with the
  percussive part re-placed as grains; pitch-synchronous grains for a single
  clear voice (Lich's YIN tracker, switched on automatically); one shared phase
  advance for both channels. The audition plays the same render as the file.
- Checked and tightened before the first push: 1x with Smear and Wag at 0 is now
  the sound itself, exactly (it used to run the whole vocoder, about -45 dB off);
  a long render needs less memory (the pitch grains hand over their buffers);
  stereo image, loudness, clicks at the joins and a 60-sound fuzz are tested
  (`plugins/cantrips/SirLongbody/tests/`, also under the address and undefined-behaviour
  sanitizers).
- Kit: a dog emblem for the seal (nothing else changes).

### Legion 1.0.0 (2026-11-01, pushed; not built or auditioned yet)
- New plugin, Warband's partner: one sound (a step, a scrape, a hit, a call) becomes up to 32 copies standing around you, in stereo, binaural, 5.1 or 7.1. Free (no licence key).
- Big knobs: Ranks, Chaos (timing, a slow doppler drift, level, tone per copy), Spread (point, to neighbouring speakers, to a velvet-noise wash at 200%), Stagger.
- Eight formations (Phalanx, Wedge, Flank, Encircle, Ring, Column, Skirmish, Testudo) around up to three banners, with Wheel, a Charge from Distance to Halt At (true doppler) and Pace.
- Drill: Weight (transpose), six Stagger Orders, Stagger Time, Sync to Tempo with a Division. Gear: Mail and Plate ring on every hit of every copy, from its own place.
- Field: Air, Wind, six Grounds with Ground Bounce, Reverb, and Cliffs that echo from the opposite side. Output: Level, Dry, Ceiling, an LFE fed once by a Linkwitz-Riley low-pass (80/120 Hz) of the input.
- A FOLD-DOWN reading in the footer and a Listen Folded button to check the stereo fold-down. 20 presets.
- War-table frame like Warband: the field shows the speakers, banners you drag to aim, and shields that light as each copy answers.
- Kit: adds an opt-in `Emblem::banner` to `SkUI.h`; no other plugin changes.

### Mimic 1.5.1 (2026-11-02, pushed; not built or auditioned yet)
- Build fix: the stash row's drag helper moved out of the header (it used `MimicEditor` before it was defined).

### Mimic 1.5.0 (2026-11-02, pushed; not built or auditioned yet)
- Opens with nothing equipped (no more Echo spoon); RESET does the same. Existing projects keep their saved item.
- Drag stash items to reorder them (click still stacks, right-click still opens the menu).
- A freshly opened item shows as worn in the stash straight away instead of on the next refresh.

### Beastiary 1.2.1, Lich 1.3.1, Mimic 1.4.1 (2026-11-01, pushed; not built or auditioned yet)
- Compiler warning cleanup, no sound or behaviour change: removed unused `x0`/`y0` in Beastiary's engine, dropped Lich's unused `vl` argument from `growlSample`, and split Mimic's one-line `if`/`return` help text so the indentation matches what it does.
- Removed the Gemini assistant workflow (`gemini.yml`); every workflow is manual-only again.

### Polymorph 1.5.0 (2026-10-31, pushed; not built or auditioned yet)
- The paddock is a game that plays your track now:
  - Loud hits make animals call, with a bubble: a hen stutters the hit, a frog drops it an octave, a pig growls, a drake swooshes up, a sheep bleats, a snail dives.
  - Zapping an animal gives it a two-bar solo (tempo-synced) in a moonbeam while the rest duck.
  - Drag animals to mix them: left/right pans, the front is louder, the pond puts a voice underwater, the fairy ring plays it backwards. Positions are not saved with the project yet.
  - Herd bonus: when one species holds the paddock, its effect hits much harder (banner and glow).
  - The golden unicorn wanders through now and then; catch it for eight bars of octave-up shimmer.
  - WAND BACKFIRE: tape stop, a scramble of chunks and a squawk, then most of the flock lands as one species (an instant herd).
- Sound fixes: each voice's filters and pitch shifters now run separately for left and right (they shared state, which skewed pitch and filtering), and the Rubber Squeak filter no longer fights the frog's. Filters update at control rate: worst-case CPU went from about 23% to 17% in the offline test.

### Polymorph 1.4.0 (2026-10-31, pushed; not built or auditioned yet)
- New look for the paddock, closer to Gnomicide: a dusk glade with a twinkling sky, moon, the apprentice's tower, a fence, a moonlit pond, glowing toadstools, a breathing fairy ring and fireflies.
- Bigger, animated creatures (two frames each, blinking, shadows, drawn back to front), each moving its own way: sheep graze, frogs hop, hens peck, snails crawl and leave a trail, pigs kick up dust, drakes hover and spit embers.
- They sing along with your track: notes rise from loud creatures and now and then one says its word (BAA, RIBBIT, BOK, OINK, RAWR; SQK in Rubber Squeak, where they also squash and stretch). Mutate adds restless sparkles.
- Zapping: the apprentice raises his staff, a bolt strikes, and the animal changes inside a puff of smoke (with feathers). WAND BACKFIRE flashes the screen, turns the flock one by one, and turns the apprentice into a chicken in a wizard's hat for a moment.
- A targeting ring shows which animal you'll zap; click the wizard or the pond for a little extra.
- Fix: Menagerie is rounded instead of truncated, so 12 means 12 creatures (it could give 11).

### Myconid 1.1.2, Polymorph 1.3.1 (2026-10-31, pushed; not built or auditioned yet)
- **Myconid 1.1.2**: Limiter ceiling now converted from dB (`sk::dbToLin`); the raw -1 dB default made the limiter invert and normalise the output, and output NaN/inf on silence. Added the missing `command(int)` the kit requires (the plugin didn't compile). Plugin code set to `Myco` explicitly (JUCE was already truncating `Myconid` to it, so the plugin ID is unchanged).
- **Polymorph 1.3.1**: DSP no longer uses `juce::ignoreUnused`, so `PolymorphDsp.h` is plain C++ again and builds in the offline harness. No sound change.

### SubBurrow (2026-10-31, pushed; not built or auditioned yet)
- **SubBurrow**: Removed plugin, source files, and build targets as requested.

### Myconid 1.1.1 (2026-10-31, pushed; not built or auditioned yet)
- **Myconid 1.1.1**: Fixed MSVC compilation errors on CI: defined `myc::Hp1` 1-pole high-pass filter and `hpCoef` helper for mycelial node delay DC blocking and bioluminescent shimmer filtering, corrected `mossLp` type to `sk::Lp1`, updated `sk::Shifter` calls from `init` to `setWindow`, corrected `sk::Env` initialization and reset state, added required `getLatencySamples()`, `setOutput()`, and `regenerate()` trait methods for `sk::SkProcessor`, and ensured `spatial.prepare` and `reverb.prepare` initialization.

### Forge 1.1.1 (2026-10-31, pushed; not built or auditioned yet)
- **Forge 1.1.1**: Fixed DAW scanning failure where `kModes` and `kMaterials` choice string arrays were defined as temporary initializers rather than static string storage, which caused dangling string pointer dereferences in `AudioProcessorValueTreeState::createLayout` when the DAW scanned the plugin. Standardized processor architecture to `sk::SkProcessor<ForgeTraits>`, set VST3 category to `Distortion`, and added parameter tooltip help strings.

### Bonecrawl 1.4.0, Mimic 1.4.0 (2026-10-31, pushed; not built or auditioned yet)
- **Bonecrawl 1.4.0**: Complete Diablo I & II visual redesign: dark catacomb flagstone tileset with iron grates and ancient ritual stains, battle-scarred dark-iron plate hero with two-handed broadsword and downward cleave, glowing-eyed undead horrors with rusted scimitars, horned pit fiends with dripping iron cleavers, persistent floor blood splattering on hits and kills, and visceral gore piles.
- **Mimic 1.4.0**: Removed all factory presets as requested so the plugin is driven purely by chance and stash drops.

### Preset Refresh (2026-10-31, pushed; not built or auditioned yet)
- **Forge 1.1.0**: Expanded presets from 3 to 12, adding coverage for Ironclad hydraulic clunks/boiler heat, Mycelium parasitic bloom/rhizome, and all Crucible materials (Lead, Gold, Vitriol).
- **SubBurrow 1.1.0**: Expanded presets from 3 to 8, exercising dirt density, deep rumble frequencies, excavator claw formant shifts, and dry signal blending.
- **Gauntlet 1.2.0**: Added 3 new presets exercising the secret fifth rite `gameRune` (The Hungering Rune: `The Hungering Maw`, `Void Devourer`, and `The Complete Rite`).
- **Mimic 1.3.0**: Added initial suite of 6 factory presets for Wooden, Iron, Gilded, and Cursed chest builds.
- **Bonecrawl 1.3.0**: Expanded presets from 4 to 8, taking advantage of `pMuteSfx` and diverse high-rarity affix loadouts.
- **Polymorph 1.3.0**: Expanded presets from 6 to 10, exercising `pSqueakMode`, `pDry` vocal doubling, and full menagerie spreads.

### Myconid 1.1.0 (2026-10-31, pushed; not built or auditioned yet)
- Added Circle Dance tempo sync: locks spore bursts, cap breathing, and hyphae pulses to host DAW rhythmic subdivisions (1/4, 1/8, Dotted 1/8, 1/16, 1/8 Triplet).
- Added Zuggtmoy's Taint corruption mode: dials in asymmetrical demonic wavefolding, chaotic sub-octave ring modulation, and tape stumbles; dynamically morphs the cavern map palette from tranquil cyan to toxic neon spore-magenta and bile-yellow with twitching tendrils on the Sovereign.
- Added Fairy Ring 360-degree spatial orbital vortex: sweeps hyphae reflections and drifting spore clouds in a smooth continuous 360-degree orbital rotation around the listener in stereo, binaural, and surround.
- Added animated concentric fairy ring on the cavern floor pulsing with beat phase and vortex rotation.

### Myconid 1.0.0 (2026-10-31, pushed; not built or auditioned yet)
- Initial release: The Fungal Spore Network, a full-fledged VST3 effect on the Summoner Kit.
- Four Spore Castes: Rapport (telepathic hyphae cross-talk), Pacifying (velvet transient softener & moss damping), Hallucinogen (micro-pitch phantasm flutter), and Animating (transient-triggered ghost grain loops).
- Melding: Pitch-tracked subterranean sub-harmonic drone layer.
- Rot & Bloom: Organic decomposition warmth/saturation and bioluminescent crystal shimmer.
- Visuals: Atmospheric Underdark cavern map with the Myconid Sovereign, animated luminous hyphae cords carrying signal light pulses, satellite fungal colonies (puffballs, shelf fungi, spindle toadstools), and a drifting 72-particle bioluminescent spore system with interactive spore puffs on clicks.
- Full stereo, binaural, 5.1, and 7.1 spatial positioning.

### Forge 1.0.1 (2026-10-30, pushed; not built or auditioned yet)
- Fixed compilation errors: disabled memory capture (`hasMemory = false`), used explicit float values in factory presets, and updated editor footer to query `typed.getParam`.

### Forge 1.0.0 (2026-10-30, pushed; not built or auditioned yet)
- Initial release: Industrial Transmuter, replacing Reliquary in the Batch II / Codex slot.
- Three integrated engines in one plugin (switched via tabs):
  1. IRONCLAD: Mechanical industrial textures (gears, steam hisses, hydraulic clunks, heavy saturation).
  2. MYCELIUM: Biological organic growth (spore clouds, wet squelches, filtered decay).
  3. CRUCIBLE: Alchemical state-shifting (melt/pitch shifting, material modes: Lead, Mercury, Gold, Vitriol).
- UI: Molten amber palette in the Codex frame with dedicated parameter pages and an animated industrial map.

### SubBurrow 1.0.0 (2026-10-30, pushed; not built or auditioned yet)
- Initial release: Teckel's Excavator, a Cantrip-style sub-frequency ground rumble and dirt texture generator.
- Engine: multi-layer sub-frequency low-pass (Sub), transient-triggered pink noise dirt clusters (Dirt), and dual-resonant chest formants (Bark).
- UI: Pixel-art Dachshund digging scene with face-mounted Sub/Dirt/Grit controls and manual BARK trigger.

### Weathercaller 1.2.0 (2026-10-30, pushed; not built or auditioned yet)
- Sound fidelity overhaul (Items 1–4):
  1. Multi-layer spectral wind: blended brown noise pressure rumbles with pink noise and sweeping formant bandpass filters.
  2. Material-specific rain drops: tuned shelter-specific physical resonators for forest leaves, taut tent canvas drums, stone hall slaps, and cave mineral drips.
  3. Dynamic shelter acoustics: refined shelter FDN room sizes, RT60 decay tails, and frequency absorption.
  4. Distance-aware thunder propagation: enhanced frequency-dependent air absorption and ground reflection modeling for realistic near cracks and distant rolling sub-bass booms.

### Siegecraft 1.2.0 (2026-10-30, pushed; not built or auditioned yet)
- Realistic synthesizer overhaul: upgraded starter hits (`makeStarters`) with multi-layered synthesis featuring inharmonic metal partials for sword clangs, sub-bass body thumps and wooden bandpass sweeps for shields and axe chops, dense micro-grain ring clusters for chainmail clanks, and cinematic sub-bass pitch-drops with high-pressure air bursts for siege explosions.

### Polymorph 1.2.0 (2026-10-30, pushed; not built or auditioned yet)
- Engine Overhaul: Replaced the basic tremolo with a high-impact "flock" engine managing up to 30 creatures.
- Species-specific DSP logic:
  - Sheep: Bleating tremolo (6.5 Hz) and resonant throat vowel.
  - Frog: Deep 24dB lowpass squelch and sub-frequency ground thump.
  - Chicken: Frantic micro-stutter grain chop and squawk pitch shift.
  - Snail: Viscous tape sludge drag (-18 st) and heavy damping.
  - Pig: Guttural tube saturation and snorting envelope peaking filter.
  - Baby Drake: Crystalline shimmering octave shift and high-frequency flame sizzle.
- UI Overhaul: Replaced the plain pasture with a lush magical glade featuring procedurally generated flowers, magical motes, and a wizard with a glowing wand.
- Interactive ZAP: Cloud of purple smoke and feathers eruptions when clicking creatures to polymorph them.
- New controls: Added face-mounted bars for Menagerie (flock size), Vocalize (species filter mix), and Mutate (randomization spread).
- Wand Backfire: New Big Button that simultaneously transforms the entire flock with an audio pitch sweep.
- Drawer: Added Rubber Squeak Mode (high-pitched saturation) and standard output/ceiling settings.

### Bonecrawl 1.2.0 (2026-10-30, pushed; not built or auditioned yet)
- Auto-battler engine: hero autonomously acquires and advances on the nearest target, performs auto-attacks in melee range, executes auto-Whirlwind when swarmed by 3 or more monsters, drinks belt potions automatically when critically wounded (<38% HP), and marches to the stairs once a depth is cleared.
- Visuals: Diablo 2 gothic Life and Mana/Whirlwind globes with claw brackets, specular glass highlights, animated fluid level, and numeric readouts.
- Sound effects mute: added `Mute Combat SFX` parameter and drawer toggle to silence combat Foley/groans while keeping the full 5-slot item audio chain processing on track.
- Run progress preservation: active run state and equipped gear are continuously snapshotted; users can switch between factory presets to audition gear sounds and click `RESTORE RUN PROGRESS` to return to their ongoing dungeon run without losing character level, depth, gold, or inventory.

### Mimic 1.2.0 (2026-10-30, pushed; not built or auditioned yet)
- Pure luck-based RNG: presets removed completely. Every chest opening rolls a random chest type (Wooden, Iron, Gilded, Cursed) on pull, removing manual chest selection from the main face.
- Auto-stacking: replaced items automatically migrate into the stash and auto-stack their affix modifiers, allowing effects to accumulate dynamically.
- Solo support: individual items can be soloed from the stash at any time.
- Reset button: added drawer `RESET` button to wipe stash, pity counter, and restore initial equipment state.

### GoblinGate 1.1.0 (2026-10-30, pushed; not built or auditioned yet)
- Continuous tape loop: added `Loop` parameter and drawer toggle. In loop mode, audio wraparound is circularly interpolated using windowed sinc with zero boundary click or artifact, and single-cycle export is maintained for drag-and-drop.
- Visuals: scene displays `[LOOP]` badge and status feedback when looping is enabled.

### Lich 1.3.0 (2026-10-30, pushed; not built or auditioned yet)
- Visuals: The Demilich Crown. Replaced the simple skull crown with a towering 5-pronged obsidian and bone coronet, three faceted soul gems (a large pulsing central soul diamond and two temple gems glowing with vocal amplitude), 3 real-time orbiting soul wisps, and luminous spectral tears weeping down the cheekbones on vocal peaks.
- Growl overhaul: Reworked the growl engine to eliminate harsh white noise. Vocal Fry now uses a pitch-tracked glottal creak; Death Growl drives false-cord subharmonics through a warm 4.2 kHz lowpass; Roar replaces white noise bursts with cavernous chest saturation; Gargle bubbles with resonant undead throat liquid; and Hiss is bandpassed to retain speech intelligibility without TV static noise.
- Creature timbre: Pronounced formant boost (+11 to +18 dB with sharper Q), expanded shelf tilts, and deepened ribcage/chest reflections so every creature selection immediately transforms vocal anatomy with distinct character.
- Presets: Overhauled preset collection with punchier, evocative creature combinations showcasing the new growl engine and creature timbres.

### Gnomicide 1.2.0 (2026-10-30, pushed; not built or auditioned yet)
- Autonomous real-time mood engine: gnomes evolve their mood naturally based on sustained playback loudness, silence, petting, and smashes without requiring manual user forcing.
- Mood tuning: Panic threshold raised to prevent frivolous scattering on standard transients; anger builds smoothly from loud music and attacks.
- Horde display fix: Removed 24-gnome clamp so the horde slider reflects actual gnome counts on screen up to 150+.
- Respawn improvement: Smashed and flattened gnomes re-emerge naturally from garden borders with dust puff animations rather than abruptly snapping into place.
- Interface: Promoted React to the main face bar and displayed live gnome count alongside real-time mood in the footer.

### Descent 1.1.0 (2026-10-28, pushed; not built or auditioned yet)
- New look for the Pit: pixel art lit like a diorama (in the style of HD-2D
  games), instead of the cartoon drawings. Hand-made sprites for the cultist,
  all 24 enemies (each its own now; before, four shapes were shared), the
  Black Market's demon, the altar and the map's rooms; a pixel room for each
  act (catacombs with skull niches and torches, a drowned temple with
  pillars, weed, cold braziers and light from above, a hall of heroes with
  tall windows, banners and a red carpet), with depth of field, flickering
  light, light pools, shadows, embers and dust, a vignette and a grade.
  Struck figures flash white and lunge; the beat is a ring of light on the
  floor; bosses and the frenzy glow.
- Windows, cards, buttons, gauges and the map's rooms restyled: deep blue
  glass in a thin gilt frame, text with a shadow, outlined damage numbers.
- The kit frame and the left pages are unchanged. No change to the sound,
  the game or saved runs.

### Warband 1.3.0 (2026-10-28, pushed; not built or auditioned yet)
- Back to 1.1's loudness: the -4 dB headroom gain and the soft clipper
  from 1.2.0 are gone (the look-ahead limiter still holds the Ceiling).
  Tame, the Pre/Post EQ and Voice Scatter stay. Offline, with Tame off
  every preset is within 1 dB of 1.1; with Tame at its default 60% the
  bass-heavy presets (Thousand Strong, War Cry Charge, Giants, Ogre and
  Orc Horde, Titans Awaken) sit 3-6 dB under 1.1, because Tame is
  holding their lows back.

### Descent 1.0.1 (2026-10-28, pushed; not built or auditioned yet)
- Fix: the Windows build failed in Bind the Build's name dialog (MSVC
  rejected `this` in a nested lambda capture inside the Run panel's
  constructor). No change to sound or behaviour.

### Descent 1.0.0 (2026-10-27, pushed; not built or auditioned yet)
- New: the big brother of Batch III. A roguelite where you are a cultist
  going down through three acts (goblins and skeletons, then the heroes);
  the rites you take are the effect chain on your track. 33 rites, 5
  blessings (curses), 20 relics (7 change the sound), 24 enemies, the
  Black Market, altars, events, SACRIFICE, insight and unlocks, a daily
  descent, three difficulties, Sandbox, and Bind the Build. Balance tuned
  by simulating thousands of runs; the engine tested offline.
- Kit: the Codex ribbon can say "BOOK III" (`EditorSpec::book`), editors
  can put their own panels on a page (`custom`), and there is a stairs
  emblem. All opt-in: no other plugin changes.

### Cantrip fixes: Gnomicide 1.1.1, Mimic 1.1.1, Bonecrawl 1.1.1, It's Coming 1.1.1, Goblin Gate 1.0.1 (2026-10-27, pushed; not built or auditioned yet)
Found by a sanitizer fuzz of every cantrip (engine, state and editor) and a read-through.
- **Settings drawer** (kit): a drawer with more than 8 rows now opens in front of
  the controls under the scene; before, its last rows were hidden behind them
  and couldn't be reached (It's Coming: LFE Send and Lock Randomness).
- **Gnomicide**: its 13 settings get two drawer pages (Gnomes, Output); Ceiling,
  Headphones, LFE Send and Lock Randomness were unreachable. The Cart smash
  now rolls in and hits when the cart reaches the gnome (sound and picture
  agree, wherever the gnome stands). A gnome that stops talking closes its
  mouth. React's help says 0% means nothing scares them.
- **Mimic**: a mimic is decided before the item, so it never swallows the
  pity-guaranteed Epic (the 20th chest is never a mimic), and a mimic that
  wins no longer leaves an item that got equipped when the window closed.
  Beating a mimic for an Epic or better resets the pity too.
- **Mimic, Bonecrawl**: the Reverse affix played garbled audio below about
  55 BPM (its buffer was shorter than the two beats it reads back).
- **Bonecrawl**: the hero no longer switches to another monster when the dead
  are cleared away; a damaged saved run can't crash it; "Battle" label fits.
- **Goblin Gate**: the scroll never offers an out-of-date file while a new
  speed is still rendering; "Silence Stop" label fits.

### Bramble 1.0.0 (2026-10-27, pushed; built locally on Linux, not auditioned yet)
- New cantrip: bush foley made of tiny leaf contacts, creaks, snaps and
  wind. Sway (seamless loops), Brush Through, Impact; six bush types;
  optional leaf recording as the grain source; variations rendered in the
  background and dragged out together; a visible Seed.
- Kit: cantrip settings drawers can have tabbed pages (`settingPage`) and
  custom rows (`settingRow`), and there is a leaf emblem. Both are opt-in, so
  no other plugin changes.

### Goblin Gate 1.0.0 (2026-10-27, pushed; not built or auditioned yet)
- New free cantrip: record a sound from the track (stereo, up to 30 s) or
  drop a file, set the tape speed with the wheel (+/-36 st, pitch and time
  together), listen, and drag the result into your DAW. Wow & Flutter, Tape
  Start / Stop ramps, and Stumbles (click a goblin to trip it). 17 presets.
- Kit: a gate emblem for the seal (nothing else changes).

### Lich 1.2.0 (2026-10-27, pushed; not built or auditioned yet)
- **Pitch tracking**: the shifters' grains follow your pitch (cleaner
  shifts), the Sub is synthesised from it while you sing.
- **Throat** now moves the voice's own formants (a 20-band shifter), not only
  the creature's resonances.
- **Growl** with five types: Vocal Fry, Death Growl, Roar, Gargle, Hiss.
- **Clean Input**: Gate, De-Ess, Auto Level (on by default: every preset
  comes out within about 2 dB of your level).
- Six new creatures: Dragon, Orc/Troll, Goblin, Insectoid, Eldritch,
  Construct (monotone), each with its own skull.
- **Second Voice**, **Pre-Whisper** (adds 0.4 s of latency while it's on) and
  **Possession** on a new BEYOND page (Rot moved there).
- 31 presets in five families; the old ones are among them, renamed.
- Kit: runtime latency changes (`Dsp::maxLatencySamples()`); no other plugin
  uses it, so nothing else changes.

### Warband 1.2.0 (2026-10-27, pushed; not built or auditioned yet)
- **Tame** (new TONE page): when the lows or the highs pile up against the
  mids they're pulled back dynamically, so the mids always stay in front
  (a little build-up is still allowed; it never gets muddy or harsh).
- 3-band **Pre EQ** (into the army) and **Post EQ** (on the army).
- **Voice Scatter**: every voice starts up to 30 ms apart, so the stacked
  voices phase much less.
- About 4-8 dB quieter overall with more headroom and a softer clipper:
  no preset reaches the ceiling any more (worst peak -1.9 dB, was clipping).

### It's Coming 1.1.0 (2026-10-27, pushed; not built or auditioned yet)
- A first-person crawl: a sword, skeletons that get tougher every wave (bone
  knights from depth 4), and it gains on you while you're slow or get hit;
  every kill pushes it back. Caught: the slam, then you wake at depth 1.
  HIDE kept (skeletons lose you, it may pass) with a breath meter.
- New **Hunt** choice "The Crawl" (default) ahead of the automatic hunts;
  new **Fight** level; fight sounds cut from your track. Three new presets.

### Beastiary 1.2.0, Leviathan 1.2.0, Gauntlet 1.1.0 (2026-10-27, pushed; not built or auditioned yet)
- **Beastiary**: Wings and Footsteps are gone. Wet Mouth is back to the earlier
  clicks and smacks (triggered by each creature's loudness). New **Gutter**
  (octave-down false-cord growl from each voice), **Howl Back** (when you stop,
  they howl your last note back, gliding down) and **Harmony** (Random,
  Octaves, Fifths, Minor, Dissonant). Every preset updated; two new ones
  (Choir of Wolves, Death Growl Legion).
- **Leviathan**: in the bubbles' place, **Whale Song** (big knob, CALL A WHALE),
  **Undertow** and **Siren**, drawn on the map; presets updated, three new ones.
- **Gauntlet**: Wisp Circle up to 12 wisps, 64 echo grains, grains up to 2 s.
  Bone Casting **Keep Playing** (right-click the altar stops it). The Drowned
  Well is a Stardew-style fishing game, and the creature now drives the filter.
  Three new presets.

### 1.1.0 (2026-10-27, pushed; not built or auditioned yet)
- **Lich**: Whisper (the BREATH page) removed. New VOICES page: Sub (-1 or -2
  octaves), Doubles (1-8, Looseness), Harmony (six intervals), Spirit. New
  SPELLS page: Chorus, Tremble, Hex (ring mod), Grave Echo. Doubles is a big
  knob (Rot moved to its page). Six new presets ("Whisper at the Door" is gone);
  the old ones use the new effects.
- **Castbound**: ARM INPUT records the next thing you play as your sound and casts it.
- **Gnomicide**: moods follow what happens (Moods Change), a Joy mood, click a
  gnome to make it happy (right-click smashes it), the boot drag is gone,
  **Mimic** makes them say your words very high, only peaks scare them.
- **Bonecrawl**: much more loot. Camp only when the room is clear, and it does
  things now: fast healing, a potion merchant, a gear gamble, an upgrade anvil.
- **Mimic**: stash items stack (their affixes add up on what you wear) and can
  be soloed; 16 new parameters hold the stack.
- **Portal**: Burning is a real fire made of your sound (roar, crackles, wood
  pops, hiss, flicker; out in silence). 14 new presets.
- **Haunt**: Drips default to 0 and are off in every preset.
- **Leviathan**: bubbles switched off (their controls are gone; the parameters
  stay hidden so sessions load). Space Sounds took the big knob.
- **Warband, Upmix71, Beastiary, Haunt, Hearth, Incant, Siegecraft,
  Weathercaller** (the licensed ones): an unactivated copy now goes silent
  for 5 seconds every 50 seconds (was a half-second dip every 45 s).

### 1.0.0
Every plugin starts at:

- **1.0.0** (2026-10-27): first versioned build, Windows. Not yet auditioned in a DAW.
