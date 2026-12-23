# Conclave

A layered synth: eight layers, ten engines ("spirits"), and ties that let one layer drive another from the inside, note by note.
The full brief is `docs/conclave/BRIEF.txt` (sections by number); drawing coordinates are in `docs/conclave/COORDS.txt`.
**This file wins over the brief where they differ.** In progress: `VERSION` stays under 1.0.0 until section 1's whole list is in and section 13's tests pass.

## Files and who owns them
| File | Holds |
|---|---|
| `ConclaveSpirit.h` | the engine contract, `LayerData`, `Recording`, `SpiritView` |
| `ConclaveParams.h`, `ConclaveTable.h` | one table of all controls (host 0..553, soft after), index helpers, sources |
| `ConclaveState.h`, `ConclaveStateText.h` | saved state; its versioned text form |
| `ConclaveView.h`, `ConclaveColours.h` | the snapshot the window draws from; colour tokens |
| `Spirit<Name>.h` | one engine each, class `cnc::Spirit<Name> : Spirit` |
| `ConclaveEngines.h` | `makeSpirit` |
| `ConclaveTies.h`, `ConclaveVoice.h`, `ConclaveDsp.h` | ties and schedule; a voice; the kit's `Dsp` |
| `ConclaveFilters.h`, `ConclaveMod.h`, `ConclavePlay.h`, `ConclaveFx.h` | filters, modulators and matrix, players, effects |
| `ConclaveProcessor.h/.cpp`, `ConclaveStore.h` | traits, sounds, undo, presets, state |
| `ConclaveLook.h`, `ConclaveEditor.h/.cpp`, `Page*.h/.cpp` | shared controls; the window; one pair per page |
| `ConclavePresets.h` | factory presets as data |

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
struct Fx {                           // the ten effects in three lanes; 8 channels, linked detectors
    void prepare (double sr);  void reset();
    void process (float* const ch[8], int numCh, const float* const keyL[8], const float* const keyR[8], const State&, const float* host, double bpm, double ppq, int n);
    void fillView (View&) const;
};
struct TieBus { /* source blocks, detectors */ };   // ConclaveTies.h: schedule (sources first), a loop reads the source's previous block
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

A zero is always the plain, useful default. (Relic odd and even: 0 means 100 %, stored as what is taken away.)

## The look: what changed from the brief
- Colours only through `Theme` tokens. Lilac = selected or on (page, tab, segment, button, lamp), on every page. Cream = an ordinary value: effects, both filters, macros, main meter. Modulator panels use their family colour. **A layer's colour belongs to its slot number, not its engine.** The engine picker and browser show engines by name and picture, uncoloured. Gold never marks a value.
- SPIRITS row, y 116, height 320: chosen spirit x 8 w 600, ties x 612 w 360, filters x 976 w 296 (gaps 4). Spread the spirit's six dials evenly over 600.
- The SPIRITS ties panel is the circle alone (display 344 x 277, ring about 190 across), with kind and amount on each line; drag from one spirit to another to tie. The two rows and the "+ Tie" button are gone; the All tab has the list.
- Envelope, LFO and step curves rest at 55 % strength and brighten to full under the pointer or while dragged. The moving dot is always at full strength. Dials and values never dim.
- Gold: an engraved double ring with fine ticks behind the ties, small corner marks on panels, a double hairline under the header. It never moves.
- Light theme: parchment page and panels; displays stay dark (`kLight.inset`) and use the dark theme's text and colours inside.
- Nothing else in sections 9 to 11 changes: 1280 x 820, tabs, sizes, states, keyboard use, motion that only shows real values, no figures or cartoons.

## Tests
`plugins/instruments/Conclave/tests/`, one program per module, each under about a minute. Compile:
`g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Conclave/Source -I plugins/instruments/Ashes/Source -I plugins/instruments/Gurdy/Source -I plugins/instruments/Forged/Source <test>.cpp`

| Test (section 13) | File | Last result |
|---|---|---|
