# Batch III: Descent

The third batch of Summoner Kit plugins. **Descent** is its big brother, the
way Warband is for the first batch: the largest plugin of the batch, and the
one the others will follow. It opens in the Codex frame (pages on the left,
the Pit on the right, gem knobs under it) with a **Book III** ribbon.

## Descent - a roguelite where your chain is the effect
You are a cultist going down. Every **rite** you take is an effect in a
chain on your track, and it is also how you fight. The chain plays in order,
slot 1 first; what you hear is always the chain of the run (or of Sandbox),
stored as parameters, so renders and bounces match.

**The run.** Three acts of eight floors each, a branching map going down:
fights, elites, events, the **Black Market** (a demon's stall), **altars** and
a boss on the last floor.
- Act I, **The Catacombs**: goblins and skeletons (Goblin Cutpurse, Skeleton
  Archer, Goblin Shaman, Bone Rat Swarm, Rattling Skeleton; elites Grave
  Knight and Goblin Warchief; boss **The Goblin King**).
- Act II, **The Drowned Temple**: ghouls, skeleton mages, a troll and the
  first heroes (Village Priest, Squire; elites **Paladin** and Lich's Herald;
  boss **The Inquisitor**).
- Act III, **The Hall of Heroes**: Knight, Ranger, Cleric, Bard, Barbarian;
  elites Champion and Archmage; boss **The Chosen One**.

**The look** (1.1). The Pit is drawn like a pixel diorama: hand-made pixel
sprites for the cultist, every enemy (each of the 24 has its own), the
merchant and the altar, standing in pixel rooms (one for each act) lit like a
3D scene: the far wall and far floor out of focus, torches and braziers that
glow and flicker, light pools on the floor, soft shadows, embers, dust and
light shafts, a vignette and a colour grade. Windows, cards and buttons are
deep blue glass in a thin gilt frame. The room is plain C++
(`DescentPixels.h`, sprites in `DescentSprites.h`) and can be rendered
offline; a frame costs about 2 ms.

**Fights** play on the beat of your song (and keep time on their own at the
last tempo when the song is stopped). Every beat you strike; every family of
rites gives you something:
- Drive: power. Time: power and tempo (a heavy blow every four beats).
  Motion: a little of everything. Space: ward. Pitch: power and clarity.
  Filter: clarity (cuts armour and the damage you take). Dynamics: ward,
  power and clarity.
- Two rites of a family make that family 25% stronger, three make it 60%.
- Every enemy is weak to one family and resists another.
- **SACRIFICE**: when the charge is full, spend a tenth of your blood for
  four beats of double damage (and a little ward).
- Heroes **bless** you: a Blessing (Hiss, Wow, Mud, Crackle or Squash) lands
  in your chain, and you hear it, until you purge it at the Black Market or
  a mirror shatters it.

**Rewards.** After a fight: souls, and one of three rites (four with Bone
Dice). Hover a rite to **audition** it on your track before you take it.
Taking a rite you already have empowers it (levels I to III); a full chain
asks which rite to give up. Elites carry a relic; bosses offer a choice of
three relics, restore your blood and send you deeper.

**Relics** (20). Seven of them change the sound and are parameters too:
Profane Bell (echoes ring a fifth up), Drummer's Skull (drive follows your
track's hits), Blood Moon (moving rites lock to the beat), Iron Lung (glue at
the end of the chain), Black Sigil (slot 1 a quarter stronger), Choir of
Bones (the Fallen Choir an octave and a fifth up), Black Candle (blessings
half as loud). The others bend the game: Coin of Charon, Thorned Crown,
Sand of the Pit, Bone Dice, Leech Jar, Glass Eye, Ember Heart, Forbidden
Quill, Vampire Fang, Tome of Pacts, Goblin Ear Necklace, Shattered Halo,
Demon Contract.

**The rites** (33, plus 5 blessings), dark names over plain sounds:
- Drive: Ember Pact (tape drive), Rotting Fuzz, Bone Crusher (bitcrush),
  Twisted Fold (wavefolder), Fever (exciter).
- Time: Damned Echo (ping-pong, dotted 1/8), Grave Echo (dark tape echo),
  Chain Slap (slapback), Death Rattle (16th gate), Backward Prayer (reverse).
- Motion: Shudder (tremolo), Whispers (auto-pan), Seasick (vibrato), Wraith
  Wind (flanger), Phantasm (phaser).
- Space: Black Cathedral (hall), Crypt (dark room), Fallen Choir (shimmer),
  Twin Souls (chorus), The Void (widener).
- Pitch: Demon Voice (octave down), Imp Voice (octave up), Unholy Fifth,
  Possession (detune), Infernal Bells (ring mod).
- Filter: Bloodletting (low cut), Burial Shroud (low-pass), Ritual Sweep
  (resonant filter on the bar), Tongues (formant), Iron Maiden (comb).
- Dynamics: Strangle (compressor), Heartbeat (beat pump), Bone Snap
  (transient shaper).

**Death and insight.** Dying ends the run (the chain stays on your track).
Every run earns **insight** (floors, elites, bosses, escaping), kept on disk
across projects; it opens 16 more rites and 7 more relics (the UNLOCKS page).
**Daily Descent**: today's seed, the same map and rewards for everyone.
Difficulties: Initiate, Cultist, Arch-Heretic.

**Sandbox** (RUN page): build the chain freely (click a slot to choose a
rite, drag its bar for the amount, toggle the sound relics), your run waits.
Loading a preset, or automation changing the chain, puts you in Sandbox
rather than fighting the host; RESUME RUN brings the run's chain back.
**Bind the Build** saves the chain you hear as a preset of your own. The
factory presets are finished builds.

**Knobs**: Mix, Intensity (scales every rite), Tone (darker / brighter),
Width, Output. OUTPUT page: Ceiling and the listening settings.

**Balance**: tuned by simulating thousands of runs with a simple bot (on
Cultist it clears Act I most of the time, usually falls in Act II and wins
about one run in ten; a person who reads the weaknesses should do better).

## Code
- `Descent/Source/DescentDsp.h`: the chain (seven slots that can each hold
  any rite), the sound relics, Tone, Width, Mix, limiter, surround/binaural.
- `Descent/Source/DescentGame.h`: the run in plain C++ (map, fights, rewards,
  market, events, altars, relics, unlocks, saving), testable without JUCE.
- `Descent/Source/DescentEditor.*`: the Pit (every screen), the CHAIN,
  RELICS, RUN and UNLOCKS pages.
- Kit: `EditorSpec::book` ("BOOK III"), `Editor::custom()` for a plugin's own
  panels on a page, `Emblem::stairs`.
- CI: `.github/workflows/build-descent.yml` (manual only).

## Myconid - the fungal spore network
(Shown as MYCONID; the plugin and its files are named Myconid. 1.2.0.)

Your sound is eaten by a forest and sown back as spores. A cloud of up to 64
grains, each with its own pitch, direction and length, rises from a 4 second
memory of what you played, while a hyphae network carries it between channels,
a drone choir sings under you and a Fairy Ring of stones plays a pattern in
time with the host. Frame: war table (map left, big knobs and five tabs right).

- **The Four Spore Castes** decide what a spore is:
  - **Rapport**: clean echoes of you, from further and further back.
  - **Pacifying**: slow, dark spores an octave down, soft and long.
  - **Hallucinogen**: detuned, drifting spores, now and then a fifth or octave.
  - **Animating**: backwards, bright spores in octaves, with a sharp attack.
- **Puff Ejection**: what releases spores. **Transient** (your hits),
  **Pattern** (the Fairy Ring steps), **Swarm** (a random drizzle) or **Drone**
  (a steady cloud). Clicking the forest on the map sows a puff.
- **Fairy Ring / Circle Dance**: 4 to 16 steps (click the stones on the map or
  the strip on the DANCE tab; Euclid, Random, Clear and rotate buttons), step
  length from 1/4 to 1/16 triplet, Swing. Locked to host tempo; free-runs at the
  host tempo while stopped. The steps are saved, automatable switches.
- **Animating Echo**: ghosts of what you just played return three times,
  backwards, at the same pitch, a fifth up and an octave up, fading; the length
  is a note value at the host tempo.
- **Rapport**: eight hyphae in a lattice of prime-ish delays, fed by you and by
  the spores, with **Telepathic Bleed** between neighbours and **Cavity
  Resonance**: each hypha rings at a harmonic of your tracked pitch (Root, Sub
  Octave, Fifth, Minor 3rd).
- **The Melding**: a three-voice drone choir, tuned (YIN tracker) to your pitch
  folded down to the sub range. It only sings while you play.
- **Pacify**: a real transient melter; **Euphoric Inertia** sets how slowly it
  reacts. **Moss Damping**: a low-pass over everything, in three characters
  (Velvet, Lichen, Peat Moss).
- **Phantasm**: stereo micro-detune drift. **Rot**: uneven saturation, tape wow
  and flutter, crumbling dropouts. **Bloom**: octave-up shimmer, fed back.
  **Zuggtmoy's Taint**: wavefolding, a ring modulator on the tracked sub-octave
  and stumbling stutters; the map turns magenta.
- **Fairy Vortex**: sweeps the hyphae and the spores 360 degrees around you in
  stereo, binaural, 5.1 and 7.1. **The Cavern**: reverb with level and size.
- **The Map**: a night forest. The floor is thousands of specks of light that
  answer the music. The Sovereign stands in the Fairy Ring; the beam walks the
  ring in Pattern mode (or rises from the Sovereign with your level), every
  spore rises as an orb (higher pitch, higher it floats; echoes as rings), and a
  small readout shows tempo, step, hits, spores, position, pitch and transport.
  Colour is the caste: teal, moss, violet, ember. Click a stone to toggle it
  (drag to paint), click the floor to sow spores.
- **Sigil Knobs**: **Spores** (density), **Melding** (drone), **Rot**, **Bloom**.

## Legion - one sound becomes a legion around you
(Built as 1.0.0: pushed; not built or auditioned yet. Free: no licence key.)

Warband's partner. Warband turns one voice into an army of voices; Legion turns
any sound (a footstep, a sword scrape, a shield hit, a creature call) into up
to 32 **copies**, each standing in its own place around you. The copies don't
drift in pitch the way Warband's voices do: each is made distinct by its own
delay, timing, a slow doppler-style drift, level and tone, so 32 footsteps
sound like 32 feet, not a chorus. (For voices, use Warband or Beastiary.)

Unlike the rest of Batch III, it opens in the **war-table** frame, the way
Warband does (`frame = 0`: the field on the left, five tabs on the right under
four big knobs). It has its own banner emblem and its own colours (blued steel
with a crimson banner; ember stays Warband's), plus the usual presets, user
presets, bypass, undo, Ceiling limiter, Lock Randomness and stereo / binaural /
5.1 / 7.1 output.

### Big knobs
- **Ranks** (1 to 32): how many copies stand on the field. Each fades in or
  out, so automation never clicks.
- **Chaos** (0 to 100%): how different each copy is: time offset, a slow pitch
  drift (doppler jitter on its delay, so hits stay sharp), level and tone.
  Every copy's offsets come from the seed, so **Reroll Legion** gives a new
  legion and Lock Randomness repeats it exactly.
- **Spread** (0 to 200%): how big each copy is. At 0% each copy is a point; at
  100% it spills into the speakers either side; above 100% it goes through
  per-speaker velvet-noise decorrelators (18 taps over 26 ms, so hits stay
  sharp) into a wash around you.
- **Stagger**: spreads the copies' hits in time, in the Stagger Order.

### LEGION tab
- **Distance** (1 to 120 m), **Depth of Ranks** (0 to 60 m), **Frontage**
  (10 to 180 degrees), **Move Time** (the legion walks to new values, with real
  doppler), **Stereo Width**. Level falls as 1/r (6 dB per doubling), and each
  copy arrives at its true time of flight.
- **Formation** (eight): Phalanx, Wedge, Flank, Encircle, Ring, Column (a
  marching file that passes by), Skirmish (loose, roaming), Testudo (a tight
  shield block).
- **Banners** (1 to 3): the legion splits into up to three squads, each in the
  formation around its own banner.

### MARCH tab
- **Banner I / II / III**: where each banner stands around you. **Wheel**
  turns the whole legion (degrees per second).
- **Charge**: the legion charges from Distance to **Halt At** over **Charge
  Time** (eased, with true doppler); turn it off and it walks back. Halt At
  beyond Distance is a retreat. **Pace**: how fast a Column passes and how
  restless Skirmishers are.

### DRILL tab
- **Weight** (+/-12 semitones): transposes every copy, down for giants.
- **Stagger Order**: Random, Front to Back, Back to Front, Left to Right,
  Ripple (around you), Volley (two alternating ranks). **Stagger Time** (10 to
  1000 ms). **Sync to Tempo** puts each copy on a step of the **Division**
  (1/32 to 1/2).
- **Gear**: **Mail** (a jingle of rings) and **Plate** (a tuned clank, three
  modes) on every hit of every copy, from that copy's place. Hits are found on
  the input and read at each copy's own delay, so the gear follows the stagger.

### FIELD tab
- **Air** (absorption with distance) and **Wind** (gusts pushing the far
  copies' level and brightness, each on its own).
- **Ground** (Stone, Earth, Grass, Wood, Mud, Snow) colours every copy and
  sets the **Ground Bounce**, a reflection between each copy and you.
- **Reverb** and **Reverb Decay** (more for far copies), **Cliffs** and
  **Cliff Distance** (20 to 400 m): an echo of every copy off cliffs behind
  you, coming back from the opposite side.

### OUTPUT tab
- **Legion Level**, **Dry**, **Ceiling**, **LFE Crossover** (80 or 120 Hz).
  The kit's LFE Send is fed by a 4th-order Linkwitz-Riley low-pass of the
  input, once, timed to the front rank, so the low end isn't smeared by the
  copies.
- **Reroll Legion**, **Listen Folded**, and the kit's Listening & Rendering
  section.

### The field (the map)
Seen from above, out to 200 m (square-root scale): you in the middle, the
speakers of the current output as runes on the ring, a crimson / steel / gold
banner for each squad, and every copy as a kite shield facing you whose boss
lights as it answers. A haze fills the field past 100% Spread, chevrons run
during a Charge, an onset ring runs out to the front rank on every hit, the
cliffs show as a ridge behind you, and wind streaks drift across.
- Drag a banner to aim it (and pull it in or out for Distance).
- Drag the field: up/down for Distance, sideways to wheel every banner.
- Double-click a banner to reset its bearing, or the field to reset all.

### Fold-down check
The footer's **FOLD-DOWN** reading compares the power above 300 Hz after a
fold-down to stereo (to mono, from stereo) against before it. 0 dB means the
copies are fully decorrelated; tightly panned copies read about +3 dB (they
add when folded), which is normal; SAFE covers -1.5 to +4.5 dB, BUILD-UP is
above that, THIN and CANCELS below. **Listen Folded** plays the fold-down; it
isn't saved, and the editor re-sends it if Lock Randomness restarts the engine.

### Presets
Init, Drill Line, Marching Column, Ambush Ring, Flanking Cavalry, Shield Wall,
Distant Host, Rabble, Swarm of Feet, Hall of Echoes, One Giant, Three Banners,
Charge of the Host, Volley Drums, Valley Watch, Snowbound Patrol, Bog March,
Wooden Bridge, Surrounded, Retreat.

### Code
- `Legion/Source/LegionDsp.h`: plain C++ engine (namespace `lgn`), a fixed
  pool of 32 copies (no allocation in `process`) reading one shared input ring
  with crossfaded read heads; the kit's `Spatial` (its own LFE at 0; Legion
  writes the LFE itself), `BinObj`, `Shifter` (only for Weight), `Fdn8` and
  `Limiter`.
- `Legion/Source/LegionParams.h`: 38 parameters, 20 presets and `?` help.
- `Legion/Source/LegionProcessor.*`: `LegionTraits` and
  `sk::SkProcessor<LegionTraits>`; no `product`, so it's free. Command 0/1
  turns Listen Folded on/off.
- `Legion/Source/LegionEditor.*`: the war-table frame and the field as a
  `MapBase`.
- Kit: one opt-in addition, `Emblem::banner` in `SkUI.h` (nothing else uses
  it, so no other plugin changes).
- Offline tests (not committed): every preset in stereo, binaural, 5.1 and
  7.1, every Formation x Stagger Order, seed repeat, reroll, 96 kHz, CPU and
  fold-down. In the last run: no NaN, inf or overs; worst case about 237 ms
  of CPU per second of audio (Beastiary measures 200 to 250 on the same
  machine).
- CI: `.github/workflows/build-legion.yml` (manual only), plugin code `Lgon`,
  VST3 category Spatial.
