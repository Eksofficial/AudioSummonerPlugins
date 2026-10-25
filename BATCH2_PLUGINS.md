# Batch II: Gauntlet, Castbound, Leviathan and Loot

Four more VST3 effects on the Summoner Kit, with the same presets, user presets,
bypass, Ceiling limiter, Lock Randomness and stereo / binaural / 5.1 / 7.1 output
as the first six.

Castbound, Leviathan and Loot open in the new **Codex** frame so Batch II stands
apart: pages on the left, the map on the right with a row of faceted gem knobs
under it, gilt-cornered panels, bookmark tabs, diamond slider thumbs and a
"Book II" seal by the title. Both Classic and Grimoire styles work in it.
Gauntlet keeps the original frame and turns its map into an arcade.

## Gauntlet - four effects, four games
A chain of four slots. Each slot holds a game, and the game's state is the
modulation, so you play the effect instead of turning its knobs. Click a cabinet
in the chain to watch that game; click its arrow to swap the game.
- **Ricochet (delay)**: a ball bounces in a box and every wall it hits fires a
  grain of delayed audio from there (floor darker, ceiling brighter). *Pinball*
  locks the bounces to the host tempo with a Bounce Pattern (1:1, 2:3, 3:4... so
  you get polyrhythms); Gravity and the Bumper add chaos. *Drop*: every input hit
  drops a ball that replays that moment on each bounce, faster and quieter.
- **Fishing (filter)**: the hook's depth is the cutoff. It casts, the bobber bobs,
  a fish bites and fights: tugs and line tension push the cutoff and resonance
  until you land it (the filter opens) or the line snaps. Auto Fish plays itself;
  turn it off and click to cast and strike.
- **Alchemy Cauldron (saturation)**: five ingredients (Ember tube, Bone fuzz,
  Frost fold, Venom octave, Moss tape). Stir rotates which one dominates; click a
  jar to drop a dose that dissolves; Boil Over adds feedback and popping bubbles.
  Drag the pot: up/down heat, sideways stir.
- **Dice Tower (stutter)**: on the beat the dice roll. With luck they pick the
  slice length, the effect (repeat, reverse, half speed, double speed, fading
  stutter) and how long it holds.

## Castbound - one sound becomes a whole spell
Drop a sound on the map (or click the sound card), press **CAST**, then drag the
scroll (**DRAG SPELL TO DAW**) onto a track: it is the finished spell as a WAV.
Right-click the scroll to save a copy instead. The render refreshes by itself a
moment after you change anything.
- Five stages: **Charge** (grains of your sound gather round you, rising),
  **Cast** (your sound, whole), **Projectile** (a granular trail that really
  flies: distance, air and time of flight, so the doppler is true), **Impact**
  (slowed, driven, a body thump and a crack) and **Aura** (a shimmer tail and the
  element's texture).
- **Element**: Arcane, Fire, Frost, Shadow, Storm or Holy colour every stage.
- **Outgoing** or **Incoming** (it flies at you and hits). Drag on the field to
  move the target. **Trigger: Input Hits** casts on every hit of the track.
- Your sound is saved with the session. With none loaded a built-in spark is used.

## Leviathan - one sound below the surface
The input under water (depth darkens and muffles it, a pressure pump squeezes,
refraction wobbles it) inside a living sea: Minnaert bubbles (the input can
breathe them), sonar pings and their echoes, and a creature: Whale Song, the
Leviathan (it answers you), Dolphins or a Ship passing overhead. Creatures arrive
after their time of flight through water. **Creature Uses Input** voices the
whale or the Leviathan with your own sound. Five spaces, each with its own tail
and sounds. **Submerge** is automatable for dives; crossing the surface splashes.
Drag the map up/down to dive, sideways to move the creature.

## Loot - any short sound becomes loot
Coin, Gem, Level Up, Menu, Power-Up, Heal, Unlock or Error, at a **Rarity** from
Common to Legendary (more notes, a closing chord, a thump and a wide shine). Your
sound plays on every note, pitched to it, with Chime, Sparkle, Shine, Thump and
8-Bit layers. Drop a file, or **ARM INPUT** and the next hit becomes your sound.
Click the card or **PLAY**; drag **DRAG LOOT TO DAW** out like Castbound.

## Renders
Drag-out renders go to `Audio Summoner/Renders/<Plugin>` next to the presets
folder (the newest 24 are kept).

## Code
- `Common/Source/SummonerKit/SkRender.h` (new): loading dropped files into the
  engine's memory, offline one-shot renders on a background thread, the drag chip
  and the sound card.
- `SkUI.h`: the Codex frame (`EditorSpec::frame = 1`), new emblems, up to 5 tabs.
  The original plugins don't set it and look the same as before.
- `SkProcessor.h`: `loadMemory` / `readMemory`, and an optional
  `Dsp::setTransport (bpm, ppq, playing)` for tempo-synced engines (Gauntlet).
- CI: `.github/workflows/build-gauntlet.yml`, `-castbound`, `-leviathan`, `-loot`.
