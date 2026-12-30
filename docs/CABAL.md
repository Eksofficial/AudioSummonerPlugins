# Cabal (called Conclave until 2026-12-24)

A layered synth: eight layers, thirteen engines ("spirits"), and ties that let one layer drive another from the inside, note by note.
The full brief is `docs/cabal/BRIEF.txt` (sections by number); drawing coordinates are in `docs/cabal/COORDS.txt`.
**This file wins over the brief where they differ.** 1.0.0 since 2026-12-24; what is planned for 1.1 is in `docs/cabal/HANDOFF.md`.

## Borrowed engines and presets (1.16.0)
- Transient = Anvil (`anv::Dsp`), Reverb and the front's room = Vault (`CabalVault.h`), output limiter = `WardenLimiter.h`, OTT = `CremaBands.h` (`CabalOtt.h`).
- Delay characters 4 to 19 are Hailstone patterns (`FxTime.h`). Idol option 4 is the Body (`SpiritIdolBody.h`). Dust option 5 is the Horde (`GnomicideVoice.h`). Whoosh runs `rvr::Dsp` (`Settings::bend` shapes the path).
- Card pictures: `art/impact_machines.py` builds the filmstrips from the machines' sprite sheets.
- Presets: 12 per instrument, `modules::count(engine)` per source (Legion 48, others 14), 14 per effect. Front presets name source presets and number effect presets, so do not reorder `kEffect`.
- Known weak: a normalised export and overlapping played notes on the front can go slightly over -1 dBTP; Anvil's transient costs much more CPU than the old one; the Horde costs about twice plain grains; Spring reverb is weaker than before.

## The front: six instruments (1.15.0)

A new instance opens here; **Open the Workshop** leads to everything below, and `< Instruments` leads back. While the front
is up, notes play its sound (C3 as drawn, other keys pitched) and the rest of Cabal rests. It is not host-automated, and it is stereo.

Impact, Whoosh, Creature, Machine, Magic and World share one layout: a picture, four cards (source, effect, one knob of its
own, Level, Effect amount), six big controls. A card's source is one of Cabal's source presets, a preset of Testudo,
Caltrop, Palisade, Springald or Deadfall, or the user's file; its effect is one of Cabal's ten, by one of the effect's presets.
Machine (start, run, stop) and World loop while a key is held; the others play once.

- `ImpactEngine.h` (no JUCE): the instruments, their presets, the sources, what each instrument does with its four parts,
  the room and the limiter. A sound is rendered whole; the rendered sources are kept, so a knob redraws quickly.
  Test: `tests/impact_test.cpp [0..5|sources|fx]` (add the five instruments', Ashes', Gurdy's and Forged's `Source` folders).
- `ImpactRig.h`: the settings (one set per instrument), the render thread, the playback voices and loops, the state (`<IMPACT>`
  in the project), files.
- `ImpactView.cpp`: the window; its drawing began as `mockups/cabal/panels.mjs`.
- **Epic** (1.27.0) is a long, dark tail and nothing else; the crack and the blast of noise it struck at the hit are gone (owner, 2026-12-29). **Surprise me** (`impact::surprise`) puts every knob and the
  picture's handle somewhere new and leaves the preset, the sources, the effects, the phrase, mute, solo and the distance. Tests: `impact_test epic`, `impact_test surprise [0..5]`.
- A change to Testudo, Caltrop, Palisade, Springald or Deadfall that alters their sound bumps Cabal too.

## Files and who owns them
| File | Holds |
|---|---|
| `CabalSpirit.h` | the engine contract, `LayerData`, `Recording`, `SpiritView` |
| `CabalParams.h`, `CabalTable.h` | one table of all controls (host 0..553, soft after), index helpers, sources |
| `CabalState.h`, `CabalStateText.h` | saved state; its versioned text form |
| `CabalView.h`, `CabalColours.h` | the snapshot the window draws from; colour tokens |
| `Spirit<Name>.h` | one engine each, class `cnc::Spirit<Name> : Spirit` |
| `SpiritLegion.h`, `LegionModels.h`, `legion/` | Legion: the engine, its menu, and the ported MIT code (authors in `legion/NOTICE.txt`) |
| `CabalEngines.h` | `makeSpirit` |
| `CabalTies.h`, `CabalVoice.h`, `CabalDsp.h` | ties and schedule; a voice; the kit's `Dsp` |
| `CabalFilters.h`, `CabalMod.h`, `CabalPlay.h`, `CabalFx.h` | filters, modulators and matrix, players, effects |
| `CabalProcessor.h/.cpp`, `CabalStore.h` | traits, sounds, undo, presets, state |
| `CabalLook.h`, `CabalEditor.h/.cpp`, `Page*.h/.cpp` | shared controls; the window; one pair per page |
| `CabalInput.h`, `PageInput.cpp` | Cabal FX only: the track as a ninth layer; its panel |
| `PageSurround.cpp` | the Surround panel |
| `CabalPresets.h` | factory presets as data |

The shared headers (first four rows) change only through the lead. Ask, do not edit.

## Rules for the engine code
Plain C++17, namespace `cnc`, no JUCE. No allocation, lock, file or `std::function` construction in the audio path. Header-only. Everything repeats from its seed.
Host blocks never change the result: all work happens in whole blocks of `kBlock` = 32 samples on the voice's own grid.
Never divide by an unguarded number, never let a filter or loop pass +24 dBFS inside, flush denormals by design (tiny state goes to 0).
Reused headers from other plugins (`ash::`, `gdy::`, `fgd::`) are included, never edited.
Levels: one note at velocity 100, all dials at default, peaks near -12 dBFS (range -15 to -9) for every engine.

## Module interfaces
```cpp
struct Filters {                      // one voice (in surround one per layer): two filters, stereo
    void prepare (double sr);  void reset();
    struct Set { int type = 0; bool on = false; float cutoffHz = 20000, reso = 0, driveDb = 0, own = 0, mix = 1, pan = 0, levelDb = 0; };   // reso, own, mix 0..1; pan -1..1
    void set (const Set& f1, const Set& f2, int routing, float balance, int oversample, bool matchLevel);     // every control tick
    void process (const float* in1L, const float* in1R, const float* in2L, const float* in2R, const float* cutMod1, const float* cutMod2, float* outL, float* outR, int n);
    static void response (const Set&, double sr, const float* hz, float* db, int n);                          // cutMod: octaves per sample, may be null
};
struct ModVoice {                     // one voice's modulators and matrix
    void prepare (double sr);  void start (const NoteInfo&, std::uint32_t seed);  void release();
    void tick (const ModShared&, const State&, const float* hostParams, int samples);   // a control tick: 16 samples up to 48 kHz, 32 above
    float value (int control) const;  // host or soft control after modulation, in its own unit
    float source (int s) const;       // -1..1 or 0..1
};
struct ModShared { double sr, bpm, ppq; bool playing; float wheel, press[16], slide[16]; float layerLevel[8]; /* and shared LFOs, random, steps */ };
struct Players {                      // chord player > arpeggiator > note routing; stutter's timing
    void prepare (double sr);  void reset();
    void setTransport (double bpm, double ppq, bool playing);
    void midiEvent (int type, int ch, int d1, int d2, int offset);
    struct Out { int type; int ch, note; float velocity; int offset; std::uint8_t layerMask; bool slide; float lengthSamples; };
    int block (const State&, const float* host, int n, Out* out, int cap);              // events of the next n samples, in order
};
struct Effects {                      // the ten effects in three lanes; 8 channels, linked detectors (enum Fx names them, so the class cannot be Fx)
    void prepare (double sr);  void seed (std::uint32_t);  void reset();      // seed before reset
    void note (int note, bool down);                                          // every note on and off (Tape stop's key)
    void process (float* const ch[8], int numCh, const float* const keyL[8], const float* const keyR[8], const State&, const float* host, double bpm, double ppq, int n);
    void fillView (View&) const;
};
struct TieBus { /* source blocks, detectors */ };   // CabalTies.h: schedule (sources first), a loop reads the source's previous block
struct Dsp { /* the kit's contract, plus: */ void restart();  void setState (const State&);  void setLayer (int l, std::shared_ptr<const LayerData>); };
```
`Dsp::restart()` returns to the state after `prepare` + `regenerate` without allocating. Lifetimes of `LayerData` and old state are retired on the message thread, never freed on the audio thread.

## Engine options (`sOpt` + 0..5; whole numbers)
| Engine | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|---|
| Relic | method: Gilded, Tapestry, Voice, Mirror | loop: off, forward, ping-pong, freeze | odd % | even % | curve over: level, pan, tune, decay | - |
| Codex | table 0.. | morph: cross-fade, spectral | second warp: off, Bend, Sync, Fold, FM | FM ratio 1-8 | random phase % | edge: soft, hard |
| Dust | start: position, random, note | clock: free, synced | window: Bell, Flat, Pluck, Swell | hold % | skew % | - |
| Iron | body: bar, plate, drum, bell | material 0.. | strike: mallet, stick, hammer, hand | choke: key up, never | side ratio 1:1 to 1:3 (0-20) | - |
| Strings | mode: plucked, bowed | string: gut, steel, nylon, wire | strings 1 or 2 | apart ct | stroke: down, up, turns | release: damp, ring |
| Breath | kind: reed, lips, flute | onset: tongued, slurred, breath | overblow 0-3 | tip | mass | - |
| Choir | range: bass, tenor, alto, high | from: I E A O U | to: I E A O U | onset: soft, hard, breath | end: soft, breath, cut | - |
| Flame | algorithm 0-10 | waves (8 shapes, 3 bits each, packed over 2 and 3) | - | phase reset | fixed-pitch bits | - |
| Idol | sync: off, 2 to 1 | ring | FM 2 to 1 % | start phase | - | - |
| Witness | mode: keys, slices, drums | play: forward, reverse, ping-pong | loop on | robin: off, turn, random | - | - |
| Legion | model 0-40 (`LegionModels.h`, order fixed) | gate: none, Ping, Held | gate Decay, -50 to 50 from the middle | gate Colour, the same | - | - |
| Geiger | count: classic, scintillator, alarm | - | - | - | - | - |
| Noise | family: colours, tape, vinyl, space | - | - | - | - | - |

Legion: the models always run at 48 kHz in blocks of 12 samples, as they were made, and a windowed sinc brings them to the host's rate (nothing is resampled at 48 kHz). One arena a voice
(51 KB) holds the chosen model; a new one is built in it inside a 3 ms fade. The names of the first three dials come from the model (`legionDial`), and so does what it takes from ties
(`SpiritLegion::acceptsOf`, read by the voice every block): Strike always, FM in 32 models, Excite in Plucked string, Struck body and Water rods, the shared fallbacks elsewhere. FM and Excite arrive about half a
millisecond late. Blend goes to the model's second output; the four models without one get a folded copy. Strike 50 is neutral, Decay 20 s = none. Brass: Lip up to 50 opens on the note, above that it climbs the
overtones. Spring web's partials beat evenly above and below the note, because its wave turns round. The gains in the menu table were measured (`spirit_legion_test gain`).

The low-pass gate (options 2 to 4 of the table) is ported from the same source (`legion/lpg.h`), with its own numbers and 12-sample blocks, so it behaves the same at every rate. It works on both outputs before Blend and on every model, those with an envelope of their own included (the original bypasses it there). `spirit_legion_test gate` and `blend`.

Model 40, Water rods, is our own (`SpiritWaterRods.h`): 14 rods of 1, 6.27 and 17.55 times their note (six with a twin), a friction bow that can jump partial or rod, a mallet, and water that bends every mode. It is listed under a second Physical heading at the menu's end (`modelGroup()` gives a model's family). Pitch at Water 0 is within 7 cents from C2 to C6; five keys take about 5 % of a core (`spirit_legion_test water`). How it sounds is for the ear.

Models 41 to 47 are the physical models of our own instruments (`SpiritOrganic.h`, the code of `ForgedModels.h` and `GurdyEngine.h`): Forged blow, Forged swing, War horns and Forged iron (Forged's strike, swing, brass and rise), and Hurdy-gurdy, Shawm and Old lute (Gurdy). The first dial of the Forged four picks the material, weapon, section or kind in equal steps. Each Legion spirit keeps their delay memory (about 380 KB), made in `prepare()`. `spirit_legion_test level`, `safe`, `pitch`, `ties`, `blend` and the other parts pass for them.

New in 1.18.0 (0 is the sound as before): Dust 7 grain filter (off, low, band, high), 8 cutoff -50..50 (1 kHz at 0), 9 scatter %. Iron 6 excite: struck, bowed, scraped. Strings 7 body: wood, skin, gourd. Breath 6 vibrato speed -50..50 (5.3 Hz at 0). Choir 7 consonant: none, Pah, Tah, Kah, mixed. Idol 6 wavefold %. Witness 5 stretch: grains, smooth (`SpiritStretch.h`). Legion 5 and 6: the model's own controls on 40 to 47, -50..50. Geiger 2 tempo: off, 1/4 to 1/16 triplet. Noise family 4 is Sand.

Further option slots (there are ten; 7 to 10 are written by number): Codex 7 = amount of the second warp in % (100 = full; 0 with a second warp chosen counts as 50). Flame 7 to 10 = Fine of operators 1 to 4, -100 to +100 ct.
Codex table 99 = drawn by hand, 100 = cut from the sound. Flame operator envelope time = 10 x^3 s; a fixed pitch is Ratio x 100 Hz. Witness slices start at key 36, 16 equal ones when none are set. A tie FM value of 1.0 is 8 radians.
Strings bowed, lips and flute have their own first six dials: `dialInfo (engine, d, mode)` with mode = option 1.
A zero is always the plain, useful default. (Relic odd and even: 0 means 100 %, stored as what is taken away.)

## Effect options (`fxS (f, vA..vC)`) and what the window draws
| Effect | vA | vB | vC | fxA | fxB | fxPos |
|---|---|---|---|---|---|---|
| Drive | Tape, Tube, Transformer, Soft clip, Hard clip, Diode, Fold, Rectify, Fuzz, Crush | 0 = 4x, 1 = 8x, 2 = 1x | match level: 0 on, 1 off | last 256 samples in | the same out | input peak |
| Chorus | ensemble, flanger, comb | - | - | [0-7] left, [8-15] right voice delay / 66 ms | [0-7] level, [8-15] detune / 50 ct | LFO phase |
| Transient | full, lows, mids, highs | left and right, mid | soft clip | gain history, 0.5 = 0 dB, +-18 dB | level history, -60..0 dB | gain now |
| EQ | analyser: before, after, both | hear band alone: 0 off, 1-8 | - | spectrum before | spectrum after | soloed band |
| Compressor | key: 0 itself, 1-8 a layer | - | - | reduction history, 1 = 24 dB | detector history, -60..0 dB | reduction / 24 dB |
| Tape stop | button: 1 while pressed | by itself: off, 1, 2, 4 bars | key: 0 none, n = note 23 + n | speed history | level history | speed |
| Delay | clean, tape, dark, crushed | 0 synced, 1 free (`Effects::delayMs`) | ping-pong | line i at [4i]: seconds, echo peak, pan, level | wet history | ducking gain |
| Grain | freeze | - | - | grain i at [4i]: age / 4 s, pan, envelope, ratio | recording's level | grains / 64 |
| Afterimage | hold | - | - | held tones | incoming spectrum | tones / 96 |
| Reverb | hall, room, plate, cave, spring | - | - | tail history, -72..0 dB | tail spectrum | wet peak |

A history is 256 points over 4 s, newest last; a spectrum 256 log steps, 20 Hz to 20 kHz, -90..0 dB as 0..1. Curves come from the engine's own `driveCurve`, `compOut`, `eqResponse`, `eqSlope`, `reverbDecay`.

### The effects' later dials (1.21.0)

Host parameters kept after every older id (`pFxMore`, `fxM (f, d)`, counts in `kFxMore`), so older ids and order are unchanged. All are 0 or off by default, and then each effect's output is what it was.

| Effect | d | What |
|---|---|---|
| Drive | 0-2, 3-4 | extra drive for lows, mids, highs (dB); the two splits. Any of the three not 0 switches the three-band path (a hard change: it fades out and in) |
| Chorus | 0 | sync: Free, 4 bars to 1/8 for one sweep |
| Transient | 0-3, 4-7 | attack and sustain of each band, added to the dials |
| EQ | 0-7, 8-15 | each band's range (dB) and threshold ("At" in the window); the range comes in over the 12 dB above the threshold |
| Compressor | 0 | auto makeup: half of what a full-scale sound loses |
| Tape stop | 0 | spin back: the stop swings into reverse |
| Delay | 0-3, 4-7 | each line's reverse; tone (below 0 low pass, above 0 high pass). Stones use line 1's tone and have no reverse |
| Grain | 0, 1, 2 | pitch in semitones; feedback, one grain length late (0.1 s at least); sync 1/4 to 1/32 |
| Afterimage | 0 | noise: what the tones do not explain, held in 16 bands |
| Reverb | 0, 1, 2 | Vault's freeze, shimmer, duck |

An effect preset that does not name one of these sets it to its default. Randomise leaves them alone. In the window the single switches stand in the pop-up's left column and the sets on its "More" sheet.

## Rules between the window, the players and the filters
- Dropping an LFO, random or key source on a dial sets `both`; a row on an engine's dial or option sets `engine`. Picking a filter type sets its fourth dial to that type's start value (`flt::ownInfo`; 50 % where it is a Size).
- Choosing Parallel or Left, right turns on "To filter 2" for every layer that goes to filter 1; Series turns it off again for those that go to both. One undo step.
- A hand-set arpeggiator step plays as drawn when the lowest held key is C3 and moves with that key. Strum is the time of the whole strum. A key outside the scale plays the chord of the scale note below. Split divides C1 to C6 equally unless a layer has its own key limits. Lane locks only protect against randomising.
- Envelope cursor x is stage + progress (0..6) with dials, or the drawn curve's own x. A drawn envelope's last point is the end of the release; a held note waits at the one before.

## Geiger, Plant and Wide morph (1.9.0)

- **Geiger** (`SpiritGeiger.h`, engine 12): a Poisson process from the layer's seed. Rate 0.5-2000 a second times up to 100 for Closeness, capped at 4000; Bursts adds short clusters. Takes Strike, Excite (into the tube) and FM (the rate).
- **Plant** (`CabalPlant.h`): four signals, a function of time and seed, so a render repeats. Global Rate, Sense, Smooth and Seed (not modulation targets). Touch adds a bump that dies away. No Scion or other hardware is read; hardware that sends MIDI works through MIDI learn.
- **Wide morph** (`CabalFilters.h`, `stWide`): two cascaded state-variable stages a side; `f1_spread`, `f2_spread` put left up to an octave above the cutoff and right as far below. At 0 both sides are the same.

## Noise and the sub (1.10.0)

- **Noise** (`SpiritNoise.h`, engine 13): Colour runs brown, pink, white, violet. Grain is a held dirt (Colours), dropouts (Tape), crackle (Vinyl) or sparkles (Space). Takes Strike, Excite (into its band) and FM (the band's pitch).
- **Sub** (`CabalVoice.h`, `subOsc`; layer controls `sub`, `suboct`, `subshape`, `subdrive`): one per layer, not per unison voice, added before the ties, the amp and the filters, so it follows the layer's envelope. Level 0 costs nothing and changes nothing.

## Working on MAIN (1.10.0)

- **Pop-ups** (Ties, Crypt, Forces, Rites) and the Effects, Macros, Takes and Export drawers drag by their title and keep their place while the plugin is open.
- **Play amount**: under the layer's dials; each dial becomes the depth of one matrix row (velocity, pressure, slide or mod wheel to that dial). Double-click takes the row off.
- **Ghost mark**: a small square on a toy shows the two dials' set values (dot) and where modulation holds them now (ring). It appears once something is routed to them.
- **Finder**: a menu with ten or more entries opens a type-to-find box (`openFinder`). **Dice** (`CabalProcessor::dice`) rolls the chosen lock groups with `vary::roll`. LFO **Shapes...** writes a drawn curve.
- **Cables** (Forces): one line per matrix row, thickness = amount, dashed = negative; click to select, wheel to change, double-click to remove.
- **Slices**: right-click a slice for Level, Pitch, Fade in, Fade out, Reverse (`SliceFx`, key `slfx<layer>`, written only when set; a slice keeps its setting while its start stays put).
- **Capture and Undo** on the bottom line: "Drag last take" drags the last stretch of playing as a MIDI file; click it for Capture.

## Frequency shifter (25th filter type, agreed 2026-12-23)
`spShift`, last in the list, family Special. Moves every partial by the same number of Hz (single sideband, a Hilbert pair). Cutoff is called Shift: the dial's 0 to 100 %
gives 0 to 5,000 Hz, `5000 * x^3`, so slow beating under 1 Hz can be reached. Fourth dial Direction: 0 % down, 50 % both (ring modulation), 100 % up; it starts at 100 %.
Resonance is feedback round the shifter (each pass shifts again, a spiral), limited so that it cannot run away. Drive, Mix, Pan and Level as in every type; key follow
scales the shift with the key. Match level applies. It must take audio-rate movement and not alias audibly at the top.

## Sound design (agreed with the owner 2026-12-23; replaces the brief where they differ)
Cabal is a sound design tool first. In 1.0:
- **Gesture** (`State::gesture`, sources `mGest1..4`, family `famGesture`): a sound started by the Play button, a key or the host's transport and shaped over a
  time in seconds: drawn Pitch, Level and four free lanes, which the matrix sends anywhere. `Dsp::play (bool)` starts and stops it from the window. Once releases
  the note at the end; exact fades the last 5 ms, effects tails included, so the file is as long as it says. Hand movement can be recorded into a lane.
- **Variation sets**: a batch of 1 to 64 related sounds from one seed. How far (0 to 100 %), locks as in Randomise, plus small changes of time, pitch and gesture;
  silence trimmed, loudness matched, short fades, named `<name>_01.wav`, 24 bit, previewed one by one, re-rolled one by one, dragged out together. A seed repeats exactly.
- As built: Similar, Cross, Randomise and Save are tabs in GRIMOIRE's right panel, Variations in its middle one (MAIN's Takes are the same sets); Capture and Render open from the header menu. Renders are not
  normalised unless asked; dragged files stay in Documents/Cabal/Renders. Files: `CabalVary.h`, `CabalRender.*`; tests `vary_test`, `render_test`.
- **Room and Width** (globals `g_room`, `g_width`, 0 to 100 %, defaults 20, 30; both 0 is bit-identical; `CabalWeight.h`, `tests/weight_test.cpp`): after the effects, before the big stage, stereo only. Room: six early reflections a side, 7 to 45 ms, 160 Hz to 4.5 kHz; Width: sides up to +1.2x and the mid delayed 11 ms against itself above 300 Hz (cancels in mono). Off during a Flight.
- **OTT** (global `g_weight`, the header knob, 0 to 100 %, default 25; it replaced the Weight stage, so saved values load as OTT amounts; `CabalOtt.h`, `tests/ott_test.cpp`): three-band upward and downward compression on the whole sound (direct layers too), after the big stage and before Main, the clipper and the limiter, so Main does not change how hard it works and the gesture's end is not lifted back. The split (110 Hz, 2.5 kHz), detectors, gain computer and level match are Crema's (`plugins/cantrips/Crema/Source/CremaBands.h`). The knob is Crema's Pull; fixed: Up and Down 60 %, attack 5 ms and release 130 ms (lows 1.5x, highs 0.6x), Up lines -38, -40, -44 dBFS, Down lines -10, -14, -20, floor -60, level match over 200 ms. Linked across all channels. 0 is bit-identical; off during a Flight. Over every 3rd factory preset (offline renders) the median loudness change is -0.1 LU at 25 and -0.3 LU at 100; very spiky sounds lose up to 5 LU at 100. Above 25 % the squeeze itself hardens up to Crema's maximum ratios at 100 % (lines 4 to 6 dB apart, faster timing, 4.5 dB make-up, spikes rounded off at +4 dBFS); on a synthetic hit and tail, 100 % shrinks the gap from 29 to 4 dB.
- **The big stage** (1.3.0, `CabalEpic.h`, `tests/epic_test.cpp`): after Room and Width, before OTT; the clipper sits just before the limiter. Globals: `g_sub` (a boom per note: a sine
  falling `g_subdrop` semitones to `g_subtune`, gone after `g_subdecay`; keys move it half as far), `g_punch` (the attack below 180 Hz), `g_tail` and `g_tailtime` (a dark reverb
  that ducks under the hit), `g_clip` (up to 9 dB into a soft clipper), and the two dials `g_epic` (scales Tail and Clip) and `g_bass` (scales Sub and Punch), 0 to 200 %; above 100 %
  they also add some where a sound has none. All amounts at 0 is bit-identical. Matrix rows and macros can move them. A flight turns Punch and Tail off.
- **Starts at delay** (1.3.0, `layerS (l, sFromDelay)`, on by default): a layer's engine and envelopes begin at its Amp delay, so a late hit keeps its attack. A tie into a
  layer that has not begun yet does nothing. The key let go first: the layer never starts.
- The limiter is the kit's bass-safe one since 1.3.0 (8 ms look-ahead, 220 ms release). Old saved projects need not sound the same (owner, 2026-12-25).
- **Analog** (global control `g_analog`, 0 to 100 %, default 0 and then bit-identical; `CabalAnalog.h`, `tests/analog_test.cpp`): per voice card, by seed, fixed tolerances and slow wander in pitch (up to 18 cents at 100 %, 5.5 at 30 %), cutoff (20 %, 5.5 %), resonance, envelope times (22 %, 7 %) and level (1.2 dB, 0.4 dB), a little extra on unison copies, and a soft lopsided saturation on each layer before the mix. The Idol, filters and Drive were already saturating with level; what was missing was any difference between voices.
- **A waterphone source** (asked for by the owner, 2026-12-24, for horror): the 41st model of the eleventh engine, group Physical, our own code, no recordings. Working name Water Rods, in case
  "Waterphone" is a protected name.
  - Bronze rods of uneven length on a steel bowl: some 12 to 16 rods, each with a few inharmonic partials, coupled through the bowl, so that one rod wakes its neighbours.
  - Bowed by a real stick and slip model (squeals, jumps between partials, a rod that will not start), or struck with a soft or hard mallet, or both. A held key keeps bowing; velocity is bow pressure.
  - Water in the bowl: a slowly sloshing level that bends and blurs all partials together, the sound everybody knows. Wheel and pressure tilt the bowl.
  - Dials: Water (how much, how restless), Bow (mallet to light bow to scream), Rods (even to ragged tuning); then the common Decay, Strike, Grit, Spread. Takes Strike and Excite, so another layer can bow it.
  - As built, the owner's choice of three versions (2026-12-24): the first version's quiet bow, with a bowl that has ten tones of its own (171 Hz to 4.3 kHz, the same for every key). No added scrape or chatter: that was too noisy. The favourite sound is the rods driven by another layer through Excite, with Bow at 0.
  - Chords and clusters must work: horror wants five keys at once. Then at least six presets with it (creatures, ambiences, risers).
- **The new look** (the owner's concept of 2026-12-24, `docs/cabal/pictures/owner-concept.webp`; agreed by them). It replaces older rules of "The look" where they differ. Both themes: the concept is
  the direction for light, a near-black version of it for dark.
  1. One accent marks what is selected: page, layer, dial in use. Nothing else uses it, and it is not a layer colour.
  2. Every display has one title line inside it: its name left, its live value right. It replaces the scattered small labels.
  3. Numbers in a monospaced font (IBM Plex Mono, OFL).
  4. Tabs sit as segments in a tray, not as folder tabs.
  5. Wider gaps, fewer borders, room around dials.
  6. Solid dials with one bold pointer, and a thin ring for the modulation range and its live position.
  7. Envelope, LFO and steps show a one-line summary and open to their full dials when clicked.
  8. Macros are a slim strip.
  After seeing the living displays the owner added: less glow; envelopes, LFOs, steps and the other small displays get the same treatment; panels and dials with a neumorphic or skeuomorphic feel.
  So: one light from the top left, raised plates, displays as inset glass, recessed trays and fields, dials with a real cap, shadow and engraved pointer in a shallow well, a lit groove for modulation.
  Ivory enamel in light, near-black anodised in dark. No photo textures or fake screws, every control keeps a visible edge, text contrast 4.5 to 1. All of it drawn once and cached.
  Kept from before: a colour of its own for every layer, mute, solo and meters on the layer cards, a large ties circle that can be dragged on, and the old-style lettering for the Cabal name and the
  page titles only. SPIRITS first, shown to the owner, then the other pages.
- **Flight: the motion page** (the owner's own idea, 2026-12-24, from two screenshots of a whoosh tool; our look, not a copy). It becomes the first tab of RITES, before Gesture.
  - *Draw how it passes you*: a large view of the room from above, you in the middle, FRONT, BEHIND, LEFT, RIGHT on its edges. One stroke of the mouse is the flight; its shape and the speed of
    the hand are both kept. Draw again to replace it. Points can be moved, added and deleted afterwards. A field of fine dots fills the room and is combed and lit by the sound as it passes
    (`CabalLight`), so the wake shows direction, speed and level.
  - *Real movement*: from the path come angle, distance, level by distance, air absorption, Doppler from the true radial speed, and width when close. Stereo, 5.1 and 7.1. It drives the whole sound or
    chosen layers, and each layer can have its own path or an offset from the main one. Angle, distance, speed and closeness are also modulation sources.
  - *The hit*: the moment it is nearest, marked under the rendered waveform with its time in seconds. It can be dragged, it can strike layers (a blade's ring at the pass), and it is the point to line up
    with a picture. Render keeps it as a marker in the file.
  - *Shape*: Speed, Distance, Size, Wildness, Tone, for the whole flight or one layer, plus Reverse, Loop, Stop and length.
  - *Material*: Air, Deep, Cloth, Stick, Blade, Fly-by, Fire, Shimmer, Tech: one click sets up a layer with an engine and sound made for it. Or drop in your own sound.
  - *Out*: drag the finished whoosh from the waveform to the timeline; New take gives a relative with the same path.
  - *Material and Out as built*: `Source/CabalMaterials.h` holds the nine, each a layer line in the preset text; `tests/materials_test.cpp` keeps them within 2 LU on a fly-by (about -29 LUFS with Main at 0). They go past
    the shared filters ("To effects") and touch no other layer, path, tie or effect. Out is `Shop::renderPass` (a render of its own, `Shop::pass`); `passIsNew` compares the sound's text, the format and the tempo.
  - The older curve lanes stay in the Gesture tab for detail; a flight writes them, and they can be edited after.
- **Small sampler** (Witness): import by drop or file picker, or record the track input in Cabal FX. Start, end, loop, fades, root key, reverse; slice by hits, equal parts or
  by hand; keys play the slices, or one slice goes to one layer. Relic and Dust import the same way. Kept small on purpose: no library browser, no stem splitting.
- SPIRITS as built: the middle row is 348 high and the bottom row 100, which replaces the sizes below.
- **An eleventh engine**: built as Legion, 48 models (Tonal 10, Noise 5, Physical 8 with our own Water rods, Drums 6, Voice 5, Digital 7, plus Forged 4 and Gurdy 3 of our own), 40 of them ported from github.com/lylepmills/eurorack (`plaits/dsp`, read at eccf089) and stmlib, MIT.
  Every copyright notice stays with the code; the manual must list the authors in `Source/legion/NOTICE.txt`. The names Mutable Instruments, Plaits and Braids appear nowhere but in notices. Left out: every encoded
  recording and every patch bank (the 32 six-operator sounds are ours). It makes its own sound, so factory presets may use it.
- **Presets**: 263 since 1.12.0 (factory and new sounds switch the subsonic filter and mono bass on; `Global` controls `g_hp`, `g_monolow`). The first set was 160, not 240. Impacts 18, whooshes 16, creatures 14, machines 14, weapons 12, magic 14, ambiences 16, interface 12, risers and falls 12, textures 12;
  musical 20 (drones 8, pads 4, basses 4, keys and plucks 4). At least 110 use ties. Loudness: -18 LUFS +-1.5, measured short-term, or over the whole sound when it is under 3 s.
  **No sounds ship with the plugin** (owner, 2026-12-23): no WAV or other audio in the installer, the binary or the presets. Factory presets use only the seven engines
  that make their own sound (Codex, Flame, Idol, Iron, Strings, Breath, Choir). Relic, Dust and Witness are for the user's own files: empty they play the
  plain test tone the engine calculates (already in the code, no audio file) and show "Drop a sound here". Presets the user saves do keep their sounds.
- **RITES**: the page opens on Gesture; chords and arpeggiator share one simpler second tab (the engine keeps what is built). Times show in seconds unless Tempo is Host.
- Not in 1.0: free patcher, loop recorder, stem splitting, more themes, AU and standalone.

## The One Screen window (1.3.0, chosen by the owner 2026-12-25)
- MAIN is the first page (`PageMain.cpp`): the timeline of the eight layers with START, SWING, HIT and SETTLE flags and tiles, then Epic, Bass, the chosen layer, effects and macros, then takes and delivery. Design: `docs/cabal/onescreen/`. Window 1280 x 820, `Taller` gives more room, 75 to 200 %.
- Light and Dark are both first-class. Displays stay dark in both.
- The eleven engine toys and ten effect toys are drawn live in the ink style (`CabalToys.h`, `tests/toys_test.cpp`).
- Module presets: fourteen per engine and per effect (Legion: one per model) (`CabalModules.h`; data made by `docs/cabal/modules/gen.py` from the JSON beside it, `tests/modules_test.cpp`); the player's own go to `Documents/Cabal/Module Presets/`.
- Compose (`CabalCompose.h`, `tests/compose_test.cpp`): action, material and size give a whole sound, the same for the same seed.
- Choir style (`sOpt + 5`): 0 Sung, 1 Chant (every other closing of the folds is weak, so a voice an octave under comes in), 2 Wail (scooped from below, with turns). Preset words `Chant`, `Wail`.
- Screenshot and click harness for this window: `docs/cabal/window-build/` (`run.sh <workdir>`).

## The look: what changed from the brief
- Colours only through `Theme` tokens. Lilac = selected or on (page, tab, segment, button, lamp), on every page. Cream = an ordinary value: effects, both filters, macros, main meter. Modulator panels use their family colour. **A layer's colour belongs to its slot number, not its engine.** The engine picker and browser show engines by name and picture, uncoloured. Gold never marks a value.
- SPIRITS row, y 116, height 320: chosen spirit x 8 w 600, ties x 612 w 360, filters x 976 w 296 (gaps 4). Spread the spirit's six dials evenly over 600.
- The SPIRITS ties panel is the circle alone (display 344 x 277, ring about 190 across), with kind and amount on each line; drag from one spirit to another to tie. The two rows and the "+ Tie" button are gone; the All tab has the list.
- Envelope, LFO and step curves rest at 55 % strength and brighten to full under the pointer or while dragged. The moving dot is always at full strength. Dials and values never dim.
- Gold: an engraved double ring with fine ticks behind the ties, small corner marks on panels, a double hairline under the header. It never moves.
- Light theme: parchment page and panels; displays stay dark (`kLight.inset`) and use the dark theme's text and colours inside.
- Nothing else in sections 9 to 11 changes: 1280 x 820, tabs, sizes, states, keyboard use, motion that only shows real values, no figures or cartoons.

## Surround
Stereo, 5.1 (sides at 110) and 7.1 (30, 90, 145), set by the host. Each layer has Angle, Distance and Width (`sAzimuth`, `sDistance`, `sWidth`), which matrix rows
and gesture lanes can move; Angle wraps at 180. The panner is Cabal's own (constant power, `point()` in `CabalDsp.h`), because the kit's puts the rears at 150.
- With Follow mix pad, a layer's angle and distance come from the pad, and Angle is added to it. Far is duller takes highs off beyond 2 m.
- The LFE holds only what a layer sends with To LFE, scaled by the kit's LFE Send (30 % = as set, 0 = off). The kit's own low send is not used.

## Cabal FX (retired 2026-12-26)
Not built any more: `retired/CabalFX/plugin.cmake` built the same source with `CABAL_FX=1` (`kFxBuild`, `kNodes` = 9, `kInput` = 8), and that code is still in the source. What it did:
- FX-only controls stand after all shared ones and are saved by id, so the instrument skips them and any tie that ends at the Input. Each plugin opens the other's
  projects, and both use the preset folder `Cabal`.
- The Input joins after the gesture's gate, stutter and the effects: only Main and the limiter follow it. Ties to it are on time; ties from it are one block (32 samples) late.
- "Picked up" before the amp is the raw track; the other two choices are after its level and pan.
- The trigger listens for 1.5 ms before it plays a set note, and for 16 to 45 ms when it follows the pitch.
- With Flight on and `Flight::input`, the Input travels the main path too (folded to two channels, after the gate like the still Input). Off, it is bit-identical and the latency is the same.
- The last 30 s are always kept. A take is written to Documents/Cabal/Takes as a WAV and loaded like any other sound.

## The swell before the hit and the clean bands (1.4.0)
- **Swell** (MAIN, `CabalSwell.h`, played by `CabalSwellPlay.h`): the hit is rendered, reverbed, turned round and kept as a recording of its own (`State::swellSound`, saved with the project and preset); it takes no layer. Layer delays, the delays of envelopes and LFOs the matrix uses, the gesture, the sub boom and the letting go of a key (`g_swellwait`) all come later by its length, so a tap still plays the whole sound. `g_swell` is its level, set on making to about 6 LU under the hit. Making it again replaces it; Remove and Undo take it out.
- Refused, with the reason, when the arpeggiator, hand-set steps or a flight are on, or the gesture loops.
- Known limits: the swell is a recording, so it keeps its pitch on every key and does not follow later edits (make it again); it plays into the front pair in surround; a Roll leaves the layers' delays alone while there is a swell.
- **Clean below / above** (every effect but EQ, `fx::BandSplit`): a fourth-order split; what is below or above goes round the effect. Off by default (20 Hz, 20 kHz), and then the sound is bit for bit as before. With "below 200 Hz" a 50 Hz sine reaches the effect 48 dB down (synthetic test).

## MAIN since 1.5.0
- The middle panel is the chosen layer or, after a click on an effect, that effect (`Host::focusFx`; `Host::look` goes back to the layer). It is rebuilt by itself (`Main::buildFocus`), so a drag on the screen above survives a change of layer.
- The effect panel shows the dials in the table in `PageMain.cpp` (`six`); CRYPT has the rest.
- `Host::audition()` marks a change the player made; `Window::playChange` plays it once imports are done. The switch and the favourites are files in the application data folder (`CabalPrefs.h`), shared by every instance.
- The browser is `openBrowser` in `PageGrimoire.cpp`.

## MAIN since 1.19.0 (the One Screen layout again)
Top to bottom: the toolbar (with buttons for Ties, Crypt, Forces and Rites); one timeline with all eight layers on a shared baseline and their tiles under it; Epic, Bass, the middle panel, Effects and Macros side by side; Takes and Deliver. The middle panel is the chosen layer (Dials, Toy or Inside) or, after a click on an effect, that effect ("< Layer" goes back). The only drawer left is Modulators. This replaces the lanes and the row of cards described below; `docs/cabal/window-build/cue.h` still has old click points for its menu, export and focus walks (the `layout` walk is current).

**An opened layer (1.27.0, owner: "everything should already be there").** `Main::layerPop` (`desk.drawer` 9) is one page as wide as the window: engine pictures, choices and all twelve dials; envelope, voices, sub, keys; both
filters and their routing; level, sends; the modulators to drag. It has no tabs and no second page (the old drawer 10, "every setting", is gone). The engine's own parts are `layerSound`, `layerEnvelope`, `layerFilter`,
`layerRouting` in `PageSpirits.cpp`; a new option or dial of an engine goes in `options()` / the dial table there and shows up by itself. The `opened` walk of `cue.h` checks that nothing of the old tabs is missing. The tabbed panels are only used by Cabal Bench.

## The window since 1.6.0 (the owner's mockups; this replaces the layout notes above where they differ)
- The header: preset field, the seven page tabs in one tray, Play, OTT, Main, loudness and CPU, gear. The gear menu is short (the pop-ups, Save, Capture, Render, Surround, Variations, Settings, Help); A/B, Loop, Hear changes, Taller, theme, animations, links and window size are in the Settings sheet (`Window::settings`), and MAIN's timeline toolbar has the common ones as buttons. The other pages are drawn a little smaller under the header (`Window::place`).
- MAIN (`PageMain.cpp`): `Screen` (one lane per layer), `LayerTile` (a lane's head), `Waves` (the sound's spectrum over time), the chosen layer's panel (`buildFocus`), Epic and Bass, four `BigCard`s. A card opens a `Drawer` (`buildPop`; `desk.drawer` 1 effects, 2 macros, 3 takes, 4 export, 5 modulators). `desk.view` picks Toy (1) or Inside (2); an empty layer shows `Waves`. Escape and each drawer's x close it.
- The look is Cabal's own, not the family's carved plates: flat cards with corner marks, dials and sliders that glow in their colour (`CabalLook.cpp`, `kDark` in `CabalColours.h`). The kit and other plugins are unchanged.
- The harness click points are in `docs/cabal/window-build/cue.h`.

**Three tabs.** Main, Spirits and Grimoire are tabs (`kPageOrder`). Ties, Crypt, Forces and Rites are still pages with their old indices, shown as pop-ups over the tab underneath (`isPop`, `Window::base`, `PopShade`): from the cards at the foot of MAIN, the gear menu, or `Host::goTo`. Escape, the cross and a click outside close them.

**Lanes on MAIN.** `desk.lane` 1..6 shows `MoveStrip` (PageMain.cpp) in place of the sound panel, so the timeline stays whole: the Gesture's pitch, level and four lanes on the timeline's own time. The first line drawn on a gesture that is off switches it on with Exact length off, so tails are not cut.

## Compressor in three bands (1.6.0)

`fxS (xComp, vB)` 1 turns it on; the dials are `comp_x1`, `comp_x2` and `comp_lo|mid|hi_thr|drive|gain` (`CabalTable.h`, DSP in `FxDynamics.h`). Linkwitz-Riley splits, drive at twice the rate, and the Mix is made inside so dry and wet have the same phase. Each threshold is an offset from the main one. Variations leave the band dials alone.

## Behaviour to know
- A written WAV of a flown sound has a cue point labelled "Hit" at the flight's nearest moment. Gesture renders last as long as the flight (or the gesture, if longer). "Flight" is a lockable part.
- Matrix rows can move Random rate, spread, smooth and Steps rate, swing, smooth, depth, one tick late; `routable (c)` says which controls a row may target.
- Drive's match level also measures the sound and takes off what is more than 2 dB away from the sine-based gain.

## Tests
`plugins/instruments/Cabal/tests/`, one program per module, each under about a minute. Compile:
`g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Cabal/Source -I plugins/instruments/Ashes/Source -I plugins/instruments/Gurdy/Source -I plugins/instruments/Forged/Source <test>.cpp`

| Test (section 13) | File | Last result |
|---|---|---|
