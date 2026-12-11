# Forged (0.1.0)

Cinematic hits, swings, braams and risers, every sound a physical model and nothing sampled. Sixteen pads of up to four layers, a
drive into a short metallic Texture delay pair (after the SOMA Lyra-8 FX), a Hall and a finishing chain, out in stereo, 5.1 or 7.1.
Group `instruments` (workflow `build-instruments.yml`, `workflow_dispatch` only), Build Set 4 by hand (86). Kit instrument
(`SkInstrument.h`): MIDI in, VST3. Free or paid is not decided; no licence key.

## Where it came from
The browser prototype (`forge`: `dsp.js`, `page.html`) laid layers of filtered noise and oscillators. Kristoff asked why Gurdy sounds real
and Forge does not, then for Forge to be rebuilt the way Gurdy works: the objects and the air modelled, the cinematic processing on top.
The prototype's pad list, layer layout, variation and master chain were kept; every generator was replaced.

## Files
- `Source/ForgedCore.h`: small DSP parts (filters, a delay arena, modal banks with an implicit contact solve, speaker layouts, movements).
- `Source/ForgedModels.h`: the four generators.
  - **Strike** (Steel, Armor, Wood, Stone, Body, Glass, Drum): a striker with its own mass, speed and hardness meets a modal body. The
    Hertz contact force is solved implicitly every sample (Newton with bisection, with Hunt-Crossley damping), so harder and faster hits
    are brighter; Bounce lets the striker strike again, Rattle adds loose parts that hit the body, Crush cracks it at the first force peak
    and throws debris.
  - **Swing** (Blade, Staff, Chain, Arrow, Cloth, Heavy): vortex shedding along the object (each part whistles at a Strouhal pitch set by
    its speed and thickness) with a turbulent wake, the swing's path giving each part its speed, a Doppler pass-by, and the object's own ring.
  - **Brass** (Low brass, Horns, Machine): each player is an outward-striking lip valve with Bernoulli flow into a lossy bore, the bore's
    delay picking the note; a steepening stage makes fortissimo blare; up to eight players over octaves and a fifth, with growl and a drop.
    Machine plays the section into a resonant steel tank.
  - **Rise** (Bowed, Spin-up, Spin-down, Suck): a bow on a metal plate, a rotor in a ringing casing, air through a pipe.
- `Source/ForgedBank.h`: the types, modes and knobs with their help, the sixteen factory pads, the pads as text (`forged1;`).
- `Source/ForgedEngine.h`: voices (32), the Hall (eight-line FDN), the Texture, Smash (3 bands), Punch, Drive, Low Cut, Width, the sub,
  and a 1.5 ms look-ahead limiter at -0.5 dBFS.
- `Source/ForgedDsp.h`: the kit's Dsp contract: parameters, MIDI, events from the window, the meters, the pads saved with the session.
- `Source/ForgedParams.h`: 17 parameters, 8 master presets, help.
- `Source/ForgedEditor.*`: the window, 1280 x 840, Grimoire look (ember for on and live, old gold for the pads, blood for brass and the limiter).
- `tests/forged_test.cpp` (every pad in stereo, 5.1 and 7.1; every mode and every knob at its ends; the Texture at its extremes; a 40-hit
  burst; seeds; CPU) and `tests/dsp_test.cpp` (MIDI, window edits, the pads saved and restored).

## The Texture (after the Lyra-8 FX)
The Lyra-8 FX is a dual delay whose two lines share one feedback path and can modulate each other, followed by distortion; with feedback
up it gives metallic drones. Forged keeps the dry hit clean and runs a parallel send: a high-pass at 120 Hz, a drive (tanh), two allpasses,
then two short delays (7 to 90 ms, the second 1.47 times the first) whose times move with an LFO and with the signal itself, and a shared,
low-passed, saturating feedback loop that cannot run away. Controls: Texture (mix), Drive, Time, Feedback, Motion, Tone.

## How it plays
- **Pads**: MIDI notes 36 to 51 (C1 to Eb2 with C3 = 60), any channel, and again every 16 notes. Velocity scaled by Velocity.
  Factory pads: Sword slash, Sword clash, Staff twirl, Chain whip, Arrow flyby, Arrow into wood, Axe heavy swing, Body blow, Shield bash,
  Stone smash, Glass shatter, Trailer hit, Braam, Braam drop, Riser to hit, Suck to boom.
- **Each pad**: Variation (every hit moves the layers' knobs, level, timing, pitch and direction a little), up to four layers, Copy to,
  Restore. **Each layer**: type, mode, its knobs, Level, Pitch, Delay, Direction, Spread, Hall Send, Movement (static, fly-bys, front to
  back, orbits), on / off.
- **Output**: stereo (binaural is taken as stereo), 5.1 or 7.1, following the track; the kit's LFE Send feeds the sub. Instruments in the
  kit take no quad.
- **Presets** change the master section only; the pads are saved with the session.

## Checked offline (synthetic, no listening)
`forged_test`: all 16 pads finite in stereo, 5.1 and 7.1, peaks 0.37 to 0.96, unused speakers silent, the same seed repeats and another
seed differs; every mode and knob end finite; the Texture finite at mix 1 with full feedback, drive and motion; worst pad 6 % of real time
on one core at 48 kHz with denormals flushed (the plugin flushes them too). Brass players lock within about 10 cents of the note for most
roots (low roots at Blow 0 can drop an octave). Weak, by design: Swing at Speed 0 is nearly silent.
