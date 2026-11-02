# Batch II: Gauntlet, Castbound, Leviathan, Loot, Lich and Portal

Six more VST3 effects on the Summoner Kit, with the same presets, user presets,
bypass, Ceiling limiter, Lock Randomness and stereo / binaural / 5.1 / 7.1 output
as the first six.

All seven open in the **Codex** frame so Batch II stands apart: pages on the
left, the map on the right, gilt-cornered panels, bookmark tabs, diamond
slider thumbs and a "Book II" seal by the title. Both Classic and Grimoire
styles work in it.

## Gauntlet - four rites, four effects
A chain of four slots, each holding a small ritual you play with the mouse.
Nothing plays by itself: a rite nobody is playing rests and lets the sound
through. Click a slot in the chain to play it (its settings open on the left);
click its arrow to change it. Drawn in thin lines like Warband's map.
- **The Wisp Circle (delay)**: click inside the circle to cast a wisp (up to
  12 at once). Every strike on the ring is an echo, on the beat grid: the top
  brighter, the bottom warmer, a rune an octave up. The mark where it struck
  pulses when its echo plays. Grains last up to 2 s, and up to 64 play at once.
- **The Drowned Well (filter)**, fishing like Stardew Valley: hold to charge
  the cast and let go (power is depth, and depth is the cutoff). When the "!"
  shows, click. Then the creature fights in a column beside the well: hold to
  lift your light, let go to let it sink, and keep the creature inside it to
  fill the binding meter (losing it drains the meter). In the fight the
  creature IS the filter: its height is the cutoff, and it darts on the beat
  (Tug Groove), so the sound jumps with it. The line's resonance builds as you
  bind it and squeals when it escapes your light; binding it rings the filter
  open. Deeper casts and Fish Strength hook wilder things (from a pale eel to
  the well's own heart) with a smaller light. Space casts quickly.
- **The Brazier (saturation)**: click a sigil to offer it to the fire (Ember
  tube, Bone fuzz, Frost fold, Venom octave, Moss tape); hold and circle the
  bowl to stoke it (heat is drive). Too hot and it hungers: feedback and
  crackle. Right-click the bowl to smother it. It all cools off.
- **Bone Casting (stutter)**: click the altar to cast three bones; on the next
  beat they become a stutter (slice, effect, hold). Pairs reverse, runs
  ratchet, three alike stop the tape. Click a bone to keep it and cast the
  rest. **Keep Playing** (its settings) keeps the stutter going, a fresh slice
  every hold, until you cast again or right-click the altar.
- **???** There is a fifth rite. It is not listed anywhere until it wakes.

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
Click the card or **PLAY**; drag **DRAG LOOT TO DAW** out like Castbound.

## Lich - your voice, undead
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
- **OUT**: **Input** (Voice or Instrument), **Clean Input** (Gate, De-Ess, **Auto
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
- `SkProcessor.h`: `loadMemory` / `readMemory`, and an optional
  `Dsp::setTransport (bpm, ppq, playing)` for tempo-synced engines (Gauntlet).
- CI: `.github/workflows/build-gauntlet.yml`, `-castbound`, `-leviathan`, `-loot`, `-lich`, `-portal`.
