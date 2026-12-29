# Revenant - the classic reverse reverb of the whole sound

Group `alternative`, a Rite. Engine `RevenantDsp.h` (plain C++; uses `aether::Engine` for the pitch, via a relative include of `../../Aether/Source/AetherEngine.h`).

## The effect
Reverse the sound, reverb it, let the reverb ring out (the Tail), reverse it. The result is N + Tail long, starts Tail before the sound and carries on under all of it. `rev::Reverser` does it in steps (Live, audition) or `rev::renderWet` all at once (the editor's render thread): 100 % wet, the sound belongs at Tail (+ Gap). Test `tests/t_revenant.cpp` checks it against an independent classic render.

## Live (look-ahead)
The plugin reports a latency L. A phrase is found (onset, then Pause of quiet), taken whole (up to Longest Phrase), and its reverse reverb is made a few samples per call and written into the output timeline starting Tail + Gap before the phrase. Needs L >= phrase + Tail + Gap + Pause + 0.45 s; Tail and the longest phrase are shortened to fit.

## Modes
Render (default): ARM INPUT records the next sound (memory slot 0, saved with the session) or drop a file; the editor's TakeSet renders one take, 100 % wet. AUDITION plays the whole sound with its swell on the track. Latency 0, the track passes through. Live: as above. Since 2.7.0 the audition plays the dragged render itself: the editor hands it over (`Dsp::offerTake`, `rev::Take`) and the engine adds the voice at the take's start. A take made from another sound is refused; without one the streaming engine plays as much as it holds (about 10 s with the tail).

## The old Tension mode (2.0.0 to 2.8.1)
Taken out of the window, the presets and the help in 2.9.0. Mode still has its third value and the 12 `t...` parameters stay in their places, so that automation keeps its targets and a project saved in Tension plays as it did (`RevenantTension.h`, `tests/t_tension.cpp`). Do not remove or reuse them. A project keeps the number of its preset: `presetList` in the state says which list it counts in, and `rev::presetFromList1` moves an older number.

## Window (2.9.0)
The wide Rite of `SkRiteWide.h`, 880 x 640: Render and Live across the top; the disc and YOUR SOUND (ARM INPUT, AUDITION, LOAD, FORGET, the drag chip) on the left; on the right THE SWELL (eight large dials in two rows), ONLY IN LIVE (dimmed in Render) and LEVELS. The gear has only Light mode and Lock random.
