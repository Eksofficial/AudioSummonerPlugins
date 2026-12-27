# Acolyte

A free phrase player: a VST3 effect with MIDI out, placed before Cabal (or any instrument) on the same track. It was made to
try Cabal's presets without a keyboard. Audio passes through unchanged.

- **Styles**: one for each Cabal preset type, and the factory presets are those fourteen. The plugin cannot see which preset
  Cabal has loaded, so the Style is chosen by hand. Sound-effect styles are timed in seconds after the key holds Cabal's
  presets were made with; Pads, Basses and Keys and Plucks are timed in beats. C3 = 60.
- **Melodies**: four named ones per style (`AcolyteMelodies.h`; the first is written in the engine), and Cycle.
- **Free or with the host**: with Follow Host off it plays whenever Play is on, at its own tempo. With it on, Pads, Basses and Keys start on the host's bar lines (four beats to a bar) and start over after a loop or a jump.
- **MIDI**: notes and the mod wheel on channel 1. Keys are let go when Play, the style or bypass changes.
- **Code**: `AcolyteDsp.h` (plain C++, the phrase writer), `tests/acolyte_test.cpp`. The kit's opt-in MIDI output is
  `Traits::kMidiOutput` with `Dsp::takeMidi`, and `SUMMONER_MIDI_OUT_<Name>` in `plugin.cmake`.
