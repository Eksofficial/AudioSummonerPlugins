# Audio Summoner: suite audit (2026-11-24)

**How this was made.** From the lineup text and CLAUDE.md only. I have not heard any plugin and have not opened most editors, so clarity scores judge the *description and concept*, not the sound. Assumptions: the main customer uses REAPER, Ableton or Pro Tools; ships to Wwise, FMOD, Unreal or Unity; and most plugins stay free (the licence system exists, products 17, 35, 43, 44).

**Housekeeping first.** The lineup you pasted still lists **Behemoth** and **Leviathan**, both retired (`retired/`). It omits **Hallmark** (export guard), **Cataclysm**, **Reaver**, **Temper 2**, **Aeolus**, **Shroom**, **Rift** and **Dwindling**'s siblings where they matter. The site and the lineup must agree before any marketing.

---

## 1. Executive assessment

**Identity.** "A grimoire of small, single-purpose rituals that turn one recording into a world." The dark-fantasy card UI (Hand / Grand Hand / Rite) is distinctive and consistent, and the shared kit means one look and one set of habits.

**Three strengths**
1. **A real thesis:** *small source in, large varied result out* (Beastiary, Warband, Siegecraft, Slumber, Augur, Changeling). Few competitors state this so plainly.
2. **Game-world thinking, not music thinking.** Rooms with doors (Atlas), state that remembers (Fracture, Tumbler, Dwindling), hurt-listener (Shellshock), 7.1/ambisonics. These are real game-audio problems.
3. **Engineering base:** shared kit, offline-testable engines, seeds that repeat, Summoner Link (Puppeteer) to modulate across plugins. Few small developers have that.

**Three weaknesses / risks**
1. **Too many products (about 85) for a customer to hold in their head.** Names are fantasy-first, so function is hidden (Bramble, Mimic, Penrose, Grindstone, Goblin Gate, Tumbler). A new visitor cannot answer "which one do I open?"
2. **The output is files and recipes, but nothing hands them off.** Plugins make variety offline, then the user rebuilds the random container, naming, loop points and loudness by hand in the middleware. Scribe only names files. This is the biggest value gap.
3. **Most recent plugins are unheard, uncompiled or untuned** (see Open items: Shellshock, Orbit, Temper 2, Atlas, Cataclysm 1.7, Puppeteer, and others). A wide, unproven catalogue damages trust faster than a narrow, solid one. Overlap (below) multiplies the problem.

**Customer and job.** An indie or mid-size game sound designer (solo or two-person audio team) who has about 20 recordings and a deadline. Job: *"Give me hundreds of believable, non-repeating assets, named and ready to import, without hand-building variation twice."* Secondary: trailer and film designers (Slumber, Hollow, Canopy, Cataclysm, Hallmark), dialogue editors (Exorcist, Herald, Leyline, Augur).

**Stop / simplify / combine**
- **Stop** adding plugins that restate an existing one with a new theme. Next release effort goes to export and to proving what exists.
- **Merge:** Upmix 7.1 into Canopy; Liturgy and Congregation into one choir plugin; Vessel and Shroom into one (grid as the advanced view); Quick Solo 7.1 into Downmix Check; Undercroft into Hollow as a "Catacomb" room; Matterize into Coven or Cataclysm.
- **Demote to a free "Curios" bundle** (marketing, not workflow): Mimic, Bonecrawl, Gauntlet, Grindstone, Penrose. They are fun and memorable but sit in the main catalogue and dilute the professional pitch.
- **Deprioritize:** more crowd or voice novelty (Tongues, Gnomicide), ahead of the export layer.

---

## 2. Product architecture (by job)

| Group (user job) | Plugins | Entry point | Overlap / confusion | Action |
|---|---|---|---|---|
| **A. Make a creature or character** | Lich, Beastiary, ONO, Masquerade, Warband, Aether, Goblin Gate, Liturgy, Congregation, Tongues, Gnomicide, Sir Longbody | **Lich** (speak, hear a monster, 12 presets) | Aether vs Goblin Gate vs Sir Longbody (three time/pitch tools, no guidance); Warband vs Beastiary vs Gnomicide (all "one voice to many"); Liturgy vs Congregation (both choirs) | Merge choirs; one-page "Which crowd tool?" chooser; keep Gnomicide as a Curio |
| **B. Voice and dialogue prep** | Exorcist, Herald, Leyline, Apothecary (Track), Revenant, Dwindling, Shellshock | **Exorcist** (clean) | Herald vs Leyline (both levelers: Leyline is the simple one) | Make Leyline the "Simple" mode of Herald, or hide Herald's performance model behind Advanced |
| **C. Build a world / ambience** | Slumber, Augur, Siegecraft, Legion, Atlas, Ouroboros, Conflux, (Tempest idea) | **Slumber** | Slumber vs Augur vs Ouroboros (all "never loops"); Legion vs Siegecraft (both crowd/battle) | Single page: *Ouroboros = make a loop; Slumber = grow a bed; Augur = fill room-tone gaps* |
| **D. Action, combat, foley** | Coven, Conjure, Reaver, Quarrel, Plate, Wayfarer, Loot, Castbound, Fracture, Tumbler, Bramble, Bell of Silence, Changeling, Corruption, Matterize | **Coven** for hits; **Wayfarer** for foley | Coven vs Conjure (layers vs instrument); Changeling vs every plugin with its own variation; Matterize vs Cataclysm vs Temper | Changeling = the universal variation button (see kit "Variants"); Matterize into Coven |
| **E. Place sound in space** | Masonry, Hollow, Atlas, Farcall, Undercroft, Pan71, Portal, Canopy, Upmix 7.1, Orbit, Rift | **Portal** (direction, distance) for placement; **Hollow** for reverb | Pan71 vs Portal (both pan on a ring); Masonry/Hollow/Atlas (three rooms) | Pan71 into Portal ("Ring" mode); a "Rooms" landing page: *Hollow = a tail, Masonry = a box, Atlas = a house* |
| **F. Shape, clean, finalize** | Vessel, Shroom, Aeolus, Sieve, Temper, Cataclysm, Apothecary, Loudmark, Hallmark, Rift | **Vessel** (tone), **Loudmark** (level) | Four EQ/compressor/shaper tools (Vessel, Shroom, Aeolus, Temper) plus Sieve | Rename by task, not tool: *Tone, Dynamic EQ, Split, Clean* |
| **G. Time, loops, modulation** | Ouroboros, Sir Longbody, Goblin Gate, Puppeteer, Grindstone, Penrose | **Ouroboros** | Puppeteer is a controller, not an effect; users will not find it here | Put Puppeteer in "Control" with Conflux |
| **H. Prepare for implementation** | Scribe, Hallmark, Loudmark, Downmix Check, Quick Solo 7.1 | **none today** | The group exists only as scattered utilities | **Build Reliquary** (section 7) |
| **Curios (free)** | Mimic, Bonecrawl, Gauntlet, Grindstone, Penrose | any | none | Free, no support promise, one page |

---

## 3. Plugin-by-plugin review

Clarity is /10 for the one-line description alone. "First action" is what a new user should be able to do in 30 seconds. "Overlap" says why it should exist.

### A. Creature and character

| Plugin | Core job | Clarity | Strength | Weakness | UI recommendation | Workflow recommendation | Overlap / differentiation |
|---|---|---|---|---|---|---|---|
| Aether | Shift pitch and formant without stretching | 8 | Clear job; engine rewritten and tested | No latency or quality statement in the line; "formant" scares newcomers | Show Pitch and Formant first, Weight / Punch / Focus behind "Low End"; pitch trace + formant curve | First action: play voice, drag Pitch. Presets: Child, Giant, Imp, Robot | Masquerade uses it; Goblin Gate is the tape version |
| Beastiary | One growl to a pack up to 32 | 8 | Memorable | "Up to 32" implies density, not variety; unclear if output is separate files | Pack-size knob + spread bars (pitch/time/timbre) per creature; "Render N" button | First action: drop growl, press Summon. Export each creature as a file | Warband (voices) vs Beastiary (animals): say so |
| Lich | Voice to one of 12 creatures | 9 | Best entry point; instant payoff | Twelve is a menu, not a path | Big creature picker with a sound-picture each; 3 dials (Size, Rasp, Space); hide the rest | First action: choose Ghoul, speak. Add "Make 8 variants" | Overlaps ONO only superficially (ONO synthesises) |
| ONO | Synth roars, grunts, snarls and breaths | 6 | Generative: needs no source | "A ring of ten speakers" is an implementation detail, not a benefit | Show a sound-type grid (Roar / Grunt / Snarl / Breath); intensity and size as the two big controls | First action: pick Roar, click Play. Needs batch export | vs Lich: ONO makes, Lich transforms |
| Masquerade | One voice line to many character variants | 8 | Strong for NPC barks | "Takes" is jargon; formant limit (about an octave) not stated; unproven on real voice | Variant strip: N cards, each with age/size/mood glyphs; compare button | First action: drop line, set Takes 8. Export named takes (voice_01..08) | vs Warband (crowd in one file) |
| Warband | One performance to an army | 7 | Distinct voices (pitch, timing, grit) | Easy to confuse with Legion (marching) | A "ranks" display: dots with voice IDs; Size and Tightness only on top | Output is one mix; add "Export stems/individuals" | Legion = footsteps and gear; Warband = shouts |
| Tongues | Voice to game-people chatter in a chosen language | 6 | Useful for crowds and tavern fill | Gimmick risk; "language you pick" promises more than it can deliver (not speech) | Language as a card strip with a sample button | Add "Fill N seconds" and export | Alone in its niche; Curio candidate |
| Liturgy | Voice to cold synthetic choir / machine priest | 7 | Distinct sound | Two choirs (Liturgy and Congregation) | Merge: a "Hooded / Machine" switch | Key and scale presets | Merge with Congregation |
| Gnomicide | Crowd of tiny gnomes from your sound | 5 | Comic, memorable | Novelty | Single big "Size / Count" dial | Treat as a Curio | Warband with an extreme pitch preset |
| Congregation | Hooded believers singing in a key and scale | 7 | Musical use for trailers | Needs key/scale input users may not have | Keyboard strip; "Detect key" | Follow host key if available | Merge with Liturgy |
| Exorcist | Clean dialogue of hum, hiss, clicks, breaths | 9 | Name and line both clear; concrete verdict rules | "Exorcist" as a *cleaner* is a clever but searchable-as-film name | One big button "Listen" then a list of findings with toggles; before/after | First action: Listen on a take; apply. Batch a folder | vs Apothecary Track (broader) |
| Herald | Level dialogue recordings (distance, different days) | 7 | Right problem | "Not the acting" is a negative definition | Show a take-by-take level strip and a target; Advanced: performance model | First action: drop a scene, press Match. Export a verdict report | Leyline is the simple version: fold into Herald "Simple" |
| Leyline | Simple look-ahead voice leveler | 7 | Four controls | Looks like Herald without the pitch | Level / Strength / Range / Speed with a before/after trace | Add "Latency" readout | Merge into Herald's simple page or position as "quick" |
| Revenant | Reverse the first reverb so it builds into the voice | 6 | Distinct effect | Render vs Live mode is a hidden trap (latency, "stops in the middle") | Two big tabs: *Render once* vs *Live (adds latency)* with the latency in ms visible | First action: pick Render, ARM, play | Alone |
| Dwindling | Radio, signal or machine losing power | 8 | Health or a Course is a strong model | Name does not say "radio" or "machine" | Health slider as the hero; dropouts and grit under "Failures" | Export the whole course (already planned) | Corruption (generic damage) |

### B. Sound-effect makers

| Plugin | Core job | Clarity | Strength | Weakness | UI recommendation | Workflow recommendation | Overlap / differentiation |
|---|---|---|---|---|---|---|---|
| Castbound | Spell effect from one sound | 7 | Direct promise | "Spell" implies one genre | Stages bar: Charge / Cast / Impact / Tail | First action: drop sound, pick Fire | vs Conjure presets |
| Coven | Layer-stack for hits (impact, body, tail, air, sub) | 8 | Best "designer" concept; verdict rules | "Coordinator" is jargon | Vertical layer stack with per-layer waveform and a combined meter; Advanced: alignment | Export layers as stems and the sum; add "Variants" | Entry for combat; Matterize merges here |
| Conjure | Instrument for SFX (hit, pickup, door, explosion) | 7 | Playable, MIDI | Competes with Coven | Pad grid + a Sound card; the rack behind "Edit" | First action: press a pad. Export pad as a numbered set | vs Coven: Conjure plays, Coven stacks |
| Loot | Pickup and reward sounds by Kind and Rarity | 9 | Clear grid (Kind x Rarity) | Rare use case | Kind and Rarity as two row/column pickers | Export a ladder of all rarities (missing) | Alone |
| Reaver | Whooshes, swings, fly-bys from your sound | 8 | Concrete | Overlaps Quarrel's projectiles | Path/curve view with speed; Momentum under Advanced | Export 8 swings of one weapon | Quarrel = things that fly *away*; Reaver = swung or passing |
| Quarrel | Things that fly (arrows, bolts, bullets, spells) | 8 | Physical models | Spells overlap Castbound | Trajectory preview; Impact surface picker | First action: pick Arrow, Wood | Armament idea would call it |
| Plate | What a character wears and carries | 8 | Clear | "Plate" suggests armour only | Gear checklist with a body diagram (head/torso/legs) | Export a movement cycle | Armament would call it; Wayfarer feet |
| Wayfarer | Footsteps by surface, footwear, movement | 9 | Strongest foley entry | None big | Surface and shoe pickers first; speed and weight; step timeline | First action: pick Gravel + Boots, press Walk. Export a set of N | Plate for gear |
| Bramble | Sound of a bush, triggered by a track | 5 | Specific | Name hides it; narrow | Rename "Bush Foley" or fold into Wayfarer's props | Trigger from a sidechain | Wayfarer foley |
| Bell of Silence | Swallows the wearer's foley | 6 | Concept is neat | Opposite of other tools (subtractive) | Single Silence switch plus a bell | Use on a foley bus | Alone, but close to a gate |
| Tumbler | Mechanism from your recordings (locks, springs) | 7 | Unique memory model | Needs recordings; "Tumbler" is vague | Mechanism picker; slot rack; Operate button | First action: drop 3 sounds, press Operate | Alone |
| Fracture | Impact that remembers every hit | 8 | Strong state idea | Needs a pattern of hits to show value | Damage grid + a hit counter; Export whole to shattered | First action: hit, hit, hit | Coven/Quarrel feed it |
| Matterize | Heavier hits in three bands | 6 | Fast | Overlaps Cataclysm/Temper | Three vertical sliders and a meter | Fold into Coven Body layer | Merge |
| Changeling | Each hit comes out a little different | 8 | Universal need | Not obvious it works with other plugins | Make it the **kit-wide "Variants" button**; stand-alone stays a trigger-based tool | N variations + export | Replaces ad-hoc randomisation |
| Legion | Marching soldiers around you | 7 | Spatial | Gear window (second Hand) is heavy | ARMY / CAMPAIGN as two tabs; Bring in folder pick | Export loop-ready bed | Siegecraft battle |
| Siegecraft | Your recordings to a never-repeating battle | 7 | Strong promise | Large scope; Haze, Murmur unseen | "Intensity" + "Distance"; seed | Export a battle bed + stems | vs Legion |

### C. Space, rooms, surround

| Plugin | Core job | Clarity | Strength | Weakness | UI recommendation | Workflow recommendation | Overlap / differentiation |
|---|---|---|---|---|---|---|---|
| Masonry | Box room with walls, source and listener | 7 | Physical | Needs spatial literacy | 3D box with draggable source and listener; materials as swatches | Link live to Atlas/Hollow (done) | Hollow is the tail only |
| Hollow | Surround reverb tail from size and materials | 8 | Clear | Metallic issue open | Size and Material as hero; decay curve drawn | First action: pick a room preset | Masonry/Atlas |
| Atlas | World of rooms, doors, sources, listener | 7 | Most game-like; unique | Large UI, unbuilt | Map first; selection panel; walk path timeline | Export a walkthrough render + per-door audio | Do not merge |
| Farcall | Far away, round a corner, under a lake | 8 | Concrete scenarios | Three effects in one | Scenario cards; Distance and Material as main | Export steps at 10 m, 50 m, 200 m | Leviathan retired |
| Undercroft | Vast dim catacomb | 7 | Atmosphere | A preset in disguise | Merge into Hollow as "Catacomb" | — | Merge |
| Pan71 | Mono/stereo on a 7.1 ring by angle/distance | 8 | Simple | Same as Portal | Merge into Portal's Ring mode | — | Merge |
| Portal | 3D panner with direction, height, distance, Doppler, gate | 8 | Complete | Uses a gate (confusing) | 3D sphere view + Distance; gate as Advanced | Export automation as a path | Pan71 merges |
| Upmix 7.1 | Stereo or mono over 7.1 | 7 | Works | Canopy does it live and better | Retire into Canopy | — | Merge |
| Canopy | Live stereo/quad to 5.1/7.1 | 8 | Film and games | Needs speaker view | Eight speaker lights, three dials: Centre, Ambience, Room | Preview vs Downmix Check | Keep |
| Downmix Check | What 7.1 becomes on smaller systems | 9 | Clear utility | Tiny | Absorb Quick Solo as a tab | Add loudness per layout | Merge with Quick Solo |
| Quick Solo 7.1 | Solo each speaker | 8 | One-click | Too small as product | Merge | — | Merge |
| Rift | Width tool with phase scope | 7 | Eight-band width | Unclear to beginners | Scope + a Mono Check button | Use on bus | Alone |
| Orbit | First-order ambisonics | 6 | Future-proof | Users rarely know ambisonics; unbuilt | Wizard: *Encode, Place, Rotate, Decode* | Export ambisonic file for Unity/Unreal (AmbiX) | Alone |
| Leviathan | (Retired) | — | — | Listed but retired | Remove from lineup | — | Remove |

### D. Tone, dynamics, cleanup

| Plugin | Core job | Clarity | Strength | Weakness | UI recommendation | Workflow recommendation | Overlap / differentiation |
|---|---|---|---|---|---|---|---|
| Vessel | EQ + compressor + shaper in one window | 6 | Fast | Three tools = vague promise | Put Tone / Dynamics / Punch as three big knobs; liquid view only as a skin | Presets by source (kick, voice, impact) | Shroom twin; merge |
| Shroom | Same, as an 8 band x 3 phase grid | 6 | The grid is clever | Hard to read at first | Make it Vessel's "Grid" advanced view | Presets | Merge |
| Aeolus | Ten-band shaper changing with loudness | 7 | Unique (dynamic) | Name hides it | Rename "Dynamic Tone"; Calm / Gale as two curves on one graph | Distance presets (done) | Alone |
| Sieve | Live cleaner on 24 bands and narrow spots | 6 | Surgical | Overlaps Vessel at high focus | Spectrum with auto marks; one Strength knob | — | Keep; reposition as "Clean" |
| Apothecary | Mix-bus or per-track doctor | 7 | Two modes | The mode picker on first load | Two big cards: Bus / Track; Listen and Set with reasons | Report file | Alone |
| Temper | Splits a sound into streams (transient, freq, loud, harmonic) | 8 | Spectral Suite idea; stem export | Not an effect; users may expect processing | Four split cards, gain/pan/mute/solo per stream | Export all streams | Alone |
| Behemoth | (Retired) | — | — | Listed but retired | Remove | — | Remove |
| Cataclysm | Bass/sub under a sound, follows level and pitch | 8 | Strong | Many controls; no oversampling | Type, Sub level, Slam as top; rest hidden | Hit-length presets | Matterize merges here |
| Loudmark | Loudness meter and matcher | 8 | Needed | Competes with free meters | Target presets (-14, -16, -23 LUFS); true peak | Share target with Hallmark | Hallmark finalises |
| Corruption | Ruin a sound on purpose | 8 | One dial | Needs "what changed" view | Dial plus a "damage" meter | Export a ladder (clean to cursed) | Alone |

### E. Time, loops, modulation, utility

| Plugin | Core job | Clarity | Strength | Weakness | UI recommendation | Workflow recommendation | Overlap / differentiation |
|---|---|---|---|---|---|---|---|
| Goblin Gate | Tape-style pitch with speed | 5 | Characterful | Name hides it | Rename "Goblin Gate (Tape Pitch)" | — | Aether |
| Sir Longbody | Change length, keep pitch | 6 | Clear job | Name hides it | Show a length ratio and quality mode | — | Alone |
| Ouroboros | Seamless loop from any sound | 9 | Clear | Needs loop point export | Waveform with loop seam crossfade; export | **Write loop points (smpl chunk)** | Slumber grows beds |
| Grindstone | Scrubber with a flame playhead | 3 | Beauty | No job | Curio | — | — |
| Penrose | Shepard tone | 4 | Niche | Rare use | Curio | — | — |
| Slumber | Long slow ambience bed from any sound | 8 | Strong | Complex (V WHORL, gear) | Hero: Bed, Density, Movement; Whorl behind a tab | Seed + export | Augur differs |
| Augur | Learns an ambience; never-looping version / fills room-tone gaps | 6 | Real dialogue need | Description changed over versions (2.0 is a room-tone filler) | Pick one description; show "learned" status | Batch gap filling | Slumber |
| Conflux | Modular ring of effects (Invocations) | 6 | Power-user host | Overlaps everything | Keep for advanced; entry via presets | Link to Puppeteer | Alone |
| Puppeteer | Modulator with 25 sources linked to other plugins | 6 | Unique | Hard to explain | Wizard: *Pick plugin, pick parameter, pick source*; scope per source | Reaper separate-process test; persist links | Alone |
| Scribe | UCS-name your SFX files | 8 | Real standard | Standalone only | Embed into the export layer | Fed by Reliquary | Becomes part of Reliquary |

### F. Plays like a game, and not yet on the site

| Plugin | Core job | Clarity | Strength | Weakness | UI recommendation | Workflow recommendation | Overlap / differentiation |
|---|---|---|---|---|---|---|---|
| Mimic | Open a chest; the item becomes the effect | 6 | Delightful | Not a workflow | Curio | — | Loot |
| Bonecrawl | Cultist fights monsters from your track | 4 | Fun | Not a workflow | Curio | — | — |
| Gauntlet | Hits to four lanes of a highway | 5 | Hit-finding is useful | Mixed with game metaphor | Strip the game; keep "Find hits" as a tool in Temper | — | Temper |
| Shellshock | What the world sounds like to a hurt listener | 9 | Instantly clear | Unbuilt, unheard | Five states as cards; severity dial | Export state loops for game states | Alone |

---

## 4. UI/UX design system

Builds on `docs/design-system` and the kit; these are additions and rules, not a restyle.

**Layout model.** Every window has the same five zones in the same places:
1. **Source** (top-left): input meter and, where relevant, ARM / drop file.
2. **Plate** (centre): the one visual that shows what the plugin is doing (see "Show it live").
3. **Cards or dials** (row under the plate): the 3 to 5 controls that matter.
4. **Output** (right): level, Match, Export.
5. **Drawer** (gear): everything else.

Rule: **no more than 5 controls visible per card page and 12 on the main window.** The Hand layouts already do this; apply it to Conflux, Cataclysm and Atlas.

**Complexity without fear.** Three modes per plugin, remembered per user: **Simple** (3 dials + presets), **Standard** (Hand), **Full** (drawer open). First open is always Simple. Label with words, not icons.

**Control choice.** Knob: continuous values the ear judges (Level, Size). Slider: ranges and lists of on/off rows (already in Rite drawers). Buttons: states and actions (Arm, Render, Export). Dropdown: more than 6 named options only; otherwise **cards** with a picture. XY pad: only paired values that move together (Pan and Distance, Size and Damping). Table: matrices (Shroom, Atlas doors). Graph: anything with a curve (decay, EQ, velocity). Timeline: only for time-ordered data (Atlas path, Revenant render).

**Signal flow.** One thin line along the bottom of every plate: *In → [stage] → [stage] → Out*, each stage clickable and lit when active. For multi-stage plugins (Coven, Conflux, Cataclysm, Conjure) it doubles as the navigation.

**Randomization made understandable.**
- Always show **Seed** and **Variants** together as a pair; "Seed 14 of 8" ... a "dice" button changes the seed and never the parameters.
- Show a **ghost range ring** on any dial that is randomised (the ± spread), so users see the width of variation.
- A **Variant strip** (N dots; click to audition, lock one, number = seed) in every plugin that varies.
- A **Similarity badge** ("Variants are 78% different") computed from the render; warns when set too tight.
- Promise: *same seed gives the same sound* (already tested); say it in the UI tooltip.

**Show what it does, in real time.** The plate always carries: an input/output pair of meters, one activity strip (gain reduction, band activity, pitch trace, source position) and a "before / after" toggle on a hold key. No plugin without an activity view.

**Presets, A/B, undo, bypass, automation.**
- Presets: grouped by *what they do* ("Giant", "Wet stone", "Hurt") not by author; a search box; the last 10 used; a star for favourites; presets store Seed and Variants.
- A/B: kit-wide (Temper and Aeolus have it): two slots, one copy button, one swap key.
- Undo/redo: JUCE `UndoManager` across parameter changes, Cmd/Ctrl+Z inside the window, and a small history list. Randomise is one undo step.
- Bypass: click-free (about 10 ms cross-fade) and mirrored to the host bypass, both for the plugin and for state-based plugins (Fracture, Tumbler).
- Automation: expose descriptive names with units ("Pitch (st)", not "P1"); stable IDs (Puppeteer depends on them); do not automate mode switches that cause latency changes (Revenant Render/Live).

**Accessibility.**
- Contrast: body text at least 4.5:1 and controls at least 3:1 against the card; check Slumber's red-on-black and any gold-on-brown card first.
- Colour independence: every state has a shape or label as well (active = ring + filled dot; warning = triangle + text).
- Text: `kTextScale` 1.10 stays; add a user "Text size" (100/115/130%).
- Keyboard: Tab order follows the five zones; arrow keys step a dial, Shift fine, Home resets; Enter on a card selects it.
- Screen reader: JUCE accessibility handlers for sliders and buttons with a name, value and unit; the plate announces a one-line status ("Pitch -5 semitones, 8 variants").
- Reduce motion: a switch for `SkAnim` (the animations are strong in Cataclysm at 2.0).

**Scaling and small laptops.** Windows open at 900 x 624 times 1.15 = about 1035 x 718 px. On a 1366 x 768 laptop, or a 1080p screen at 125 to 150% scaling (effective 1280 x 720 to 1440 x 810), that clips once the DAW's own chrome is counted. Offer scale steps 85 / 100 / 115 / 130 (corner drag snaps to a step), default 100 on screens under 900 px high, and a **Compact** layout: plate + one card + drawer, no pictures. Test at 1280 x 720.

**Dark fantasy without losing clarity.** Keep: dark cards, gold rules, runes as *decoration at the corners only*. Never put a control inside an illustration, and never rely on texture for state. Set one rule: **words for functions, art for mood.** A control's label should read plainly with the art removed.

---

## 5. Workflow maps

### 5.1 Creature vocal pipeline (one growl to a pack)

**Today (assumed):**
1. Record or import the growl, trim in the DAW.
2. Exorcist: clean breaths and hiss (optional).
3. Lich or Aether: pitch/size to the creature.
4. Beastiary: spread to a pack.
5. Hollow / Farcall: room and distance.
6. Cataclysm: sub on the large ones.
7. Loudmark: match levels.
8. Render each creature by hand (renders, or exports where a plugin has an export).
9. Scribe: name files.
10. In Wwise/FMOD: import, build a random container, set pitch/volume randomization, loops, attenuation, by hand.

**Friction:** steps 8 to 10 are all manual; no seed or settings travel with the files, so a rebuild next month means redoing step 3 to 7 by ear; random-container variation is rebuilt in the middleware even though the plugin has already varied it.

**Ideal (minimal):**
1. Drop growl into a **Creature chain template** (Exorcist, Lich, Beastiary, Hollow, Hallmark).
2. Set Pack 16, Variants 3 per creature, pick room.
3. **Render with Reliquary**: 48 files named `CRE_Ghoul_Growl_Attack_01..48.wav`, -16 LUFS, peak -1 dBFS.
4. Open the generated Wwise import file or FMOD script: events, random containers per creature (no-repeat 8), volume/pitch randomization set from the recipe.

**Export:** audio (24-bit, 48 kHz, mono for 3D-positioned, stereo for UI/music), UCS names, a `manifest.json` (plugin chain, versions, seeds, variant roles), a CSV for Wwise import, loop flags (none for growls), randomisation settings as *suggested* container values, and a note of which variants are "attack", "pain", "idle".

### 5.2 Combat impact pipeline

**Today:**
1. Record or pick one hit.
2. Coven: build layers (impact, body, tail, air, sub); Matterize/Cataclysm for weight.
3. Quarrel / Fracture / Plate / Reaver for weapon, damage, gear, swing.
4. Changeling: variation.
5. Masonry/Hollow: room.
6. Render per surface (stone, wood, flesh, metal) and per strength (light, heavy, finisher).
7. Name and import; build switches (surface) and RTPCs (strength) in Wwise.

**Friction:** surface, strength and damage are *states* in the plugins but become *folders* in the engine; the mapping is hand-typed. Fracture's "whole to shattered" ladder has no step names. Changeling randomises, but the number of variants isn't recorded.

**Ideal:**
1. Coven stack with a **Matrix** (rows: Surface, columns: Strength).
2. One click renders the whole matrix: `IMP_Sword_Stone_Heavy_03.wav`.
3. Reliquary writes a **Switch map** (Surface = stone/wood/flesh/metal; RTPC Strength 0 to 100) and an event per attack type with a Random container per cell.
4. Tail layer is exported separately (a shared reverb tail, so rooms are applied in-engine).

**Export:** layers or sum (choose), naming by UCS, `manifest.json` with Surface and Strength axes, switch/RTPC suggestions, and a loudness table per cell.

### 5.3 Game-ready ambience

**Today:**
1. Field recording (stereo or 5.1).
2. Exorcist/Augur: remove events, fill room tone.
3. Slumber: grow a bed (seed, density, movement).
4. Ouroboros: seamless loop of a stem.
5. Atlas/Hollow: per-room beds with doors.
6. Canopy: upmix for a 5.1/7.1 bed.
7. Loudmark/Hallmark: check.
8. Export beds and loops; build a blend container (day/night, weather) by hand.

**Friction:** three never-looping tools use different export panels; loop points aren't embedded; ambience layers have no state map (Day/Night/Intensity).

**Ideal:**
1. Slumber (or Tempest later) renders **N-minute beds** *and* **loop-ready short stems** at three intensities.
2. Reliquary embeds **loop points** (smpl chunk), names them `AMB_Forest_Day_Low_Loop.wav`, and writes a **Blend map** (Intensity 0 to 100, with crossfade ranges).
3. Surround bed as one multichannel WAV or as 4 stereo stems.

**Export:** WAVs with loop markers, 48 kHz, a manifest with seed and length, blend container suggestion (RTPC Intensity, crossfade points), and a loudness report per layer.

---

## 6. Game implementation gap

**Current state.** The suite designs variation, then drops it at the file system. Scribe names files; a few plugins export; Hallmark guards loudness; no plugin knows about events, switches, RTPCs or containers. The user rebuilds randomisation in the middleware, so the work happens twice.

**What the middleware needs from a handoff**

| Need | Wwise | FMOD | Unreal | Unity |
|---|---|---|---|---|
| Files | WAV, named | WAV, named | WAV, named; SoundWave | WAV/OGG |
| Random variation | Random/Sequence container | Multi-instrument with randomization | MetaSounds random node / SoundCue | Script or ScriptableObject |
| States | Switches/States | Parameters (labelled) | MetaSounds inputs | Parameters / Snapshots |
| Continuous | RTPC curves | Continuous parameter | Float input | Mixer exposed param |
| Loops | smpl chunk / loop flag | loop region | loop flag | loop flag |
| Import path | WAAPI / tab-delimited import | Studio JavaScript scripting | Python import | Editor script |

(I have not checked each API against current docs; check before building. Wwise tab-delimited import and WAAPI, and FMOD Studio's scripting API, are the two routes I would verify first.)

**Recommendation: phased, no runtime.**

| Phase | What | Scope |
|---|---|---|
| 1 (now) | **Metadata and naming layer**: shared Export in the kit writes UCS names (via Scribe), loop points (smpl chunk), BWF/iXML metadata and a `manifest.json` (recipe: plugin, version, seed, parameters, role, axes) | Small; in the kit |
| 2 (next) | **Reliquary** standalone: loads a folder + manifest, batch re-renders seeds, applies Hallmark rules, and writes **Wwise tab-delimited import + WAAPI script** and **FMOD Studio script** that create events and random containers | Medium |
| 3 (later) | Unreal Python and Unity editor importers that read the manifest and create assets and parameters | Medium; ship as scripts, not an SDK |
| Never (for now) | A custom middleware plugin or runtime library; it adds support burden for a small team | — |

A **plugin-side "game-ready event"** is the right *concept* but not a separate product: an Event is just a manifest entry (name, variants, switches, RTPCs, loop). Every kit plugin gets an "Event" field in its Export drawer.

**Realistic caveat.** Wwise and FMOD randomization settings are *suggestions* derived from the recipe (pitch range, volume range, no-repeat count). The first release should generate a clean skeleton that a designer adjusts, not a finished project.

---

## 7. Missing products and major features

| # | Name | One-line | Problem | Why it matters | Core UI | MVP | Connects to | Priority |
|---|---|---|---|---|---|---|---|---|
| 1 | **Reliquary** | Gathers what you made, names it, seals it, and hands it to the engine. | Variation is rebuilt by hand in the middleware | Closes the biggest workflow gap; turns plugins into a pipeline | Three columns: *Gather* (folder or session render), *Seal* (names, loudness, loops), *Hand off* (Wwise / FMOD / Unreal / Unity) with a preview tree of events | Folder in, UCS names + loudness + loop points + manifest.json + Wwise CSV out | Scribe, Loudmark, Hallmark, all plugins | **Now (MVP), next (full)** |
| 2 | **Variants (kit feature, with Changeling)** | One button on every plugin: render N different takes, repeatable by seed. | Each plugin has its own randomise; none records it | Makes "never repeats" provable and exportable | Variant strip + Seed + similarity badge | Strip in Coven, Wayfarer, Beastiary, Plate, Reaver, Quarrel | All | **Now** |
| 3 | **Rituals (template packs)** | Starter tracks for a creature, an impact and an ambience. | New users face 85 plugins | Fixes entry-point and discoverability cheaply | Not a plugin: REAPER/Ableton templates + a one-page recipe each | Three templates and three PDFs | Lich, Beastiary, Coven, Slumber, Reliquary | **Now** |
| 4 | **Scrying Glass** | Plays your variants the way the game will, and tells you which sound alike. | You cannot hear repetition until it is in the game | Differentiator: "tested for repetition" | Grid of variants, a similarity heat map, a "play in random order for 2 minutes" button | Compare N files, show similarity and suggest which to drop | Variants, Reliquary | Next |
| 5 | **Codex (hub)** | Choose a goal and open the right tools. | Catalogue size and overlap | Customer understanding | Goal cards ("make a creature pack") linking to presets and templates; last-used | Launcher with the group tree from section 2 | All | Next |
| 6 | **Tempest** (your idea) | Weather from your own recordings that rises and breaks. | Weather bed gap (rain, wind, thunder) | Fills an ambience gap, builds on Slumber | Storm arc timeline + Intensity + surface picker | Slumber engine + Intensity curve + rain-on-surface | Slumber, Atlas, Puppeteer | Next (after Reliquary MVP) |
| 7 | **Armament** (your idea) | The whole life of a weapon: draw, swing, parry, drop, sheathe. | Combat foley is many small pieces | Strong game fit; needs Variants and Reliquary first | State grid (state x material) | Coordinator over Reaver, Quarrel, Plate | Coven, Reaver, Quarrel, Plate | Later |
| 8 | **Platform targets (Hallmark feature)** | Loudness and format profiles for console, mobile, film. | Specs differ; mistakes at delivery | Cheap, expected | Preset list per target | Profiles in Hallmark/Loudmark | Hallmark, Reliquary | Now (small) |
| 9 | **Puppeteer to RTPC export** | Writes your modulation curves as middleware parameter curves. | RTPC curves are redrawn by hand | Differentiator | "Export as RTPC" on a source | Curves as CSV for Wwise | Puppeteer, Reliquary | Later |

I deliberately do **not** propose another voice/crowd/foley novelty plugin; the catalogue needs a pipeline more than another module.

---

## 8. Naming and copy

**Rules.** Keep the fantasy name; add a plain **subtitle** everywhere (DAW list, website, window header): *Aether (Pitch and Formant)*. Add a common vendor prefix so the plugins sort together in a DAW list: **"Summoner Aether"**. Always write the benefit, then the method.

**Flagged names and lines** (the rest are clear enough):

| Plugin | Issue | Revised line |
|---|---|---|
| Aether | Fine; add subtitle | "Change the pitch and character of any voice or sound without changing its length." |
| Goblin Gate | Name hides function | "Tape-style pitch: speed and pitch move together, up or down." |
| Sir Longbody | Name hides function | "Stretch or shorten a sound without changing its pitch." |
| ONO | Description leaks internals | "Generates creature roars, grunts, snarls and breaths; no source needed." |
| Tongues | Overpromises | "Turns a voice into the murmur of a game's people; babble, not words." |
| Gnomicide | Name implies violence | Rename "Gnomery" or keep as a Curio; "A crowd of tiny voices made from your own sound." |
| Congregation + Liturgy | Duplicate | Merge as **Liturgy**: "A choir from your voice: hooded and singing, or cold and machine." |
| Herald / Leyline | Two levelers | "Herald: evens out dialogue recorded at different distances and days. Leyline: a quick look-ahead leveler." |
| Revenant | Hidden trap | "Plays a phrase's first reverb backwards so it swells into the voice; Render or Live mode." |
| Dwindling | Vague | "A radio, signal or machine losing power, from clear to dead." |
| Castbound | Genre-locked | "Builds a magic effect (charge, cast, impact, tail) from one of your sounds." |
| Bramble | Hidden | Rename "Brush (Bush Foley)": "The rustle of a bush when the track triggers it." |
| Bell of Silence | Subtractive | "Silences a wearer's footsteps, cloth and steel." |
| Tumbler | Vague | "A lock or mechanism built from your recordings." |
| Matterize | Jargon | Merge into Coven as "Body" |
| Vessel / Shroom | Same job | One plugin: "Tone, squeeze and punch in one window; grid view for exact work." |
| Aeolus | Hidden | "Aeolus (Dynamic Tone): an EQ whose curve changes with how loud the sound is." |
| Sieve | Vague | "Sieve (Clean): finds and removes narrow trouble spots as it plays." |
| Temper | Name suggests tempering | "Temper (Split): splits a sound into transient, tone, loudness or harmonic streams." |
| Grindstone, Penrose | No job | Curios: "A scrubber with a flame." / "A tone that climbs forever." |
| Mimic, Bonecrawl, Gauntlet | Games, not tools | Curios |
| Scribe | OK | "Names sound-effect files in the Universal Category System." |
| Pan71 | Merge | Portal "Ring" mode |
| Upmix 7.1 | Merge | Canopy |
| Quick Solo 7.1 | Merge | Downmix Check "Solo" tab |
| Atlas | Fine; searchable? | "A small world of rooms, doors and a listener, rendered like a game engine." |

---

## 9. 12-month roadmap

### Phase 1 (months 0 to 3): clarify and strengthen

- **Product:** retire/merge per section 2 (Upmix 7.1 into Canopy, Liturgy/Congregation, Pan71 into Portal, Quick Solo into Downmix Check, Matterize into Coven); fix the site lineup (Behemoth, Leviathan).
- **UI:** scale steps and Compact layout; Simple mode; ghost range ring and Variant strip in Coven, Wayfarer, Beastiary.
- **Workflow:** kit Export drawer with UCS names, loop points, manifest.json; Hallmark platform targets.
- **Docs and marketing:** "Which tool?" chooser for each group; the three Rituals templates; first-use video per entry point (Lich, Coven, Slumber).
- **Outcome:** a new user makes and exports a named, non-repeating set in under 10 minutes.
- **Metric:** time to first export (five testers on 1280 x 720 laptops); share of exports with a manifest.
- **Risk:** uncompiled plugins break the first build; fix and audition before adding anything.

### Phase 2 (months 3 to 6): connect and differentiate

- **Product:** Reliquary MVP with Wwise import and FMOD scripts; Scrying Glass; Tempest MVP.
- **UI:** A/B and undo kit-wide; accessible keyboard order; Codex launcher.
- **Workflow:** Switch/RTPC suggestions from the manifest; Puppeteer RTPC export.
- **Docs and marketing:** one case study per workflow (creature, impact, ambience) with real exports.
- **Outcome:** a designer imports the full set into Wwise or FMOD with no hand-built containers.
- **Metric:** minutes from "render" to "playing in engine" (target under 15); share of users using Variants.
- **Risk:** middleware APIs change; keep scripts small and versioned.

### Phase 3 (months 6 to 12): expand into a platform

- **Product:** Unreal and Unity importers; Armament; Orbit and Shellshock polished after real auditions; Reliquary headless batch re-render.
- **UI:** screen-reader pass; theme options; Orbit wizard.
- **Workflow:** projects: one manifest per game, shared across the suite.
- **Docs and marketing:** a bundle (Creature, Combat, World) and a free Curios pack as the funnel.
- **Outcome:** the suite is the pipeline from recording to engine, not a bag of plugins.
- **Metric:** repeat use of Reliquary per project; bundle conversion if paid.
- **Risk:** scope; a small team cannot support four engine integrations. Ship scripts first.

---

## 10. Final recommendations

**Ten highest-impact changes (ranked)**
1. Build the export layer: UCS names, loop points, `manifest.json` in the kit.
2. Reliquary with Wwise and FMOD generators.
3. Kit-wide Variants (Seed, count, strip, similarity).
4. Merge or retire the overlaps (section 2) and fix the lineup.
5. Plain-language subtitles and a common "Summoner" prefix.
6. Three Rituals template tracks and "which tool?" pages.
7. Scale steps and a Compact layout for small screens.
8. Simple mode (3 dials) as the first-open state.
9. Audition and compile the unproven plugins before more are announced.
10. Move Mimic, Bonecrawl, Gauntlet, Grindstone and Penrose to a free Curios bundle.

**Five features most likely to reduce confusion:** Simple mode on first open; subtitles in names; Variant strip with seeds; signal-flow line on every plate; "Which tool?" goal cards in Codex.

**Five UI improvements for daily work:** Compact layout and scale steps; A/B with one swap key; one Undo history; hold-to-hear-before/after; preset search with tags and recents.

**Three products or integrations that raise the suite's value most:** Reliquary; Wwise/FMOD generators; Scrying Glass.

**If you only do five things**
1. Shared Export with names, loop points and manifest.
2. Variants in five key plugins.
3. Merge the overlaps and fix the lineup.
4. Three template tracks and a chooser page.
5. Compile and audition what already exists.
