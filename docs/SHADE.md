# Shade (working name)

Always listening; GRAB keeps the last 2 to 30 s of what came in and reads it. An effect with MIDI in and out
(`plugins/alternative/Shade`), wide Rite window, grimoire look. Free for now.

## What it does
- **Read as**: Notes (one line, with bend and volume lanes), Chords, Drums (kick, snare, other), Effect (movement of a
  sound with no note: bend, level, lows, mids, highs, grit, width, brightness), MIDI in (the keys played into it).
- **Keys play**: Slices (16, from MIDI note 36), Pitched (middle C = as it was), Ghost (Shade's replay of what it heard:
  soft saw notes, three small drums, or the movement on a dropped SOUND or a built-in one).
- **Out**: drag MIDI (notes: pitch bend range 12 and CC11; effect: a held C with bend range 24, CC11, 74, 20, 21, 22, 1, 23),
  the grab as WAV, or a rendered ghost. The ghost also sends MIDI live.
- LOAD, or a file dropped on the window, reads a sound as if it had just been grabbed (first 30 s).
- A MIDI file dropped in (first 60 s) becomes what was heard: notes with pitch bend (range from the file, up to 12 st)
  and CC11, chords if notes overlap, drums on channel 10, or movement if it has CC20 to 22 (Shade's own effect MIDI).
  There is no audio then: every key plays the ghost.

## Files
| File | What |
|---|---|
| `ShadeDsp.h` | the recorder (34 s ring), GRAB into sound memory (slot 0 L, 1 R, 2 the SOUND), keys, ghost, MIDI out |
| `ShadeAnalyze.h` | pYIN, hits, note ends, lanes, movement, drums, slices, MIDI file writer |
| `ShadeNet.h`, `ShadeNetData.h` | chords: Basic Pitch run in plain C++ (Apache 2.0, `docs/licenses/`) |
| `ShadeScore.h` | what was heard: saving, quantize, the ghost's voice, MIDI |
| `ShadeRead.h` | a take into a score (the window runs it on its own thread) |

The listening runs while the window is open; what it found is saved with the session, so keys work with the window shut.
Lock Randomness also holds the grab (no new GRAB while it is on).

## Test
`g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Shade/Source plugins/alternative/Shade/tests/t_shade.cpp -o t_shade && ./t_shade`

## How well it hears (2027-01-01, generated clips of sampled instruments, VSCO 2 CE, CC0; not the clips the settings were chosen on)
- Notes: F 0.96 clean, 0.94 in a room (start within 100 ms), 358 of 378 notes found. Weakest: contrabass about 0.80,
  clarinet 0.83.
- Bend lane: median 3 cents on sung lines; volume lane matches at 0.99.
- Chords: F 0.91 clean, 0.90 room (the same as the original model).
- Drums: 186 of 192 hits, 158 of those 186 called the right drum.
- Effect bend, on synthetic whooshes, drops and growls with a known curve: median 0.02 semitones, worst kind (whoosh) 0.4.
- On the Low End demo's sound effects notes don't mean much; use Effect or Slices.
