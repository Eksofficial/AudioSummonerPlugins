# Thalassa (Alternative): the sea around you

Underwater ambience and propagation. Put any sound in the water at a range and depth, add a synthesised bed (ocean, ships, ice, vents, shrimp, sonar, bubbles), and have creatures called from far away (your own recordings, plus four built-in fantastical voices). Group `alternative`, wide Hand (`frame = 3`, six cards), dark "horror" palette. Replaces Leviathan for this use; Leviathan stays.

Files: `plugins/alternative/Thalassa/Source/` (`ThalassaParams.h`, `ThalassaDsp.h` plain C++, `ThalassaProcessor.h/.cpp`, `ThalassaEditor.h/.cpp`), test `tests/thalassa_test.cpp`.

## The place (physics, `tha::water`)
- Paths of the input: direct, surface echo (inverted, weaker when rough), seabed echo, seabed-surface double bounce; delays from the image method with c = 1500 m/s (Range, Source Depth, Listener Depth, Seabed).
- Absorption: Thorp curve; the lowpass sits where the loss over the range reaches 3 dB. `kAbsBoost` (6) exaggerates it, Murk and Channel stretch it further. `kLossScale` (0.5) halves the spreading loss so far sounds stay audible. Both are tuning constants.
- Channel: longer, hollower tail (Fdn8 send and RT60). Waver: slow modulation of the echo delays. Murk: scatter, duller far distance.
- Perspective: Open Water; Swimmer (head breaks the surface: water thins, dry air path and a splash; Enclosure sets how often); Hull (lowpass, steel modes, groans, ticks); Diver (helmet voicing and comb, breath cycle, bubbles).

## The bed
Ocean (brown rumble, shipping hum, surface hiss that fades with listener depth), Ships (slow passes: engine harmonics, blade-rate cavitation, small Doppler, pan sweep), Ice (stick-slip creaks, falling cracking chirps), Vents (throbbing rumble and hiss), Crackle (snapping shrimp), Sonar (pings and their echoes; PING button), Bubbles (Minnaert resonators: from your hits, ambient, and the diver's breath).

## Ambience loops (1.1)
Slots 8-11 hold your own underwater ambiences (up to 15 s each, saved with the session). Each loops seamlessly (1.5 s crossfade), all the time, placed round you, through murk and perspective; Loops sets the level. Bubbles are bursts of log-normal-sized Minnaert resonators (about 4 mm), not single pings.

## The deep
- Recordings: 8 memory slots, up to 16 s each, saved with the session (RECORDINGS button or drop files on the plate). Each call picks a loaded slot (never the same twice running), a pitch (Size +-1.5 st), a distance (20-100 % of Creature Range), a depth, a direction, and a travel time (Travel Time scales distance / 1500 m/s, up to 14 s).
- Fantastical: Groan, Knock, Swell, Wail (weights 4/3/3/2). Synthesised, so keep them far away.
- Calls: Wandering (every Gap seconds on average), Input Hits (answers a hit 0.8-3.5 s later), Button Only (CALL).

## Editor
Plate: Perspective list and Width on the left; the cross-section (rays, surface, seabed, motes) and the sonar scope (rings, sweep, source, ships, creature blips, eyes for fantastical ones, pings) in the middle; Calls, Size, CALL, PING and RECORDINGS on the right. Cards: The Place, The Water, The Bed, The Small Things, The Deep, The Seal. Gear: headphones, LFE, lock randomness, RESEED.

## Status
1.0.0: engine tested offline (every preset in stereo, 7.1 and binaural: no NaN, levels, 2-5 % CPU, seeds repeat). Editor written from the Loot and Coven patterns, not compiled (no JUCE here), not built, not auditioned. Tune from listening notes: `kAbsBoost`, `kLossScale`, the bed levels and the creature levels.
