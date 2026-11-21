# Reaver - your own sound, thrown past you

Cantrips III Rite (`plugins/cantrips3/Reaver`). An effect only: it never generates a sound. Engine `ReaverDsp.h` (plain C++).

Signal path: input -> mono -> 3 bands (LR4 low-pass 180 Hz, high-pass 2.2 kHz) -> three delay rings -> per-ear Hermite reads (distance / 343 m/s for Doppler, plus the Woodworth ITD on the far ear) -> band gains (weight near, edge with speed) -> whip all-pass x4 on the edge -> speed-swept peak -> head-shadow low-pass -> level (closeness, Kinetic, flutter, Suction) -> gate and Gap -> Mix against the dry input.

Path: cubic Bezier through four nodes (metres, listener at 0,0, up = ahead), walked by a swing curve (Cleaver, Rapier, Polearm, Riser) or an orbit (Flail). Triggers: Loop (+ Rest, tempo sync locks to the song position), On Hit (transient detector against the input's own slow envelope, Sensitivity, Holdoff), Scrub (Position).

Suction and Gap act in the last stretch of the swing (its end is the hit). A trigger change starts from rest. Tests: `tests/t_reaver.cpp`.

## Momentum (1.7.0)
Four parameters appended (card IV): **Momentum**, **Combo Window**, **Fatigue**, **Alternate**. A swing that starts within the window of the last one is part of a combo (counted to 12; the effect reaches full at the fifth): up to 35 % faster, lows up to +80 %, highs up to +50 % at Momentum 100. Fatigue (0.17 per swing, fading over 5 s): up to 40 % slower, highs down to half, level down to 25 %, the Gap up to 50 % longer. Alternate mirrors every other swing (Left-Right) or picks a side by a fixed sequence (Random). The state restarts when the transport starts. At the defaults the sound is exactly that of 1.6.3. Tests: `tests/t_reaver.cpp` section 10. Not done: SAVE COMBO export, Link signals.
