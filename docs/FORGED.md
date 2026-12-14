# Forged (0.5.0)

Cinematic hits, swings, braams and risers, every sound a physical model and nothing sampled. Sixteen pads of up to four layers, a
drive into a short metallic Texture delay pair (after the SOMA Lyra-8 FX), a Hall and a finishing chain, out in stereo, 5.1 or 7.1.
Group `instruments` (workflow `build-instruments.yml`, `workflow_dispatch` only), Build Set 4 by hand (86). Kit instrument
(`SkInstrument.h`): MIDI in, VST3. Free or paid is not decided; no licence key.

## Where it came from
The browser prototype (`forge`: `dsp.js`, `page.html`) laid layers of filtered noise and oscillators. Kristoff asked why Gurdy sounds real
and Forge does not, then for Forge to be rebuilt the way Gurdy works: the objects and the air modelled, the cinematic processing on top.
The prototype's pad list, layer layout, variation and master chain were kept; every generator was replaced. 0.2.0 brought back what 0.1.0
had lost from the prototype (`reference/forge-v2-dsp.js`): the Punch knob, Body blow's third layer, Sword clash's Armor layer, the render.

## Files
- `Source/ForgedCore.h`: small DSP parts (filters, a delay arena, modal banks with an implicit contact solve, speaker layouts, movements,
  noise, a lock-free triple buffer).
- `Source/ForgedModels.h`: the four generators and the voice that plays one layer.
  - **Strike** (Steel, Armor, Wood, Stone, Body, Glass, Drum): a striker with its own mass, speed and hardness meets a modal body. The
    Hertz contact force is solved implicitly every sample (Newton with bisection, with Hunt-Crossley damping), so harder and faster hits
    are brighter; Bounce lets the striker strike again, Rattle adds loose parts that hit the body, Crush cracks it at the first force peak
    and throws debris, Punch adds the low thump of the blow (a short drop in pitch under the hit).
  - **Swing** (Blade, Staff, Chain, Arrow, Cloth, Heavy): vortex shedding along the object (each part whistles at a Strouhal pitch set by
    its speed and thickness) with a turbulent wake, the swing's path giving each part its speed, a Doppler pass-by, and the object's own ring.
    On an arrow, Spin sets how fast the fletching spins and pulses.
  - **Brass** (Low brass, Horns, Machine): each player is an outward-striking lip valve with Bernoulli flow into a lossy bore, the bore's
    delay picking the note; a steepening stage makes fortissimo blare; up to eight players over octaves and a fifth, with growl and a drop.
    A player whose octave would fall under 27.5 Hz plays an octave up. Machine plays the section into a resonant steel tank (40 dB
    louder than in 0.1.0, where it was hidden under the section).
  - **Rise** (Bowed, Spin-up, Spin-down, Suck): a bow on a metal plate (Pulse: the bow strokes), a rotor in a ringing casing, air
    through a pipe that pumps (Pulse).
- `Source/ForgedBank.h`: the types, modes and knobs with their help (and which knobs each mode hides), the sixteen factory pads, the pads
  as text (`forged2;`, and the older `forged1;` still loads).
- `Source/ForgedEngine.h`: voices (32 at any rate), the Hall (eight-line FDN), the Texture, Smash (3 bands), Punch, Drive, Low Cut,
  Width, the sub, the stereo fold-down, and a true-peak look-ahead limiter at -1 dBTP.
- `Source/ForgedDsp.h`: the kit's Dsp contract: parameters, MIDI, the window's bank and its undo, the meters, the pads saved with the session.
- `Source/ForgedRender.h`: the offline render (takes, stems, WAV files in stereo, 5.1 and 7.1), plain C++.
- `Source/ForgedParams.h`: 35 parameters (17 master, 16 pad levels, two switches), 12 presets (each with its kit), help.
- `Source/ForgedKits.h`: the eleven kits of sixteen pads that the presets load (written by `tools/forged_kits.py`, levels measured by
  `tools/forged_kits_cal.cpp`).
- `Source/ForgedProcessor.h`: saves the window's bank with the session and tells the host when the pads change.
- `Source/ForgedEditor.*`: the window on the kit's `sk::ui::Editor` (since 0.3.0; see "The window").
- `tests/forged_test.cpp`: every pad in stereo, 5.1 and 7.1; every mode and every knob at its ends; the Texture at its extremes; a 40-hit
  burst; seeds; true peaks per pad at Volume 85 and 150; a full voice pool; the level of four modes at 44.1 to 192 kHz; Drive gliding; CPU;
  every pad of every kit and 64 randomized pads (finite, sounding, under -1 dBTP at Volume 150, through the bank text).
- `tests/dsp_test.cpp`: MIDI on 7.1; latency and sample-accurate notes at every block phase and host block size; edits with the host
  stopped; undo, redo and one step per drag; forged1, forged2 and bad text; Notes 36 to 51 only; pad levels; the fold-down; takes; choke,
  solo and mute; Delay in beats; Land on end; the render's files; a preset loading its kit, Undo taking it back, and a program
  set while a session restores keeping the saved pads.

## Less distortion (0.5.0)
At the default preset every factory pad drove the master 4 to 7 dB into the limiter, and a layer's Grit added up to 11 dB of gain before a
hard fold. 0.5.0 makes Grit a soft saturation with no gain (unity at low level, a gentle fold only past 60 %), lowers the output into
the limiter by 4.8 dB, the master Drive default from 12 to 4 % and the Texture Drive default from 50 to 35 %. Now the pads go at most
2.5 dB into the limiter at the default Volume, most of them less, and the presets that used heavy drive (Trailer, Iron and rust) use about half of it.

## The Texture (after the Lyra-8 FX)
The Lyra-8 FX is a dual delay whose two lines share one feedback path and can modulate each other, followed by distortion; with feedback
up it gives metallic drones. Forged keeps the dry hit clean and runs a parallel send: a high-pass at 120 Hz, a drive (tanh), two allpasses,
then two short delays (7 to 90 ms, the second 1.47 times the first) whose times move with an LFO and with the signal itself, and a shared,
low-passed, saturating feedback loop that cannot run away. Controls: Texture (mix), Drive, Time, Feedback, Motion, Tone.

## How it plays
- **Pads**: MIDI notes 36 to 51 (C1 to Eb2 with C3 = 60), any channel, and again every 16 notes unless **Notes 36 to 51 only** is on
  (a parameter, off by default, so other notes can drive other instruments on the same track). Velocity scaled by Velocity. A note
  starts on its own sample.
  Factory pads: Sword slash, Sword clash, Staff twirl, Chain whip, Arrow flyby, Arrow into wood, Axe heavy swing, Body blow, Shield bash,
  Stone smash, Glass shatter, Trailer hit, Braam, Braam drop, Riser to hit, Suck to boom. Their levels are trimmed so the pads sit within
  about 8 LU of each other on the default preset (27 LU in 0.1.0).
- **Each pad**: a name (double-click to rename), Variation, up to four layers, Copy to (the copy gets its own name, "Name copy"),
  Restore (the pad as the preset's kit has it), **Randomize**, a **Level** (a host parameter, below), **Takes** (new every hit; the same every hit, a seed lock; or cycling through 2 to
  16 takes, a round robin, with a new seed on request), and a **Choke group** (1 to 8: a hit stops the other pads of its group with a
  10 ms fade).
- **Each layer**: type (Strike, Swing, Brass, Rise: a row of blocks in each type's colour) and mode (the row under it, plain text with an
  underline), its knobs (a knob that does nothing in a mode is hidden: Crush on Steel and Drum, Rattle on Body), Level, Pitch, Delay
  (0 to 8000 ms, or 0 to 16 beats of the host's tempo with **In beats**), Direction, Spread, Hall Send, Movement (static, fly-bys,
  front to back, orbits), **Mute**, **Solo** and **Land on end** (the layer starts where this take of the pad's riser, else its swing,
  ends, then adds its own Delay: Riser to hit and Suck to boom use it, so the hit lands on the end of the rise whatever its length).
  A new layer ("+ Add") starts as a Strike at its defaults.
- **Undo and Redo** (and Ctrl or Cmd + Z, Ctrl or Cmd + Shift + Z or Y) take back pad edits, 100 steps; a knob drag is one step.
  The master section is host parameters, so it has the host's own undo.
- **Bank**: save all sixteen pads as a `.forged` file (the same text as the session), load one, or put back the factory pads.
- **Render**: the chosen pad, 1 to 16 takes, in stereo, 5.1 or 7.1 (5.1 and 7.1 as WAVE_FORMAT_EXTENSIBLE with the speaker mask;
  default the track's own), 24-bit at the session's rate, with an optional stem for each layer that sounds. Each take runs from the hit
  (the limiter's look-ahead is taken off) to the end of its tail (until half a second stays under -84 dBFS, at most 30 s). A stem is
  one layer through the same Hall, Texture and finish with the same take's randomness, so it lines up with its take; the chain then
  reacts to that layer alone, so the stems summed come close to the take but are not equal to it. The files go to a folder of their
  own in the house's Forged renders folder and are dragged out all at once from the chip under Render (right-click to copy them
  elsewhere or show them). The newest 24 renders are kept, and a render once dragged out is never removed.
- **Output**: stereo (binaural is taken as stereo), 5.1 or 7.1, following the track; the kit's LFE Send feeds the sub. Instruments in the
  kit take no quad. **Fold to stereo** (a parameter) folds a surround track down to L and R (Lo/Ro: centre and surrounds at -3 dB, the
  LFE left out) before the limiter, to check a surround pad on headphones; leave it off for the real mix.
- **Presets** (0.5.0) each load a kit of sixteen pads with a master section to suit it: Forge (the factory pads), Battlefield, Trailer,
  Brass and braams, Whooshes, Fist fight, Stone and earth, Glass and ice, Iron and rust, Horror, Sci-fi armory and War drums. Undo takes a
  kit back. Pad levels and the two switches are kept. A host that sets the program while it restores a session (within 1.5 s of the
  state) does not replace the saved pads. The pads of each kit sit within about 7 LU of each other at its preset.
- **Randomize** (0.5.0) makes a new sound on the chosen pad from a recipe that holds together: two materials struck at once, a whoosh into
  a hit, a big stack, a braam over a drum, a riser or a suck that lands on a hit, or whooshes, with every mode and knob drawn from a range
  that sounds like something and Grit kept low. The Bank menu randomizes all sixteen. Undo takes it back.

## The window (0.3.0)
The house's wide Hand (`EditorSpec::frame = 3`, soft skin) with Forged's own accent, a hot iron red. Design size 900 x 624, scaled.
- **Plate**: the sixteen pads (C1 to Eb2) on the left; "Around you" in the middle (where the chosen layer sits and moves, the layers
  sounding); the chosen pad on the right: its name (double-click to rename), Play, fewer or more layers, Copy to, Restore, the layer tiles
  (generator, model, Mute and Solo; + Add), Silence all, Randomize, Bank, Notes 36 to 51 only and Fold to stereo. The gear holds the LFE Send.
- **Tabs** under the plate, in the order the sound flows: Pad and layer, then Master and render.
- **Pad and layer**: I the pad (Pad Level, Variation, Takes, Choke), II the source (Strike, Swing, Brass or Rise, the model and its
  controls), III the place (Level, Pitch, Delay with In beats, Direction, Spread, Hall Send, Movement, Land on end).
- **Master and render**: I the texture (Texture, Drive, Time, Feedback, Motion, Tone), II the hall (Hall, Size, Pre-delay), III the finish
  (Smash, Punch, Drive, Layer Grit, Velocity, Volume, Width, Low Cut, the limiter), IV the render (Takes, Format, Stems, Render the pad
  and the drag chip).
- Footer: the pad, the layer, the voices sounding, the output format and the limiter. Undo and Redo and the preset bar are the house ones.

## Automating a pad: why Pad Level
The pads are engine state, not parameters (a pad has up to four layers of up to ten knobs each). 0.2.0 makes one thing per pad a host
parameter, **Pad 1 Level** to **Pad 16 Level** (0 to 150 %, smoothed over 20 ms, default 100 %), so a mix can ride or mute each pad. A
"selected pad" macro set was not chosen: its meaning would change with the window's selection, which a host's automation lane cannot
follow. Everything else of a pad is saved with the session and has the window's undo.

## Inside, for 0.2.0
- **Rates**: every model runs at 44.1 or 48 kHz (the host rate divided by a whole number) and is interpolated up (Catmull-Rom), so the
  objects, the air and the lips sound the same from 44.1 to 192 kHz and a voice costs about as much at 192 kHz as at 48. Noise is
  scaled by sqrt(sr / 48000) so its level per hertz is the same at every rate (the audit's report wrote sqrt(48000 / sr); that would
  make it worse, since unit noise at a higher rate spreads the same power over more hertz). Brass and Strike constants (the steepener,
  the contact-time floor, grain gaps, crackle and snap decays) are in time units.
- **Master smoothing**: gains and mixes glide over 20 ms, Texture Time over 80 ms, Hall Size over 150 ms and Pre-delay over 100 ms
  (read between samples), all per sample. A render with no automation is bit-identical at every host block size; with automation the
  host gives one value per block, so renders at different block sizes still differ slightly (about 2.7e-3 at 512 samples against 32).
- **Limiter**: look-ahead 1.5 ms plus a true-peak window of 2 x 16 samples; latency 32 + 72 + 32 = 136 samples at 48 kHz (the 32-sample
  render block included), reported to the host.
- **Voices**: a hit never steals a voice younger than 50 ms or still waiting for its Delay; the quietest older voice fades out over 5 ms.
  A voice that produces a non-finite number is dropped before it touches the mix, and the master clears its loops if one ever goes bad.
- **The bank**: the window edits a copy on the message thread, which is also what the session saves, so an edit made while the host is
  stopped is saved; each edit reaches the audio thread whole through a lock-free triple buffer, and marks the session as changed.
  The pads text is written and read without the C library's number formatting, so a comma locale cannot change it; numbers that are
  not finite or out of range fall back to sane values.

## Checked offline (synthetic, no listening)
All numbers are from offline renders at 48 kHz unless a rate is named; nothing here was heard, and no DAW build was run.
- `forged_test`: all 16 pads finite in stereo, 5.1 and 7.1, unused speakers silent, seeds repeat and differ; every mode and knob end
  finite; the Texture finite at its extremes; sample and true peaks of every pad at -1.0 dBTP or under at Volume 85 and 150 (worst
  -0.99 dBTP); a full pool keeps all four layers of Suck to boom; Wood, Cloth, Low brass and Bowed within 0.25 dB from 44.1 to 192 kHz;
  Drive 0 to 100 at a block edge makes no step; worst pad 9 % of a core at 48 kHz.
- `dsp_test`: notes land 137 samples after they are played at every block phase and host block size (136 reported; a strike's first
  sample is silent); the rest as listed above.
- An audit harness outside the repo (every mode at 44.1, 48, 96 and 192 kHz, 16 takes each): loudness within 0.7 dB of 48 kHz and
  spectral centroid within 100 cents for every mode. 32 Glass strikes with Rattle and Crush: about 50 % of a core at 44.1 and 48 kHz,
  63 % at 96 and 74 % at 192 kHz, 32 voices at every rate. Brass players lock within about 6 cents at Blow 0.75 at every rate (low roots
  at Blow 0.1 run up to 22 cents sharp at 44.1 and 48 kHz).
- Not checked: how it sounds, any host, dragging files into a DAW, session save in a host.
- The window is drawn on Linux with the screenshot harness (both tabs): no layout faults.
