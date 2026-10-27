# Cantrips: the small Audio Summoner plugins

Cantrips are small, free or cheap VST3 effects: one screen, a pixel-art scene,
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
**Horde** (1 to 200), **Mood** (Curious, Mischief, Panic, Fury) and **Squeak**
(how small they sound). Every gnome syllable is a grain of your track played
fast through a little vowel, or gnome babble that follows your track's rhythm
(**Babble**, in the drawer: babble is best for drums and music). Small hordes
talk in phrases; big ones become a crowd. Loud hits scatter them: a beat late
they shriek, run, go silent... and someone says "ow".

**SMASH** (or click a gnome) drops a **Hit** on one: hammer, boot, cart, anvil
or catapult. A squeak, the hit, the shards, the gasps (a furious mob cheers),
and last of all the hat lands with its little bell. Sometimes the gnome
survives and limps off. Automate the **Smash** switch to smash at the same spot
every time. Drag the boot into the crowd to scare them.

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
- Stash: + keeps what you're wearing, click an item to wear it again,
  right-click to throw it away. The pity meter guarantees an Epic within 20
  chests, and the footer counts the affix / rarity combinations you've found.
- The item is stored as parameters (rarity, its affixes and amounts), so a
  project always sounds the same, and it can be automated.
- Affixes (shared with Bonecrawl, `SkAffix.h`): Echo, Reverb, Pitch Up, Pitch
  Down, Crush, Drive, Muffle, Shimmer, Chorus, Tremolo, Stutter, Reverse,
  Drown, Wide, Ring.

## Bonecrawl - a little dungeon crawl where your gear is the effect
Click to walk, click a monster to fight it (standing still, you fight back on
your own), right-click for a whirlwind (the blue orb shows when it's ready).
Skeletons and demons come with your track: louder parts send more of them,
and hits send skeletons. Kill enough and the stairs open at the back; take
them down. Each floor is harder, every fifth has a boss (the Pit Lord), elites
(gold name) drop better loot. Dying costs a quarter of your gold and a floor.

Your five pieces of gear are the effect on your track, one affix each:
weapons drive, crush, ring or stutter; rings echo, reverse, tremble or
chorus; amulets reverberate, shimmer or drown; boots widen, pitch up or
chorus; helms muffle, pitch down or crush. Rarer gear sounds stronger and
makes you stronger (damage, armour, speed). Loot goes in your bag: click it to
equip (the old piece is sold), right-click to sell. Right-click a piece of gear
to reroll it for gold. Potions drop from monsters; the POTION button heals half.

Your sound only changes when you equip something, and the gear is stored as
parameters. **Rest at camp** pauses the fight; **Battle Sounds** (in the
drawer) sets the level of the fight. The run (level, gold, depth, bag) is
saved with the project; NEW RUN in the drawer starts over.

## It's Coming - your track deep in a labyrinth, and something hunting you
(Shown as IT'S COMING; the plugin and its files are named ItsComing.)

Your track plays as if far away in stone halls (**Dark**, and the **Maze**:
Cellar, Catacomb or Abyss). Something hunts you, made of your own sound: its
breath (your track pitched far down, breathing), its footsteps (thuds cut from
your track, almost in time with your song but slightly off) and, when it's
close, whispers at your ear (your track backwards). It comes in waves -
closer, then away again - so you never know. **Dread** sets how hungry it is.

Your heartbeat leads: you hear it before you see it. As it closes in your
track hollows out (tunnel vision), sags in pitch, ducks, and your ears ring.
If it catches you (rare, never on a fixed timer): your track is sucked
backwards into a slam made of your own sound, then silence. **Scare** sets how
likely and how loud that is; at 0 you keep the dread and it never catches you.
**HIDE** holds your breath: everything goes quiet and it may pass you by.

In the drawer: **Stalking** (Free, or one hunt every 4 / 8 / 16 / 32 bars, so a
render always does the same thing), **Scare Now** (automate it to be caught at
a set point), and the levels of it, your heart and the labyrinth.
The scene is first person: you walk the maze in your small light, your heart
beats in the corner, and when it's ahead of you, you see its eyes.
