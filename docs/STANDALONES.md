# Standalones (own code, 7.1 tools)

Free tools for 7.1 and game audio. Each engine is plain C++ (no JUCE) with an offline test in its `tests/` folder.

## Downmix Check
Put it on a 7.1, 5.1 or quad (L R Ls Rs) bus to hear and measure what your mix becomes on smaller systems. Pick the listen mode (7.1, 5.1, stereo, mono) and coefficient set (ITU, loud surrounds, Dolby style, custom); watch the lights for phase collapse, mono loss, clip risk and a dropped LFE. **LFE Guard**: bass management crossover, 120 Hz low-pass, ceiling limiter, polarity, mute, fold-LFE, normalise, output trim. 8 in / 8 out, about 1 ms latency (same in every mode).
1.3: the ANALYSIS panel gives a **verdict** (all clear / worth a look / problems to fix) with one line per issue and **buttons that apply the fix** (Normalise, trim, flip LFE, Fold LFE, Dolby style, lower surrounds). Logic: `DownmixVerdict.h`, test `tests/verdict_test.cpp`.
1.15.0: a Ø toggle under each channel meter inverts that input channel (`polMask`); the verdict names the worst cancelling pair and offers FLIP for just that channel; a fix is checked after 3 s of audio (`FixChecker`: fixed / better / unchanged / worse / new problem, and a failed fix is withdrawn for 5 min); new warnings Centre buried, Left / right imbalance, Surround imbalance.
Engine: `DownmixDsp.h` (namespace `dmx`). Test: `tests/downmix_test.cpp`.

## Loudmark
Loudness meter and auto-matcher (BS.1770-4 / EBU R128, 1/2/6/8 channels). Meters: momentary, short-term, integrated, LRA, true peak. Specs (target / ceiling / tolerance): EBU R128 -23 / -1 / 0.5, ATSC A/85 -24 / -2 / 2, Console/TV game -24 / -1 / 2, Handheld/mobile -16 / -1 / 2, Streaming -14 / -1 / 1, Custom.
- **Meter**: passthrough.
- **Match**: press Measure, play the whole clip or mix, press Stop; one exact gain is applied behind a true-peak limiter. The limiter cannot add loudness, so a target that needs more headroom than the ceiling allows reads under target and fails.
- **Ride**: gain rider (down over 0.8 s, up over 2.2 s, +-12 dB), freezes on silence. The MOMENT. and SHORT columns show the average and max since RESET METERS.
About 3 ms latency. Engine: `LoudmarkDsp.h` (namespace `loudmark`). Test: `tests/loudmark_test.cpp`. 7.1 rears are weighted 1.41 like the sides (strict BS.1770-4 would use 1.0; `setRearSurroundsWeighted(false)`).

## Apothecary - Mix
Mix doctor for game, film and music buses (mono, stereo, 5.1, 7.1, in = out): a verdict with one-press fixes, a surround bus chain, a loudness target (level ride + true-peak limiter) and four one-knob flavours at a matched level. Transparent at defaults. Design, parameters and editor brief: `docs/APOTHECARY.md`. Engine: `ApothecaryDsp.h` (namespace `apo`). Test: `tests/apothecary_test.cpp`.

## Masonry
Early reflections and slapback from room geometry: the part of a space that tells the ear how big it is and where you stand. Free, stereo in, 7.1 (or 5.1, stereo, headphone preview) out, wet engine with Mix, zero latency.
- **ROOM**: a shoebox room (2 to 60 m per side), source and listener positions, a material per surface (Stone, Wood, Plaster, Tapestry, Glass, Flagstone, Vaulted stone, Open air, Carpet, Metal, Earth, Water). Image-source reflections up to order 3 (strongest 64 kept), delay = excess path over the direct sound, level = 1/distance times the material's reflectance, darker with each soft bounce. Each reflection is panned to the speaker it arrives from. The **echogram** (delay against level, coloured by wall) is the main view: hover a stem for its wall, delay and angle, drag a first-order stem to move that wall. Size and Distance macros, Pre-delay, Fade-out, Reflect, Diffuse, Seed (same seed, same room). Room Level (1.28, options menu): 10 dB below the level of earlier versions, which older sessions keep.
- **Moving source**: Still, Line (A to B), Orbit, Figure-8 or Path, with speed and loop; all reflections glide with it. Doppler is off by default (the delay change is slew-limited); on gives the physical pitch shift.
- **SLAPBACK**: one wall, one echo: distance (echo = 2d/343 m/s, so 34.3 m is 200 ms) or a tempo-synced note, repeats, tone (darker each repeat), width (repeats walk round the ring), optional second wall.
**1.7, artistic controls** (neutral by default): **Exaggerate**, **Brightness**, **Giant** (the room sounds up to 10 times bigger). Twelve ready-made rooms for Masonry and Hollow are in `docs/rooms/`.
**Puppeteer** (Masonry 1.29.0, Hollow 1.28.0, Pan71 1.15.0): all three are on the Summoner Link through `SkStandaloneLink.h`, moved once per block. `raw()` is the host's value and `now()` adds what Puppeteer does (audio thread only); the room link, the window and the saved state use `raw()`. Seeds and once-for-a-track settings are left out.
**Room link** (1.11.0: live; rewritten in 1.23.0): the LINKED button shares the room (Distance included) with every Masonry, Hollow and Atlas in the same linked room on the computer (change it in one, the others follow; saved with the session; `SkRoomLink.h`). Its menu unlinks, picks one of eight rooms and turns shared positions off. A saved room is never overwritten: if another room is live when a project opens, its instances move together to a free one.
**Stereo and surround tracks** (1.23.0, OPTIONS): on stereo the dry sound is left alone and the wet goes to headphones (or is folded for speakers); channels 3 and up of a surround track pass as dry, and Hear All Channels feeds them to the room. Before 1.11.0 SAVE ROOM / LOAD ROOM / USE LAST ROOM shared a `.room` text file with Hollow (size, positions, six materials, seed; plus occupancy and openness for Hollow). Saving also writes `LastRoom.room` in the user's Audio Summoner app-data folder.
**Bass Modes** (1.24.0; Hollow 1.23.0 has it too; off by default): the room's resonances below about 200 Hz (`SkRoomModes.h`, test `plugins/standalones/Hollow/tests/modes_test.cpp`). Use it in one of the two when both are on a track. Since Masonry 1.26.0 and Hollow 1.25.0 it is part of presets: four small rooms after Default Room (`modeRooms()`) turn it on, every other preset turns it off.
Engine: `MasonryDsp.h` (namespace `masonry`). Test: `tests/masonry_test.cpp`. Plan axes: x west to east, y north to south (north is the top of the plan, the listener faces north).

## Hollow
The late tail of the same room (wet-only, 2 in / 8 out, free). Decay time per band comes from the room size and the wall materials, not from a dial: a stone vault rings long and bright, a tapestry room dies fast and dark. Four features that a plain reverb does not have:
- **Coupled room**: a second chamber (size 0.05 to 4x the main volume, its own material and decay) joined by a **doorway**; with a bigger, slower chamber the decay has two slopes (fast, then slow).
- **Openings**: **Openness** (doors and windows) shortens the room's decay and fades in an exterior tail (Courtyard, Canyon, Forest, Open air); **Open speed** slews it so automation does not click.
- **Anisotropy**: decay differs along x, y and z, so in a long corridor the tail rings front to back and little side to side (Axis amount blends this in).
- **Occupancy**: people and furniture add absorption.
Also (1.4, cinematic overrides, all neutral by default): **Decay** (x0.25 to x4 on the whole tail), **Brightness** (darker to brighter tail) and **Endless** (decays up to 6x longer, up to 120 s). Also Size, Pre-delay, **Onset** (the tail fades in after Masonry's early reflections), Tail level, low / high decay tilt, LFE send, Mix. The energy-decay-curve display shows the double slope. The eight outputs are decorrelated with velvet noise (correlation under 0.2). Use Masonry for the early reflections and Hollow for the tail, linked. **After Masonry** (1.22.0): turn it on when Hollow follows Masonry on the same track, or the reflections make the tail up to 9 dB too loud; off on a send.
Engine: `HollowDsp.h` (namespace `hollow`); room file: `Common/Source/SummonerKit/SkRoom.h` (`AudioSummonerRoom 1`, `key=value` lines, materials by name). Tests: `tests/hollow_test.cpp`, `tests/room_test.cpp`, `tests/pair_test.cpp` (with Masonry), `tests/link_test.sh` (both real processors).

## Pan71
Places a mono or stereo source on the 7.1 ring by angle and distance. Drag the source on a top-down field; each speaker glows with its live gain. **Spread** goes from a point to the whole ring, **Focus** sticks the sound to the nearest speaker, **Width** sets the L/R spacing of a stereo source. **Distance** adds level roll-off (6 dB per doubling by default), air absorption and optional delay (distance / 343 m/s) with Doppler (off by default: the delay change is slew-limited so a moving source never pitch-shifts). **Motion**: Still, Line, Orbit, Figure-8, Wander (seeded random walk) and Sweep, in degrees per second or locked to the host tempo, with loop, phase and restart. LFE send, Dry/Mix, output trim, headphone preview. Energy is constant at every angle (no holes at or between speakers). Free, zero latency. 1.6: thirteen fly-by presets (cars, bike, jet, helicopter, train, bullet, a creature, a pass through you, tempo-locked; `PanFlyby.h`).
Engine: `PanDsp.h` (namespace `pan71`). Test: `tests/pan_test.cpp`.

## Upmix71 Ambience Bed
Upmix71's second mode (UPMIX / AMBIENCE BED switch): a seeded, drifting, decorrelated 7.1 bed from a mono or stereo ambience. See `BedDsp.h` and `tests/bed_test.cpp`.

## Upmix71 input levels (2.2.0)
In Upmix mode, a 5.1 or quad input keeps its own centre, surrounds and LFE; INPUT CENTRE, IN SURR and IN LFE (100 % = as it is, 0 removes, 200 % = +6 dB) scale them. Check offline with `tools/screenshots` `multitest <inChannels> "<Param name>=<0..1>"`.

## Upmix71 Canopy mode
Upmix71's third mode (UPMIX / AMBIENCE BED / CANOPY): the Canopy plugin's engine (`retired/Canopy/Source/CanopyDsp.h`, `docs/CANOPY.md`; the Canopy plugin itself is retired) behind Upmix71's input, output, limiter, solos and headphone preview. 12 "Canopy: ..." presets.

## Scribe
Free UCS file namer (1.2: iXML metadata, a CHECK tab that lints existing names, category guesses and recents). RENAME mode writes renamed copies of dropped WAVs (never the originals); EXPORT mode records the audio passing through (which is never changed) to a 24-bit WAV with the UCS name. Category search runs over the official list in `SkUcs.h`. Name: `CatID(-UserCategory)_(VendorCategory-)FXName_CreatorID_SourceID(_UserData).wav` (pattern unverified against the spec). Engine: `ScribeName.h` (namespace `scribe`). Test: `tests/scribe_test.cpp`.
