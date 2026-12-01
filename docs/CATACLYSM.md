# Cataclysm: low end and weight for anything

`plugins/alternative/Cataclysm`, group `alternative`, a wide Hand, 2.0.0 (a paid product, licence product 30). Engine tested offline on synthetic sounds (`tests/t_cataclysm.cpp`, 466 checks); the window compiled with JUCE 8.0.6 and was drawn on Linux; not built for a DAW; not heard.

## Why it was reworked
Cataclysm 1.x was a bass synthesizer: a pitch tracker, ten voices and a Cavern played bass on top of the sound, and its Output sat at -9 dB in every preset, so the whole sound (dry included) came out quieter. It was not an effect. 2.0.0 is an effect: **everything it adds is made from the sound's own low end**, nothing above the low band is touched, Output is 0 dB in every preset, and the weight is added to the sound, not mixed against a turned-down copy of it.

## What it does
The sound is split at **Low Band Top** (a Linkwitz-Riley crossover, 120 Hz by default). Above it nothing changes (the loudness of every band is the same, tested; only the phase turns round once near the crossover, as in any crossover). Below it:

1. **Sub** (an octave down, **Sub Octaves**: 1, 2 or both). An analogue-style octave divider: the lows (below **Sub Source**) are read by a Schmitt trigger, a flip-flop toggles on every rising crossing (a square at half the pitch, a second flip-flop for the second octave), a 4-pole low-pass at **Sub Tone** rounds it, and the level follows the sound's own low-band level. So the sub has the pitch and the dynamics of the sound itself: it is the same sound, one octave deeper, not a bass played over it. **Sub Gate** keeps hiss and room noise from becoming rumble.
2. **Harmonics**. The low band is level-normalised, bent (a full-wave rectifier for the octave above, a cubic for the fifth above it, **Colour** blends them), band-passed up to **Harmonic Top** and scaled back by the level: the ear supplies the missing fundamental, so the weight translates to small speakers and laptop speakers.
3. **Body**. A low shelf of **Body** dB at **Body Freq** on the low band.
4. **Punch**. The attack of the lows (a fast follower over a slow one) adds a copy of the low band's own waveform on the hit: the kick lands harder without being lengthened.
5. **Drop** (optional, off by default). A short falling tone on every hit, the classic sub-drop of an impact. It is the one thing that is made and not taken from the sound; its level follows the level of the hit.
6. **The low bus**: **Dry Lows** (the sound's own lows) + everything above x **Amount**, then **Tight** (a compressor on the whole low band, with make-up, so the weight stays even and nothing booms), **Saturation** (a parallel soft clip, lows only) and **Lows Mono**. The low bus goes through its own true-peak look-ahead limiter (4 ms) set to what the Ceiling leaves over after the highs' peaks, and the highs wait the same 4 ms, so adding weight never makes a limiter take the highs down.
7. **Output** (0 dB) and a bass-safe true-peak limiter at the **Ceiling** (a safety net). **Solo Added** plays only what Cataclysm adds to the low band (a way of listening: presets leave it alone). Latency 12 ms (4 + 8), reported to the host.

## Window
The plate shows the low end: twelve bands, 25 to 320 Hz. The grey column is what goes in, the orange on it what Cataclysm adds, red where Tight or a limiter takes weight off; a line marks the Low Band Top and a marker where the sub is. Right: what each part is adding now (Sub, Harmonics, Body, Punch, Drop) and what Tight and the limiter are taking off. Left: Sub Octaves, LOWS MONO, SOLO ADDED, Amount and Output. Six cards: THE SUB, HARMONICS, BODY AND PUNCH, THE LOW BUS, THE DROP, THE OUTPUT. 23 presets (Kick Weight, Impact Slam, Footstep Thud, Door Slam, Explosion Tail, Gun Thump, Voice Body, Dialogue Warmth, Mix Bottom, Small Speakers, Cinematic Hit, Sub Drop Boom, Tight Punch, Rumble Bed, Whoosh Weight, Metal Hit Weight, Monster Growl, Wood Crack Body, Gentle Lift, Warm Tape Low, Low Only (Replace), Huge, Init). Linked to Puppeteer (`kLink`).

## Tested offline (synthetic sounds only)
- With nothing added the loudness of every band is the input's (within 0.02 dB) and the whole within 0.01 LU.
- An 80 Hz sine gives a clean 40 Hz sub (20 Hz for two octaves) and nothing at 80 Hz or in between; it falls silent when the sound does (-138 dB); half the level gives exactly half the sub (-6.0 dB); a 1 kHz tone gives no sub; -48 dB noise gives nothing (the gate).
- A 60 Hz sine gains 120 and 180 Hz, level with the sound (-6 dB for half); Harmonics 0 adds nothing.
- Body 6 dB gives +5.3 dB at 45 Hz and 0.00 dB at 1 kHz; Punch raises the attack by 3.8 dB and the tail by -0.7 dB; Tight narrows the spread of the low band's level (14.3 to 12.5 dB); Dry Lows off removes the lows and leaves the highs within 0.03 dB; Lows Mono removes the side lows.
- Every preset on four sounds (a kick, footsteps, a voice, a mix, at about -9 dBFS): finite, under the ceiling, 1.5 to 14 dB more low end (20 to 140 Hz) on the kick, footsteps and the mix, the highs of the mix and the voice within 0.6 dB, never more than 10 LU louder, Output at 0 dB in all of them; 40 random settings finite and under the ceiling; repeatable bit for bit; about 60 x real time.

## What this cannot show
Nothing here was heard. The numbers are from synthetic kicks, thuds, a pulse-train voice and a small mix. Still to find out with real material: how the divider behaves on a real kick with a long pitch fall, a voice, a dense mix; whether the sub of noisy thuds (footsteps) is steady enough; whether 120 Hz is the right split; the levels of the presets (the footsteps case is much hotter than the kick); and how audible the Harmonics are on real small speakers.

## To do
A build and a DAW test, then audition on kicks, impacts, footsteps, doors, voices, a mix bus and a bass-heavy sound, and tune from notes.
