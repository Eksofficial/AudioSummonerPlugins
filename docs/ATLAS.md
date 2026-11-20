# Atlas: a scene, a listener and the way a game engine hears it

Group `alternative`, free; since 1.3.0 the window is in the look of Masonry and Hollow (Grimoire style, golden accent, preset bar on top, plan above six panels) instead of the Hand frame; Summoner Link on (Puppeteer can open a door, move a source or the listener). 1.0.0 (2026-11-19): engine and routing tested offline on synthetic sounds; the window is not compiled (no JUCE here), nothing has been built or heard.

## The room link
Atlas, Masonry and Hollow are linked live: a LINKED button in each window (in Atlas, on the map's toolbar) shares one room between every linked instance on the computer. Atlas takes part with Room 1 (its size, floor, ceiling and wall material, where Source 1 and you stand inside it). Click it to unlink that instance; new instances start linked. See VERSIONS.md "the three room plugins are linked live".

## What it does
A scene of up to **four rooms** (boxes on a plan, each with walls, floor and ceiling materials), **six doors** (openings in a wall, each with a width and an Open amount you can automate), **eight sources** and a **listener**. Every input channel of the track is a source: mono is one, stereo two, 5.1 six, 7.1 eight; each stands where the plan puts it. The listener stands, or walks a **path** of up to six timed waypoints (once, looping, or ping-pong; free-running, or following the host timeline so a render gives the same walk every time). The output is mono to 7.1 (or binaural with Headphones).

## How the sound reaches you (the voices)
- **Direct**: the straight line when you share a room (or are both outdoors); otherwise the way through the doors (up to three). The sound arrives from the direction of the last door, scaled by how open each door is (an open door passes it, a closed one leaks -18 dB and keeps only the lows) and by the bend around each frame (the sharper the turn, the quieter and darker).
- **Through the walls**: the straight line, quieter by the wall's transmission loss (stone 45 dB, wood 22, plaster 32, tapestry 6, glass 26, ...; Wall Loss scales it) and darker (6 kHz over 1 + loss/6).
- **Early echoes**: in the room you stand in, the twelve strongest of the 24 first and second order image sources, each surface from the shared seven-band absorption table (`SkRoom.h`, the same as Hollow and Masonry). They fade in over the first metres inside a doorway, so walking in has no step.
- **Outdoor echoes**: outdoors, three distant surfaces (a compass direction and a distance each) return the sound as image sources, with a dull 3 kHz low-pass.
- **Reverb**: every room has Hollow's late tail (the room's size, materials and open doors) at its **physical level**: the reverberant field does not fall with distance while the direct sound does (6 dB per doubling), so a far source is wetter and the critical distance is where the two are equal. You hear a room's own tail while you stand in it (fading in over the first metres inside a doorway) and the tail of the rooms you do not stand in from their doors, at a level set by the door's area.
- **Distance**: (reference / max (d, reference)) ^ rolloff, a fade beyond the maximum distance, air absorption (5 kHz at 100 m).
- **Doppler**: on, every delay is real (travel time, pitch shifts as things move: a source driven at 20 m/s toward you shifts a 1 kHz tone to 1058 Hz); off, the direct sound has no delay and the rest are the excess over it, so everything stays in time with the track and nothing changes pitch.

## The window
The map in the plate shows the scene from above (north up): drag a room by its body or an edge, a door along any wall (click it to open or close it, the wheel sets how open), a source, you, a waypoint; double-click anything for its numbers (a small window with the exact values and REMOVE). **+ ROOM** and **+ DOOR** add one; **+ OBJECT** and **PATH FROM 0** sit beside them. The six panels under the plan hold the world (Rolloff, Reference, Max Distance, Doppler, Air), the rooms (Reverb, Early Echoes, Wall Loss), the doors (Open for each), the walk, the echoes and the output. Eight scenes: one hall, Cottage and Yard, Two Rooms and a Door, Corridor Walk, Cathedral Nave, Courtyard Echoes, Cave Mouth, Behind the Wall, Dry Studio.

## Tests (`tests/atlas_test.cpp`, synthetic only)
Distance: 6.0 dB per doubling. Travel time of 34.3 m: 100.00 ms. Reverb in a hall at 2 m and at 8 m: equal. A door: 100 % -36.2 dB, 50 % -42.4, closed -63.8, a bare wall -114.6; the sound comes from the door's side. Walking through a door: the biggest jump between 100 ms windows 5.1 dB. Path: positions at times, loop, ping-pong, speed, facing. Doppler. First echoes where the image sources put them. An outdoor echo at 309.3 ms (ideal 309.2). Every output mode and channel count finite and under the ceiling; CPU 10 % of real time in the worst scene (two rooms, walking, wild changes, 7.1). This cannot show how a scene sounds in a game or a film.

## Known limits (first guesses to tune from listening notes)
Rooms are boxes that must not overlap; a door must sit on a wall (or between two rooms) to count; the walls' transmission loss per material, the diffraction law (cos (bend / 2) ^ 1.2 and a cut-off falling with the bend), the fade-in distances and the coupling of a door's reverb (sqrt (area / 8 pi)) are first guesses; the early echoes only exist inside the room you share with the source; the reverb of a room is mono once it leaves its doors; Hollow's three decay bands and its 32-sample blocks (the reverb is 0.7 ms late); no occlusion by objects inside a room; one level for all channels of a source.


## 1.4.0 changes
Reference Distance now defaults to 3 m (6 dB per doubling beyond it; set it to 1 m for the old fall-off). Objects block sound the way a pillar does, not an endless wall: the lows go round, the highs are shadowed (see `AtlasGeo.h`, `objectEdgeGain`). The plan snaps to a grid (SNAP button, Alt = free), rooms pull onto each other's edges, and doors take the size set by DOOR W and H when added and can be resized by dragging an end.
