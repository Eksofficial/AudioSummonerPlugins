# Exorcist - Voice

A cleanup tool for recorded voice (game and film VO, ADR, barks). It finds the
"hauntings" in a take (hum, hiss, mouth clicks, breaths, harsh S, plosives,
room), removes them gently, and says in plain words what is still there, with a
fix button for each. Kit plugin, group `alternative`, paid (licence product 15).
The version is in `VERSION`; what changed is in `VERSIONS.md`.

Files (`plugins/alternative/Exorcist/`): `Source/ExorcistParams.h` (parameters,
voice types, presets, help), `ExorcistDsp.h` (engine, `renderTake`),
`ExorcistAnalysis.h` (View, Analysis, verdict, fixes), `ExorcistProcessor.h/.cpp`
(traits), `tests/t_exo.cpp`, `plugin.cmake` (code `Exrc`, categories
`Restoration|Dynamics|EQ`; it lists `ExorcistEditor.h/.cpp`).
In CMakeLists, the alternative and all-plugins workflows, names and descriptions.

Test: `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Exorcist/Source plugins/alternative/Exorcist/tests/t_exo.cpp -o t_exo && ./t_exo [seed f0]`

## What it learns, and when (2.6.0, `learnNoise`)

- **Start** (fresh engine, RELEARN NOISE): no hiss, room, breath or de-ess work until a noise is known. It is known after 0.1 s of
  steady sound that is not a voice (frame energy within 4 dB, pitch strength under 0.35), or after 1.5 s of any sound, from the
  lowest smoothed power of each bin in that time (x 2.9). So a clip that starts on a word is left alone, and a steady machine
  (tonal, so never "not a voice") is learned after 1.5 s. The cost: the first 0.1 s of hiss of a fresh engine is heard.
- **Gaps**: a frame under -110 dBFS never counts. A drop of 20 dB under the known floor (gate, dither) is believed only after 5 s.
  When the noise comes back after a believed drop, at about its old level, 0.25 s of it is learned outright. The hum statistics wait too.
  SFX hits keeps nothing over a gap (every clip there is its own sound, often a noisy one).
- **Prepare** at the same rate keeps noise, hum, speech level and room. Lock Randomness still restarts from a fresh copy.
- **`renderTake`**: the second pass starts from the median of the profiles of the first 10 s after the first look, so a fade or
  silence at the end does not reach the start. A dropped word under 1.5 s with no steady noise in it is left as it is.

## Signal path

Every channel is processed the same way; all detection runs on the channel
mean, so stereo and surround images stay as they are. Layouts: mono, stereo,
5.1, 7.1 (the kit's opt-in `processMulti` hands the engine every input channel
in kit order L R C LFE Ls Rs Lsr Rsr; a surround input into a stereo output is
folded at the end).

1. **Clicks** (look-ahead LAc = 3 ms). 4th-order high-pass at 3.5 kHz of the
   channel mean against a robust running level and the recent peak envelope.
   Repair in every channel: in a pause least-squares AR interpolation (LSAR,
   order 24, AR fitted on the 10 ms before); over loud sound a zero-phase 3 kHz
   low-pass over the gap (an AR guess there can miss a glottal pulse).
2. **Hum**. Notch bank (`x - d * bandpass(x)`, 2.5 to 3.5 Hz wide at the
   fundamental, wider by 12 % per harmonic) on the tracked mains and up to 8
   harmonics. Depth 100 % = 48 dB.
3. **STFT** (N = 1024 at 44.1/48 kHz, 2048 to 96 kHz, 4096 above; hop N/4;
   sqrt-Hann; channel pairs packed into one complex FFT; D = 2 frames of
   decision look-ahead). One real gain per bin, the sum in dB of:
   - **Hiss**: decision-directed Wiener on a learned noise profile (tracker on
     noise-like frames, held under a 1.5 s minimum-statistics bound), smoothed
     over frequency (wider at the top) and time; `reduction = min(Floor,
     amount x Wiener dB)`, Keep air scales it down above the voice type's air
     frequency.
   - **Room**: late reverb estimate `P(t - Td) x exp(-13.8 Td / RT)` minus the
     noise, only where the bin is decaying; RT measured per band (250 Hz-1 k,
     1-2 k, 2-4 k, 4-8 k) from free-decay segments; Td = 50 ms (Tail) or
     16 ms (Early); off below RT 0.3 s, full from 0.55 s; at most 14 dB x amount
     (Early 9), 3 dB on loud frames.
   - **Breath**: whole frame, up to Breath reduce dB, never while voiced
     speech is within the look-ahead.
   - **De-ess**: the voice type's S band (centre / 1.7 .. centre x 1.7, raised
     cosine skirts), GR = amount x excess (max 18 dB).
   - **De-plosive**: below the voice type's pop band top (skirt to 2x),
     GR = amount x (strength + 8) (max 30 dB).
4. **Level**: slow evener on voiced frames (short 0.4 s against long 6 s
   level, up to +-9 dB x amount, 0.25 s smoothing, frozen in pauses).
5. **Output** gain, then a linked look-ahead limiter (LAl = 2 ms, min filter +
   moving average, 80 ms release) at Ceiling.

Latency = LAc + N + D x N/4 + LAl: 1776 samples at 48 kHz (37 ms), 1756 at
44.1 kHz, 3552 at 96 kHz. Constant, reported to the host.

With every amount at 0 (Hum depth, Hiss, Breath, Mouth clicks, De-ess,
De-plosive, Room, Even-out 0, Output 0 dB, signal under the Ceiling) the output
is the input delayed by the latency, bit for bit (the STFT path is crossfaded
out and skipped). Parameter changes are smoothed (per frame in the STFT, 20 ms
ramps for the STFT path and Listen, 10 ms for Output); bypass is the kit's.
No allocation or locks in the audio path.

**Listen** ("what I removed") outputs input minus output, time-aligned, before
the evener and after Output gain (so removed + output = input exactly with
Even-out 0 and the limiter idle).

## Parameters

| # | id | name | range | default | card |
|---|---|---|---|---|---|
| 0 | `humDepth` | Hum Depth | 0-100 % (100 = 48 dB) | 80 | I THE HUM |
| 1 | `humMains` | Hum Mains | Auto, 50 Hz, 60 Hz | Auto | I (Auto 50/60) |
| 2 | `humHarmonics` | Hum Harmonics | 1-8 | 8 | gear |
| 3 | `hissReduce` | Hiss Reduce | 0-100 % | 50 | II THE HISS |
| 4 | `hissFloor` | Floor | 0-40 dB (most it takes) | 15 | II |
| 5 | `keepAir` | Keep Air | 0-100 % | 30 | II |
| 6 | `breathReduce` | Breath Reduce | 0-30 dB | 18 | III THE BREATH |
| 7 | `breathNatural` | Natural | on/off | on | III |
| 8 | `mouthClicks` | Mouth Clicks | 0-100 % | 50 | III |
| 9 | `deEss` | De-ess | 0-100 % | 70 | IV THE TEETH |
| 10 | `dePlosive` | De-plosive | 0-100 % | 75 | IV |
| 11 | `roomReduce` | Room Reduce | 0-100 % | 20 | V THE ROOM |
| 12 | `roomMode` | Tail / Early | Tail, Early | Tail | V |
| 13 | `evenOut` | Level Even-out | 0-100 % | 0 | VI THE VOICE |
| 14 | `ceiling` | Ceiling | -12..0 dB | -1 | VI (presets leave it) |
| 15 | `voiceType` | Voice Type | Warm male, Bright female, Child, Whisper, Creature | Warm male | plate list |
| 16 | `listen` | Listen: What I Removed | on/off | off | plate switch (presets leave it) |
| 17 | `output` | Output | -12..+12 dB | 0 | gear |

Help text for each is `exo::help (i)`. Natural keeps every breath at least
36 dB under the speech level and ramps at 2 dB per frame (else 3). Mouth clicks
sets the repair threshold: a click is repaired when its ratio is at least
`clickK x (1.5 - 0.6 x amount)`; 0 detects (for the list) but repairs nothing.

**Voice types** (`exo::kVoiceTypes`): de-ess centre / threshold over speech /
pop band top / breath band and level / hum notch width / noise reduction
(over-subtraction, smoothing, scale) / click K / voiced threshold / air start:

| | S centre | S thr | pops to | breath band, under speech | notch | NR beta, alpha, x | click K | voiced | air |
|---|---|---|---|---|---|---|---|---|---|
| Warm male | 5.5 k | -6 | 100 | 250-3000, -6 dB | 2.5 Hz | 1.5, .980, 1 | 10 | .50 | 8 k |
| Bright female | 7 k | -4 | 150 | 350-4000, -6 | 3.0 | 1.5, .980, 1 | 10 | .50 | 9 k |
| Child | 8 k | -3 | 180 (+1 dB) | 400-4500, -6 | 3.5 | 1.4, .980, 1 | 11 | .50 | 10 k |
| Whisper | 6 k | -8 | 120 | breaths off | 3.0 | 1.0, .985, 0.7 | 12 | .50 | 8 k |
| Creature | no de-ess | | 80 (+4 dB) | 200-2500, -14 | 3.0 | 1.3, .980, 1 | 16 | .35 | 7 k |

**Presets** (29, in `ExorcistParams.h`; one that names no voice type leaves yours alone, `factoryKeeps`; the first 23): Exorcist (defaults), Just
Listen (every module 0: analysis only, transparent), Clean Take, Gentle Touch,
Noisy Room Fix, Mic Hum Fix, Hum 50 Hz (Europe), Hum 60 Hz (Americas), Sibilant
Voice, Breathy Whisper, Creature Mutter, Phone Line, Narrator, Game Barks, Lip
Smack Remover, Pop Shield, Dry the Room, Early Reflections, Warm Male VO,
Bright Female VO, Child Actor, Field ADR, Full Exorcism.

## Detector rules (frame = one hop, about 5.3 ms)

Levels are band powers of the frame in dBFS (`4/N^2 x sum of bin powers`).
`E` = 100 Hz-10 kHz; floor = the same band of the noise profile.

- **Active** E > floor + 9 dB; **quiet** E < floor + 4 dB.
- **Voiced**: active and pitch strength (normalised autocorrelation of the
  channel mean at about 12 kHz, 60-500 Hz, 20 ms window, hum harmonics
  notched out) above the voice type's threshold.
- **Speech level** `sl`: voiced frames and active frames within 10 dB of it,
  within 20 dB of the recent peak (decays 10 dB/s); rises at 0.05, falls at
  0.01 per frame.
- **Hum**: complex demodulators (3 Hz wide, about 6 kHz rate) at every
  harmonic of 50 and 60 Hz with side probes at +-15 Hz; dB-averaged (1 s) only
  in frames that are not active and 0.2 s after activity. A harmonic is found
  after its centre/side ratio stays above 20 dB for 0.25 s (lost under 9 dB for
  1 s). Auto picks the mains with more found power (switches at 4x). Drift is
  tracked by the phase advance of the found harmonics (loop gain 0.012 per
  frame, +-0.8 Hz). "Over" = narrow ratio minus 15.2 dB (noise in a 100 Hz
  band). Remain = max over found harmonics of (over - notch depth on it).
- **Hiss floor**: the noise profile from 300 Hz to 10 kHz (dBFS); out = the
  same of the output, dB-averaged over frames within 1.5 dB of the floor.
- **Clicks**: HF peak > clickK x running mean AND > 0.22 x clickK x recent peak
  envelope (30 ms) AND > -66 dBFS; ends when back under the level around it for
  16 samples; longer than 1.5 ms = a sound starting (rejected); rejected too if
  a peak at least half as big came 2.5-12.5 ms before (a voice's next pulse) or
  the low band jumps 9.5 dB with it (a voice onset).
- **Harsh S**: active, S band within 3 dB of the 300 Hz-3 kHz band, S band
  above `sl + threshold`; an event is a run of at least 4 frames (gaps of 2)
  peaking 2 dB or more; remains when its peak minus the de-ess GR is over 3 dB.
- **Plosive**: active, pop band over (mid + 6 + margin), over its own running
  average + 9 + margin and over `sl - 15`; event = at least 2 frames; remains
  when strength - GR > 2 dB.
- **Breath**: breaths on for the voice type, not voiced, E > floor + 3 dB,
  E < `sl + breath rel`, HF (4-10 k) at least 3 dB under the breath band, the
  breath band at least 40 % of E, 80 ms or more since voiced speech; an event
  is a run of 120 ms or more (gaps of 2 frames); it is loud (remains) when its
  loudest frame after the gain is above `sl - 24 dB`.
- **Room RT**: free-decay segments (from a peak 20 dB over the floor, fitted
  from 8 dB under the peak, at least 6 points and 6 dB of fit, until a 2 dB
  rise or the floor + 6), RT = -60 / slope, kept 0.08-4 s, log-averaged (0.15
  per segment); reported once there are 2 segments. Input band 500 Hz-4 kHz;
  "rt out" the same on the output.

## Verdict rules (`VerdictKeeper`, `VerdictRules`)

Before 3 s of audio: LISTENING. A haunting is **found** (input) and **still
there** (output) by these rules; each switches on after its condition held
1 s; counts switch off after 2 s clear, levels (hum, floor, room) as soon as
they are under their off threshold.

| kind | found | still there (on / off) | line | fix (bounded, idempotent: from input-side numbers) |
|---|---|---|---|---|
| Hum | harmonic found, over >= 3 dB | remain > 10 / < 6 dB | "Hum at 50 Hz is still 14 dB above the floor" | Hum depth = max(cur, (over + 8) / 0.48); Mains -> Auto if forced to the other; Harmonics -> 8 if a higher one was found |
| Hiss | floor in > -60 dBFS | floor out > -58 / < -60.5 | "Noise floor is still -48 dBFS (aim below -60)" | Hiss 90 % / sqrt(Strength), Floor = max(cur, floor in + 63) |
| Harsh S | any in 30 s | >= 3 / <= 1 remaining | "31 harsh S sounds remain" | De-ess = max(cur, 100 (1 - 2 / p80 excess) + 5) |
| Plosives | any | >= 1 / 0 | "3 plosive pops remain" | De-plosive = max(cur, 100 (s - 1.5) / (s + 8) + 5), s = the strongest pop |
| Clicks | any | >= 2 / 0 | "12 mouth clicks remain" | Mouth clicks = max(cur, 100) |
| Breaths | any | >= 2 / 0 loud | "5 loud breaths remain" | Breath reduce = max(cur, loudest breath rel + 27) |
| Room | RT in >= 0.4 s | RT out > 0.5 / < 0.4 s | "The room still rings for about 0.6 s" | Room 100 %, Tail |

These are what the engine needs: every fix divides them by Strength, and raises Strength just far enough when the dial alone
(at its top) cannot get there. A fix never turns anything down.

Lines in this order (up to 5): hum, hiss, harsh S, plosives, clicks, breaths,
room. Headline: **ALL CLEAN** (nothing still there), **HAUNTED** (everything
found is still there), else **N HAUNTINGS REMAIN** ("1 HAUNTING REMAINS").
When a module's dial or Strength moves, its events of the last 30 s are judged again with the new settings (`rejudge`), up or
down. Another voice type starts them afresh. The LEFT column takes its colour from the verdict, so the two agree.

## What the editor shows, and the API it reads

Everything is plain C++ in namespace `exo`. The kit fills `exo::View` with
`Dsp::fillView` (audio thread, try-lock) and the editor reads it through the
processor's view (as every kit editor does).

```cpp
enum Kind { kHum, kHiss, kClicks, kBreaths, kHarshS, kPlosives, kRoom, kNumKinds };
extern const char* const kKindNames[kNumKinds];   // "Hum", "Hiss", "Mouth clicks", "Breaths", "Harsh S", "Plosives", "Room"
enum Meter { mHum, mHiss, mBreath, mClicks, mEss, mPlosive, mRoom, mEven, mLimit, kNumMeters };
constexpr int kCols = 256;                        // take picture columns (about 0.1 s each)

struct Heard  { int count, recent, remain; float value; bool found; };
struct Column { float inDb, outDb, floorDb; uint16_t marks; };   // bit k = kind k found, bit 8+k = still there
struct View
{
    Heard heard[kNumKinds];
    float humHz; int humBase /*50, 60, 0*/, humFound, humTop, humNotched;
    float humLevelDb, humOverDb, humRemainDb;
    float floorInDb, floorOutDb, speechDb;
    float rtIn, rtOut; int rtSegments;
    float sExcessDb, plosStrengthDb, breathRelDb;   // used by the fixes
    float meter[kNumMeters];                        // dB each module takes now (mEven signed, mClicks = repairs/s)
    Column col[kCols]; int colHead, colCount; float colSeconds;
    double seconds; int latency, voiceType; bool listening; uint32_t serial;
};
```

- **What it hears** (plate, left): for each kind `kKindNames[k]`, `heard[k].found`
  (lit), and the number: Hum `humBase` Hz (or `humHz`) and `humFound` harmonics;
  Hiss `floorInDb` dBFS; Room `rtIn` s; the others `heard[k].count` (since the
  last reset; `recent` = last 30 s, `remain` = still there).
- **Take picture** (plate, middle): newest column is
  `col[(colHead - 1) & (kCols - 1)]`, `colCount` valid, `colSeconds` each; draw
  `inDb` / `outDb` (and `floorDb`) and a mark per set bit of `marks` (low byte
  found, high byte still there).
- **Voice type** (plate, right): parameter `voiceType` as a list; **Listen**
  switch: parameter `listen` (`listening` mirrors it).
- **Cards**: the parameters above; card pictures can follow `meter[]` and the
  hum/room numbers.
- **Verdict line**: keep one `exo::VerdictKeeper` in the editor and call
  `Verdict v = keeper.update (view, params, dtSeconds)` on its timer (params =
  the current parameter values, in table order). Show `v.headline`
  (`v.state`: -1 listening, 0 ALL CLEAN, 1 HAUNTED, 2 N REMAIN) and
  `v.line[0 .. v.n)` with `text`; a fix button with `fixLabel` when
  `nFix > 0`; pressing it sets `kParams[fix[i].param].id` to `fix[i].value`
  for i < nFix (as one undo step, through the host). `exo::makeFix` is the
  same rule for one kind.
- **Commands** (`proc.command`): `Dsp::cmdResetAnalysis` (0: counts and
  picture from now), `Dsp::cmdRelearnNoise` (1: learn the noise afresh).
- **Dropped files**: `ExorcistMap::loadTake` reads up to 10 minutes with the file's own channels (1 to 8), `renderTake` runs on the
  render thread and `writeTake` writes 24 bit with the same speaker layout. Every render gets a new name; `Rendered` holds the
  newest file of the take in the window and the ones that went to the DAW (`kept`, never written over or deleted). The chip has a
  file only while the render matches the settings. Without a licence the render goes through `sk::lic::Nag`, so files under 45 s
  come out whole.

## Test results (seed 7, f0 125 Hz; 172 checks pass; section 19 holds the 2.6.0 cases)

- Every amount 0: bit-exact in 1, 2, 6, 8 channels; latency 1756 / 1776 / 3552
  at 44.1 / 48 / 96 kHz, impulse and speech correlation at exactly that.
- CPU (one core, varies by run): about 2 % stereo 48 kHz, 4-6 % 7.1, 3.4-3.9 % stereo at 96 kHz.
- Hum -40 dBFS 50.0 / 59.9 Hz: 34-45 dB down at the first three harmonics,
  tracked to 50.000 / 59.899 Hz.
- Hiss (default): white -50 / -40, pink -45: 14-15 dB down in gaps, voice
  level within 0.3 dB; floor read within 0.6 dB.
- Clicks: 20/20 found; spikes at least 12 dB down (over speech about 11-12 dB,
  in pauses 52 dB of energy); none found on clean voices.
- Breaths -18 dB: 17 dB down, 8/8; harsh S: S band 5 dB down, 9/9; pops: low
  band 21 dB down, 8/8; room RT 0.7 s read 0.67 s, 60 %: tail 3.6 dB down.
- Clean voice (male, female, child) through the default: differs by -57 /
  -53 / -51 dB, ALL CLEAN, nothing found.
- Haunted take (hum, hiss -52, 16 clicks, 8 breaths, 9 harsh S, 6 pops): weak
  settings HAUNTED -> its fixes -> ALL CLEAN; the default preset and Full
  Exorcism give ALL CLEAN.

## Not sure / to check by ear

- All tuning is on synthetic speech; real takes may need the thresholds moved
  (they all live in `VerdictRules`, `kVoiceTypes` and a few constants at the
  end of `Dsp`).
- Clicks over loud voiced speech are band-cut, not interpolated (their part
  under 3 kHz stays); a click right at a voice onset is not repaired (taken
  for the onset); one test voice (f0 160 Hz, seed 11) had one click missed.
- Breath removal may also lower a soft unvoiced consonant ('h', 'f') at the
  start of a phrase (only 10 ms of look-ahead); Natural softens it.
- Hum needs quiet parts to be found (about 2 to 10 s into a take).
- Render: the narrow hum notches need about 0.2 s to build up at the very
  start of a render.
