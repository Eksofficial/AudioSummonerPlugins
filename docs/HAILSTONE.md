# Hailstone

A delay of 16 separate echoes that you draw, or that a falling stone makes. For ricochets, debris, spell trails and shattering. An effect
(VST3, Fx / Delay); mono, stereo, binaural, 5.1 and 7.1. The idea of 16 taps with a pitch and a filter each is the Cylonix Rainmaker's; the
design and the code are our own. In `plugins/alternative/Hailstone`, wide Hand window (frame 3), plugin code `Hail`.

## Using it
Load a preset and play a hit. On the plate, the list on the left chooses what you see and draw:

- **TIME, LEVEL, PITCH, FILTER, PLACE**: the 16 echoes as columns; drag across to draw them all. The time line above shows them where they
  fall (drag a stone there for one echo's time and level). Double-click a column to put it back. Alt draws pitch without steps.
- **TERRAIN**: draw the ground, drag the stone, drag the arrow to throw it. Every landing is an echo.
- **CAST**: drop a recording, arm the input, or tap. Its hits become the echoes.
- The keys on the right are shapes to start from; click again for another of the same kind. The key in the corner makes the plate fill the window.
- **Play** throws your own sound (dropped, or caught with **Arm**) through the echoes; the SOUND page exports eight variations of it.

There are 34 presets; the first, Sixteen Stones, is the plugin as it opens. A preset that uses the falling stone brings the plate to TERRAIN.
Dials that do nothing as it is set (Length in Terrain or in sync, Bounce and Gravity in Drawn) are dimmed.

The gold diamond in the list shows where the times come from. In Terrain, time, level and place belong to the stone (the lanes say so and offer
to copy the stone's landings into them); Pitch and Filter stay yours.

## The three ideas
**Terrain** (`HailstoneTerrain.h`). The world is 4 m wide, the ground is 24 points joined by straight lines. The stone's flights are parabolas
and every landing is solved, not stepped, so the times are exact, the same at every sample rate, and cheap enough for the audio thread. It
bounces (Bounce), slides or rolls when a bounce is under 5 ms, leaves edges, strikes slopes and walls. Level follows the speed into the ground,
brightness that speed with Hardness and Size, place where it lands. With **Skip the fall** (on) your sound is the first landing and the echoes
are the ones after it. Tempo Sync puts the last landing on the synced length. The stones on the plate are drawn from the echoes' own times.

**Shatter.** An echo breaks where it lands into 1 to 8 pieces: short, higher readings of the same hit, thrown out over Scatter and around the
echo's place. Past 35 % the pieces bounce on, once or twice. At most 56 sound at once; when they are used up, the quietest makes room and new ones are
left out, so a dense passage gets quieter, never louder. The echo gives up level as its pieces gain it. A held sound, which has no hits, sheds a
piece every 90 to 190 ms.

**Cast** (`HailstoneCast.h`). Finds the hits of a recording: time, level, brightness and side. The first hit is your sound; the echoes are the
hits after it (the loudest 16). Only numbers go into the settings; none of the recording is kept or heard. A mono input recording gives no sides.

**Surfaces** ring with the sound through up to four short resonances per echo (stone, metal, wood, ice, mud), tuned by Stone Size, in Drawn too.

## How it works
- One tape, 5 ms behind the input so that the hit detector hears a hit before the tape does. So no echo is earlier than 5 ms, and one pitched up no
  earlier than 5 ms + 12 ms x (speed - 1): 17 ms an octave up.
- An echo without pitch is read at a whole sample: exact, cheap, unchanged. A pitched echo is read at another speed and **starts again exactly at
  each hit**; on longer sounds it jumps to where the wave matches (searched on a decimated copy, then to a fraction of a sample).
- **Tighten** moves echo n, in order of time, towards n / Tone seconds; at 100 % the 16 echoes are one pitched burst, and Repeat makes it ring.
- **Repeat** feeds the clean input round again one pattern later (at most 75 %, gentle high cut). It does not repeat the pitching.
- **Humanise** gives every hit its own variation of time, level, pitch and place (in Terrain, a slightly different throw); Freeze holds one. The
  seed and the number of the hit decide it, so Lock Randomness renders the same each time.
- Latency: the limiter's 1.5 ms (72 samples at 48 kHz). The dry sound is on the same clock, so echo times count from it.
- The lanes and the ground (152 values) are parameters: saved, in presets, undone. They are hidden from the host's automation list.
- The export uses at least 30 % Humanise, so that eight seeds give eight different files.

## Against Prism
| | Prism | Hailstone |
|---|---|---|
| What repeats | a pattern of up to 8 echoes that feeds back | 16 separate echoes, each once |
| Pitch, filter, place | per echo, drawn | per echo, drawn |
| Builds up into | washes, shimmer, reversed clouds | nothing: it stays a sequence of events |
| Times | Time and Pattern, nudged by hand | drawn, a falling stone, or a recording's rhythm |
| Made for | tails, atmospheres, crystallised pads | hits: ricochets, debris, trails, footfalls |

Hailstone has no shimmer, no reversed grains and no long feedback on purpose. Keep it so.

## Tests (`tests/`)
`t_terrain` (landings against closed forms and an independent stepped integration), `t_core` (echo times to the sample, pitch, speakers, silence,
Tighten), `t_more` (Cast, Shatter, On Hits, Repeat, Humanise, Duck, export, random settings; `fuzz` runs more), `t_presets` (levels of every
preset, switching; `cpu` for the speed). All use synthetic sounds: they show that it does what it says, not that it sounds good. Preset levels
(Echo Level) were set by the numbers of `t_presets`; they are for tuning by ear.

## Known limits
- CPU at the most it can do (16 pitched echoes, metal, 8 pieces, Repeat), on a 2.3 GHz server core: about 6 to 12 % at 48 kHz, 11 to 30 % at 96 kHz,
  binaural the heaviest; the worst block of 256 samples 63 % (binaural, 96 kHz). 16 plain echoes in stereo: 1 to 3 % at 48 kHz.
- On more than about 20 hits a second the shards run out and Shatter gets quieter (-6.4 dB in the test).
- Arcane Buzz, Ricochet and Plucked From Nothing are made for hits: on a held tone their echoes are 9 to 18 dB under the dry sound.
- Each echo is mono: the input is folded, so a sound with opposite sides loses level in the echoes.
- Above about 9.6 kHz (48 kHz) an echo pitched up more than 6 semitones loses its top before it is shifted, to keep it from folding back.
- Terrain has one surface for the whole ground.
