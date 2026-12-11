# Gurdy (0.1.0)

A medieval groovebox where every sound is synthesized, nothing sampled: eight instruments, a drone, a kit of twelve drums and foley
sounds, eight held punch-in effects and a 16-step pattern. Group `instruments` (new; workflow `build-instruments.yml`, `workflow_dispatch`
only), Build Set 4 by hand (85). Kit instrument (`SkInstrument.h`): MIDI in, stereo out, VST3. Free or paid is not decided; no licence key.

## Where it came from
A browser prototype (the handoff, then called Vellum: `dsp.js`, `page.html`, `index.html`). `reference/dsp.js` is an unchanged copy of its engine and
the source of truth for the sound. The prototype's plan asks for VST3, AU, CLAP and standalone; this repo builds VST3 only, so the others are
not here.

## Files
- `Source/GurdyEngine.h`: the engine, a line-for-line port of `dsp.js` (no JUCE). The prototype works in blocks of 32 samples, and so does
  the port, with the same order of operations, the same float storage and a seeded mulberry32 in place of `Math.random`. All voice and buffer
  memory is made in `prepare()`; nothing allocates on the audio thread.
- `Source/GurdyDsp.h`: the kit's Dsp contract around the engine: parameters, MIDI, the host clock, events from the window, the scope, and
  the pattern saved with the session (`saveExtra` / `loadExtra`, text starting `gurdy1;`).
- `Source/GurdyParams.h`: 52 parameters, 5 presets (Estampie, Processional, Tavern, Ride out, Empty), help text.
- `Source/GurdyEditor.*`: the window, 1280 x 840 at design size, in the house's Grimoire look (`docs/design-system`): ember for what
  is on, old gold for the pads and the kit's cells, blood for the punch-ins and the melody's cells, the house type and credit line.
- `tests/`: `reference.sh` (the port against `dsp.js`), `gurdy_test.cpp` (the plugin's own checks), the reference script and renderers.

## How it plays
- **Instrument** (8): Lute, Hurdy-gurdy, Shawm, Bagpipe, Recorder, Herald horn, Chant, Bells. Each has four shape controls (32 parameters,
  only the chosen instrument's four show), so switching instruments keeps each one's settings.
- **Key, Mode, Octave**: twelve keys, six modes (Dorian, Phrygian, Lydian, Mixolydian, Aeolian, Ionian), three octaves. The ten melody pads
  and the pattern's melody row are scale degrees, so they follow the key and mode.
- **Drone** on the root and fifth, with its own level.
- **Kit**: frame drum, frame slap, battle tom, tabor, tambourine, clapper, hooves, handbell, anvil, sword clash, huzzah, dragon, with Kit
  pitch, Kit decay and Kit level.
- **Punch-ins** (held): Repeat 1/8, 1/16, 1/32, Sink, Rise, Tape stop, Cathedral, Crush.
- **Effects**: Reverb and Size (the crypt), Echo and Repeats (the well), Consort (ensemble), Drive (the hearth), Volume.
- **Pattern**: 16 steps, twelve drum rows and a melody row (a degree, a hold or a rest). Record writes pads into the playing step.
  - Clock **Follow host** (default): the pattern plays while the host plays, at the host's tempo and on its bar (the step is worked out
    from the host's position every block, so loops and jumps land on the right step). Swing moves the odd 16ths.
  - Clock **Free run**: Play starts it at Tempo, on its own.
  - The pattern is saved with the session. A preset sets the pattern and the sound; user presets keep only the parameters, not the pattern.
- **MIDI**: channel 10 plays the kit from note 36 (the twelve pads, again every octave) and notes 24 to 31 hold the punch-ins; every other
  channel plays the instrument at the note played, velocity mapped to 0.3 to 1. MIDI notes are not recorded into the pattern (the prototype
  records only pads). CC and pitch bend do nothing (the prototype mapped CC 1 to 4 to the shape controls; use the host's MIDI learn).
- Events from MIDI and the window take effect at the next 32-sample block (0.73 ms at 44.1 kHz). Latency 0.

## Checks (offline, synthetic input)
- `tests/reference.sh`: the same 46 s script (each instrument, the whole kit, the pattern with swing, a scale change, all punch-ins, 40 bells
  stealing voices, a panic) rendered by `dsp.js` (node) and by the C++ engine. Largest difference: -121.6 dBFS at 44.1 kHz, -139.6 dBFS at
  48 kHz, bit-exact at 96 kHz; no NaN or infinity.
- `tests/gurdy_test.cpp`: every instrument from MIDI, kit and punch-ins on channel 10, the same seed gives the same sound, the host clock
  (steps within 32 samples of the grid, with and without swing), host stop, free run, pattern off, presets, the saved pattern round trip,
  Lock Randomness, Record, the voice cap (32). CPU on one core with the Estampie pattern, drone, a held four-note chord and all effects:
  4.4 % at 44.1 kHz, 4.8 % at 48, 9.9 % at 96, 17.6 % at 192.
- Window: built and drawn on Linux with the screenshot harness (0 layout notes).

## To do
- A build to play it in a DAW.
- Free or paid, and a licence product if paid.
- AU, CLAP and standalone, if wanted (the repo is VST3 only).
