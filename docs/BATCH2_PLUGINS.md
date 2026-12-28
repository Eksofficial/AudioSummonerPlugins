# Batch II: Gauntlet, Castbound, Leviathan, Loot, Lich and Portal

Six more VST3 effects on the Summoner Kit, with the same presets, user presets,
bypass, Ceiling limiter, Lock Randomness and stereo / binaural / 5.1 / 7.1 output
as the first six.

All seven open in the **Codex** frame so Batch II stands apart: pages on the
left, the map on the right, gilt-cornered panels, bookmark tabs, diamond
slider thumbs and a "Book II" seal by the title. Both Classic and Grimoire
styles work in it.

## Gauntlet 2.0 - a rhythm run on your own track
The plugin finds the hits in the audio coming in and sends them down four
lanes; you strike them as they arrive and each strike throws that lane's
effect onto that exact hit (design: `retired/Gauntlet/REWORK_GAUNTLET_DESCENT.md`).
- **Lanes**: Wisp (echo throws, from the highs), Well (a resonant sweep on
  sustained sound; its held notes are a path you steer), Brazier (heat from
  the lows: tube, fuzz, wavefold, bitcrush; overheat chokes), Bones (stutter
  from the mid body; three strikes cast a rune). The ??? lane (the Hungering
  Rune) wakes as a boss after three rounds at 90 %+.
- **Playing**: keys `D F J K` (click the map first so it hears them) or click
  a lane; hold for held notes; drag on the Well lane, or right-drag anywhere,
  to steer its path; Space strikes the ??? lane in a boss round only (so it
  stays the host's transport otherwise). Perfect / Good / Late show on the
  line. The audio is delayed by the Lookahead (reported as latency);
  Prediction gives zero latency from earlier bars.
- **It plays by itself**: the Familiar plays the lanes you leave (skill
  0-100 %); the selected take plays back when you are not playing, so renders
  match what you played. Takes and best scores are saved with the project.
- **The run**: streak tiers 1x-8x add Fury layers (width, reverb bloom,
  drive, octave halo, Ascension for 8 beats); a broken streak falls. Rounds of
  8 bars each carry a trial; clear it and pick one of three perks (perks are
  parameters, so renders hear them).
- **The look** (`SkInk.h`): black ground, a gold Lorenz butterfly behind a
  perspective highway (faster and fuller with the tier, spun up by Ascension,
  collapsing in the Fall), ring notes, curved held notes, an ink bloom in the
  lane's colour on each Perfect, a thin monospace HUD (equations, streak,
  score, the trial, Fury layers, lane state, the take). Paint cost is watched
  and the quality steps down (and the frame rate from 60 to 30) when it runs
  over.
- **Pages**: RUN (the four takes: select, REC, clear a lane or all, NEW RUN;
  bests; perks held), CHART (lookahead, prediction, sensitivity and band per
  lane), PLAY (Familiar, skill, input offset, take), WISP (Wisp and Well),
  FIRE (Brazier and Bones), FURY, PERKS (and ???), OUT. Knobs: the four lane
  mixes, Familiar skill, Dry/Wet, Output.

## Castbound - one sound becomes a whole spell
Drop a sound on the map (or click the sound card), or press **ARM INPUT** and
play something on the track: it is recorded as your sound and cast. Press
**CAST**, then drag the scroll (**DRAG SPELL TO DAW**) onto a track: it is the
finished spell as a WAV. Right-click the scroll to save a copy instead. The
render refreshes by itself a moment after you change anything.
- Every layer is made from your sound, so each sound makes a different spell.
- Five stages: **Charge** (grains of your sound gather round you, rising, over
  a riser of your sound scrubbed through a rising band),
  **Cast** (your sound, whole), **Projectile** (a granular trail that really
  flies: distance, air and time of flight, so the doppler is true), **Impact**
  (slowed, driven, a body thump and a crack) and **Aura** (a shimmer tail and the
  element's texture, cut from your sound: crackle, ice glints, reversed zaps,
  a slow chord of it, or a deep rumble).
- **Element**: Arcane, Fire, Frost, Shadow, Storm or Holy colour every stage.
- **Outgoing** or **Incoming** (it flies at you and hits). Drag on the field to
  move the target. **Trigger: Input Hits** casts on every hit of the track.
- Your sound is saved with the session. With none loaded a built-in spark is used.
- ARM INPUT records from the first sound after you arm it until you go quiet
  (up to 6 s). With Lock Randomness on, nothing is recorded.
- **SAVE SOUND...** in the gear saves your sound as a WAV (1.22.0).
- Since Reaver 2.5.0 all of this is also Reaver's Spell mode (`docs/REAVER.md`); Castbound stays until it is retired.

## Leviathan - one sound below the surface
The input under water (depth darkens and muffles it, a pressure pump squeezes,
refraction wobbles it), where something lives. Everything down here is made of
your sound: with no input the sea is still. Your sound rings the sonar and the
place (the abyss, kelp clicks, the trench, a groaning hull, cracking ice), and
voices the creature: the **Drowned Choir** (your sound as a slow, wrong chord),
the **Leviathan** (two and three octaves down, growling), **Whispers** (your
sound backwards, circling you) or the **Deep One** (a vast groan far below).
**Answer** sets how often it replies to your last phrase (Always to On Command; **Replies After You** off makes it join in live). Creatures arrive after
their time of flight through water. **Submerge** is automatable for dives. Drag
the map up/down to dive, sideways to move the creature.
The encounter (1.3.0): **Lurking**, **Stalking** (it closes in while you play) or **World Serpent** (dormant, stirring, rising, surfacing, coiling, sinking), with **Coil** (it circles you, its body trailing round you) and **Surge** (the surfacing: water snaps open, the mix ducks, the tail blooms). SUMMON starts a cycle; CALL IT and CALL A WHALE work with no input.
The voices of the deep (1.2.0, in place of the bubbles): **Whale Song** (whales
sing your sound back from far away, stretched slow, an octave down, rising and
falling, and another answers from the other side; CALL A WHALE), **Undertow**
(the current drags your sound: its pitch sags as it pulls and the whole sound
swirls around you) and **Siren** (a ghostly lure an octave above you,
shimmering and drifting around you).

## Loot - any short sound becomes loot
Coin, Gem, Level Up, Menu, Power-Up, Heal, Unlock or Error, at a **Rarity** from
Common to Legendary (more notes, a closing chord, a thump and a wide shine). Your
sound plays on every note, pitched to it (kept within an octave so it sounds
like itself) and left to ring, with Chime, Sparkle, Shine, Thump and 8-Bit
layers. Drop a file, or **ARM INPUT** and the next hit becomes your sound.
Chime, Sparkle and Shine can each be your own sound too (LAYERS page): the
chime plays it on every note, sparkles are tiny high flecks of it, and the
shine rings it out after the last note.
Click the card or **PLAY**; drag **DRAG THIS LOOT** out like Castbound.

**3.0.0:** a wide Rite window (880 x 640) that lays itself out (`LootEditor.h` has the map): Kind strip, one track for
Rarity and Rarity Blend (`LootEditor.cpp`, `RarityTrack`), card and notes, four layer rows, Flavour, six dials. The sets (six
rarities, eight takes) are rendered when the mouse is on their scroll (`SetChip`); one that was never dragged is deleted.
Undo lives in `LootProcessor` (settings, seed, sounds), so it survives closing the window. PLAY restarts every random
stream from the seed (it equals the dragged file); Input Hits run on. Left as they are: Input Hits have no velocity or
sensitivity, 8-Bit does little under 20 %, own sounds are not tuned or levelled by ear.

**3.2.0, takes (`LootTake.h`):** a seed with its top bit set is a new take: one of eight melodies per Kind (`melody()`), four rhythms
(`when()`), five colours (`Dsp::lookOf()`: what leads, note length, an octave on top) and three places for the sparkle. Seeds without
the bit (all from before) play the old way, to the sample. So pass a Loot seed with `setWholeSeed()`, never `setSeed()`, which clears
the bit. `take::eight()` makes the set for 8 TAKES, `take::next()` the seed for ANOTHER TAKE. Rules a melody keeps: the same number of
notes and last note; Level Up, Menu and Power-Up climb, Heal never repeats a note, Error falls (`tests/t_takes.cpp` checks them).
Loudness: about nine takes in ten are within 1.5 dB of PLAY over all presets; Corrupted ones can fall up to 5 dB when the stutter
catches a quiet moment.

## Lich - your voice, undead
(1.18: mix-ready. **Polish** (adaptive noise expander, band-limited airy layers, soft top), **Leveler**, **Glue** and **Weight** (gear popup), K-weighted Auto Level that lands 2 dB above you, bass-safe limiter (latency about 48 ms), Rot default 0; 36 presets remade, named by creature, level within 2.2 dB of each other. See VERSIONS.md.)
(1.14: **Pitch Tracking** (Input pane, default On = unchanged). Off skips the YIN detector and everything that follows it: Voice mode is treated as Instrument (plain overlapping grains, Throat on the spectral shifter), Pitch/Second/Harmony/Doubles are fixed semitone offsets from the input as it is, the sub is the shifted input (no synthesised sine), the Construct no longer retunes to its monotone, the pulse marks use a fixed 8 ms period, and the pitch readout is blank. Output does not depend on the played pitch.)
(1.13: Bark removed. **Creature** (0 bypasses the creature voice, your own goes through), **Clarity** (your own consonants back over it) and the Matterize-style **Slam** stage (Slam, Squash, Punch, Crunch, in the gear's pop-up).)
Pick a **Creature**: Ghoul, Wraith, Lich, Banshee, Revenant, Demon, Dragon,
Orc/Troll, Goblin, Insectoid (a buzzing voice), Eldritch (many mouths) or
Construct (a dead monotone, tuned to your pitch). Each has its own throat,
growl, voices of the dead and decay. Your pitch is tracked, so shifts stay
clean (every pulse is re-spoken, 1.4.0) and the sub, the Death Growl and the
Construct follow it. **Input** (Voice or Instrument, OUTPUT page) says what you
feed it; the engine has a fixed 40 ms latency. **Pitch**
moves the voice and its throat together; **Throat** moves the voice's own
shape (a 20-band formant shifter: down = bigger, without sounding slowed
down). The **Ribcage** is a hollow chest it rings in, **Rasp** is grit, **The
Dead** four detuned echoes of you around the room. The skull's jaw moves with
you, each creature has its own skull; drag up/down for pitch, sideways for
rot. Works in stereo, binaural and 5.1/7.1. 32 presets (Undead, Demonic,
Beast, Eldritch, Machine).
- **CREATURE**: creature, Ribcage, Rasp, and **Growl** (Vocal Fry, Death
  Growl, Roar, Gargle, Hiss).
- **VOICES**: **Sub** (one or two octaves down; synthesised from your
  tracked pitch while you sing), **Doubles** (1 to 8 copies, **Looseness**
  from a tight double-track to a ragged crowd; drawn as ghost skulls),
  **Harmony** (-Octave, -Fifth, Tritone, Minor 3rd, Fifth, Octave) and
  **Spirit** (an airy ghost an octave up).
- **SPELLS**: **Chorus**, **Tremble**, **Hex** (ring modulation) and **Grave
  Echo**.
- **BEYOND**: **Second Voice** (another creature under the first, with its
  own pitch and level; drawn as a second skull), **Pre-Whisper** (your words
  reversed and whispered, swelling in just before you say them; while it's on
  the plugin reports 0.4 s more latency and the DAW compensates),
  **Possession** (pitch jumps, octave drops and stutters, more and wilder
  with the amount; the skull shakes) and **Rot** (tape wow and flutter,
  dropouts, lost bits; **Rot Over Time** lets it creep in, RESTORE brings it
  back).
- **GAME** (1.5.0), made for sound design: **Barks** (Attack, Pain, Death, Alert,
  Taunt: a pitch, throat, growl and rot gesture that plays when a word starts
  after a silence, or on FIRE BARK), **Variation** (every phrase is a slightly
  different take; RESEED changes the sequence), **Size** (Small to Colossal) and
  **Tier** (Minion, Elite, Boss: more weight, the Dead, doubles, a lower second
  voice), **Distance** (quieter, duller, more room) with an **Environment**
  (Tomb, Cave, Hall, Forest, Open), and **Idle** (Breath, Wheeze, Purr, Snore
  while you are silent, through the same throat; needs no input).
- **OUT**: **Input** (Voice or Instrument), **Pitch Tracking** (On/Off), **Clean Input** (Gate, De-Ess, **Auto
  Level**, which keeps the creature about as loud as you whatever the settings),
  then the output.
- The look (1.5.0) is a woodcut: black ink and one vermilion, a cowled figure
  with a single burning eye between hatched hills, in a halo of runes. The eye
  opens with your voice, the fur bristles with the growl, the Dead are rings of
  runes, rot chips it away; each creature has its own head, the room and the
  distance show in the scene.
- 1.1.0 removed Whisper (the breathy double) and its BREATH page.
- Kit: an engine can now change its latency while it runs (optional
  `Dsp::maxLatencySamples()`); the host is told on the message thread.

## Portal - cross from our world into another
A 3D panner: direction, height, distance, air, time of flight (true doppler)
and a little room, rendered for stereo, binaural or 5.1/7.1. A **Gate** stands
at a direction and distance. **Crossing** (0 - 100 %) is how far across you
are: 0 is our world, 100 is deep in the other **Realm** (Void, Drowned,
Ethereal, Burning or Mirror) with the sound spiralled in to the gate. It is
the main control and is automatable.
Burning is your sound in the heat haze, saturated warm and flickering like a
flame; Mirror is backwards shards, metallic, with its side of the room flipped.
**Mode** says what moves Crossing: **Hold** (it stays where you set it),
**Loop** (it swings from there to 100 % and back, free or tempo synced),
**Teleport** (pulled into the gate, held for **Time Inside**, thrown back out;
on the button) or **Teleport on Hits** (on every input hit). **Orbit** spins
the sound around you, in whole turns per Loop Time, in any mode.
**Transition** (a fifth Mode): CROSS plays Crossing as a one-shot event of a
chosen **Length** (seconds, or **Bars** of the host tempo; 120 BPM when unknown),
**Curve** (Linear, Ease In, Ease Out, S-Curve, Slam) and **Direction** (to the
other world, back, or there and back, resting **Time Inside** on the far side).
The crossing only transforms your sound: it is swept through a rising (then falling) resonance as it is pulled in and as it comes out, and the wormhole and the realm do the rest. Portal adds no sound of its own: silent in, silent out. **Generated Layer** (default 0, off) is an opt-in synthesised rise, hit and arrival on top. Afterwards Crossing rests at the
end value (the Crossing knob is the near side). **Start with Host** begins it
whenever the host starts. Portal is a real-time effect (1.10): it crosses whatever
plays on the track. There is no ARM, LOAD, own sound or drag-out render any more.
Test: `Portal/tests/t_transition.cpp` (a test chord stands in for the track).

**1.11:** three more realms (Shattered, Inverted, Dreaming) and *Strange*, which tears any realm with a drifting tape and a wandering ring modulator. 0 is the old sound.

## Renders
Drag-out renders go to `Audio Summoner/Renders/<Plugin>` next to the presets
folder. Only the newest few are kept while the window is open, and when it
closes every render you didn't drag into your DAW (or save a copy of) is
deleted. Dragged ones are kept, because many DAWs play the file from there.

## Code
- `Common/Source/SummonerKit/SkRender.h` (new): loading dropped files into the
  engine's memory, offline one-shot renders on a background thread, the drag chip
  and the sound card.
- `SkUI.h`: the Codex frame (`EditorSpec::frame = 1`), new emblems, up to 5 tabs.
  The original plugins don't set it and look the same as before.
- `SkCapture.h` (new): ARM INPUT for the one-shot plugins (Castbound,
  Loot): records the next thing played into memory slot 0.
- `SkProcessor.h`: `loadMemory` / `readMemory`, an optional
  `Dsp::setTransport (bpm, ppq, playing)` for tempo-synced engines (Gauntlet),
  and optional `Dsp::saveExtra()` / `loadExtra()` engine state saved with the
  session (Gauntlet's takes; see `KIT.md`).
- CI: `.github/workflows/build-gauntlet.yml`, `-castbound`, `-leviathan`, `-loot`, `-lich`, `-portal`.

## Loot 2.2.0 additions: Rarity Blend, Mythic, Flavour
**Rarity Blend** moves the rarity between two steps (-100 to +100 %); the note pattern follows the nearest step, the scale of everything else (sparkle rate and decay, the shine, the tail, the thump, the length of a note) follows the blended value `rarityF` (0 to 5). **Mythic** is rarity 5: Legendary's notes with `rarityF` 5 (thump x1.25); since 3.0.0 a second thump on the chord and 4 answering notes an octave up (2 for Menu and Error). **Flavour** (Pure, Cursed, Corrupted, Divine, Ancient) is a stage on the loot bus after the tail is mixed in and before the level and the dry input: Cursed (a 4.5 Hz tremolo up to 40 %, a low-pass falling to 2.8 kHz, a 4 ms wobbling delay mixed in), Corrupted (sample-rate hold up to 6, 12 down to 5 bits, a stutter of the last 60 ms for 0.1 to 0.35 s about 2.5 times a second at full amount), Divine (+air above 4 kHz, two chorus delays of 8 and 11 ms), Ancient (a 6 ms delay with a 0.7 Hz wow, a low-pass falling to 3 kHz, dust). Pure is bit for bit the old sound. Tests: `tests/t_rarity.cpp`.
