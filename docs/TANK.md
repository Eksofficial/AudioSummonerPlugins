# Tank - a spring reverb you can kick, stretch, overheat and break

Cantrips III (`plugins/cantrips3/Tank`), free, Rite 2.0 window. For lasers, thunder, metal doors, horror and cartoon boings: clearly springs, not a hall. By itself it only sounds when the springs are kicked, plucked, pulled or let go; otherwise silence in is silence out. Engine `TankDsp.h`, game exports `TankRender.h` (both plain C++). Takes MIDI (`kMidiInput`, `docs/KIT.md`). Latency 72 samples at 48 kHz (the limiter).

**The springs.** One to six, each a delay with loss and a long chain of stretched all-pass filters in its loop, so every frequency travels at its own speed and every bounce spreads further. The chain works below the spring's transition frequency; a shorter plain loop carries the band above it. `specOf()` holds the six sets: Amp Tank, Studio Tank, Garage Door, Slinky, Bridge Cable, Wire Fence (transition 1.9 to 12 kHz, trip time, chain length, damping, colour, weight). The springs in one pan differ a little by the seed. Each has a place: across the stereo picture, round the speakers in 5.1 and 7.1 (centre and LFE carry only the dry sound).

- **Chirp**: the all-pass coefficient. Right: highs first, it falls (pew). Left: lows first, it rises (drip). 0: a plain echo. A laser is a short hit through one Bridge Cable with Chirp to the right (Blaster).
- **Stretch**: the springs' length, gliding, so what is ringing bends (+-60 is x1.5 / x0.66). **Pull** holds them by Pull Amount and lets go: they boing to rest. The jerk rings the coils (`twang()`), softer when pulled than when let go and louder the further, so springs at rest are heard too; springs that already ring loudly only bend. Pull Amount 0, a preset and a session that opens pulled make no sound. The pitch wheel and dragging a spring do the same.
- **Decay**: seconds to fall 60 dB, set at 500 Hz. **Tone**, **Width**.
- **Heat**: drive into a saturator inside the loop and feedback round a band at the **Howl Tone**; from about 70 it howls once a sound has set it off. The loop is bounded by the saturator, the output by the Ceiling.
- **Break**: wear, sag, then the springs snap one at a time with a crack, in an order the seed sets. `brokenCount()` and `breakFor()` tie the number to the parameter; SNAP and REPAIR only move Break, so they are saved and can be automated. A preset or a session that opens broken makes no crack.
- **Kick**: a shove to the pan. The springs swing as masses on springs and slap the pan's walls; each slap drives the coils and the pan's own modes. From the KICK cell, a click on the pan, a MIDI note (velocity is the force), the Kick switch (automation) or **Rattle** (loud hits on the track). Notes Tune Springs also sets the length from the note (C3 is the length you set).

**The screen.** The pan with its springs, drawn from the engine: what travels along each delay line, the swing, the pull, the wear and the heat. Click the pan to kick, click a spring to pluck it, drag one and let go. Broken ones hang. The strip below plots when each frequency arrives on the first trips.

**Game exports.** Drop a sound on the screen, or LOAD SOUND or ARM INPUT under the gear (up to 10 s, saved with the session). DRAG THE TAKES holds eight takes of it through the tank, DRAG THE KICKS eight kicks alone (Mix at least 60 there). Take 1 is your own settings; the others move by Vary Takes. The same seed gives the same files.

**Tests.** `tests/t_engine.cpp` (parts 1 to 3) and `tests/t_presets.cpp` (1 to 4), each with the part as argument, and `tests/t_pull.cpp` (every preset pulled and let go at rest); all on synthetic clicks, tones and noise.

Known: a full-force kick runs into the Ceiling (up to 8 dB over before it), so velocities above about 90 change the colour more than the level. Six Bridge Cables cost the most.
