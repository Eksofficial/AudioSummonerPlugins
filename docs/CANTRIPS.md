# Cantrips: the small Audio Summoner plugins

Cantrips are small, free VST3 effects and sound makers on the Summoner Kit (presets and user presets, a small sigil beside every
preset name, Ceiling limiter, Lock Randomness, stereo / binaural / 5.1 / 7.1). Two frames:

- **Cantrips** (below): one screen with a pixel-art scene, a few bars and one big button. Plugins in `plugins/cantrips` and Wayfarer.
- **Rites** (Cantrips II, Cantrips III and Vessel): a vector ritual circle for a face, sigil dials on its ring.
- Retired ones (Alembic, Polymorph, It's Coming, Sporedom, Distance) live in `retired/` and are short notes below.

Everything that shapes the sound is a saved, automatable parameter, so renders and bounces always match what you heard. Free; no key.

## The cantrip frame (pixel scene)
- Window: 480 x 420 at design size, scaling in half steps (1x to 3x) so the pixels stay crisp. The scene is drawn at 224 x 126.
- Branding: the seal (a faint gold wax fill) with the plugin's emblem, "AUDIO SUMMONER" above the Cinzel title, a gold CANTRIP ribbon,
  gilt corners each with a pixel-square dot, and the diamond footer. Values and readouts use a 5 x 7 pixel font (not scaled by the text scale).
- `*` (or the gear) opens the settings drawer: its rows sit in cards (chamfered corners, a gold diamond, a roman numeral and the page name;
  a long page tightens its rows). `?` explains the cantrip. Presets carry a small sigil beside the name.
- Code: `Common/Source/SummonerKit/SkCantrip.h` (frame, pixel font, sprites, scene, controls). Build them with the "Build Cantrips" workflow.

## The Rite frame (ritual circle)
- `Common/Source/SummonerKit/SkRite.h`: a dark window (560 x 612 design size, scales smoothly from 0.7x to 2.5x, all vector), a ritual
  circle for a face, **sigil dials** standing on its ring (drag up and down, double-click for the default, choices step), one row of big buttons
  and a drag-out chip under it. Gilt corners with the family dot, a faint wax fill in the mark, IM Fell English SC and Spectral for text,
  and a credit line at the foot (the preset name and output mode sit above it).
- The gear opens the settings drawer (cards, as above; pages where it is long), `?` explains the rite. Most Rites render files you take into your
  engine's project (the chip). Builds: "Build Cantrips II", "Build Cantrips III" and "Build Alternative".

## Gnomicide - a horde of tiny gnomes made of your sound
(1.6.3; 12 presets; a live effect.) Bars: **Horde** (1 to 200), **React**, **Squeak** (how small they sound) and **Mix** (0 = only your track,
100 = only the gnomes, 50 = both at full level), plus **SMASH**. **Mood** (Curious, Mischief, Panic, Fury, Joy) is set by presets and automation.
Every gnome syllable is a grain of your track played fast through a little vowel, or gnome babble that follows your track's rhythm
(**Babble**, in the drawer: babble is best for drums and music). With **Mimic** (drawer) they say what your track says: each gnome takes your last
phrase and plays it back in pieces, tiny and very high. Small hordes talk in phrases; big ones become a crowd. Only peaks of your track scare
them (**React** sets how high, about -1 to -9 dB; 0 = never): a beat late they shriek, run, go silent... and someone says "ow".

With **Moods Change** on (the drawer), their mood follows what happens: a peak makes them panic, a smash makes a big mob furious (a small one
panics), and afterwards they wonder what happened; clicking a gnome makes them happy; a long silence makes them curious. Then they settle back to
their Mood. The footer shows the gnome count and the mood they're in.

**Click a gnome** to make it happy: it hops with a little heart, giggles, and the ones nearby cheer. **SMASH** (or right-click a gnome) drops the hammer
on one: a squeak, the hit, the shards, the gasps (a furious mob cheers), and last of all the hat lands with its little bell. Sometimes the gnome
survives and limps off. Automate the **Smash** switch to smash at the same spot every time.

- Drawer, page Gnomes: **Chatter** (how loud and busy), **Mimic**, **Babble**, **Moods Change**, **Distance** (at your feet or far across the
  garden: quieter, darker, more reverb), **Smash Level**. Page Output: **Output**, **Ceiling**. Button: RESEED (a new seed; Lock Randomness keeps one).
- Presets: Garden Party, Curious Few, Mischief Makers, Gnome Stampede, Angry Mob, One Small Friend, Distant Village, Only Babble, Fury Practice,
  Happy Little Choir, Parrot Gnomes, Moody Mob. Mono or stereo in; 5.1 and 7.1 place the gnomes around you. About 1.5 ms latency (the limiter).

## Mimic - open chests; every item is an effect on your track
(1.8.3; no factory presets: the item you wear is the sound; a live effect.) Press **OPEN** and a random chest trembles (longer for rarer items, and
the light leaking out flickers through the rarities before it settles), then
bursts open: beams in the item's colour, the item rising, a fanfare of bells
(more notes, a closing chord, a thump, a shine of your own track and a rain of
coins the rarer it is). The item is worn at once: its affixes become the
effect on your track. Two bars: **Effect** (how much you hear) and **Fanfare**
(the level of the chest sounds). Drawer: **Output**, **Ceiling**, RESET (empties the stash, the pity counter and the found list and takes off the item).

- Rarity: Common, Uncommon, Rare, Epic, Legendary, Mythic - more affixes and
  stronger amounts the rarer it is, but every roll is kept mixable.
- Chests: Wooden (warm echoes, filters, tremolo), Iron (crushed, metallic,
  stuttering), Gilded (shimmer, space, chorus; better odds), Cursed (reversed,
  drowned, pitched down; big rewards, more mimics).
- Mimics: sometimes the chest bites, and your track gets chewed. Click it until
  it gives up - it drops a Rare or better.
- Stash (6 slots): + keeps what you're wearing. Click a stash item to **stack** it: its
  affixes add to what you wear, so effects pile up (two of the same add up,
  never past full strength). Right-click it to wear it, **solo** it (hear only
  that item) or throw it away; click STASH to solo what you're wearing. The pity
  meter guarantees an Epic within 20 chests, and the footer counts the affix /
  rarity combinations you've found (out of 90). A mimic you ignore leaves after about 12 s and drops nothing. Tail up to 8 s.
- The item is stored as parameters (rarity, its affixes and amounts), and the
  stack as one amount per affix (Stack: Echo ... Stack: Ring), so a project
  always sounds the same, and both can be automated.
- Affixes (shared with Bonecrawl, `SkAffix.h`): Echo, Reverb, Pitch Up, Pitch
  Down, Crush, Drive, Muffle, Shimmer, Chorus, Tremolo, Stutter, Reverse,
  Drown, Wide, Ring.

## Bonecrawl - a little dungeon crawl where your gear is the effect
(1.9.3; 8 presets; a live effect; free for now, may become paid.) A hooded cultist fights on their own in a torch-lit crypt seen at an angle:
fire bolts at range, a ring of fire that leaves the ground burning when
monsters crowd in, a step back when hurt, a potion when low. They pick up loot
and take the stairs on their own. Skeletons and fiends come with your track:
louder parts send more of them, and hits send skeletons. Kill enough and the
gate on the stairs rises. Each floor is harder, every fifth has a boss (the Pit
Lord), elites (gold name) drop better loot. Monsters drop often: coins from
most, potions now and then, gear from about a third of skeletons and half the
fiends (better from fiends and elites, four pieces from a boss). Dying costs a
quarter of your gold and a floor. The look changes every five floors (crypt,
mossy catacombs, burning depths).

The game (`BonecrawlGame.h`) and the painter (`BonecrawlArt.h`) are plain C++
with no JUCE, so they can be run and rendered offline. The painter keeps each
pixel's height so torches and fire can light the room, and it gives the editor
the text (numbers, names, banners) to draw on top.

Your five pieces of gear are the effect on your track, one affix each:
weapons drive, crush, ring or stutter; rings echo, reverse, tremble or
chorus; amulets reverberate, shimmer or drown; boots widen, pitch up (+3 to +12 st by strength), chorus or tremble;
helms muffle, pitch down (-3 to -12 st) or crush. Rarer gear sounds stronger and
makes you stronger (damage, armour, speed). Loot goes in your bag: click it to
equip (the old piece is sold), right-click to sell. Right-click a piece of gear
to reroll it for gold. Potions drop from monsters; the POTION button heals half
(five at most; the cultist drinks one when low).

Your sound only changes when you equip something, and the gear is stored as
parameters (a choice, an amount and a rarity per slot). **REST AT CAMP** (a saved switch) is only possible when no monster is in the room.
At camp the fire heals you quickly, the merchant sells potions, the chest
gambles for a piece of gear (Uncommon or better; your bag must be empty) and the anvil upgrades one of
your pieces a rarity (stronger sound, stronger you); prices rise with the floor. Drawer: **Effect** (how much of the gear you hear), **Battle Sounds**
(the level of the fight; **0 by default**, so the dungeon is silent and only the gear is heard), **Output**, **Ceiling**, the output options, **NEW RUN**
(starts over) and **RESTORE RUN PROGRESS** (puts back the gear you last chose yourself from the bag, the anvil or a reroll, after trying presets; after NEW RUN also the run you left, until you choose new gear). The run (level, gold, depth, bag) is
saved with the project. Presets set the gear only, never the run: Fresh Recruit, Veteran's Kit, Lich Slayer, Drowned Depths, Silent Dungeon
Crawl, Berzerker's Frenzy, Astral Paladin, Shadow Assassin. Latency 1.5 ms (the limiter).

## Bramble - bush foley made of thousands of tiny leaf contacts
(RETIRED 2026-12-28: moved to `retired/Bramble` (last 1.11.1), not built.)
(1.3.3; 15 presets; stereo output.) A sound generator for games and film: the bush makes the sound, your track
only matters as a trigger. Every leaf contact is a very short click through
its own little resonance (its pitch and brightness), scattered in time, many
faint and a few clear ones. That's how real foliage sounds, and it is never
filtered noise. Dry leaves crackle, grass blades swish, pine needles tick,
reed stems knock.

- **Bush**: Shrub, Hedge, Tall Grass, Dry Bramble, Pine Bush, Reeds. Each sets
  its own leaf size, stiffness, wood and density; **Amount** (sparse to
  dense), **Leaf Size** (crisp to floppy) and **Dryness** (green to autumn)
  fine-tune from there.
- **Creak**: branches bending, stick-slip pulses through woody resonances that
  stretch up as the branch is bent. **Snap**: twigs breaking, a sharp crack and
  torn fibres; high values let a big branch go now and then (lower, longer, a
  thump and a shower of leaves).
- **Mode**:
  - **Sway**: the bush in the wind. **Wind** sets how hard it gusts; the bush is
    a spring, so the leaves follow the gusts and the sway's speed, and creaks
    come at the ends of big bends. **Air** is the wind's own sound. GUST
    blows a strong one now.
  - **Brush Through**: a character pushes through (entry, strides, exit,
    leaves springing back). **Speed** and **Force**. With **Trigger: Input
    Hits** every hit on the track (a footstep track) is a step into the bush;
    **Sensitivity** sets how quiet a hit can be.
  - **Impact**: a **Small Rustle**, a **Thrown Object** (falls through the
    branches to the ground) or a **Body Fall**.
  The wind only blows in Sway: Brush Through and Impact are clean one-shots.
- **Your leaves**: drop a short leaf recording on the window (or LOAD). Its grains replace the synthesised contacts (**Recording** sets
  how many), for the most realistic result. It is saved with the session.
- **Export** (under the button): every variation renders by itself in the
  background a moment after you change anything. Drag them all into your DAW
  at once; right-click to save them into a folder. Sway gives seamless loops of
  **Loop Length** (2 to 30 s) seconds; the other modes give one-shots. **Variations** (1
  to 10) renders that many, variation N with seed + N - 1, and each file is
  named with its seed. The same **Seed** and settings always give the same
  sound, so any variation can be made again.
- Screen: a pixel bush swaying, leaves fluttering off on gusts, a little
  character pushing through, things landing in it (legs up after a body fall).
  Click the bush to rustle it. Automate the **Rustle** switch to set it off at
  the same spot every time.
- Window (1.11.0, the wide Rite of `SkRiteWide.h`): Bush and Mode across the top; the pixel scene at exactly twice its size (448 x 252) on the
  left, with YOUR LEAVES (name, LOAD, RESET, Recording) and EXPORT (Seed, Variations, Loop Length, NEW SEED, SAVE ALL) under it; on the right THE BUSH, THE MOTION
  and Trigger, Sensitivity, Distance, Width, Dry, Output. The button is GUST, PUSH THROUGH or DROP IT, by mode. Gear: Light mode, Ceiling, RENDER AGAIN, Lock random.
- Presets: Sway: Garden Shrub, Gentle Breeze, Hedge in a Gale, Meadow Grass, Autumn Bramble, Pine in a Storm, Reed Bed. Brush Through: Sneaking
  Through, Running Through, Wading the Grass, Crunching Dead Brush, Footsteps in Leaves (Input Hits). Impact: Pinecone Drop, Rock Thrown In, Body in
  the Bushes. Your leaf recording (up to 12 s) is saved with the session; the export is always stereo 24-bit WAV.

## It's Coming - a crawl through the labyrinth, with something hunting you
(RETIRED in the 2026-11-11 review pass: moved to `retired/ItsComing` (last 1.4.1), not built; its engine `ItsComingDsp.h` is still used by Conjure's rack.
Shown as IT'S COMING; the plugin and its files are named ItsComing.)

Your track plays as if far away in stone halls (**Dark**, and the **Maze**: Cellar, Catacomb or Abyss). Something hunts you, made of your own
sound: its breath (your track pitched far down, breathing), its footsteps (thuds cut from your track, almost in time with your song) and, when it's
close, whispers at your ear (your track backwards). Your heartbeat leads; as it closes in your track hollows out (tunnel vision), sags in pitch,
ducks, and your ears ring. **The Crawl** (Hunt, the default) is a first-person fight with a sword against skeletons that push it back (the IT bar);
**HIDE** holds your breath so it passes you by; **Dread** sets how fast it gains and **Scare** how loud the catch is (0 = never caught). For renders
that repeat, **Hunt** can be Free or one hunt every 4 / 8 / 16 / 32 bars, and **Scare Now** can be automated.

## Goblin Gate - tape-pitch any sound, then drag it back out
(1.5.3; 17 presets, Init included; Shown as GOBLIN GATE; the plugin and its files are named GoblinGate.)

A quick way to pitch things down (or up) like tape: speed and pitch move
together, with no pitch-shifter artifacts. **ARM INPUT** and play your track:
the next sound is recorded in stereo (up to 30 s; it stops after **Stop After
Silence**, at 30 s, or when you press it again). The take is trimmed and faded at
both ends (as in Sir Longbody; `SkTake.h`). Or drop a file on the gate
(kept exactly as it is, so it lines up again in your DAW), or LOAD FILE in
the drawer. A file or recording is cut to its first 30 s.

The **wheel** is the speed, -36 to +36 st (three octaves either way; -12 =
half speed). Drag it (whole semitones; Shift for fine), scroll over the
scene, or use the **Speed** bar. As you crank it the portcullis rises, more
goblins pour out and run faster; nearly shut, they crawl under one at a
time. **Click the gate** to listen. The scroll under the button is always the
current version: **drag it into your DAW** (right-click to save a copy).

- Bars on the main page: **Speed**, **Wow** (Wow & Flutter: a worn tape's wobble; 0 = perfectly clean), **Ramp** and **Loop** (the tape loops once
  around instead of stopping; the dragged file is one loop long).
- **Ramp**: None, Tape Start (spins up), Tape Stop (slows to a halt exactly at the end), or Start + Stop; **Ramp Time** (0.05 to 4 s) in the drawer.
- **Stumbles**: the tape catches (short drags, and dropouts above 50%).
  **Click a goblin** to trip it (+8%), **right-click** one to steady it (-8%).
- Drawer: Ramp Time, Stumbles, Silence Stop (0.3 to 5 s), Level, Track (your track passing through), Ceiling (default -0.3 dB), LOAD FILE and FORGET.
- Presets: Init (-12), Half / Quarter / Eighth Speed, Fifth / Fourth / Minor Third / Whole Tone Down, Double Speed, Goblin Chatter (+19), Warped
  Cassette, Old Reel, Broken Walkman, Tape Stop, Tape Start, Power Cut, Spin Up, Spin Down.

The playback reads the tape through a band-limited windowed-sinc
interpolator (widened when it plays faster, so nothing aliases); offline
tests put its error below -114 dB at every speed. The audition and the
dragged file run the same code with the same seed, so they match sample for
sample. Wow and Stumbles are seeded (Lock Randomness repeats them).

## Polymorph - a magical zoo where your track gets turned into animals
(RETIRED in the 2026-11-11 review pass: moved to `retired/Polymorph` (last 1.10.1), not built; its engine `PolymorphDsp.h` is still used by
Conjure's rack. Shown as POLYMORPH.)

A paddock of creatures shapes your track: **Menagerie** (2 to 30), **Vocalize** and **Mutate**. Sheep (bleating tremolo), Frog (squelchy lowpass),
Chicken (micro-stutter), Snail (-18 st tape drag), Pig (tube saturation and envelope dips) and Baby Drake (+12 st shimmer). **Click an animal**
and **ZAP** it to polymorph it into a random species; **WAND BACKFIRE** scrambles the flock. **Flock** (drawer and presets) sets which creatures live
in the paddock (Pasture, Bullfrogs, Henhouse, Woolly, Snail Trail, Pigsty, Dragons, Random). A slow level guard keeps it within about 3 dB of the track.

## Sir Longbody - stretch any sound without changing its pitch
(1.6.0; 16 presets, Init included; Shown as SIR LONGBODY; the plugin and its files are named SirLongbody.)

The mirror image of Goblin Gate: Goblin Gate moves pitch and speed together,
Sir Longbody changes the length and keeps the pitch. **ARM INPUT** and play
your track: the next sound is recorded in stereo (up to 30 s; it stops after
**Stop After Silence**, at 30 s, or when you press it again). The take is then
trimmed at both ends (under -54 dB of its peak, or within 6 dB of the track's noise; a lone
quiet blip of up to 20 ms, 24 dB under the peak and 150 ms away, goes too), with 5 ms kept
before the sound and 20 ms after it, both faded. Or drop a file on
the armoury (kept exactly as it is), or LOAD FILE in the drawer.

The picture is the royal armoury: stone wall, a shelf of six helmets, a forge with a
glowing fire. In the middle Sir Longbody, a dachshund knight in a great helm with a red
plume, is as long as your sound: his body is a row of steel plates (about 5 per 1x; a
pup with one plate below 1x), measured by two tailor mice with a tape from nose to tail
("2.6 KNIGHTS"; a ladder above 6x). A blacksmith mouse hammers at an anvil.
**Drag the brass slider** on the measuring rod on the floor to make him longer or shorter,
0.25x to 8x (it clicks onto 0.25x, 0.5x, 1x, 2x, 4x, 8x when close; Shift for fine; scroll
over the scene works too, or use the **Stretch** bar; default 2x). **Click the forge** to
listen (the first time at a new setting the smith needs a moment); the fire burns high and the
plates light up along the sound as it plays. When a result is ready, his sword stands at his side. The scroll under the button is always the current version: **drag it
into your DAW** (right-click to save a copy).

- Bars: **Stretch**, **Smear**, **Wag**.
- **Smear** (sparks, steam, and the whole armoury fogging at 100 %): clean to ghostly. It scatters the phases (and the grain
  positions) toward random, which at 4-8x gives a washed-out, floating sound.
- **Wag**: a little speed wobble (his tail sweeps, and helmets fall off the shelf with a CLANG). The pitch never moves.
- Drawer: **Keep Attacks** (how often the smith strikes; he files and hums at 0; drum hits, plucks and consonants play at their own
  speed and only what is held between them is stretched; 0 stretches
  everything), **Single Voice** (Auto / Off / Always), Stop After Silence,
  Level, Track (your track passing through), Ceiling (default -0.3 dB), LOAD FILE and FORGET. A file longer than 30 s is cut to its first 30 s.
- Presets: Init, Squeeze (0.5x), Tight Squeeze (0.25x), Double / Triple Length, Four Dachshunds (4x), Longest Boy (8x), Slow Voice (3x, Single Voice
  Always), Held Note (6x), Drum Stretch, Ghost Hound, Washed Out, Frozen Cathedral, Tail Wag, Excited Hound, Sleepy Hound (5x).

Inside: a phase-locked phase vocoder in two window sizes (a long one for the
lows, a short one for the highs); attacks kept at 1x with the phase reset, the
stretch between them adjusted so the whole still comes out exactly Stretch x as
long; a tonal / percussive split, with the percussive part re-placed as grains;
for a single clear voice, pitch-synchronous grains (Lich's pitch tracker decides,
automatically); both channels share one phase advance so the stereo image holds.
The audition and the dragged file are the same render (stereo 24-bit WAV; each parameter change makes a new render). Latency: the limiter's 1.5 ms.

## Behemoth - weight for any sound, made from its own pitch
(1.9.1; 16 presets; 24 parameters, 15 on screen.) A live effect (no capture): put it on a boom, a voice, a bass or a hit and it adds notes an octave and two
octaves below, and one above, locked to the sound's pitch, level and shape. Nothing is synthesized and nothing
is sampled: the low band is turned into an analytic signal (amplitude and phase at every sample) and the new
notes are that phase divided (-1, -2 octaves) or multiplied (+1 octave, 3rd harmonic). A boom that falls in
pitch drags its sub down with it; vibrato stays vibrato; a decaying kick has a decaying sub. There is no
pitch detector to lose its lock and no divider to click. The pitch estimate only tunes the low-pass that
isolates the fundamental. A purity measure holds the added notes back while the pitch is unsteady (a chord, a full mix, noise), so only a clear single
note gets a sub. About 1% of a core.

- **On screen**: bars **Weight** (master), **Sub** (-1 octave, to 150%), **Deep** (-2 octaves, to 150%) and **Slam**; the button **HEAR THE WEIGHT** plays only what is
  added, to tune Range and Phase. The footer shows the pitch it hears and, when Level Lock is holding weight back, by how many dB.
- **Slam** (1.9, the Matterize-style stage after the weight, now `sk::Slam` in the kit's `SkSlam.h`, shared with Lich): one knob that raises **Squash** (a
  three-band compressor, low below 140 Hz, mid to 2.4 kHz, high above, up to 10:1 with the peak height kept), **Punch** (the front of each hit) and
  **Crunch** (asymmetric saturation of the middle, DC removed) together and pushes the level up to about +10 dB into the ceiling. Squash, Punch and Crunch
  are also on the drawer's Slam page. All at 0 is the old Behemoth.
- **Drawer**, three pages. **Tone**: **Octave Up** (so small speakers hear it), **Grit** (saturation scaled to the signal's own level: changes shape, not
  loudness; default 10%), **Range**, the highest pitch it follows (booms 100, bass 150, male voice 250-300, female voice 400+; default 160). Too high and it can
  lock onto an overtone (the sub is then an octave too high, still in tune). A voice whose fundamental is weaker
  than its 2nd harmonic needs Range under about 1.5x its pitch; 10 dB weaker and the sub lands on the pitch itself. **Slam**: Squash, Punch, Crunch.
  **Output**: **Level Lock**, **Weight Only**, **Delta Solo** (only what Behemoth changes: output minus your original, lined up in time), **Output**, **Ceiling**.
- **Set by the presets only** (parameters, not on screen): **Bite** (an octave and a fifth up), **Floor** (nothing below it), **Low Fold** (moves a sub that would land under the
  Floor, a 48 Hz kick, up to the octave and the fifth, where it can be heard), **Gate** (no rumble from hiss), **Phase** (a time shift of the added notes inside one cycle; repeats at
  180) and the pedal character from 1.3.0 (after the KMA Queequeg 2): **Shape** (sub toward a square wave), **Sustain** (sub holds the note's peak), **Wobble** (analog-style
  flutter and note-start stumbles, seeded), **Drive** (dry + added saturated together, level-matched).
- **Level Lock** is the "heavier, not louder" part. The added notes are held back (by a smooth gain that follows ~30 ms envelopes, so it adds no distortion) whenever dry + added would
  pass the dry sound's own recent peak (100% = no higher, 1% = up to 6 dB higher, 0 = off; default 70%; the reference peak is
  remembered for about 0.6 s so a boom's tail keeps its sub). Only the added notes are turned down, never your sound.
- Best on one note at a time. Chords and full mixes give a rumble, not a sub. Latency: 4 ms look-ahead + the limiter; tail 0.5 s.
- Presets: Behemoth, Subtle Weight, Boom Maker, Monster Voice, Thick Bass, 808 Hammer, Earthquake,
  Cinematic Hit, Dragon Growl, Small Speaker Fix, Only The Floor, then the Slam ones: Slam, Meteor Impact, Concrete Boom, Gore Hit, Cinematic Hammer.
- Test: `plugins/cantrips/Behemoth/tests/` (`behemoth_test.cpp` renders every signal, preset and rate;
  `analyse.py` reports pitch tracking and purity; `t_slam.cpp` checks the Slam stage). Slam (1.9) is not auditioned yet: tell me if it is too much or not enough.

## Sieve - an automatic cleaner that only moves what stands out
(1.6.3; 11 presets.) A live effect for a single source or a small group (vocal, bass, drums, a bus). It splits the sound into 24 bands and
thousands of narrow spots (an STFT with real gains per bin, so it cannot phase or comb) and moves only what sticks
out of its surroundings. Delay about 2100 samples (44 ms at 48 kHz, 48 ms at 44.1 kHz), reported to the host: not for monitoring while you record.
With every control at zero it is the input, delayed. Mono or stereo (mid and side); about moderate CPU.
- **On screen**: bars **Clean** (default 70%), **Punch** (30%), **Presence** (35%), the **Heat** bar beside the big button, and the button **HEAR REMOVED**.
  Drawer, page **Tone**: **Mono Below** (0 to 200 Hz, default 90), **Narrow**, **Max Cut** (3 to 24 dB, default 10), **Sensitivity**, **Speed**. Page **Output**:
  **Match Loudness**, **Hear Removed**, **Delta Solo**, **Output**, **Ceiling**.
- **Clean**: muddy humps in the low-mids (the spectral envelope of a band, at least 200 Hz wide so it runs through a voice's
  harmonics rather than between them, against the floor of the bands 4-8 away, after taking out the overall tilt; empty
  bands above a low-passed source are left out) and ringing resonances or spikes above 200 Hz (each bin against the local
  average power). It reacts at the speed
  of the hump: 40 ms to cut, 0.25 s to let go. Mud cuts are 1.6x deeper and harsh-spot cuts 1.25x since 1.4.0. **Punch** lifts a band when it suddenly gets louder and eases it as it dies away.
  **Presence** lifts 1-4 kHz in proportion to how much was cleaned. **Match Loudness** (on by default) keeps the A-weighted level of the input.
- **Mono Below** folds the side signal under a corner (tightens the low end); **Narrow** takes the side out of the muddy low-mids.
- **Heat** is why pushing it hard sounds good: what was cut is band-limited (150 Hz-7 kHz), saturated to its own level
  and added back, so past the point where cutting would turn dull it gets thicker. **Max Cut** caps each move.
- **HEAR REMOVED** plays only what is taken out. Use it to set Clean and Sensitivity.
- **Delta Solo** plays only what Sieve changes: its output minus your original, lined up in time. Unlike Hear Removed it includes Punch, Presence and Heat, not just the cuts.
- Limits: a clean harmonic series loses at most about 0.2-1.3 dB on a few harmonics at the default settings (the most on
  sparse, high voices, from the resonance part); a lone sustained tone above 200 Hz reads as a ringing spike (about 3 dB
  down); a source with a steep low-pass (24 dB/oct at 4 kHz) loses about 1.5 dB just under the corner; the punch is read
  at 10 ms hops.
- Presets (a preset leaves Ceiling and Delta Solo alone): Sieve, Light Polish, Unmuddy Bass, Tame Harshness, Vocal Forward, Drum Punch, Smaller Closer,
  Tight Mix Bus, Heat Wave, Extreme Debris, Show Me The Mud.

## Leyline - a voice leveler that listens ahead
(1.11.0; 7 presets; group `cantrips`.) Herald without the analysis: you set a loudness
and every voice comes out at it, decided before it plays. Stereo or mono; latency = Look-ahead + 1.5 ms (reported to the host).
- **On screen**: bars **Level** (-40 to -6 LUFS, default -20), **Strength** (default 100 %), **Range** (0 to 24 dB, default 12), the button **HEAR ORIGINAL** and the **Look-ahead** bar under it (150 ms, 300 ms, 600 ms; default 300).
  Drawer, page **Rider**: **Speed**, Look-ahead, Hear Original. Page **Output**: **Output**, **Ceiling**. Presets leave Look-ahead and Hear Original alone.
- **Engine** (`LeylineDsp.h`): the input is delayed by the Look-ahead and analysed undelayed, in 10 ms frames of BS.1770 K-weighted power (both channels summed; the side speakers of a surround track count 1.41).
  A frame is speech when it is 8 dB over the noise floor (minimum of the smoothed level over four seconds) and over -62 LUFS. The loudness it aims at is the power mean of the
  speech frames in the coming Look-ahead, blended with a one second memory of the phrase so far (more memory at low Speed; the memory is forgotten after a 0.5 s pause).
  A jump of more than 5 dB after a gap of 0.1 s or more is another speaker: the memory is forgotten too. A small table by Look-ahead and Speed (`kT`) turns the engine's measure into what a BS.1770 meter reads on speech.
  If under a fifth of the window is speech (a breath, a word's tail) nothing changes, and a phrase that is running out no longer moves the gain; in the pause it is at most the whole line's. In the first second of a sound, frames the later silence shows to be
  sound are counted after all (files cut tight). Gain = Strength x (Level - loudness), limited to +-Range. It cuts quickly (30 ms x speed scale),
  lifts slowly (150 ms) while speech is playing, and moves in 35 ms when the audio now playing is a pause, so the level is already set when the next phrase arrives. Then Output and a
  look-ahead limiter at the Ceiling.
- **How close it lands** (whole takes, integrated loudness, 300 ms; 25 takes, 18 of them real recordings): Speed 50 -1.9 to +1.4 dB, Speed 75 (default) -1.2 to +0.9, Speed 100 -0.8 to +0.4. Not levelled: takes outside Range (the bottom line says "held by Range"), sound under -62 LUFS,
  a steady cry or held note from the first sample without a silence before it. A breath is lifted like a quiet voice. A mono export reads 3 dB lower on a meter than the same voice from two speakers.
- **Limits**: unlike Herald it does not tell acting from recording (a whisper is brought up to Level like everything else; use Range and Strength to keep some of it), does not map a whole file
  (no scanned pass) and does not ignore sibilants or pops. A line that starts quietly and gets loud is judged from its first Look-ahead, so at 150 ms the first words can be a little off; use 300 or 600 ms.
- Presets: Leyline, Game Dialogue -24, Streaming -16, Broadcast -23, Gentle, Tight Lines, Rescue Quiet Take.
- Test: `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/Leyline/Source plugins/cantrips/Leyline/tests/t_lyl.cpp -o t_lyl && ./t_lyl`

## Hallmark - the export guard
Retired on 2026-12-26 (`retired/Hallmark`); not built.
(1.0.0; 8 presets; group `cantrips`; engine tested offline, editor not compiled, not auditioned.) Last on the master, so every designer exports the same without thinking. It does not touch the render dialog; it makes sure what reaches it is on standard.
- **The standard** (from the studio's asset rules): 96 kHz, 24 bit, no dither, peak -1 dBFS; loudness as high as it will go without audible distortion, never quieter than the **mix target + 3 LU** (Momentary Max) and never quieter than **-16 MM**; PSR (peak minus MM) 8 to 15 LU, give or take 2.
- **On screen**: bars **Mix Target** (-30 to -6 MM, default -12), **Push** (0 to 9 LU of extra loudness above the minimum, default 0), **Peak** (-6 to -0.1 dBFS, default -1), the button **MEASURE** (FINISH PASS while armed). Drawer: **Squash Alarm** (PSR under this says SQUASHED, default 6 = 8 - 2), **Hear Original**, CLEAR MEASUREMENT. Presets (Mix -9 ... -21, with Push 3 / 6) leave Peak, Squash Alarm and Hear Original alone.
- **Use**: set Mix Target from the loudness table, press MEASURE, play the asset once with the transport (the pass ends when it stops; in a loop press FINISH PASS). That pass only learns the sound's own peak and loudness; play once or twice more and the verdict is of the real output. Gauges: MM (pale = now, bright tick = highest reached; white = Mix Target, gold = floor, green = aim, red dots = -16), PEAK, PSR (8 to 15 shaded). The seal turns gold when it is SEALED. Changing Mix, Push or Peak asks for a fresh pass. Do not arm it while rendering. The measurement is saved with the session.
- **REAPER render dialog** (the plugin cannot set these): 96000 Hz, 24 bit WAV, dither off, Normalize to -1 dBFS peak on (the plugin already delivers -1, so it changes nothing), all channels. The plugin warns in the window when the project is not at 96 kHz.
- **Engine** (`HallmarkDsp.h`): two BS.1770 Momentary meters (K-weighted, 400 ms in 10 ms hops, no gate, LFE left out, surrounds x1.41), a sample-peak meter, the kit's linked look-ahead limiter (2 ms, latency reported) at Peak. gain = max (Peak - input peak, floor - input MM) + Push + correction; the correction is a secant step on what each verified pass shows the limiter took off the loudness (up to 7 passes; stops when within 0.4 LU or when more gain stops adding loudness). Verdicts: NOT MEASURED, LISTENING, PLAY AGAIN, TOO QUIET (output MM more than 0.5 LU under the floor), SQUASHED (PSR under the alarm), SEALED. LFE only, mono, stereo, quad (L R Ls Rs), 5.0, 5.1 and 7.1, placed by channel type (LFE left out of the loudness unless it is the only channel; 1.0.1).
- **Limits**: "without audible distortion" is for your ears: Push and the floor can ask the limiter for more than it can do cleanly, and the plugin then says TOO QUIET or SQUASHED instead of hiding it. The peak is a sample peak (as REAPER's normalize), not a true peak. A sound measured at one gain and rendered after you changed another plugin needs a fresh pass.
- **Auto Export (1.1.0)**: the default way to use it. A look-ahead delay (3 / 6 / 12 s, reported as latency) holds the sound while the running dry peak and Momentary Max set the gain; a shadow limiter and meter find the loudness the limiter takes and a bounded correction (0 to +12 dB, only while the loudest part passes) closes it. A sound shorter than the look-ahead is known whole before its first sample leaves, so every file in a render sets itself. Reset by the transport starting or jumping back, or by the sound leaving the delay and two seconds of silence. Off: the manual passes above.
- Test: `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I retired/Hallmark/Source retired/Hallmark/tests/t_hlm.cpp -o t_hlm && ./t_hlm`

## Sporedom - a mushroom village that grows while your audio plays
(RETIRED 2026-11-13, last 1.4.1: moved to `retired/Sporedom`, not built; "very boring, does almost nothing". Kept for reference.)
A live effect where the village was the effect chain: 35 buildings in three depth layers, eight crops, folk who argue and make friends, and four
seasons, all moving only while audio played (the full village took about an hour of audio at Growth 100%). Buildings were the effects (well = echo,
bakery = warmth, forge = crunch on attacks, market = width and chatter, tavern = a small room, chapel = a long reverb, mill = tape wobble, farms = a
slow filter swell); the worker's mood scaled each, a Level Guard kept the serial part within about 3 dB of your loudness, and a new village left your
sound alone. Code: `SporedomSim.h` (the village), `SporedomDsp.h`, `SporedomArt.h` (plain C++), tests in `retired/Sporedom/tests/`; the scene used the kit's
opt-in custom scene size (448 x 252).

# Cantrips II: Rites

Nine Rites in the `SkRite.h` frame (see above): Corruption, Congregation, ONO, Grindstone, Tongues, Ouroboros, Farcall, Penrose and Changeling
(Wayfarer, also in this group, keeps the pixel frame and is below). The scene lives in the ritual circle; the controls are **sigil dials** standing on
its ring; one row of big buttons and a drag-out chip sit under it. `?` explains the rite, the gear opens the settings (output, ceiling, listening, and
whatever else a rite keeps off the ring). They are free, and made for games or sound design: most render files you take into your engine's project.
Cantrips III (Plate, Quarrel, Undercroft) and Vessel use the same frame and are below.

## Corruption - take any sound from clean to cursed, in five stages
(Shown as CORRUPTION; 1.6.3; 13 presets.) A bone-white sun at the middle is eaten by a dark disc as the dial turns: drag up and down
on the eclipse (or use the wheel). The sound passes five stages in order, each at its fullest at 20% steps and fading in and
out around it, and staying a little once passed:
- **Wither** (20%): tape wow, a sagging pitch, the highs dying.
- **Whisper** (40%): a ghost voice made of the sound's own spectrum (a noise vocoder), wide around you.
- **Rot** (60%): bit and sample decay, dropouts, a crackle that only comes with sound.
- **Hunger** (80%): something vast answers from below: the sound dragged two octaves down into a many-throated growl that breathes, speaks through a slow throat and sits in a black room, while the clean sound goes dull and far.
- **Void** (100%): the eclipse gates the sound, it swells backwards, a vast cavern swallows the rest.
The five dials on the ring set how hard each stage hits (default 85%; 0 takes that stage out of the journey); **Clean Bleed** (the dial at the bottom, default 25%) keeps some of the clean
sound at the end (the sound is never just gone; 0 for total ruin). The eclipse itself (**Corruption**, default 45%) can be automated over a scene.
It works live on the track, and you can drop a file on the eclipse (up to 10 s, saved with the project) to hear it through the corruption. In the background it renders that sound as seven files (Clean, stages I to V, level-matched to the
clean one, and as the dial is now): **drag the stages** out of the chip (DRAG THE STAGES) into your DAW or your game project and crossfade
them with a game variable (Wwise RTPC, FMOD parameter). Right-click the chip to save copies to a folder.
- Drawer: **Delta Solo** (only what Corruption adds; presets leave it alone), **Output**, **Ceiling**, and the buttons PLAY SOUND (the bound sound again), LOAD FILE and FORGET SOUND.
- Presets: Cursed Relic, First Whisper, Dying Light, Rotting Shrine, The Hunger Below, Void Choir, Plague Bell, Eclipse, Whisper Network, Hollow King, Slow Decay, Total
  Corruption, Barely Touched. Stereo, 5.1 or 7.1 out; latency 1.5 ms (the limiter), tail up to 8 s.

## Congregation - a cult in your score's key, as seamless loops
(Shown as CONGREGATION; 1.7.3; 15 presets.) You stand in the middle; up to 32 of the faithful stand around you, where the engine really
puts them (near in a tight ring, far out in the dark), each with a candle that flares when they sing. Each has a voice
(a sawtooth and breath through three formant filters), a pitch, a rhythm, a place and a distance. Nine dials on the ring.
- **Faithful** (1 to 32, default 12; the wheel over the circle), **Fervour** (default 55%): moves everyone, one at a time, from a **whisper** (breath), through a **murmur**
  (unintelligible syllables), to a **chant** (held notes with vibrato), so it never snaps. Drag up and down on the circle for Fervour.
- **Key** (12 keys, default D) and **Scale** (Open Fifths, Minor, Phrygian, Dirge, Cluster): what they chant, and wander between. **Discord**:
  how out of tune they are and how far they stray from the scale. **Vowel**: A, O, U, E, I.
- **Distance**: near is bright, dry and all around you; far is dull, quiet, in front and drowned in a bigger room.
- **Cadence** (4 to 40 s, default 14) and **Swell**: the whole crowd breathes in and out together, a little out of step; a hand sweeps the
  outer ring once per swell.
- Drawer: **Loop** (8, 16, 32 or 64 s, default 16: cycles on click), **LOAD VOICE** and **FORGET VOICE**, **Your Voice**, **Follow input** (the crowd sounds only when your track does, and swells
  and falls with it), **Hush** (the opposite: they fall quiet when your track is loud), **Dry**, **Level**, **Ceiling**.
- It plays live on the track (your sound passes through; Dry), in stereo, binaural (a host-only switch), 5.1 and 7.1.
  **BIND LOOP** renders a **seamless loop** (the end is faded into the start) to drag out (DRAG THE LOOP; only the last three are kept otherwise).
  **REROLL** gives a different congregation; Lock Randomness keeps one. Latency 1.5 ms; tail 6 s.
- Presets: Midnight Mass, Vigil, Cellar Murmur, Whispered Oath, The Congregation Wakes, Distant Chant, Dirge of the Hollow, Cluster Dread, Crowd at the Gate, Choir in the
  Walls, Fervent Hymn, The Last Few, Behind the Door, Your Voice Choir, Your Voice Hushed (presets leave Ceiling alone).

**Your Voice**: drop a recording of a voice on the circle (or LOAD VOICE in the drawer) and the congregation sings it. The recording is read in 20 ms hops (level and pitch), the steadiest voiced stretch (about 0.8 s) becomes a seamless loop (a phase-matched crossfade), and every person reads that loop through their own pitch shifter at the ratio of their note to the voice's pitch (folded near it, then their own octave, and since 1.4.0 everyone at least an octave under the recording and nobody above it, so it is low and creepy), with a slow chorus drift. Whisper stays breath, murmur is the voice in syllables, chant is it held; Fervour, Swell, Cadence, Distance, Discord, Key and Scale work as before. **Your Voice** (drawer, default 100%) is how much of the chant is yours (0 = the invented voices); Vowel does not apply to it. A held vowel or hum works best. The recording is saved with the session (up to 20 s) and BIND LOOP renders with it.

## ONO - creature voices for games: pick who and what, get the takes
(Shown as ONO; 2.1.0; 33 presets; paid.) Thirteen **creatures** stand on the ring (Undead, Troll, Goblin, Orc, Ogre, Demon, Wraith, Beast,
Dragon, Gargoyle, Elf, Dwarf, Critter); under the circle are seven **sounds**: Spawn, Hit, Death, Attack Light, Attack Strong, Idle and Talk. Choose both
and a moment later there are up to eight **takes** (cards inside the circle), each a different length and pitch. Click one to
hear it; drag them all out of the chip (DRAG THE TAKES) as mono 24-bit WAVs. **SUMMON** renders a fresh batch. It makes sound, it does not process your track: you hear only the take you click.
- **Your Voice** (the parameter is Source, "Your Performance"): the most real one. Up to **eight grunts** (ten seconds in all): ARM INPUT stays armed until 2.5 s of quiet, or drop
  files (each is split at 180 ms of quiet). A ninth takes the place of the oldest. Marks under the switch show them (right-click removes one); the number on a card is the grunt it was
  built from. Every take is one grunt (`OnoTake.h`): played slower for a longer throat (17.5 cm against the creature's), the rest of the pitch moved by PSOLA, gated by false folds at a half or a third of its own
  pitch, with the simulated throat following underneath (dark, under 900 Hz) and carrying on where the grunt is quiet or over. The sound type sets the length (0.7 to 1.5 times), leans on pitch (45%) and loudness, and says where the grunt stands (a Spawn ends on it, an Attack Strong breathes in first).
- **Auto Voice**: no recording. `OnoThroat.h`: two unequal vocal folds (two-mass), false folds pulled towards a fraction of the voice, 44 tube sections whose areas follow the mouth, a nose, noise only while air moves. Every take gets its own body, mouth and gesture.
- **Retro** (the RETRO key, parameter `retro`): Ono 1 as it was (`OnoVoice.h`: do not change its sound). A session or user preset without `retro` opens with it on; factory presets leave it alone. In Retro one performance is kept, and with several in memory it re-speaks the newest.
- **Talk** (2.1.0, from Tongues; `OnoTalk.h`): the creature speaks an invented language. The creature gives the body (throat length, register, growl); the **Tongue** (the bar under the name; parameter `tongue`, 0 = the creature's own) gives the vowels and hisses: Elvish, Dwarvish, Orcish, Goblin, Draconic, Spirit, Critter.
  - *Your Voice*: one line of speech, up to 10 s, in a slot of its own (`Dsp::LINE`, beside the grunts). It is cut into syllables, these are shuffled per take, each gets a new mouth (the difference between the vowel heard and the tongue's vowel, laid over its spectrum), then the pitch, size, growl and throat of the creature as in Your Voice.
  - *Auto Voice*: `inventLine` writes a line of syllables and the simulated throat speaks it. *Retro*: Tongues' engine (`OnoTongues.h`), which `t_talk` holds to the retired one sample for sample. Do not change it.
  - Lilt (how much of the melody is kept), Mumble (slur) and Chirp (every syllable a short blip) take the places of Pitch Spread, Length and Body while Talk is chosen; Variation is how different the takes are.
  - *Measured, not heard*: how far the tone sits from recorded speech (lower is closer): Your Voice 1.7, Auto Voice 2.0, Tongues 3.1, two real readers 1.4. A speech recogniser found 6 to 8 % of the original words, which is chance.
  - User presets of Tongues are read from the preset menu (`importMore` in `OnoProcessor.h`) and open in Retro.
- **Dials** (six, in the corners of the circle): **Size** (a longer throat and a lower voice), **Pitch** (-12 to +12 st), **Pitch Spread** (5 semitones each way at 100% with Auto Voice, 7 with Your Voice),
  **Length**, **Rasp** (the growl, unevenness, heat), **Body** (chest and the bigger voice underneath). **Drawer**: **Takes** (1 to 8, default 8), **Breath**, **Variation** (default 60%), **Output** and **Ceiling** (these two act on the audition only, not the WAV files), LOAD FILES and FORGET VOICE.
  Lock Randomness keeps your grunts: while it is on, ARM INPUT does not add to them. Presets keep your Source choice.
- **Measured, not heard** (round 1, 2026-12-28; `ono-round1` in the project files): the average tone of two takes differed by 0.6 dB in Ono 1, 2.3 in Auto Voice and 4.2 with eight different grunts (separate real recordings: 8 to 9.5). The throat's constants
  come from a search against 20 animal and creature recordings from free games (0 A.D., Wesnoth, Tux Paint; none of them is in the plugin). Expect Orc, Goblin, Undead, Ogre, Troll and Demon to hold up best; Beast and Dragon stretch a human grunt far; Wraith and Gargoyle stay stylised.
- **Weak spots**: a noisy or echoing recording gives a noisy or echoing creature; a very rough shout can fool the pitch reading by an octave; one grunt for eight takes stays alike.
- Takes are kept in the session (memory slots; slot 0 holds the grunts with silence between them) and rendered again whenever a setting changes. Changing the creature, the sound, the source
  or Retro plays the first take when it is ready. Tail 0.5 s; latency 1.5 ms. Eight long takes render in about two seconds.
- Tests: `tests/t_takes.cpp` (every creature and sound in both new voices, dial ends, seeds, silence, whisper; about 30 s), `tests/t_grunts.cpp` (ARM INPUT, the ninth, a full memory, Retro), `tests/t_talk.cpp` (every creature in every tongue, dial ends, Retro against Tongues, sample rates, odd recordings, the line's slot, all presets; about 20 s). Build with `-lpthread`.
- Next, if wanted: grunts of its own for Auto Voice (about 60, recorded by you; roughly 5 MB).
- Presets: Cave Troll, Hill Troll Small, Bridge Troll, Goblin Scout, Goblin Mob, Grave Walker, Rotting Husk, Warchief, Ogre Slam, Pit Demon, Banshee Ghost, Dire Wolf, Elder
  Wyrm, Wyrmling, Stone Gargoyle, Quiet Lair, Death Throes. Talk: Elven Courtier, Dwarf Foreman, Dwarf Tavern Song, Orc Warchief, Orc Grunt Chatter, Goblin Haggler, Goblin Gossip, Dragon Speech, Ghost Murmur,
  Voices in the Wall, Crowd Babble, Critter Chatter, Tiny Elder, Goblin Blips, Orc Barks, Monotone Cultist.

## Grindstone - walk through a sound with your hand; moths turn the slice into a drone
(Shown as GRINDSTONE; 1.5.3; 18 presets; free.) Nine dials on the ring (Position at the top, then clockwise Slice, Pitch, Moths, Wander, Glide, Speed, Stairs, Climb). ARM INPUT and play something (or drop a file on the wheel) and the sound is drawn round the ring with
a flame on it: the playhead. **Drag round the ring** (or automate **Position**) and the tiny slice under the flame keeps playing: go through
the sound slowly, fast, backwards, or stand on one instant. Move at exactly the sound's own speed and you hear the recording as it was.
- **Slice** (10 to 400 ms): the size of the slice that keeps playing. Small is gritty and exact, large is soft. **Pitch** (+/-24 st) shifts
  the slice, independent of how fast you move. **Glide** (0 to 500 ms) is how smoothly the flame follows you and your automation.
- **Run** is a motor: the playhead moves from Position at **Speed** (100% = the sound at its own speed, 0 = frozen, negative = backwards);
  turning it off returns to Position.
- **Moths** (0 to 100%): moths gather round the flame. Each plays its own long, soft slice of the sound near the playhead, wandering
  through it (**Wander**, up to 1.5 s each way) on its own slow path, a little detuned, in its own place in the stereo field, breathing in and
  out. Stand still and the slice becomes an evolving drone. **NEW MOTHS** releases a different swarm; Lock Randomness keeps one.
- It plays live on the track (**Pass input** in the settings lets your track through alongside the sound). Everything is automatable, so record the Position lane in
  your DAW to print a performance. Buttons under the circle: ARM INPUT, RUN (the motor), NEW MOTHS. Settings: **Reach**, Pass input, **Output**, **Ceiling**, LOAD FILE and FORGET SOUND.
  The sound is stored mono (up to 30 s, leading silence trimmed) and saved with the project; Lock Randomness keeps the moths and the stored sound as they are. Latency 1.5 ms, tail 3 s.
- How it works: Hann grains a quarter-window apart (the windows add to a constant), each centred on where the playhead was, read at the pitch
  ratio. Moths are separate half-window-hop streams with long grains. See `GrindstoneDsp.h`.
- **Stairs** (0 to 100%), **Climb** (-24 to 24 st/s) and **Reach** (3 to 8 octaves, in the settings): the slice becomes an endless rise (a Shepard
  tone). One granulator per octave voice reads the slice at that voice's gliding ratio; the voices are an octave apart, loudest in the middle of
  the climb and silent at its ends, so a voice leaving the top is replaced by one arriving at the bottom. Stand still on one instant, turn Stairs
  up, and that instant rises (or, with a negative Climb, falls) forever. Stairs is equal power with the plain slice; at 0 nothing changes. The lights
  inside the ring are the voices climbing their spiral.
- Presets: Scrub, Tape Head, Frozen Moment, Slow Reading, Backwards Walk, Moth Drone, Candle Swarm, Low Hive, Choir of Wings, Octave Down Scrub, Chipmunk Reader, Drift
  Through, Grit Stutter, Endless Tone, Endless Rise, Falling Forever, Stairwell Drone, Half a Staircase.

## Tongues - your voice re-spoken in an invented language (retired 2026-12-30: it is Ono's Talk)
(Shown as TONGUES; last version 1.17.1; 19 presets; paid. In `retired/Tongues`.) ARM INPUT and say something (or drop a file on the tablets), choose a **language**, and up to eight **takes**
appear as cards: each says something different, with your timing, rhythm and melody. Click a card to hear it; drag them out of the chip as
mono 24-bit WAVs (DRAG THE TAKES). **SUMMON** makes a fresh batch. Made for NPC chatter, crowd babble and creature speech.
- **Languages**: Elvish (soft, open, flowing), Dwarvish (low, round, guttural), Orcish (harsh, flat, barked), Goblin (high, nasal, quick),
  Draconic (slow, vast, hissing), Spirit (whispered, hollow, half-heard), Critter (tiny, bright, bubbly). Each has its own vowels, consonants, register, grit and pace.
- **Dials** (seven, on the ring round the language tablets): **Size** (throat and voice), **Pitch** (-12 to +12 st), **Lilt** (how much of your melody is kept: 50% as spoken, 0% flat, 100% sing-song),
  **Mumble** (crisp syllables to a slur), **Rasp**, **Chirp** (every syllable becomes a short pitched blip on its own note, with a gap after it, like the babble of characters in cosy games; try Critter at 100%), **Variety** (how different the takes are: 0 = the same
  words every time; default 70%). Drawer: **Takes** (1 to 8, default 6), **Output**, **Ceiling**, LOAD FILE and FORGET SPEECH. Lock Randomness keeps your recorded speech as it is
  (arming will not replace it). Changing a dial re-renders the takes, so automate with care. Presets change the language and the dials and keep your speech.
- **How it works**: it uses the source-filter engine of ONO 1 (`OnoVoice.h`). Your speech is analysed (pitch, loudness, voiced / unvoiced) and a new voice is rendered
  from it; each loudness peak is a syllable and gets a vowel from the language (formants gliding into the next), and every unvoiced stretch
  becomes one of the language's consonants. It does not turn your words into other words: it changes what the mouth is doing.
- Presets: Elven Courtier, Elven Whisper, Dwarf Foreman, Dwarf Tavern Song, Orc Warchief, Orc Grunt Chatter, Goblin Haggler, Goblin Gossip, Dragon Speech, Elder Wyrm, Ghost
  Murmur, Voices in the Wall, Crowd Babble, Critter Chatter, Village Gossip, Tiny Elder, Goblin Blips, Orc Barks, Monotone Cultist. Takes are mono and play in the centre; latency 1.5 ms, tail 0.5 s.

## Ouroboros - the serpent that bites its own tail: seamless loops from any sound
(Shown as OUROBOROS; 1.7.1; 17 presets; free.) ARM INPUT and play something (or drop a file on the ring): the sound is drawn round the ring, the stretch that
becomes the loop is lit, and where the tail meets the head the serpent bites. **AUDITION** (or double-click the ring) plays the loop on the
track; the middle shows its length and how well the join matches. The loop is rendered in the background as you change things: **drag it out**
of the chip (DRAG THE LOOP). Six dials on the ring; up to 30 s of sound are kept (saved with the session; mono, the loop plays the same left and right).
- **End** (5 to 100%, default 100): where in the sound the loop goes back to its start; 100% is the end of the sound. **Start**: where in the sound a shorter loop is taken from
  (0% is the start, 100% as late as it fits). (End replaced Length in 1.3.0.)
- **Match** (default 60%): how widely it hunts for the best join. The loop can come out a little different from the length you asked for.
- **Seam** (4 to 50% of the loop, default 25%): how long the join is. **Smear** (default 25%): blurs the join in time with a few grains (zero at both ends of the join) so a
  hit or a word at the seam melts instead of repeating.
- **Breathe** (0 to 100%, the sixth dial) and **Ghost** (0 to 100%, in the settings), replacing Climb and Reach in 1.7: the finished loop breathes (a slow swell of pitch and time, one breath per pass, up to 35 ms) and/or gets a second copy half a loop away mixed in. Both are periodic in the loop length, so the join stays a join; same length as the plain loop; the audition and the dragged-out file both have it. At 0 / 0 the loop is exactly as before.
- Settings: **Ghost**, **Pass input** (off by default: with it off you hear only the loop on audition, with it on the track too), **Output**, **Ceiling** (the dragged file is scaled so it does not pass it), LOAD FILE and FORGET SOUND. Lock Randomness changes nothing (there is no random element).
- How it works: a coarse correlation search on a decimated copy, then a fine one at full rate, finds where the sound at the end best continues
  into the start; the head is faded into the tail's continuation with a correlation-adaptive law (equal gain when they agree, equal power when they
  don't), levels matched. Sample-exact wrap. Hits and one-shots with nothing sustained cannot be looped, and the join score says so.
- Presets: Whole Joined, Ambience Bed, Engine Hum, Wind Loop, Machine Pulse, Choir Sustain, Crowd Murmur, Rain Bed, Quick Hit Loop, Long Drone, Tight Seam, Invisible Seam,
  From the Middle, Breathing Bed, Seasick Drone, Ghost Loop, Slow Tide. Latency 1.5 ms, tail 3 s. Breathe and Ghost (1.7) are not auditioned yet.

## Farcall - a sound at a distance, behind a wall, around a corner or under water
**Beside Atlas:** Farcall moves one sound, with one drag. Atlas builds the place: rooms, doors, several sounds, a listener who walks.

**4.0.0, the disc is a panner** (`Dsp::place`, `Dsp::surround`; `tests/t_fcl_angle.cpp`, synthetic signals):
- **Angle** (`angle`, -180 to 180, last in the list, default 0 = ahead). Stereo: level only, 21 dB at the side; behind: -1 dB and duller above 3.5 kHz. The place leans 60 % of the way (at 540 m, hard right is 9 dB to the right; 3 without). Every still render at angle 0 is bit for bit 3.7.1 (weather aside).
- **Corner** pushes to the right by itself; that fades as the angle takes the sound to a side. A **material's** delay between the ears leaves the angle out, so mono does not comb. The **haunting** stays around you.
- **Surround and headphones:** the direct sound is one point (`Spatial::place`, or `Head`), the place a bed on both sides that leans to the angle, each through its own copy of the barrier. Before 4.0 the points were placed only in `prepare`, in stereo: surround used front L and R only and headphones leaned right until a second prepare. `Head` crossfades two `sk::BinObj`, because one ticks when it is moved while it plays (the kit's own is unchanged).
- **GO:** a 20 ms crossfade to the new travel time (it used to race there: 1 kHz dipped to 292 Hz). After a move the sound stays late until it pauses, the puck, Doppler or Motion is touched, or it has caught up at 5 cents.
- **Pass By** turns with the angle: 0 in front from left to right, 90 on the right from front to back.
- **Weather is gone.** `hWeather` keeps its slot and id and does nothing (Puppeteer goes by index); presets leave it alone (`kKeepParam`).
- Factory presets leave Angle alone (`factoryKeeps`); a project without it loads at 0 (`upgradeState`).
**Window (3.6.0, the wide Rite of `SkRiteWide.h`, 880 x 640):** eight places with a small picture across the top, each setting space, barrier and haunting in one click; the disc on the left (you in the middle, rings in metres, drag the puck) with MOTION and GO under it; plates for PLACE (Space, Ground, Scatter, Jitter), BARRIER (Barrier, Material, Amount, Opening, Body) and HAUNTING (Echoes, Whispers, Presence); dials for Distance, Range, Air, Room, Make-up and Output. Gear: Light mode, Ceiling, Headphones, Lock random. It works live on the track only. MATCH (3.7.0, `matchlevel`, off by default) holds the output at the loudness of the input (weighted, about 1.2 s, -12 to +30 dB, held in pauses and tails); it replaces the old `match`, which only did the renders. The rest of this section describes the sound; where it names cards, pages or dropped sounds, that is the older window.
- **Material** (new, Off + six, from the Crypt draft): **Stone**, **Iron**, **Oak**, **Flesh**, **Mist**, **Stained Glass**. Each slab has a mass law (the thicker the Amount, the lower the corner: 55 Hz to 2.4 kHz), three modal rings (for example Stone 92 / 215 / 490 Hz, Iron 335 / 880 / 2180 Hz with high Q) that loud hits shake harder (up to 7.5 dB), a split at 240 Hz that squashes the lows, an edge-diffraction path round the slab (a lower corner, a grazing high shadow) and a Woodworth time difference between the ears that follows the pan. Amount is the thickness. It stacks with the Barrier list. Level is made up so a material lands within about -3 and +1 dB of Open at the same distance. **Off** is the old barrier, exactly.
- **Opening** (new, 0 to 100 %): a gap in the barrier. A pinhole leak of the highs (a high-pass that opens up) and a slit whistle (a band-pass at 0.5 to 4.8 kHz, high Q when narrow). It works with every Material and with Off. 0 is off.
- **Jitter** (new, 0 to 100 %): twelve early-reflection taps ahead of the place, each nudged in time by a seeded amount (Lock Randomness repeats it; another seed or instance moves them), so two copies never phase together. 0 is off and adds nothing.
- **Distance** (a share of **Range**, 5 to 1000 m, default 150): level falls, the **air** eats the highs (**Air**: strong at the top, a far sound is a dull thud), and the place takes over from the direct
  sound (**Room**; **Space**: Open Field, Forest, Canyon with echoes, Hall, Cave).
- **Barrier** puts something in the way, **Amount** is how much: a **Wall** (dark and quiet, a muffled room), a **Corner** (only the bent sound
  arrives: dull, off to one side, with reflections and more of the place), **Water** (very dark, a slow wobble, a low resonance), **Glass** (a window: the lows are lost, the thin highs ring) or a **Pipe** (hollow and tinny, a metallic ring). Six barriers with Open. Amount builds slowly at first and bites at the top. The barrier fades in
  and out, so Distance and Barrier can be automated. Barrier Body (1.9, settings page 3) keeps the low end and the loudness behind a barrier: offline, on programme-like noise, every barrier is -1.4 to +0.9 dB against Open and its 60-250 Hz band is not reduced by more than 0.9 dB (`tests/t_fcl_body.cpp`; before, a Wall was up to 20 dB quieter).
- **Motion** (Still, Approach, Recede, Pass By; on the ring), **Speed** (1 to 400 m/s, default 14; on the ring) and the **GO** button (also an automatable switch) send the sound along a path with true Doppler from the changing
  distance; Pass By sweeps the pan across the field. The Distance dial is where the path starts, and the sound stays where the path ended until you move the dial. (Distance was folded into Farcall in 1.3.0.)
- **Haunted** (on the ring: Off, Crypt, Cathedral, Cave, Flooded Tunnel, Catacombs, Abyss; Haunt's engine folded in at 1.4.0): a haunted place hears the result and adds echoes, whispers and a presence on top. Off leaves Farcall as it was.
- Settings, page 1: **Closest** (0.5 to 40 m, default 3), **Doppler** (0 to 100%), **Ground** (the grass-bounce comb: a ground reflection a hair late and out of phase, stronger with distance) and **Scatter** (wind and heat flutter the level, more the farther away).
  Page 2 (only heard when Haunted is not Off): **Echoes**, **Whispers**, **Presence**. Page 3: **Barrier Body** (0 to 100%, default 60; 1.9: a barrier keeps its low end, a low shelf at about 120 to 150 Hz, a ring in Glass and Pipe, and the level is made up so every barrier lands within about -3 and +1 dB of Open at the same distance; 0 is the old thin, quiet barrier, and sessions from before 1.9 change slightly), **Match levels** (on), **Output**, **Ceiling**. Buttons: PLAY SOUND, LOAD FILE, FORGET SOUND.
- It works live on the track (summed to one source), and plays a dropped file (up to 10 s, saved with the session) through the place (PLAY SOUND); in the background it renders the sound
  **Near, Mid, Far, through a Wall, around a Corner, under Water**, and as the dial is now: seven WAVs, each up to 30 s. With **Match levels** every take is brought to the
  loudness of the original, so your game engine's own distance curve does the fading. Drag the set out of the chip.
- Presets: Across the Field, Just Over There, Far Horn, Forest Edge, Canyon Call, Next Room, Behind the Door, Around the Corner, Cave Passage, Under the Lake, Deep Water, Whisper of Distance, Right Beside You
  (places and barriers); Car Approaching, Car Passing By, Footsteps Leaving, Train Passing, Bullet Whizz, Monster Closing In, Behind the Wall Moving, Car Passing Open Road (motion);
  Crypt Across the Field, Cathedral Far Away, Something in the Cave, Voices in the Catacombs, The Abyss in a Storm (haunted); Open Ground Far, Heat Haze Horn, Wind on the Field (field).
  Offline (2.0, `tests/t_fcl_material.cpp`, `tests/t_fcl_compat.cpp`): all 29 old presets render bit for bit as in 1.9; every Material and Amount stays within -3.2 and +1.3 dB of Open; no NaN while switching materials mid-play; worst case (material, opening, jitter, haunted) 9.5% of a core, default 2.5%. Presets 30 to 37 (Dungeon Wall, Iron Portcullis, Oak Door Ajar, Through the Hide, Eldritch Veil, Cathedral Window, Keyhole Whistle, Crack in the Stone) use the new controls. Latency 1.5 ms (the limiter), tail 6 s. Ground and Scatter (1.8) are not auditioned yet: try them at 100 to 700 m. Turn Lock Randomness on before you bounce a haunted preset.

## Penrose - make any sound rise, or fall, forever
**Retired 2026-12-15** (`retired/Penrose`, not built; the endless climb lives on in Grindstone's Stairs, Ouroboros's Climb and Conflagration's Stair).

(Shown as PENROSE; 1.4.3; 16 presets; free.) Put it on a track: whatever plays seems to climb and climb and never get any higher, like a Shepard tone.
A stair of 3 to 8 voices an octave apart climbs together; the loudest are in the middle of the climb and the ones at its ends are silent, so as a
voice fades out at the top another fades in at the bottom and the ear never finds an end. Lights climb a spiral inside the ring (the stair); echo
rings spread outward with feedback; frost forms when frozen. Nine dials on the ring (Climb, Reach, Weave, Bell, Centre, Feedback, Echo, Spread, Mix); the middle shows the climb speed and the engine in use.
- **Climb** (0 to 48 st/s, default 7) is the speed, **Direction** (drawer) up, down, or up and down. **Reach** is how many octaves tall the stair is. **Bell**
  is how few octaves are heard at once (narrow makes each rising line stand out). **Centre** (+/-12 st) moves the whole stair. The wheel over the stair changes Climb.
- **Weave** chooses how the voices are made. 0 = **Stack**: each voice a pitch-shifted copy of the input (best on pads, voices, tones; **Grain**
  in the drawer sets tight or smooth). 100 = **Sweep**: each voice a resonant filter climbing through the sound, nothing shifted, so drums and noise
  keep their hits (**Sharpness**; **Notches** cuts rising notches instead of lifting rising peaks). In between uses both (equal power).
- **Feedback** (0 to 90%) and **Echo** (60 to 1000 ms): the climbing sound goes round again, each repeat one step higher, so echoes rise
  forever (soft-clipped, so it cannot run away). **Spread** moves left and right out of step for a wide, shimmering image. **Tone** (drawer, 1 to 20 kHz) softens it.
  **Mix** is dry (delayed to line up) to wet.
- Drawer: Direction, Sync to tempo, Bars per octave, Grain, Sharpness, Notches, Tone, Output, Ceiling.
- **FREEZE** (button, also an automatable switch) holds the last moment of the input and climbs it forever; **RESET CLIMB** (or double-click the stair) starts again from the bottom.
- **Sync to tempo** (drawer) makes the climb the song position, **Bars per octave** (1/2 to 16, assumes 4/4): the same bar always sounds the same
  and a bounce matches; Echo snaps to a note length. Stopped, it keeps climbing at the tempo.
- How it works: `SkShepard.h` gives the voices (octave offset and level per voice, constant power). Stack: each voice is a three-head
  crossfading delay-line shifter (the Shifter of `SkDsp.h`) whose window is sized to the shift so the grains stay a sensible length (20 to 100 ms);
  left and right have their own banks. Sweep: a trapezoidal state-variable band-pass per voice, stable while it moves. Everything sits behind a
  fixed 52 ms delay (reported as latency, plus the limiter). Tail up to 3 s. About 3% of a core.
- Presets: Barber Pole, Endless Riser, Sinking Feeling, Cathedral Stair, Sweep the Noise, Notch Ladder, Hybrid Spire, Locked to the Bar, Slow Vertigo, Ghost Stair,
  Up and Down, Rising Echoes, A Hint of Climb, Siren Tower, Dark Descent, Glass Staircase.
- Notes: the stack's highest voices read the input several times faster than it was played, so very bright input can alias there (the bell keeps
  them quiet; a narrower Reach or Tone helps). Percussive input is smeared by the stack; use Sweep for it.

## Changeling - every hit a little different
(RETIRED 2026-12-28: moved to `retired/Changeling` (last 1.17.1), not built.)
(Cantrips II rite; 1.5.3; 14 presets; free.) Put it on a track of repeated one-shots (footsteps, shots, clicks): a transient detector (**Sensitivity** on the ring; **Holdoff**, **Floor** in the drawer) fires a roll per hit that sets pitch, tone, level, tail, stereo, timing and attack inside the ring ranges, scaled by **Amount** (the disc, default 80%; drag it or use the wheel). Ring (default range): **Pitch** (0 to 1200 ct, 350), **Tone** (0 to 12 dB, 6), **Level** (0 to 12 dB, 4), **Decay** (55%), **Stereo** (35%), **Timing** (0 to 12 ms, 4), **Attack** (45%), and Sensitivity (50%). Hit N uses **Seed** + N (drawer), so renders repeat; the count restarts on transport start or RESET ROLLS. **No-repeat** (70%) keeps every roll away from the last two. **Mode** (a button; also in the drawer): **Roll**, **Cycle** (N pre-rolled variants, **Cycle Length** 2 to 16) or **Drift** (slow wander for sustained sounds, **Drift Speed**; needs 8 ms or more look-ahead). A roll lasts only for the hit, so sustained material passes through. **Look-ahead** (Off, 4, 8, 12, 16 or 24 ms, default 8) is reported as latency; with it Off, pitch-ups are mostly lost. Drawer: Mode, Amount, No-repeat, Cycle Length, Drift Speed, Holdoff, Floor, Look-ahead, **Mix**, **Output**, Seed, **Delta Solo** (plays only what it changes). There is no Ceiling. The disc shows each hit as a sigil: round = pitch, out = level, colour = tone. Surround outputs get L/R only. Tail 0.8 s, about 0.4% of a core.
Presets: Footsteps, Gunfire, UI Clicks, Impacts, Sword Hits, Voice Barks, Rapid Fire, Subtle, Wild, Cycle 4, Cycle 8, Drift Only, Slow Drift, Zero Latency.

## Wayfarer - footsteps for games and film
(Cantrips II, with a pixel road scene; 14 presets; free.) The track is only a trigger, or it walks on its own while the transport plays or **Walk** is on. Each step is a heel and a toe contact (toe first when sneaking, a short gap when running); left and right feet alternate and differ a little. Layers: body thump; footwear; surface. The six **Footwear** really differ (1.4.0): Barefoot (a skin slap and toes patting down), Soft Boot (a felt scuff, now and then a cloth rustle), Leather Boot (a hard heel crack, the sole creasing), Hobnail (bright nail ticks, nails scraping off the toe, a chink), Sandal (the flap: the sole slaps back 70 to 130 ms later), Plate Armour (a deep gong, a longer rattle, clank and jingle). Loose **surfaces** (Gravel, Dirt, Sand, Grass, Snow, Mud) are streams of tiny grain contacts, many faint and few clear; hard ones (Stone, Wood Planks, Metal Grate, Metal Plate, Cobbles, Tile) are a few damped inharmonic modes plus a short tail.
- Window (1.14.0, the wide Rite of `SkRiteWide.h`): the 12 surfaces across the top; the pixel road at exactly twice its size on the left (click it to step), with YOUR STEP (name, LOAD, RESET, Recording) and EXPORT (Seed, Variations 1 to 10, Length 2 to 30 s, NEW SEED, SAVE ALL) under it; on the right GAIT (Weight, Pace 40 to 200 steps per minute, Stagger, Left-Right, Sync: Free, 1/2, 1/4, 1/4 T, 1/8), SHOE AND GROUND (Footwear; Shoe, Body and Texture trims, -100 to +100; Wetness) and Trigger, Sensitivity, Distance, Width, Dry, Output. TAKE A STEP, WALK and the drag chip at the bottom. Gear: Light mode, Ceiling, RENDER AGAIN, Lock random.
- Trigger: Walk, **Input Hits** (every transient is a step), or STEP (an automatable switch). Same Seed gives the same walk; **Variations** render a Length-second walk each to stereo WAVs you drag out (Sync renders at 120 bpm). Drop one recorded footstep (up to 12 s) to replace the heel and toe contacts (**Recording**); it is saved with the session. Latency 1.5 ms, tail up to 3 s. 14 presets: Forest Path, Dungeon Flagstones, Wooden Floor, Gravel Drive, Snow Crunch, Swamp, Sand, Metal Walkway, Armoured Knight, Barefoot Stone, Sneaking Thief, Running Soldier, Limping Wanderer, Cobbled Street; 3 to 7.5% of a core. Likely best: hard surfaces, gravel, snow, plate armour. Weaker: sand, mud, barefoot, wet splash. The 1.4.0 footwear are not auditioned yet. 1.7.0: a contact is a force pulse (length from the shoe, ground, weight and force), loose ground remembers packing, each walker has habits (firm, scuffed, crisp), pebbles skitter and grains are flung at toe-off, a wet suck and plip (not auditioned).

## Alembic - liquid and fire
(RETIRED in the 2026-11-11 review pass: moved to `retired/Alembic` (last 1.3.1), not built.) Made of many small events, never filtered noise. Water: bubbles are decaying sines that glide upward, each with a tiny splash tick. Sources **Drip, Brook, Pour** (a filling vessel), **Splash, Boil**. Fire: pops are impulses through resonators, mostly faint, sometimes loud, in clusters. **Crackle, Campfire, Torch, Blaze, Embers**, plus **Quench** (hot metal into water). **Element** (-100 to 100) morphs the source toward its counterpart (Drip to Embers, Brook to Crackle, Pour to Torch, Splash to Blaze, Boil to Campfire). **Continuous** exports seamless loops; **Input Hits** makes each hit one event; a dropped drip, pop or ember recording replaces the synthesised contacts. Weakest were Pour and the roar in Torch and Blaze.

## Vessel - an EQ, a compressor and a transient shaper that share one vessel of liquid
(group `alternative`, `SkRite.h`; 2.11.0; 81 presets (2.9.0: a Shape EQ card, a rebuilt transient detector, 25 new presets); free; VST3 categories EQ | Dynamics | Distortion. Not auditioned yet: the editor was only syntax-checked (no JUCE here); a first build, Link and an audition are still to do.) The tank is the spectrum (20 Hz to 20 kHz, log, left to right); water height is gain. Each job works on its own: set the others to zero and it is just that job. Zero latency throughout.
- **Tone (the EQ)**: 32 or 64 band-pass analysers find the "hot" bands, past a **Tone Threshold** dead zone (0 to 12 dB, default 3). **Focus** (default 50%) chooses what hot means: 0 = against the whole spectrum (evens the tone), 100 = against neighbours two or more bands away (only narrow spikes and ringing). **Tone** (the parameter is named Tame / Emphasize: -100 to +100%, default -40) drains the hot bands to the left and fills them to the right; **Lift Cool Bands** moves the quiet ones the other way at half strength; **Range** caps the move (3 to 18 dB, default 12); **Speed** (default 50%) is the tide. The water is a 96-cell wave tank at a fixed 60 Hz step; at high Focus the cells couple weakly so a one-band resonance stays a one-band dent. Gains drive B peaking filters in series.
- **Zones (the dynamics)**: the signal is split into three zones at **Zone 1 | 2** and **Zone 2 | 3** (Linkwitz-Riley 4, flat when summed; detection linked across the channels). Each zone has a fast and a slow layer of water. **Loudness** pushes each zone into the rest (up to +18 dB) and the ceiling holds the top; **Zone 1/2/3 Push** trims each zone. **Squash** is compression (soft knee, 1:1 to 10:1) from **Squash Threshold**. **Splash** (attack) and **Pool** (sustain) are a transient shaper on the difference between the fast and slow layers, so they do not depend on level (steady tones are untouched; a tail more than 24 dB under the pool, and near-silence, are left alone). **Hush** is a denoiser in front of the dynamics (1.28): each zone's own level is compared with a floor (from -78 dB at Hush 0 to -40 dB at 100) before the push, the squash and the transient shaper, and each dB under the floor is turned down 2 dB more (up to 30 dB; it opens in 1.5 ms and closes in 50 ms), so Loudness does not lift the noise. With every dynamics control at zero the zones are skipped and the output is the input, exactly.
- **Materials (2.4.0)**: a LIQUIDS / MATERIALS button swaps the seven liquids for Sand, Dirt, Gravel, Clay, Rock and Iron filings, which add static friction, repose and grain to the gain (`kMaterials`, `tests/t_materials.cpp`).
- **Liquid** sets how the tone water moves and how the zones breathe (attack, release, how heavy): Font (holy water: quick, clean), Chrism (anointing oil: smooth), Mead (ritual mead: thick glue), Quicksilver (hard, instant), Elixir (light, quick), Ichor (black, narrow spikes in the tone tank), Pitch (barely moves). Measured, the gain reaches 90% of a squash in about 7 ms (Font), 18 (Chrism), 71 (Mead), 4 (Quicksilver), 4 (Elixir, Ichor), 295 (Pitch). The gain is a spring with separate attack and release speeds; the transient layer has its own fast spring.
- **Walls**: the two zone crossovers are walls in the tank (**Walls In Tank**), plus an optional **Extra Wall**. Water inside a bucket evens out; **Wall Leak** is how fast neighbours trade water; **Wall Height** is the rim: water above it spills over.
- **Heat** adds grit without adding volume: three styles, **Ember** (soft tanh), **Brand** (hard knee) and **Chalice** (lopsided, so even harmonics), each 2x oversampled, unity gain for small signals, a threshold that falls as Heat rises, and a makeup fitted so a -15 dBFS rms signal keeps its level (within 0.3 dB). **Sizzle** saturates only the highs (above about 4 kHz, relative to their own level) and adds the new harmonics back, so the lows are untouched (500 Hz moves 0.00 dB). **Ceiling** (a soft clip, transparent below 90% of it; default -0.3 dB), **Mix**, **Output**, **Hear Change** (processed minus original).
- **Remove / Add** (1.5, the master): left removes (Tame, Hush, a little Squash), right adds (Emphasize, Lift Cool Bands, Loudness, Sizzle); 0 is neutral; works on top of the other controls.
- **The boost is capped**: Loudness plus Zone Push is limited to +22 dB per zone. Measured on -50 dBFS pink with everything pushed (Loudness 100, Heat 100, all pushes +12, Sizzle 100), the most it adds is +25 dB; Tone adds up to 18 dB (24 with Storm) on the bands it is acting on. On loud material the Ceiling holds the top.
- **Storm** is one knob that pushes everything: more Tame / Emphasize, Squash, Loudness and Heat, a wider Range, a faster and less damped tank, and the sound's spectral changes whip up waves on the surface. Measured on a hopping tone over pink noise, the curve's movement is 0.1 dB with Storm 0, 1.6 dB at 25%, 3.9 at 50%, 8.7 at 100%.
- Relation to Sieve: Sieve already cleans humps and ringing automatically (STFT, 43 ms delay, cuts only), so Tone at high Focus overlaps it. What Vessel adds: zero latency (usable while tracking), Emphasize, the compressor and transient shaper in one tank, the liquids, the zones, and a moving, sloshing EQ you can play by hand. The loudness side follows the idea of BOOM Library's Uberloud (a simple three-band loudness processor with a clipper and a denoiser), built differently.
- **The window** (a Rite, `SkRite.h`): the vessel across the middle (liquid coloured by the Liquid: pale blue Font, amber Chrism, gold Mead, silver Quicksilver, violet Elixir, crimson Ichor, black-brown Pitch; walls up to their rim with a gap at the foot; rain when Storm is up), and under it the strip (bars: how far each band is above or below; gold line: the EQ applied; the three zone gains above the vessel). Eleven dials on the ring: Tone, Focus, Liquid, Loudness, Squash, Splash, Pool, Hush, Heat, Storm and Remove / Add. Drag in the liquid to pour, Shift to scoop, Alt or right-drag to stir, double-click (or LEVEL IT) to level it; HEAR CHANGE plays only what Vessel does; a status line names the hottest band. The settings drawer (two pages) holds, on page 1, Mix, Output, Ceiling, Speed, Range, Tone Threshold, Bands, Lift Cool Bands, Squash Threshold and the three Zone Pushes, and on page 2 Heat Style, Sizzle, the two zone crossovers, Extra Wall, Walls In Tank, Wall Height and Wall Leak. Palette: black, wine and gold. Stereo pair only; tail 0.1 s; latency 8 ms (the bass-safe limiter at the Ceiling).
- Planned, not built: **Link** (a Send instance publishes its band levels, a Receive instance on another track uses them as its input to carve space, no audio routing; shared in-process memory by channel, so it fails if the host sandboxes plugins, and the UI must say Linked / No sender), an optional VST3 sidechain input, Capture (store a section's average spectrum as the target), freeze, per-zone liquids. (Hear Change already plays what Vessel adds or removes.)
- Offline test (`plugins/alternative/Vessel/tests/t_vsl.cpp`) passes: neutral is the input exactly; Tame cuts a +12 dB tone out of pink noise by 14.4 dB and Emphasize raises it 14.5 dB while a quiet tone elsewhere moves 0.3 dB; pink alone moves 0.01 dB; silence stays silent with everything on; Hear Change plus dry equals the output; sealed walls keep a poured bucket apart and leaky ones trade; a broad bass hump drops 4.8 dB at Focus 0 and 0.6 dB at Focus 100; the three zones sum flat to under 0.01 dB; Squash presses a loud sine 11.3 dB and leaves a quiet one alone, and a loud bass leaves a quiet 5 kHz tone untouched; on drum-like bursts Splash moves the attack-to-tail ratio by +4.2 / -4.1 dB and Pool by -6.3 / +2.8 dB at +100 / -100 (a steady tone: 0.00 dB); Hush drains -30 dB debris and leaves a normal level alone; Loudness 100 adds +18 dB with the peak at 0.64; Heat 100 puts the 3rd harmonic at -13 to -16 dB in all three styles, with even harmonics only in Chalice (2nd at -18 dB against none), and holds a -15 dBFS pink's level within 0.3 dB; Sizzle puts a 15 kHz harmonic 16 dB under a 5 kHz tone and leaves a 500 Hz tone alone; everything pushed on -50 dBFS pink adds +25.1 dB at most; no NaN and peaks under 3 on 714 combinations (every preset of that time, seven liquids, 32 and 64 bands, 44.1, 48 and 96 kHz, impulse, DC, Nyquist; not re-run since the Remove / Add presets); repeats bit-identically. `tests/t_take.cpp` covers Remove / Add (0 is exact; on pink noise with a standing-out 1 kHz tone, -100 drains the tone by 4 dB and +100 fills it by 12 dB). CPU about 1% (tone only, 32 bands), 2 to 3% (everything, 32 bands) and 3 to 4% (everything, 64 bands) of a core. Not heard yet: tune from listening notes (listen first for pumping or a swirly sound when Tame is pushed, for Splash and Pool on real drums, and for Heat and Storm at the top).
- Presets: Vessel; Just EQ: Tame Harshness, Ring Remover, Even Out Bus; Just Comp: Glue, Level It; Just Transients: Snap, Sustain; Loud Voice, Loud Guitar Solo (Chalice), Quicksilver Slam (Brand), Mead Bus; Elixir Air, Living Pad, The Pitch, Storm Front, The Vessel Overflows; Take Away, Give Life (the Remove / Add ones).

# Cantrips III
Rites for game-audio design (`SkRite.h`, group `plugins/cantrips3/`, workflow `build-cantrips3.yml`): Plate, Quarrel and Undercroft. All free; not auditioned yet except where noted. Engines are plain C++ with offline tests in each `tests/`. Plate, Quarrel and Wayfarer also render **variations** to files; Distance (the fourth, 1.3.0) is retired.

## Distance - a sound far away, on the move or behind a barrier
(RETIRED: merged into Farcall 1.3.0, which has Motion, GO, Doppler, Speed and Closest; moved to `retired/Distance` (last 1.3.0), not built.) A live moving-source version of Farcall's distance: a log distance with inverse-distance level (Rolloff), Air, travel-time delay and true Doppler, a room tail that does not fall with distance, Approach / Recede / Pass By (also in binaural / 5.1 / 7.1) and a barrier (Door, Wall, Thick Wall, Glass, Underwater, Muffled) that opens and closes.

## Quarrel - projectile flybys and impacts
(1.7.1; 14 presets.) A map from above: you are the small triangle in the middle, ahead is up the page. Each shot flies a straight path at a steady speed in one of four **Paths** (left to right, right to left, toward you, away) and is a glowing dot with a trail. The sound is made as it goes (noise body, hiss, whistle or tone, tumble, roar for fire) and heard through a moving delay (true Doppler, capped so very fast shots stay stable), with the level, air, pan and elevation of its position. Since 1.7.0 the whistle of an arrow, bolt, spear and star is turbulent (its pitch wanders, its level flutters in gusts, it has an overtone and lifts with the speed), arrows and bolts have a fast fletching buzz, and a bullet a thin falling zip; Spell Bolt, Axe and Fireball keep their old voices. **Projectiles**: Arrow, Crossbow Bolt, Bullet, Thrown Axe, Spear, Spell Bolt, Fireball, Throwing Star.
- **Nine dials on the ring**: **Speed** (10 to 1000 m/s, default 70), **Range** (10 to 300 m, 60), **Closest** (1 to 40 m, 4), **Size** (lower and heavier), **Spin** (tumbles), **Crack** (the snap at the closest point, full strength above 343 m/s), **Impact** (the Impact Level), **Ring** (how long it rings or splashes) and **Variation** (varies each shot's speed, size, spin, closest approach and tone). Buttons FIRE (or click the map) and NEXT PROJECTILE, and the DRAG VARIATIONS chip.
- **Impact** (None, Wood, Flesh, Stone, Metal, Shield, Water, Ground; default Wood) happens where the path ends and arrives after flight time plus its own travel time. Since 1.7.0 an arrow, bolt or spear that sticks in wood, flesh or a shield keeps vibrating (a clamped beam: three modes, 0.35 s), stone, wood, ground and metal throw chips and grit (3 to 9 ticks over up to 0.45 s) and flesh gets a squelch; the impact voice holds 32 modes.
- **Triggers** (drawer): Fire Button (the button, a map click or the automatable **Fire** switch), **Input Hits** (every transient fires a shot, at least 0.08 s apart; **Sensitivity**), **Repeat** (every 0.3 to 8 s while the song plays or Fire is on). Up to six shots fly at once. **Seed** repeats the sequence.
- **Drawer**, two pages. Page 1: Projectile, Path, Impact, Trigger, Repeat, Sensitivity, Seed, Variations, Length, Output, Ceiling. Page 2: **Height** (0 to 20 m, default 1.5; overhead in binaural), **Doppler** (0 turns it off), **Dry**, Lock Randomness.
- **Export** (1.1.0): the **DRAG VARIATIONS** chip drags **Variations** (1 to 10) WAV files (**Length** 2 to 30 s each, trimmed, faded) into your DAW or game project; variation k uses seed + k. One shot per file (the Repeat sequence when Trigger is Repeat).
- Presets: Arrow Past Your Ear, Volley Incoming, Crossbow Bolt, Bullet Crack, Ricochet, Thrown Axe, Javelin, Spell Bolt, Fireball, Shuriken Volley, Shield Block, Splash Down, Cannonball Overhead, Magic Missile Swarm.
  1.10.0: the whistle follows the speed, an arrow or bolt's shaft rings (a thrum), fletching is wind-driven flutter, each shot has one of three body variants and each impact one of three strikes; impacts have splinter and chip rain, flesh squelch and plip, beating metal, shield rattle, a ricochet whine and water droplets (not auditioned).
  Latency 1.5 ms, tail 3 s; six shots in 7.1 take only a few percent of a core. The 1.7 flybys and impacts are not auditioned yet: tell me which arrows into wood and flesh, bullets and stone chips are better or worse.

## Plate - armour, cloth and gear
(1.6.0; 16 presets.) Built from small events. **Movement** (Walk, Sneak, Run, Fight, Idle Shifting, Ride) makes pulses at the **Pace** (30 to 200 per minute); each shakes loose a cluster of pings of the **Gear** (Plate Armour, Chainmail, Leather Armour, Cloth & Robes, Coin Purse, Chains & Shackles, Keys & Buckles, Satchel & Bottles): damped modal tones with a noise click, detuned per contact, spread over a moment by **Looseness**. Under them a **Rustle** layer (grains of band-passed noise) swells with each movement, and leather, old gear and chains add **creaks**. 1.8.0: pings are weighted by a contact pulse, creaks are stick-slip, coins, chains, keys and mail bounce, each wearer has habits (firm, loose and rattling, heavy), the rustle has a lower layer and there are small events (shing, slap, flap, buckle). **Effort** (how hard), **Weight** (lower, longer rings), **Wear** (duller, damped, more creak), **Stagger** (human timing and force), **Width** (feet alternate sides).
- Nine dials on the ring: Pace, Effort, Looseness, Weight, Wear, Rustle, Stagger, Width and Dry (your own track). The figure in the middle makes one movement when clicked; buttons STEP and NEXT GEAR; the DRAG VARIATIONS chip.
- Drawer: Gear, Movement, Trigger, Sensitivity, Move, Seed, Variations, Length, **Your Sounds**, Output, Ceiling, and the buttons LOAD CONTACTS, LOAD RUSTLE, LOAD CREAKS and CLEAR MY SOUNDS.
- Moves while the song plays, with **Move** on, once per **Step** (button, click the figure or the automatable switch), or from **Input Hits** (Trigger: Moving or Input Hits). **Seed** repeats the sequence.
- **Your own sounds** (1.2.0): three banks (contacts, rustle, creaks) hold up to four recordings each (first 3 s kept). Contacts play at a pitch and level set by Weight, Effort and the gear; rustle plays as grains under the movement; creaks play whole. **Your Sounds** (default 100%) blends them with the built-in sound (0 is exactly the built-in sound; a bank with nothing loaded uses the built-in). Saved with the session and used in exports.
- **Export** (1.1.0): the **DRAG VARIATIONS** chip drags **Variations** WAV files (**Length** seconds each, trimmed, faded) into your DAW or game project; variation k uses seed + k. Plate walks, stops and lets the last contacts ring out.
- Presets: Knight on Patrol, Knight Charging, Rusted Armour, Chainmail Hauberk, Mail Skirmish, Leather Scout, Worn Leather Jerkin, Robes in Corridor, Cloak in the Wind, Coin Purse Run, Treasure Hoard Shift, Prisoner's Chains, Jailer's Keys, Merchant's Satchel, Rider's Tack, Fidgeting Guard. Latency 1.5 ms, tail up to 3 s.

## Undercroft - a catacomb that should be empty
(1.5.1; 17 presets.) A cult's catacomb stretched into something endless and dim, with **nothing added**: since 1.1.0 it is only your sound in the place (the drone, footsteps, doors, dragging, murmur and the slip's pressure and pop, with Presence, Nearness, Creep, Activity, Width and Seed, were removed). Silent input stays silent in every chamber and preset. Eight dials on the ring round a sigil (an eye in a triangle in a circle). Three parts:
- **The place**: six **Chambers** (Crypt, Nave, Cistern, Catacomb, Ossuary, The Between, a huge dim empty space), each with its own hall size, tail and walls (so Hall and Dim mean a little different things in each). **Hall** (reverb on your sound, default 60%; the wheel over the circle too), **Dim** (darker walls, 40%), **Dry** (your own sound's level), **Wrongness** (15%: the hall wobbles and the air now and then goes missing for a moment; the candles gutter with it).
- **The slip**: **Slip** (switch, SLIP button, or double-click the circle) dives your sound dark and ducked, and comes up in the **Slip To** chamber (default The Between) over **Slip Time** (1 to 12 s, default 4); switch it off to slip back. The status says Slipping down... and then Coming up somewhere else..., the footer HERE or SOMEWHERE ELSE, and an iris closes over the circle during a slip. NEXT CHAMBER steps the chamber.
- **1.5, the weird ones** (four dials on the ring, all 0 by default, old sessions open with them at 0): **Ghost Choir** (two ghosts of your sound, a fifth up and an octave down, drifting out of tune), **Backwards** (reversed swells before the echo), **Warp** (pitch drifts on the way into the hall), **Stuck** (the tail sometimes refuses to die for a few seconds). Chamber changes and slips no longer click (the hall ducks, changes while silent, and comes back).
- Drawer: Chamber, Slip To, Slip Time, Output, Ceiling, Lock Randomness (the missing air and the sticking tail). Tail up to 10 s; latency 1.5 ms; moderate CPU (a multi-line reverb).
- Presets: Empty Crypt, Processional Nave, Drowned Cistern, Catacomb Watch, Ossuary Hush, The Between, Wrong Catacomb, Wrong Hall, Slip Into the Between, Slip Into the Cistern, Vigil, Ghost Nave, Backwards Crypt, Warped Cistern, Stuck in the Between, Choir in the Walls, Everything Is Wrong.


## Bell of Silence - swallow the sound of whoever wears it
(RETIRED 2026-12-28: moved to `retired/BellOfSilence` (last 1.8.1), not built.)
(1.0.0; 11 presets; Cantrips III Rite; engine tested offline, editor not compiled, not heard yet.) For foley and game audio where something should move without being heard. Look taken from a reference picture: an old black card, a worn gold border, a hand holding a bell in verdigris stipple (`BellOfSilenceArt.h` makes the dots; the bell swings when it tolls).
- **The wearer**: a sound that comes in sharply (a fast follower well above a slow one, on the highs only) is pulled down before it is heard (2 ms look-ahead) and held down for **Absorb**, so its body and ring go too. **Hush** is the depth, **Wearer** how readily a sound counts as sharp (0 = off), **Radius** how far down it reaches (about 3 kHz at 0, the whole sound at 100), **Muffle** how much dull felted remnant is left of what was taken (0 = dead air). Steady sound (pads, ambience, held notes) is never touched. Stereo-linked.
- **The bell**: **Silence** (switch, SILENCE button, double-click the card, automatable) closes the silence over everything, highs and lows, over **Close Time** (0.05 to 6 s) with a muffled toll, and opens it again with a softer one a fourth lower. **Bell** is the toll's level, **Toll** its pitch (eight inharmonic partials with a felt roll-off, a 3 ms soft strike). TOLL, or a click on the bell, strikes it by hand.
- On the card: rings of sound come in from the dark; swallowed ones are pulled into the bell and go dark; the dark closes in as Silence does. Dials: Hush, Wearer, Radius, Muffle, Absorb, Close Time, Bell, Toll. Drawer: Silence, Output, Ceiling, Lock Randomness.
- Latency 2 ms + the limiter's 1.5 ms; tail 6 s (the bell); light CPU. A sharp sound's first fraction of a millisecond can still get through (the peak is about 10 dB down, the body about 16 dB with the defaults); to be sure, raise Hush and Wearer.
- Presets: Bell of Silence, Soft Footfalls, Thief in the Hall, Chain and Cloth, Armour Hushed, Held Breath, The Bell Is Rung, A Slow Hush, Gone Dead, Felt and Wool, Sleeping Cathedral.
- To do: a first build, then audition on real foley (footsteps, armour, cloth) and tune from notes. Click and double-click on the card, the swing and the ring drawing are unseen.

## Aeolus - a ten-band frequency shaper whose curve follows the loudness
(1.1.0; 26 presets; Cantrips III Rite; engine tested offline, editor not compiled, not heard yet..) Like a wind harp, it sounds different in a breeze and in a gale.
- **Two curves**: you draw a **Calm** curve (the gain of each band when the sound is quiet) and a **Gale** curve (when it is loud). Between **Calm Level** (-80 to -30 dBFS RMS, -50) and **Gale Level** (-40 to 0, -15) the EQ morphs smoothly from one to the other (a smoothstep), so a quiet passage and a loud one get different tone from the same plugin: a loudness contour, a mix that opens up as it swells, a harshness tamed only when it is loud.
- **Ten bands**: a low shelf (80 Hz), eight bells (140 Hz, 250, 450, 800, 1.4 k, 2.5 k, 4.5 k, 8 k; Q 1.6 at Width 100 %) and a high shelf (12 kHz), ordinary EQ filters in series: no crossovers, no phase smear, and with every point flat the sound passes untouched. Series bells overlap, so the filter gains are solved (a 10 x 10 ridge inverse, rebuilt when Width changes): the response at each band's centre (50 Hz and 16 kHz for the shelves) is the gain you set, to within a fraction of a dB (+-6 dB reads 5.8 to 5.9).
- **Follow**: **Whole sound** (one loudness, the RMS of the mid signal over 50 ms, decides the morph for every band) or **Each band** (every band follows its own level: a loud bass can leave the highs on their Calm curve). **Gust** (10 ms to 4 s, 300 ms) is how fast the curve follows (short is a dynamic EQ, long is a slow tilt that follows the passage). **Width** (50 to 200 %) widens the bells, **Tilt** (+-6 dB/oct around 1 kHz) is added to both curves. **Process**: Both, Mid or Side (the loudness is always taken from the whole sound). **Match Level**, **Mix**, Output, Ceiling.
- The card: Bell of Silence's card with a harp; each string is a band, with a verdigris Calm point on its left and a gold Gale point on its right (drag them; shift-drag moves a string's two together; double-click resets; the wheel nudges; SWAP exchanges the curves; RESET flattens), two curves joining them, a cream ribbon for the gain being applied now, and wind streaking across the strings, stronger the nearer Gale. Dials for Calm Level, Gale Level, Gust, Tilt and Width along the bottom; pills for Follow, Process and Match. Latency: the limiter's 1.5 ms; light CPU (under 1 %); linked to Puppeteer.
- Presets: Aeolus, Loudness Contour, Open When Loud, Tame the Shout, Warm When Soft, Bass Opens Up, Vocal Rider, Drum Bus Breathes, Telephone When Quiet, Mix Bus Gentle, Mid Scoop on Peaks, Air on Whisper, Dark Quiet Bright Loud, Thin When Loud, Dialogue Presence, Smooth Peaks, Loud Gets Boom, Side Opens Up.
- **Game assets (1.1.0)**: eight **distance** presets (Distance 5 / 15 / 40 / 100 m, Through a Wall, Around a Corner, Far Room Indoors, Under a Blanket: the highs and the level go down, and a loud source loses less on the Gale curve); **Speaker** (gear and a pill: Off, Phone, Handheld, Laptop, Earbuds, TV, Small radio; a band-limit, a presence bump, mono for the small ones; monitor only, switch it Off to render); **Delta Listen** (the shaped sound minus the original); an **A / B** pair; and a footer with LUFS and crest in and out.
- To do: a first build, then audition on real mixes and voices: whether the morph reads as a musical loudness contour or as pumping (Gust is the first thing to try), whether the default Calm and Gale Levels (-50 and -15 dBFS RMS) suit your material, and whether a band solo or a frequency display is wanted. Next to consider: an input spectrum behind the strings, a sidechain for the loudness.

## Temper - a spectral splitter
(2.0.0, 2026-11-23; was a three-band transient shaper, which is gone (the old plugin is in `retired/TemperOld`); licence product 17; a Grand Hand, VST3 category Filter; not compiled (no JUCE here), not heard.) After Bitwig's Spectral Suite. One STFT (Hann, 75 % overlap, 1024 / 2048 / 4096 points; the delay of 21 / 43 / 85 ms is reported) gives every bin a share in each stream of the chosen **Mode**; the shares add to 1, so with every stream at 0 dB the output is the input, delayed (measured -300 dB). The four modes:
- **Transient** (Transients, Tones): a bin whose magnitude jumps over a slow reference (it rises over **Decay**) is a hit; **Tilt** moves the threshold, **Smoothing** smooths the split over frequency and time.
- **Freq** (four streams): the bins are dealt round-robin to the streams by position along the log spectrum: **Splits** cycles of four, **Nudge** slides the pattern, **Spin** turns it.
- **Loud** (Loud, Mid, Quiet): each bin's level (smoothed by **Rise** and **Fall**, tilted in dB per octave, optionally against the loudest bin: **Relative**) against **Loud Level** and **Quiet Level**.
- **Harmonic** (Odds, Evens, Nons): the fundamental in **Low** to **High** from a harmonic product spectrum, each bin's harmonic number; a bin within **Sensitivity** of a harmonic and over the **Threshold** belongs to it. **Harmonics** picks how the first two streams are dealt: Every 2nd (odds, evens), Every 3rd, or the Fundamental against its overtones.
Each stream has **Gain**, **Pan**, **Mute** and **Solo**; **Mix** blends with the input; **Output**; **Quality**. **Export** (This mode / All four modes) and the drag chip render each stream of a kept sound (ARM INPUT, or drop a file on the screen) as its own mono file: a private engine with only that stream soloed.
On screen: the plate is the console's screen (the spectrum, every bar coloured by the stream it is in; the four modes are its tabs; two tape reels), the cards THE SPLIT (the dials of the mode), THE BLEND, THE EXPORT and, two units wide, THE STREAMS. Tests (`tests/t_tpr.cpp`, synthetic only): the streams add back to the input in every mode and quality; the clicks of a drum-like signal are in Transients and its steady tone in Tones; the four Freq streams carry about a quarter each; a loud and a quiet tone go to Loud and Quiet; the odd harmonics of a 200 Hz tone are in the first stream and the even ones in the second; Mix 0 is the input; Pan; every preset; 1.3 % of a core at Fine. 17 presets (Hits Only, Tones Only, Punch Up, Soften the Hits, Long Transients, Spectral Spread, Comb Whirl, Two Halves, Lift the Quiet, Tame the Loud, Gate the Quiet, Only the Mids, Even Harmonics, Odd Harmonics, Noise Only, Fundamental Alone, Hollow Tone).

## Leviathan (back), Behemoth after Lowender (2026-11-17)
- **Leviathan 1.10** is `plugins/alternative/Leviathan` again (see `retired/README.md` for why it was retired); a Rite editor, the same engine.
- **Behemoth 1.11**: Low-pass (added notes only) and Band (Low / Mid / High = 0.5 / 1 / 2 times Range).

## Rift - a width tool on a drawn curve
(1.0.0; 15 presets; Cantrips III Rite, free; engine tested offline on synthetic sounds, editor not compiled, not heard yet.) A card with a crack down the middle. **Width by frequency**: eight bars (100, 200, 400, 800 Hz, 1.6, 3.2, 6.4, 12 kHz), each 0 to 300 % (100 % = as it is, 0 % = mono, 200 % = the side twice as loud); drag a bar, or paint across several, double-click to reset. The bands are Linkwitz-Riley (24 dB/oct) splits of M and S, built top-down with all-pass compensation so they add back to the input's level at every frequency (measured flat to 0.02 dB); M's bands are added back as they are, S's are scaled. With every bar at 100 % and Conjure off the engine fades to the plain input, so a flat curve is the input exactly.
- **Anchor** (0 to 100 %): the more centred the sound is right now (M against S, 30 ms), the less the curve may move it. A centred voice keeps its image, a wide ambience around it still opens. **Span** (0 to 200 %) scales the whole curve.
- **Conjure** (0 to 100 %): width from nothing, for a really mono input only (a gate on how mono it is; a stereo sound is left alone): a copy of M through a slow seeded drifting delay (0.9 ms +/- 0.25), four all-passes and a 250 Hz high-pass is added to S, so L+R is still 2M and the mono sum does not change; nothing is conjured under 250 Hz. The same input repeats exactly.
- **Ward** (on by default, Ward Limit 0.5 to 12 dB, 3): the mono safety. The widening is held back whenever the mono fold-down (M against M+S, in power) would lose more than the limit, and never below the width the sound arrived with. **Mono Check** plays the sound as a mono speaker would (a button; presets never touch it).
- The card: a phase scope in a ring (a mono sound is a vertical line, a wide one a cloud; with its own gain), the crack that opens and glows with the width, four dials (Span, Anchor, Conjure, Ward), the curve with a dot on each bar for the width it has right now, and at the foot the fold-down loss and the correlation. Gear: Ward, Ward Limit, Output, Ceiling. Stereo in, stereo out; latency is the limiter's 1.5 ms; CPU about 2 % of a core with everything on.
- Presets: Rift (flat), Gentle Wide, Wide Top, Big Mix Bus, Mono Bass Wide Air, Narrow It, Mono, Ambience Spread, Dialogue Anchor, Conjure Gently, Conjure Wide, Conjure Mono Ambience, Hollow Sides, Mid Focus, Extra Wide Warded.
- To do: a first build, then audition on a real mix bus, real dialogue with an ambience, and a mono ambience through Conjure: does the Conjure smear sound like width or like phasing, does the Anchor's 30 ms follow feel natural on speech, and are the curve and Ward limits in the right places. Tests: `plugins/cantrips3/Rift/tests/rift_test.cpp`.

## Shroom - an EQ, a compressor and a transient shaper in one grid
(1.0.0; 18 presets; Cantrips III Rite; engine tested offline, editor not compiled, not heard yet.) Not three modules in a row: one surface. The gills under the cap are **eight bands** (across) by the **three phases of a hit** (down), and every square is a cell with a **Gain** and a **Squeeze**.
- **Bands**: a 100 Hz low shelf, bells at 200, 400, 800 Hz, 1.6, 3.2 and 6.4 kHz (Q 1, an octave apart) and a 10 kHz high shelf. **Phases**: **Attack** (the first Attack Length, 1 to 40 ms, 8), **Body** (the next Body Length, 10 to 400 ms, 80), **Tail** (everything steady and what is left). A fast follower over a slow one finds hits (**Sense**); the weights always sum to 1 and the sound is held back 2.5 ms so they are set before a hit is heard.
- **Gain**: -18 to +18 dB; the response at a band's centre is the number you see (the filter gains are solved so overlapping bells do not stack; the shelves are measured at 60 Hz and 14 kHz).
- **Squeeze**: -100 to +100 %, against the band's own recent level (0.8 s), so there is no threshold. Above 0 it compresses (100 % holds the band to its average), below 0 it expands (louder moments louder, quieter ones quieter). It works per phase, so "compress the attack of the lows", "expand the attack of the highs" and "tame the tail of the low mids" are one square each. Limited to +-12 dB of excursion; below -72 dB nothing moves.
- **Built from ordinary EQ filters in series, not a multiband split**: no crossover phase shift, so hits keep their punch, and with every cell flat the sound is untouched (the input delayed, exactly). Latency 2.5 ms + the limiter's 1.5 ms; light CPU (1.6 % of a core).
- Gear: Sense, Attack Length, Body Length, **Mix** (parallel, time-aligned), **Match Level** (keeps the output as loud as the input so you judge the shaping, not the loudness), Output, Ceiling, Lock Randomness. RESET flattens every gill.
- The card: a spotted mushroom in verdigris stipple on Bell of Silence's card. The gills are the control: drag a square up or down for gain (raised cells are bright verdigris, cut cells rust); shift-drag or right-drag for squeeze (the gills draw close together when it compresses, loosen and wave when it expands); drag a phase name or a band label for the whole line; double-click to reset; wheel = gain (shift: squeeze). A ribbon across the cap is the gain being applied now, spores fall from the gills with each band's level, three bars at the foot (left of the stem) show which phase of a hit the sound is in.
- Presets: Shroom (flat), Punch, Snap, Weight, Tame the Tail, Smooth Top, Open Air, Dry the Room, Glue, Even Out, Boom Control, Dialogue Presence, Kick Thump, Snare Crack, Footsteps Forward, Soften Everything, Wide Open, Hard Squeeze.
- To do: a first build, then audition on real drums, voices and a mix: whether the squeeze reads as compression and expansion or as pumping and modulation, whether Sense and the two lengths cut where a real hit changes, and whether the 8 x 3 grid is the right size (more bands? a fourth phase?). A template-matching mode ("Mold": reshape every hit toward a learned envelope) could be added as a mode.

## Visage - your voice spoken through a worn object
(1.0.0; 12 presets; Cantrips III Rite; engine tested offline, editor not compiled, not heard yet.) A voice is spoken through a **helmet**, a porcelain **mask**, an iron **cage**, a hollow **statue**, a rusted **pipe**, a **barrel** or a **skull**. Not a filter preset: each object has its own modes, its own gap, its own loose parts.
- **Object** picks what you speak through. **Size** scales it (small is tinny, big is deep; it moves the ringing modes by up to about two octaves and the cavity's comb delay). **Closed** is how shut it is (the wall's low-pass runs from open to sealed, the enclosure cut or boost and the cavity's feedback grow with it). **Body** is how much it rings and booms with your voice (four resonant modes per object, unit gain at their peak, so Body 100 % adds about 9 dB at a mode). **Rattle** is how much its loose parts rattle: an onset (the start of a word or a hard sound) throws a few short, tuned, ringing ticks, each in its own place. **Rust** detunes the modes slowly and unevenly, flutters the wall, shortens the ringing and adds a scrape that follows the voice. **Breath** is how much of the voice's high band and breath noise leaks through the gap (the visor slit, the mouth hole). **Tone** is a high shelf on the object.
- Gear: Dry (your own voice, 0 by default), Output, Ceiling, Lock Randomness. NEW WEAR picks a different set of rattles and a different drift of rust; the same seed repeats exactly.
- The card is an old black card with a hooded figure in verdigris stipple. The object is drawn over the hollow where the face should be: it glows with the ringing, breath leaks through its gap, and sparks fly when the loose parts rattle. The dials stand on the ring (Object, Size, Closed, Body, Rattle, Rust, Breath, Tone).
- Presets: Visage, Knight Behind the Visor, Porcelain Smile, The Cage Speaks, Statue Awakens, Down the Pipe, Voice in a Barrel, Skull Whisper, Rusted Armor, Too Big a Head, Tin Can, Half Stone.
- Stereo in, stereo out: the middle goes through the whole object, the sides only through its wall; the rattles are placed at random across the width. Latency is the limiter's (1.5 ms).
- To do: a first build, then audition on real dialogue (does each object read as an object or as a filter? is Rattle too busy? do the onsets catch real words and breaths?) and tune from notes.

## Fracture - an impact that remembers every hit
Cantrips III, a Rite, free (`plugins/cantrips3/Fracture`, group `cantrips3`). Put it on a hit sound (a crate, a door, a statue, a pot). Engine `FractureDsp.h` (plain C++); the detune uses `aether::Engine` (Live quality). Tests `tests/t_frc.cpp`. Plan: `docs/PLAN_STATE_PLUGINS.md`.
- **The object:** a 5 x 5 grid of cells, 0 whole to 1 broken. A hit (found by a time-domain detector: a 4 ms peak follower against a slow average, Sensitivity, 70 ms dead time; strength is the follower's peak in the next 4 ms) is applied when the sound reaches the output (a frame later) to the cell at Strike X / Y plus Scatter, and to its neighbours with a falling weight (Radius 0.45 to 3.2 cells): each takes Wear x (0.25 + 0.75 x strength) x 0.38. The damage the sound shows is the struck cell plus half the mean of the others (as a share of what is left), plus Damage x what is left. Cracks and holes are seeded by cell, Seed and Material, so the same hit sounds the same.
- **The sound at damage d:** Holes (up to 8 notches, from the Material's range, deepening one after the other as d grows: Q and depth by Material, up to 26 dB), Detune (Aether's engine at up to the Material's cents, 90 for Metal, mixed in up to 55 %), Brittleness (low-pass from 16 kHz down to the Material's corner, and an expander against a 1.2 s peak holder: the ring dies sooner), Rattle (three feedback combs of 0.4 to 4 ms, fed from a band round the Material's rattle frequency, soft-clipped), Debris (up to 24 grains of the post-effects history, 6 to 60 ms by Material, pitched 0.6 to 2, high-passed, at a rate that follows d and dies in 0.4 s).
- **Collapse:** a hit that takes d to 0.999 with Collapse on: the body fades over 150 ms and fragments fall at up to 230 a second for 1.8 s; then Broken (it plays at full damage) until REPAIR. Repair On Play repairs at the start of the transport. REPAIR and STRIKE are buttons on the card (commands 2 and 1; 0 is ARM INPUT).
- **Export:** the sound you keep (ARM INPUT, a dropped file, or a session's) is rendered at Stages steps of Damage (Wear 0), from Whole to Shatter, as mono files for the chip.
- Latency: Aether's frame (1024 samples at 48 kHz) + the limiter (72), at any setting. Presets: Fracture, Wooden Crate, Clay Pot, Iron Door, Stone Statue, Ice Wall, Old Bone, Plastic Case, One Hit Smash, Slow Wear, Cracked Already, No Collapse.
- To do: a first build (send compile errors in one batch), then audition on real hits (does the ring shorten like a real crack or like a gate? is Detune sour or just chorus? does the collapse read as a smash? do the stages line up with how a game would use them?) and tune from notes.

## Tumbler - a mechanism that remembers how it was operated
Cantrips III, a Rite, free (`plugins/cantrips3/Tumbler`). An effect that listens to the track and has buttons to operate it; it never makes a sound of its own. Engine `TumblerDsp.h` (plain C++), tests `tests/t_tmb.cpp`, plan `docs/PLAN_STATE_PLUGINS.md` (the idea came from a note: "a mechanism that remembers how it was operated").
- **Recordings:** eight slots, drop files on the tiles or ARM INPUT into the selected tile (the capture of `SkCapture.h` aimed at one slot), right-click a tile to clear it. Sounds are normalised to their peak, so a quiet recording is not lost. A missing slot is borrowed from a table (Click from Pin, Catch, Spring; Jam from Catch pitched 0.7, Click 0.5; Release from Catch 0.85 ...); any loaded slot is the last resort.
- **State:** parts set, tension (set / parts), wear (0..1), jam, open, broken. An attempt succeeds with a chance of Skill x (1 - 0.55 wear) + 0.02 (0.03 to 0.98). It fails as a slip (55 %: the set parts may come undone with a chance of 0.5 + 0.4 wear; a Safe resets every wheel and its dial spins back), a wrong setting (30 %: a dull catch, a part undone) or a jam (15 %). Each failure adds Wear x 0.12 to the wear. The wear softens every sound (low-pass 16 kHz x 0.22^wear) and widens the variation (pitch +-1.5 to 6.5 %, level +-1 to 4 dB, timing +-3 ms, all x (1 + 1.5 wear)).
- **Templates:** Lock (a scrape, then a pin and a spring tick; any unset pin), Safe (4 to 8 dial ticks, then a catch; in order), Puzzle Box (a catch and a servo slide, then a click), Airlock (a servo whir, a click and a catch), Machine (a servo ramp, then a catch). Opening: Lock (spring, catch, release), Safe (servo, a heavy catch, release), Puzzle Box (servo, spring, release), Airlock and Machine (a long servo, release).
- **Operating it:** PICK (one action), WRONG (a forced failure), JIGGLE (a jam is worked free for sure), SOLVE (the automatic sequencer: an action each time the last has finished, until it opens or breaks, or runs out of Persistence attempts or struggles), RESET; Trigger Input Hits makes each loud sound on the track (a 4 ms follower against its own slow average, Sensitivity) one action; Solve On Play.
- **Export:** the chip renders SOLVE from a fresh mechanism to the end (up to 60 s) as stereo files, Variations of them (seed + k).
- To do: a first build (send compile errors in one batch), then audition with real recordings (is the Servo fitted to a length convincingly? do the slips read as the mechanism or as a sample player? should the wear detune the spring?) and tune from notes.

## Dwindling - a signal or a machine losing power
Cantrips III, a Rite, free (`plugins/cantrips3/Dwindling`). Signalworn and Malfunction of `docs/PLAN_STATE_PLUGINS.md`, merged. Engine `DwindlingDsp.h` (plain C++; the pitch uses `aether::Engine`, Live quality), tests `tests/t_bro.cpp`.
- **Severity:** the larger of (1 - Health) and the Course (u over Length: Steady Fade u; Slow Then Sudden 0.25 u + 0.75 u^6; Intermittent u^0.85 x (0.45 + 0.55 wobble of 4 cycles), 1 after 95 %; Sudden Death 0.06 u / 0.8 then 1 at 80 %), kept above Scar x the worst reached; smoothed over about 7 ms. A finished Course stays at 1 until REPAIR (which keeps `maxSev x Scar`).
- **Radio:** Device bands (Handheld 320 to 3400 Hz, Helmet 400 to 4200 with a 7 dB cavity at 900 Hz, Field Phone 450 to 2800, Ship Comms 150 to 6500), closing with severity x Dullness (high-pass x2.4, low-pass x0.38); a sample-rate hold up to 12 and 16 down to 4 bits (Grit); static from -66 dB up to -18 dB and crackle from 2 to 62 a second (Noise); dropouts from 0.2 to 7.2 a second of 20 to 120 ms (silence 40 %, a repeated scrap 30 %, a backwards scramble 30 %); Sag up to -3 st.
- **Machine:** a healthy machine is bypassed exactly; low-pass from 16 kHz to 2.2 kHz (Dullness); a tanh drive up to 7 x and three feedback combs (Grit); a 100 Hz flickering hum and crackle (Noise); misfires (a dip, or a scrap repeating) at 0.15 to 6 a second; random surges up to +90 %; Sag up to -7 st.
- **Flatline:** above severity 0.97 for 0.9 s the level falls to zero over 0.7 s, while the pitch falls 24 st in 1.2 s and the low-pass closes.
- **Exports:** the kept sound (ARM INPUT or a dropped file) at Stages steps of Health (Course Hold, Scar 0) and the whole Course (the sound looped to fill Length + 3 s).
- To do: a first build (send compile errors in one batch), then audition on real radio chatter and real machines (do the dropouts read as packet loss? is the Machine spin-down convincing? should the Radio keep its band when healthy?) and tune from notes.

## Shellshock - what the world sounds like when the listener is hurt
Cantrips III, wide Hand, free (`plugins/cantrips3/Shellshock`). Engine `ShellshockDsp.h` (plain C++), tests `tests/shellshock_test.cpp`. Everything it adds is made by the plugin (tones, noise, thumps); there are no samples.
- **State:** a severity from 0 to 1, the larger of the **Stun** dial (held; automate it or drive it from Puppeteer to follow a value in your game) and a **blow**. A blow starts from the TRIGGER button, from a loud hit on the track above **Threshold** (Trigger: Hit; it scales with how far above the threshold the hit was and waits 0.4 s) or when the song starts (Trigger: Play). It rises over **Onset** and wears off over **Recover** along **Recovery**: Even, Lingering (holds, then lifts) or Waves (comes back in pulses).
- **Effects:** Concussion (muffle to 500 Hz, duck, a high ring that outlasts the muffle, a thump at the blow, a heartbeat); Underwater (muffle to 450 Hz, a slow pitch sway, a sub rumble, bubbles); Drunk (a pitch sway and a smeared double, a dull top); Panic (thin and tunnelled, a heartbeat up to 170 bpm, fast breath); Dying (dark and quiet, a heartbeat slowing to 25 bpm and faltering, shallow breath, then a flatline tone at Ring Pitch).
- **The world** (Muffle, Duck, Sway, Pressure, Mix) is the input delayed by 10 ms and then changed; **the body** (Ring, Ring Pitch, Heartbeat, Breath, Bubbles) is added after, not muffled or ducked. At severity 0 with nothing sounding, the output is the input delayed, exactly. Latency 11.5 ms.
- Not done: no exports (the sounds could be dragged out as files like Dwindling's), no stereo width loss, no Doppler. The levels and the recipes are first guesses, tested on synthetic sound only: audition with real explosions, voices and ambience and tune from notes.

## Slumber - a sleeping beast that dreams your sound back (cantrips, 1.0.0, 2026-12-30)
Three bars (Mix, Restless, Key), Roll Over, Go Back and Keep; a click on the beast holds the sound. Sixteen presets set about 95 hidden controls, a dream number changes
them the same way every time, and accidents come at the same place in the song. Projects from before 1.0 keep their sound. Everything else is in `docs/SLUMBER.md`.

## Starchaser - an ambience bed from your own one-shots, scattered over a day
Cantrips III, a Rite, free (`plugins/cantrips3/Starchaser`). Engine `StarchaserDsp.h` (plain C++), tests `tests/t_stc.cpp` (288 checks). It never makes a sound of its own: eight slots hold your recordings (drop files on the rows, several at once fill the rows from the one you drop on; or LOAD; or ARM and play the sound on the track; CLEAR empties a row and BACK brings it back while the window is open).
- **A day in a bed:** the bed is **Day Length** seconds long (10 s to 10 min) and lays **Span** hours (1 to 24) from **Start Hour** over that time, so a whole day fits in two minutes or one dawn chorus in a few seconds. Each slot has a **Habit** (All Day, Dawn, Morning, Midday, Afternoon, Dusk, Night, Daylight, Twilight, Midnight: a curve over the 24 hours), a **Rate** (events a minute at its busiest hour, 0 mutes it) and a **Level**. The schedule is an inhomogeneous Poisson process (Habit x Rate x **Density**), one random stream per slot (changing one slot leaves the others where they were), with a shortest **Spacing** between single events of one sound.
- **Each play:** **Flurries** (a chance of a few more of the same, close together, drifting across the stereo field and in pitch), **Pitch Spread** (a triangular spread of semitones), **Level Variation**, **Width** (a random place), **Distance** (far ones are quieter, darker, and send more to the **Room**, a small room of the kit's FDN with no wobble, so a loop has no seam). The same **Seed** always makes the same sky; SCATTER rolls a new one.
- **The window (1.7.0, the wide Rite of `SkRiteWide.h`):** the sky across the top, the eight rows with name, waveform, Habit, Rate and Level under it, the bed on the right. File names live in the session properties `soundName1` to `soundName8`. Gear: Light mode, Play with song, Dry, Ceiling, Lock random.
- **The sky:** every event of the schedule is a star (its colour is the sound, its height the pitch, its size the level); a dashed arc is the sun. Click the empty sky to place a star of your own (the selected sound, at that time and pitch; up to 64, saved with the session), right-click one to remove it. The line that runs along while you audition lights the stars as it passes.
- **Loop:** on (the default), the bed has no seam: what rings past the end carries over to the start. In the file the editor renders it is exact (a silent pre-roll of the end of the bed; the first and second pass of a 20 s bed differ by 2e-9); AUDITION on the track carries over the recordings still sounding but starts the room empty (a difference of under 2 % of peak in the test). Off: it plays once and rings out (up to 8 s).
- **Use:** AUDITION plays the bed on the track (over the track's own sound: **Dry** is 100 %; **Play With Song** starts it with the transport). DRAG THE BED gives it as stereo files, one for each of **Variations** (each from the next seed), at most 10 minutes of audio in all. Latency is the output limiter's (1.5 ms). Summoner Link on.
- Tested offline on synthetic recordings (a chirp, a drip, a bell, noise): habits land at their hours, Start and Span, Spacing, Flurries, stars (including the saved text), finite output for every preset and every extreme, 47 x real time at 200 % Density. **Not heard; the habit curves, rates and levels are first guesses.** Not done: no sound of its own (a wind or room tone under the bed), no folder pick, no per-slot pitch centre, no weather.

## Horizon - a sound falls into a black hole
Cantrips III, a Rite, free (`plugins/cantrips3/Horizon`). Engine `HorizonDsp.h` (plain C++), tests `tests/t_hzn.cpp` (73 checks) and `tests/t_live.cpp`. Two tabs: LIVE (below) and SOUND, a render mode like Gallows: ARM INPUT and play your sound once (or drop a file), AUDITION plays it on the track, and the track passes straight through otherwise.
- **The fall:** over **Fall Time** the sound is read at a rate of (1 - u)^(**Pull** - 1) (u = how far along; it starts at normal speed and slows for ever without quite stopping, so the end is a few milliseconds stretched across seconds). **Redshift** blends two readers on that clock: a tape reader (the pitch follows the rate) and a grain stretcher (Hann grains, 90 ms growing to 250 ms, the pitch holds). Over the fall the highs close (a state-variable low-pass from 16 kHz to **Darkness**) and the dry sound is swallowed (1 - u^3). A short sound repeats while it falls (**Repeat While Falling**; off: it plays once).
- **What grows:** **Lensing** (a ping-pong echo whose delay times stretch from 70 ms and whose repeats darken, so the echoes bend; fed by the sound and the disc, it keeps ringing after the horizon as the last echo), the **Disc** (up to 12 grains of your sound orbiting the stereo field; **Orbit Speed** is how fast at the horizon; the pitch leans with the side), **Decay** (a held, lower sample rate, fewer bits and holes, growing with u^3 and staying), the **Tidal Sub** (a note that swells and sinks).
- **After the horizon:** nothing feeds the echo; it rings for **Last Echo** seconds (-60 dB at the end) at **Last Echo Level**.
- **The window:** the black hole in a plate of fine lines, its disc turning faster and the hole growing as the sound falls, and the word HORIZON eaten by the erosion, from the picture it came from. DRAG THE TAKES (SOUND): the full take, the fall only (ends at the horizon, a 30 ms fade) and the last echo only (starts at the horizon); the three line up sample for sample (the last echo is the whole run with the fall cut off, so its room is right). Summoner Link on.
- Tested offline on synthetic sounds: the rate never rises and ends below 0.01, Redshift 100 drops a 1 kHz tone to 237 Hz by the end and 0 holds it, the highs fall to under 0.1 % of their start, Decay 100 makes holes and cuts the distinct levels by 10 x, the stereo balance swings round with the disc, the last echo is silent by its end, every preset and extreme finite, 73 x real time. **Not heard; the levels (the last echo is quiet at its defaults) and every preset are first guesses.** Not done: no Climb Out (the same thing backwards); the kept sound is mono.
- **LIVE (1.7.0, `HorizonLive.h`):** the track itself falls. The clock only slows, so the reader is always behind the track: no look-ahead, no latency; `Memory` holds 24 s of every speaker (a 30 s fall at Pull 4 gets 22.5 s behind). A fall starts as the track and is handed over in 80 ms; the readers start as the tape alone and reach Redshift a quarter of the way in, because side by side at nearly one speed they cancel. Up to three falls sound at once; a new one sends the last to its echo.
- **Starting:** a click on the plate or LET IT FALL (again: back at once), the **Fall** setting (read at the start of a block), a MIDI note (exact to the sample; **MIDI Notes Start It**, off by default because an old session may already get notes). **Fall Length** is Fall Time or 4 to 32 beats: the landing is on a whole beat (half-way: the later one) and follows the host's position through tempo changes and loops; longer than 30 s takes the next shorter length.
- **Coming back (Track Returns):** at the horizon (the gate opens in the last 5 ms, so the beat's attack is whole, and the tidal note stops), when released (let go early: straight to the last echo; a click counts as at the horizon), on the next sound (60 ms of quiet, then something new, or when the last echo is over).
- **What falls:** the track, and with Repeat While Falling, once it has been quiet for longer than its own gaps (1.5 x the longest of the last 6 s), what fell comes round again. Fall Time, Pull and Fall Length are fixed at the start, the other knobs are followed.
- **Host:** Stop fades a fall in 0.3 s; Play starts clean (a bounce repeats); Fall turned on before Play falls at Play; a session saved with Fall on opens with it off; Lock Randomness restarts in place. The tail is the fall and its echo with the settings as they are.
- **Surround:** every speaker falls on one clock, the disc goes round all of them, the tidal note is in the LFE where there is one. Until 1.7.0 a surround track was folded into the front pair even at rest.
- **Verdict rules (`t_live.cpp`, generated sounds):** at rest bit-identical in every layout; a start is no sharper than the track; back within 2 samples of the horizon or the beat at any block size; hits of a loop never doubled from 90 to 174 BPM; three falls in 7.1 at 96 kHz under 45 % of a core. **Known:** a steady note dips 4 to 6 dB in the first second of an 8 s fall, 10 to 12 dB in a 2 s one (less with Redshift 100).

## Reach - a voice reaches for a machine
Cantrips III, a Rite, free (`plugins/cantrips3/Reach`). Engine `ReachDsp.h` (plain C++), tests `tests/t_rch.cpp` (420 checks). A free taste of Liturgy since 2.0.0. A live effect on the track, and it can render: drop a line of voice (or LOAD FILE) and it plays once through the machine in place of the track.
- **Machine** (2.0.0, two buttons under the picture; saved, not automatable, left alone by Puppeteer): **Pixel** is Reach's own robot and all there was before 2.0 (latency one frame, 512 samples, 10.7 ms). **The Core** is Liturgy's Ancient Core preset on `ltg::Dsp` itself (latency 33.5 ms, about 4 % of a core at 48 kHz): `coreSettings()` puts Reach on Awakening, Machine Pitch on the nearest Root and Octave, Grit on Crush, and **Intone**, **Depth**, **Chamber** on theirs; the rest of the preset is fixed. The Reach preset Ancient Core equals Liturgy's sample for sample with the same seed (`t_rch.cpp` holds it), so a change to Liturgy's sound bumps Reach. `rch::Machines` runs both and fades 10 ms out and in on a change; The Core starts from rest, so a change to it leaves a gap of about 33 ms. A third machine, The Choir (Liturgy's Choir of One), was tried and left out on request.
- **Reach** is the gap between the plain voice and the machine, an equal-power blend of the voice (delayed to line up; at 0 the output is the voice exactly) and the machine. Around 50 a **Spark** jumps (short noise-and-tone crackles in a random place, in proportion to 4 x Reach x (1 - Reach) and to how loud the voice is, so a quiet voice sparks quietly and silence not at all).
- **Pixel:** it hears the voice as a picture, a spectrogram in pixels (512-sample Hann frames, one every sample rate / **Machine Pitch**): the magnitudes are gathered into **Bands** (log-spaced from 80 Hz to 12 kHz, power mean), held for **Frame Hold** frames, and quantised to **Colours** levels over 70 dB. It speaks the picture with zero phase, one pulse at the centre of each frame, so the voice comes out on the buzz of Machine Pitch whatever pitch it had. **Grit** lowers its sample rate (up to 6 x) and its bits (to 6). **Machine Level** (Pixel level in the gear) balances it against the voice.
- **The window:** (the Core's hand is Liturgy's green, its dials replace Bands, Hold and Colours, and MORE IN LITURGY, to the website, shows only then) the machine's picture scrolls behind two pixel hands, a pink human one and a purple machine one; the gap between their fingertips is Reach, and the spark jumps in it. The headline follows the picture it came from. DRAG THE STEPS: your line as the plain voice, at Reach 25, 50 and 75, as the machine, and as a sweep that starts as the voice and becomes the machine by the end of the line (six stereo files at one level). Summoner Link on.
- Tested offline on a synthetic voice (a glottal saw through three formants): Reach 0 is the voice, bit for bit; the machine's pitch follows Machine Pitch (110, 130, 300 Hz measured; the autocorrelation may report a multiple); its level is within 0.1 dB of the voice's; it is uncorrelated with the voice (0.02); Colours 3 gives at most 3 levels; Frame Hold 4 gives a quarter of the picture changes; Grit 100 cuts the distinct values to 1 %; the spark is exactly absent at Reach 0 and 100 and with silence; the sweep starts at 1.00 correlation with the voice and ends at 0.09; every preset and extreme finite; about 70 x real time at 400 Hz and 64 bands. **Not heard on a real voice: whether the machine stays intelligible (Bands under 12 may not), how a breath, an s or a shout sound through it, and the levels are first guesses.** Not done: no pitch-follow (the machine is on one note), no formant shift, stereo channels are processed alone.

## Prism
Rebuilt as one network of eight echoes in 3.0.0: see `PRISM.md`.


## Vane (cantrips3, 2026-12-01)
A surround filter. Conflagration's Filter (`SkMeridian.h`: OTA, Ladder, Comb, Formant; LP, HP, BP, Notch; Reso, Drive, Phase) on every channel, with a cutoff for each speaker: Cutoff x 2^(own offset + Front/Back x -cos a / 2 + Left/Right x sin a / 2 + Orbit x cos (a - phase)), a the speaker's angle from the front. Orbit is a bright spot turning round the room (rpm, or one turn in 1 to 8 bars with the song). The window is a `SkConsole.h` console: a top-down room, drag a dot up or down. Engine `VaneDsp.h`, tests `tests/t_vne.cpp`.


## Chantry (cantrips3, 2026-12-01; retired 2026-12-28, replaced by Chantry 2, `CHANTRY2.md`)
Chorus, flanger, comb, choir and reverb in one bank of up to sixteen delay lines (`ChantryDsp.h`). Density morphs the count, the lengths (log interpolation between five keyframes: Flange, Chorus, Comb, Choir, Room), the feedback (each line on its own, signed, at the low end; a Householder matrix with the lengths' own decay gains, RT60 from Decay, at the top) and the mixing. Tune: a line's length becomes `period x round (length / period)` for the note its step of the scale gives (blended in log domain by Tune). Window: `SkConsole.h`; tests `tests/t_chn.cpp`.


## Chisel (was Reckoner until 2026-12-23; cantrips3, 2026-12-01)
A six-node EQ (each node has its own type (bell, shelves, notch, cuts), dynamic amount and threshold; Stereo, Mid or Side) and a compressor with a Character that blends a feed-forward detector with a feedback one (`ChiselDsp.h`; it was called Reckoner). Carve: eight bands ducked where another instance on the same channel is louder, through a shared memory block (`ReckonerLink.h`). Learn (`ReckonerLearn.h`): while it listens the window averages the live spectrum; APPLY finds the six biggest deviations from the sound's own smooth shape and places a bell on each (Fix: the opposite way, Copy: the same way), sets the high-pass and the compressor's threshold and ratio from the level and the crest, and keeps an undo. Window: `SkConsole.h`, 900 x 720. Tests `tests/t_rkn.cpp`, `tests/t_learn.cpp`. **1.8.0:** Learn is one panel (tabs Fix / Give to others / Match a ref, one key that follows the steps, Amount and Undo beside it); Carve takes up to 18 dB, in full once the other track is as loud as this one in a band, and shows the other track on the spectrum and its state in a status screen. **1.9.0:** an ALL key moves every node as one (Add or Absolute); Fix also places a hidden Fix layer (up to eight dynamic cuts for bands that stick out only some of the time, with a Fix dynamic dial, LIVE / TIMELINE and REC TIMELINE); the node panel explains what Dynamic is doing. **1.15.0:** the third page is COMP (was BANDS: the multiband compressor); each Bell or Notch node is Static (stays put) or Dynamic (follows the sound: it searches Range octaves round its place for the peak it cuts or the dip it fills, and its frequency, gain and Q glide there at Speed; `trackNodes` in `ReckonerDsp.h`, test `tests/t_trk.cpp`); LEARN's Amount scales the result live; the Fix layer's Timeline keys are gone from the window (the engine and saved state remain); EXTRAS is a big graph of the dynamic nodes (Detector and Carve's extra settings are off the window, their parameters stay); an EXPAND key makes the EQ fill the window.

**1.29.0, one window for all that acts on the sound** (Kristoff's review, 2026-12-28: "the flow is confusing and it's hard to know what is happening"). The graph draws the EQ as set (dashed) and the EQ right now (white: `Dsp::liveDb`, the nodes, the cuts, the auto cuts and Make room at the engine's rate; first pair, no compressor), and every part that makes the difference. Under it six tabs: Learn, EQ, Auto cuts, Loud EQ, Make room, Comp, each with a lamp (filled = it changes the sound now), a few words and a switch (`eqon` is new). The tabs are pages of the console that share the graph (`Console::tabPages`, `kTabs`); each has its own 3D plate, stored as a band over the EQ tab's (`bandPage`).
- **Names:** Reacts (was Loudness; shown in dB), Reacts above (Loud Above), Auto cuts (the Fix layer: `helpers` in the code), Make room (Carve), Low / High cut (High / Low Pass), Ring (their resonance). The parameter ids did not change.
- **Make room** (`ChiselRoom.h`): every Chisel writes its eight band levels under its Summoner Link id and its track's name into a shared block of 64 places (`audiosummoner-chisel-room-1.bus`); one that makes room picks up to three from that list. The picks are kept in the session (`roomWith`, "id|name;..."), a typed track name in `roomName`. While a track is picked the old letters are not read; without one, Send and Receive work as before (sessions and four presets use them; the two Send presets are marked "(old)"). A project opened twice finds its own copy first (`origin`).
- **Learn** keeps what it wrote in the session (`learned`: before, written, full strength for each parameter), so Undo and Learn strength work after the window was closed and leave alone what was moved by hand. A node and the auto cuts near it take at most 10 dB together (`capTogether`: the node gives way). `learnComp` false: the compressor is left alone.
- **1.31.0 (ease of use):** compressor off and limiter off (Ceiling 0) until asked; `pOn0..`, `pHear` (one node's band alone, cleared when the window closes), `pKey` (sidechain: 1-band compressor and dynamic nodes); `pHPSlope`, `pLPSlope` (Butterworth 12/24/48 dB); `pDAuto0..` (threshold = the band's own average over about 2 s, full move 9 dB above it), `pNAtk0..`, `pNRel0..` (0: the shared pair), `pCh0..` (node on Mid, Side, Stereo or As EQ). The window: pages in `ChiselEditor.h`, tabs Learn / EQ / Make Room / Comp, plates banded from y 330 (`bandPage` = the EQ page; page 8, the big graph, is a whole plate). UNDO/REDO is `Multi::History`. `tests/t_ease.cpp`, `tests/t_bands.cpp`.
- **Look-ahead (1.30.0):** `look`, 3 ms (`Dsp::lookSamples`). The sound waits in `la` in front of the compressor while the detector hears it at once; the multiband waits band by band (`MbComp::setDelay`). Every pair waits, also one that is Off (`laIn`) and with the compressor off, so the latency depends on the switch alone (`Dsp::latencyFor`, `kLatencyFromParams`). `maxLatencySamples()` must stay the most it can be: the kit cuts the reported latency to it. A linear-phase EQ was measured on 2026-12-30 and left out: 44 to 87 ms, sound before each hit at low cuts, and it only helped a low-cut copy blended with its original. `tests/t_look.cpp`.
- **Tests:** `tests/t_room.cpp` (28 checks: the shared list, copies, a track that goes, the 10 dB limit, the drawn curve against the measured one). All 59 presets were bit-identical to 1.28.0 in stereo and 7.1 at 44.1, 48 and 96 kHz.

## Nimbus (cantrips3, 2026-12-02)
A real-time granular processor with a built-in reverb, after Mutable Instruments' Clouds and Beads (paid, licence product 59). The last 1 to 8 seconds of sound are kept in a buffer (or frozen) and played back as a cloud.
- **Four modes.** Granular (grains from the buffer: Position is how far back, Size how long, Pitch, Density, Texture, Scatter, Pitch Jitter, Reverse, a pitch Quantize, Spread). Stretch (grains on an even beat with a read head that has its own speed: Density becomes the speed, so time and pitch stretch apart). Looping Delay (a delay of crossfading grains, Position is its time, so it can shift pitch and with Feedback it rises or falls; frozen, it loops). Spectral (a phase vocoder of 1024 points: Pitch moves the bins, Size smears, Density keeps only the strongest partials, Texture scrambles phases and then punches holes, Spread decorrelates left and right).
- **Texture** is the window of each grain (smooth, flat-topped, then a plucked decay) and, past about 60 %, a random filter on each grain. **Density** below the middle is random and sparse, above it an even beat with more overlap.
- **Buffer.** Quality: stereo 1 s, mono 2 s, lo-fi stereo 4 s, lo-fi mono 8 s (8-bit mu-law at half the rate). In Gain, Feedback (the cloud goes back into the buffer, high-passed and soft-clipped), Freeze (takes hold once half a second is recorded), a TRIGGER key that fires a grain at once.
- **Reverb** (after the cloud, before Blend): two eight-line FDNs, diffused and modulated, with Reverb, Time, Damping, Room Size, Pre-Delay and Shimmer (modulation). Blend is equal power. A look-ahead limiter (Ceiling).
- **Window** (Chantry's console, 900 x 720): the buffer as a picture with every grain drawn where it reads, the scan marker (drag across it: left and right is Position, up and down is Size), the status screen, the four mode keys, the cloud's dials, the buffer's dials and a picture of the reverb's decay. 26 presets.
- **Page 2 (EXTRAS key)**: the cloud in the room (Motion, Rate, Distance, Rear, Spread; grains placed round a 5.1 or 7.1 track), Modulation (two LFOs and a random walk to Position, Size, Pitch or Density), Rhythm (grains on a Euclidean pattern of the song's beats), Follow (the input level drives Density, Size or Position; a transient trigger and a gate), Pitch from a chord (seven chords, Follow pitch), the reverb in the room (placement, width, rear, duck). `tests/t_nmb2.cpp`.\n- Summoner Link on.
- Engine tested offline on synthetic sounds (`tests/t_nmb.cpp`, 36 checks, ASan clean; pitch of grains, Stretch, delay time, spectral shift and freeze, reverb time, lo-fi grit, CPU 2 to 5 % of a core). The window compiled with JUCE 8.0.6 and was drawn on Linux. Not heard; every level, curve and preset is a first guess. Not done: a tempo-synced Looping Delay, snapshots, a source file, export.
- **1.26.0:** Notes (`quant`, grown from 7 to 13 choices) is the scale and the chord in one; `chord` stays only for older sessions (`upgradeOld`). `note()` picks a grain's pitch, `pcBehind()` is the note that was heard when that piece of the buffer was recorded. Rhythm (`rhStep()`) is a gate after the feedback tap in every mode; Length 0 is the old single grain. Follow: `folauto`. `View::live` feeds the amber dots. `tests/t_notes.cpp`.
- **1.19.0 (after Clouds):** Clouds Texture key (filter and diffuser on Texture and Density, off by default), Delay Glide (page 2), Granular levelled by the grains sounding, a feedback high-pass of 20 to 120 Hz, and Feedback opening the reverb while frozen. `tests/t_nmb3.cpp`.
- **Chantry page 2 (1.7.0, EXTRAS key)**: your own scale (twelve ticked notes, Glide, Fine tune, Octave spread, Follow pitch), Journey (Density that moves by itself on play or on a note), where the lines sit (Spread, Pairs, Rear Odd, Rings; Rotate; Rear level), the room's tone (Decay lows / mids / highs, Early reflections, Diffusion), the loop (loop high-pass and low-pass, freeze fades, Hold or Slow Decay, Duck release). `tests/t_chn2.cpp`.
- **Vane page 2 (1.4.0, EXTRAS key)**: live cutoff bars for every speaker, Link Pairs, LFE Follows, Mute the LFE, Reso Front / Back, Smooth; the orbit's path (Circle, Figure 8, Ping-pong, Random) and Phase Spread; a Solo for each speaker; the input level moves the cutoffs (Amount, Attack, Release, all / rear / front). `tests/t_vne2.cpp`.
- **Prism page 2 (2.8.0, EXTRAS key)**: the echoes placed round a 5.1 or 7.1 room (a path, Step, Distance, Rear), a line matrix (angle, level and flip for each line), Swing, Humanize, TAP TEMPO, wobble shape and rate, Doppler glide, duck attack and release, Ring Out / Cut / Fade when the song stops, Freeze Length in bars. `tests/t_prm2.cpp`.
- **Reckoner page 2 (1.4.0, EXTRAS key)**: an EQ and compressor for each channel pair of a 5.1 or 7.1 track (On, Link, Trim, Mode), the detector (Peak / RMS, Tilt, Listen), Carve's attack, release, Q, Range and two more channels to make room for, the analyzer's speed, range and slope, the dynamic nodes' attack and release. `tests/t_rkn2.cpp`.
- **Temper page 2 (2.10.0, EXTRAS key)**: the streams placed in a 5.1 or 7.1 room (angle, Distance, Rear, Orbit) or sent to their own output pairs, Overlap, Share Smoothing, Frequency Smoothing, Mask Edge, Bleed, and a picture of what each stream takes. `tests/t_tpr2.cpp`.

## Anvil
A multiband transient shaper with a saturator in every band (paid, licence product 60). Four bands split by Linkwitz-Riley crossovers (Low / Low Mid / High Mid / High); each has Attack and Sustain (no threshold: the hit is the fast level running ahead of the slow one), Drive with nine saturators and a Level. Under the graph, one strip for all four bands: a saturator key and Drive All. Page 2: Range, Floor and the two followers; Hit Sat (drive on the hit or on the tail), saturator before or after the shaper, Sat Blend, 4x oversampling; Linked / Dual / Mid-Side; Centre and Rear amounts for 5.1 and 7.1, Shape the LFE and a before / after meter of every speaker, Delta Listen. Latency: 20 samples plus the limiter's 1.5 ms.

**1.21.0.** *Drive All* (`drvall`, 0 to 100, the last parameter) is added to every band's Drive (own + all + the Intensity map, held at 100), then goes through Depth, Centre / Rear and Hit Sat. What it adds is held to about the same level (`driveMatch`): the gain is worked out per band and speaker from the curve and the band's level now (0.3 ms up, 250 ms down, every eight samples; L and R together when Linked), so a band that is not saturated is not touched and a render repeats. The *colour types* (`colour()`) feed their curve a copy that follows the level and filter what they add: Iron (a soft lopsided curve on the band's low part), Velvet (the upper half eases down while loud), Halo (an even curve on the upper half, high-passed twice). They go at the end of `kTypeNames`; the type parameters are `sk::choiceGrown` (`SkParams.h`), which keeps the first six on their old places of a host's lane and gives each new one a window of 0.02 at 0.1, 0.3 and 0.5. The *speaker readings* (`Spk`) are taken before Output, the limiter and Distance; HIT and BODY are how far the level moved during hits and between them. Tests: `t_colour.cpp`. Fold is the least even under Drive All.

## Throng (cantrips3, 2026-12-08)
(RETIRED 2026-12-29: moved to `retired/Throng` (last 1.3.1), not built.)

Any voice, mostly speech, becomes a choir, a chant or a crowd (a Rite, free, adapted from Warband's group idea; `ThrongDsp.h`, `docs` in VERSIONS.md "Throng 1.0.0"). Chantry is a tuned delay bank; Throng is individual people. The voice is cleaned first (plosive softener, look-ahead de-esser, 60 Hz high-pass) and copied to up to sixteen people, each reading it through a grain pitch shifter with their own timing, drifting tuning, size of voice, tone, breath and place. Style (Choir, Chant, Crowd), Group, Variety, Harmony (Octaves, Fifths, Major, Minor on a share of the people, no pitch tracking), Spread (front of a stereo field, or round a 5.1 / 7.1 listener), Room (Hall, Chapel, Open Air), De-ess, Lead Voice, Crowd Seed. The group is levelled to the voice (power division plus a slow RMS follower), so it stays as loud as the voice at any size. Latency 64 ms. Engine tested offline on synthetic speech (`retired/Throng/tests/t_thr.cpp`, 17 checks); not heard: every timing, detune, size and level is a first guess; the Chant style is the least distinct (looser timing and no vibrato). Not done: tempo-synced chant, per-person pitch tracking, export of takes.

## Crema - three-band crema for anything (cantrips, 2026-12-15)
(2.3.0; free; 16 presets; group `cantrips`; engine tested offline with synthetic signals.) Upward and downward compression in three bands, the
loud-and-close OTT sound, with a Pull that brews it into your sound. Mono, stereo, 5.1 and 7.1; latency 1.5 ms (the Ceiling limiter).
- **On screen (2.0.0, a wide Rite: `SkRiteWide.h`, no longer a Cantrip window; the folder and group stay `cantrips`)**: across the top Low Split (40 to 400 Hz, 88) and
  High Split (1 to 8 kHz, 2.5 k), dragged on a 20 Hz to 20 kHz strip whose bands are tinted by what they do. Left, the pixel machine (`CremaScene`, 144 x 197, drawn at 2x; the
  old picture moved by `kOx`, `kOy`): the lever sits at Pull (up = your sound, down = all crema), dips when a shot is pulled, and can be dragged. The gauge reads how hard the
  bands work (the mean of the three band gains, 0 to 12 dB, scaled by Pull), the lamps are low, mid, high (amber lifting, red pressing, a white mark under a soloed band), the
  stream follows the output level and the cup fills (thicker crema at more Pull) and is swapped when full. Right, a plate per band: the meter (level, the Down line in red and the
  Up line in amber, both dragged, Floor dotted, the gain now as a thin bar), the band's Up share and Down share (0 to 200 %), Level (+-12 dB, on the squeezed part), SOLO.
  Under them **Pull** (default 40 %), **Up**, **Down**, **Time** (50 % each), **Roast** (light to dark; the coffee takes its colour), Input, Floor, Output; then **PULL A SHOT** (STOP THE SHOT while on), LEVEL MATCH, FOLLOW LEVEL, DELTA.
  Under the buttons a sentence says what the factory preset does (`kPresetLines`, in the presets' order) while it is untouched; the footer shows the level match and the peak level being followed. With FOLLOW LEVEL
  the meters draw the level against the lines, so the lines stand still.
  Gear: Light mode, Stereo Link (Linked / Dual), Ceiling. Undo and redo in the header.
- **Engine** (`CremaDsp.h`): Linkwitz-Riley crossovers (24 dB per octave) as in Reckoner's multiband, so the bands add back flat. Each band: a peak detector
  (13 ms hold, 5 ms fall) and one gain in dB = the lift below the band's Up line (-40 dBFS by default; it stops at the Down line; Up: up to 4:1, at most +24 dB, faded out over the 6 dB above Floor) minus the cut above
  its Down line (-24 dBFS by default; Down: up to 20:1), smoothed with the band's attack (gain falling) and release (gain rising). Time sets 0.5 to 50 ms attack and 20 to 800 ms release
  (the low band x1.5, the high band x0.6). Each band comes out as its clean self x (1 - Pull) + Pull x its squeezed self x Level match x its Level. Input drives only
  the squeezed part. Level match turns the squeezed part toward the clean bands over about 400 ms (at most +-12 dB, held through silence). PULL A SHOT takes Pull
  toward 100 % (about 150 ms) and back (about 400 ms). Delta plays output minus the clean bands. Surround: every pair (L R, C, Ls Rs, Lsr Rsr) has its own Crema,
  the LFE is only delayed by the limiter's look-ahead.
- **Follow Level** (2.3.0, `crm::Follow`; on in new instances, 0 in older sessions and user presets: `CremaTraits::upgradeState`, `upgradePreset`): a memory of the sound's peaks before Input (up in 2 ms, down 6 dB in 5 s,
  held 34 dB under it; a part 10 dB quieter that lasts 1.5 s, or 3 s when 34 dB quieter, is gone down to at 6 dB a second; nothing under -60 dBFS counts). The lines are written for a peak of -8 dBFS and move by the difference
  (-30 to +12 dB), Floor by half of it. 5.1 and 7.1 share one memory (`Multi::all`, without the LFE). With it Level match starts at `settledMatch()`, holds while the pair is 25 dB under its own peaks, and runs at 90 ms once a quieter part has lasted 0.3 s.
- **Roast** (2.3.0): on the squeezed part, before Level match. Dark: a lopsided tanh round each band's Down line on lows and mids, the high band down by up to 9 dB, the low band up by 2.5. Light: harmonics of the mids above 1.2 kHz, high-passed at 3 kHz,
  the high band up by up to 4 dB, the low band down by 5. The mids' curve runs at twice the rate with the curve averaged between samples: false tones below 19 kHz are at least 53 dB down. Glides over 20 ms, cleared at 0. CPU with dark Roast about 1.6 % stereo, 6 % in 7.1.
- **Offline test results** (synthetic sines and noise): Pull 0 with Input +12 returns 20 Hz to 18 kHz within 0.0002 dB; Down 100 gives -22.9 dBFS for a -6 dBFS tone
  (20:1 says -23.1); Up 100 lifts a -50 dBFS tone 7.54 dB (4:1 says 7.5) and a tone under Floor 0 dB; attack 4.9 ms and release 127 ms after the hold at Time 50
  (5 and 126.5 set); Level match within 0.06 dB on every preset; silence in = silence out at 44.1 to 192 kHz; block sizes 1 to 4096 identical; no denormals in a
  10 s tail; CPU about 0.8 % of one core in stereo, 3 % in 7.1.
- **Still missing**: a sidechain (the kit has no bus for it yet).
- Presets (2.3.0): House Blend, Loud and Close, Lift the Quiet Parts, Flatten the Hits, Hits Jump Out, Pump and Breathe, Voice Up Close, Room Behind the Drums, Footstep Detail, Tail Bloom, Hold the Boom, Tame the Harsh Top, Thick and Dark, Air on Top, Crushed to Grit, Trailer Slab. A new one needs its own job: with loudness evened out the closest two differ by 2.2 dB on average (the 19 before: 0.2).
- Test: `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/Crema/Source plugins/cantrips/Crema/tests/t_crema.cpp -o t_crema && ./t_crema`

## Blinkstep (cantrips3, redesigned in 0.7.0; full description in `docs/BLINKSTEP.md`)
A playback buffer that fails (a Rite 2.0, free): one Damage dial from a rare glitch to total collapse, over a disc of 16 sectors that turns in time with the song. Four failures
weighed against each other: Skip (stuck loops, ratchets, jumps back), Drag (tape stops, slews, intervals, reverse, scrubs), Drop (gaps, lost packets, hanging frames), Corrupt
(crush, scramble, the wrong decoder). Every jump can be thrown round the listener (stereo, 5.1, 7.1). NEW SEED, KEEP, FREEZE, GLITCH, MIDI notes, and game takes (seeds, a Damage ladder, loops).
Test: `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Blinkstep/Source plugins/cantrips3/Blinkstep/tests/t_blinkstep.cpp -o t_bks && ./t_bks`

## Trim - gain, polarity and mid/side, with no latency (cantrips3, 2026-12-21)
(0.6.0: Auto Balance locks; 0.4.0 (see VERSIONS.md: Auto Balance measures plain level, Hold, Limiter and Ceiling, a Level and a Delay per channel, M/S on surrounds, LUFS and true peak, a fixed-scale goniometer, a Light skin); free; 27 presets; group `cantrips3`; a Rite 2.0 window (`SkRite2.h`); engine tested offline with synthetic signals.) A small utility for the kit:
no STFT, no look-ahead, latency 0. Every layout the host offers (LFE only, mono, stereo, quad, 5.0, 5.1, 7.1; Traits `kAllLayouts`, channels placed by type).
- **Chain** (`TrimDsp.h`): Input Gain (silence to +24 dB; the bottom reads -INF) x Fine Trim (+-1 dB in hundredths) -> DC Remove (5 Hz) -> a polarity flip on every
  channel (a 3 ms glide through zero) -> Nudge (the right side later, or the left, up to 10 ms, Hermite fractional delay; never earlier) -> Swap L/R (every left and
  right pair) -> the mid/side stage on the front pair -> Auto Gain -> Fader (Fader Glide 0 to 500 ms) -> the meters -> Check.
- **Mid/side**: M = (L + R) / 2, S = (L - R) / 2. M/S Mode Stereo (the tools inside), Encode (M out left, S out right) or Decode (M in left, S in right; Encode then
  Decode gives the sound back exactly). Swap M/S, Mono Below (two Butterworth high-passes on S, 24 dB an octave; 0 = off), Mid Gain, Side Gain, Width (pan-free:
  only S is scaled, so the centre neither moves nor changes level), mute and solo for each (mute wins over solo).
- **Auto Gain**: Matterize's K-weighted 400 ms match (`sk::LoudMeter`, four BS.1770 pairs, the LFE left out): the loudness after the mid/side stage is held at the
  loudness before it (up or down, at most 24 dB, about half a second, holds on silence), so Width and the side tools change the image, not the level. Input Gain,
  Trim and the Fader still set the level.
- **Check** (monitoring only; presets leave it alone; an offline bounce leaves it out): Mono, Lt/Rt or Lo/Ro onto the front pair, the kit's `SkMonitor.h` folds (Downmix Check's coefficients:
  centre and surrounds -3 dB, the Lt/Rt surrounds shifted 90 degrees, out of phase between Lt and Rt). The CHECK cell's menu; the meters keep reading the real output.
- **Meters**: peak and RMS of every channel, in (thin bar) and out; a goniometer (Side across, Mid up); the phase correlation of the front pair; the Side/Mid
  balance; the safe-mono check (what a mono fold loses: SAFE above -3.5 dB, CHECK to -6 dB, LOSS below).
- **Offline test results** (`tests/t_trim.cpp`, 130 checks with Auto Balance): defaults pass bit for bit; Encode + Decode within 1e-9; Mono Below 120 Hz cuts a 50 Hz side tone by
  more than 25 dB and leaves the mid and a 2 kHz side tone within 0.1 dB; Nudge 1 ms = 48 samples at 48 kHz, a fractional nudge keeps a 1 kHz tone's level
  within 0.05 dB; Width 200 on wide noise is louder without Auto Gain and within 0.5 dB with it; Lt/Rt cancels a surround sum in Lt + Rt; every preset at 44.1, 48
  and 96 kHz finite; 7.1 at 96 kHz with everything on about 3 % of real time on this machine.
- **Auto Balance** (off by default; since 0.6.0 in `TrimBalance.h`): evens out a lopsided recording on the front pair, before the Nudge: the louder side goes down and the
  quieter up by half of the difference each (a 0.12 s glide), at most Balance Range apart (1 to 12 dB, default 12). Plain level after a 60 Hz high-pass, in 48 ms frames; a frame
  counts when both sides have sound, at most 24 dB apart, within 20 dB of the loudest. The estimate is the middle 40 % of the differences, used from 0.2 s on. **It locks** once
  0.8 s has counted, the estimate has kept still and its expected error is small (0.25 dB, rising to 0.8 dB on a wide piece); then it stays until Listen again (the Auto menu,
  `Dsp::cmdListenAgain`), or off and on. Sides that keep moving never lock; Hold Balance locks at once. The locked amount is engine extra state (`saveExtra`, "trimbal1 <milli-dB>"):
  saved with the session, not with a preset. The sign is `TrimStage::balance`. Not for a mix that is meant to lean to one side.
- **Window (0.3.0, Rite 2.0, `TrimEditor.cpp`)**: the screen holds the in and out meters of every channel, the goniometer, the correlation bar and the
  Side and mono readouts. Cells: Input Gain, Flip (Off, Left, Right, Both; "Every channel..." opens the gear's second page), Nudge | Mono Below, Check, Auto
  (a menu: Auto Gain and Auto Balance; the sub line shows what each is doing). The Rite's dials: Mid, Width (larger), Side. The switch: Stereo, Encode,
  Decode; pills Solo Mid and Solo Side. Foot rows: Fine Trim and the Fader. Gear: Balance Range, Fader Glide, Mute Mid, Mute Side, DC Remove, Swap L/R,
  Swap M/S; page 2: the eight flips.
- Test: `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Trim/Source plugins/cantrips3/Trim/tests/t_trim.cpp -o t_trim && ./t_trim`

## Scour - extreme restoration and removal (cantrips3, 2026-12-21)
(0.6.0 (see VERSIONS.md "Scour 0.6.0": De-bleed, Learn Hum, What Changed, A/B), 0.5.0 (see VERSIONS.md "Scour 0.5.0": De-clip, De-plosive and Wind, Bypass for each module, latency 67 ms), 0.4.0 (every channel pair is scoured, Ghost Out adds to the track instead of overwriting, a faster Denoise start, files decoded off the window thread, a Light skin); the lines below describe 0.3.0 where they say "the front pair is scoured"; free (no key yet: say if it should be paid); 33 presets; group `cantrips3`; a Rite 2.0 window (`SkRite2.h`); engine tested offline with synthetic
signals.) Five modules on one shared engine; every module has **Remove** (0 to 400 %: 100 % is the clean point, past it it keeps cutting), **Delta** (Keep before 0.8.0: hear only
what it removed; several Deltas add) and **Ghost** (what it removed, back in at -60 (off) to +12 dB, or out on its own pair). **Morph**: 0 the original, 50 the
scoured sound (the default), 100 only what was removed. **Order**: any (0.8.0, below). **Ghost Out**: Mix, or Channels 3-4 (the track's third and fourth channels in the
host's order: Ls Rs on a quad track, C and LFE on 5.1 and 7.1; the clean sound stays on 1 and 2; a mono or stereo track has none, so the Ghosts stay in the mix, 0.4.1). Latency LT + N = 3072 samples at 44.1 / 48 kHz (64 ms),
6144 at 96 kHz, in every order. Mono and stereo are scoured; on a surround track the front pair is scoured and the other channels pass, in line.
- **Any order (0.8.0)**: `ScourParams.h` `Chain`; `order` 0 to 7 are the ready-made ones, 8 (Your own) reads `chain`, the order's number among 362880. `ScourDsp.h` `Plan` turns
  a chain into units: neighbours share a stage (the pre-stage's four in the order Clip, Bleed, Pop, Wind; De-click and Hum either way; the spectral three in any order), the
  rest get a copy of their own. Latency is the sum: P (3 ms) a pre-stage, LT (21 ms) a time stage, N (43 ms) a spectral one: 67 ms usual, 184 ms at worst. Denoise's print,
  De-bleed's filter and De-reverb's measured room move with their module. CPU at worst about 1.3 to 1.4 times the usual order. De-clip after a module that changes the wave finds few flat tops: put it first.
  Test: `tests/t_order.cpp` (one engine in an order = two Scours in a row).
- **The spectral stage** (`ScourSpectral.h`): one STFT for both channels (N 2048 / 4096 / 8192 by sample rate, hop N / 4, square-root Hann in and out, the two
  channels packed in one complex FFT). Each module is a real gain per bin; what it removed is (1 - G) X. Three spectra are rebuilt each frame: the scoured sound,
  the removed parts weighted for the main output, and for the ghost pair, so every layer lines up exactly (Delta + scoured = the original within 1e-10).
  - **Denoise**: the print is Adaptive (minimum statistics on the smoothed power, six quarter seconds, x 2.5 for the bias; capped at twice the median of the
    bins around it, so a steady tone is not taken for noise), Learned (LEARN: the mean power while on; saved with the session) or Dropped (drop a sound on the
    window: its mean spectrum, sent to the engine in pieces). Print Level moves it. Gain sqrt (1 - a N / P), a = Remove x Berouti's over-subtraction (4 at 0 dB
    SNR, down to 1 at 20 dB), held above Floor at 100 % (Floor ^ Remove past it), smoothed over frames and neighbouring bins by Smooth (0 leaves the musical noise).
    Freeze Print stops Adaptive (0.4.1: after the tracker has run for about 1.5 s, so a freeze at the first sample still has a print to hold).
  - **De-reverb**: Lebart's late-reverb estimate: the smoothed power Tail Starts ago (20 to 300 ms) x 10 ^ (-6 Tail / RT60). RT60 per octave band from 125 Hz:
    Decay, or (Auto Decay) measured from free decays (150 ms of a steady fall of 6 dB or more, a fitted line, followed slowly). Floor and Smooth as Denoise.
  - **De-ess**: linked across the channels: the share of the power above Ess Band, a fast-attack 60 ms-release follower, turned down by up to Range x Remove dB
    when the share passes the threshold set by Sensitivity, faded in over the third of an octave below the band.
- **The time stage** (`ScourTime.h`): LT = N / 2 samples of look-ahead.
  - **De-click**: a 16th-order predictor (Levinson-Durbin on the last 21 ms, refitted every 256 samples) on a clean guess (suspect samples replaced by their
    prediction, so an impulse does not echo through the residual); a residual over 8 / Remove times its robust level opens a region, closed 8 samples after the
    last residual over half of it; the region is drawn again by the predictor run forwards and backwards, crossfaded. Longer than Click Width: left alone, or past
    200 % cut to Click Width (transients go).
  - **Crackle & Hum**: notches on the mains (Auto 50 / 60 from three harmonics of each, or set; Fine +-3 Hz) and up to 40 harmonics, in series (true nulls),
    Notch Width widening past 100 %; and the de-clicker hunting events under 0.3 ms at 6 / (Crackle x Remove). Its Delta and Ghost are the hum and the crackle.
- **Offline test results** (`tests/t_scour.cpp`, 161 checks, synthetic material built to show each module): all off passes exactly in every order; a 1 kHz tone
  in white noise: SNR up 15.6 dB (Adaptive), 16.3 (Learned), 16.5 (Dropped), the tone within 0.1 dB; steady noise -16.4 dB at 100 %, -40 dB at 400 %; a synthetic
  room (RT60 1.2 s): the tail -6.3 dB, the bursts -0.2 dB, RT measured 1.17 s at 1 kHz; spikes on a two-tone signal: error -44 dB (on white noise -9 dB: what is
  left is the noise under the spikes); a clean tone untouched by De-click; a 5 ms burst kept at 100 % and cut by 17 dB at 400 %; a hiss -9.9 dB with the vowel
  untouched (-25 dB at 400 %); 50 and 60 Hz hum (Auto) -30 dB with a 1 kHz tone within 0.002 dB; crackle -19.8 dB; the ghost pair on quad and 5.1; every preset at
  44.1 / 48 / 96 kHz finite; stereo with every module on about 3 % of real time at 48 kHz, 8 % at 96 kHz on this machine.
- **Not in 0.1.0**: surround channels other than the front pair are not scoured; the de-reverb and denoise numbers are from synthetic tests only (real rooms,
  real voices and real hiss are what tunes them); no spectral repair or paint.
- **Window (0.3.0, Rite 2.0, `ScourEditor.cpp`)**: the screen holds the chain (five nodes in the order they run, lit when on, DELTA under one that plays only what it removes; click
  one to pick it, drag it to move it) over the spectrum (in, out, what Denoise, De-reverb and De-ess take in their colours, the print dashed, the hum's harmonics). The switch picks
  a module (Noise, Room, Click, Ess, Hum) and the controls follow it: cells On, Delta and Bypass, two of its settings (Denoise: Noise Print, Freeze; De-reverb: Decay,
  Auto Decay; De-click: clicks found each second and the latency, both read-outs; De-ess: Band, Sensitivity; Crackle & Hum: Mains, Crackle) and the Rite's dials Ghost,
  Remove (larger) and one more (Floor, Tail Starts, Click Width, Range, Harmonics). Ghost Out is a cell, Learn is the pill (on Noise, and Learn Hum on Hum), Morph and Output are the rows at the foot.
  Gear: Denoise smooth and print level, De-reverb floor and smooth, Hum fine tune and notch width, Clear Prints. Drop a sound on the window for the print.
- Test: `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Scour/Source plugins/cantrips3/Scour/tests/t_scour.cpp -o t_scour && ./t_scour`

## Effigy - perform it with your mouth (cantrips3, 2026-12-21)
(RETIRED 2026-12-28: moved to `retired/Effigy` (last 0.4.0), not built.)

`plugins/cantrips3/Effigy`, a Rite 2.0 (`SkRite2.h`), free. Engine `EffigyDsp.h` (plain C++), tests `tests/t_eff.cpp`. Name "Effigy - Foley".

**Reading the mouth** (mono, causal, no latency). Hits: the fast envelope jumping over the slow one; 6 ms later the peak gives the strength and the zero crossings the colour (b low, t high). Air: loud and unpitched level, with its colour. Voice: loud and pitched level, with its pitch (`sk::Yin`, 40 to 650 Hz). Sense sets the threshold, -30 to -60 dB.

**Materials.** Steel, Stone, Flesh: 12 struck modes (detuned by the seed) plus their own sources (a whoosh edge; sand and grit; a two-formant throat and a falling wet band). Fire: an ignition burst, a fluttering roar, crackle. Size moves pitch and time together; Ring the decay; Weight adds a thump under every hit; Debris the loose bits.

**Your samples** (four sockets). Samples blends them in place of the material. A hit plays the sample nearest in colour (with Vary, sometimes the next); air and voice draw grains from the longest one, the voice's grains tuned by Follow Pitch.

**Window.** The screen: an animated corridor scene with the effigy made of particles and a live readout (pitch, hit or breath), and the four sockets. Cells: Size, Ring, Debris | Weight, Follow, Sense. Dials: Hits, Voice, Air. Switch: the material, with Arm and Play. Foot: Samples and DRAG THE TAKES. Gear: Vary, Mouth through, Width, Output, the take and sample buttons, Light mode. Drawn on Linux, never used with a mouse.

**Take and export.** Slot 0 is the mouth take (ARM INPUT, or drop a file on the figure), saved with the session with the samples; PLAY TAKE runs it through the current settings. DRAG THE TAKES: eight seeded variations in the current material and one in each of the others.

**Not done / weak.** One event at a time (a hum under a click reads as one of them); hits closer than 90 ms merge; room noise or speaker bleed can trigger it; no MIDI, no surround placement, no per-sample level or pitch.
