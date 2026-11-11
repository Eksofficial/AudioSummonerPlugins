# Conflux (1.1.0 built; not compiled in CI or auditioned yet)

The plan below was written first; "As built" at the end lists where the code differs. The UI mockup is `conflux-mockup.html`. Code: `plugins/alternative/Conflux/` (build with the `Build Alternative` workflow).

A modular FX plugin for a secretive cult and forbidden magic. You build a
**Ritual** on a radial circle from **Invocations**, tie them with **Conduits**,
drive them with **Sigils**. The look is ancient and occult: not alchemy, not
machinery, not a synth rack. VST3 effect, free or paid still open.
No pack opening, no Altar, no Essence (dropped). Everything is available from the start.

## Decisions so far
- Radial layout: the ring order is the signal order.
- All nine Invocations and all Sigils are available; none are unlocked.
- New engines, plain C++, kit-based. The Cantrips Corruption is untouched; Conflux's Corruption is a fresh engine (name kept, sound differs).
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
| Corruption | Rot (accumulated damage), Spark (instant clipping) |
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
3. **Corruption (distortion).** The curve is damaged by the signal: a wavetable transfer curve that is mutated by Rot, which builds with level over time. Purify (a button or a bindable trigger) resets it. Controls: Drive, Rot rate, Purify, Tone.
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
| Corruption -> Veil | Rot eats the Veil's top end over time |
| Fragmentation -> The Many | each grain becomes a voice |
| Suppression -> Void | the Void inhales when the dry signal is loud |
| Echo -> Fragmentation | grains are taken from the live ghosts |
| Void -> Disturbance | Hollow pulls the comb |
| Corruption -> Echo | ghosts inherit the damage and rot faster |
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
Named fixed sub-chains (2-3 Invocations, preset connections, 1-2 macros). v1 ships about 8, for example *Drowned Cathedral* (Echo + Void), *Rotting Choir* (Corruption + The Many), *Shattered Veil* (Fragmentation + Veil). Dropped on the ring they act as one slot and can be unpacked into their parts.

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
- **Sacraments**: 8, applied from the SACRAMENT button. They place the parts in the first free run of places (taking them from where they were), set their controls and switch on the Bindings between them. They are not a single slot that can be unpacked.
- **Sigils**: Heartbeat, Hunger, Whisper, Eclipse, Pact, Tide. Each drives one of 40 controls (the first controls of every Invocation, never a Mix) by Depth (-100 to 100%) at a Rate. Click a Sigil twice on the ring to choose its target. Eclipse is a slow cycle; it does not gate other Sigils yet.
- **Suppression** restrains the whole Ritual or the effect (output minus input) of one chosen Invocation, with the detector listening to that Invocation's output. Veil to Suppression lowers its threshold by up to 6 dB.
- **1.1.0 adds** the items that were missing: the **parallel lane** (two places below the middle; Lane Level), **neighbour bleed** (Neighbour Bleed, default 25%), the **Eclipse gate** (Eclipse Gate) and the **Grimoire** browser (GRIMOIRE button: search, categories, favourites). See `VERSIONS.md`.
- **Still not in**: Tide, Pact and the others reading an Omen by choice (Pact reads the average of all Omens); export / drag-out.
- **Tested offline** (`tests/conflux_test.cpp`): see `VERSIONS.md`. The editor was syntax-checked against JUCE 8.0.6 and has never been built or run.
