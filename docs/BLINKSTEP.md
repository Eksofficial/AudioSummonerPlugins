# Blinkstep - your sound on a disc that fails

Cantrips III, Rite 2.0 window (`plugins/cantrips3/Blinkstep`), free. An effect only: silence in is silence out. Engine `BlinkstepDsp.h`, game takes `BlinkstepRender.h` (both plain C++). Tests: `tests/t_blinkstep.cpp` (`a`, `b`, `c` run a third each). Takes MIDI (the kit's opt-in `kMidiInput`, `docs/KIT.md`).

Redesigned in 0.7.0: the stutter and gate workstation of 0.1 to 0.5 is gone (its history is in `VERSIONS.md`). Now it is a playback buffer that skips like a scratched CD, drags like a tape, drops data and decodes it wrongly. One dial, **Damage**, goes from a rare glitch to total collapse.

## How it is used
Put it on a track and turn Damage. NEW SEED until you like the glitches, KEEP to hold the turn you hear, GLITCH (or a MIDI note) to break it by hand, FREEZE to catch what just played. Everything on the window is the sound; the gear has the fine tuning.

## The disc and the plan
A turn is 16 sectors of one **Clock** length (1/2 to 1/32, 1/8T, or Free in ms). In time with the song the sector is read off the song position, so the same bar always breaks the same way.

`makePlans()` gives every sector a rank from the seed (0 breaks first, 15 last: fills and off-beats first, the downbeat last), a failure, and a die for all its details. `density` = 1.02 x Damage^1.25 of the ranks are bad. So turning Damage up **keeps the glitches you hear and adds more**. `severity` (0.55 x Damage^1.4 plus how far Damage is past the sector's rank) makes each one longer, finer, further and deeper. Above Damage 45 the other lanes join in the same sector (`second()`). The very first rank comes and goes by itself at the bottom of the dial (about one turn in five at 2 %, every turn from about 9 %).

**Vary** redeals some sectors from turn to turn: none on turn 1, about a third as much on turn 2, less on 3, all of it on turn 4 (A A' A'' B). 0 = the same turn for ever. **Keep** holds one turn (its number is the hidden saved setting `keptPat`, so sessions and presets keep it).

## The four failures (weights, side cells)
The weights are against each other; 0 = never. If they add up to less than 50 the whole disc has fewer bad sectors.
- **Skip** (read head): Stuck (a slice loops; the first pass is live), Ratchet (each quarter repeats twice as fast), Jump (back 1 to 8 sectors, to one with sound in it), Crawl (slices that move on by half their length).
- **Drag** (read head): Tape stop, Slew (drags and catches up, back in time at the end), Intervals (varispeed jumps in **Pitch Jumps**: Octaves, Fifths, Minor, Any), Reverse, Scrub.
- **Drop**: Dead (a gap; not over Damage 80), Chop, Held (one frame hangs and fades), Packets (some arrive, some are lost, some are covered with the last one).
- **Corrupt**: Crush (rate and bits in steps), Scramble (the spectrum upside down), Wrong law (the wrong decoder: quiet comes up, loud goes flat), Frames (21 to 35 ms frames in the wrong order, some backwards). The loudness is held to what went in (12 ms).

Glitches start on a sector to the sample and cut it into even parts (**Cuts**: coarse to fine). **Ticks**: 0 = every jump is a 5 ms crossfade; middle = tight cuts; from 30 up a short ring (2.3 to 4.2 kHz, about 1 ms, as loud as the sound just was) is added, and 100 is a hard cut. That ring is the only thing Blinkstep makes itself, and it follows the input's level.

**Throw**: every jump goes to another place, left and right by turns; a pan in stereo (the input's stereo is kept in the middle), all the way round in binaural, 5.1 and 7.1. **Mix**.

## Start On, GLITCH, MIDI, FREEZE
- Clock: the plan as above. Hits: a hit starts a new sector and may break it (the share of hits follows Damage) and up to 4 sectors after it; nothing breaks in between. MIDI: only notes.
- GLITCH (a held setting, automatable) breaks it on that very sample, at any Damage, and goes on at every sector while held. A held note does the same in every Start On; its name picks the failure (C to D Skip, D# to F Drag, F# to G# Drop, A to B Corrupt), its velocity the severity.
- FREEZE stops recording and loops the last 1, 2, 4 or 8 sectors; the plan goes on breaking them. If it is on already when audio starts, it waits until a full length of sound has come in.

## The takes
ARM keeps the next sound on the track (up to 10 s, saved with the session), or drop a file on the disc. The chip holds finished 24-bit files at the song's tempo: 4 or 8 takes (each another seed) or the Damage Ladder (one seed at 0, 25, 50, 75, 100: each step keeps the glitches of the one below; matched in loudness to the middle one). A take starts on the sector of the disc that puts the first glitches where the sound is loud. Seamless Loop: 1, 2, 4 or 8 bars, the sound going round, the end faded into the start (20 ms). Take Loudness -23, -18 or -14 LUFS under -1 dB. Mono Takes: no throws. Presets leave these four alone.

## The window
The disc: what came out, bar by bar, in the colour of what broke it (Skip amber, Drag violet, Drop red, Corrupt green, in blocks); the rim: the sectors that will break this turn, thicker = worse, thin inner lines = the lanes that join in; the pale line: the write mark; the white line: where the sound is read from, with its path; the teal spark outside: where round you the sound went (ahead at the top); the hub: the failure's name and which part of the sector it is in. SEED (top left) goes back to the seed before.

## Numbers
Latency 1.5 ms (the limiter), and at Damage 0 the output is the input to the bit. Buffer 5 s or more. Old sessions (before 0.7.0) open on the Default preset with their seed, kept sound, Output and Ceiling; their other settings are ignored (`upgradeState`).

Known: a glitch is decided at the start of a sector, so a fast move of Damage is heard from the next sector on. Freeze holds the buffer from the moment it is pressed, not from the bar line. In the takes MIDI counts as Clock.
