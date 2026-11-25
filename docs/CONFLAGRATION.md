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
