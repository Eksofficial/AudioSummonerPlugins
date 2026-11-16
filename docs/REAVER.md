# Reaver - your own sound, thrown past you

Cantrips III Rite (`plugins/cantrips3/Reaver`). An effect only: it never generates a sound. Engine `ReaverDsp.h` (plain C++).

Signal path: input -> mono -> 3 bands (LR4 low-pass 180 Hz, high-pass 2.2 kHz) -> three delay rings -> per-ear Hermite reads (distance / 343 m/s for Doppler, plus the Woodworth ITD on the far ear) -> band gains (weight near, edge with speed) -> whip all-pass x4 on the edge -> speed-swept peak -> head-shadow low-pass -> level (closeness, Kinetic, flutter, Suction) -> gate and Gap -> Mix against the dry input.

Path: cubic Bezier through four nodes (metres, listener at 0,0, up = ahead), walked by a swing curve (Cleaver, Rapier, Polearm, Riser) or an orbit (Flail). Triggers: Loop (+ Rest, tempo sync locks to the song position), On Hit (transient detector against the input's own slow envelope, Sensitivity, Holdoff), Scrub (Position).

Suction and Gap act in the last stretch of the swing (its end is the hit). A trigger change starts from rest. Tests: `tests/t_reaver.cpp`.
