# Gradient

Free, group `cantrips3`, Rite 2.0 window (560 x 660), plugin code `Grdn`. Two to five sounds in order of intensity (an engine from idle to redline, a small fire to a big one, a charge that builds) become loops of one exact length that crossfade in a Wwise or FMOD blend container without beating or a level dip. It also makes the missing steps between the sounds.

## How it is used
1. Drop the sounds on the tiles, lowest first (or on the ladder, to fill the empty tiles). ARM INPUT records the next sound on the track. Drag a tile to change the order; its dots open a menu (replace, record, pitch reading, mute, move, clear). Each layer keeps up to 12 s.
2. Press PLAY, or play the DAW, and move Intensity (the dial, the ladder, automation or Auto Sweep). BEFORE plays the plain files, looped and crossfaded at equal power, at the same place on the ladder.
3. Drag the set out, or SAVE SET: one 24-bit stereo WAV a loop with loop points and the intensity in the name (`Truck_Idle_Int033.wav`, `..._Int050_step.wav` for a made one), a sweep file, and `..._Blend.txt` with the crossfade ranges and shapes, the pitch curve and the steps to follow in Wwise and FMOD.

## Pitch
- **Glide** stores every loop at one pitch and puts one common pitch curve over the whole container. Neighbours are then the same waveform family with their harmonics in phase, and the pitch still climbs. The curve must be set on the container, not on single loops.
- **Match** brings every layer to the pitch of one of them (Match To); Keep Body holds the tone colour in place.
- **Keep** leaves the pitches alone. Two tones at different pitches still beat where they overlap: use it for noise, crowds, fire and wind.

## How it works
- `GradientBuild.h` (background thread): finds the pitch (autocorrelation with a smooth path, then refined from the harmonics' own phase) or decides there is none; picks the best stretch; writes each loop with a whole number of cycles in exactly the same number of samples; turns each harmonic to line up with the layer below (Phase Lock); levels by K-weighted loudness, then applies Swell; measures how alike neighbours are. All processing is circular, so the seam is not a special place.
- New Steps are a spectral morph: the harmonics' levels and the noise move from one shape to the other, so brightness travels instead of two sounds being mixed.
- Fade Law "Measured" picks the curve from the measured likeness: linear for the same waveform, equal power for unrelated noise, in between otherwise.
- `GradientDsp.h`: the ladder, the player, the hand-over of a new set to the audio thread (no locks, a 40 ms fade), the recorder. `GradientNotes.h`: the text file. The builder lives in the processor, so a session plays with the window closed and an offline render waits for the loops.
- The lit cards: `heardAt` (`GradientDsp.h`) gives each layer's part of the sound, the crossfade times each loop's loudness and level; a made step counts for the two layers around it. `Marks` turns that into the bar, the outline and the solid card (from about 40 %), eased, and keeps the solid card away while the layer changes more than about three times a second. Nothing is lit while the set is still made of other sounds than the tiles show. Drawing only.
- Rebuild parameters (pitch mode, steps, length, Brighten, Grit, Drift, lock, join, layer pitch and mute) are not automatable. Intensity, Rise, Swell, Even Out, Overlap, Fade Law, Inertia, Auto Sweep, Output and the layer levels are live.
- Presets are ways of working: they keep the sounds, the Intensity, the Output and the layer settings.

## Tests
`tests/t_align.cpp` (pitch, alignment, seam, morph, noise level) and `tests/t_play.cpp` (`1`: every preset on four sets of sounds; `2`: rates, CPU, clicks, recorder, odd input, seeds, block sizes). `tests/t_share.cpp`: the lit cards against the player's own gains, and how they behave in sweeps. All sounds in them are synthetic, so they cannot show how a real recording behaves.

## Known limits
- A pitch can be read an octave off, mostly on engines with a weak fundamental: the tile's Pitch menu corrects it.
- A sound that changes pitch a lot inside the file is flattened to one pitch.
- Glide between layers more than two octaves apart (Rise included) passes 2400 cents, the most Wwise allows; the text file says so.
- At 96 kHz nine loops of 8 s take about 9 to 12 s to build.
