# Coven - SFX

A layer-stack coordinator for sound-effect layering (not for music or voice).
Put one Coven on every LAYER track of one sound effect (impact, body, tail, air,
sub, texture) and, optionally, one on the SFX bus as the MASTER. Each layer picks
a Role and a Group; the instances of a Group find each other and clean up the
stack automatically: spectral carving, low-end ownership, time alignment and
polarity, a Weight macro, a Master that keeps the stack as loud as its layers were and glues it, a Role Shape (the layer EQ'd and compressed into its
role's range), a Make-up control with a lost / made-up readout, and a plain
verdict with fix buttons. Kit plugin,
group `alternative`, free (version: see `VERSION`). Engine, analysis, parameters and
presets are tested offline (`tests/t_cov.cpp`, `tests/t_master.cpp`); the window is `CovenEditor.h/.cpp` (wide Hand, two pages: a layer's six cards,
the Master's three; the Role turns the page).

Files (`plugins/alternative/Coven/`): `Source/CovenParams.h` (parameters, role
table, presets, help), `CovenLink.h` (both transports: the same-process registry
and the frame stores), `CovenMemory.h` (what an instance remembers), `CovenMaster.h` (Match, Glue, the peak rule), `CovenDsp.h` (engine, capture), `CovenAnalysis.h` (View,
verdict, fixes), `CovenProcessor.h/.cpp` (traits), `tests/t_cov.cpp`,
`plugin.cmake` (code `Covn`, categories `Mastering|EQ|Analyzer`; it lists
`CovenEditor.h/.cpp`). In CMakeLists, the alternative and all workflows, names, descriptions and DAW_SETUP.

Tests: the same line with `t_master.cpp` for the memory and the Master (parts: memory, align, match, mutes, glue, safety, hot, old).

Test: `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Coven/Source plugins/alternative/Coven/tests/t_cov.cpp -o t_cov && ./t_cov [seed]`

## How the layers hear each other (two transports)

Both feed the same analysis with the same data, so they give the same result.

**Same process (registry).** A static registry in the plugin binary (32 slots;
one per loaded copy of the binary, so instances in another process simply see
nobody). An instance claims a slot (lock-free compare-and-swap) the first time
it processes and releases it in its destructor; copies of the engine (the kit's
pristine copy, Lock Randomness restarts) never own or steal a slot. Every
**frame** (F = 256 samples up to 50 kHz, 512 up to 100 kHz, 1024 above), laid on
the host timeline grid (frame tag = timeline sample / F), it publishes its raw
input (the mean of its channels, as float) into a ring of 32 frames under a
seqlock, plus a status block (its analysis, for views and the Master). At the
end of frame k each instance analyses frame **k - 8** (2048 samples back at
48 kHz) of itself and of the others, by exact tag. Any host block of up to
8 F samples (2048 at 48 kHz) was therefore published in an earlier block, so
the result does not depend on the order the host runs the instances in, nor on
the block sizes (bit for bit, tested). The others are summed on a 2^-40
fixed-point grid, so the order of the slots does not matter either.

- A slot with no new frame for 96 frames (0.5 s: track muted, bypassed by the
  host, frozen, deleted) counts as gone. A missing frame of a live layer is held
  over (its last frame repeated) for up to 24 frames.
- A transport jump re-lays the frame grid at the new position; until the
  analysis has 8 frames of the new position it holds everything it learned.
  Frames left from an earlier pass of a loop are refused (each frame carries the
  writer's serial).
- While the host transport is stopped (no valid position) the instances run on
  their own counters and take each other's newest frame: it works, but is not
  guaranteed to repeat exactly. Renders and playback are exact.
- Host blocks over 2048 samples (48 kHz): frames come late, are held over, and
  the result can differ a little between runs. REAPER's anticipative FX can run
  tracks ahead of each other: same effect (safe, not exactly repeatable).
  Rendering with anticipative FX off, or the sidechain, is exact.

**Sidechain.** The plugin has an optional second input bus "Sidechain" (mono or
stereo; kit hook, see below). Send the OTHER layers' raw audio (sends taken
before their plugins) to it, or one bus of all layers (then set Sidechain Holds
= All layers: this layer's own input is subtracted). The sidechain mean is
stored with the same frame tags and analysed 8 frames later, exactly like the
registry. With the sidechain, Coven knows the others only as a sum: no roles of
the others, no per-layer list, "the other layers" in its lines.

**Link** (parameter): Auto (the registry if it sees any other layer of the
Group, else the sidechain if it carries a signal (over -90 dBFS in the last
second)), Same process, Sidechain. The View says which one is in use and how
many layers it sees.

Honest limits: same-process needs a host that loads all instances in one
process. REAPER, Ableton Live, Cubase/Nuendo, Logic, Pro Tools, Studio One and
most hosts do. Bitwig sandboxes plugins by default (each in its own process):
use the sidechain there, or set Bitwig's plugin hosting to "Within Bitwig" or
"Together". REAPER with "Run as separate process" per FX, too, sees nobody.

### Sidechain wiring per host (use pre-FX sends of the layers)

- **REAPER**: give the layer track 4 channels; on each other layer track add a
  send to it, Pre-FX, to channels 3/4; in Coven's pin connector the sidechain
  inputs are 3/4. Or route all layers pre-FX to one bus track and send that bus to
  3/4 of each layer (Sidechain Holds = All layers).
- **Bitwig**: Coven's device header, Sidechain: pick the other layers' track (or
  a group of them, Pre FX) as the source.
- **Ableton Live**: in Coven's device, open the Sidechain section, Audio From =
  the other layers' track or group, tap "Pre FX".
- **Cubase / Nuendo**: activate Side-Chain on Coven, add a Side-Chain send on the
  other layers' tracks (pre-fader, pre-insert where possible).
- **Logic**: Coven's plugin header, Side Chain = a bus fed by the other layers'
  pre-fader sends.
- **Pro Tools**: Key input = a bus fed by pre-fader sends of the other layers.
- **Studio One**: the sidechain button in Coven's header, then add sends from the
  other layers to "Coven Sidechain".

## Signal path of a layer

All channels are processed alike (mono, stereo, 5.1, 7.1 through the kit's
`processMulti`; a surround input into a stereo output is folded as in Exorcist);
detection runs on the channel mean.

1. **Delay line**: every channel is delayed by the fixed latency **LAT = 4 F**
   (1024 samples, 21.3 ms at 48 kHz, 23.2 ms at 44.1 kHz; 2048 at 88.2/96 kHz,
   4096 above) plus the alignment shift (negative = earlier, at most +-10 ms).
   A shift change crossfades the two taps over 20 ms. The latency reported to
   the host never changes.
2. **Polarity**: the sign ramps over 10 ms.
3. **Low cut**: 4th-order Butterworth high-pass (two SVFs), crossfaded in and out
   over 50 ms, the corner glides in log frequency (0.2 s).
4. **Carve**: 24 SVF bells (Q 2.5) at the band centres. The wanted curve goes
   through the inverse of the bells' interaction matrix, so the response at
   each band centre is the wanted one. Coefficients every 32 samples, gains glide
   (10 ms).
5. **Role Shape** (`kShapes`, below): the role's high-pass, low-pass and bell
   (SVFs), then a channel-linked feed-forward compressor. Amount glides 50 ms; a
   role change fades the old shape out (50 ms) before the new one fades in.
6. **Gain**: Weight + the shape compressor's make-up (Keep Loudness) + Make-up +
   Output (smoothed, 20 ms). The Master: its own chain (below), then Output.

Everything off (Depth 0, Low End Off, Align Off, Polarity Off, Weight 50,
Role Shape 0, Make-up 0, Output 0), and also with any setting while it sees
nobody (except a Manual low cut, Manual shift / Invert, a Role Shape and
Make-up, which are your own processing): the output is the input delayed by
LAT, bit for bit; skipped stages cost nothing. A Master with Match
off and Glue 0 is bit exact too. Bypass is the kit's (click-free). No allocation
or locks in the audio path.

## Memory (1.12)

What a layer learned (its own and the others' long-term spectrum, onsets, the carve's gains, the align shift, polarity, corner, make-up) is kept:
- **Saved with the session** (`saveExtra` / `loadExtra`: "coven1 " and hex words with a checksum, about 5 KB; an engine prepared later takes it up at its
  first block). A bad or cut text, or one of another role, group or rate, is ignored. A session from before 1.12 has none and learns as it always did, once.
- **An export starts from it and changes nothing in it**, so two bounces are bit identical (`setOffline`). Lock Randomness too (`setHostFlags`).
- **Solo and mute do not wipe it**: a layer that hears nobody plays what it knows for 10 s of its own sound, then lets go (never in an export).
- RELEARN, RESET, a new role and a new group forget it.
- Auto align could stay stuck on a shift that its evidence no longer supported: it now lets go after 1 s of evidence for being in place.

## The Master (1.12, `CovenMaster.h`)

- **Match** (`match`, default on). Each layer publishes a second ring: its raw input and its output, K-weighted. The Master finds each layer in the
  bus (delay by phase-weighted correlation, strongest first; then its gain per side by least squares), so it knows the faders and pans. The gain is the
  loudness of the layers' raw sum at those faders over the loudness of what arrives. A layer's own Output and Make-up are taken as meant: they are not undone.
  It is one steady gain: it moves in the gaps between hits, and only slowly in a sound without gaps.
- **Peak rule**: Match and the glue's make-up together never lift the peak over -1 dBFS; where the layers' own sum already peaks over that, by 2 dB at most
  over it (less near -1). It holds back at once and gives back after 5 s of sound that never needed it.
- **Glue** (`glue` 0-100 %, `through` 10-60 ms): a bus compressor whose threshold follows the stack's own loudness (`ref + 4 - 13.5 x glue`), detector over
  90 Hz without the LFE, one gain for all speakers, release 80-400 ms by itself, steady make-up of what it took, 3 dB at most.
- **States** (`MatchState`): off, listening, holding, no layers, lost (it cannot find the layers in the bus: it keeps the last gain), changed (a fader moved),
  other (another Master of the group already matches). Joined by sidechain only there is nothing to match against: glue only.
- **The listen key** (`cmdListenOn` / `cmdListenOff`, 60 s at most): every layer of the group plays raw, the Master brings that to the loudness the stack has now.
  Never in an export; a closed window or a removed Master lets go.
- **Old sessions and user presets** without `match` open a Master with Match off and Glue 0 (`upgradeState`, `upgradePreset`): bit exact as before.
- Limits: at high Glue the 3 dB cap leaves the stack 1 to 3 LU quieter; layers that already clip the bus keep some of the loss, for the peak rule.

## Analysis (once per frame, on frame k - 8)

- **Bands**: 24 log-spaced bands 20 Hz-20 kHz (0.415 octave). Bands 0-10 (to
  475 Hz) are 4th-order band-passes, calibrated so white noise reads like the
  FFT bands; bands 11-23 come from one 4F-point Hann FFT that carries this layer
  (real) and the others (imaginary). Smoothed with the Carve Speed (attack /
  release: Fast 8 / 120 ms, Medium 25 / 300, Slow 80 / 900) and slowly (1 s, for
  loudness, low end, Weight). Silent frames (both under -100 dB) freeze
  everything: what the last hit taught stays for the next one.
- **Low-band coherence** (bands 0-9): leaky (2 s) energies and cross terms of
  this layer and the others, raw and as heard (this layer shifted and with its
  polarity). Loss in a band = 10 log10 ((E1 + E2 + 2C) / (E1 + E2)).
- **Alignment**: onset curves (rise of the log envelope of a 150 Hz high-passed
  signal, 0.5 ms envelope, -60 dBFS floor) and a low band (< 250 Hz), both
  decimated by 16 (3 kHz) and cross-correlated over +-10 ms, leaky over 4 s;
  the best lag is refined with a parabola. Confidence = normalised correlation.
- **Loudness**: a band estimate of the BS.1770 K weighting.

## The modules

1. **Carve** (Depth, Max Cut, Speed). Per band: R = others - this layer (dB);
   s = smoothstep ((R + 9) / 12); cut = -Depth x Max Cut x yield(role, band) x s
   x presence(others, -80 to -70 dB). A silent layer keeps its cut ready for its
   next entry. **Keep Loudness**: what the carve and the low cut take away comes
   back in the bands the role owns (weight max(0.15, 1 - yield), 0.2 where it
   is carved), solved for the layer's K-weighted loudness (bisection), up to
   min(6, Max Cut) dB, smoothed 0.3 s. So the layer keeps its loudness and the
   stack gets cleaner, not quieter.
2. **Low end** (Low End, Low Cut). Sub and Body (and the Master) keep their lows.
   Auto, other roles: if the others carry low end (bands under 130 Hz above
   -70 dB), the corner = 1.15 x the centre of the highest of those bands within
   10 dB of their strongest, clamped to the role's range (Impact 40-100, Tail
   60-160, Air 150-400, Texture 40-120, Custom 30-120 Hz). Nobody else low: no
   cut. Manual: Low Cut (any role).
3. **Align** (Off / Auto / Manual, Align Range, Manual Shift). Auto: Sub and Body
   are the reference and never move; other roles move by -late when the
   confidence is 0.25 or more, the peak beats lag 0, and |late| is 1 ms or more
   (moves under 0.3 ms are ignored). Manual: Manual Shift. **Polarity** (Off /
   Auto / Invert): Auto flips a non-reference layer when the low band's
   correlation at the lag it is heard at is under -0.30, back over -0.10. All
   decisions are made from raw signals (never from each other's processed
   output), so instances never chase each other.
4. **Coherence check**: worst low band (40-310 Hz), its loss before and as
   heard, the layer it fights (registry: the loudest other in that band), and
   the correlation at the found lag (a delayed layer that will cancel once lined
   up is flagged before it is lined up).
5. **Weight** (0-100 %, 50 = neutral). Tilt per region (dB at 100 %, negated at
   0 %): Sub region +4, Body +3, Tail 0, Impact -2.5, Air -4 (log-interpolated
   over 50 / 190 / 780 / 3300 / 11000 Hz). Each layer gets a broadband gain =
   what that tilt does to its own spectrum minus what it does to the whole stack
   (this layer + the others: the same numbers for every instance), within +-6 dB,
   so the stack keeps its loudness.

6. **Role Shape** (0-100 %, 0 = off; Custom and Master have none). At amount a
   the high-pass corner is 10 x (hp / 10)^a Hz, the low-pass 20000 x (lp /
   20000)^a Hz, the bell gain a x its dB, the ratio 1 + (ratio - 1) a. The
   compressor: RMS detector (detMs, the channels' mean square), soft knee 6 dB,
   attack / release on the gain reduction (dB), threshold in dBFS. It works
   alone too (it is the layer's own processing). The estimates the verdict uses
   (mud after, sub after, the per-layer output spectra) include the shape's EQ
   curve; the status block's carve curve is the carve plus the shape, so the
   Master and the other layers see the shape too (`LayerView.carveDb` of the
   other layers is that sum; this layer's own is the carve only).
7. **Level account** (what Keep Loudness and Make-up do). Keep Loudness gives
   back (a) the carve's and the low cut's loss, in the owned bands (module 1),
   and (b) the shape compressor's loss: 10 log10 (power in / power out of the
   compressor) over the frames with sound (1 s), times the role's `mkShare`, up
   to 6 dB, smoothed 0.3 s, applied as broadband gain (no feedback: it is
   measured before it). What the shape's filters remove is not made up (that is
   the point of the shape); Make-up (-12..+12 dB) gives level back by hand.
   The View reports `lostDb` = carve and low cut + shape EQ (K-weighted band
   estimate) + shape compressor, and `madeUpDb` = Keep Loudness (both) + Make-up.

### Role Shape at 100 % (`cov::kShapes`)

| Role | high-pass | low-pass | bell | compressor (thr, ratio, det / att / rel) | make-up share |
|---|---|---|---|---|---|
| Impact | 40 Hz, 12 dB/oct | - | +2 dB @ 3 kHz, Q 0.7 | -14 dBFS, 4:1, 1 / 12 / 80 ms (the first 12 ms pass) | 0 (the peak stays, the body after the hit comes down) |
| Body | 50 Hz, 12 dB/oct | 1.2 kHz, 12 dB/oct | - | -20 dBFS, 2:1, 8 / 15 / 150 ms | 1 |
| Tail | 200 Hz, 12 dB/oct | 6 kHz, 12 dB/oct | - | -30 dBFS, 2:1, 10 / 25 / 250 ms (smooths the decay) | 1 |
| Air | 4 kHz, 24 dB/oct | - | - | -30 dBFS, 2:1, 1 / 1 / 60 ms (fast, de-esses) | 1 |
| Sub | 25 Hz, 12 dB/oct | 120 Hz, 24 dB/oct | - | -18 dBFS, 2.5:1, 15 / 20 / 200 ms (even) | 1 |
| Texture | 150 Hz, 12 dB/oct | 8 kHz, 12 dB/oct | - | -26 dBFS, 1.5:1, 8 / 15 / 200 ms | 1 |
| Custom, Master | none | | | | |

## Roles (`cov::kRoles`)

What a role does: its carve yield per band (below), whether it owns the lows
(anchor: never cut by Auto Low End, the reference for Auto Align, never flipped
by Auto Polarity), its Auto low-cut range, its Weight region (`spectralTilt`),
its Role Shape (above) and the presets made for it.


Yield 0 = owns the band (never cut), 1 = gives way fully (log-frequency points):

| Role | yield | anchor | Auto low cut | colour |
|---|---|---|---|---|
| Impact | .9 @20, .8 @80, .85 @200, .6 @500, .15 @1.2k, 0 @2-6k, .35 @10k, .5 @20k | no | 40-100 Hz | `#E8A33A` |
| Body | .5 @20, .25 @60, 0 @90-400, .4 @800, .75 @2k, .9 @20k | yes | keeps | `#B5523B` |
| Tail | .95 @20, .9 @120, .85 @250, .4 @500, 0 @800-3k, .4 @6k, .6 @20k | no | 60-160 Hz | `#6F8FB8` |
| Air | 1 @20-400, .8 @1.5k, .4 @4k, 0 @7k+ | no | 150-400 Hz | `#BFE3EA` |
| Sub | 0 @20-80, .5 @140, .9 @250, 1 @20k | yes | keeps | `#6B3FA0` |
| Texture | .9 @20, .75 @500, .8 @20k | no | 40-120 Hz | `#7FA36A` |
| Custom | .5 everywhere | no | 30-120 Hz | `#A8A29A` |
| Master | Match and Glue | - | - | `#E9D9A6` |

## Parameters

| # | id | name | range | default |
|---|---|---|---|---|
| 0 | `role` | Role | Impact, Body, Tail, Air, Sub, Texture, Custom, Master | Custom |
| 1 | `group` | Group | 1-16 | 1 (presets leave it) |
| 2 | `link` | Link | Auto, Same process, Sidechain | Auto (presets leave it) |
| 3 | `scHolds` | Sidechain Holds | Other layers, All layers | Other layers (presets leave it) |
| 4 | `depth` | Carve Depth | 0-100 % | 0 |
| 5 | `maxCut` | Max Cut | 1-12 dB | 6 |
| 6 | `speed` | Carve Speed | Fast, Medium, Slow | Medium |
| 7 | `keepLoud` | Keep Loudness | on/off | on |
| 8 | `lowEnd` | Low End | Off, Auto, Manual | Off |
| 9 | `lowCut` | Low Cut | 20-400 Hz | 80 |
| 10 | `align` | Align | Off, Auto, Manual | Off |
| 11 | `alignRange` | Align Range | 1-10 ms | 10 |
| 12 | `alignShift` | Manual Shift | -10..+10 ms | 0 |
| 13 | `polarity` | Polarity | Off, Auto, Invert | Off |
| 14 | `weight` | Weight | 0-100 % | 50 |
| 15 | `output` | Output | -12..+12 dB | 0 |
| 16 | `roleShape` | Role Shape | 0-100 % | 0 (the role presets: 60-100) |
| 17 | `makeup` | Make-up | -12..+12 dB | 0 |
| 18 | `match` | Match | on/off (Master) | on (old sessions: off) |
| 19 | `glue` | Glue | 0-100 % (Master) | 35 (old sessions: 0) |
| 20 | `through` | Let Through | 10-60 ms (Master) | 30 |

Role Shape and Make-up were added at the end of the list, so saved sessions
keep their values (and open with both at 0, unchanged).

Help text: `cov::help (i)`. Presets (22, `kKeepFirst/Last` = Group..Sidechain
Holds; the 20 role presets also set Role Shape 60-100 %, Punch Sub 100): Coven (listen only), Cinematic Impact, Cinematic Body, Cinematic Sub,
Cinematic Tail, Air Layer, Texture Bed, Magic Cast, Magic Impact, Explosion
Stack, Explosion Debris, Footstep Layers, Creature Roar, Creature Breath, UI
Click Stack, Sword Hit, Sword Ring, Gunshot Crack, Gunshot Tail, Whoosh Pass,
Punch Sub, Stack Master.

## Verdict (`VerdictKeeper`, `VerdictRules`)

Before 1.5 s of sound: LISTENING... A layer that sees nobody: ALONE. A problem
is **found** (raw) / **still there** (as heard) after its condition held
0.5 s, and clears after 1 s.

| kind | found | still there | line | fix (bounded, idempotent) |
|---|---|---|---|---|
| Phase | worst low-band loss <= -2 dB, or timing found and correlation at the found lag <= -0.3 | loss as heard <= -1.5 dB, or that correlation x polarity <= -0.3 | "Impact and Body cancel at 97 Hz (-3.8 dB)" / "... are out of polarity at 97 Hz (correlation -0.32 once lined up)" | Polarity Auto (Sub / Body: Invert); Align Auto if timing found |
| Timing | not Sub/Body, confidence >= 0.25, abs(late) >= 1 ms | abs(late + shift) > 0.5 ms | "Impact is 6.8 ms late against the stack" | Align Auto, Range >= abs(late) + 1 ms; Polarity Auto if it will cancel once lined up |
| Low end | not Sub/Body, energy under 63 Hz > -60 dBFS and within 12 dB of the others' | the same after the low cut | "Tail carries sub under the low end (-25 dBFS under 63 Hz)" | Low End Auto (Manual: Low Cut >= 80 Hz) |
| Mud | role yields there (>= 0.25), adds >= 1 dB to the others' 150-475 Hz (weighted by their presence, 3 s) | >= 0.7 dB after the carve | "Tail and Body pile up at 150-500 Hz (+1.6 dB)" | Depth >= 90 %, Max Cut >= 8 dB |

Order: phase, timing, low end, mud (up to 5 lines). Headline STACK CLEAN /
MUDDLED (everything found is still there) / N PROBLEMS LEFT. **Master**: one row
per layer it sees, the same kinds from each layer's status ("...: fix it on the
Impact layer", no fix button there); the stack's buildup in the mud bands is
shown (`mudDb` / `mudPostDb`), not judged.

## The API for the editor

Plain C++, namespace `cov`. The kit fills `cov::View` with `Dsp::fillView`.

```cpp
constexpr int kBands = 24, kLowBands = 10, kMaxLayers = 8;
double bandLo (int b), bandCentre (int b);            // Hz
enum Transport { tNone, tSame, tSidechain };  extern const char* const kTransportNames[];  // "nobody", "same process", "sidechain"
enum Kind { kMud, kLowEnd, kTiming, kPhase, kNumKinds };  extern const char* const kKindNames[];
extern const RoleInfo kRoles[kNumRoles];              // .name, .colour (0xRRGGBB), .anchor, .hpLo/.hpHi
struct LayerView { bool valid, self; int slot, role; float bandDb[24], carveDb[24], postDb[24];
                   float shiftMs, lateMs, lowCutHz, loudDb, gainDb, cancelHz, cancelPostDb, mudPostDb, subPostDb, othersSubDb, cancelFoundDb, lowCorrFound;
                   int polarity, cancelWith; uint8_t found, still; };
struct View {
  int role, group, link, transport, seen;            // seen: layers it sees, itself included (Master: the layers)
  bool master, anchor, registry, scBus, scSignal;
  float meDb[24], othersDb[24], sumDb[24], carveDb[24], overlap[24], buildupDb[24];   // dB; overlap 0..1
  float mudDb, mudPostDb; int mudWith;
  float lateMs, alignConf, shiftMs; int alignState;  // 0 off, 1 listening, 2 following, 3 manual, 4 reference
  int polarity; float lowCorr, lowCorrPost, lowCorrFound;
  float bandCorr[10], bandLossDb[10], bandLossPostDb[10];
  int cancelBand; float cancelHz, cancelRawDb, cancelPostDb; int cancelWith; float cancelFoundDb;
  float lowCutHz, subDb, subPostDb, othersSubDb, loudDb, othersLoudDb, sumLoudDb, compDb, weightDb, gainDb;
  float shapeDb[24], shapeAmount, shapeGrDb, shapeLostDb, shapeCompLostDb, shapeMkDb;   // Role Shape: curve, amount 0..1 running, GR now, losses, make-up
  float carveLostDb, carveMadeDb, makeupDb, lostDb, madeUpDb;                          // the level account (dB)
  uint8_t found, still;
  LayerView layer[8]; int nLayers;                    // layer 0 = this one (a layer); registry layers after it
  int captureState; float captureSeconds;            // 0 idle, 1 armed, 2 recording, 3 ready
  double seconds; float activeSeconds; int latency; uint32_t serial;
};
```

- **Stack view**: per layer `layer[i].bandDb` (raw) / `postDb` (estimated
  output) coloured by `kRoles[role].colour`, `carveDb` as the carve curve; this
  layer against `othersDb`, the stack `sumDb` (Master: `meDb` = its input, the
  real stack; `othersDb` = the layers' estimated sum); `overlap` / `buildupDb`
  per band and `mudDb -> mudPostDb` as the mud meter; `shiftMs` / `lateMs`,
  `polarity`, `lowCutHz`, `loudDb`, `gainDb` (Weight + make-ups + Output).
- **Level account** (card VI): "lost `lostDb`, made up `madeUpDb` dB"; card V
  draws `cov::shapeDb (role, amount, hz)` and `shapeGrDb`.
- **Link status**: `transport` (`kTransportNames`), `seen`, `registry` (has a
  slot), `scBus` (sidechain bus on), `scSignal`.
- **Verdict**: keep one `cov::VerdictKeeper`, call `Verdict v = keeper.update
  (view, params, dt)` on the timer; `v.headline`, `v.state` (-1 listening,
  0 clean, 1 muddled, 2 N left, 3 alone), `v.line[0..n)` with `text`,
  `fixLabel`, `fix[0..nFix)` (param index, value: set them as one undo step).
  `cov::makeFix` is the rule for one kind.
- **Commands** (`proc.command`): `Dsp::cmdResetAnalysis` (0), `cmdCapture` (1,
  arm the Master capture), `cmdClearCapture` (2), `cmdRelearnAlign` (3), `cmdListenOn` (4), `cmdListenOff` (5).
- **The Master in the View**: `matchState`, `matchDb`, `glueMakeDb`, `glueGrDb`, `heldBackDb`, `masterGainDb`, `loudInLufs`, `loudOutLufs`, `rawPeakDb`,
  `busPeakDb`, `outPeakDb`, `listening`; on a layer `masterSeen`, `masterHoldsDb`, `masterGlueDb`, `stackLossDb` (`stackLossKnown`), `holding`; `LayerView::lossDb`.
- **Capture** (any instance; meant for the Master): after `cmdCapture` the next
  sound of the output (folded to stereo) from the first sample over -60 dBFS
  until 1.5 s under -70 dBFS (0.15 s kept) or 8 s. `View::captureState == 3`:
  ready; then, on the message thread, `bool Dsp::copyCapture
  (std::vector<std::vector<float>>& out, double& sampleRate) const` (allocates).
  The editor reaches the engine with `SkProcessor::engineForUi()` and writes
  a WAV for the kit's `DragChip` (`SkRender.h`). The
  buffer is 8 s stereo float (3 MB at 48 kHz) in every instance.
- Parameters: the table above (`cov::kParams[i].id`).

## Kit changes (opt-in, other plugins unchanged)

`SkProcessor.h`: an engine with `void setHostFlags (bool locked, bool bypassed)` is told of Lock Randomness and Bypass once per block, before `setParams`.
`SkUI.h`: `setPosterArtHeight (h, page)` for one page only, and `skipRoom (page, px)`.

`SkProcessor.h`: an engine with `void sidechain (const double* sc, int numSc)`
(`HasSidechain`) gets a second input bus "Sidechain" (stereo, active by
default; mono, stereo or disabled accepted), the main input counts bus 0 only
(`mainInputChannels()`), and the engine is handed the sidechain samples once per
sample before `process` / `processMulti` (`numSc = 0` when the bus is off). The
buses are built in `makeBuses()`; every new line is behind `if constexpr
(HasSidechain<Dsp>::value)`.

## Test results (`tests/t_master.cpp`, synthetic layers through a small mixer)

- Memory: a reopened session's first hit is within about 0.1 dB of the looped one; two bounces are bit identical and leave the saved text alone.
- Match, 24 mixes (faders, pans, delays, a late playhead, another track on the bus): within 0.54 LU of the layers' own sum (up to 3.34 LU off without).
  The gain moves 0.13 dB at most inside a hit.
- Very loud layers (their sum over 0 dBFS): the held-back part changes at most once in eight hits, and reopens the same.
- Glue at 35 % takes 1.5 to 2.1 dB, at 100 % 6 to 6.5 dB. 7.1: one gain; the LFE alone does not trigger it.
- Order and block size: the same within 1e-9. CPU: a Master of eight layers about 3 % of a core.

## Test results (`tests/t_cov.cpp`, seed 7: 169 checks pass; also seeds 3 and 19)

Five synthetic layers, a hit every 1.5 s for 12 s: impact (bright noise crack,
a 90 Hz punch in phase with the body, a 150-300 Hz mud band), body (90 Hz thump
+ mud), tail (decaying 0.5-4 kHz noise + mud, optional 40 Hz rumble), sub
(50 Hz burst), air (noise over 6 kHz). Five real engines in one process, the
real registry.

- Latency 1024 / 1024 / 2048 / 4096 at 44.1 / 48 / 96 / 192 kHz, constant;
  impulse exactly there.
- Transparent: alone with every preset (except the three with a Manual low cut;
  Role Shape set to 0, since the presets set it) and in 1, 2, 6, 8 channels:
  bit exact; the whole stack with every module off:
  bit exact; the Master with Match and Glue off passes the bus bit exact.
- Carve (Depth 100): the planted overlap (150-300 Hz of the sum in the first
  0.3 s of each hit) -1.55 dB with Max Cut 6, -2.42 dB with Max Cut 12; sum
  loudness -0.13 / -0.24 dB; every layer within +0.8 / -0.1 dB of its loudness;
  the Body (owner) is not carved there, the Tail gives way about 5 dB. The Body
  keeps its own mud (about half of it here), which bounds what the sum loses.
- Low end (Auto): tail under 55 Hz -24 -> -60 dB (corner 112 Hz), the Sub layer
  unchanged (0.00 dB), Body keeps its lows.
- Align: planted 7 ms found as 6.84 ms (44.1 / 96 kHz: 4.74 / 4.86 for 5 ms);
  the sum's 70-130 Hz +2.8 dB; the other layers are not moved.
- Polarity: inverted impact found (correlation -0.34), flipped; sum 70-130 Hz
  +3.6 dB; worst band -3.8 -> 0.0 dB; a clean stack is never flipped.
- Weight 0 / 100 %: sum loudness +0.87 / -0.40 dB; Sub and Body forward (or Air
  and Impact) by 4 dB or more.
- Transports: the same layer by registry and by sidechain: null -94 dB (impact)
  / -179 dB (tail), carve curves identical, same shift, polarity and corner;
  Sidechain Holds = All layers: the same within -50 dB.
- Deterministic: reverse order, random order every block, blocks of 1, 64, 512,
  2048, random 1..2048 with random splits per instance, instances created in
  another order: bit identical.
- Stress (4000 random blocks, 77 joins / 72 leaves, 23 jumps, invalid and offset
  playheads, two groups, random sidechain, every role and setting): no NaN,
  bounded, every slot released; engine copies take no slot, assignment keeps it.
- Verdict (impact 7 ms late and inverted, tail with sub, mud; every module off):
  impact Timing + Phase, tail Low end + Mud; the Master lists all four. After one
  press of each fix: every layer STACK CLEAN, the Master STACK CLEAN, and no fix
  has anything left to change (idempotent).
- Role Shape (alone): Sub at 100 % on the sub burst plus hiss over 200 Hz:
  over 200 Hz -32.2 dB, 30-80 Hz -0.39 dB (compressor loss 4.9 dB, made up
  4.9; lost 7.2 in all); at 60 %: -12.9 / -0.18 dB; Keep Loudness off: 30-80 Hz
  -5.1 dB, nothing made up. Air at 100 % on air + the tail's mids: under 2 kHz
  -24.5 dB, 7-20 kHz -0.45 dB. Impact at 100 / 70 %: transient peak (first
  10 ms of each hit) within 0.70 / 1.09 dB, the body after the hit -1.1 dB,
  under 40 Hz -7.8 dB. Tail on the tail layer: under 120 Hz -6.9 dB. Custom and
  Master: bit exact. Make-up +6 / -3.5 / +12 dB: exact (error 0). Role Shape
  and Make-up back to 0 while playing: bit exact again. Deterministic and stress
  runs include Role Shape and Make-up (and role changes while it plays).
- Capture: one hit, 1.55 s. Every preset on the stack, 7.1, 44.1 / 96 kHz:
  finite.
- CPU: about 2.5-3.0 % of one core per instance (stereo, 48 kHz, 5 layers,
  every module on, Role Shape 100 %; varies by run; checked < 4 %).

## Not sure / to check by ear

- All tuning is on synthetic layers; the role yields, the carve curve
  (s, presence), the alignment thresholds and the Weight tilts live in
  `CovenParams.h` and `decide()`.
- The carve decides 21 ms behind the sound (8 frames of lag minus the 4 frames
  of latency, so the order and block size never matter); it holds between hits,
  so a repeated or looped effect is carved from its first transient on, but a
  single first hit gets its cut a little late. A latency of 8 F (43 ms) would
  remove the lag; not chosen.
- Alignment is by transients (onsets); layers without a clear attack are not
  moved. It measured a planted 7.0 ms delay as 6.84 ms here.
- The sidechain should carry pre-FX sends: post-FX sends carry the other
  instances' own latency and processing.
- Weight's loudness hold uses band estimates; coherent low ends can move the real
  sum by about 1 dB at the extremes.
- Group is a number; a name for it would be editor state.
- Role Shape: the corners, thresholds (absolute dBFS, so a quiet layer is
  barely compressed) and ratios in `kShapes` are first guesses on synthetic
  layers. Impact makes up nothing of its compressor (so its peak stays); the
  readout then shows the body's loss, use Make-up if wanted.
