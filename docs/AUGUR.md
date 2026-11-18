# Augur: one recording of an ambience becomes an ambience that never loops

Group `alternative`, a Rite (an augur's night sky on an old black card). Licence product 44 (`augur`). Engine: `plugins/alternative/Augur/Source/AugurDsp.h` (namespace `aug`, plain C++); test `plugins/alternative/Augur/tests/t_aug.cpp`. Engine tested offline on synthetic input; the editor is not compiled (no JUCE here); not built or heard.

## Use
Drop a long ambience on the card (forest, city, wind, a room, the sea; up to 45 s, mono is kept), or press **ARM INPUT** and play it on the track. Augur reads it once, then plays an endless version by itself (it does not need input). **OMEN NOW** (or a double-click on the card) places one event at once; **NEW ORDER** rerolls the order and timing; Lock Randomness keeps them. Gear: Width, Shuffle, Dry, Output, Ceiling, LOAD FILE, FORGET SOUND.

## How it works
1. **Find.** 10 ms frames of level; the **floor** is a one-second minimum smoothed over half a second. A frame is **active** when it is **Sensitivity** dB above the floor (and above -70 dBFS). Active frames with gaps under 40 ms are one **event**, given a 20 ms lead-in and a tail that runs until the level is back within 4 dB of the floor (at most 600 ms), and at most 3 s long; under 30 ms is dropped. Up to 64 are kept (the strongest), in time order. Each gets a **brightness** (zero crossings per sample, 0 to 1) and a **rarity** (the fewest events in any length-and-brightness bin divided by the count in its own bin, so every kind of event has the same total weight at Rarity 100 %).
2. **Bed.** The recording with each event replaced by an equal-length clean stretch taken from just before it (or after it, or the nearest clean place), with 30 ms equal-power crossfades at both edges; a soft gate down to the floor where there is no clean stretch. A stretch with no event is bit-exact.
3. **Play the bed.** Two read heads; every **Shuffle** seconds (a little random) the second head starts at a random place at least a quarter of the sound (or a segment) away and the heads crossfade equal-power over up to two seconds. **Width** reads the right channel up to 90 ms later than the left.
4. **Direct the events.** The gap to the next is `mean x ((1 - Regularity) x Exp(1) + Regularity)` with `mean = 60 / Rate` (at least 0.4 s). The pick is weighted `(1 - Rarity) + Rarity x rarity score` and never one of the last three. A placed event is read from the original recording at a speed of up to ±2 semitones x **Spread**, a level of ±3 dB x Spread, a place left or right by Spread, and a distance drawn up to **Distance** (quieter by up to 9 dB, low-passed from 17 kHz down to 1.2 kHz). Six at once at most.
5. **Out.** Dry + bed x Bed + events x Events, Output, a look-ahead limiter at the Ceiling (1.5 ms latency).
Sensitivity changes re-find the events and rebuild the bed 0.3 s after you stop turning it (the old bed plays meanwhile).

## Numbers (synthetic, `t_aug.cpp`)
8 placed events all found (9 found); every event at least 23.6 dB down in the bed; Rate 10 per minute placed 11; Regularity 100 % spread 0.000 s, 0 % 5.4 s; Rarity 100 % takes the rare kind from 20 % to 47 % of the picks; Sensitivity 3 / 8 / 18 dB found 32 / 9 / 8 events; Distance 100 % takes 8.9 dB off the highs; 212x real time.

## Not done
A render of a never-looping file to drag out (an `ExportSet`, as Quarrel and Plate have); stereo in memory (it is mono); a view of the events with their times for editing (drop one, keep one). To tune from real recordings: whether Sensitivity finds the events you would, whether the bed holds traces of removed events, whether the crossfade shows on tonal ambiences (hum), and whether Rarity needs a different curve.
