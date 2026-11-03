# Batch III: Descent and Legion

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

## Legion - an army on the march, and you in the middle of it
(Shown as LEGION, 1.3.0. Pushed; not built or auditioned yet. Free: no licence key.)

Legion makes **no sounds of its own**. You bring them (footsteps, gear, fighting,
voices, drums, horns) and it is the simulation: how big the band is, how fast it
moves, what mood it is in, whether it is fighting or just walking, where it is,
and where you stand in it. It opens in the **war-table** frame (`frame = 0`: the
field on the left, six tabs on the right under four big knobs), with its own
banner emblem and colours, presets, user presets, bypass, undo, Ceiling limiter,
Lock Randomness and stereo / binaural / 5.1 / 7.1 output. It has no audio input
(the memory is your sounds; they are saved with the session).

Up to 32 **bodies** stand around you; each stands for a share of the army and
plays your sounds on its own gait. Everything is heard after its time of flight
and bends with the body's real movement (doppler).

### Big knobs
- **Soldiers** (1 to 500): how big the band is. More soldiers: a denser, louder
  tramp (a body stands for several soldiers, who step a little apart).
- **Speed** (0 to 200 steps a minute, or one a beat with Step to Tempo): 0
  standing, 60 slow walk, 100 march, 140 double time, 180 running.
- **Fighting** (0 to 100%): walking or fighting. Steps give way to clashes,
  grunts and gear.
- **Spread** (0 to 200%): at 0% each body is a point; at 100% it spills into the
  speakers either side; above 100% it goes through per-speaker velvet-noise
  decorrelators (18 taps over 26 ms) into a wash around you.

### ARMY tab
- **Mood**: Calm, Weary (dragging, slow, low), Grim (tight and heavy), Eager,
  Fierce (loud, fast, always shouting), Triumphant (chanting in unison) or
  Panicked (everyone at once, in no order, fast). It sets how tight the step is,
  the pitch and tone, the tempo, how often they shout and whether they chant
  together.
- **Environment**: Open Field, Forest, Mountain Pass, Courtyard, Stone Streets,
  Great Hall, Swamp, Snowfield, Desert or Bridge. It sets the ground (colour and
  a reflection off it), the room, the echo off cliffs behind you and the air.
  **Environment Amount** (MIX tab) scales the room and echoes.
- **Formation** (eight): Phalanx, Wedge, Flank, Encircle, Ring, Column (a
  marching file that passes by at the army's speed), Skirmish (loose), Testudo.
  **Ragged**: from one drilled body to a mob (timing, pitch, level, tone, and
  each body's own resonance). **NEW ARMY** rerolls it.

### MARCH tab
- **Step to Tempo**, **Charge** (the army charges from Distance to **Halt At**
  over **Charge Time**, running, with a horn and a chant; off, it walks back; Halt
  At beyond Distance is a retreat), **Wheel**.
- **Distance**, **Depth of Ranks**, **Frontage**, **Banners** (1 to 3 squads;
  drag the banners on the field to aim them), **Move Time**.

### MIX tab
- **Footsteps**, **Armour and Gear**, **Voices**, **War Drums**, **War Horns**
  (levels), **Weight** (transposes everything), **Environment Amount**, **Wind**.
- Voices: individual shouts, grunts in a fight, and a **chant** on one sound by
  everyone (as the mood allows). Drums: two drummers beat each step. Horns: at the
  charge, when the fighting starts, and now and then.

### WALK tab
- **Journey**, **Route**, **Route Length**, **Walk Time**: you walk a route
  through the army, which stays where it is. **Tide** and **Ebb and Flow**: the
  army surges toward you and falls back. **Milling**: every body wanders its own
  patch. Copies behind you are duller and a little quieter (not in binaural).

### SOUNDS tab
Twenty slots in six banks: **Footsteps** (5), **Gear** (3), **Fighting** (4),
**Voices** (4), **Drums** (2), **Horns** (2). Click a tile (or drop files on a
row) to load WAV, AIFF, FLAC, OGG, MP3 or M4A files (up to 3 s each, mono), click
a loaded one to replace or clear it. Or click a **bank's name** (it blinks red) and play things into the input: each sound goes into
the bank's next empty slot until it is full (**Capture Sensitivity** sets how easily they are picked up). A bank with nothing in it is silent, so
Legion is silent until you load something. More variety sounds like more
soldiers; a few of each is enough.

### OUTPUT tab
**Army Level**, **Ceiling**, **Stereo Width**, **LFE Crossover** (80 or 120 Hz;
the LFE is the army's low end, once), **Listen Folded**, and the kit's Listening
& Rendering section. The footer's **FOLD-DOWN** reading compares the power above
300 Hz after a fold-down to stereo against before it (SAFE -1.5 to +4.5 dB).

### The field (the map)
Seen from above, out to 200 m (square-root scale): you in the middle, the
speakers as runes on the ring, a banner for each squad, and every body as a kite
shield whose boss lights as it steps or strikes. A beat on every step, the steps
a minute, the environment and WALKING / FIGHTING at the top, a ring running out
on every chant, chevrons during a Charge, the cliffs as a ridge behind you, wind
streaks. Drag a banner to aim it, the field for distance / wheel; double-click
to reset.

### Presets
Init, Column on the Road, Weary Retreat, Parade Ground, Forest Patrol, Mountain
Pass March, Through the Streets, Muster in the Hall, Snowbound Column, Desert
Host, Crossing the Bridge, Charge Across the Plain, Shield Wall Melee,
Surrounded, Panic in the Camp, Siege of the Gate, Victory March, Marching in the
Dark, Walk Among Them, Flanking the Host, Closing In, Raiders at the Ford, Two
Armies Meet, One Giant.

### Code
- `Legion/Source/LegionDsp.h`: plain C++ engine (namespace `lgn`), a fixed pool
  of 32 bodies each with ten sound voices (no allocation in `process`); the kit's
  `Spatial`, `BinObj`, `Fdn8` and `Limiter`.
- `Legion/Source/LegionParams.h`: parameters, banks, 24 presets and `?` help.
- `Legion/Source/LegionProcessor.*`: `LegionTraits` (`hasMemory`, free).
- `Legion/Source/LegionEditor.*`: the war-table frame, the field as a `MapBase`
  and the kit's `SoundBank` on the SOUNDS tab.
- Kit: `SkBank.h` (opt-in, `sk::ui::SoundBank`) and `Emblem::banner`.
- Offline test: `Legion/tests/t_lgn.cpp`.
