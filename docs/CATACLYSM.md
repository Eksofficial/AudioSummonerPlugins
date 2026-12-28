# Cataclysm: one dial that makes any sound heavier

`plugins/alternative/Cataclysm`, group `alternative`, 3.0.0 (a paid product, licence product 46, 30 CAD). A small window in the grimoire look with one dial, **Heavier**. The plan the user approved, with the choices: the Claude Doc "Cataclysm round 1: one dial, Heavier" (2026-12-28).

## What it does
"Heavier" is more low end for the same loudness. At every moment the engine (`CataclysmHeavy.h`) compares the low band (under 120 Hz) with the body (120 to about 1200 Hz; hiss and "s" sounds count little), moves that balance toward deep by the dial (never less than 9 dB at 100 %, up to 24 for a thin sound) and fills the gap with what suits the sound:

| The sound | What it gets |
|---|---|
| all | a wide first-order lift under 260 Hz (5.5 dB at 100 %) and the top eased down (3 dB) |
| few lows, no clear note | a **thump**: its body, rectified and band-passed at 38 to 80 Hz, so it follows every hit |
| few lows, a clear note | a sine one, two or three **octaves** under it (a divider reads the note; the octave stays through vibrato and starts afresh on each hit) |
| deep already | no layer: its own lows are **lifted** (6 dB at most) and their tail is held up (7 dB at most) |

Then the K-weighted loudness is held to the input's, less 30 % of what that takes off (1.5 dB at most, or full mixes go dull), and a bass-safe true-peak limiter stands at the Ceiling. At 0 % the output is the input, delayed (the limiter rests too, unless Output is above 0 dB). The balance has a memory of about 0.1 s and the level hold 1 s; nothing is learnt.

**Channels.** All share one decision and one level hold; each pair (L R, C, Ls Rs, Lsr Rsr) makes its layer from its own sound. The LFE counts as low end and only follows the hold. A mono track plays on both sides. An LFE-only track arrives as mono and is treated as a deep sound.

**Do not** make the sound wait for its layer to bring the thump closer to the hit: 4 ms was tried and a voice's own lows then cancel with the layer (the low end goes down). The smoothing constants are set per sample rate; keep it so.

## 2.x sessions and presets
2.x was on sale, so it is kept whole: its engine (`CataclysmClassicDsp.h`) and table (`CataclysmClassic.h`), namespace `cat2`, unchanged. `CataclysmDsp.h` runs the one in use (a 30 ms fade when the switch is thrown) and reports 12 ms for both, so switching moves nothing in time.
- The parameter `classic` is new. A session without it was saved by 2.x: `CataclysmTraits::upgradeState` turns it on and moves Amount onto the dial (`amount` keeps its id: 0 to 150 became 0 to 100, so a lane drawn in 2.x moves the same way). `upgradePreset` does the same for preset files.
- The 24 other parameters keep their ids, ranges and automation; the host lists them as "2.x ...". They do nothing on the new engine, except Output, Ceiling and Hear Added Only (Solo Added in 2.x).
- The window says "Made in 2.x: playing its old sound" with a button for the new one; the gear then has a row to go back. **Load a 2.x preset** is in the gear when there are saved ones. The 25 factory presets are gone as a list; a session that used one has its values.
- Left alone: in the 2.x engine the cooldown of a hit sits inside a comment, so with Drop up the drop restarts for as long as a hit lasts. Putting it right changes old sessions (and fails `t_classic.cpp`).

## Window
380 x 400 (opens at 437 x 460): the dial on a blot of ink with a word for the amount (untouched, a touch, solid, massive, crushing), a bar from light to heavy (a ring where the sound stood, a diamond where it stands) and one sentence that says what is being done. The gear: Output, Ceiling, Hear added only, 2.x sound (sessions from 2.x), Load a 2.x preset, Light mode. `CataclysmEditor.h` is a component of its own in `sk::rite::Window`; no preset bar.

## Tests
`tests/t_heavy.cpp` (the dial, the switch, the table), `tests/t_classic.cpp` and `tests/t_multi.cpp` (the 2.x engine, as in 2.6.1). On nine synthetic sounds: heavier at every quarter of the dial, loudness within 1.3 LU at 50 % and 2.5 at 100 %, hits alike, the same 24 dB down, no harmonics on a long 45 Hz note, a gain on voices from 75 to 330 Hz, the same at 44.1, 48 and 96 kHz, and all 25 of the old presets bit for bit through the switch. Also run on 20 recordings (speech, two music mixes, trumpet, animals, gongs, glass, an explosion): heavier at every quarter, loudness within 1.6 LU at 50 % and 2 at 100 %. Cost: about 1 % of a core in stereo, 2.5 % in 7.1 (2.x: 6.6 %).

## Known and weak
- High melodies (a solo trumpet): the added octave can jump between notes.
- On a full mix 50 % measures close to a good 6 dB bass shelf at the same loudness; the gain over a shelf is on thin sounds.
- A pure sub tone has nothing left to gain (the window says so).
- Tune by ear: how the thump fuses with the source, voices at 50 % and above, whether 100 % is enough on a mix, the top easing down.
