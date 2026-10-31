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
