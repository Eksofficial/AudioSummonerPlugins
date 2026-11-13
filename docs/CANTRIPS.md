# Cantrips: the small Audio Summoner plugins

Cantrips are small, free or cheap VST3 effects: one screen, a pixel-art scene (the two Rites at the end have a vector ritual circle instead),
three controls and one big button. They run on the same Summoner Kit engine as
the big plugins (presets, user presets, Ceiling limiter, Lock Randomness,
stereo / binaural / 5.1 / 7.1), in their own compact frame.

- Window: 480 x 420, scaling in half steps (1x, 1.5x, 2x, 2.5x, 3x) so the
  pixels stay crisp. The scene is drawn at 224 x 126.
- Branding: the seal with the plugin's emblem, "AUDIO SUMMONER" above the
  Cinzel title, a gold CANTRIP ribbon, gilt corners and the diamond footer.
  Values and readouts use a 5 x 7 pixel font.
- `*` opens the settings drawer (levels, output, listening); `?` explains the
  cantrip. Everything that shapes the sound is a saved, automatable parameter,
  so renders and bounces always match what you heard.
- Code: `Common/Source/SummonerKit/SkCantrip.h` (frame, pixel font, sprites,
  scene, controls). Build them with the "Build Cantrips" workflow.

## Gnomicide - a horde of tiny gnomes made of your sound
**Horde** (1 to 200), **Mood** (Curious, Mischief, Panic, Fury, Joy) and
**Squeak** (how small they sound). Every gnome syllable is a grain of your track
played fast through a little vowel, or gnome babble that follows your track's
rhythm (**Babble**, in the drawer: babble is best for drums and music). With
**Mimic** they say what your track says: each gnome takes your last phrase and
plays it back in pieces, tiny and very high. Small hordes talk in phrases; big
ones become a crowd. Only peaks of your track scare them (**React** sets how
high, about -1 to -9 dB): a beat late they shriek, run, go silent... and
someone says "ow".

With **Moods Change** on (the drawer), their mood follows what happens: a peak
makes them panic, a smash makes a big mob furious (a small one panics), and
afterwards they wonder what happened; clicking a gnome makes them happy; a long
silence makes them curious. Then they settle back to their Mood. The footer
shows the mood they're in.

**Click a gnome** to make it happy: it hops with a little heart, giggles, and
the ones nearby cheer. **SMASH** (or right-click a gnome) drops a **Hit** on
one: hammer, boot, cart, anvil or catapult. A squeak, the hit, the shards, the
gasps (a furious mob cheers), and last of all the hat lands with its little
bell. Sometimes the gnome survives and limps off. Automate the **Smash** switch
to smash at the same spot every time.

## Mimic - open chests; every item is an effect on your track
Pick a **Chest** and press **OPEN**. It trembles (longer for rarer items, and
the light leaking out flickers through the rarities before it settles), then
bursts open: beams in the item's colour, the item rising, a fanfare of bells
(more notes, a closing chord, a thump, a shine of your own track and a rain of
coins the rarer it is). The item is worn at once: its affixes become the
effect on your track. **Effect** sets how much you hear.

- Rarity: Common, Uncommon, Rare, Epic, Legendary, Mythic - more affixes and
  stronger amounts the rarer it is, but every roll is kept mixable.
- Chests: Wooden (warm echoes, filters, tremolo), Iron (crushed, metallic,
  stuttering), Gilded (shimmer, space, chorus; better odds), Cursed (reversed,
  drowned, pitched down; big rewards, more mimics).
- Mimics: sometimes the chest bites, and your track gets chewed. Click it until
  it gives up - it drops a Rare or better.
- Stash: + keeps what you're wearing. Click a stash item to **stack** it: its
  affixes add to what you wear, so effects pile up (two of the same add up,
  never past full strength). Right-click it to wear it, **solo** it (hear only
  that item) or throw it away; click STASH to solo what you're wearing. The pity
  meter guarantees an Epic within 20 chests, and the footer counts the affix /
  rarity combinations you've found.
- The item is stored as parameters (rarity, its affixes and amounts), and the
  stack as one amount per affix (Stack: Echo ... Stack: Ring), so a project
  always sounds the same, and both can be automated.
- Affixes (shared with Bonecrawl, `SkAffix.h`): Echo, Reverb, Pitch Up, Pitch
  Down, Crush, Drive, Muffle, Shimmer, Chorus, Tremolo, Stutter, Reverse,
  Drown, Wide, Ring.

## Bonecrawl - a little dungeon crawl where your gear is the effect
A hooded cultist fights on their own in a torch-lit crypt seen at an angle:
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
chorus; amulets reverberate, shimmer or drown; boots widen, pitch up or
chorus; helms muffle, pitch down or crush. Rarer gear sounds stronger and
makes you stronger (damage, armour, speed). Loot goes in your bag: click it to
equip (the old piece is sold), right-click to sell. Right-click a piece of gear
to reroll it for gold. Potions drop from monsters; the POTION button heals half.

Your sound only changes when you equip something, and the gear is stored as
parameters. **Rest at camp** is only possible when no monster is in the room.
At camp the fire heals you quickly, the merchant sells potions, the chest
gambles for a piece of gear (Uncommon or better) and the anvil upgrades one of
your pieces a rarity (stronger sound, stronger you). **Battle Sounds** (in the
drawer) sets the level of the fight. The run (level, gold, depth, bag) is
saved with the project; NEW RUN in the drawer starts over.

## Bramble - bush foley made of thousands of tiny leaf contacts
A sound generator for games and film: the bush makes the sound, your track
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
- **Your leaves**: drop a short leaf recording on the window (or LOAD LEAVES in
  the drawer). Its grains replace the synthesised contacts (**Recording** sets
  how many), for the most realistic result. It is saved with the session.
- **Export** (under the button): every variation renders by itself in the
  background a moment after you change anything. Drag them all into your DAW
  at once; right-click to save them into a folder. Sway gives seamless loops of
  **Loop Length** seconds; the other modes give one-shots. **Variations** (1
  to 10) renders that many, variation N with seed + N - 1, and each file is
  named with its seed. The same **Seed** and settings always give the same
  sound, so any variation can be made again.
- Screen: a pixel bush swaying, leaves fluttering off on gusts, a little
  character pushing through, things landing in it (legs up after a body fall).
  Click the bush to rustle it. Automate the **Rustle** switch to set it off at
  the same spot every time.
- Drawer pages: BUSH, MOTION, EXPORT, OUTPUT.
- Can't be auditioned by me: tell me what's off ("too clicky", "too wet") and I
  tune from your notes.

## It's Coming - a crawl through the labyrinth, with something hunting you
(Shown as IT'S COMING; the plugin and its files are named ItsComing.)

Your track plays as if far away in stone halls (**Dark**, and the **Maze**:
Cellar, Catacomb or Abyss). Something hunts you, made of your own sound: its
breath (your track pitched far down, breathing), its footsteps (thuds cut from
your track, almost in time with your song) and, when it's close, whispers at
your ear (your track backwards). Your heartbeat leads; as it closes in your
track hollows out (tunnel vision), sags in pitch, ducks, and your ears ring.

**The Crawl** (Hunt, the default): first person, with a sword. Skeletons come
out of the dark ahead of you; click to swing (click one, or the nearest in
reach takes it; crits happen). Every kill pushes it back (the IT bar at the
top). But each wave is tougher - more health, faster, more at once, armoured
bone knights from depth 4 - and while you're slow, or when they strike you
(you stumble), it gains. If it reaches you: your track is sucked backwards into
a slam made of your own sound, then silence, and you wake at depth 1. The
sword, the hits, the clatter of bones and their rattling approach are all cut
from your track (**Fight** sets their level). The footer keeps your best depth.

**HIDE** holds your breath: everything goes quiet, the skeletons lose you and
drift back, it stops gaining, and if it's close it may pass you by. Your breath
runs out (the blue bar): then you gasp, and it gains.

**Dread** sets how fast it gains. **Scare** sets how loud the catch is; at 0 you
keep the dread and it never catches you. For renders that always do the same
thing, set **Hunt** to Free or one hunt every 4 / 8 / 16 / 32 bars: then it
hunts by itself in waves as before, and **Scare Now** can be automated.

## Goblin Gate - tape-pitch any sound, then drag it back out
(Shown as GOBLIN GATE; the plugin and its files are named GoblinGate.)

A quick way to pitch things down (or up) like tape: speed and pitch move
together, with no pitch-shifter artifacts. **ARM INPUT** and play your track:
the next sound is recorded in stereo (up to 30 s; it stops after **Stop After
Silence**, at 30 s, or when you press it again). Or drop a file on the gate
(kept exactly as it is, so it lines up again in your DAW), or LOAD FILE in
the drawer.

The **wheel** is the speed, -36 to +36 st (three octaves either way; -12 =
half speed). Drag it (whole semitones; Shift for fine), scroll over the
scene, or use the **Speed** bar. As you crank it the portcullis rises, more
goblins pour out and run faster; nearly shut, they crawl under one at a
time. **Click the gate** to listen. The scroll under the button is always the
current version: **drag it into your DAW** (right-click to save a copy).

- **Wow** (Wow & Flutter): a worn tape's wobble. 0 = perfectly clean.
- **Ramp**: Tape Start (spins up), Tape Stop (slows to a halt exactly at the
  end), or both; **Ramp Time** in the drawer.
- **Stumbles**: the tape catches (short drags, and dropouts higher up).
  **Click a goblin** to trip it (+8%), **right-click** one to steady it (-8%).
- Drawer: Ramp Time, Stumbles, Stop After Silence, Level, Track (your track
  passing through), Ceiling, listening settings, LOAD FILE and FORGET.

The playback reads the tape through a band-limited windowed-sinc
interpolator (widened when it plays faster, so nothing aliases); offline
tests put its error below -114 dB at every speed. The audition and the
dragged file run the same code with the same seed, so they match sample for
sample. Free (no licence).

## Polymorph - a magical zoo where your track gets turned into animals
(Shown as POLYMORPH; the plugin and its files are named Polymorph.)

A flock of sounds in the apprentice's glade. One flick of the wand, and your
track gets shaped by the vocal formants, bleats, squawks, and tape-sludges of
the creatures currently grazing in the paddock.

- **Menagerie** (2 to 30 creatures), **Vocalize** (how intensely the animal
  vocal formants sculpt your sound, 0 to 100%), and **Mutate** (wildness and
  detune spread of the morphs).
- **The Animals**:
  - **Sheep**: Jittery 6 Hz bleating tremolo and throat vowel.
  - **Frog**: Deep bubbling resonant 24 dB lowpass squelch and sub-thump.
  - **Chicken**: Frantic rhythmic micro-stutter grain chop and squawk pitch.
  - **Snail**: Sludge varispeed tape drag (-18 st) with viscous damping.
  - **Pig**: Guttural tube saturation with snorting envelope filter dips.
  - **Baby Drake**: Crystalline shimmer octave (+12 st) and flame overtones.
- **Click an animal** to aim your wand and **ZAP** it! *POOF!* A cloud of purple
  smoke and feathers erupts as it polymorphs into a random new species, updating
  your track's acoustic profile.
- **WAND BACKFIRE**: the wand misfires: tape stop, a scramble of chunks and a squawk,
  then a brand new flock (most of it one species).
- **Flock** (drawer, and every preset): which creatures live in the paddock. Pasture is a balanced mix; Bullfrogs, Henhouse, Woolly, Snail Trail, Pigsty and Dragons are mostly one species; Random rolls a new one. Fixed flocks repeat exactly.
- A legend strip along the top names each species and what it does; every creature has a coloured aura.
- Drawer: Dry mix, Rubber Squeak Mode, Output, Ceiling, listening settings. Free (no licence).
- A slow level guard keeps the animals to about 3 dB over your track.

## Sir Longbody - stretch any sound without changing its pitch
(Shown as SIR LONGBODY; the plugin and its files are named SirLongbody.)

The mirror image of Goblin Gate: Goblin Gate moves pitch and speed together,
Sir Longbody changes the length and keeps the pitch. **ARM INPUT** and play
your track: the next sound is recorded in stereo (up to 30 s; it stops after
**Stop After Silence**, at 30 s, or when you press it again). Or drop a file on
the bakery (kept exactly as it is), or LOAD FILE in the drawer.

**Drag the rolling pin** to roll the dough out or squeeze it, 0.25x to 8x
(it clicks onto 0.25x, 0.5x, 1x, 2x, 4x, 8x when close; Shift for fine; scroll
over the scene works too, or use the **Stretch** bar). The dough is your sound:
it grows from a bun to a long baguette. **Click the oven** to listen (the first
time at a new setting the dough needs a moment to rise); it bakes golden as it
plays. The scroll under the button is always the current version: **drag it
into your DAW** (right-click to save a copy).

- **Smear** (flour): clean to ghostly. It scatters the phases (and the grain
  positions) toward random, which at 4-8x gives a washed-out, floating sound.
- **Wag**: a little speed wobble (the dough wobbles with it). The pitch never moves.
- Drawer: **Keep Attacks** (sesame seeds on the dough; drum hits, plucks and consonants play at their own
  speed and only what is held between them is stretched; 0 stretches
  everything), **Single Voice** (Auto / Off / Always), Stop After Silence,
  Level, Track, Ceiling, listening settings, LOAD FILE and FORGET.

Inside: a phase-locked phase vocoder in two window sizes (a long one for the
lows, a short one for the highs); attacks kept at 1x with the phase reset, the
stretch between them adjusted so the whole still comes out exactly Stretch x as
long; a tonal / percussive split, with the percussive part re-placed as grains;
for a single clear voice, pitch-synchronous grains (Lich's pitch tracker decides,
automatically); both channels share one phase advance so the stereo image holds.
The audition and the dragged file are the same render. Free (no licence).

## Behemoth - weight for any sound, made from its own pitch
(1.9: a Matterize-style stage after the weight: **Slam** (one-knob intensity), **Squash** (three-band compressor), **Punch** and **Crunch**; all 0 is the old Behemoth.)
A live effect (no capture): put it on a boom, a voice, a bass or a hit and it adds notes an octave and two
octaves below, and one above, locked to the sound's pitch, level and shape. Nothing is synthesized and nothing
is sampled: the low band is turned into an analytic signal (amplitude and phase at every sample) and the new
notes are that phase divided (-1, -2 octaves) or multiplied (+1 octave, 3rd harmonic). A boom that falls in
pitch drags its sub down with it; vibrato stays vibrato; a decaying kick has a decaying sub. There is no
pitch detector to lose its lock and no divider to click. The pitch estimate only tunes the low-pass that
isolates the fundamental. About 1% of a core.

- **Weight** (master), **Sub** (-1 octave), **Deep** (-2 octaves). Under the big button: **Range**, the
  highest pitch it follows (booms 100, bass 150, male voice 250-300, female voice 400+). Too high and it can
  lock onto an overtone (the sub is then an octave too high, still in tune). A voice whose fundamental is weaker
  than its 2nd harmonic needs Range under about 1.5x its pitch; 10 dB weaker and the sub lands on the pitch itself.
- **HEAR THE WEIGHT** plays only what is added, to tune Range and Phase.
- Drawer, Notes: **Octave Up** (so small speakers hear it), **Bite** (an octave and a fifth up), **Grit**
  (saturation scaled to the signal's own level: changes shape, not loudness), **Floor** (nothing below it),
  **Gate** (no rumble from hiss), **Phase** (a time shift of the added notes inside one cycle; repeats at
  180, changes the peak level a little). Output: **Level Lock**, Weight Only, **Delta Solo** (only what Behemoth changes: output minus your original, lined up in time), Output, Ceiling.
- **Pedal character** (Notes page, all 0% = off): **Shape** (sub toward a square wave: audible on small speakers), **Sustain** (sub holds the note's peak), **Wobble** (analog-style flutter and note-start stumbles, seeded), **Drive** (dry + added saturated together, level-matched). Added in 1.3.0 after comparing with the KMA Queequeg 2.
- **Low Fold** moves a sub that would land under the Floor (a 48 Hz kick) up to the octave and the fifth, where it can be heard.
- **Level Lock** is the "heavier, not louder" part. The added notes are held back (by a smooth gain that follows ~30 ms envelopes, so it adds no distortion) whenever dry + added would
  pass the dry sound's own recent peak (100% = no higher, 1% = up to 6 dB higher, 0 = off; the reference peak is
  remembered for about 0.6 s so a boom's tail keeps its sub). Only the added notes are turned down, never your sound.
- Best on one note at a time. Chords and full mixes give a rumble, not a sub. Latency: 4 ms look-ahead + the limiter.
- Presets: Behemoth, Subtle Weight, Boom Maker, Monster Voice, Thick Bass, 808 Hammer, Earthquake,
  Cinematic Hit, Dragon Growl, Small Speaker Fix, Only The Floor.
- Test: `plugins/cantrips/Behemoth/tests/` (`behemoth_test.cpp` renders every signal, preset and rate;
  `analyse.py` reports pitch tracking and purity).

## Sieve - an automatic cleaner that only moves what stands out
A live effect for a single source or a small group (vocal, bass, drums, a bus). It splits the sound into 24 bands and
thousands of narrow spots (an STFT with real gains per bin, so it cannot phase or comb) and moves only what sticks
out of its surroundings. Delay 43 ms (reported to the host). With every control at zero it is the input, delayed.

- **Clean**: muddy humps in the low-mids (the spectral envelope of a band, at least 200 Hz wide so it runs through a voice's
  harmonics rather than between them, against the floor of the bands 4-8 away, after taking out the overall tilt; empty
  bands above a low-passed source are left out) and ringing resonances or spikes above 200 Hz (each bin against the local
  average power). It reacts at the speed
  of the hump: 40 ms to cut, 0.25 s to let go. **Punch** lifts a band when it suddenly gets louder and eases it as it dies away.
  **Presence** lifts 1-4 kHz in proportion to how much was cleaned. **Match Loudness** keeps the A-weighted level of the input.
- **Mono Below** folds the side signal under a corner (tightens the low end); **Narrow** takes the side out of the muddy low-mids.
- **Heat** is why pushing it hard sounds good: what was cut is band-limited (150 Hz-7 kHz), saturated to its own level
  and added back, so past the point where cutting would turn dull it gets thicker. **Max Cut** (3-18 dB) caps each move.
- **HEAR REMOVED** plays only what is taken out. Use it to set Clean and Sensitivity.
- **Delta Solo** (settings, Output page) plays only what Sieve changes: its output minus your original, lined up in time. Unlike Hear Removed it includes Punch, Presence and Heat, not just the cuts.
- Limits: a clean harmonic series loses at most about 0.2-1.3 dB on a few harmonics at the default settings (the most on
  sparse, high voices, from the resonance part); a lone sustained tone above 200 Hz reads as a ringing spike (about 3 dB
  down); a source with a steep low-pass (24 dB/oct at 4 kHz) loses about 1.5 dB just under the corner; the punch is read
  at 10 ms hops. Not heard yet: tune from listening notes.
- Presets: Sieve, Light Polish, Unmuddy Bass, Tame Harshness, Vocal Forward, Drum Punch, Smaller Closer,
  Tight Mix Bus, Heat Wave, Extreme Debris, Show Me The Mud.

## Sporedom - a mushroom village that grows while your audio plays
(RETIRED 2026-11-13: moved to `retired/Sporedom`, not built. Kept for reference.)
A live effect where the village is the effect chain. Mushroom folk build a village (35 buildings in three depth
layers: far hills, a mid terrace with the farms, the front street with the market), farm eight crops, argue, make
friends, and go through the seasons. **It only moves while audio plays** (louder than about -58 dB) and the full village
takes about an hour of audio at Growth 100%; silence never moves it. **PAUSE VILLAGE** freezes everything that changes the
sound (the folk still stroll about on screen, which is only drawing). The village is saved with the project.

- **Mix**, **Growth** (25-400%), **Season Length** (1-30 min of audio per season, a year is four). Under the big button:
  **Mood Lean** (cosy: wide and bright, gloomy: narrow, dark and gritty). Drawer: **Folk**, **Level Guard**, **CALM** (soothes
  everyone), **NEW VILLAGE** (press twice), Output, Ceiling.
- **The buildings are the effects**: well = echo, bakery = warmth, forge = crunch on attacks, market (stalls and store) = width and
  chatter, tavern = a small room, chapel = a long reverb, mill = tape wobble, farms = a slow filter swell and tremolo. A building
  works only while somebody works it, and the worker's mood scales it, so a busy happy village sounds fuller than a sulking one.
  A new village leaves your sound alone.
- **Seasons** change the tone: spring bright, summer dry, autumn warm with longer tails, winter dark with the longest, blended in
  over the last quarter of each season. Loud peaks bring a **storm** (a building is damaged and repaired; nothing is lost);
  in autumn a **festival** when the market runs.
- **Folk** are the villagers' own sounds: farmers play slow grains of your sound, builders tap away.
- **Level Guard** keeps the serial part within about 3 dB of your loudness.
- Presets: Sporedom, Cosy Hollow, Gloomy Marsh, Quick Village, Slow Burn, Busy Market, Folk Choir, Just A Hint, Long Winters
  (a preset never pauses or resumes the village).
- Code: `SporedomSim.h` (the village), `SporedomDsp.h` (the chain and engine), `SporedomArt.h` (the picture, plain C++), tests in
  `retired/Sporedom/tests/`. The scene uses the kit's opt-in custom scene size (448 x 252).
- Not heard yet: how much each building colours the sound, how often storms and quarrels happen, and the pace of growth all
  need tuning from listening notes.

# Cantrips II: Rites

Seven cantrips in a new frame, `SkRite.h`: a dark window with a ritual circle for a face (vector, no pixels, scales
smoothly from 0.7x to 2.5x). The scene lives in the circle; the controls are **sigil dials** standing on its ring (drag up
and down, double-click for the default, choices step); one row of big buttons and a drag-out chip sit under it. `?`
explains the rite, the gear opens the settings (output, ceiling, listening). They are free, and made for games or sound design:
most render files you take into your engine's project.

## Corruption - take any sound from clean to cursed, in five stages
(Shown as CORRUPTION; 1.1.1.) A bone-white sun at the middle is eaten by a dark disc as the dial turns: drag up and down
on the eclipse (or use the wheel). The sound passes five stages in order, each at its fullest at 20% steps and fading in and
out around it, and staying a little once passed:
- **Wither** (20%): tape wow, a sagging pitch, the highs dying.
- **Whisper** (40%): a ghost voice made of the sound's own spectrum (a noise vocoder), wide around you.
- **Rot** (60%): bit and sample decay, dropouts, a crackle that only comes with sound.
- **Hunger** (80%): something vast answers from below: the sound dragged two octaves down into a many-throated growl that breathes, speaks through a slow throat and sits in a black room, while the clean sound goes dull and far.
- **Void** (100%): the eclipse gates the sound, it swells backwards, a vast cavern swallows the rest.
The five dials on the ring set how hard each stage hits; **Clean Bleed** (the dial at the bottom) keeps some of the clean
sound at the end (the sound is never just gone).
It works live on the track, and you can drop a file on the eclipse to hear it through the corruption (**PLAY SOUND** in the settings plays it again). In the background it renders that sound at every stage (Clean, I to V), level-matched to the
clean one, and as the dial is now: **drag the stages** out of the chip into your DAW or your game project and crossfade
them with a game variable (Wwise RTPC, FMOD parameter). Right-click the chip to save copies to a folder.

## Congregation - a cult in your score's key, as seamless loops
(1.3.0: **Your Voice**, see the end of this section.)
(Shown as CONGREGATION; 1.1.1.) You stand in the middle; up to 32 of the faithful stand around you, where the engine really
puts them (near in a tight ring, far out in the dark), each with a candle that flares when they sing. Each has a voice
(a sawtooth and breath through three formant filters), a pitch, a rhythm, a place and a distance.
- **Faithful** (1 to 32), **Fervour**: moves everyone, one at a time, from a **whisper** (breath), through a **murmur**
  (unintelligible syllables), to a **chant** (held notes with vibrato), so it never snaps. Drag up and down on the circle for Fervour.
- **Key** and **Scale** (Open Fifths, Minor, Phrygian, Dirge, Cluster): what they chant, and wander between. **Discord**:
  how out of tune they are and how far they stray from the scale. **Vowel**: A, O, U, E, I.
- **Distance**: near is bright, dry and all around you; far is dull, quiet, in front and drowned in a bigger room.
- **Cadence** (4 to 40 s) and **Swell**: the whole crowd breathes in and out together, a little out of step; a hand sweeps the
  outer ring once per swell. **Hush**: they fall quiet when your track is loud. **Follow** (settings): the opposite, they sound only when your track does, and swell and fall with it.
- It plays live on the track (your sound passes through; Dry in the settings), in stereo, binaural, 5.1 and 7.1.
  **BIND LOOP** renders a **seamless loop** (8, 16, 32 or 64 s: the **Loop** button in the settings cycles it; the end is faded into the start) to
  drag out. **REROLL** gives a different congregation; Lock Randomness keeps one.

**Your Voice (1.3.0)**: drop a recording of a voice on the circle (or LOAD VOICE in the settings) and the congregation sings it. The recording is read in 20 ms hops (level and pitch), the steadiest voiced stretch (about 0.8 s) becomes a seamless loop (a phase-matched crossfade), and every person reads that loop through their own pitch shifter at the ratio of their note to the voice's pitch (folded to within about a fifth, then their own octave), with a slow chorus drift. Whisper stays breath, murmur is the voice in syllables, chant is it held; Fervour, Swell, Cadence, Distance, Discord, Key and Scale work as before. **Your Voice** is how much of the chant is yours (0 = the invented voices); Vowel does not apply to it. A held vowel or hum works best. The recording is saved with the session (up to 20 s) and BIND LOOP renders with it.

## ONO - creature voices for games: pick who and what, get the takes
(Shown as ONO; 1.1.2; free.) Ten **creatures** stand on the ring (Undead, Troll, Goblin, Orc, Ogre, Demon, Wraith, Beast,
Dragon, Gargoyle); under the circle are six **sounds**: Spawn, Hit, Death, Attack Light, Attack Strong, Idle. Choose both
and a moment later there are up to eight **takes** (cards inside the circle), each a different length and pitch. Click one to
hear it; drag them all out of the chip as mono 24-bit WAVs. **SUMMON** renders a fresh batch.
- **Source** (top left of the circle): **Auto Voice** writes the performance itself (a drawn gesture per sound: pitch, effort,
  loudness, vowel, with natural wander). **Your Voice**: ARM INPUT and grunt (or drop a file on the circle) and the creature
  re-speaks your performance keeping a little of your intonation; the **sound type** draws the loudness (attack, sustain, release; a Hit gets a punch and a burst of noise), the pitch gesture, the voicing and the vowel, and sets the length. Pitch also moves the throat size, and Body is stronger.
- **Dials**: **Size** (a longer throat and a lower voice), **Pitch**, **Pitch Spread** (how far apart the takes are: up to 12 semitones each way with Your Voice),
  **Length**, **Rasp** (grit: jitter, doubled periods, saturation), **Body** (chest resonance and the second, lower voice
  under big creatures). **Drawer**: **Takes**, **Breath**, **Variation**, Output, Ceiling. Presets keep your Source choice.
- **How it sounds real**: it is not a pitch shifter. The voice is analysed (pitch, spectral envelope, voicing) and re-spoken
  through a new throat: formants move with throat length, pitch is its own contour with jitter and shimmer, roars double their
  period, low voices fry, big ones get a second voice an octave down in a bigger throat, and breath is noise shaped by the same
  envelope. No fixed vibrato, no bit-crushing.
- Takes are kept in the session (memory slots) and rendered again whenever a setting changes. Changing the creature, the sound
  or the source plays the first take when it is ready.

## Grindstone - walk through a sound with your hand; moths turn the slice into a drone
(Shown as GRINDSTONE; 1.1.0; free.) ARM INPUT and play something (or drop a file on the wheel) and the sound is drawn round the ring with
a flame on it: the playhead. **Drag round the ring** (or automate **Position**) and the tiny slice under the flame keeps playing: go through
the sound slowly, fast, backwards, or stand on one instant. Move at exactly the sound's own speed and you hear the recording as it was.
- **Slice** (10 to 400 ms): the size of the slice that keeps playing. Small is gritty and exact, large is soft. **Pitch** (+/-24 st) shifts
  the slice, independent of how fast you move. **Glide** (0 to 500 ms) is how smoothly the flame follows you and your automation.
- **Run** is a motor: the playhead moves from Position at **Speed** (100% = the sound at its own speed, 0 = frozen, negative = backwards);
  turning it off returns to Position.
- **Moths** (0 to 100%): moths gather round the flame. Each plays its own long, soft slice of the sound near the playhead, wandering
  through it (**Wander**, up to 1.5 s each way) on its own slow path, a little detuned, in its own place in the stereo field, breathing in and
  out. Stand still and the slice becomes an evolving drone. **NEW MOTHS** releases a different swarm; Lock Randomness keeps one.
- It plays live on the track (Pass input in the settings lets the track through). Everything is automatable, so record the Position lane in
  your DAW to print a performance.
- How it works: Hann grains a quarter-window apart (the windows add to a constant), each centred on where the playhead was, read at the pitch
  ratio. Moths are separate half-window-hop streams with long grains. See `GrindstoneDsp.h`.
- **Stairs** (0 to 100%), **Climb** (-24 to 24 st/s) and **Reach** (3 to 8 octaves, in the settings): the slice becomes an endless rise (a Shepard
  tone). One granulator per octave voice reads the slice at that voice's gliding ratio; the voices are an octave apart, loudest in the middle of
  the climb and silent at its ends, so a voice leaving the top is replaced by one arriving at the bottom. Stand still on one instant, turn Stairs
  up, and that instant rises (or, with a negative Climb, falls) forever. Stairs is equal power with the plain slice; at 0 nothing changes. The lights
  inside the ring are the voices climbing their spiral. Presets: Endless Rise, Falling Forever, Stairwell Drone, Half a Staircase.

## Tongues - your voice re-spoken in an invented language
(Shown as TONGUES; 1.1.1; free.) ARM INPUT and say something (or drop a file on the tablets), choose a **language**, and up to eight **takes**
appear as cards: each says something different, with your timing, rhythm and melody. Click a card to hear it; drag them out of the chip as
mono 24-bit WAVs. **SUMMON** makes a fresh batch. Made for NPC chatter, crowd babble and creature speech.
- **Languages**: Elvish (soft, open, flowing), Dwarvish (low, round, guttural), Orcish (harsh, flat, barked), Goblin (high, nasal, quick),
  Draconic (slow, vast, hissing), Spirit (whispered, hollow, half-heard), Critter (tiny, bright, bubbly). Each has its own vowels, consonants, register, grit and pace.
- **Dials**: **Size** (throat and voice), **Pitch**, **Lilt** (how much of your melody is kept: 50% as spoken, 0% flat, 100% sing-song),
  **Mumble** (crisp syllables to a slur), **Rasp**, **Chirp** (every syllable becomes a short pitched blip on its own note, with a gap after it, like the babble of characters in cosy games; try Critter at 100%), **Variety** (how different the takes are: 0 = the same
  words every time). Drawer: **Takes** (1 to 8), Output, Ceiling.
- **How it works**: it uses ONO's source-filter engine. Your speech is analysed (pitch, loudness, voiced / unvoiced) and a new voice is rendered
  from it; each loudness peak is a syllable and gets a vowel from the language (formants gliding into the next), and every unvoiced stretch
  becomes one of the language's consonants. It does not turn your words into other words: it changes what the mouth is doing.

## Ouroboros - the serpent that bites its own tail: seamless loops from any sound
(Shown as OUROBOROS; 1.1.0; free.) ARM INPUT and play something (or drop a file on the ring): the sound is drawn round the ring, the stretch that
becomes the loop is lit, and where the tail meets the head the serpent bites. **AUDITION** (or double-click the ring) plays the loop on the
track; the middle shows its length and how well the join matches. The loop is rendered in the background as you change things: **drag it out**
of the chip.
- **Length**: the whole sound, or 1 to 30 s taken from it. **Start**: where in the sound a shorter loop is taken from.
- **Match**: how widely it hunts for the best join. The loop can come out a little different from the length you asked for.
- **Seam** (4 to 50% of the loop): how long the join is. **Smear**: blurs the join in time with a few grains (zero at both ends of the join) so a
  hit or a word at the seam melts instead of repeating.
- How it works: a coarse correlation search on a decimated copy, then a fine one at full rate, finds where the sound at the end best continues
  into the start; the head is faded into the tail's continuation with a correlation-adaptive law (equal gain when they agree, equal power when they
  don't), levels matched. Sample-exact wrap. Hits and one-shots with nothing sustained cannot be looped, and the join score says so.
- **Breathe** (0 to 100 %) and **Ghost** (0 to 100 %, in the settings), replacing Climb and Reach in 1.7: the finished loop breathes (a slow swell of pitch and time, one breath per pass, up to 35 ms) and/or gets a second copy half a loop away mixed in. Both are periodic in the loop length, so the join stays a join; same length as the plain loop; the audition and the dragged-out file both have it. At 0 / 0 the loop is exactly as before.

## Farcall - a sound at a distance, behind a wall, around a corner or under water
(Shown as FARCALL; 1.1.2; free.) A bell stands out on the field and you stand at the middle: **drag the bell** out or in to set the distance.
- **Distance** (a share of **Range**, 5 to 1000 m): level falls, the **air** eats the highs (Air: strong at the top, a far sound is a dull thud), and the place takes over from the direct
  sound (**Room**; **Space**: Open Field, Forest, Canyon with echoes, Hall, Cave).
- **Barrier** puts something in the way, **Amount** is how much: a **Wall** (dark and quiet, a muffled room), a **Corner** (only the bent sound
  arrives: dull, off to one side, with reflections and more of the place), **Water** (very dark, a slow wobble, a low resonance), **Glass** (a window: the lows are lost, the thin highs ring) or a **Pipe** (hollow and tinny, a metallic ring). Amount builds slowly at first and bites at the top. The barrier fades in
  and out, so Distance and Barrier can be automated.
- It works live on the track, and plays a dropped file through the place (PLAY SOUND in the drawer); **SWEEP** sends the bell out and back so you can hear the distance. In the background it renders the sound
  **Near, Mid, Far, through a Wall, around a Corner, under Water**, and as the dial is now. With **Match levels** (drawer) every take is brought to the
  loudness of the original, so your game engine's own distance curve does the fading. Drag the set out of the chip.

**1.8:** *Ground* (the grass-bounce comb) and *Scatter* (wind and heat flutter) make the field itself sound like a field; Motion, Speed and Haunted moved from the settings onto the ring.

## Penrose - make any sound rise, or fall, forever
(Shown as PENROSE; 1.0.0; free.) Put it on a track: whatever plays seems to climb and climb and never get any higher, like a Shepard tone.
A stair of 3 to 8 voices an octave apart climbs together; the loudest are in the middle of the climb and the ones at its ends are silent, so as a
voice fades out at the top another fades in at the bottom and the ear never finds an end. Lights climb a spiral inside the ring (the stair); echo
rings spread outward with feedback; frost forms when frozen.
- **Climb** (0 to 48 st/s) is the speed, **Direction** (drawer) up, down, or up and down. **Reach** is how many octaves tall the stair is. **Bell**
  is how few octaves are heard at once (narrow makes each rising line stand out). **Centre** (+/-12 st) moves the whole stair.
- **Weave** chooses how the voices are made. 0 = **Stack**: each voice a pitch-shifted copy of the input (best on pads, voices, tones; **Grain**
  in the drawer sets tight or smooth). 100 = **Sweep**: each voice a resonant filter climbing through the sound, nothing shifted, so drums and noise
  keep their hits (**Sharpness**; **Notches** cuts rising notches instead of lifting rising peaks). In between uses both (equal power).
- **Feedback** (0 to 90%) and **Echo** (60 to 1000 ms): the climbing sound goes round again, each repeat one step higher, so echoes rise
  forever (soft-clipped, so it cannot run away). **Spread** moves left and right out of step for a wide, shimmering image. **Tone** softens it.
  **Mix** is dry (delayed to line up) to wet.
- **FREEZE** (button) holds the last moment of the input and climbs it forever; **RESET CLIMB** (or double-click the stair) starts again from the bottom.
- **Sync to tempo** (drawer) makes the climb the song position, **Bars per octave** (1/2 to 16, assumes 4/4): the same bar always sounds the same
  and a bounce matches; Echo snaps to a note length. Stopped, it keeps climbing at the tempo.
- How it works: `SkShepard.h` gives the voices (octave offset and level per voice, constant power). Stack: each voice is a three-head
  crossfading delay-line shifter (the Shifter of `SkDsp.h`) whose window is sized to the shift so the grains stay a sensible length (20 to 100 ms);
  left and right have their own banks. Sweep: a trapezoidal state-variable band-pass per voice, stable while it moves. Everything sits behind a
  fixed 52 ms delay (reported as latency). 15 presets. About 3% of a core.
- Notes: the stack's highest voices read the input several times faster than it was played, so very bright input can alias there (the bell keeps
  them quiet; a narrower Reach or Tone helps). Percussive input is smeared by the stack; use Sweep for it.

## Changeling - every hit a little different
(Cantrips II rite; 1.0.0; free.) Put it on a track of repeated one-shots (footsteps, shots, clicks): a transient detector (**Sensitivity**, **Holdoff**, **Floor**) fires a roll per hit that sets pitch, tone, level, tail, stereo, timing and attack inside the ring ranges, scaled by **Amount**. Hit N uses **Seed** + N, so renders repeat; the count restarts on transport start or RESET ROLLS. **No-repeat** keeps every roll away from the last two. Modes: **Roll**, **Cycle** (N pre-rolled variants), **Drift** (slow wander for sustained sounds, needs 8 ms or more look-ahead). A roll lasts only for the hit, so sustained material passes through. **Look-ahead** (0 to 24 ms) is reported as latency; with it Off, pitch-ups are mostly lost. **Delta Solo** plays only what it changes. The disc shows each hit as a sigil: round = pitch, out = level, colour = tone. Surround outputs get L/R only. 14 presets, about 0.4% of a core.

## Wayfarer - footsteps for games and film
(Cantrips II, `SkCantrip.h`; 1.0.0; free.) The track is only a trigger, or it walks on its own while the transport plays or **Walk** is on. Each step is a heel and a toe contact (toe first when sneaking, a short gap when running); left and right feet alternate and differ a little. Layers: body thump; footwear (click, knock, hobnail ticks, plate clank and jingle, sandal flop, creak); surface. Loose surfaces (Gravel, Dirt, Sand, Grass, Snow, Mud) are streams of tiny grain contacts, many faint and few clear; hard ones (Stone, Wood Planks, Metal Grate, Metal Plate, Cobbles, Tile) are a few damped inharmonic modes plus a short tail. Controls: Surface, Footwear, Gait, Weight, Pace (steps per minute, or Sync), Stagger, Left-Right, Wetness (puddle splashes), Distance, Body / Shoe / Texture trims. Trigger: Walk, **Input Hits** (every transient is a step), or STEP. Same Seed gives the same walk; **Variations** (1 to 10) render a Length-second walk each to files you drag out (Sync renders at 120 bpm). Drop one recorded footstep to replace the heel and toe contacts (**Recording**); saved with the session. 14 presets, 3 to 7.5% of a core. Likely best: hard surfaces, gravel, snow, plate armour. Weaker: sand, mud, barefoot, wet splash.

## Alembic - liquid and fire
(Cantrips II, `SkCantrip.h`; 1.0.0; free.) Made of many small events, never filtered noise. Water: bubbles are decaying sines that glide upward, each with a tiny splash tick. Sources **Drip, Brook, Pour** (a filling vessel), **Splash, Boil**. Fire: pops are impulses through resonators, mostly faint, sometimes loud, in clusters. **Crackle, Campfire, Torch, Blaze, Embers**, plus **Quench** (hot metal into water). **Element** (-100 to 100) is 0 at the source itself; toward the other element it morphs the source into its counterpart (Drip to Embers, Brook to Crackle, Pour to Torch, Splash to Blaze, Boil to Campfire); the other way it just gets busier. Controls: Intensity, Density, Size, Brightness, Flicker, Wetness, Seed. **Continuous** exports seamless loops; **Input Hits** makes each hit one event. Drop a drip, pop or ember recording and its grains replace the synthesised contacts (**Recording**). Water scatters around the listener, fire stays in front with a decorrelated hiss. 14 presets, up to 5.2% of a core. Likely best: Drip, Brook, Boil, Crackle, Campfire, Embers. Weakest: Pour, and the roar in Torch and Blaze.

## Vessel - an EQ, a compressor and a transient shaper that share one vessel of liquid
(group `alternative`, `SkRite.h`; 1.0.0, free; not built or auditioned yet. The editor and build are written but not compiled here: there is no JUCE in this environment.) The tank is the spectrum (20 Hz to 20 kHz, log, left to right); water height is gain. Each job works on its own: set the others to zero and it is just that job. Zero latency throughout.
- **Tone (the EQ)**: 32 or 64 band-pass analysers find the "hot" bands, past a **Tone Threshold** dead zone. **Focus** chooses what hot means: 0 = against the whole spectrum (evens the tone), 100 = against neighbours two or more bands away (only narrow spikes and ringing). **Tame / Emphasize** (bipolar **Amount**) drains or fills them; **Lift Cool Bands** moves the quiet ones the other way at half strength; **Range** caps the move (3 to 18 dB); **Speed** is the tide. The water is a 96-cell wave tank at a fixed 60 Hz step; at high Focus the cells couple weakly so a one-band resonance stays a one-band dent. Gains drive B peaking filters in series.
- **Zones (the dynamics)**: the signal is split into three zones at **Zone 1 | 2** and **Zone 2 | 3** (Linkwitz-Riley 4, flat when summed; detection linked across the channels). Each zone has a fast and a slow layer of water. **Loudness** pushes each zone into the rest (up to +18 dB) and the ceiling holds the top; **Zone 1/2/3 Push** trims each zone. **Squash** is compression (soft knee, 1:1 to 10:1) from **Squash Threshold**. **Splash** (attack) and **Pool** (sustain) are a transient shaper on the difference between the fast and slow layers, so they do not depend on level (steady tones are untouched; a tail more than 24 dB under the pool, and near-silence, are left alone). **Hush** is a gentle downward expander (the slow layer below a floor drains, up to 30 dB). With every dynamics control at zero the zones are skipped and the output is the input, exactly.
- **Liquid** sets how the tone water moves and how the zones breathe (attack, release, how heavy): Font (holy water: quick, clean), Chrism (anointing oil: smooth), Mead (ritual mead: thick glue), Quicksilver (hard, instant), Elixir (light, quick), Ichor (black, narrow spikes in the tone tank), Pitch (barely moves). Measured, the gain reaches 90% of a squash in about 7 ms (Font), 18 (Chrism), 71 (Mead), 4 (Quicksilver), 4 (Elixir, Ichor), 295 (Pitch). The gain is a spring with separate attack and release speeds; the transient layer has its own fast spring.
- **Walls**: the two zone crossovers are walls in the tank (**Walls In Tank**), plus an optional **Extra Wall**. Water inside a bucket evens out; **Wall Leak** is how fast neighbours trade water; **Wall Height** is the rim: water above it spills over.
- **Heat** adds grit without adding volume: three styles, **Ember** (soft tanh), **Brand** (hard knee) and **Chalice** (lopsided, so even harmonics), each 2x oversampled, unity gain for small signals, a threshold that falls as Heat rises, and a makeup fitted so a -15 dBFS rms signal keeps its level (within 0.3 dB). **Sizzle** saturates only the highs (above about 4 kHz, relative to their own level) and adds the new harmonics back, so the lows are untouched (500 Hz moves 0.00 dB). **Ceiling** (a soft clip, transparent below 90% of it), **Mix**, **Output**, **Hear Change** (processed minus original).
- **Remove / Add** (1.5, the master): left removes (Tame, Hush, a little Squash), right adds (Emphasize, Lift Cool Bands, Loudness, Sizzle); 0 is neutral; works on top of the other controls.
- **The boost is capped**: Loudness plus Zone Push is limited to +22 dB per zone. Measured on -50 dBFS pink with everything pushed (Loudness 100, Heat 100, all pushes +12, Sizzle 100), the most it adds is +25 dB; Tone adds up to 18 dB (24 with Storm) on the bands it is acting on. On loud material the Ceiling holds the top.
- **Storm** is one knob that pushes everything: more Tame / Emphasize, Squash, Loudness and Heat, a wider Range, a faster and less damped tank, and the sound's spectral changes whip up waves on the surface. Measured on a hopping tone over pink noise, the curve's movement is 0.1 dB with Storm 0, 1.6 dB at 25%, 3.9 at 50%, 8.7 at 100%.
- Relation to Sieve: Sieve already cleans humps and ringing automatically (STFT, 43 ms delay, cuts only), so Tone at high Focus overlaps it. What Vessel adds: zero latency (usable while tracking), Emphasize, the compressor and transient shaper in one tank, the liquids, the zones, and a moving, sloshing EQ you can play by hand. The loudness side follows the idea of BOOM Library's Uberloud (a simple three-band loudness processor with a clipper and a denoiser), built differently.
- **The window** (a Rite, `SkRite.h`): the vessel across the middle (liquid coloured by the Liquid: pale blue Font, amber Chrism, gold Mead, silver Quicksilver, violet Elixir, crimson Ichor, black-brown Pitch; walls up to their rim with a gap at the foot; rain when Storm is up), and under it the strip (bars: how far each band is above or below; gold line: the EQ applied; the three zone gains above the vessel). Ten dials on the ring: Tone, Focus, Liquid, Loudness, Squash, Splash, Pool, Hush, Heat, Storm. Drag in the liquid to pour, Shift to scoop, Alt or right-drag to stir, double-click (or LEVEL IT) to level it; HEAR CHANGE plays only what Vessel does. The settings drawer (two pages) holds Mix, Output, Ceiling, Speed, Range, Tone Threshold, Bands, Lift Cool Bands, Squash Threshold, the three Zone Pushes, Heat Style, Sizzle, the zone crossovers, Extra Wall, Walls, Wall Height and Wall Leak. Palette: black, wine and gold.
- Planned, not built: **Link** (a Send instance publishes its band levels, a Receive instance on another track uses them as its input to carve space, no audio routing; shared in-process memory by channel, so it fails if the host sandboxes plugins, and the UI must say Linked / No sender), an optional VST3 sidechain input, Capture (store a section's average spectrum as the target), freeze, Delta Solo, per-zone liquids.
- Offline test (`plugins/alternative/Vessel/tests/t_vsl.cpp`) passes: neutral is the input exactly; Tame cuts a +12 dB tone out of pink noise by 14.4 dB and Emphasize raises it 14.5 dB while a quiet tone elsewhere moves 0.3 dB; pink alone moves 0.01 dB; silence stays silent with everything on; Hear Change plus dry equals the output; sealed walls keep a poured bucket apart and leaky ones trade; a broad bass hump drops 4.8 dB at Focus 0 and 0.6 dB at Focus 100; the three zones sum flat to under 0.01 dB; Squash presses a loud sine 11.3 dB and leaves a quiet one alone, and a loud bass leaves a quiet 5 kHz tone untouched; on drum-like bursts Splash moves the attack-to-tail ratio by +4.2 / -4.1 dB and Pool by -6.3 / +2.8 dB at +100 / -100 (a steady tone: 0.00 dB); Hush drains -30 dB debris and leaves a normal level alone; Loudness 100 adds +18 dB with the peak at 0.64; Heat 100 puts the 3rd harmonic at -13 to -16 dB in all three styles, with even harmonics only in Chalice (2nd at -18 dB against none), and holds a -15 dBFS pink's level within 0.3 dB; Sizzle puts a 15 kHz harmonic 16 dB under a 5 kHz tone and leaves a 500 Hz tone alone; everything pushed on -50 dBFS pink adds +25.1 dB at most; no NaN and peaks under 3 on 714 combinations (every preset, seven liquids, 32 and 64 bands, 44.1, 48 and 96 kHz, impulse, DC, Nyquist); repeats bit-identically. CPU about 1% (tone only, 32 bands), 2 to 3% (everything, 32 bands) and 3 to 4% (everything, 64 bands) of a core. Not heard yet: tune from listening notes (listen first for pumping or a swirly sound when Tame is pushed, for Splash and Pool on real drums, and for Heat and Storm at the top).
- Presets: Vessel; Just EQ: Tame Harshness, Ring Remover, Even Out Bus; Just Comp: Glue, Level It; Just Transients: Snap, Sustain; Loud Voice, Loud Guitar Solo (Chalice), Quicksilver Slam (Brand), Mead Bus; Elixir Air, Living Pad, The Pitch, Storm Front, The Vessel Overflows.

# Cantrips III
Rites for game-audio design (`SkRite.h`, group `plugins/cantrips3/`, workflow `build-cantrips3.yml`). All free; 1.0.0; not built or auditioned yet. Engines are plain C++ with offline tests in each `tests/`.

## Distance - a sound far away, on the move or behind a barrier
You stand in the middle of the map; **drag the lamp** to set **Distance** (a log scale, 1 to 300 m) and **Pan**. Level follows the inverse-distance law (**Rolloff**), **Air** closes the highs, and the sound arrives late (distance / 343 m/s), so a moving source gets a true **Doppler** shift (**Doppler** turns it down; 0 also removes the travel-time delay). The room tail (**Room**, **Room Size**) does not fall with distance, so the direct-to-room ratio does, and the stereo image narrows to a point as it goes.
- **Motion**: Approach (Distance in to **Closest**), Recede, Pass By (from far, past you at Closest, away again, sweeping the image, also in binaural / 5.1 / 7.1). **GO** (or the automatable **Go** switch) starts it, **Travel** is its length, **Loop** repeats it. The speed is steady, so the pitch shift is physical.
- **Barrier** (Door, Wall, Thick Wall, Glass, Underwater, Muffled) at **Occlusion**, gliding over **Transition** seconds (a low-pass pair, a high-pass and a level drop; Underwater adds a resonance and a slow wobble). **OPEN / CLOSE** flips between open and fully blocked.
- Relation to Farcall: Farcall renders a static distance or barrier as a set of takes; Distance is the live, moving-source version (Doppler, pass-bys, surround position, a barrier that opens).

## Quarrel - projectile flybys and impacts
A map from above. Each shot flies a straight path at a steady speed (**Speed**, **Range**, **Closest**, **Height**) in one of four **Paths** (left to right, right to left, toward you, away). The sound is made as it goes (noise body, hiss, whistle or tone, tumble, roar for fire) and heard through a moving delay (true Doppler, capped so very fast shots stay stable), with the level, air, pan and elevation of its position. **Projectiles**: Arrow, Crossbow Bolt, Bullet, Thrown Axe, Spear, Spell Bolt, Fireball, Throwing Star. **Size** is lower and heavier, **Spin** tumbles, **Crack** is the snap at the closest point (full strength above 343 m/s).
- **Impact** (Wood, Flesh, Stone, Metal, Shield, Water, Ground) happens where the path ends and arrives after flight time plus its own travel time; **Impact Level**, **Ring** (how long it rings or splashes).
- **Triggers**: Fire button (or click the map, or the automatable **Fire** switch), **Input Hits** (every transient fires a shot), **Repeat** (every so many seconds while the song plays or Fire is on). Up to six shots fly at once. **Variation** varies each shot's speed, size, spin, closest approach and tone; **Seed** repeats the sequence.

## Plate - armour, cloth and gear
Built from small events. **Movement** (Walk, Sneak, Run, Fight, Idle Shifting, Ride) makes pulses at the **Pace**; each shakes loose a cluster of pings of the **Gear** (Plate Armour, Chainmail, Leather Armour, Cloth & Robes, Coin Purse, Chains & Shackles, Keys & Buckles, Satchel & Bottles): damped modal tones with a noise click, detuned per contact, spread over a moment by **Looseness**. Under them a **Rustle** layer (grains of band-passed noise) swells with each movement, and leather, old gear and chains add **creaks**. **Effort** (how hard), **Weight** (lower, longer rings), **Wear** (duller, damped, more creak), **Stagger** (human timing and force), **Width** (feet alternate sides).
- Moves while the song plays, with **Move** on, once per **Step** (button, click the figure or the automatable switch), or from **Input Hits**. **Seed** repeats the sequence.

**Export (Quarrel and Plate, 1.1.0)**: the **DRAG VARIATIONS** chip drags **Variations** WAV files (**Length** seconds each, trimmed, faded) into your DAW or game project; variation k uses seed + k. Quarrel renders one shot per file (the Repeat sequence when Trigger is Repeat); Plate walks, stops and lets the last contacts ring out.

## Undercroft - a catacomb that should be empty
A cult's catacomb stretched into something endless and dim. Three parts:
- **The place**: six **Chambers** (Crypt, Nave, Cistern, Catacomb, Ossuary, The Between, a huge dim hum), each with its own hall size, tail, walls and drone. **Hall** (reverb on your sound and the presences), **Dim** (darker walls), **Drone** (cold air: low partials, brown noise, a hum). **Wrongness**: the hall wobbles, a partial beats against the drone a hair out of tune, and the air now and then goes missing.
- **The presences** (somewhere else in the dark, all made from scratch and seeded): footsteps on stone, doors (a creak that rises, then a thud), something dragged (robes, chains), chanting through the walls (three hushed formant voices that never become words). **Presence** (level), **Activity** (how often), **Footsteps / Doors / Dragging / Murmur** (the mix of kinds), **Nearness** (far: faint, dull, mostly echo; near: clear), **Creep** (nearness slowly climbs and falls back; it never goes past 88%, they never arrive).
- **The slip**: **Slip** (switch, SLIP button, or double-click the circle) dives your sound dark and ducked under a swelling pressure, pops, and comes up in the **Slip To** chamber over **Slip Time** seconds; switch it off to slip back.
- **1.5, the weird ones** (all off by default): **Ghost Choir** (a fifth up and an octave down, drifting out of tune), **Backwards** (reversed swells), **Warp** (pitch drifts on the way into the hall), **Stuck** (the tail sometimes refuses to die). Chamber changes and slips no longer click (the hall ducks, changes while silent, and comes back).
The map: candles that gutter with Wrongness, shadows shaped like their kind at their bearing and nearness, a dashed ring for how near they are now, an iris that closes during a slip.
