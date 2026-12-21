# Apothecary - Mix

A mix-bus insert for game, film and music mixes: a **mix doctor** with four angles in one signal path, each usable on its own. Mono, stereo, 5.1 and 7.1, in = out. Free standalone (own code, no Summoner Kit DSP), browser name "Apothecary - Mix".

**Track mode (1.3.0).** Apothecary has two modes, chosen the first time an instance opens (and again with the MODE button): Bus (everything below) and Track, a per-track doctor with a Role. Track mode: `ApothecaryTrackParams.h` (18 `trk_*` parameters, the seven Roles and what each stands for), `ApothecaryTrackDsp.h` (the engine: rumble filter, five tone dials, de-esser, Punch, Level, Hold Loudness, Width, limiter; and the Analyzer that listens, and `autoSet`, the Doctor), `ApothecaryTrackEditor.*` (the mode picker, the Track window, the window that swaps between them). LISTEN AND SET writes only the dials from the rumble filter to Hold Loudness's target, in one undo step, with a reason for each in the DOCTOR panel. Mono or stereo (channels 0 and 1; other channels pass). Tested offline on synthetic voices only (`tests/track_test.cpp`); every Role curve and threshold is a first guess to tune from listening notes.

Status 1.0.0: engine, analysis, verdict, parameters and processor written; the engine is tested offline (`plugins/standalones/Apothecary/tests/apothecary_test.cpp`, all passing); the editor (`ApothecaryEditor.h/.cpp`) is written and seen in headless renders (tools/uishot), not yet in a VST3 build. In CMake and the standalones workflow. Nothing has been auditioned.

| File | What |
|---|---|
| `Source/ApothecaryParams.h` | parameter table (`apo::kParams`), specs (`kSpecs`), 20 presets (`kPresets`), help text |
| `Source/ApothecaryAnalysis.h` | layouts, DSP basics, BS.1770 loudness / true peak (copied from Loudmark), `TapAnalyzer`, `Analysis` structs, `TripleBuffer` |
| `Source/ApothecaryDsp.h` | `apo::ApothecaryDsp`, the engine |
| `Source/ApothecaryVerdict.h` | `VerdictTracker` (verdict, hysteresis, fixes), `autoStep` |
| `Source/ApothecaryProcessor.h/.cpp` | JUCE processor: APVTS from the table, channel map, presets, state, spec linking, 10 Hz verdict timer, Auto, `applyFix` |

## The four angles
1. **DOCTOR**: slow analysis of the input (pre tap) and of the output (post tap) and a verdict (ALL CLEAR / WORTH A LOOK / N PROBLEMS) with up to 6 one-line problems, each with a severity and, where one is safe, a **FIX** button (a few parameter values). Nothing changes the sound until a fix is pressed, except **Auto Doctor** (off by default: small bounded steps every 6 s).
2. **SURROUND BUS CHAIN**: per speaker group tone, a linked glue compressor, width / surround balance / mono bass, Dialogue Lift, LFE management, bus limiter.
3. **SPEC MASTER**: a target menu, a slow loudness rider and a true-peak look-ahead limiter, with a report (gain, limiter reduction, LRA, "needs N dB more headroom").
4. **MACROS**: Weight, Air, Depth, Punch (0-100 %), each driving several modules, loudness-compensated.

## Speaker groups and layouts
Engine channel order L R C LFE Ls Rs Lsr Rsr (the processor maps the host's order by channel type, as Loudmark).

| Layout | Front | Centre | LFE | Sides | Rears |
|---|---|---|---|---|---|
| mono | M | - | - | - | - |
| stereo | L R | - | - | - | - |
| 5.1 | L R | C | LFE | Ls Rs | - |
| 7.1 | L R | C | LFE | Lss Rss | Lsr Rsr |

Absent groups are ignored (their parameters do nothing; the editor should dim them). Pairs (front, sides, rears) get mid/side width and mono bass. Dialogue Lift and the dialogue check need a centre; LFE management needs an LFE; Depth does nothing on mono.

## Signal path
```
in -> [pre tap] -> TONE -> MACROS -> GLUE -> SPACE -> DIALOGUE LIFT -> LFE -> SPEC RIDER + OUTPUT
   -> TP LIMITER (bus / spec ceiling, plus LFE ceiling) -> bypass crossfade -> [post tap] -> out
```
- Audio runs on a fixed 32-sample grid (internal FIFO), so results do not depend on the host block size. **Latency = limiter look-ahead (3 ms + 17 samples) + 32**, constant for a sample rate: 193 samples at 48 kHz, 181 at 44.1, 337 at 96, 625 at 192.
- Every module is skipped while it is at its neutral value (gains 0 dB, ratio 1:1, width 100 %, macros 0, switches off), and the limiter is a pure delay while neither the Spec Master nor the bus limiter is on. So **at defaults the output is the input delayed by the latency, bit for bit** (tested at 1/2/6/8 channels and 44.1-192 kHz).
- Smoothing: all gains, frequencies and amounts one-pole smoothed (30 ms; on/off crossfades 10 ms), per 32-sample block with per-sample gain ramps. Filters that switch on (rumble, mono bass, bass redirect, LFE low-pass) crossfade in.
- **Bypass** (host bypass and the `bypass` parameter) crossfades over 20 ms to the input delayed by the same latency; once settled it is the delayed input exactly. The chain keeps running while bypassed.
- Threading: `process()` never allocates or locks. The analysis is handed to the UI through a lock-free triple buffer every 50 ms (one reader: the processor's 10 Hz timer).

### Stage details
- **TONE** (all mains = every channel but the LFE, unless noted): Rumble Filter (24 dB/oct high-pass, below 10 Hz = off); Tilt (high shelf around 1 kHz, gain t, overall -t/2). Per group: low shelf, low-mid bell (B1), high-mid bell (B2), high shelf, trim (these also act on the LFE group). Surround polarity flip for sides and/or rears (crossfaded).
- **MACROS**: see below. Same-loudness compensation: K-weighted power of the mains before and after the macro stage, averaged over about 1 s, gain = sqrt(Pin/Pout) within +-12 dB, smoothed; frozen on silence. The LFE is not compensated (BS.1770 ignores it).
- **GLUE**: feed-forward, RMS detector (5 ms) per group with **sensitivity** (dB added to that group's level, LFE -6 by default), soft knee 6 dB, threshold, ratio (1:1 = off), attack, release. **Link** blends one shared detector (the loudest sensitivity-adjusted group) with each group's own: GR_g = depth_g x (link x GR_shared + (1 - link) x GR_own). Makeup, Mix (parallel). Gain computer at a quarter rate, interpolated.
- **SPACE**: front width and surround width (side/rear pairs) as mid/side (the mid, the phantom centre, is never touched); surround balance (surrounds +b/2, fronts -b/2 dB); Mono Bass (each pair's side signal minus its 12 dB/oct low-passed part below the frequency; 20 Hz and up, 0 = off).
- **DIALOGUE LIFT** (centre present): speech band (1-4 kHz) power of the centre vs the other mains (150 ms); duck = lift x depth x clamp((others - centre + 9 dB) / 9, 0, 1), attack 60 ms / release 400 ms; applied as a 2 kHz bell (Q 0.7) cut on every main except the centre.
- **LFE**: Bass Redirect (LR4 crossover on every main; mains keep the highs, their lows are summed into the LFE at -10 dB); LFE Low-Pass (LR4). LFE ceiling is in the limiter.
- **SPEC RIDER + OUTPUT**: see Spec Master. Output trim (dB) before the limiter.
- **LIMITER**: Loudmark's true-peak look-ahead limiter (4x BS.1770 detection, 3 ms look-ahead, 60 ms release, 0.1 dB margin), linked over all channels, plus a second gain path for the LFE alone (LFE Limit / spec LFE ceiling). Ceiling = spec ceiling (Spec Master on), bus ceiling (Bus Limiter on), the lower of the two when both are on.

## Parameters
103 parameters, all in `apo::kParams` (`id`, `name`, `lo`, `hi`, `def`, knob skew `centre`, `decimals`, `unit`, `kind` float / toggle / choice, `choices`, `help`). Values reach the engine as real units (choices as 0, 1, 2...). Never rename an id. Enum `apo::ParamIndex`; group fields with `apo::gp (group, field)`.

| Section | id (default) |
|---|---|
| Macros | `weight` `air` `depth` `punch` (0-100 %, 0) |
| Bed tone | `rumbleHp` (0-80 Hz, 0 = off), `tilt` (+-6 dB, 0) |
| Glue | `glueThresh` (-40..0, -18 dB), `glueRatio` (1-10, 1 = off), `glueAttack` (0.1-100, 10 ms), `glueRelease` (20-2000, 200 ms), `glueMakeup` (0-12, 0 dB), `glueLink` (0-100, 100 %), `glueMix` (0-100, 100 %) |
| Space | `frontWidth`, `surWidth` (0-200, 100 %), `surBalance` (+-6 dB, 0), `monoBass` (0-250 Hz, 0 = off), `surFlip` (Normal / Flip sides / Flip rears / Flip both) |
| Dialogue | `dlgLift` (0-100, 0 %), `dlgDepth` (1-9, 4 dB) |
| LFE | `lfeLowpass` (0-200 Hz, 0 = off), `bassRedirect` (0-160 Hz, 0 = off), `lfeLimit` (off), `lfeCeiling` (-24..0, -6 dBTP) |
| Spec Master | `specOn` (off), `spec` (choice, Streaming -14), `target` (-36..-6, -14 LUFS), `ceiling` (-9..0, -1 dBTP), `maxLra` (0-30 LU, 0 = none), `specLfeCeil` (-24..0, -1 dBTP), `riderSpeed` (Slow / Medium / Fast, Medium), `riderRange` (3-18, 12 dB), `hold` (off) |
| Bus | `busLimit` (off), `busCeiling` (-12..0, -1 dBTP), `output` (-24..+12, 0 dB) |
| Doctor / host | `auto` (off), `bypass` (off) |
| Per group x5 (`fr` `ce` `lfe` `sd` `rr`) | `<g>Trim` (-24..+12, 0 dB), `<g>LowDb` (+-12, 0), `<g>LowHz` (30-500, 100), `<g>B1Db` (+-12, 0), `<g>B1Hz` (60-2000, 300), `<g>B1Q` (0.3-6, 1.0), `<g>B2Db` (+-12, 0), `<g>B2Hz` (1k-16k, 3500), `<g>B2Q` (0.3-6, 1.4), `<g>HighDb` (+-12, 0), `<g>HighHz` (1.5k-16k, 8000), `<g>Sens` (-24..+12, 0; LFE -6 dB), `<g>Depth` (0-100, 100 %) |

**Specs** (`kSpecs`: target LUFS / TP ceiling dBTP / max LRA / LFE ceiling / pass tolerance LU): Streaming -14 / -1 / - / -1 / 1; Streaming loud -16 (Apple) -16 / -1; Mobile -16 / -1 / LRA 10; Broadcast EBU R128 -23 / -1 / LRA 20 / tol 0.5; ATSC A/85 -24 / -2 / tol 2; Console/game -24 / -1 / tol 2; Console/game -23 / -1 / tol 2; Cinema -27 / -2 / tol 2 (an approximation: theatrical mixes are calibrated by level, not LUFS); Custom (the four values from the parameters). Choosing a spec writes target, ceiling, max LRA and LFE ceiling; editing one of them switches the choice to Custom (processor, as Loudmark).

**Presets** (20, sparse: each sets only what it needs, the rest is default; bypass and auto are never touched): Clean Slate, Game Mix Glue, Dialogue First, Streaming Master, Broadcast Safe, ATSC Delivery, Console Game -24, Mobile Loud, Weight and Air, Surround Tamer, Wide and Deep, Punchy Bus, Mud Remover, De-Harsh, Bass Managed 5.1, LFE Safe, Cinema Stem, Mono-Safe Low End, Warm Glue, Air Lift. `apo::presetValues (i, current, out)` writes the full array.

## Macro mappings (x = macro / 100)
| Macro | What it drives |
|---|---|
| **Weight** | low shelf 110 Hz +4.5x dB and sub shelf 45 Hz +2x dB on the mains; low-band saturation (below 120 Hz: tanh drive 2.5 plus a little even harmonic, DC-blocked at 25 Hz) mixed in by x; LFE +3x dB (5.1/7.1) |
| **Air** | high shelf 9 kHz +5x dB; exciter: band above 3.5 kHz, tanh drive 8 plus even harmonic, high-passed again at 5 kHz, added at 2x |
| **Depth** | front width x(1 + 0.4x), surround widths x(1 + 0.25x), surrounds +2.5x dB, and a decorrelated bloom: phase-only all-pass cascades (5 sections, no delays, so no echoes or early reflections) of the fronts (above 150 Hz) into the side signal (stereo, 0.30x) and into Ls/Rs (0.25x) and Lsr/Rsr (0.20x) |
| **Punch** | one gain for all mains: transient shaper (fast 0.5/15 ms vs slow 25/150 ms peak envelopes; up to 0.6x times the transient in dB, at most 12) times parallel compression (4:1 above the running level - 6 dB, blended in at 0.5x with 6 dB makeup, normalised) |

All four are then loudness-compensated (see MACROS above). Tested at 100 % on stereo and 5.1: loudness change within +-0.15 LU for each macro and all four together.

## Analysis (both taps; what the UI can draw)
Per tap (`apo::TapAnalysis`), from 10 ms blocks; slow statistics only update on blocks above about -70 dBFS (silence freezes them):
- **Loudness**: momentary, short-term, integrated (BS.1770-4 gated) and LRA (EBU 3342); LFE weight 0, surrounds 1.41.
- **Peaks**: true peak (post tap; held 2 s then -20 dB/s) and max since reset; sample peak; **crest** = held sample peak vs RMS of the loudest main channel.
- **Spectral balance**, 10 bands (edges 15 / 35 / 80 / 150 / 400 / 800 / 2k / 5k / 9k / 14k / 20k Hz: Rumble, Sub, Bass, Mud, Box, Mids, Harsh, Sibilance, Brilliance, Air), one band-pass per band per main channel, 2.5 s average, calibrated so pink noise reads 0 in every band. `bandDb` = level vs pink; `bandDevDb` = deviation from the **target curve** (dB vs pink: -4, 0, +0.5, +0.5, 0, -0.5, -2.5, -4, -5.5, -6.5: a little fuller bass, about -1.5 dB/oct above 1 kHz), re-referenced so the median of bands Sub..Brilliance is 0 (one hot band cannot pull the others). While the centre carries dialogue the bed's balance leaves the centre out (speech is mid-heavy by nature). Also per group: `groupBandDevDb`, `groupBandShare`.
- **Image** (channel covariance, 1.5 s): front correlation (full band and below 150 Hz), front width % (side/mid amplitude, 100 = uncorrelated), front mono loss; side and rear correlation; **fold-down collapse**: 5.1/7.1 to Lo/Ro (ITU: C, Ls, Lsr at -3 dB, LFE dropped) and to mono (0.707 (Lo + Ro); stereo: 0.707 (L + R)), as fold power vs the uncorrelated sum (0 dB = nothing cancels, + = coherent, - = cancels), with the pair that cancels most and how much that pair loses of its own sum.
- **Faults**: DC offset (two 2 s means, worst channel); flat tops per second (runs of 3+ identical samples above 0.05: clipped before this point); overs per second (10 ms blocks with true peak above 0 dBFS).
- **LFE**: LFE RMS, LFE vs the mains' low end (bands Rumble..Bass), LFE highs (above 200 Hz vs the LFE), LFE peak (held).
- **Dialogue**: centre speech band (0.8-5 kHz) vs all other mains (dB); active when the centre band is above -60 dB and holds over 20 % of the centre's energy.

Besides the taps: `SpecReport` and `Dynamics` (glue GR per group, duck dB, macro compensation dB, punch gain, bypass mix).

## Verdict (ApothecaryVerdict.h)
Judged on the **post tap** (what is heard), so a pressed fix shows up as the problem shrinking. `VerdictTracker::update (analysis, params, dt)` at about 10 Hz. Until 3 s of non-silent audio it reads LISTENING; on silence (short-term under -60 LUFS) it keeps the last verdict.

Each issue has a measure m (bigger = worse), a "worth a look" threshold, a "problem" threshold and a hysteresis margin. It must hold 1 s to appear or go up a level and stay below (threshold - margin) for 2.5 s to drop. A fixed issue is hidden for 5 s (`fixApplied (kind)`) while the analysis catches up. Up to 6 issues, sorted by severity (1..2 = look, 2..10 = problem). Headline: ALL CLEAR, WORTH A LOOK, "1 PROBLEM", "N PROBLEMS".

| Issue | m | look / problem / margin | Fix (absolute values, bounded) |
|---|---|---|---|
| Input clipped | flat tops / s (pre tap) | 0.5 / 3 / 0.3 | none ("clipped before this plugin") |
| Overs (Spec Master off) | held TP dBTP | 0 / 0 / 0.3 | Bus Limiter on, ceiling min(current, -1) |
| DC offset | dBFS | -50 / -40 / 3 | Rumble Filter 20 Hz (if off) |
| Rumble | dev Rumble | 6 / 10 / 1.5 | Rumble Filter 30 Hz (40 if m > 10); then +10 Hz, at most 60 |
| Boom | max dev Sub, Bass | 5 / 8 / 1.5 | low shelf 120 Hz, cut below |
| Mud | dev Mud | 4 / 7 / 1.5 | B1 bell at the bump (150-450 Hz), Q 1.0 |
| Boxy | dev Box | 4 / 7 / 1.5 | B1 bell (380-900 Hz), Q 1.4 |
| Harsh | dev Harsh | 4 / 7 / 1.5 | B2 bell (1.8-5.5 kHz), Q 1.2 |
| Sibilance | dev Sibilance | 5 / 8 / 1.5 | B2 bell (5-9.5 kHz), Q 2.0 |
| Thin | -avg dev Sub, Bass | 6 / - / 1.5 | Weight +25 % (at most 60) |
| Dull | -avg dev Brilliance, Air | 7 / - / 1.5 | Air +25 % (at most 60) |
| Squashed (short-term > -40) | 6 - crest dB | 0 / - / 0.7 | Punch +25 % (at most 50) |
| Mono collapse | max(-fold mono, -0.6 x pair loss) | 3 / 6 / 1 | surround vs front pair: flip that surround group; L/R with negative low correlation: Mono Bass 150 (200 if m > 6); otherwise none ("check their polarity") |
| Fold-down cancel (5.1/7.1) | same, stereo fold | 3 / 6 / 1 | as above |
| Out of phase | -front correlation | 0.2 / - / 0.1 | front width x0.75 (at least 50 %); hidden while Mono collapse shows |
| Hot LFE | LFE vs mains' low end, dB | 6 / 10 / 1.5 | LFE trim down by (m - 3), at most -12 |
| LFE highs | LFE > 200 Hz vs LFE, dB | -15 / -8 / 2 | LFE Low-Pass 110 Hz (then -20 Hz, at least 60) |
| LFE peaks | held LFE peak dBFS | -1 / -0.1 / 0.5 | LFE Limit on, ceiling -3 |
| Dialogue buried (centre speaking) | -(centre vs rest) dB | 0 / 6 / 1.5 | Dialogue Lift 60 % and centre trim + min(4, m - 2); then centre +2 (at most +6) |
| Very loud (Spec Master off) | integrated LUFS | -9 / - / 0.5 | Spec Master on |
| Off target (Spec Master on, riding, 12 s) | abs(loudness - target) - tolerance | 0 / - / 0.3 | rider range +6 if the rider is pinned |
| No headroom | `headroomNeededDb` | 0.5 / 2 / 0.3 | none ("Needs N dB more headroom for X LUFS under Y dBTP") |
| LRA too wide (max LRA set) | LRA - max LRA | 0 / 4 / 0.5 | glue 2:1 at -24 dB if off, else rider Fast |

EQ fixes cut `1.3 x (m - 1.5)` dB, rounded to 0.5, 1..6, never below -6 dB in total, on the groups that carry the bump (share over 15 % and their own deviation over half the total's), all main groups if none stands out. The bell's frequency comes from a parabola through the band and its neighbours. Mud and Boxy share B1, Harsh and Sibilance share B2: when both show, only the worse keeps its fix. Fixes are **idempotent**: absolute values computed from the settings at verdict time (pressing twice = once).

**Auto Doctor** (`auto`, off by default): every 6 s the processor takes the worst issue whose rule is auto-safe (DC, Rumble, Boom, Mud, Boxy, Harsh, Sibilance, Hot LFE, LFE highs, Dialogue) and applies its fix, but dB gains move at most 1 dB per step (`apo::autoStep`), as one undo step. Never while bypassed.

All thresholds are first guesses from synthetic signals; tune from listening notes on real mixes.

## Spec Master
- **Rider** (on its own K-weighted meter of the chain before the rider): gated (momentary under max(-70, target - 30) LUFS freezes it) power average of the momentary loudness over 3 / 1.6 / 0.6 s (Slow / Medium / Fast); wanted gain = target - average + correction, within +-range; it moves there with down / up time constants 1.5 / 4, 0.8 / 2.2, 0.3 / 0.8 s. **Correction**: a slow integrator (12 s) on target minus a 4 s power average of the output's momentary loudness, -3..+4 dB, makes up for what the limiter takes so the integrated loudness lands. **Max LRA**: while the output LRA is above it, the averaging time shrinks by maxLRA / LRA (down to a quarter), so the rider follows the loudness closer and the range narrows. **Hold** freezes the rider and correction. Spec Master off: the rider glides back to 0 dB over about 0.3 s.
- **Limiter**: true-peak, look-ahead, at the spec ceiling (and the LFE path at the spec LFE ceiling).
- **Report** (`SpecReport`): state (off, listening, riding, holding), rider gain and its correction, limiter GR now and 3 s average, LFE limiter GR, output loudness (10 s average of the short-term), integrated, LRA, max TP since reset, `riderAtLimit` (the material itself needs more than the range), `headroomNeededDb` (> 0: limiter average GR past 3 dB, plus any shortfall under the target while the rider is not pinned), `onTarget`.
- Tested on 60 s of pink noise with slow dynamics, stereo and 5.1, two input levels, every spec: within +-0.15 LU of the target when the needed gain is within the rider range (the rest are reported as out of range), true peak never over the ceiling (worst -0.10 dB under); -6 LUFS under -3 dBTP reports "needs 6.2 dB more headroom".

## Public API (what the editor uses)
Processor (`ApothecaryAudioProcessor`, message thread):
- `apvts` (every id in `apo::kParams`), `editorState` (window scale, undo / redo stacks), `undoSet`.
- `const apo::Analysis& getAnalysis()`: refreshed by the processor's 10 Hz timer (do not read the engine directly: the triple buffer has one reader).
- `const apo::Verdict& getVerdict()`; `void applyFix (int issueIndex)` (one undo step, tells the tracker); `void resetMeters()`.
- `void applyPreset (int)`, `getNumPrograms()`, `getProgramName (int)`, `getCurrentProgram()`; `juce::String paramHelp (id)`; `float value (apo::ParamIndex)`; `int engineChannels()` (1, 2, 6 or 8: which groups exist, `apo::Layout::make (n)`).
- `createEditor()` returns `ApothecaryAudioProcessorEditor` in a `ScaledWindow` (design 1000 x 770). Layout: header; DOCTOR and BALANCE; METERS, MACROS, SPEC MASTER; GLUE and one strip per group present (EDIT: the group's 13 controls and its EQ curve); the bus / LFE / space row with MORE (Rumble Filter, Tilt, Surround Balance, Dialogue Depth, polarity).

Engine (`apo::ApothecaryDsp`, for tests and the processor): `prepare (sampleRate, numChannels)`, `reset()`, `setParams (const float* values)` (audio thread, kNumParams values), `process (float* const* ch, int n)` (engine order), `getLatencySamples()`, `readAnalysis (Analysis&)` (one reader), `resetMeters()` (any thread), `layout()`.

Structs the UI reads: `apo::Analysis { serial, numChannels, sampleRate, latencySamples, TapAnalysis pre, post, SpecReport spec, Dynamics dyn }`; `apo::Verdict { level, n, problems, listening, headline, Issue issue[6] }`; `apo::Issue { kind, level, severity, amount, freqHz, text, hasFix, Fix fix { n, ch[] {param, value}, label } }`; `apo::kRules[kind].name`; `apo::kBandNames`, `apo::kBandEdges`, `apo::bandCentreHz (b)`, `apo::kTargetDb`; `apo::kGroupNames`.

## What the editor must show
Follow `docs/design-system/README.md` (tokens, components). Suggested layout: a header (presets, bypass, undo / redo, help), four sections as tabs or columns: DOCTOR, BUS, SPEC, MACROS, and a footer (latency, layout, version).
1. **Doctor** (the first thing seen):
   - Verdict headline (`verdict.headline`, colour by `level`; LISTENING while `listening`).
   - Up to 6 issue rows: `text`, a severity bar (`severity`, look vs problem colour), a FIX button (`fix.label`, only when `hasFix`; calls `applyFix (i)`).
   - Spectrum: 10 bars or a curve of `post.bandDevDb` (0 = on target), with `pre.bandDevDb` as a ghost line; band names under it; mark bars beyond the look / problem thresholds.
   - Meters: `post.momentary`, `shortTerm`, `integrated`, `lra`, `truePeakDb` / `maxTruePeakDb`, `crestDb`; an image block: `frontCorr` (-1..+1), `frontWidthPct`, `foldStereoDb`, `foldMonoDb`; for 5.1/7.1: `lfeVsMainsDb`, `dialogueDb` (with `dialogueActive`), per-channel `channelRmsDb`.
   - Auto Doctor switch (`auto`), RESET METERS (`resetMeters()`).
2. **Bus**: group selector (Front, Centre, LFE, Sides, Rears; absent groups dimmed) with that group's 13 controls and a small EQ curve; bed controls `rumbleHp`, `tilt`; glue (`glueThresh`, `glueRatio`, `glueAttack`, `glueRelease`, `glueMakeup`, `glueLink`, `glueMix`) with a GR meter per group (`dyn.glueGrDb[g]`); space (`frontWidth`, `surWidth`, `surBalance`, `monoBass`, `surFlip`); dialogue (`dlgLift`, `dlgDepth`, duck meter `dyn.duckDb`); LFE (`lfeLowpass`, `bassRedirect`, `lfeLimit`, `lfeCeiling`, `spec.lfeLimiterGrDb`); bus (`busLimit`, `busCeiling`, `output`).
3. **Spec**: `specOn`, `spec` menu, `target`, `ceiling`, `maxLra`, `specLfeCeil`, `riderSpeed`, `riderRange`, `hold`; report: state, `riderGainDb` (and `correctionDb`), `limiterGrDb` / `avgLimiterGrDb`, `outLoudness` vs target (a needle or bar with the tolerance band), `outIntegrated`, `outLra` vs `maxLra`, `outMaxTpDb` vs ceiling, an ON TARGET badge (`onTarget`), "needs N dB more headroom" (`headroomNeededDb` > 0) and "rider at its range" (`riderAtLimit`).
4. **Macros**: four big dials WEIGHT, AIR, DEPTH, PUNCH; show `dyn.macroCompDb` (the loudness compensation) and `dyn.punchDb`; Depth dimmed on mono.

## Decisions and open points
- The verdict judges the output, and the spectrum leaves a speaking centre out; centre-only tone problems (muddy dialogue) are not flagged yet.
- Cinema is a LUFS approximation; LFE "hot" is judged against the mains' low end at channel level (the LFE's +10 dB playback gain is not added).
- Bass Redirect sums at -10 dB; Mono Bass uses a gentle 12 dB/oct split (about +1 dB at the corner) so no all-pass is needed.
- A kit-free self-contained copy of Loudmark's loudness, gating, true-peak and limiter code (standalones stay self-contained).
- CPU (offline, 7.1 at 48 kHz, one Xeon 2.1 GHz core): analysis only 3.1 %, everything on 6.3 %.

## Doctor context, reference and fix checking (1.10.0)
- `context` (Mix, Music, Film, Game, Dialogue, Reference, "Measure reference now"): `kContextCurve`, `kContextTonalScale`, `kContextJumpScale`, `kContextCrestRef` in `ApothecaryParams.h`. The engine hands the curve to both taps (`TapAnalyzer::setTarget`); `TapAnalysis::target` reports it so the window draws the same one. Reference uses `ApothecaryDsp::setReference` (10 values, dB vs pink; the processor keeps them as the `refCurve` property of the saved state).
- Fix checking: `VerdictTracker::fixApplied (kind, before, revert, n, fromAuto)` snapshots every rule's measure; 10 s later `evaluatePending` sets an `Outcome` (1 fixed, 2 better, 3 no effect, 4 side effect, 5 worse). States 3 to 5 block that rule's fix for 300 s; for an Auto step, 4 and 5 are reverted by the processor.
- New rules: Stereo imbalance, Surround imbalance, Pumping, Loudness jumps (`kRules`); `kExplain` holds the why / what-the-fix-does text shown on hover.
