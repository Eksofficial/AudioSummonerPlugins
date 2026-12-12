# Gurdy (0.2.0)

A medieval groovebox where every sound is synthesized, nothing sampled: eight instruments, a drone, a kit of twelve drums and foley
sounds, eight held punch-in effects and a 16-step pattern. Group `instruments` (new; workflow `build-instruments.yml`, `workflow_dispatch`
only), Build Set 4 by hand (85). Kit instrument (`SkInstrument.h`): MIDI in, stereo out, VST3. Free or paid is not decided; no licence key.

## Where it came from
A browser prototype (the handoff, then called Vellum: `dsp.js`, `page.html`, `index.html`). `reference/dsp.js` is an unchanged copy of its engine and
the source of truth for the sound. The prototype's plan asks for VST3, AU, CLAP and standalone; this repo builds VST3 only, so the others are
not here.

## Files
- `Source/GurdyEngine.h`: the engine, ported line for line from `dsp.js` (no JUCE). The prototype works in blocks of 32 samples, and so does
  the port, with the same order of operations, the same float storage and a seeded mulberry32 in place of `Math.random`. All voice and buffer
  memory is made in `prepare()`; nothing allocates on the audio thread. Since 0.2.0 the engine fixes the prototype's faults (below);
  `Engine::proto = true` keeps the prototype's behaviour and is set only by `tests/reference_render.cpp`, so `reference.sh` still checks the port.
- `Source/GurdyDsp.h`: the kit's Dsp contract around the engine: parameters, MIDI, the host clock, events from the window, the scope, and
  the patterns saved with the session (`saveExtra` / `loadExtra`, text starting `gurdy2;`; `gurdy1;` from 0.1.0 still loads).
- `Source/GurdyParams.h`: 55 parameters, 5 presets (Estampie, Processional, Tavern, Ride out, Empty), help text.
- `Source/GurdyExport.h`: plain C++, no audio thread: the pattern or chain as a Standard MIDI File, and the offline stem render.
- `Source/GurdyProcessor.h`: user presets that carry the patterns, undo and redo of pattern edits, the MIDI and stem files.
- `Source/GurdyEditor.*`: the window, 1280 x 960 at design size, in the house's Grimoire look (`docs/design-system`): ember for what
  is on, old gold for the pads and the kit's cells, blood for the punch-ins and the melody's cells, the house type and credit line.
- `tests/`: `reference.sh` (the port against `dsp.js`), `gurdy_test.cpp` (the plugin's own checks), the reference script and renderers.

## How it plays
- **Instrument** (8): Lute, Hurdy-gurdy, Shawm, Bagpipe, Recorder, Herald horn, Chant, Bells. Each has four shape controls (32 parameters,
  only the chosen instrument's four show), so switching instruments keeps each one's settings.
- **Key, Mode, Octave**: twelve keys, six modes (Dorian, Phrygian, Lydian, Mixolydian, Aeolian, Ionian), three octaves. The ten melody pads
  and the pattern's melody row are scale degrees, so they follow the key and mode.
- **Drone** on the root and fifth, with its own level. It always tunes to 48 + the key's root (0.1.0 could play an octave higher after a restart).
- **Kit**: frame drum, frame slap, battle tom, tabor, tambourine, clapper, hooves, handbell, anvil, sword clash, huzzah, dragon, with Kit
  pitch, Kit decay and Kit level. A pad plays louder the higher up it is clicked (foot 0.25, top 1.0).
- **Punch-ins** (held): Repeat 1/8, 1/16, 1/32, Sink, Rise, Tape stop, Cathedral, Crush. Each crossfades in and out over 5 ms.
- **Effects**: Reverb and Size (the crypt), Echo and Repeats (the well), Consort (ensemble), Drive (the hearth, level matched), Volume.
- **Playing row** (new in 0.2.0): Bend range (0 to 24 semitones, default 2), Mod wheel to (Off or one of the instrument's four shape
  controls, default Shape 1; the wheel pushes that control towards 100 %), Bells damping (0 to 100 %, default 0: a bell rings out after
  note-off as before; higher damps it on note-off). These three and Clock and Play are kept when a preset loads.
- **Patterns**: four patterns, A to D, each 16 steps, twelve drum rows and a melody row (a degree, a hold or a rest).
  - Step numbers over the grid; beats are marked.
  - A drum cell: click on or off; right-click toggles its accent (a notch in the corner). An accented step plays 1.3 times as loud.
  - A melody cell: click steps up through rest, hold, 1 to 10 (Shift+click steps down), drag up or down, turn the mouse wheel, or
    right-click for a menu of Rest, Hold, every degree with its note name, and Accent.
  - The A to D buttons pick the pattern. While the pattern plays, the change waits for the next bar (the button blinks, the display says
    "X next bar"). "Copy to" copies the shown pattern to another.
  - **Chain**: a row of 16 slots under the grid (click to cycle empty, A to D; Shift+click back; right-click for a menu). With Chain on,
    each bar plays the next filled slot. On the host clock the chain follows the song position (bar number modulo the chain length), so a loop
    or jump plays the right pattern; in free run it moves on one slot a bar.
  - **Undo / Redo** (buttons, Ctrl or Cmd+Z, Ctrl or Cmd+Shift+Z or Y): every cell edit, Clear, Copy to, chain edits, a recording pass and a preset
    that replaces patterns, up to 100 steps. Mouse wheel turns on one cell count as one step.
  - **Record**: while Record is on and the pattern runs, pads and MIDI write into the pattern, quantised to the nearest 16th (a hit in the
    second half of a step goes to the next). Channel 10 goes to the drum rows; other channels write the melody row, each note moved to the
    nearest degree of the mode and folded by octaves into the ten degrees. Velocity 112 or more writes an accent.
  - Clock **Follow host** (default): the pattern plays while the host plays, at the host's tempo and on its bar. The step is worked out from
    the host's position for every sample of the block, so steps land on the first sample at or after their time whatever the block size.
    Play then reads "Pattern on" / "Pattern off" (it only arms the pattern) and the Tempo box is read-only and shows the host's tempo.
  - Clock **Free run**: Play / Stop starts it at Tempo, on its own. Swing moves the odd 16ths in both.
  - The patterns, the chain and the pattern playing are saved with the session.
- **Presets**: a factory preset sets the sound and the patterns. If you have edited a pattern since it was loaded or saved, the window asks
  first: load the preset's patterns, keep yours and load only the sound, or cancel. **User presets save the four patterns and the chain
  too** ("Save as new (with patterns)"); there is no separate .gurdy file. A user preset saved by 0.1.0 has no patterns and leaves yours alone.
- **Drag out** row:
  - **MIDI**: drag the chip into the DAW to get the shown pattern (or, with Chain on, the whole chain) as a type-1 MIDI file at the
    current tempo with swing: a melody track (channel 1, at the instrument's key, mode and octave, holds lengthen notes, accents velocity
    127) and a kit track (channel 10, note 36 + pad, the same map Gurdy plays). Right-click shows the folder.
  - **Stems**: pick 1, 2, 4 or 8 bars and the host's tempo or the Tempo box, press Render stems. A background thread renders the pattern
    (or chain) offline with its own copy of the engine: five 24-bit WAVs, full mix, drums, melody, drone and FX returns (reverb, echo,
    consort and the punch-in path), at the host's sample rate. It renders the loop once to fill the reverb and echo tails, then keeps the
    second pass, so the files loop seamlessly. Progress shows on the button (press again to stop). Then drag the Stems chip into the DAW.
    Files go to the user's application data folder, `Audio Summoner/Renders/Gurdy` (on macOS under Application Support). Gurdy has no
    multi-output bus (the kit instrument is stereo out only), which is why stems are files.
- **MIDI**:
  - Channel 10: from note 36 the twelve pads, again every octave; 35 (GM kick) plays the frame drum, 34 (metronome bell) the handbell,
    32 and 33 (metronome clicks) the clapper; 24 to 31 hold the punch-ins; 12 to 15 pick pattern A to D (at the next bar while playing).
  - Every other channel plays the instrument at the note played, velocity 0.3 to 1. Pitch bend (Bend range), mod wheel (CC 1, Mod wheel to),
    sustain pedal (CC 64), Reset All Controllers (CC 121).
  - All Notes Off (CC 123) releases the notes (and the punch-ins on channel 10); All Sound Off (CC 120) silences everything with a 5 ms fade, tails
    included, and lets go of the punch-ins.
- Events from MIDI and the window take effect at the next 32-sample block (0.73 ms at 44.1 kHz). Latency 0.

## Changes from the prototype (0.2.0)
The prototype's own faults, found by the 2026-12-12 audit, are fixed in the plugin and kept only under `Engine::proto` for the reference test:
- A host re-prepare (buffer or rate change) no longer resets the pattern to Estampie; the factory pattern loads once, in the constructor.
- Tape stop starts from the newest sample and fades in, so it never plays stale audio from the ring.
- Punch-ins crossfade in and out over 5 ms; the Cathedral's return and feedback ramp; Sink and Rise start from a clear filter and hold
  their cutoff while fading out.
- Shawm and Bagpipe voices carry no DC (the pulse's mean is taken off, then a 10 Hz blocker per voice).
- Gains and mixes are smoothed per sample; the echo time glides when the tempo changes.
- Drive crossfades in and is level matched.
- The lute's string loop uses a first-order Thiran allpass and compensates its loop filter, so every note decays at its design time and
  high notes keep sounding, at every sample rate.
- The drone always tunes to 48 + root.
- Stolen voices, a retriggered Huzzah or Dragon and Panic fade out over 3 ms instead of stopping dead.
- The host clock is counted per sample from the transport, so output does not depend on the host's block size.
- Smaller: a factory preset's pattern is staged and applied on the audio thread (no unlocked write); huge numbers in a saved pattern
  are clamped; a newer pattern format is read as far as this version knows it; GM note 35 no longer plays the Dragon; All Sound Off silences.

## Checks (offline, synthetic input)
- `tests/reference.sh`: the same 46 s script (each instrument, the whole kit, the pattern with swing, a scale change, all punch-ins, 40 bells
  stealing voices, a panic) rendered by `dsp.js` (node) and by the C++ engine with `proto` on. Largest difference: -121.6 dBFS at 44.1 kHz,
  -139.6 dBFS at 48 kHz, bit-exact at 96 kHz; no NaN or infinity.
- `tests/gurdy_test.cpp`: every instrument from MIDI, kit and punch-ins on channel 10, the same seed gives the same sound, the host clock,
  host stop, free run, pattern off, presets, the saved patterns round trip (gurdy2 and gurdy1), Lock Randomness, Record, the voice cap
  (32); since 0.2.0 one check per audit bug (B1 to B11) and per new feature (Bells damping, bend, mod wheel, sustain, record from MIDI,
  patterns and chain, pattern change by MIDI note, accent, MIDI file, stems, cancel). CPU on one core with the Estampie pattern, drone, a
  held four-note chord and all effects: 4.5 % at 44.1 kHz, 4.8 % at 48, 9.0 % at 96, 17.5 % at 192.
- The audit harness (22.05 to 192 kHz, host blocks of 1 to 2048, fuzz, allocation counter) was rerun on 0.2.0: no NaN, no allocation on
  the audio path, output identical across block sizes, step onsets on the first sample at or after their time.
- Window: drawn on Linux with the screenshot harness (1280 x 960): no layout faults.

## Known limits
- Lute notes above about note 90 are up to 5 or 6 cents sharp (the allpass's tuning error at high pitch).
- At transport start with 1-sample host blocks the first step can be up to 19 samples late (the engine renders 32 samples ahead).

## To do
- A build to play it in a DAW: hear the fixes, try drag and drop of MIDI and stems, the preset question, undo keys, host loops with the chain.
- Free or paid, and a licence product if paid.
- AU, CLAP and standalone, if wanted (the repo is VST3 only).
