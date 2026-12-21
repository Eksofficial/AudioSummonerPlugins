# Batch III: Legion and Inferno (Descent was dropped)

The third batch of Summoner Kit plugins. **Descent** is its big brother, the
way Warband is for the first batch: the largest plugin of the batch, and the
one the others will follow. It opens in the Codex frame (pages on the left,
the Pit on the right, gem knobs under it) with a **Book III** ribbon.

## Descent: removed
Descent (a roguelite where your effect chain was the deck) was dropped on 2026-11-12. Its source is in the git history before that date; its designs are in `retired/Gauntlet/REWORK_GAUNTLET_DESCENT.md`.

## Legion - an army on the march, and you in the middle of it
(Shown as LEGION, 2.9.0. Pushed; not built or auditioned yet. Free: no licence key.)

Legion makes **no sounds of its own**. With **Build From Input** (on by default) it
builds them from whatever plays into its track; or you load your own (footsteps,
gear, fighting, drums, horns, camp). Sounds you load always come first; a
bank with nothing in it and no input to build from is silent. It is the
simulation: how big the band is, how fast it moves, what mood it is in, whether
it is fighting or walking, where it stands and where you stand in it, and what
is happening: a foe that shows itself, ambushes, attacks, falls back or chases
you, and a Campaign that plans marches, camps and fights by itself. Free, with
undo, bypass, presets (35) and user presets, Lock Randomness, a Ceiling limiter
and stereo / binaural / 5.1 / 7.1 output.

Up to 32 **bodies** stand around you (and up to 16 for the foe); each stands for
a share of the army and plays your sounds on its own gait. Everything is heard
after its time of flight and bends with the body's real movement (doppler).

### The window: the wide Hand (`frame = 3`, 900 x 624)
- **The plate**: the **Formation** list (left, with **Mood** under it), the field
  (the map) in the middle with the **Scene** pills under it, the **Environment**
  list and the buttons on the right. Footer: SCENE, MOOD, FOE, INPUT, the output
  format and the FOLD-DOWN reading (SAFE -1.5 to +4.5 dB).
- **Buttons**: **SOUNDS** (the sound-bank popup), **NEW ARMY** (rerolls the army
  and the campaign), **LISTEN FOLDED**, and the **gear** (extras, below). Top bar:
  undo, redo, Bypass, **?**, preset name with arrows.
- **Six cards** under the plate, each with a picture that follows its settings:
  **Host** (Soldiers, Ragged, Spread, Milling), **March** (Speed, Fighting, Wheel,
  Move Time), **Ranks** (Distance, Depth, Frontage, Banners), **Foe** (Soldiers,
  Distance, Bearing, Approach), **Din** (Footsteps, Armour, War Drums, War Horns),
  **Seal** (Army Level, Ceiling, Stereo Width, Environment Amount).
- **Less writing (2.9)**: small, the map shows only the scene name, the listening
  note and "no sounds yet". The **expand button** in its top right corner blows
  the map up to fill the window with all the writing (distances, legend, the foe's
  label, the campaign strip, pace and place, the walk and tide box); press it
  again to shrink it.

### Main controls
- **Soldiers** (1 to 500, 60): how big the band is; a body stands for several.
- **Ragged** (0 to 100 %, 35): from one drilled body to a mob (timing, pitch,
  level, tone, each body's own resonance).
- **Spread** (0 to 200 %, 40): 0 a point, 100 spills into the speakers either
  side, above 100 a decorrelated wash around you.
- **Milling** (0 to 100 %, 30): every body wanders its own patch (doppler, drift).
- **Speed** (0 to 200 steps a minute, 100; or one a beat with Step to Tempo): 60
  slow walk, 100 march, 140 double time, 180 running.
- **Fighting** (0 to 100 %, 0): walking to melee; steps give way to clashes,
  cries and gear.
- **Wheel** (-60 to 60 deg/s), **Move Time** (0 to 10 s, 1), **Distance** (1 to
  120 m, 12), **Depth** (0 to 80 m, 20), **Frontage** (10 to 180 deg, 70),
  **Banners** (1 to 3 squads; drag the banners on the field).
- **Formation** (eight): Phalanx, Wedge, Flank, Encircle, Ring, Column, Skirmish,
  Testudo.
- **Mood**: Calm, Weary, Grim, Eager, Fierce, Triumphant (chants together),
  Panicked. It sets tightness, pitch, tone, tempo, shouting and chanting.
- **Environment** (ten): Open Field, Forest, Mountain Pass, Courtyard, Stone
  Streets, Great Hall, Swamp, Snowfield, Desert, Bridge: ground, room, echoes
  off cliffs, air. **Environment Amount** (0 to 100 %, 50) scales room and echoes.
- **Scene**: March, Alert, Ambush, Battle, Aftermath, Rout, Camp. With a Campaign
  on, the Campaign picks; a hand choice holds until its next leg. **Change Time**
  (1 to 30 s, 8) is how long moods and pace slide between scenes. Scene is
  automatable; renders match.
- **Foe**: **Soldiers** (0 to 500, 80; 0 = no foe), **Bearing** (-180 to 180 deg,
  30), **Distance** (10 to 300 m, 120), **Approach** (3 to 120 s, 20), **Foe
  Mood** (Fierce), **Foe Voice** (-6 to 6 st, -1). The foe plays your own banks,
  transposed and a little harsher; Ambush and Rout pick their own side.
- **Mix**: **Footsteps** (100 %), **Armour and Gear** (50), 
  **War Drums** (0), **War Horns** (0), **Camp Sounds** (60), **Camp Beds** (70),
  **Ambience** (40), **Wind** (0). **Army Level** (-24 to 12 dB), **Ceiling**
  (-12 to 0 dB, -1), **Stereo Width** (0 to 100 %, stereo only), **LFE
  Crossover** (80 or 120 Hz) and **LFE Send** (5.1 / 7.1 only).

### The gear popup
Three columns, all automatable: **The Walk** (Route: Advance / Flank L / Flank R;
Route Length 5 to 200 m, Walk Time 0 to 120 s, Journey, Tide, Ebb and Flow),
**Charge** (Step to Tempo, Charge, Charge Time 0.5 to 30 s, Halt At 1 to 120 m;
beyond Distance is a retreat), **Campaign**, **Foe** (Foe Mood, Foe Voice),
**Banners** (bearings I, II, III), **Air** (Ambience, Wind, War Horns, Camp
levels) and **Listening** (Headphones, LFE, Lock Randomness).

### Campaign
**Campaign**: Off, **Patrol**, **Pursuit**, **Siege**, **Invasion**. Legion plans
the legs from the seed (NEW ARMY rolls another; Lock Randomness keeps it), each a
scene with its own mood and the foe from its own side, scaled to **Campaign
Length** (2 to 60 min, 10). **Campaign Clock**: Host Timeline (the song position
picks the moment, bounces match) or Free Run. **Travel** moves the march to new
places. After the last leg it stays there. On the expanded field the campaign is
a strip of coloured legs with a playhead.

Scenes: **Alert** (the foe shows itself, the army slows, Grim), **Ambush** (the
foe springs from a flank, Panicked then Fierce), **Battle** (the foe crosses over
Approach, runs the last third with a horn and a chant, the front ranks meet),
**Aftermath** (the foe falls back, Weary), **Rout** (you flee at 1.55 x Speed;
the foe chases), **Camp** (the army settles round you, Calm, talks and plays
Camp sounds; the Beds play: fire ahead left, talk all round, beasts behind right,
air everywhere; each bed is two crossfaded takes so it never audibly loops).

### Sounds and Build From Input
Twenty-eight slots in eight banks: **Footsteps** (5), **Gear** (3), **Fighting**
(4), **Drums** (2), **Horns** (2), **Camp** (5), **Beds** (4
loops: fire, talk, beasts, air). Click a tile or drop files on a row or tile
(WAV, AIFF, FLAC, OGG, MP3, M4A; up to 3 s, mono); click a loaded tile to replace
or clear it. The popup opens by itself while nothing is loaded, and also holds
**Build From Input**, **Weight** (-12 to 12 st), **Pitch Spread** (0 to 100 %, 50)
and **Variation** (0 to 100 %, 60); every play of a sound is varied.

**Folder** (2.11): the SOUNDS popup has FOLDER... and RESHUFFLE above the banks. Point it at a folder of your own sounds (or drop the folder on its bar) and every bank takes what fits it, from the file names, the sub-folder names below the one you chose, and how each sound behaves; the four beds are matched one by one. Sounds you loaded by hand stay; RESHUFFLE picks others. See VERSIONS.md "point the banks at a folder".

**Build From Input** (the kit's `SkForge.h`): Legion listens to its track and
builds the banks live. The input is cut into hits, voices and textures, and each
bank bends them toward its job (steps, mail, steel, drums, voices, horns, camp
noises, and the fire, talk, beasts and air beds). Empty slots fill first; when
full, the oldest built take is renewed now and then, never while it plays.
**Loaded sounds always come first and are never touched.** Built slots show as
"from input"; dropping a file takes them. Off: only loaded sounds play. The
footer's INPUT shows the level and how many slots are built. Sounds and built
takes are saved with the session.

### The field (the map), heading-up
Seen from above with the way the army marches **up**; you stand low, so most of
it is ahead. The ground scrolls at the army's pace, with each environment's
scenery (road, trees, rocks, paving, houses, carpet and pillars, pools, dunes,
bridge deck). Your army: kite shields in banner colours (I blue steel, II brass,
III green); the foe: crimson shields, its own banner and a wedge to where you
hear it from, sparks where the lines meet. In camp, night falls, with tents and
the fire. Drag a banner to aim it, the foe's banner to place the foe, the field
for distance and wheel; double-click resets.

### Latency and tail
About 1.5 ms (limiter look-ahead). Tail 8 s, reported to the host. Mono, stereo,
5.1 or 7.1 in; stereo (can be binaural), 5.1 or 7.1 out.

### Presets
35: Init, Column on the Road, Weary Retreat, Parade Ground, Forest Patrol,
Mountain Pass March, Through the Streets, Muster in the Hall, Snowbound Column,
Desert Host, Crossing the Bridge, Charge Across the Plain, Shield Wall Melee,
Surrounded, Panic in the Camp, Siege of the Gate, Victory March, Marching in the
Dark, Walk Among Them, Flanking the Host, Closing In, Raiders at the Ford, Two
Armies Meet, Campaign: Patrol, Campaign: Pursuit, Campaign: Siege, Campaign:
Invasion, Foe on the Ridge, Battle Line, Ambushed in the Forest, Rout, After the
Battle, Night Camp, Camp in the Pass, One Giant.

### Code
- `Legion/Source/LegionDsp.h`: plain C++ engine (namespace `lgn`), a fixed pool
  of 48 bodies (32 yours, 16 the foe's) each with ten sound voices (no
  allocation in `process`); the campaign (`planCampaign`), scenes
  (`enterScene`, `foeControl`), each army's mood blended between scenes; the
  kit's `Spatial`, `BinObj`, `Fdn8`, `Limiter` and `SkForge`.
- `Legion/Source/LegionParams.h`: parameters, banks, 35 presets and `?` help.
- `Legion/Source/LegionProcessor.*`: `LegionTraits` (`hasMemory`, free).
- `Legion/Source/LegionEditor.*`: the wide Hand (`skc::wideHand`), the field as a
  `MapBase` (with `enableExpand()`) and the kit's `SoundBank` in the SOUNDS popup.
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

## Legion 3.0.0: no voices, and a second Hand

Legion is for foley and ambience, so the Voices bank, the Voices dial and the shouts and chants are gone (Foe Voice is now Foe Pitch; the camp's talk bed is a far-off murmur). Banks: Footsteps 5, Gear 4, Fighting 4, Drums 2, Horns 2, Camp 5, Beds 4 (26 slots). Everything that was in the gear's window is on a second Hand, switched with the ARMY / CAMPAIGN buttons on the plate: THE WALK (Route, Journey, Route Length, Walk Time), THE SURGE (Tide, Ebb, Step to Tempo, Charge, Charge Time, Halt At), THE CAMPAIGN (Campaign, Length, Clock, Travel, Change Time), FOE, BANNERS (Foe Mood, Foe Pitch, the three banner bearings), THE AIR (Camp Sounds, Camp Beds, Ambience, Wind) and THE LISTENING (LFE Crossover, Headphones, LFE Send, Lock Randomness, LISTEN FOLDED). War Horns joined THE DIN. **MAJOR: old sessions do not load the same.**
