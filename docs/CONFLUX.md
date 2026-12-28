> **Retired 2026-12-28** (last version 1.23.4). The code is in `retired/Conflux/`; its reverb, shimmer, echo, stutter, grains, strings, choir and dirt live on in Chantry 2 (`CHANTRY2.md`).

# Conflux (1.12.x written; not compiled in CI or auditioned yet)

The plan below was written first; "As built" sections list where the code differs; "As built (1.12.x)" at the very end is the current state. The UI mockup is `conflux-mockup.html`. Code: `retired/Conflux/`.

A modular FX plugin for a secretive cult and forbidden magic. You build a
**Ritual** on a radial circle from **Invocations**, tie them with **Conduits**,
drive them with **Sigils**. The look is ancient and occult: not alchemy, not
machinery, not a synth rack. VST3 effect, free or paid still open.
No pack opening, no Altar, no Essence (dropped). Everything is available from the start.

## Decisions so far
- Radial layout: the ring order is the signal order.
- All nine Invocations and all Sigils are available; none are unlocked.
- New engines, plain C++, kit-based. Conflux's Decay (was Corruption) is a fresh engine; the Cantrips II plugin Corruption is untouched.
- Kit changes: none planned. Conflux lives in its own folder and only uses kit blocks (`SkDsp.h`, `SkProcessor.h`, `SkRite.h` palette, `SkSigil.h`, `SkDelta.h`).
- Folder: `plugins/batch5/Conflux/` (new group `batch5`; needs a workflow `build-batch5.yml`, `workflow_dispatch` only).

## Vocabulary
| Term | Meaning |
|---|---|
| Covenant | the plugin window |
| Ritual | the whole chain (saved state) |
| Invocation | one effect module |
| Conduit | a thread carrying audio (ring order) or an Omen (a bound link) |
| Sigil | a modulation source or macro |
| Sacrament | a named fixed sub-chain of 2-3 Invocations with one or two macros (acts like one module, can be unpacked) |
| Manifestation | a preset |
| Grimoire | the preset library |
| Omen | a live value an Invocation publishes on the shared bus |

Each Invocation shows its theme name large and the plain function small under it ("The Void / Reverb").

## The Ring
- Up to 8 slots on the ring. Order around the ring is signal order. One parallel lane (a second ring of up to 2 slots feeding the same output) is allowed.
- Distance from the centre = that Invocation's wet depth.
- Neighbours bleed a little energy into each other, so rearranging changes the sound and not just the routing.
- v1 has no feedback loops (keeps gain bounded and the engine testable). Cross-Omen links read the previous block's value, so they cannot loop within a block.

## The Omen bus
Each Invocation publishes two values per block (smoothed, 0..1):

| Invocation | Omens |
|---|---|
| The Void | Hollow (tail energy), Hunger (how much it is eating the dry) |
| The Echo | Ghosts (live repeat count), Age (mean age of the repeats) |
| Decay | Rot (accumulated damage), Spark (instant clipping) |
| The Many | Crowd (voice count), Unrest (how far the voices drift) |
| Disturbance | Bend (comb displacement), Pull (force applied) |
| Displacement | Plane (which plane is loudest), Drift (sweep position) |
| The Veil | Concealed (energy hidden), Aperture (openness) |
| Fragmentation | Shards (grain density), Spill (grain energy) |
| Suppression | Weight (gain reduction), Breath (release phase) |

Any Sigil input or Invocation parameter can be bound to an Omen: drag a thread
from the Omen to the parameter; depth shows on the thread.

## The nine Invocations
Each must be cool by itself and publish its Omens.

1. **The Void (reverb).** Hungry, not washy. It swallows the dry signal, holds the tail, and the tail can bloom backwards toward the source. Built on `Fdn8` with an inverse-gain stage and a ducking path. Controls: Depth, Hunger, Hold, Bloom (reverse amount), Dark.
2. **The Echo (delay).** Each repeat is a ghost that ages: pitch drift (`Shifter`), dulling (`Lp1`), decay into noise. Repeats spawn from transients only, so it plays rhythmically. A fixed ghost pool (no allocation). Controls: Time (free/sync), Spawn threshold, Lifespan, Drift, Decay-to-noise.
3. **Decay (distortion).** The curve is damaged by the signal: a wavetable transfer curve that is mutated by Rot, which builds with level over time. Purify (a button or a bindable trigger) resets it. Controls: Drive, Rot rate, Purify, Tone.
4. **The Many (chorus).** A choir of up to 8 voices with personalities: some drift, some lag, some pull ahead. Voice count follows input density. Controls: Voices, Unrest, Spread, Lag.
5. **Disturbance (flanger).** A comb whose delay is dragged by an outside force (an Omen or a Sigil) with inertia, so it bends like it is being pulled. Controls: Depth, Mass (inertia), Pull amount, Feedback (limited).
6. **Displacement (phaser).** Allpass stages that move sound between planes (M, S, L, R): the sweep also relocates the sound in space. Controls: Stages, Rate/Pull, Planes, Depth.
7. **The Veil (filter).** Conceals whatever is loudest in the Ritual: a set of bands that carve out the strongest bands of the wet path (a smoothed spectral analysis from `Biquad` banks). Controls: Aperture, Hide amount, Colour, Focus.
8. **Fragmentation (granular).** Grains come from the input, the Echo's ghost buffer, and the Void's tail buffer (a read-only tap, no copies). Controls: Source mix, Size, Density, Scatter, Pitch.
9. **Suppression (compressor).** Restrains a named Invocation, not the whole signal; the detector can read any Invocation's output. Controls: Target, Detector source, Threshold, Ratio, Attack, Release.

## Bindings (curated pair reactions)
Drawing a Conduit between two Invocations switches on a special reaction. Other pairs use the generic Omen bus.

| Pair | Reaction |
|---|---|
| Echo -> Void | each repeat falls deeper into the Void as it ages |
| Decay -> Veil | Rot eats the Veil's top end over time |
| Fragmentation -> The Many | each grain becomes a voice |
| Suppression -> Void | the Void inhales when the dry signal is loud |
| Echo -> Fragmentation | grains are taken from the live ghosts |
| Void -> Disturbance | Hollow pulls the comb |
| Decay -> Echo | ghosts inherit the damage and rot faster |
| The Many -> Displacement | the choir spreads across the planes |
| Veil -> Suppression | the concealed bands are what Suppression restrains |
| Displacement -> Void | the plane the sound sits in sets the Void's width |

## Sigils (modulation)
Up to 6 Sigils on an outer ring; each binds to any number of parameters.

- **Heartbeat:** follows the input's pulse with a delay.
- **Hunger:** rises in silence and is satisfied by sound.
- **Whisper:** a random walk with memory (seeded, repeats).
- **Eclipse:** a slow cycle that can gate other Sigils.
- **Pact:** an envelope follower that can also read an Omen.
- **Tide:** a tempo-synced slow wave (the only plain LFO-like one).

## Sacraments
Named fixed sub-chains (2-3 Invocations, preset connections, 1-2 macros). v1 ships about 8, for example *Drowned Cathedral* (Echo + Void), *Rotting Choir* (Decay + The Many), *Shattered Veil* (Fragmentation + Veil). Dropped on the ring they act as one slot and can be unpacked into their parts.

## Manifestations and the Grimoire
- A Manifestation = the whole Ritual (ring, Invocation settings, Bindings, Sigils, seed). Stored with `SkProcessor` presets plus the Ritual as `extra` state (`saveExtra` / `loadExtra`).
- Grimoire = browser with search, favourites, categories, user save/load (file export for sharing).
- Seeded parts repeat: the same seed gives the same sound.

## Engine structure (plain C++, no JUCE)
- `ConfluxDsp.h`: `Ritual` (ring, slots, Bindings), `Omen` bus (fixed array), `Sigil` set, per-block process.
- One header per Invocation (`Inv*.h`), each with `prepare / reset / setParams / process / omens`.
- No allocation in `process`; fixed pools; Lock Randomness restarts the engine through `operator=` as in Conjure.
- The Omen bus is double-buffered: Invocations read the previous block's Omens.
- Latency: reported as the sum of enabled Invocations that need lookahead (none planned; Suppression stays zero-latency).
- `ConfluxParams.h`: ring layout is state, not parameters. Automatable: per-slot mix and each Invocation's controls (a fixed set of parameters per slot position, since the plugin API needs fixed parameter counts), Sigil depths, master.

## UI
- Custom radial Covenant: the ring is the main view, built on `SkRite.h`'s palette and window scaling; Conflux draws its own scene.
- Invocations are sigil-nodes on the ring (drag to reorder, click to open a detail drawer with its controls). Conduits are glowing threads; Omen links are thinner, differently coloured threads.
- Sigils sit on an outer ring; drag a Sigil onto a parameter to bind it.
- Palette: black, deep teal, purple, antique gold. Atmosphere through subtle lighting and slow particles, kept to a modest CPU budget with a reduced mode.
- Each node shows a small live indicator of its own Omen.
- `?` help overlay per Invocation via `help(i)`.

## Build steps
1. **Core.** Ritual, ring, Omen bus, Sigils, state and Manifestations, with The Echo and Suppression plus a test harness. Offline tests: NaN, levels, CPU, seeds repeat.
2. **All nine Invocations and all ten Bindings.** Every module and every mode tested offline; Omens checked to stay in 0..1; worst-case CPU (8 slots full) measured. Then a first radial UI.
3. **Sacraments, Grimoire, polish.** Tuned from your listening notes.

Rules apply as usual: `VERSION` file and a `VERSIONS.md` row with the first commit; plugin.cmake, a `CMakeLists.txt` line, a `batch5` workflow input, VST3 categories and a line in `Common/descriptions.cmake` (see `DAW_SETUP.md`); never trigger builds; no local JUCE builds unless asked.

## Open questions
- Free or paid (would need a licence product; never commit keys).
- Whether the parallel lane is worth the complexity in v1.
- Whether Sacraments should be user-made as well as shipped.

## As built (1.0.0)
- **State is all parameters** (88): eight slot choices (the ring), each Invocation's controls and Mix, ten Binding switches, a target / depth / rate for each of six Sigils, and master Mix / Output / Ceiling. No extra state, so presets, automation and Lock Randomness need nothing special. The ring holds each Invocation once.
- **Manifestations** are the 14 factory presets plus user presets (the preset chip is the Grimoire for now: no search, favourites or categories yet).
- **Sacraments** (8 here, 12 later; not applied by the editor since 1.12): they place the parts in the first free run of places (taking them from where they were), set their controls and switch on the Bindings between them. They are not a single slot that can be unpacked.
- **Sigils**: Heartbeat, Hunger, Whisper, Eclipse, Pact, Tide. Each drives one of 40 controls (the first controls of every Invocation, never a Mix) by Depth (-100 to 100%) at a Rate. Click a Sigil twice on the ring to choose its target. Eclipse is a slow cycle; it does not gate other Sigils yet.
- **Suppression** restrains the whole Ritual or the effect (output minus input) of one chosen Invocation, with the detector listening to that Invocation's output. Veil to Suppression lowers its threshold by up to 6 dB.
- **1.1.0 adds** the items that were missing: the **parallel lane** (two places below the middle; Lane Level), **neighbour bleed** (Neighbour Bleed, default 25%), the **Eclipse gate** (Eclipse Gate) and the **Grimoire** browser (removed again in 1.12). See `VERSIONS.md`.
- **Still not in**: Tide, Pact and the others reading an Omen by choice (Pact reads the average of all Omens); export / drag-out.
- **Tested offline** (`tests/conflux_test.cpp`): see `VERSIONS.md`. The editor was syntax-checked against JUCE 8.0.6 and has never been built or run.

# Conflux 2: the plan (approved ideas, not started)

Names: Corruption is now **Decay** everywhere in Conflux (the Echo's old "Decay" control is **Wither**). The Cantrips II plugin Corruption is unchanged. Spectral and any FFT work are dropped, leaving nineteen Invocations.

Inspired by Tape Fiasco 2 (25 algorithms, four time engines, drawn-curve modulators, sequencers, an X/Y pad). Goal: nineteen Invocations that are each unusual on their own and talk to each other through Omens, without the window turning into a rack.

## What is added
**Four time Invocations** (a new discipline: Time)
| Invocation | What it is | Controls (6 or fewer on the first page) | Omens |
|---|---|---|---|
| **The Halt** | tape varispeed on a 2 s ring buffer: tape stop and wind-up, forward / reverse / forward-reverse, wow and flutter | Speed, Stop Time, Mode, Wow, Flutter, Mix; a Stop switch (automatable, MIDI-triggerable) | Slowing, Wow |
| **The Stammer** | rhythmic stutter / repeat of the last slice, per-repeat pitch step, hit-triggered or always on, tempo divisions 1/4 to 1/32, 64-step sequence (on, pitch) | Division, Slice, Pitch Step, Gate, Trigger, Mix | Repeat (phase), Stack |
| **Rend** | circuit-bent buffer mangler: 7 zones, 6 modes (reverse chunk, skip, tear, bit-shift, pitch drop, freeze), plus a DJ scratch mode driven by a Sigil or the X/Y pad | Zone, Mode, Tear, Scratch, Rate, Mix | Tear, Scratch |
| **Stillness** | granular time-stretch and freeze of a rolling buffer, pitch independent (0.25x to 8x), grain size clocked to the host | Stretch, Freeze, Grain, Smear, Pitch, Mix | Hold, Smear |

**Six more Invocations from Tape Fiasco 2's list**
| Invocation | Discipline | What it is | Omens |
|---|---|---|---|
| **Clang** | Matter | ring modulator whose carrier is a bell: harmonic or inharmonic partials, tuned by note, optionally following the Echo | Ring, Pitch |
| **Aether** | Space | shimmer reverb: the Void's opposite, a tail that rises (Fdn8 with a pitch shifter in the loop) | Rise, Glow |
| **Orbit** | Space | auto-pan that circles the sound: rate (synced), width, shape, phase offset | Angle, Sweep |
| **Tremor** | Form | tremolo: sine / square / saw / random shapes, synced, stereo offset, chopped by hits | Pulse, Depth |
| **Resonators** | Matter | eight tuned resonators in three bodies (Bell, Chamber, Strings) in a chosen key and scale; they ring when the sound hits them | Ring, Glow |
| **Gate** | Matter | gate with hold, release, 2 ms look-ahead and range; a target for Suppression | Open, Chatter |

**Changes to existing Invocations**
- Fragmentation: Reverse (probability), Freeze, Scramble (shuffle the grain order).
- The Many: Harmonise (voices follow a key and scale: possession, a second voice) via the kit's `Shifter`.
- Decay: Mode (Curve, Bits, Circuit, Fold, Mangle): the damaged curve stays; bit-crusher, circuit-bend, west-coast wavefolder and a 2-band squash join it as modes of the same Invocation.
- Echo, Many, Displacement, Tremor, Orbit, Stammer, Gate, Stillness: rate or time can be free or synced (beat divisions, triplets, dotted).

**Control**
- **Tempo sync** everywhere above, one shared clock (host tempo and position; free-running when stopped).
- **Master row**: 3-band EQ (low shelf, mid bell, high shelf), pan, width, then Mix / Output / Ceiling. A global **L/R link** for the stereo-aware Invocations.
- **Seeded Divination**: a ROLL button and a seed number. A seed builds a sensible Ritual: which Invocations stand where, their settings within musical ranges, which Bindings are on, what the Sigils drive. The same seed gives the same Ritual. Lock Randomness keeps it.
- **Sigils**: eight (two new: **Omen**, which follows any chosen Omen, and **Scribe**, a drawn curve). Each Sigil can drive up to three controls (target, depth each). Sigils can drive other Sigils' Rate or Depth. Each Sigil gets a shape: smooth, random, step, or a drawn curve of 8 points (looping, synced or free).
- **Sequencers**: 16 or 64 steps for Stammer, Halt (stop / reverse / speed per step) and Tremor, as part of the Manifestation.
- **Perform**: four macros and an X/Y pad. The pad drives up to five destinations (target, depth, curve each).
- **Sacraments**: 8 shipped (keep the current ones), plus user-made ones (save the selected neighbours as a named Sacrament) and unpack.

## The UI problem, and the answer
With nineteen Invocations a single ring of dials becomes a rack. The plan keeps the ring as the one picture and moves everything else behind it.

1. **One ring, many drawers.** The Covenant is a bigger window of its own (about 880 x 620, scalable like the other Rites) with tabs along the top: **RITUAL** (the ring), **SIGILS** (modulators, curves, sequencers), **PERFORM** (macros, X/Y), **MASTER** (the Grimoire tab was planned here and removed in 1.12). Only RITUAL needs to be understood to start.
2. **The Codex tray.** The nineteen Invocations are not all drawn. A tray on the left lists them under four disciplines (**Space**: Void, Aether, Orbit, Echo; **Time**: Halt, Stammer, Rend, Stillness, Fragmentation; **Matter**: Decay, Clang, Resonators, Gate, Suppression; **Form**: The Many, Disturbance, Displacement, Veil, Tremor). Drag one onto a free place. Each discipline has its own colour (Space teal, Time violet, Matter gold, Form bone) used on the node ring, thread and glyph, so a Ritual reads at a glance. The tray has a search box and shows what already stands in the ring. This replaces the one flat "call an Invocation" menu.
3. **The ring holds 8 places (12 in the first plan; cut to 8 in 1.5) and 3 lane places.** Eleven of the nineteen stand at once. An Invocation still appears once (each has its own fixed parameters), but you can swap freely. Empty places are faint, so a small Ritual looks calm.
4. **Detail drawer, not a crowd of dials.** Clicking a node opens its drawer along the bottom: the six main dials, then a **MORE** page for the advanced ones. A drawer shows only the selected Invocation, plus its Omens and Bindings. Nothing else is drawn.
5. **Bindings as a list when it gets busy.** The ring draws only the Bindings of the selected node in full, and the others as faint threads. A **BINDINGS** panel in the drawer lists them with switches. A generic **Omen link** lets any Omen drive any control (the Omen Sigil), so the curated pair table stays at about 22 reactions and you can patch the rest.
6. **Labels and zoom.** Names only on the selected node, the hovered node, and (for a small Ritual) all of them. The ring scales with the window. A minimap strip shows the whole ring if the window is made small.
7. **Quiet by default.** Everything advanced (sequencers, curve editor, the X/Y destinations) lives in the SIGILS and PERFORM tabs, not on RITUAL.
8. **Performance and automation.** All parameters are automatable but named by Invocation ("Halt: Speed"). The drawer's dial pages match the host's list. Roughly 205 parameters in all.

Frame choice: the Rite `Editor` has a fixed 560 x 612 size. Conflux gets its own frame class (still using the Rite `Node`, `RiteButton`, `Chip`, `Row` and `Window`-style scaling) in its own folder; **no kit change** is planned.

## New Bindings (about 12 more, to about 22)
Halt to Void (the slowing sound pulls the Void tight), Stammer to Fragmentation (each repeat feeds a grain), Rend to Decay (a tear adds rot), Clang from Echo (ghosts set its pitch), Aether from Void (Hollow feeds the rise), Resonators from Clang (the bell rings the chamber), Orbit from Displacement (the plane sets the angle), Tremor from Heartbeat (the pulse sets the rate), Gate from Suppression (what it holds back, the Gate closes), Stillness from Echo (the ghosts are what it holds), Many to Orbit (the choir spreads around you).

## Build steps
1. **1.2.0: the frame and the control.** Own window with tabs, the Codex tray, 12 + 3 places, tempo clock, master row, Divination, the Sigil upgrade (eight Sigils, three targets, shapes, curves), macros and X/Y. Existing nine Invocations only. Offline tests for the clock, master row, Divination and Sigils.
2. **1.3.0: the time Invocations.** The Halt, The Stammer, Rend, Stillness with sequencers. Tests: buffers (no click, no runaway), sync accuracy to the beat, stop and wind-up timing, freeze holds level.
3. **1.4.0: the rest.** Clang, Aether, Orbit, Tremor, Resonators, Gate; the changes to Fragmentation, The Many and Decay; the new Bindings, presets (about 30 in all) and Sacraments. Tests: resonator stability, gate timing, all combinations in a fuzz run.
Each step: offline tests as for 1.0.0 (NaN, ceiling, seeds repeat, tails die, CPU), a syntax check of the editor against JUCE (no build), a `VERSIONS.md` entry, and a push to `main`.

## Risks
- **No FFT and no added latency**: Spectral (the frequency-domain filter) was dropped, so every Invocation is zero-latency except the look-ahead limiter and Gate's 2 ms look-ahead.
- **CPU**: only Invocations standing in the ring run. The target is a full 15-place ring under 20% of one core at 48 kHz.
- **Parameter count** (about 205) is large for a VST3; hosts handle it, but automation lists are long. Dials not meant for automation (curve points, sequencer steps) are saved in the session but hidden from the host list.
- **The UI is the biggest risk** and cannot be built or looked at here. The HTML mockup of the tabs, the Codex tray, the ring and the drawer is `conflux2-mockup.html`; review it before any editor code is written.

## As built (1.2.0 to 1.4.0)
All of the Conflux 2 plan above is built except where noted. Nineteen Invocations (Spectral was dropped), ring of 12 places + 3 lane places, eight Sigils, four macros, the X/Y pad, tempo sync, master row, Divination, 30 presets and 12 Sacraments. The window is `ConfluxEditor.cpp` / `ConfluxFx.h` (frame, RITUAL, visuals) and `ConfluxPanels.cpp` (SIGILS, PERFORM, GRIMOIRE, MASTER). The engine is `ConfluxDsp.h` with the Invocations in `InvCore.h` (the nine originals), `InvTime.h` and `InvMore.h`; the parameter contract is `ConfluxParamTable.h`.
- Tests: `tests/conflux_test.cpp` (engine), `t_time.cpp`, `t_more.cpp` (modules). Nothing has been built or auditioned; the editors have only been syntax-checked.
- Differences from the plan: the Stammer and Halt sequences are on/off per step (no per-step pitch); per-Invocation bypass is not in; clicking a Sigil orb opens the SIGILS tab without jumping to its card; the sequencer playheads count from when the panel opened (the view carries only a 0..1 beat phase); Gate adds up to 2 ms of reported latency while it stands.

## As built (1.12.x)
Current state of 1.12.1 (code: `retired/Conflux/Source`; `kSlots = 8`, `kLanes = 3`, `kSigils = 8`, `kBinds = 22` in `ConfluxParamTable.h`). Not built or seen yet.
- **Ring: 8 places** (`kSlots`) plus a **lane of 3**. The 12-place ring was cut to 8 in 1.5.0 (slot9 to slot12 removed); read "12 places" and "15 at once" above as 8 and 11.
- **Four tabs**: RITUAL, SIGILS, PERFORM, MASTER. The Grimoire tab (1.1 browser, 1.2 tab) was removed in 1.12.0; its code still sits unused in `ConfluxPanels.cpp`. Manifestations (50 factory presets, starting with Init, plus user ones) load from the Codex on the Ritual page and the preset chip.
- **Ritual tab is the grand Hand layout** (1.11): a plate (Codex, ring, Sigils, Bindings), three macro cards and a big card IV for the selected place.
- **Sacraments are not in the editor.** There is no SACRAMENT button; the definitions remain in `ConfluxParams.h` (`sacraments()`) but nothing applies them. They are not a single slot and cannot be unpacked.
- **Drag a Sigil onto a dial** (1.12): drag from the plate's Sigil list (or card II) onto a continuous dial of the selected place in card IV. It binds to the first free of the Sigil's three targets (depth 50%); if all are taken the last is replaced. Targets can also be set on the SIGILS page.
- **Parameters with no on-screen control** (host automation only): **Lane Level** (default 70%), **Neighbour Bleed** (25%) and **Eclipse Gate** (0%; above 0 the other Sigils act only while Eclipse is open). They work, but have no dial.
- **Patterns** (SIGILS page): three, 16 steps each, with Length, Rotate, Chance, Shape (Gate, Rise, Fall, Pulse); right-click Clear / Fill / Dice / Euclid. Each can drive a control or lend its steps to the Stammer, Halt or Tremor.
- **Facts**: 19 Invocations, 8 Sigils (Heartbeat, Famine, Whisper, Eclipse, Pact, Tide, Augur, Scribe), 22 Bindings, 50 presets, tail up to 12 s (Void, Echo, Aether).
