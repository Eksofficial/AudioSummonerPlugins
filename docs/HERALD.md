# Herald - Voice

> **1.1.0**: Mode has a third choice, **Auto** (the default): the first pass levels each line live and remembers it, the next pass (and a bounce) plays the remembered lines exactly. Live remembers nothing; Scanned is as below. The editor shows a HOW TO USE line.

A dialogue rider for game and film voice-over. It levels the RECORDING (mic
distance, preamp gain, takes from different days) line by line, the way a
dialogue editor sets clip gain, and leaves the ACTING alone: a shout stays
louder than a whisper. Loudness is measured on speech only, pauses are never
lifted, and an S or a pop never moves the gain. Live mode decides each line from
a look-ahead; Scanned mode plays back a map of the lines exactly (also on an
offline bounce). Kit plugin, group `alternative`, free, VERSION 1.0.0.
Engine, analysis, parameters and presets are written and tested offline; there
the editor (wide Hand, `frame = 3`) is in `HeraldEditor.h/.cpp`.

Files (`plugins/alternative/Herald/`): `Source/HeraldParams.h` (parameters,
specs, characters, presets, help), `HeraldDsp.h` (engine, map, `renderTake`),
`HeraldAnalysis.h` (performance model, View, verdict, fixes),
`HeraldProcessor.h/.cpp` (traits), `tests/t_hrl.cpp`, `plugin.cmake` (code
`Hrld`, categories `Dynamics|Tools`; it lists `HeraldEditor.h/.cpp`, which the
editor adds). Wired into CMakeLists, workflows, names and descriptions.

Test: `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Herald/Source plugins/alternative/Herald/tests/t_hrl.cpp -o t_hrl && ./t_hrl`

## Signal path

1. **Look-ahead delay** of every channel (LA = 250 ms, 600 ms or 1.5 s, the
   Look-ahead choice). The analysis runs on the undelayed input.
2. **Gain** (dB, one curve for all channels, linked): the line's base gain plus
   the ride inside the line, holds and ramps in pauses (below). Live always
   runs; in Auto and Scanned the map's gain takes over where the map covers the host
   position (50 ms crossfade when playback runs into or out of the map; at once
   at a jump, where the audio itself jumps).
3. **Output** gain (10 ms smoothing).
4. **True-peak limiter** at Ceiling: 4x interpolated peaks (12-tap windowed
   sinc per phase, delay 6 samples), linked, look-ahead LAl = 2 ms (min filter
   plus moving average, 80 ms release; Exorcist's limiter).

Detection: the centre channel for 5.1 / 7.1, else the channel mean. Loudness
(BS.1770 K-weighting, Loudmark's filters): the centre for 5.1 / 7.1 (dialogue
anchored), else the sum of the channels' powers (as a meter reads stereo).
Layouts: mono, stereo, 5.1, 7.1 in (kit `processMulti`), stereo / 5.1 / 7.1 out
(a surround input into stereo is folded at the end, as Exorcist).

**Latency** (constant per choice, reported; `maxLatencySamples()` lets the kit
follow a change): LA + 6 + LAl samples.

| Look-ahead | 44.1 kHz | 48 kHz | 96 kHz |
|---|---|---|---|
| 250 ms | 11119 (252.1 ms) | 12102 (252.1 ms) | 24198 (252.1 ms) |
| 600 ms | 26554 (602.1 ms) | 28902 (602.1 ms) | 57798 (602.1 ms) |
| 1.5 s | 66244 (1502.1 ms) | 72102 (1502.1 ms) | 144198 (1502.1 ms) |

Changing Look-ahead restarts the rider (a short gap while the new delay fills;
presets never change it). With Level 0 and Ride 0 (Output 0 dB, signal under
the Ceiling) the output is the input delayed, bit for bit, in Live and Scanned.
Bypass is the kit's (click-free, latency matched). No allocation or locks in the
audio path; deterministic (the same input and positions give the same output for
any block size).

## Frames and lines (10 ms frames, at any sample rate)

Per frame of the undelayed detector: K-weighted power `kp`, six octave bands
(200, 400, 800, 1600, 3200, 6400 Hz; V = the first three, 140 Hz-1.1 kHz;
Hb = the next two, 1.1-4.5 kHz; S = the top one, 4.5-9 kHz), power under
100 Hz, energy above 80 Hz `E` (dBFS), zero crossings, pitch strength `r` and F0
(normalised autocorrelation of the detector decimated to about 8 kHz, 30 ms
window, 70-400 Hz, first peak within 85 % of the best).

- **Noise floor**: minimum statistics of the smoothed E (8 x 0.375 s), and a
  stationary-noise tracker (300 ms within 1.5 dB = noise: the floor rises to it
  at once, after digital silence, a jump, or a louder room). The floor never
  counts as speech, so room tone, hum beds and steady bleed sit under it.
- **Active**: E > floor + 6 dB and E > -72 dBFS.
- **Plosive**: active and the band under 100 Hz > 3 x V.
- **Sibilant**: active and S > V / 2, or zero crossings > 0.3 per sample.
- **Voiced**: active, r >= 0.6, not plosive or sibilant.
- **Held tone**: a voiced run 1.5 s long without a 6 dB dip (music, a drone):
  not voiced, not speech.
- **Whisper frame**: active, not voiced / plosive / sibilant / held, E > floor + 9 dB.
- **Speech**: active and not a held tone.

**Lines**: a speech frame opens a line; it starts 30 ms before that frame. A
line is **confirmed** after 8 voiced frames, or 60 whisper frames with at least
3 syllable peaks (6 dB rises); an unconfirmed line with no voiced or whisper
frame for 0.3 s is dropped (noise, a breath, a click, a cough: the gain holds
over it). A pause of at least **Line gap** (default 0.6 s) without speech ends a
line; it ends 60 ms after its last speech frame. A line longer than 60 s is
split. A host jump (seek, loop, stop) ends the open line there ("cut").
Type: voiced if it has 8 voiced frames and at least a quarter as many as whisper
frames, else whisper.

**Line loudness** L (the gain's measure, reads like a meter on the line):
BS.1770 blocks (400 ms, 100 ms step, -70 LUFS and -10 dB gates) over the line's
frames, with every S or pop frame counted as the quieter of its neighbours (as
if it were not there). **Voiced level** Lv (the ride's reference) and the effort
cues use the voiced frames (whisper frames for a whisper line) within 10 dB of
their mean.

## The performance model (`HeraldAnalysis.h`)

Mic distance and gain move every band of a line together: they change L but not
its spectrum or its pitch. Louder acting is brighter and higher: about 0.6 dB
more 1-4.5 kHz against 0.14-1.1 kHz, and about half a semitone of pitch, per dB
of vocal effort; a whisper is unvoiced and meant well under the normal voice.

- **Cues** per line: tilt T = Hb / V in dB (power weighted over its voiced
  frames), mean log2 F0 of its voiced frames with r >= 0.7.
- **References** (this voice and this recording chain): T_ref, F_ref = medians
  over the voiced lines; L_ref = median L of the lines whose prediction is in
  the dead zone (the normal voice); with none, median of (L - pred).
- **pred** = 1.6 x (T - T_ref) + 0.6 x semitones (F0 / F_ref); a whisper line:
  the character's whisper value (-14 dB; Villain -12; Whisperer 0).
- **D** = L - L_ref, the line's raw deviation.
- **E** (the part the acting explains) = 0 if |pred| < dead zone (3 dB;
  Villain 2.5, Narrator 4), else D clamped to pred +- |pred| / 2, then to
  -24..+18 dB. The rest of D is the recording.
- **gain** = clamp (Level x (Target + Keep x E - L), -Max cut, +Max boost) + nudge.

Keep 0: every line to the target. Keep 100: normal lines to the target, a shout
or a whisper keeps its distance from them. In Scanned the references come from
every line of the map; in Live from the last 16 lines (the first line of a
session is taken as normal voice, except a whisper).

## Gain over time

- **In a line**: its base gain plus the **ride**: for each 10 ms frame, the
  level of the line's voiced frames within +-120 ms (those within 10 dB of the
  loudest) against Lv, smoothed over +-100 ms; ride = clamp (-Ride x that,
  +-Ride range); held through gaps; linear between frames. Sibilant and plosive
  frames are never voiced, so they never move it.
- **In a pause** between lines a and b: P = min (a's gain at its end (only a
  negative ride counts), b's gain, Pause lift). After a it falls to P (Scanned: a
  0.2 s raised-cosine ramp; Live: 60 ms smoothing, and only down), and it rises
  to b's gain in the 0.2 s before b starts (shorter if the pause is short). The
  gain never rises in a pause before that ramp. With Pause lift 0 (default) the
  room tone between lines is never raised; higher holds a raised line's gain
  through its pauses so the room tone does not step.
- **Live**: a line's base gain is set when it is confirmed (by then the
  look-ahead holds up to LA of it), then moves toward its estimate at 6 dB/s
  during its first 1.5 s of speech and 1.5 dB/s after (24 dB/s for 0.3 s after
  a parameter change). A line found after its start (a whisper, the 250 ms
  look-ahead) is reached at 10 dB/s. 5 ms smoothing in lines.
- **Scanned**: a pure function of (host position, map, parameters): the same
  every pass, every block size, every bounce.

## Modes and the map

**Live** rides as it plays. **Scanned**: play the region once with **Scan** on
(the output rides Live meanwhile). Each line found is recorded with its host
timeline start (samples), length, type, raw features (L, T, F0), ride frames
(0.5 dB steps, one character each in the state) and nudge; the stretch played is
added to the map's coverage. A pass ends when the transport stops, jumps or
loops, or Scan goes off; lines of older passes that the new pass covers are
replaced (a nudge carries over to the new line that covers most of the old one).
The gains are recomputed from the features whenever a parameter changes, so
Target, Keep, Level and the limits act on a scanned map too. Playback in Scanned
looks every output sample up by the host position the delayed input came from
(each input sample's position travels with it through the delay), so seeks,
loops and jumps are exact. Where the map has no coverage, Live rides.

Limits: 2048 lines, 180 000 ride frames (30 min of lines), 32 stretches (a full
map stops recording and sets `mapFull`). Saved with the session (`saveExtra` /
`loadExtra`, about 60 bytes a line + 1 byte per 10 ms of line); kept through the
kit's Lock Randomness restart. A map made at another sample rate is scaled to
the current one on playback (a new scan at the new rate clears it).

The kit gained an opt-in hook for this: an engine with `setPlayhead (long long
samplePos, bool valid)` is told the host's timeline position (samples) of every
block's first sample (valid = playing or recording). No other plugin has it.

## Parameters

| # | id | name | range | default | unit | notes |
|---|---|---|---|---|---|---|
| 0 | `target` | Target | -40..-10 (0.5) | -24 | LUFS | used when Spec is Custom |
| 1 | `spec` | Spec | Game dialogue -24, Broadcast dialogue -24, Streaming dialogue -16, Cinema dialogue -27, Custom | Custom | | non-Custom sets the target |
| 2 | `character` | Character | Hero, Villain, Narrator, Whisperer, Crowd, NPC, Custom | Custom | | target offset, whisper value, dead zone |
| 3 | `keep` | Keep Performance | 0-100 | 50 | % | |
| 4 | `level` | Level Lines | 0-100 | 100 | % | share of the line correction |
| 5 | `ride` | Ride | 0-100 | 40 | % | |
| 6 | `rideRange` | Ride Range | 1-6 (0.1) | 3 | dB | |
| 7 | `maxBoost` | Max Boost | 0-24 (0.5) | 12 | dB | |
| 8 | `maxCut` | Max Cut | 0-24 (0.5) | 18 | dB | |
| 9 | `pauseLift` | Pause Lift | 0-12 (0.5) | 0 | dB | most gain kept up in pauses |
| 10 | `lineGap` | Line Gap | 0.2-2.0 (0.05) | 0.6 | s | |
| 11 | `ceiling` | Ceiling | -12..0 (0.1) | -1 | dBTP | presets leave it |
| 12 | `output` | Output | -12..+12 (0.1) | 0 | dB | |
| 13 | `mode` | Mode | Live, Scanned | Live | | presets leave it |
| 14 | `scan` | Scan | on/off | off | | not automatable; presets leave it |
| 15 | `latency` | Look-ahead | 250 ms, 600 ms, 1.5 s | 600 ms | | presets leave it |

Help text: `hrl::help (i)`. Effective target = (Spec's target, or Target for
Custom) + the character's offset (`hrl::effectiveTarget (p)`).

**Characters** (`hrl::kCharacters`): offset / whisper value / dead zone / the
Keep, Ride, Range the editor writes when the character is picked
(`characterFix`): Hero 0 / -14 / 3 / 50, 40, 3; Villain -1 / -12 / 2.5 / 70, 30,
3; Narrator 0 / -14 / 4 / 20, 60, 4; Whisperer -6 / 0 / 3 / 80, 30, 3; Crowd
-10 / -14 / 3 / 30, 20, 2; NPC -2 / -14 / 3 / 40, 40, 3; Custom 0 / -14 / 3 (only
the character is set).

**Specs** (`hrl::kSpecs`, target / suggested ceiling): Game -24 / -1, Broadcast
-24 / -2, Streaming -16 / -1, Cinema -27 / -1 (dialogue anchors; the ceiling is
not set by the spec).

**Presets** (21, each sets only what it needs): Herald (defaults), Even Lines,
Hero VO, Villain Menace, Narrator Steady, Whispered Line Keep, Crowd Bed, NPC
Barks, Game Dialogue -24, Broadcast Dialogue -24, Streaming Dialogue -16, Cinema
Dialogue -27, Pickup Match, Gentle Ride, Full Performance, Hold Room Tone, Just
Ride Words, Long Pauses, Fast Exchange, Noisy Room Safe, Just Listen (Level 0,
Ride 0: analysis only, transparent).

## Verdict (`VerdictKeeper`, `VerdictRules`)

It reads the map's lines in Scanned (when the map has lines), else the last 32
live lines. Fewer than 3: LISTENING... Each line's `offDb` = (its loudness after
its gain, without the nudge) - (target + Keep x E): 0 is where it should be.

| issue | on / off | line | fix (bounded, idempotent: from input-side numbers) |
|---|---|---|---|
| Quiet lines | off <= -3 dB (a flagged line stays until within 2 dB) | "Line 12 is 5 dB quieter" / "3 lines are 4 dB quieter than the rest" | when Max boost held them back, or in Scanned: Max boost = max (cur, ceil (largest needed boost + 0.5)), Level 100 ("Allow more boost"); in Live otherwise: Mode Scanned + Scan on ("Level lines now") |
| Loud lines | off >= +3 dB | "Line 5 is 7 dB louder" | the same with Max cut ("Allow more cut") |
| Noise lifts | pause gain (min of neighbours, capped by Pause lift) > 6 dB and the floor + it > -66 dBFS / < 4 dB | "Noise lifts in pauses at this setting (+11 dB)" | Pause lift = min (cur, 3) ("Keep pauses down") |
| Not scanned | Scanned, playing outside the map for 1 s | "This part is not scanned: Live is riding it" | Mode Scanned + Scan on ("Scan it") |

An issue switches on after 1 s and off after 2 s. Headline: **N LINES OFF**
("1 LINE OFF") when lines are off, else **ALL EVEN, N NOTES** when only notes,
else **ALL EVEN**. Up to 5 lines, in the order above.

## The API for the editor

Everything is plain C++ in namespace `hrl`. The kit fills `hrl::View` with
`Dsp::fillView` (audio thread, try-lock; the map part is copied only when
`mapSerial` changes) and the editor reads it with `proc.copyView`.

```cpp
constexpr int kMaxLines = 2048, kMaxMapFrames = 180000, kMaxCover = 32, kRecent = 32;
enum LineType : uint8_t { ltVoiced, ltWhisper };
enum LineFlag : uint8_t { lfCut = 1, lfBoostLimited = 2, lfCutLimited = 4, lfNudged = 8 };
struct LineInfo
{
    uint32_t id;            // map: stable id (events use it); live: the line's sequence number
    int64_t start;          // host timeline sample (map: at mapSampleRate; live: -1 without a position)
    int32_t length;         // samples
    float lufs, tilt, f0Hz, pred, effort;   // raw loudness, cues, prediction, E
    float gainDb, nudgeDb, outLufs, offDb;  // chosen gain (nudge included), nudge, lufs + gain, off target
    uint8_t type, flags;
};
struct View
{
    float gainDb, baseDb, rideDb, limitDb; bool speech, inLine;         // now
    float inSpeechLufs, outSpeechLufs;      // speech loudness, last 3 s
    float inDialogLufs, outDialogLufs;      // speech-gated, since the analysis reset
    float floorDb, targetDb;                // input noise floor, effective target
    float lastLufs, lastGainDb, lastEffort; // the last live line
    float matchTarget; uint32_t matchSerial;                            // MATCH LINE
    LineInfo recent[kRecent]; int recentHead, recentCount;              // live lines, newest at (recentHead - 1) & 31
    LineInfo map[kMaxLines]; int mapCount; uint32_t mapSerial; double mapSampleRate;
    int64_t cover[kMaxCover][2]; int coverCount; bool mapFull;          // scanned stretches [start, end)
    float refLufs, refTilt, refF0;          // the map's normal-voice references
    int64_t playPos; bool posValid, covered, usingMap, scanning; int mode; uint32_t scanPassSerial;
    double seconds, notScannedSeconds; int latency; float latencyMs; uint32_t serial;
};
```

- **Plate (lines as blocks)**: in Scanned draw `map[0 .. mapCount)` on the
  timeline (`start`, `length` against `playPos`, all in `mapSampleRate`
  samples), each block with `lufs` -> `outLufs` and `gainDb`; `flags` mark cut
  and limited lines; `cover[]` shows what is scanned; `usingMap` says the map is
  playing. In Live draw `recent[]`. Whisper lines: `type == ltWhisper`.
- **Nudge** (drag a block): `proc.postEvent (Dsp::evNudge, (float) id, dB)`
  (absolute, +-6 dB, 0.1 dB steps); **delete a false line**:
  `proc.postEvent (Dsp::evDeleteLine, (float) id)`. Map lines only.
- **Commands** (`proc.sendCommand`): `Dsp::cmdClearMap` (0), `Dsp::cmdMatchLine`
  (1: latches the line under the output in the map, else the open live line,
  else the last one), `Dsp::cmdResetAnalysis` (2: the live lines and dialogue
  meters from now), `Dsp::cmdClearNudges` (3).
- **MATCH LINE**: after sending the command, when `matchSerial` goes up, write
  `matchLineFix (view, params, FixTarget out[2])` (Target = the value that keeps
  that line where it is, Spec -> Custom) as one undo step.
- **Scan arm**: the `scan` parameter. When `scanPassSerial` goes up (the
  transport stopped or jumped while scanning) the editor should set Scan off.
  "Level lines now" = `levelNowFix (params, out)` (Mode Scanned, Scan on).
- **Character list**: picking one writes `characterFix (c, params, out[4])`.
- **Verdict line**: keep one `hrl::VerdictKeeper` and call
  `Verdict v = keeper.update (view, params, dtSeconds)` on the editor timer.
  Show `v.headline` (`v.state`: -1 listening, 0 ALL EVEN, 1 LINES OFF, 2 notes)
  and `v.line[0 .. v.n)` (`text`, `issue`, `firstLine` = 0-based index in the
  list it read, `lines`); a fix button with `fixLabel` when `nFix > 0` sets
  `kParams[fix[i].param].id` to `fix[i].value` for i < nFix (one undo step).
- **Drop a take** (render thread, it allocates):
  `bool hrl::renderTake (const float* params, const std::vector<std::vector<float>>& in /*channels x samples*/,
  double sampleRate, std::vector<LineInfo>& linesOut, std::vector<std::vector<float>>& out,
  const std::atomic<bool>* cancel = nullptr)`: a scan pass over the whole file
  (timeline 0..n), then a Scanned playback of it; latency removed, same length;
  `linesOut` = the map's lines. It matches the plugin's Scanned playback of the
  same audio bit for bit.

Suggested cards (the editor decides): I THE TARGET (Target, Spec, Character),
II THE PERFORMANCE (Keep), III THE RIDE (Ride, Range), IV THE LIMITS (Max boost,
Max cut, Pause lift), V THE LINES (Line gap, Mode, Scan), VI THE OUTPUT
(Ceiling, Output, Look-ahead).

## Test results (`tests/t_hrl.cpp`, 107 checks, all pass)

Synthetic take, 30.6 s, 48 kHz stereo: six normal lines at -34, -28, -22, -30,
-26, -18 dBFS RMS (meter: normal-line spread 5.2 dB), a whispered line at -40
(noise through formants), a shouted line at -14 (brighter, F0 x 1.3), pink room
noise at -62 dBFS, 1.3 s pauses; a second copy with a plosive (+10 dB 70 Hz
thump) and a loud S (+16 dB, 5.5-10 kHz) inside line 4.

- Latency as the table above at 44.1 / 48 / 96 kHz for all three choices,
  impulse exactly there. Level 0 + Ride 0: bit-exact in 1, 2, 6, 8 channels and
  in Scanned with a map.
- Default, Live: normal lines at -24.1 +- 0.11 dB (std; from 5.2 dB). Scanned:
  0.12 dB, mean -24.1 LUFS; all 8 lines found, starts within 60 ms, whisper
  typed whisper.
- Keep 100 (Scanned): shout - whisper 25.1 dB out for 25.6 in; Keep 0: every
  line within 0.31 dB of -24. Live Keep 100: 22.0 for 25.6 (Live only knows the
  lines before).
- Pauses (Scanned): the room tone's gain in each pause is min (neighbours, 0)
  within 0.2 dB, never lifted. Live: no rise in any pause before the pre-line
  ramp.
- Bursts: line gains move 0.01 dB (map), 0.02 dB (Live), 0.07 dB with Ride 40 %;
  no extra lines.
- Live: within 0.38 / 0.31 / 0.00 dB of the line's final gain from 1.5 s into
  each line (250 ms / 600 ms / 1.5 s look-ahead); steepest 10 dB/s.
- Scanned: a second pass with random blocks (1-2048), after save / load (state
  2.4 kB for 8 lines), and through jumps and loops (887 490 samples compared):
  bit-identical. A nudge moves exactly its line; a rescan replaces the lines and
  keeps the nudge; Clear Map. `renderTake` = the plugin's Scanned pass, bit for bit.
- Layouts 1 / 2 / 6 / 8 (voice in the centre for surround): spread 0.11-0.18 dB,
  under the ceiling, the side channels get the centre's gain. CPU (one core)
  about 0.9 % stereo 48 kHz, 1.9 % 7.1. Ceiling -3 with target -10: -3.00 dBTP.
- Verdict: planted -46 and -12 lines (Max cut 6): "2 LINES OFF | Line 3 is 9 dB
  quieter | Line 5 is 7 dB louder"; fixes (Max boost 22, Max cut 14) -> ALL EVEN;
  pressing again changes nothing. Loud room with Pause lift 12: "Noise lifts in
  pauses at this setting (+11 dB)" -> Pause lift 3 -> ALL EVEN. Live offers
  "Level lines now". MATCH LINE latches the last line.
- All 21 presets render (finite, under the ceiling, lines found); 44.1 and 96 kHz
  spread 0.12 / 0.11 dB; random parameter and playhead jumps every block: finite.

## Not sure / to check by ear

- All tuning is on synthetic speech: the frame thresholds (voicing 0.6, S and pop
  ratios, whisper confirmation) and the effort weights (1.6 dB per dB of tilt,
  0.6 dB per semitone, dead zone 3 dB) need real takes. Real mic distance also
  changes tilt a little (proximity effect, room), which the model reads as
  effort; the dead zone absorbs small amounts.
- A breath right before a line becomes part of it (it gets the line's gain);
  a whispered line needs 0.6 s and 3 syllables to count, so a very short whisper
  is held, not levelled.
- Music under the dialogue is only kept out when it is steady (it raises the
  floor) or a held tone; rhythmic music bleed with pitch could open lines.
- Live with the 250 ms look-ahead reaches late-found lines (whispers) at
  10 dB/s, so the first words of such a line can be under-levelled; Scanned has
  no such limit.
- The kit's `setPlayhead` hook is not compiled yet (no JUCE here); hosts that
  report no sample position or not-playing during a bounce get Live.
