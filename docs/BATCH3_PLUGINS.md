# Batch III: Descent, Legion and Inferno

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

**The look** (2.0). The Pit's ground is marbled ink (the kit's opt-in
`SkInk.h`): warm golden light in the fights and rooms, ember dark with a gold
Lorenz attractor on the map, the start and Sandbox. In a fight **the curse is
the ink**: a bloom around the enemy, tendrils reaching out when a curse lands
(energy from its depth and what leaks), a body that swells with the curse and
recedes, breaking into sparks, as your chain cures it; a gold cleanse
flourish when the enemy dies, a pop at the slot on a Perfect invoke. The
hand-made pixel sprites (the cultist, the 24 enemies, the merchant, the
altar) stand at the bloom's white-hot core. Windows are dark amber glass in a
thin gold frame with thin monospace readouts. Drawing follows a paint budget
(quality steps down when a frame runs over 7 ms). The 1.x pixel rooms
(`DescentPixels.h`) are no longer drawn; the sprites still decode from it.

**The fight screen** (2.0): the **intent card** (next bar's curse and
multiplier, "HARSH x2", what it sounds like, beats until it lands, boss
phase, PARRIED when you parried it), three **Resolve** pips with a beat
marker (gold zones = Perfect), the enemy's HP and your blood, **THE EAR**
(the clean input's spectrum as a dashed ghost, your output live, the
afflicted band glowing), the eight **CURSES** meters (the active one hot, a
dot on next bar's), **LEAK / TELL** (leak and cure, the curse's measurement
clean vs out, last hit and drain, parry), and your six slots: click or press
**1-6** to **invoke** (a slot whose family parries the coming curse says
PARRY; on Initiate the Oracle marks the best invoke). The CHAIN page shows
each slot's level (I-III pips, clickable in Sandbox) and INVOKE buttons in a
fight. Escapes, phases, parries, cures, unravels and Perfects all show.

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
Width, Output. OUTPUT page: Ceiling, **Curse Level** and **Quiet Fights**
(FIGHTS), and the listening settings. RUN page: **Floor Clock** (the song
walks you down the map). Deeper descents (the Temple, the Hall) start from
the Pit once the act above is cleared, or by DESCEND DEEPER after a victory
(its insight is claimed when you start again).

**Balance**: tuned by simulating thousands of runs with a simple bot (on
Cultist it clears Act I most of the time, usually falls in Act II and wins
about one run in ten; a person who reads the weaknesses should do better).

## Code
- `Descent/Source/DescentDsp.h`: the chain (seven slots that can each hold
  any rite), the sound relics, Tone, Width, Mix, limiter, surround/binaural.
- `Descent/Source/DescentGame.h`: the run in plain C++ (map, fights, rewards,
  market, events, altars, relics, unlocks, saving), testable without JUCE.
- `Descent/Source/DescentEditor.*`: the Pit (every screen, the ink ground,
  the fight HUD), the CHAIN, RELICS, RUN and UNLOCKS pages. `DescentGame`
  (editor side) forwards `Run::dsp` to the engine in order, sends
  `keepAlive()` every tick, `resync()` on open / sandbox / a new run, and
  calls `fightBeat (meta, view.ear)` once per new Ear reading.
- Kit: `EditorSpec::book` ("BOOK III"), `Editor::custom()` for a plugin's own
  panels on a page, `Emblem::stairs`.
- CI: `.github/workflows/build-descent.yml` (manual only).

## Legion - an army on the march, and you in the middle of it
(Shown as LEGION, 2.3.0. Pushed; not built or auditioned yet. Free: no licence key.)

Legion makes **no sounds of its own**. It builds them from whatever plays into its
track, or you load your own (footsteps, gear, fighting, voices, drums, horns), and it is the simulation: how big the band is, how fast it
moves, what mood it is in, whether it is fighting or just walking, where it is,
and where you stand in it, and what is happening: a foe that shows itself,
ambushes, attacks, falls back or chases you. It opens in the **war-table** frame
(`frame = 0`: the field on the left, eight tabs on the right under four big
knobs: ARMY, CAMPAIGN, FOE, MARCH, WALK, MIX, SOUNDS, OUTPUT), with its own
banner emblem and colours, presets, user presets, bypass, undo, Ceiling limiter,
Lock Randomness and stereo / binaural / 5.1 / 7.1 output. It listens to its track and builds its banks from what it hears (Build From Input, 2.3), or plays the sounds you load (they come first); both are saved with the session. 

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

### CAMPAIGN tab
Legion as a simulator that tells the story by itself.
- **Campaign**: Off (you choose the Scene), **Patrol** (mostly the road and the
  camp; now and then an alarm, sometimes an ambush and a fight), **Pursuit**
  (hunted: alarm, ambush, battle, rout, a weary march, a short camp, a raid),
  **Siege** (a march in, long camps, assaults and their aftermath), **Invasion**
  (march, battle, a triumphant march on, camp, more battles). The legs are
  planned from the seed (**NEW ARMY** rolls another campaign; Lock Randomness
  keeps it), each a scene with its own mood and the foe from its own side
  (Foe Bearing plus up to 52 degrees either way), and scaled to **Campaign
  Length** (2 to 60 minutes; a short campaign keeps one whole turn of the story,
  squeezed, and the foe comes faster to fit its leg).
- **Campaign Clock**: **Host Timeline** (the song position picks the moment:
  the same bar is always the same moment, bounces match, move the cursor to hear
  a moment; the position is read at the current tempo) or **Free Run** (from when
  the plugin starts). After the last leg it stays there.
- **Travel**: on the march it moves on to a new place (plausible neighbours:
  field, forest, pass, bridge, streets, swamp, snow...), starting from
  Environment. Off: it stays in Environment.
- Choosing a **Scene** by hand takes over until the campaign's next leg.
- On the field, the campaign is a strip of coloured legs along the bottom (a
  tick where the place changes), with a playhead and the time.

The scenes:
- **Scene**: what is happening. **March** (on the road), **Alert** (the foe
  shows itself at Foe Distance; the army slows and turns Grim), **Ambush** (the
  foe springs out of a flank 30 to 40 m away, Panicked for 5 s, then Fierce),
  **Battle** (the foe crosses the field over Approach Time, runs the last third
  with a horn and a chant, your army answers, and the lines meet: the front
  ranks of both sides fight), **Aftermath** (the foe falls back and fades, your
  army is Weary), **Rout** (you flee at 1.55 x Speed, Panicked; the foe chases
  from behind at your pace), **Camp** (the army halts, Calm, and makes camp:
  see below).
- **Change Time**: moods, pace and tone slide from scene to scene over it.
- Scene is a parameter: automate it to tell a story; renders match.

### Camp (2.1)
Over Change Time the soldiers leave their formation and settle round you (3 to
24 m, some by the fire), talk rather than shout, and play your **Camp** sounds
now and then (**Camp Sounds** level). The **Beds** play: the **fire** just
ahead of you (a little left), the **talk** all round, the **beasts** behind you
on the right (**Camp Beds** level); the **air** plays in every scene, louder in
camp (**Ambience**). A bed is two overlapping takes of your sound, each from a
random place, crossfaded at equal power, so a few seconds of fire burn as long
as you like without an audible loop. Leaving camp they fall back in and a horn
sounds; an Ambush strikes the camp fast.

### FOE tab
- **Foe Soldiers** (0 to 500; 0 = no foe), **Foe Bearing**, **Foe Distance**,
  **Approach Time**, **Foe Mood**, **Foe Voice** (semitones). The foe is up to
  16 bodies after your 32, a line facing you with ranks behind; it plays your
  own banks, transposed by Foe Voice and 2 dB brighter. It meets your front rank
  if it comes at one of your banners (or at a Ring), otherwise it reaches you.
  Its drums beat as it advances; it calls across the field now and then.

### MARCH tab
- **Step to Tempo**, **Charge** (the army charges from Distance to **Halt At**
  over **Charge Time**, running, with a horn and a chant; off, it walks back; Halt
  At beyond Distance is a retreat), **Wheel**.
- **Distance**, **Depth of Ranks**, **Frontage**, **Banners** (1 to 3 squads;
  drag the banners on the field to aim them), **Move Time**.

### MIX tab
- **Footsteps**, **Armour and Gear**, **Voices**, **War Drums**, **War Horns**,
  **Camp Sounds**, **Camp Beds**, **Ambience** (levels), **Environment
  Amount**, **Wind**. (Weight, Pitch Spread and
  Variation are on the SOUNDS tab.)
- Voices: individual shouts, grunts in a fight, and a **chant** on one sound by
  everyone (as the mood allows). Drums: two drummers beat each step. Horns: at the
  charge, when the fighting starts, and now and then.

### WALK tab
- **Journey**, **Route**, **Route Length**, **Walk Time**: you walk a route
  through the army, which stays where it is. **Tide** and **Ebb and Flow**: the
  army surges toward you and falls back. **Milling**: every body wanders its own
  patch. Copies behind you are duller and a little quieter (not in binaural).

### SOUNDS tab
**Build From Input** (2.3, on by default): Legion listens to its track and
builds the banks from what it hears, live (the kit's `SkForge.h`). The input is
cut into hits (short), voices (long, pitched) and textures (long, noisy, or a
steady sound with no onsets). Footsteps: a hit cut short, lowered, with a little
grit. Gear: the hit rings a cluster of metal modes several times (mail). Fighting:
bright inharmonic modes, a clipped hit, a shield's thump. Drums: pitched down
onto a low mode. Voices: pitched apart (a texture gets vowels). Horns: a buzzing
brass tone at the voice's own pitch, following its swell. Camp: a clank or a
cloth flap. Beds: fire (slivers of your hits as crackles over a low roar), talk
(layers of your voice, dulled), beasts (your voice, low and snorting), air
(grains of everything, dulled). Empty slots fill first, from the newest event a
bank wants (or again from an older one, rerolled); when full, the oldest built
take is renewed now and then, never while it plays, a bed only while it is
silent. Loaded sounds always come first and are never touched. Built slots show
as "from input"; a dropped file takes them. Off: only loaded sounds play. The
footer's INPUT shows the level and how many slots are built.

Twenty-eight slots in eight banks: **Footsteps** (5), **Gear** (3), **Fighting** (4),
**Voices** (4), **Drums** (2), **Horns** (2), **Camp** (4: tents, hammering,
cooking, a horse), **Beds** (4 loops, in order: fire, talk, beasts, air; an
empty tile says which). Click a tile (or drop files on a
row) to load WAV, AIFF, FLAC, OGG, MP3 or M4A files (up to 3 s each, mono), click
a loaded one to replace or clear it. It opens on the SOUNDS tab while nothing is loaded, and dragging files over the window switches to it. Every play of a sound is varied (**Weight** transposes everything; **Pitch Spread** and **Variation**, under the banks). A bank with nothing in it is silent, so
Legion is silent until you load something. More variety sounds like more
soldiers; a few of each is enough.

### OUTPUT tab
**Army Level**, **Ceiling**, **Stereo Width**, **LFE Crossover** (80 or 120 Hz;
the LFE is the army's low end, once), **Listen Folded**, and the kit's Listening
& Rendering section. The footer's **FOLD-DOWN** reading compares the power above
300 Hz after a fold-down to stereo against before it (SAFE -1.5 to +4.5 dB).

### The field (the map), heading-up (2.0)
Seen from above with the way the army marches **up**; you stand low on the
field, so most of it is ahead. The ground scrolls past at the army's pace
(0.75 m a step, slower while fighting), with each environment's scenery: a road
with ruts and edge stones; trees (Forest, Snowfield); rocks and cliff walls
(Mountain Pass); paving and walls (Courtyard); houses along the street (Stone
Streets); a carpet between pillars (Great Hall); pools and reeds (Swamp); dunes
(Desert); a plank deck over water (Bridge). Linear metres, zooming to fit both
armies, with labelled rings (5 to 300 m); the speakers as a small compass round
you.
- Your army: kite shields in banner colours (I blue steel, II brass, III
  green), points up (the way you march); bosses light as they step or strike;
  dust behind the march.
- The foe: crimson shields pointing at you, its own banner, a **wedge** from you
  to it (where you hear it from) and a label: how many, how far, which o'clock,
  and what it is doing (WATCHING, ADVANCING, CHARGING, FIGHTING, FALLING BACK,
  CHASING YOU, SPRINGING OUT). Sparks where the lines meet.
- Anything on the move trails streaks. The status line: the scene, steps a
  minute (with a beat on every step), the environment, FIGHTING n% / THE LINES
  HAVE MET / CHANTING.
- In camp: night falls, tents round you, the fire flickering where you hear it,
  the horses behind.
- Drag a banner to aim it, the foe's banner to place the foe (Alert, Battle),
  the field for distance / wheel; double-click to reset.

### Presets
Init, Column on the Road, Weary Retreat, Parade Ground, Forest Patrol, Mountain
Pass March, Through the Streets, Muster in the Hall, Snowbound Column, Desert
Host, Crossing the Bridge, Charge Across the Plain, Shield Wall Melee,
Surrounded, Panic in the Camp, Siege of the Gate, Victory March, Marching in the
Dark, Walk Among Them, Flanking the Host, Closing In, Raiders at the Ford, Two
Armies Meet, Campaign: Patrol, Campaign: Pursuit, Campaign: Siege, Campaign:
Invasion, Foe on the Ridge, Battle Line, Ambushed in the Forest, Rout, After
the Battle, Night Camp, Camp in the Pass, One Giant.

### Code
- `Legion/Source/LegionDsp.h`: plain C++ engine (namespace `lgn`), a fixed pool
  of 48 bodies (32 yours, 16 the foe's) each with ten sound voices (no
  allocation in `process`); the campaign (`planCampaign`, fixed array of 48
  legs), scenes (`enterScene`, `foeControl`), each army's
  mood blended between scenes (`frMo`, `foMo`); the kit's
  `Spatial`, `BinObj`, `Fdn8` and `Limiter`.
- `Legion/Source/LegionParams.h`: parameters, banks, 24 presets and `?` help.
- `Legion/Source/LegionProcessor.*`: `LegionTraits` (`hasMemory`, free).
- `Legion/Source/LegionEditor.*`: the war-table frame, the field as a `MapBase`
  and the kit's `SoundBank` on the SOUNDS tab.
- Kit: `SkBank.h` (opt-in, `sk::ui::SoundBank`) and `Emblem::banner`.
- Offline test: `Legion/tests/t_lgn.cpp`.

## Inferno - nine circles of hell as nine effects
A free insert for any track, in the Codex frame with the **Book III** ribbon. The
map is the pit seen from above and a little in front: nine rings, Limbo on the
rim and Treachery the frozen heart. An ember spirals down to your **Depth**; each
band glows with how much of its circle is blended in and how loud it is.
Drag the map to descend, right-click (or Ctrl-click) a ring to switch its circle
off, double-click to reset.

**The circles** (each is a stereo effect that always runs, so tails and filters stay warm):
1. **Limbo**: dull, distant, a pale reverb. Nothing happens; it just sounds far away.
2. **Lust**: chorus, a slow tremolo, warm saturation.
3. **Gluttony**: heavy compression and growth until the sound is bloated.
4. **Greed**: a gate that hoards the sound, then dumps it in bursts.
5. **Wrath**: fuzz and bit-crush, with extra spikes on every hit.
6. **Heresy**: a burning-tomb comb filter, a detuned and an octave-down double, split across the stereo field.
7. **Violence**: a ring modulator, a hard clipper and a stuttering gate.
8. **Fraud**: ten tiny delays panned at random, and glitches that repeat the last moment.
9. **Treachery**: a frozen, ever-longer reverb under a low-pass that slowly closes (the longer it is deep, the colder it gets).

**Modes** (Descent, Abyss, Spell)
- **Descent**: the circles stack, each fed by the last. Circle *n* is blended in by
  `smoothstep(Depth - (n-1))`, so Depth 3.5 has circles 1 to 3 in full and 4 half in. Depth 0 is the dry signal.
- **Abyss**: all nine process the dry input side by side. Each circle's level is its **Level**
  (on/off toggle too), tilted by Depth from the shallow circles (Depth 0) to the deep ones (Depth 9), and
  normalised so nine at 100 % are not louder than one.
- **Spell**: you draw the route. Every circle has a set of nodes that feed it (the input, or other circles) and
  the output has its own set. Two lines into a circle are summed (1/sqrt n); two lines out feed both. Depth opens the
  circles in order, as in Descent. A loop runs as feedback (one sample late, halved, soft-limited); nothing wired to the
  output passes the dry signal. Stored as a bitmask parameter per circle plus one for the output (bit 0 = the input,
  bit n = circle n), so presets and undo work; the default wiring is the Descent chain and sounds identical to it.

**The map** has three views (buttons at its top right): **PIT** (the rings, as above), **SPELL** (the input, the nine
circles and the output on a ring: tap a node, then another, to draw or erase a line; in Descent and Abyss it shows the
wiring that mode implies, and EDIT AS SPELL copies it into Spell) and **MOD** (sources left, targets right, live values
on both: tap a source, then a target).

**Modulation** (MOD page): eight slots, each a source (LFO 1, LFO 2 with their own rates, Env = the input's level,
Rand = a smooth random walk, Beat = a ramp per host beat, Hit = a pulse on each transient) to a target (Depth, Torment,
Mix, Output, Levels = every circle's level together) with an amount of -100 to +100 % (100 % moves the target by half its
range, negative inverts). Evaluated every 32 samples on top of the smoothed targets. Stored as three ordinary parameters
per slot. 30 presets in all (15 Descent, 5 Abyss, 6 Spell, 4 modulation).

**Controls**: Mode, Depth (0 to 9, smoothed over **Fall Time**), **Torment** (how restless every
circle is: modulation, randomness, spite), Mix, Output (smoothed), Ceiling (look-ahead limiter),
**Tempo Sync**; per circle an on/off and a Level.
**Tempo Sync** (Free, 1/2, 1/4, 1/8, 1/16 of a beat cycle): Greed's gate, Violence's stutter and
Fraud's glitches lock to the host beat (the engine keeps its own beat clock between blocks, and
free-runs at the host tempo when stopped). Free keeps their own random timing.
Wrath and Violence's nonlinear parts run 2x oversampled (Wrath's bit-crush deliberately does not). RESEED rolls a new set of random choices (Greed's timing, Violence's stutter pattern,
Fraud's taps); **Lock Randomness** makes them repeat.

**Languages**: the Grimoire style is English, the Classic style is Italian (labels, choices, tabs,
headings, buttons, preset names, the `?` help and the map). It switches with the style switch, at once.
The text table is `kItalian` in `InfernoParams.h`; DAW automation names stay English. New kit hook
`skc::translate` (null for every other plugin).

### Code
- `Inferno/Source/InfernoDsp.h`: plain C++ engine (namespace `inf`): the nine circle structs, the
  blend, a duck on mode changes, the kit's `Fdn8`, `Shifter`, `Ring`, `Biquad`, `Env`, `Drift`, `Limiter`.
- `Inferno/Source/InfernoParams.h`: parameters, presets, help in both languages, the Italian table.
- `Inferno/Source/InfernoProcessor.*`: `InfernoTraits` (free, 40 s tail).
- `Inferno/Source/InfernoEditor.*`: the map (a `MapBase` with the PIT, SPELL and MOD views) and five pages (DESCENT, CIRCLES, LEVELS, MOD, OUTPUT).
- Kit: `skc::translate` / `skc::tr` and `Emblem::circles` (`SkUI.h`).
- Offline test: `Inferno/tests/t_inf.cpp` (every preset, each circle alone in each mode, a depth
  sweep at 44.1 and 96 kHz, tempo sync, the oversampling, Output smoothing, Spell equal to Descent with the default
  wiring, an all-to-all loop, every modulation source into every target; NaN, level, CPU, seeds repeat).
