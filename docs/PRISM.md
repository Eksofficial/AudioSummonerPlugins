# Prism 3.0

A delay made of one network of up to eight echoes, in Pillars (`plugins/console/Prism`, paid, plugin code `Prsm`). Mono, stereo, 5.1, 7.1 and the
monitor key. 3.0.0 replaced the four-line delay: sessions from 2.x open, but keep only Time, Feedback, Mix and the few controls whose meaning is the same.

## Using it
**MAIN.** The glass shows the echoes from the sound (left) to the end of the pattern (right). Pick a lane under it (TIME, LEVEL, PITCH, FILTER,
PLACE) and drag the echoes; drag across to draw them all; double-click puts one back. RESET, RISE, FALL, ZIGZAG and DICE shape the lane shown.
- **Time** is the length of the pattern (free, or a Note with Tempo Sync). **Echoes** 1 to 8; with 1 it is a plain delay.
- **Pattern**: 0 a tight strum just before Time, 50 even, 100 uneven (`echoPos` in `PrismParams.h`, used by engine and window).
- **Feedback** sends the whole pattern round again.
- **Routing**: Parallel (one tape, eight reads), Ping Pong (each repeat swaps sides), Cascade (each echo feeds the next, so pitch and reverse add
  up), Adrift (Cascade crossing sides and wandering in time).
- **Delay Mode**: Fade, Doppler, Shimmer, De-Shimmer; **Interval** is the shimmer step (1 to 12 semitones).
- **Reverse** turns the echoes backwards one after another. **Colour** and **Depth**: one effect in the loop.
- **Freeze** repeats the last Time of the delay; change Time to repeat more or less of it. **Purge** empties it.

**EXTRAS.** The room (drag an echo's dot), Echo Path, Step, Radius, Rear Level, Distance, Grain; Humanize, Glide, Wobble Rate; the duck; Freeze
Length, what happens when the song stops, Ceiling.

## How it works
- `PrismDsp.h`. Parallel and Ping Pong read one stereo tape at eight places; the loop is the read at Time. Cascade and Adrift are a chain of tapes.
- The colour is applied to what is written to the tape, so each repeat passes it once more. It never has more than unity gain for quiet sound;
  what a driven colour takes off is given back on the output.
- Pitch (`EchoReader`): one head at another speed that, at the end of a window of up to 40 ms, jumps to where the waveform matches and crossfades.
  A pitched echo's time therefore moves by up to about 20 ms either way.
- A change of Routing fades the echoes out, empties the tapes and fades in (40 ms).

## Tests
`tests/t_prm.cpp`: echo times, the repeats, pitch in cents (12, 7, 3, -5, -12, 19; shimmer; cascade), every colour and routing at Feedback 100,
freeze and purge, clicks on changes, every preset, 5.1 / 7.1, sample rates, CPU (`... cpu` for the speed only).

## Known limits
- The pitch figures are from steady tones. On noisy or very percussive sound the splice has less to line up with.
- CPU at the most it can do (8 pitched echoes, Metal, Shimmer, 7.1), one server core: about 6 % at 48 kHz and 10 % at 96 kHz.
- Preset levels were set by numbers, for tuning by ear.
