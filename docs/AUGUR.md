# Augur: the room-tone filler

Group `alternative`, a Rite (licence product 44, unchanged). Engine `AugurDsp.h` (namespace `aug`, plain C++), test `tests/t_aug.cpp`. 2.0.0 replaced the old ambience-event engine completely.

## What it is for
A dialogue edit cuts between takes, and the room under the voice stops with the cut: the track drops to silence, or to a different room. Augur learns the room's quiet sound once and tops the floor back up wherever the track holds less than that. Full in a gap, nothing under a voice, partial where the track already holds some of it.

## Teaching it a room
- Drop a few seconds of room tone on the card (a file, up to 30 s), or press LEARN, play it on the track and press LEARN again.
- Or switch on Auto Learn: it picks the quiet moments out of the dialogue itself (10 ms frames that are not silence and no more than 4 dB over a running floor that rises 0.3 dB a second; runs of them are kept, the first frame of each skipped; it keeps the first 20 s and re-measures at 1, 2, 4, 8 and 16 s). Turning it on starts a new lesson.
- The recording is measured in nine octave bands (62.5 Hz to 16 kHz): the average power of each, and how steady the whole is (the spread of 50 ms frame levels). The status line says if a word or a bump seems to be in it.

## How it fills
- The track (L + R) is measured in the same nine bands: mean square over a couple of periods of the band, up at once, down 30 dB over **Return**.
- Gain of a band = sqrt (1 - input power / learned power), times **Fill**. Silence gives 1, a band that already holds the floor gives 0. **Level** moves the learned floor.
- **Duck** is about the time for a band's tone to be 40 dB down when sound arrives. **Look-ahead** (Off, 10, 20, 40 ms; default 20) delays the track by that much (reported as latency) so the tone has left before the sound.
- The tone is the recording played without end: a grain reader that, every **Grain** seconds, crossfades to another place, choosing among six random places the one that lines up best with what is playing (so a 60 Hz hum stays a hum), crossfading equal-power for unlike places and linear for matching ones. The right side has its own reader; **Width** blends. Nine peaking filters set each band's gain, one overall gain follows the loudest band, **Tilt** darkens or brightens.
- **Tone Only** plays just what is added.
- The track itself is never altered (only delayed).

## 2.1.0: the tone
The recording is re-synthesised into a circular buffer (0.34 s frames, half overlap, new phases except at steady partials, bins held to 1.5 times their usual level), measured again, and played at **Room Level** (default -58 dBFS) when **Natural Level** is on (a room learned by Auto Learn keeps its level). No loop point, no repeat, and a cough or a bump in the recording comes out a few dB over the room instead of 16.

## Tested (synthetic noise with a 60 Hz hum as the room, band-limited noise as the voice)
Gaps filled to within 0.2 dB of the learned floor in bands 2 to 7; tone 17 to 25 dB down before a line arrives; nothing added under a line that holds the room; back to the floor within 1.4 s of a line's end at Return 250 ms; a room already present at its floor gets no doubling; a room 6 dB under the floor is topped up to within 1.4 dB; no repeat (correlation 0.07 at 3, 6 and 12 s), level within 0.5 dB over 30 s, hum within 0.5 dB; Auto Learn finds the floor within 0.1 dB across dialogue; same seed repeats; 0.3 % of one core. These show the maths. They do not show how it sounds on a real room (breath, mouth noise, a changing room, a hum that drifts).

## To do
A first build, then audition on real dialogue edits (room-tone jumps at cuts, noisy rooms, rooms with a hum, a train passing in the learned stretch) and tune from notes. Known limits: a learned room is one fixed colour (it does not follow a room that changes), the tone is a recording played in new order so a recording of a few seconds will start to sound repeated, and the input is measured as a mono sum.
