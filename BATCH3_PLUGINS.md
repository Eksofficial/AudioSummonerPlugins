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
(Shown as MYCONID; the plugin and its files are named Myconid.)

A living subterranean mycelial network that digests your audio into spore clouds,
communal Underdark drones, and glowing bioluminescence. It opens in the Grimoire /
Classic frame with a large cavern map on the left and tabbed controls on the right.

- **The Four Spore Castes**:
  - **Rapport**: Acoustic telepathy across channels. Incoming audio travels along
    interconnected mycelial threads (*hyphae*), bleeding thoughts, reflections, and
    resonant cavity overtones into a rich hive-mind smear.
  - **Pacifying**: Velvet transient melter and thick cavern moss damping that
    dissolves harsh transients into soft, pillowy decays.
  - **Hallucinogen**: Multi-voice micro-pitch flutter and undulating phantasm phase
    drift creating an intoxicating spatial widening.
  - **Animating**: Fungal resurrection engine that captures audio peaks and sprouts
    them into decaying rhythmic reverse and pitch-shifted ghost echoes.
- **The Melding**: A pitch-tracked subterranean sub-harmonic drone that grounds
  your track with sacred Underdark warmth.
- **Circle Dance (Tempo Sync)**: Locks spore bursts and cavern respiration directly
  to host DAW tempo subdivisions (1/4, 1/8, Dotted 1/8, 1/16, 1/8 Triplet).
- **Zuggtmoy's Taint**: Infuses demonic corruption: chaotic wavefolding, sub-octave
  ring modulation, and tape stumbles; the visual map shifts to neon spore-magenta
  and bile-yellow with twitching fungal tendrils on the Sovereign.
- **Fairy Ring 360-Degree Vortex**: Sweeps the hyphae reflections and drifting spore
  clouds in a continuous 360-degree orbital rotation around the listener in stereo,
  binaural, 5.1, and 7.1.
- **The Map**: Top-down Underdark cavern showing the majestic Myconid Sovereign,
  the glowing concentric fairy ring pulsing with DAW tempo, pulsing hyphae cords
  carrying audio light pulses, satellite fungal colonies (puffballs, shelf fungi,
  spindle toadstools), and drifting bioluminescent spores.
  Drag up/down for Spores, sideways for Rapport; click to trigger a spore puff!
- **Sigil Knobs**: **Spores** (cloud density), **Melding** (harmonic drone),
  **Rot** (decomposition warmth and mould flutter), and **Bloom** (bioluminescent shimmer).

## Legion - one sound becomes a legion around you
(Planned: design only, no code yet.)

A placement and decorrelation tool for any short or sustained sound: a
footstep, a sword scrape, a shield hit, a creature call. Legion spawns up to 32
**entities** from the input and stands each one at its own place around you.
The entities don't drift in pitch the way Warband's voices do: they are
copies of your sound, each made distinct by its own delay, tiny timing and
pitch offsets and its own decorrelation filter. So 32 footsteps sound like
32 feet, not a chorus. (For voices, use Warband or Beastiary.)
It opens in the **Codex** frame (pages on the left, the field on the right,
"BOOK III" seal) with the usual presets, user presets, bypass, Ceiling limiter,
Lock Randomness and stereo / binaural / 5.1 / 7.1 output.

- **Entities** (1 to 32): how many copies stand on the field. Adding or
  removing one fades it in or out, so automation never clicks.
- **Chaos** (0 to 100%): how different each entity is: time offset (up to
  40 ms), pitch offset (up to 15 cents), level and tone. 0% is a tight drill
  line; 100% is a rabble. Each entity's offsets come from the seed, so
  **Reroll** gives a new legion and Lock Randomness repeats it exactly.
- **Formation**: where the entities stand.
  - **Phalanx**: a line across the front (L / C / R).
  - **Flank**: two wings to the sides (L / R / Lss / Rss).
  - **Encircle**: behind and to the sides (Lss / Rss / Lsr / Rsr).
  - **Ring**: evenly around you.
  - **Swarm**: anywhere, with a slow random wander (Wander sets how far).
  - **Column**: a marching file that passes from one side to the other
    (Direction and Pace), each entity at its own distance along the file.
- **Distance** (1 to 100 m) and **Depth of Ranks** (0 to 50 m): how far the
  front rank is, and how far back the rest go. Distance sets each entity's
  level (falling as 1/r, held flat inside 1 m so close entities never jump),
  its time of flight, and its air absorption.
- **Air** (0 to 100%): how much the air dulls far entities, from none to
  heavy (at 100%, an entity 100 m away is rolled off above about 2 kHz).
- **Spread** (0 to 200%): how big each entity is.
  - 0%: every entity is a point at its own angle.
  - 100%: each entity spills into the speakers on either side of it.
  - 200%: each entity goes through its own velvet-noise decorrelator into
    every speaker, so the legion becomes a wash around the room. The
    decorrelators are short (under 30 ms), so hits stay sharp.
- **Stagger** (0 to 100%) and **Stagger Mode** (Random, Front to Back,
  Left to Right, Ripple): spreads the entities' hits in time, so one stomp
  becomes a rank stamping down the line, or a ripple around you.
  **Sync** locks Stagger to the host tempo (1/16 to 1/2).
- **LFE Send** (kit): the kit's LFE path, fed by a 4th-order Linkwitz-Riley
  low-pass (80 or 120 Hz) of the input before it's spawned, so the low end
  arrives once, tight, and isn't smeared by the entities.
- **Dry** and **Mix**, **Level**, **Ceiling** as in the other plugins.

### The field (the map)
Seen from above: you in the middle as a sigil, the seven speakers as runes on
the ring, and each entity as a small banner, brighter as it sounds.
- Drag the field up/down for Distance, sideways to turn the whole formation
  around you.
- Drag a single banner to move that entity (its place is saved with the
  session). Double-click it to send it back to the formation.
- Drag a box around banners to move a group. Right-click a group to make
  it a **squad**: squads keep their own places when you change Formation.
- Spread shows as each banner's glow widening; Air as far banners fading.

### Fold-down check
A **FOLD** gauge in the footer shows how much of the legion survives when the
7.1 output is folded down to stereo (summed power after the fold-down,
against before it). Green is safe; amber means low Chaos and Spread are
letting copies comb. **Listen Folded** plays the stereo fold-down for
checking, and is not saved in presets.

### Presets (first pass)
Drill Line, Marching Column, Ambush Ring, Flanking Cavalry, Shield Wall,
Distant Host, Rabble, Swarm of Feet, Hall of Echoes, One Giant.

### Code
- `Legion/Source/LegionDsp.h`: plain C++ engine. Entities are a fixed pool
  of 32 (no allocation in `process`), each with a fractional delay read from
  one shared input ring, a pitch offset (the kit's `Shifter`, only when
  Chaos needs it), an `Lp1` for air, and a velvet-noise decorrelator.
  Placement uses `sk::Spatial::place` with each entity's azimuth and
  distance, and `sk::approach` to smooth its gains per sample. No separate
  VBAP code: the kit already pans between the nearest pair of speakers in
  5.1 and 7.1, and handles stereo and binaural.
- `Legion/Source/LegionParams.h`: parameters, presets and `?` help.
- `Legion/Source/LegionProcessor.h`: `LegionTraits` and
  `sk::SkProcessor<LegionTraits>`. Mono, stereo or surround input is folded
  to mono by the processor as in the other plugins. Optional
  `setTransport` for Sync.
- `Legion/Source/LegionEditor.*`: Codex frame (`frame = 1`, `book =
  "BOOK III"`), the field as a `MapBase`, banner drag and squads stored in
  the state tree.
- Kit: no changes needed. A shared velvet-noise decorrelator could move
  into `SkDsp.h` later if other plugins want it (opt-in, so nothing else
  changes).
- Offline tests: every Formation and preset in stereo, binaural, 5.1 and
  7.1: NaN, levels, CPU at 32 entities, seeds repeat, and the fold-down
  power ratio at Chaos 0 / Spread 0 (the worst case).
- CI: `.github/workflows/build-legion.yml` (manual only), a `VERSIONS.md`
  row at 1.0.0, a line in `CMakeLists.txt`.
