# Conflagration: design note (2026-11-25)

Not built, nothing heard. Group `alternative`. Subtitle: *Conflagration (Patch Rack)*.

**Decided (2026-11-25):** a **paid** plugin (needs a licence product; the number is to be assigned; keys are never committed, `tools/keygen.py` makes them). **Audio, control and sequencers in 1.0.0.** **Plugin only**, no standalone.

Patch your own ritual: draw fuses between sources, effects and sequencers, and let the signal burn down them.

## What it is, and is not
- **Conflux** is a chain: a fixed order, no cables.
- **Conflagration** is a patch: any output goes to any input, and the user draws the routing.
- Name risk: "Conflux" and "Conflagration" start alike. Always show the subtitle (*Patch Rack*) next to the name, and say in the docs: Conflux = fixed chain, Conflagration = free patch.

## Layout: the Pyre
- A wide canvas (about 1100 x 700 at 100%, wider than the Grand Hand) with rows of module cards like rack rails.
- Cards are 1 to 3 columns wide: a title, 2 to 4 dials and jacks at the edges. A jack is a ring, filled when a fuse is attached.
- Zoom and pan (scroll / pinch) and a **List view** (the patch as a list of connections) for keyboard and screen-reader use and for small laptops.

## Fuses (cables)
- Drag from a jack to a jack. Dropping on empty space opens a menu of modules that fit. Right-click removes a fuse; double-click adds a mid-point attenuator.
- Drawn as a curved cord with a slight sag. A spark travels along it when signal passes; idle fuses go dark.
- Type is shown by pattern as well as colour: audio = solid, control = dashed, gate = dotted, clock = dot-dash.
- Four signal types: **Audio, Control (0 to 1), Gate, Clock**. A jack refuses a mismatch with a one-line hint. Audio into a control jack goes through an automatic follower, so there are few dead ends.

## Modules (fifteen to start)
| Shelf | Modules |
|---|---|
| Sources | Input (the track), Noise, Drone oscillator, Sample (drop a file) |
| Control | 2 LFOs, Envelope follower, Random (steps and smooth), Macro knobs |
| Time | Clock, Sequencer (8 steps, gate + pitch/control), Euclid (rhythm) |
| Shape | Filter, Drive, Delay, Reverb, Pitch (Aether's engine), Gate |
| Mix | Mixer, VCA, Out |

Later: Temper (split), Hollow (reverb), Corruption (damage), Aeolus (dynamic EQ), Puppeteer's sources as optional modules (keeps the Summoner Link).

## Look (cult)
- A dark altar surface with gold rules and a dark cloth under each row; module cards use the kit's Rite card look; knobs stay the kit's knobs (no restyle).
- Fuses are cord: dark red for audio, pale gold for control, an ember glow where signal flows.
- An ember strip along the bottom carries the shared meters.
- Words for functions, art for mood: every control reads plainly with the art removed.

## Hard problems (decide before building)
1. **Feedback loops.** Process in a computed order. A loop must pass through a one-block **Return** module; otherwise the jack refuses.
2. **Latency.** Look-ahead modules (Pitch) add latency; report the longest path to the host.
3. **Presets.** A patch is a graph, saved as JSON: module IDs, parameters, fuses, and a version number.
4. **Automation.** Hosts need a fixed parameter list: one per Macro plus 16 generic Slots assignable to any dial (as Puppeteer's bus does). Keep parameter IDs stable.
5. **CPU.** Skip modules with no connected output. Show a CPU meter. Cap at about 32 modules in 1.0.0.
6. **Small screens.** Zoom, pan and List view are required, not optional. Test at 1280 x 720.

## Staged scope
1. **Prototype (throwaway).** A canvas with three modules to prove that dragging fuses feels good. Not shipped.
2. **1.0.0 (paid).** Signal types Audio, Control, Gate and Clock. About 15 modules: Input, Noise, Drone oscillator, 2 LFOs, Envelope follower, Random, Macros, Clock, Sequencer, Euclid, Filter, Drive, Delay, Gate, Mixer / VCA, Out. Zoom, pan, List view, save and load patches, 16 generic automation Slots, starter patches.
3. **Later.** Reverb, Pitch (Aether's engine), Sample, Temper / Corruption / Aeolus engines, the Summoner Link (Puppeteer sources as modules), a patch library with tags.

Because it is paid, the first release needs more than the engine: about 20 starter patches (a patched curse, a patched drone, a sequenced pulse), a manual, a demo, and a licence check like the other paid Rites. Modular players expect hundreds of modules; the suite's strength is recipes, so the starter patches must be excellent.

Sequencer details to fix in the design: 8 and 16 steps, per-step gate, pitch/control value and probability, swing, clock from the host tempo or free-running, a reset input, and Euclid with rotation.

## Offline tests (synthetic only)
Every module and every starter patch renders without NaN; the same seed gives the same result; a loop without a Return is refused; the processing order is stable; CPU is measured per patch. None of this shows it sounds good.

## Risks
- Largest UI in the suite: free dragging, cord drawing, hit-testing and zoom, none compiled or seen.
- Overlap with Conflux, Puppeteer and Conjure's rack.
- Scope: a rack invites endless module requests.

## Still to decide
1. Price and bundle (a licence product number must be assigned).
2. Latency policy: report the longest path, or refuse look-ahead modules in a patch.
3. Whether sequencer pitch outputs follow host MIDI input too (a plugin can receive MIDI notes; the Conjure instrument already does).

## Prototype result (2026-11-25)
The throwaway canvas (a browser page, no sound) was tried and approved ("looks great"). Rules to carry into the real build:
- Drag from a jack to a jack. While dragging, compatible jacks glow and the others dim. Dragging the end of an existing input fuse moves it; each input takes one fuse.
- Dropping on empty space opens an "add and connect" menu of modules that fit the dragged type.
- A refused fuse says why (type) and the jack shakes (not with reduced motion).
- Compatibility: same type; audio into control (a follower); gate into control; clock into gate. All else refused.
- Right-click or double-click a fuse removes it. Sparks run only on fuses whose source is live; idle fuses dim.
- A List view (table + From/To/Connect form) is the keyboard, screen-reader and small-screen route.
- Knobs: drag vertical, arrow keys, double-click resets, a mod dot shows control movement on the rim.
- Pan by dragging empty space, zoom by scroll (0.4x to 2x), Fit button.
- Fuse types differ by line pattern and jack shape as well as colour.

## Engine design (not built)

**Model.** A patch is a directed graph. Modules are plain C++ classes (no JUCE, like every kit engine) with named ports of four types. At most 32 modules and 64 fuses in 1.0.0, all storage preallocated; nothing allocates in `process`.

**Signals.**
- *Audio*: stereo float buffers, one block long.
- *Control*: one float per block per port, linearly ramped across the block (smooth, cheap). Fast modulation (audio-rate) is not in 1.0.0.
- *Gate*: an on/off level plus the sample offsets of edges inside the block.
- *Clock*: a list of tick offsets inside the block, with the tick's step count.
Audio into a control port runs through an envelope follower; gate into control gives 0 or 1; clock into gate gives a short pulse per tick.

**Order and compilation.** The graph is sorted topologically on the message thread whenever a fuse or module changes, producing a *plan*: a flat list of (module, input buffers, output buffers). The audio thread picks up a new plan at a block boundary through an atomic pointer swap, with a 10 ms cross-fade of the output so edits do not click. Old plans are freed on the message thread after a delay, never on the audio thread. Modules not reachable from Out (or from a Macro or automation slot) are skipped, which is also what dims their fuses.

**Loops.** A cycle is refused when the user draws it, unless it passes through a **Return** module, which delays its signal by exactly one block and breaks the cycle for sorting. The UI shows the refusal like any other mismatch.

**Latency.** 1.0.0 has no look-ahead modules, so latency is zero. When Pitch arrives, the plan reports the longest audio path from Input to Out; the plugin calls `setLatencySamples` only when the plan swaps, and the other paths are delay-compensated inside the plan.

**Parameters.** The kit's `SkProcessor` expects a fixed list, so Conflagration exposes: 8 Macros, 16 generic **Slots** (each one is assigned to any dial in the patch), Level and Bypass. A module's own dials are stored in the patch, not as host parameters; a Slot maps 0..1 onto a dial's range. Parameter IDs are stable (Puppeteer depends on them).

**State.** The patch is saved as one string through `saveExtra` / `loadExtra` (the kit's optional extra state): module IDs, type, position, dial values, fuses, Slot assignments and a patch version number. Loading stages the patch and builds the plan off the audio thread.

**Sequencer and clock.** The Clock follows the host tempo and transport when playing (`setTransport`), and free-runs at its own tempo otherwise. The Sequencer reads ticks, keeps a step index, and emits a gate and a pitch control; it resets on transport start or a reset input. Steps, probability and swing are patch data.

**Kit fit.** One Traits struct and one `Dsp` (the graph engine) as usual. The editor is a custom component and not a kit Hand layout, since the canvas is free-form; it reuses kit colours and fonts. Host layouts: stereo only in 1.0.0.

**Tests (offline, no JUCE).** Every module renders silent and loud input without NaN; a patch with a cycle and no Return is refused; the topological order is stable; a plan swap mid-render stays click-free (peak step below a threshold); the same seed repeats; CPU per block for a 32-module patch is measured. These cannot show it sounds good.

**Build order.** 1) the graph core and four modules (Input, Filter, Drive, Out) with the tests; 2) control and the LFO, follower and Macros; 3) Clock, Sequencer, Euclid and the gate and clock types; 4) the editor (canvas, fuses, List view); 5) the patch save and the Slots; 6) starter patches, manual and the licence.

## Build progress
- **Stage 1 (2026-11-25):** the graph core and Input, Out, Return, Filter, Drive.
- **Stages 2 and 3 (2026-11-25):** Tide, Hound, Bones, Relics, Candle, Morse, Beads, Vigil, Offering, Static, each with a twist of its own.
- **Stage 4 (2026-11-25, VERSIONS.md "Conflagration 0.3.0"):** Stair, Echo, Reverb and Pitch from the suite's engines; the patch as text; the 16 host Slots; safe freeing by epoch and a thread test; six starter patches; the kit processor (paid, licence product 54, Link on); the window (the prototype in JUCE); registered in CMake, the workflow, descriptions and Build Set 4. 146 offline checks pass on synthetic sounds.
- **Not compiled:** the processor and the window (no JUCE here). First build next: send the errors in one batch, then audition (do the starters sound good? is dragging fuses as good as in the prototype? a DAW test of saving and reopening, the Slots under automation, Pitch's latency in the host).
- **Still to do:** Corruption and Aeolus as modules; delay compensation of the shorter paths; undo in the window; about 14 more starter patches; a manual and a website file; a price and bundle.

## 0.4.0 (2026-11-25)
Patches are the presets; ADD is a sidebar of pictures to drag from; FUSES is a matrix with signed amounts (-1 to 1) so any control can run below or above zero, and the window draws the signal (bars at the jacks, warm above zero and blue below, a number on the fuse); hover help everywhere; menus and dialogs in the family look; a Filter after Modbap's Meridian (OTA, Ladder, Comb, Formant; LP, HP, BP, Notch; Drive, Phase, LPG, Ping); a Siren to test the sequencers with. See VERSIONS.md "Conflagration 0.4.0". Still to do: Corruption and Aeolus as modules, undo, a manual, a price.

## 0.10.0 (2026-11-30): Swing and the patch generator
**Swing.** Every cord is a spring in the window; drag one and let go. Its Swing setting (right-click the cord, or Alt + scroll) is how much the bend moves the cord's amount: amount x (1 + Swing x bend). The engine holds `swg` (the setting) and `bnd` (the bend, -1 to 1) per fuse as atomics and follows the bend over 25 ms.

**ROLL.** `ConflagrationGenerator.h`: `gen::roll (liveText, options)` and `gen::breed (textA, textB, seed)` work on a scratch `Graph` on a worker thread, check the result by rendering two seconds (`makesSound`), place the cards with `autolay::place` and return the patch as text, which the window loads in one undo step. Styles: Drone, Rhythm, Pad, Drums, FX chain, Wild. Locked cards (L) keep their ids, dials and the cables between them. Tests: `tests/t_gen.cpp`.

## 0.11.0 (2026-11-30): Nave
A sink of eight channels. `NaveModule` (`ConflagrationSurround.h`) runs Canopy's `cny::Dsp::processMulti` on a stereo input (with a Spread decorrelator in front for mono sounds) and exposes the eight outputs through `Module::sinkMulti()`; `Graph::process` adds them to `multi[8]` (read with `hasMulti()` / `multiOut()`), and `cfl::Dsp::process` mixes them with the stereo Outs, folds by `setOutput`'s mode and limits four pairs. Test: `tests/t_nave.cpp`.

## 0.15.0 (2026-12-28): Fire
**The flame.** `Graph::setFire (0..1)`. `compileImpl` orders the live cards by their longest road to an Out and gives each a place on the burn (`Plan::fireAt`); a card catches over `kCatch` of its step. `Module::tickParams (k, heat)` leans each dial from where it stands toward its hot place, so the dials, the text and undo never change. Hot places per type: `ConflagrationFire.h`; a patch can have its own (`setHotPlace`, text line `h id dial to`). Kept cards: `setFireproof`, text line `b id`. A card heard only by a Key jack never burns (it would hold the gate shut). No clock, delay time or pitch is ever hot.

**The drop.** When the flame falls to 0 quickly, the tails lit by it fade in 5 ms and the memories start fresh (`fresh()`, `oldTail()`).

**Loudness.** `ConflagrationLevel.h` renders a patch at rest and through a four-bar burn and stores six numbers in it (text line `l`): rest, just lit, 25, 50, 75, 100 %. Roll does it on its worker thread. After changing a preset or `ConflagrationFire.h`, regenerate `ConflagrationTrims.h` with `tests/gen_trims.cpp` (how to run it is at its top). Known: one Roll in 72 (a drone) still came out about 10 dB louder when Fire jumped from 0 to 100 at once.

**Tests.** `tests/t_fire.cpp`.

## 0.16.0 (2026-12-28): the match
`ConflagrationMatch.h`: a small state machine (cold, waiting, burning, lit, burnt) that gives the fire's place for every sample; the engine uses the higher of it and the Fire knob. It counts its own beats, so a loop that jumps back does not start it again. A strike up to a quarter of a beat after a bar line counts as on it (hosts tell a plugin a block late). A session that opens with Strike on does not burn. Playback that starts in the middle of a burn does not pick it up: start before the strike.

`ConflagrationMatchUI.h`: the strip. A click is a short press of the Strike parameter, so a host that records automation writes it down; putting it out is a command and is not recorded. Tests: `tests/t_match.cpp`.

## 0.17.0 (2026-12-28): the grimoire window
`summoner_grimoire(Conflagration)`. The patch lies on a dark table in both looks (`table()`, the screen palette); cards, strip and sidebar take `pal()`, so they turn to paper in Light; `onCard()` deepens pale signal colours on them. `ConflagrationFlame.h` is one small sheet of flames, worked out at most 30 times a second and only while something burns, drawn on card heads, on the road and at the front of the fire. Jacks moved 6 units down in their strip so that their names fit over them (`ConflagrationLayout.h`), and the preset layouts were written again so that no cable crosses a card.

## 0.18.0 (2026-12-28): twenty patches made to burn
`ConflagrationBurns2.h`, `loadBurn2`. The menu groups them by sound (`kBurnGroups`, one letter a patch). Each has its own hot places, and its first card is the loudest change. An input takes one fuse, so a split sound (Sunder) comes back together in an Offering. Echoes in time follow a Candle with Follow on, which never burns. `gen_trims.cpp` lifts the burn of the six patches for hits and lows by 2 to 3.5 dB, because the chord in the test sound feeds a burn more than drums do. The output limiter reads its peaks exactly (`preciseTruePeak`) and holds them at 0.89; its 16 samples come out of the 1.5 ms look-ahead, so the latency did not change. `t_fire` and `t_starters` take `part parts` to run in several processes.

**Next.** Price, bundle and key. The manual, cover, pictures and readme are for 0.18.1 (`website/plugins/Conflagration.json`; the emblem has its own `flame` motif in `build.mjs`).

## 0.19.0 (2027-01-02): Kindle, step 1 of the transition plan
A patch's own hot place per dial (line `h`, there since 0.15), now set in the window; curve (`hc`), stays put (`hs`), Mix and Output (`x m`, `x o`). `tests/t_kindle.cpp`.

## 0.23.0 (2027-01-02): the rest of the transition plan (after Baby Audio's Transit 2)
- **Match** (`ConflagrationMatch.h`, `tests/t_ways.cpp`): at once, held (burns only while Strike is on), there and back, repeat; tails (the graph does not cut echoes at the drop). Host parameters 22 to 26.
- **Cuts** (`ConflagrationCuts.h`, `tests/t_cuts.cpp`): Gutter and Seize. Gutter held part way keeps falling behind, up to about 20 s, until Pull returns to 0.
- **Timing:** `Graph::setTiming`: heat climbs straight from 0 at the start to full at the end. Untouched cards follow the cables as before.
- **Views** (`ConflagrationViews.h`): Timing and Simple, over the canvas, opened from the match strip.
- **Transition patches** (`ConflagrationTransitions.h`): 24, at the end of the preset list. Length and the ways to burn are the session's, not the preset's. A stop patch held with Stay lit is silent.
- Not built: sidechain (the kit has no bus), LFO or follower as a Fire driver, MIDI triggers, timing per dial.

## 0.24.0 (2027-01-02): the rack
What the window opens on (`RackPanel` in `ConflagrationViews.h`; patch view is a button away, and the session remembers which). Add, remove and move work only when one audio line runs from Input to one Out (`ConflagrationChain.h`, `tests/t_chain.cpp`): 45 of the 112 presets. Other patches show their cards and dials, and a new card goes in before the Out. Source cards (Siren, Static) and control cards are not in the picker.

## 0.26.0 (2027-01-02): motion modes, every preset one line
- **Motion** (`ConflagrationMotion.h`, `tests/t_motion.cpp`): parameters 22 to 31. Sequencer and Gate are the match (`setWays`); LFO and Follower set the fire each sample. Not built: sidechain (no kit bus), a drawn step sequencer (Transit's Sequencer is a trigger mode).
- **One line** (`ConflagrationLines.h`): 32 presets rebuilt. "One line" allows a sound card at the head (Siren, Static, Stair) and a "key" input that only listens. The older books still hold the replaced versions, unused: edit `ConflagrationLines.h` for those numbers.
- `chain::read` also backs the rack: all 112 presets can be rearranged there.

## 0.27.0 (2027-01-02): card tools, Noise and Tone, the new face
- **Rack** (`ConflagrationViews.h`): swap is `chain::replace`; dice is `ConflagrationDice.h` (leaves levels, Pull, Hold, Freeze); saved settings are card text under the presets folder, `Cards/<type>/<name>.card`, loaded by `Graph::applyCard`. Solo switches the other cards off and back, and is not saved as a solo: a session saved while soloed keeps them off.
- **Noise, Tone** (`ConflagrationLayer.h`): pass the input through and add to it; usual fire places raise Level and Colour or Pitch.
- **Look** (`ConflagrationSkin.h`): after two photographs of a hardware panel the user sent, with our own art. The window uses `summoner_grimoire_keep` and sets its own dark theme (`skin::setTheme`); the editor paints its own header. No other plugin is touched.

## 0.28.0 (2027-01-02): the fire in the middle, the Blender ram
- **Layout** (`RackPanel::cell`): the fire is a fixed centre column over both rows; cards read across, two each side, and scroll past eight. Chosen to be less like Transit 2.
- **Ram:** `Art/ram.png` (white, the engraving in its alpha) is bundled as `ConflagrationAssets`. Make it again with `python -I tools/engravings/ram.py OUT.png 900 64` (needs `pip install bpy numpy pillow`).

## 0.29.0 (2027-01-02): the skull, and the matte skin
- **Fire column** (`RackPanel::paintMacro`): a black screen with sparks; Fire (foot), Mix and Output (top), "Mix to" and "Output to" (sides, "stays" when unset) on the points of a hairline pentagram. Double-click sets a knob to its default; on the side knobs, double or right-click clears the place.
- **Creature:** `tools/engravings/ram.py OUTDIR 900 64` writes `ram.png` (in the dark) and `ram_ember.png` (what the fire lights); both ship in `ConflagrationAssets`. Our own design, after mood pictures the user sent.
- **Skin:** `SK_GRIMOIRE_SLEEK` (set in `plugin.cmake`) turns the kit's cut corners, diamonds and dials into soft panels, pills, round marks and matte knobs; `ConflagrationSkin.h` sets the colours and the IBM Plex Sans Condensed faces. The look follows a clip of another maker's plugin: its manner only, not its name, logo or art. This replaces the black faceplate and red surround of 0.27.0.
