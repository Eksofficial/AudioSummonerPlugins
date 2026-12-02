# Biome (alternative, free, 1.0.0)

An ambience made only of your own sounds, placed in 3D round you. It replaces Legion (the army march): same idea of banks and a folder pick, a different job.

- **Six layers of one-shots.** Each layer has a Category (Birds, Insects, Frogs/Night, Animals, Wind, Water, Rain, Foliage, Footsteps, Creaks, Metal, Voices, Fire, Machines, Bells, Impacts), a Density (a minute), a Range (how far it may be), a Level and a Pitch Spread. It fires at random times (a Poisson process, scaled by Activity) and plays one of its four sounds at a random bearing and distance (more near than far, sometimes up); the farther, the quieter, duller and later (343 m/s), with more room.
- **Two beds.** A long loop under everything (wind, rain, a hum), seamless; with two sounds loaded the left half is one and the right half the other, with one sound the right half is the same sound 37 % round the loop. Width, Level (-48 is off).
- **The place:** Environment (Open Field, Forest, Canyon, Cave, Hall, Swamp, Streets: the size, decay and damping of the reverb), Room, Air, Variation, Height, Activity.
- **Output:** stereo, binaural, 5.1 or 7.1 (`SkSpatial.h`), a look-ahead limiter. Nothing is generated: a layer with no sound is silent.
- **Sounds:** the SOUNDS button opens a folder pick (`SkFolderUI.h`, with the opt-in `targetsFn`: each layer takes what fits the category it is set to; UCS CatIDs are read first; the CatID lists and the keywords are from memory, first guesses) and the slot rows (drop files on a row or a tile). 28 slots of 8 s.
- **The plate** is a simulation: you in the middle, rings at 10, 30, 100 and 250 m, every sounding voice a dot where it is, the layers' markers flashing on the rim, the beds glowing left and right.
- Engine tests: `tests/t_biome.cpp` (13 checks: repeatable by seed, silent with nothing loaded, Activity and Range change the level, 5.1 and 7.1 use the rear channels, finite in every layout, 87 x real time in 7.1). Window drawn on Linux. Not built for a DAW, not heard; every level and curve is a first guess. Not done: tempo, the Summoner Link signals, exports of a seamless loop.
