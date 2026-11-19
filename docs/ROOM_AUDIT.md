# Room audit: Hollow and Masonry against room acoustics (2026-11-19)

Measured with `plugins/standalones/Hollow/tests/room_audit.cpp` (impulse responses, Schroeder integration, image-source maths, critical distance). All numbers are SYNTHETIC: they compare the engines with formulas, not with a real room, a game engine or a film mix.

## What holds up
- **Hollow's mid decay equals Eyring** from the same absorption table: 1.47 s measured against 1.47 s (hall), 15.0 against 15.1 s (cathedral), 0.45 against 0.45 s (living room).
- **Echo density** reaches the Gaussian value by 60 ms (0.96) and stays there.
- **Opening area** behaves as physics says for an area of open window: Openness 0.03 (0.4 % of the surface) cuts the mid decay 3 %, which is what 1.5 m2 of open window does in a 384 m2 room.
- **Masonry's first-order reflections** arrive within 0.9 ms of the image-source time (the seed jitter) and within 1.3 dB of the ideal level for the material's reflectance.

## What does not
1. **Masonry's surfaces are much deader than Hollow's.** Energy lost per bounce: Stone 15 % (Hollow: 2 to 5 %), Plaster 29 % (12 to 18 %), Wood 56 % (18 to 25 %), Tapestry 95 % (30 to 65 %), Carpet 97 % (15 to 65 %), Open air 70 % (Hollow: 100 %). So a carpeted floor kills its reflection in Masonry (about -16 dB) while the real thing returns about -2.6 dB; stone loses a sixth of its energy at every bounce, so third-order reflections are 0.6 of what they should be. The one-pole low-pass per bounce (Stone 8 kHz, Plaster 6 kHz) adds a darkening real hard walls do not have. The two engines also disagree on one room, so the early and late halves do not describe the same surfaces.
2. **Three decay bands.** Hollow uses the 250 Hz alphas below 250 Hz, 1 kHz alphas from 250 Hz to 4 kHz and 4 kHz alphas above 4 kHz. The 2 kHz octave decays like 1 kHz (the cathedral measures 8.9 s in the 4 kHz octave against 4.7 s from the formula, because the octave straddles the crossover), and the 250 Hz cap of 30 s clips a big stone room (21.7 s measured).
3. **The tail ignores where you are.** Hollow's tail is the same level, whatever the source-listener distance, so there is no critical distance: a source 20 m away has the same reverb-to-dry ratio as one at 1 m. At its default level the tail equals the natural level for a source 0.3 to 3 m away (0.33 m in a carpeted living room, 0.96 m in the hall, 3.1 m in the cathedral), so a 3 m source has less reverb than physics gives it (about 19 dB less in the living room).
4. **The sparse early field.** Masonry renders 62 reflections (order 3, capped at 64); the room has about 390 by 100 ms. Between about 20 and 60 ms the field is thinner than a real room's, and Hollow's tail only fills it from its own onset ramp.
5. **Openings are an area, not a place.** Openness opens 30 % of every wall at once; the exterior tail comes from everywhere and the opening has no wall, no size and no direction, no obstruction of a source outside, no diffraction around a door frame. A game engine (Wwise or FMOD style) models a room, a portal between rooms with its own aperture, and sends each source to the rooms it can reach through portals, with occlusion and diffraction on the path.
6. **Echoes** are Masonry's Slapback (one wall, one delay) and the Open-air material (a faint dull far wall, level 0.55, while Hollow calls the same surface fully absorbing): no real outdoor echo field from several distant surfaces at their own distances.

## Status (2026-11-19)
Fixed: one material table, physical Masonry surfaces, bounces to 4, a seven-band-derived decay with new crossovers, Natural Level (the tail follows distance). Done in Atlas 1.0.0: portals with a place, a size and an Open amount, sound through walls, outdoor echoes. Still open: a seven-band decay inside Hollow, scattering on surfaces, a denser early field than order 4.

## What this meant for Atlas
Atlas (a scene of rooms, a moving player with a path and timings, sounds placed around the rooms) would sit on Hollow and Masonry and would first need:
- one set of materials for both engines (the absorption per band as the single source: Masonry's reflectance = sqrt (1 - alpha) per band, no extra low-pass), with six or seven bands instead of three;
- distance in the tail: dry falls with distance, the tail's level follows the room's critical distance, the early field follows each source's position;
- portals: an opening is a wall, a size and a position; it couples two rooms, sends the outside's tail from its own direction, and obstructs a source behind it;
- a denser early field (more images, or a scattering stage) and outdoor echoes from named distant surfaces.
