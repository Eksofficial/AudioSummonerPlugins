# Masquerade

(RETIRED 2026-12-28: moved to `retired/Masquerade` (last 2.5.1), not built.)

> **1.1.0**: the engine below is now pitch-synchronous (TD-PSOLA, see the header of `MasqueradeDsp.h`) in place of the phase vocoder this document describes (`Voicer`, N = 2048, hop, phase locking). Parameters, presets, the analysis, the verdict and the editor API are unchanged. - Voice

NPC variants: one voice actor becomes many characters. Drop or record a voice
line and Masquerade renders N variant TAKES (default 8, up to 16) of it: each take
is the chosen character (pitch, vocal tract, speaking rate, breath, tone,
intonation, timing and pitch wobble) plus its own small, seeded offset, so a
crowd of them does not sound like one person copied. Takes play on request
and drag out as WAV files (the Changeling / Tongues pattern). A Live mode
applies the character to the track as an insert. Kit plugin, group
`alternative`, free, VERSION 1.0.0. Engine, analysis, parameters and presets
are written and tested offline; there is no editor yet, it is not built as a
VST3 and not auditioned.

**What it is for**: background and minor characters, barks, crowd walla,
guards, villagers, merchants, monsters. **What it is not for**: hero close-ups.
A phase vocoder always leaves a trace (a little phasiness and smoothing on
held vowels, softer transients in shifted vowels), believable inside about
+-4 semitones and +-15 % formant, processed beyond that (wanted for goblins,
ogres, imps). Cross-gender changes from one actor (male to female or back,
+-5 to 7 st and 15-20 % formant) read as a different person in a crowd, not
in a solo line. Characters are relative to the actor's own voice.

Files (`retired/Masquerade/`): `Source/MasqueradeParams.h` (parameters,
characters, presets, help, `characterFix`), `MasqueradeAnalysis.h` (FFT, pitch,
frame classes, cepstral envelope, `takeSettings`, `analyseLine` and the line
report, `verdict`), `MasqueradeDsp.h` (the vocoder `Voicer`, the plugin engine
`Dsp`, `renderTake` / `renderTakes`), `MasqueradeProcessor.h/.cpp` (traits),
`tests/t_mum.cpp`, `plugin.cmake` (code `Mumr`, categories `Pitch Shift|Tools`;
it lists `MasqueradeEditor.h/.cpp`, which the editor adds). Not yet in CMakeLists,
workflows, names or descriptions.

Test: `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I retired/Masquerade/Source retired/Masquerade/tests/t_mum.cpp -o /tmp/t_mum && /tmp/t_mum` (about 35 s).

## Signal path

A phase vocoder (N = 2048 at 44.1 / 48 kHz, 4096 to 96 kHz, 8192 above; hop
N/4; sqrt-Hann analysis and synthesis; zero-phase frames). Per frame:

1. **Analysis**: each channel's frame and the frame one hop before it in one
   complex FFT. Detection on the centre (5.1 / 7.1) or the channel mean: level,
   share of energy above 3 kHz, and pitch (normalised cross-correlation on a
   12 kHz decimated copy, 25 ms window looking back from the frame centre,
   55-550 Hz, shortest lag within 90 % of the best, parabolic refinement).
2. **Class**: quiet (under -58 dBFS or 40 dB under the running peak), plosive
   onset (+15 dB in a hop with top), voiced (pitch strength >= 0.6, top share
   < 0.45), unvoiced (S, T, breath: top share >= 0.3 or strength < 0.4),
   other (treated as voiced, no breath noise).
3. **Envelope** (per channel, two per FFT): log magnitude, a max filter of
   +- half the pitch spacing (puts the envelope on the harmonic peaks), cepstrum
   liftered at 0.75 of the pitch period (2 ms when unvoiced) with a raised-cosine
   taper.
4. **Pitch ratio** r = 2^((Pitch + intonation + drift) / 12). Intonation
   scales the f0 contour about the line's median (offline) or a 2 s tracked
   mean (live): 12 x (I - 1) x log2 (f0 / ref), clamped +-7 st, the f0 a median
   of 3 frames. Pitch Drift: three seeded sines (0.3-0.9, 1.1-2.3, 3-5.5 Hz),
   at most 25 cents at 100 %.
5. **Shift** (Laroche-Dolson peak shifting): peaks (local maxima over +-2 bins,
   above -80 dB), each bin in its peak's region (bounded at the lowest bin
   between peaks). The peak's true frequency comes from the phase difference of
   the two frames one hop apart; the region moves by the fractional shift
   (r - 1) x k (complex interpolation of the phase-locked bins, so the frame's
   partial sits exactly at r times its frequency; an integer move lost 1-2 dB
   to cancelling frames); its phase advances by r x omega x hop from the phase
   of the region that held the destination bin last frame (identity phase
   locking inside the region). The shifted part keeps the energy it had
   unshifted (smoothed over 2 frames, +-6 dB).
6. **Formants**: every bin's excitation |X(k)| / E(k) lands at k' and takes
   E(k' / F), F = 1 + Formant / 100 (corrections bounded +-24 dB). F = 1 keeps
   the formants where they were (formant-preserving pitch shift).
7. **Unvoiced frames** (and the regions above 4 kHz of voiced frames with
   much top, an S running into a vowel): regions whose peak is above 1.5 kHz are
   NOT shifted: the input's bins pass with their own phases, only moved by
   F^(S Follow) and half the Tone tilt, so S and T bursts are neither
   pitch-shifted nor smeared. With nothing to shift (r = 1 and an exact hop)
   every bin keeps its input phase (formant, tone and breath only: exact
   reconstruction).
8. **Breath** (voiced frames): upper harmonics softened (x (1 - 0.6 b), shaped
   from 300 Hz to 2 kHz) and envelope-shaped noise added (1.0 x b x the target
   envelope at 1 kHz, rising 6 dB/oct to 6 kHz, random phase from the take's
   seed). **Tone**: +-4 dB/oct about 1 kHz at +-100 % (clamped -15..+12 dB).
9. **Loudness**: the output frame's K-weighted power follows the input's
   (1.5 s averages over active frames, +-12 dB). Live adds a slow correction
   measured on the actual output against the aligned dry (2 s, +-6 dB); takes
   are then matched exactly (integrated BS.1770, 400 ms blocks, gates).
10. **Synthesis**: inverse FFT (two channels per FFT), sqrt-Hann, overlap-add.
11. **Output** gain (10 ms), a 1.5 ms look-ahead limiter at the Ceiling (the
    kit's `sk::Limiter`, linked).

**Speaking rate** (takes only): the analysis hop changes, the synthesis hop
stays. Vowels and pauses stretch by sv, unvoiced frames by su = 1 + 0.3 (s - 1)
(consonants keep about their length), sv solved so the whole line is exactly
length / rate (clamped 0.45..2.2); the path is scaled until it ends exactly.
**Timing Jitter**: the analysis position moves by three seeded sines
(0.25-0.6, 0.7-1.5, 1.8-3 Hz), at most 12 ms at 100 %.

**Live insert**: the same frame engine on the track. Latency (constant,
reported) = N + 12 ms (the jitter room) + the limiter (1.5 ms):

| 44.1 kHz | 48 kHz | 96 kHz |
|---|---|---|
| 2643 (59.9 ms) | 2696 (56.2 ms) | 5392 (56.2 ms) |

Rate does nothing live (the timing stays). With Pitch 0, Formant 0, Breath 0,
Tone 0, Intonation 100, Jitter 0, Drift 0 (of the Live Take), Output 0 dB and
the signal under the Ceiling, the live output is the input delayed, bit for bit
(the vocoder keeps running; a 20 ms crossfade to and from it). Layouts: mono,
stereo, 5.1, 7.1 in (kit `processMulti`; the LFE is only delayed), stereo / 5.1
/ 7.1 out (a surround input into stereo is folded at the end). No allocation in
`process`; per-sample, so every block size gives the same output. In Takes
mode the track is not passed (only recorded on ARM) and the vocoder is idle;
in both modes auditioned takes play on top (mono: centre, or L and R at
-3 dB), through the limiter only.

## Parameters

| # | id | name | range | default | unit | notes |
|---|---|---|---|---|---|---|
| 0 | `character` | Character | Old man ... Robot-ish, Custom | Custom | | a label; picking one writes `characterFix` |
| 1 | `pitch` | Pitch | -12..+12 (0.1) | 0 | st | formants kept |
| 2 | `formant` | Formant | -30..+30 (0.5) | 0 | % | pitch kept |
| 3 | `rate` | Rate | 0.7..1.4 (0.01) | 1.0 | x | takes only |
| 4 | `breath` | Breath | 0-100 | 0 | % | |
| 5 | `tone` | Tone | -100..+100 | 0 | % | +-4 dB/oct |
| 6 | `intonation` | Intonation | 0-150 | 100 | % | 0 monotone, 150 sing-song |
| 7 | `jitter` | Timing Jitter | 0-100 | 0 | % | at most 12 ms |
| 8 | `drift` | Pitch Drift | 0-100 | 0 | % | at most 25 cents |
| 9 | `sFollow` | S Follow | 0-100 | 25 | % | share of the formant shift the S / T sounds follow |
| 10 | `variation` | Variation | 0-100 | 30 | % | per-take offsets |
| 11 | `seed` | Seed | 1-9999 | 1 | | the set of takes |
| 12 | `takes` | Takes | 1-16 | 8 | | |
| 13 | `match` | Match Loudness | on/off | on | | |
| 14 | `output` | Output | -12..+12 (0.1) | 0 | dB | |
| 15 | `ceiling` | Ceiling | -12..0 (0.1) | -1 | dB | presets leave it |
| 16 | `liveTake` | Live Take | 0-16 | 0 | | 0 = the character; presets leave it |
| 17 | `mode` | Mode | Takes, Live | Takes | | presets leave it |
| 18 | `steady` | Pitch Steadiness | 0-100 | 50 | % | how slowly the pitch marks follow the detector; presets leave it |
| 19 | `glide` | Glide | 0-100 | 0 | % | output pitch moves no faster than a one-pole of tau 5 ms + 450 ms x glide^1.5 (log period); 0 = exactly as before; presets leave it |
| 20 | `track` | Pitch Tracking | on/off | on | | off: the output spacing follows only the slow mean (1 s) of the voice's period; presets leave it |
| 21 | `sibilance` | Sibilance | -100..+100 | 0 | % | S / SH / F (unvoiced, over 35 % of the energy above 3 kHz): -30 dB at -100 (linear in dB), +6 dB at +100; presets leave it |
| 22 | `plosive` | Plosives | -100..+100 | 0 | % | a burst (an onset that dies away within 15 ms) and 25 ms after it: -12 dB at -100, +6 dB at +100; presets leave it |

Help: `mum::help (i)`. Traits: `kCeilingParam = pCeiling`, `kKeepFirst =
pLiveTake`, `kKeepLast = pPlosive`, `hasMemory = true`.

## Takes and Variation

`mum::takeSettings (params, take)` is a pure function: take 0 is the character
itself; take i (1..16) adds offsets from a Kronecker (R5) sequence started at a
seeded point: u_d = frac (start_d + i x a_d) mapped to -1..1, a_d = phi5^-(d+1)
(phi5 = 1.1347, the plastic-number generalisation for 5 dimensions), so every
take differs from every other and all stay in range. At Variation 100 % the
offsets reach +-2 st pitch, +-8 % formant, +-10 % rate, +-25 % tone, +-15
breath (scaled linearly by Variation; then clamped to the parameter ranges).
Each take also has its own seed for the breath noise, drift and jitter
(different wobbles at the same amounts). Same parameters + Seed = the same
takes, bit for bit. (16 takes at 60 %: smallest normalised pairwise distance
0.93 of the range.)

## Characters (`mum::kCharacters`, written by `characterFix`)

| Character | Pitch st | Formant % | Rate | Breath | Tone | Inton. | Jitter | Drift | S Follow | Variation | creature |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Old man | -1.5 | -4 | 0.86 | 35 | -25 | 80 | 30 | 60 | 25 | 30 | |
| Old woman | +1.5 | +4 | 0.88 | 40 | -15 | 120 | 30 | 55 | 25 | 30 | |
| Young man | +1 | +3 | 1.08 | 10 | +15 | 100 | 15 | 10 | 25 | 30 | |
| Young woman | +4.5 | +14 | 1.06 | 25 | +20 | 115 | 15 | 10 | 25 | 30 | |
| Child | +6.5 | +22 | 1.12 | 15 | +25 | 125 | 20 | 15 | 20 | 35 | |
| Guard | -1 | -6 | 0.96 | 5 | +10 | 70 | 10 | 5 | 25 | 25 | |
| Villager | 0 | 0 | 1.00 | 15 | 0 | 100 | 20 | 15 | 25 | 45 | |
| Merchant | +1 | +2 | 1.15 | 10 | +15 | 130 | 20 | 10 | 25 | 35 | |
| Goblin | +6 | +22 | 1.20 | 25 | +35 | 130 | 40 | 30 | 15 | 50 | yes |
| Ogre | -6 | -22 | 0.82 | 20 | -35 | 70 | 30 | 20 | 25 | 35 | yes |
| Giant | -9 | -28 | 0.75 | 15 | -40 | 60 | 20 | 15 | 25 | 25 | yes |
| Imp | +9 | +28 | 1.30 | 20 | +40 | 140 | 45 | 35 | 10 | 55 | yes |
| Ghost-ish | -1 | +6 | 0.90 | 85 | -10 | 60 | 25 | 70 | 25 | 30 | yes |
| Robot-ish (mild) | 0 | -4 | 1.00 | 0 | +10 | 10 | 0 | 0 | 25 | 20 | yes |
| Custom | (sets only the Character) | | | | | | | | | | |

The Child and Young woman entries assume an adult male actor; they are past the
believable range by design and get a "processed" verdict (that is honest).

**Presets** (27; each sets only what it needs): Masquerade (defaults), the 14
characters (Old Man, Old Woman, Young Man, Young Woman, Child, Town Guard,
Villager, Merchant Patter, Goblin, Ogre, Giant, Imp, Ghost-ish, Robot-ish), and
crowd sets: Tavern Walla 8, Tavern Walla 16, Guards Shout, Village Gossip,
Goblin Horde, Ogre Grumbles, Market Crowd, Soldiers March, Ghostly Chorus,
Children Playing, Doubles (Subtle), Same Voice, New Take. Crowd presets set
Takes, Variation and a Seed.

## The line report (`mum::analyseLine`)

Runs the same frame detector over the whole line (hop N/4, about 10.7 ms):
waveform peaks (256 bins), per-frame f0 (0 = none), level and class, segments
(runs of voiced / unvoiced / quiet; "other" counts as voiced), the mean spectral
envelope of the voiced frames (64 log-spaced points 100 Hz - 8 kHz, dB, 0 at its
peak), formant estimates F1 (220-1100 Hz), F2 (750-2800, above 1.25 F1), F3
(1700-4200, above 1.2 F2), median f0 and its 10th / 90th percentiles, voiced
and unvoiced shares of the active frames, the count of unvoiced runs, integrated
loudness, peak, and the S level (unvoiced energy above 4 kHz against the voiced
frames).

## Verdict (`mum::verdict`, `VerdictRules`)

Reads the line report and the parameters (input-side numbers only, so it does
not wait for a render). "Spread" = Variation x the 100 % offsets; when the Takes
alike rule fires its fix's Variation is counted already, so fixes do not fight.

| issue | on | line | fix (bounded, idempotent) |
|---|---|---|---|
| Pitch far | \|Pitch\| + spread > 4.5 st, not a creature | "Pitch moved 7 semitones: this will sound processed" | Pitch toward 0 until \|Pitch\| + spread <= 4 ("Keep it believable") |
| Creature | the same on a creature character | "Pitch moved 7 semitones: a creature, not a person (as Ogre means)" (note) | |
| Formant far | \|Formant\| + spread > 22 %, not a creature | "Formants moved 26 %: the voice starts to sound like another species" | Formant toward 0 until <= 18 % ("Bring formants back") |
| S harsh | the line has S (S level > -30 dB) and the S moves up (Formant up x S Follow + 4 % per 100 % of bright Tone) > 6 % | "Sibilants are harsh at this formant shift (S moved up 9 %)" | S Follow down to what keeps it under 5 % (at most 10 %); Tone down if it alone is past ("Keep the S where it was") |
| Puppet | \|Pitch\| >= 2 st and \|Formant\| >= 8 % in opposite directions | "Pitch goes down while the formants go up: it sounds like a puppet" | Formant = 3 % per semitone of Pitch, +-18 ("Move formants with the pitch") |
| Takes alike | Takes >= 2 and Variation < 10 % | "The takes are nearly the same: a crowd of them will sound doubled" | Variation 35 ("Vary the takes") |
| Peaks | line peak + Output > Ceiling + 2 dB (loudness is matched) | "Peaks will hit the ceiling by 4 dB: the limiter will squash them" | Output = Ceiling - peak (0.5 dB steps, never up) ("Turn the output down") |
| No voice | voiced share < 15 % | "Little voiced speech found (whisper or noise): pitch and formants will change little" (note) | |
| Quiet | line loudness < -45 LUFS | "The line is very quiet (-52 LUFS): quiet words may be missed" (note) | |

Headline: DROP A LINE (no report), N TO FIX, BELIEVABLE, BELIEVABLE, N NOTES;
a creature that is otherwise fine reads A CREATURE (, N NOTES). Up to 6 lines.

## The API for the editor

Plain C++ in namespace `mum`.

```cpp
// MasqueradeParams.h
enum ParamIndex { pCharacter, pPitch, pFormant, pRate, pBreath, pTone, pIntonation, pJitter, pDrift, pSFollow,
                  pVariation, pSeed, pTakes, pMatch, pOutput, pCeiling, pLiveTake, pMode, kNumParams };
enum Command { cmdStop = 0, cmdArm = 1, cmdPlaySource = 2, cmdResetLive = 3, cmdTake0 = 4 /* + t: play take t+1 (0..15) */ };
constexpr int kModeTakes = 0, kModeLive = 1, kMaxTakes = 16, kNumCharacters = 15, kCharCustom = 14;
struct FixTarget { int param; float value; };
int characterFix (int c, FixTarget* out /* kCharacterFixCount = 11 */);   // returns the count; one undo step

// MasqueradeAnalysis.h
struct TakeSettings { int index; float pitchSt, formantPct, rate, breath, tone, intonation, jitter, drift, sFollow;
                      float offPitch, offFormant, offRate, offTone, offBreath; uint32_t seed; bool match; float outputDb, ceilingDb; };
TakeSettings takeSettings (const float* params, int take /* 0 = the character, 1..16 */);
bool isNeutral (const TakeSettings&);
struct TakeInfo { TakeSettings s; double seconds; float inLufs, outLufs, peakDb, limitDb, matchDb; std::array<float, 64> peaks; bool ok; };
struct Segment { float t0, t1; uint8_t type; };   // FrameClass: fcQuiet 0, fcVoiced 1, fcUnvoiced 2 (fcOther 3 only in cls)
struct LineReport { bool ok; double sr, seconds, hopSeconds; int nFrames;
                    std::vector<float> f0, levelDb; std::vector<uint8_t> cls; std::vector<Segment> segments;
                    std::array<float, 256> wave; std::array<float, 64> envDb;   // envPointHz (i): 100 Hz .. 8 kHz, log spaced
                    float f1, f2, f3, medianF0, f0Lo, f0Hi, voicedFraction, unvoicedFraction; int sibilants;
                    float lufs, peakDb, sibilanceDb; };
bool analyseLine (const float* mono, int n, double sr, LineReport& out);       // render thread
struct VerdictLine { char text[120]; int issue; bool note; int nFix; FixTarget fix[3]; char fixLabel[40]; };
struct Verdict { int state; char headline[48]; VerdictLine line[6]; int n; };   // state -1 none, 0 BELIEVABLE, 1 TO FIX, 2 notes
Verdict verdict (const LineReport* rep, const float* params, const VerdictRules& = {});

// MasqueradeDsp.h
struct Take { std::vector<float> audio; TakeInfo info; };                       // mono
bool renderTakes (const float* params, const float* src, int n, double sr, std::vector<Take>& takes,
                  LineReport* repOut = nullptr, const std::atomic<bool>* cancel = nullptr);   // takes 1..Takes
bool renderTake (const float* params, int take, const std::vector<std::vector<float>>& in /* channels x samples */,
                 double sr, std::vector<std::vector<float>>& out, TakeInfo* info = nullptr,
                 const LineReport* rep = nullptr, const std::atomic<bool>* cancel = nullptr);   // any channel count
```

- **The line** lives in memory slot 0 (mono, up to `Dsp::kSourceSeconds` = 8 s),
  the takes in slots 1..16 (up to `Dsp::kSlotSeconds` = 12 s; 8 s at 0.7x is
  11.4 s), saved with the session. Load a file with
  `sk::render::loadFileToSlot (proc, f, 0, mum::Dsp::kSourceSeconds, err)`;
  ARM INPUT (`cmdArm`) records the next line into slot 0 (`View::captures` goes
  up). As Tongues: on the render thread call `renderTakes` on slot 0, write each
  take to a WAV (drag-out) and put line + takes back with `proc.loadMemory`
  (meta `{ sr, SLOTS, then length, peak, flag per slot }`). Re-render when the
  line (`memVersion`) or a sound parameter changes (all but Mode, Live Take,
  Character), like Tongues' debounce.
- **Take cards**: `TakeInfo` (offsets, seconds, loudness, limiter, 64 peaks) from
  `renderTakes`; before a render, `takeSettings (params, i)` gives each card's
  pitch / formant / rate at once. Play with `proc.sendCommand (cmdTake0 + i)`
  (i = 0..15), the line with `cmdPlaySource`, stop with `cmdStop`.
- **Drop a take** (a file of any channel count, as Herald / Exorcist):
  `renderTake (params, take, in, sr, out, &info)`; take 0 is the character
  without variation. Output length = input / rate; latency removed.
- **"What I hear" plate**: `analyseLine` on slot 0 (render thread, on each
  `memVersion`): waveform, f0 contour (`f0`, `cls` per frame of `hopSeconds`),
  `segments`, the envelope `envDb` with F1-F3; a take's envelope is the same
  curve moved by its formant ratio.
- **Verdict line**: `Verdict v = verdict (&report, params)` whenever the report
  or a parameter changes; a fix button with `fixLabel` writes `fix[0 .. nFix)`
  as one undo step.
- **Live** (`View`, filled on the audio thread): `live`, `neutral`, `liveTake`,
  now `inF0`, `cls`, `levelDb`, `pitchSt`, `matchDb`, `limitDb`, `outLevel`; the
  last 128 frames `histF0 / histLevel / histPitch / histCls` (oldest first) for a
  live contour; playback `playing`, `playSlot`, `playPos`; `armed`,
  `recording`, `recProgress`, `captures`, `hasSource`, `sourceSeconds`,
  `takeSeconds[16]`, `takesInMemory`, `memVersion`; `latency`, `latencyMs`.
  `cmdResetLive` restarts the live trackers.
- **Character list**: picking one writes `characterFix (c, out)`.

Suggested cards (the editor decides): I THE CHARACTER (list, Pitch, Formant),
II THE VOICE (Breath, Tone, Intonation), III THE PACE (Rate, Jitter, Drift),
IV THE CROWD (Takes, Variation, Seed, take cards), V THE S (S Follow, Match),
VI THE OUTPUT (Mode, Live Take, Output, Ceiling).

## Test results (`tests/t_mum.cpp`; 225 checks, 3 old failures, see VERSIONS.md)

Synthetic speech, 48 kHz: a -12 dB/oct harmonic source through a Klatt cascade
(F1-F4 700 / 1220 / 2600 / 3500 Hz), 180-300 ms syllables, S (4.5-10 kHz noise,
110 ms) and T (a 6 ms burst and aspiration) in the gaps; one flat-f0 (120 Hz)
line, one with intonation (+-12 % between syllables, +-8 % glides).

- Report: f0 120.0 Hz, F1 711 F2 1186 F3 2576; S frames unvoiced 29/31, vowel
  cores voiced 148/148.
- Pitch (formants kept), offline, -6..+6 st: f0 within 4.4 cents (+-4 st: 1.5);
  envelope correlation 0.991-0.997; loudness 0.00 dB. Live -4 / +3 st: +1.4 /
  0.0 cents.
- Formant -30..+30 %: best-fit envelope warp within 0.5 % of the request, F1 /
  F3 peaks within 2.3 % (F2, on F1's skirt, within 7.3 %), f0 within 1 cent,
  moved-envelope correlation >= 0.997. Live +15 %: x1.147.
- Rate 0.7 / 0.85 / 1.15 / 1.4: length exact, speech span within 0.4 %, f0
  within 0.1 cent.
- Sibilants: HF (> 4 kHz) energy of the S / T ranges within 0.24 dB at +-4 st,
  0.05 dB at +7 st, 0.4 dB at +-20 % formant.
- Intonation 0 / 150 %: f0 spread 1.52 -> 0.44 / 2.23 st. Drift 100 %: rms 11.8
  cents (largest 27, tracker noise included). Jitter 100 %: syllables moved rms
  8.6 ms (largest 15 by the envelope match; the engine's bound is 12 ms).
  Breath 70 %: periodicity above 2.5 kHz 0.99 -> 0.41. Tone +-50 %: vowel tilt
  +4.0 / -4.1 dB (0.3-0.8 against 2.5-3.5 kHz).
- Loudness: takes 0.00 dB; live (3-10 s) within 0.02 dB; layouts within 0.23 dB.
- Takes: 16 at Variation 60 %: in range, distinct (0.93); 6 takes in 0.9 s (27x
  real time); same seed bit-identical, another seed differs; each take's pitch as
  set (within 1 cent); waveform correlation between takes <= 0.04.
- Live: block sizes 512 / random 1-2048 / 37 identical; renderTake repeats.
- Latency as the table; impulse peak at the reported latency (neutral, tone,
  formant); all amounts 0: bit exact in 1, 2, 6, 8 channels; latency the same
  for every setting.
- Layouts 1 / 2 / 6 / 8 (a busy setting): finite, under the ceiling; CPU (one
  core) 3.6 / 5.0 / 10.8 / 13.0 % (stereo 48 kHz under the 8 % budget).
- Characters (take 0): finite, under -1 dBFS, loudness 0.00 dB; envelope
  correlation (moved by the character's formant ratio) 0.997-1.000, syllable
  envelope correlation 0.957-0.994 (all 15, safe-range ones >= 0.971).
- Presets: 27 of 27 render finite and under the ceiling.
- Verdict: defaults BELIEVABLE; 7 st / 26 % / S Follow 80 / Variation 5 ->
  4 TO FIX -> fixes -> BELIEVABLE, fixing again changes nothing; puppet found and
  fixed; Ogre reads A CREATURE; peaks found and fixed.
- Takes mode plays slot 2 exactly (input muted); ARM INPUT records a 3.96 s line.
- 44.1 and 96 kHz: +3 st within 0.1 cent.

## Not sure / to check by ear

- Everything is measured on synthetic speech (clean harmonics, no room, no
  jitter or shimmer). Real voices will show the vocoder's phasiness on long
  vowels and a softer attack on shifted voiced onsets; the numbers above say
  pitch, formants, timing, S and loudness are right, not that it sounds natural.
- The voicing thresholds (0.6 / 0.4, top shares 0.45 / 0.3 / 0.12) are tuned on
  the synthetic line; breathy or noisy takes may flip frames between shifted
  and passed (a voiced frame wrongly called unvoiced keeps its top unshifted).
- Envelope preservation on a single pure tone (a whistle) is ill-defined: a
  1 kHz sine shifted 4 st loses 18 dB. Not a voice case.
- Breath strength (noise 1.0 x envelope at 1 kHz, +6 dB/oct) and the character
  table values are first guesses for listening.
- Memory: 17 slots x 12 s (39 MB at 48 kHz, 78 MB at 96 kHz) saved with the
  session; fewer or shorter slots if that is too heavy.
- Live CPU on 7.1 is 13 % of a core (every channel but the LFE is vocoded).

## The mood (1.6.0)
Five parameters appended: Mood Intensity and four axes, Calm - Panicked, Healthy - Injured, Fresh - Exhausted, Friendly - Hostile (-100 to +100 %). In `takeSettings` (so a take, the live insert and the take cards agree) the axes, scaled by the Intensity, are added to the take's pitch, rate, breath, tone, intonation, jitter, drift and formant; the calm, healthy, fresh and friendly sides move 0.35 as far. Two new engine terms in the pitch ratio (`Engine`, with Pitch Drift): a tremor (a sine at 4 to 6.5 Hz by seed, up to 48 cents) and an unevenness (smooth value noise every 10 ms, up to 50 cents). At Intensity 0 nothing changes. Tests: `tests/t_emotion.cpp`. Presets leave the mood alone.

## The shift (1.7.0)
Pitch and Formant are no longer made by the grains: the grain engine (`Engine`, `setExternalShift`) cuts them at the voice's own pitch and formants, logs the pitch to apply (Pitch + Intonation + Drift + mood, semitones) and how voiced the sound is (0..1) every 64 samples, and `Shifter` (Aether's `aether::Engine`, Voice mode, Balanced, `formantLock` with the Formant ratio, formant tracking) applies them, one engine per channel pair (a lone channel or the centre goes to both sides). The shifter's ratio acts on sound centred half its latency earlier and its mix on sound a whole latency earlier, so each is read from there (`shiftFor`). Unvoiced parts are not shifted (mix 0). Live latency = grain engine + Aether frame (+ the limiter); the dry path is delayed by the same. Takes are rendered the same way and trimmed by the shifter's latency.
