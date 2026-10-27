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
