# Preset audit (2026-12-14)

Every preset table in the repo that is built from `sk::Preset` (65 preset tables, 1,755 presets) was dumped by compiling each `*Params.h` and read by script, then checked against the git history of the parameter tables (full history, since 2026-10-20). **Nothing here was listened to**: the checks find values that are out of range, ride on a default that has since moved, or leave settings unused. Whether a preset sounds right is still your call.

Not covered: Conflagration (63 patches stored as text, `ConflagrationPresets.h`), the Upmix71 presets, and the standalones that have no preset table (Warband, Matterize, Apothecary, Hollow, Masonry, Pan71, QuickSolo71, Scribe, DownmixCheck). The release schedule is not in the repo, so every plugin was included, released or not.

## 1. Fixed in this pass (same sound, no longer lying)

- **Liturgy 1.17.2** "Chaos Daemon": Unison 8 (range 1 to 7), Formant and Shift each set twice. Now Unison 7 and each set once.
- **Reckoner 1.22.3** "Game: Underwater": Low Pass 900 Hz, but the range starts at 2000, so it always ran at 2000. If 900 Hz was meant, the Low Pass range has to go lower (that moves the dial for every preset: your call).
- **Shellshock 2.0.4** "Flatline": Ring Pitch 1000 Hz, range starts at 1500.

## 2. Presets that ride on a default that has moved (the main risk)
A preset only lists what it changes, so when a default moves, every preset that did not set that control changes sound. These are the cases where the preset was last edited before the default moved. "Rode on it" is the number of such presets that do not set the control at all (the sound moved); "set it" is the number that do (unchanged). The changelog says most of these were deliberate (new defaults for the Init sound), so the question for each is whether the old presets should keep their old value (pin it) or take the new one.

| Plugin | Control | Default was | Default now | Rode on it | Set it | Note |
|---|---|---|---|---|---|---|
| Temper | Stream 3 Angle | 35 | 0 | 49 | 1 | |
| Vault | Octave Up Mix | 0 | 100 | 32 | 3 | |
| Masquerade | Mood Intensity | 0 | 100 | 24 | 0 | |
| Siegecraft | Battle Level | 0 | 4 | 19 | 10 | |
| Reaver | Start Offset | 50 | 0 | 14 | 0 | |
| Exorcist | De-plosive | 50 | 75 | 14 | 8 | |
| Penrose | Weave | 0 | 40 | 12 | 4 | |
| Exorcist | Breath Reduce | 10 | 18 | 12 | 10 | |
| Exorcist | De-ess | 40 | 70 | 11 | 11 | |
| Revenant | Look-ahead | 1 | 2 | 10 | 3 | |
| Changeling | Amount | 60 | 80 | 10 | 4 | |
| Temper | Stream 1 Angle | -70 | 0 | 8 | 3 | |
| Penrose | Bell | 35 | 60 | 8 | 8 | |
| Bonecrawl | Battle Sounds | 50 | 0 | 8 | 0 | |
| Changeling | Decay | 40 | 55 | 7 | 7 | |
| Changeling | Attack | 30 | 45 | 7 | 7 | |
| Changeling | Timing | 2 | 4 | 6 | 8 | |
| Changeling | Tone | 4 | 6 | 5 | 9 | |
| Changeling | Stereo | 20 | 35 | 5 | 9 | |
| Changeling | Level | 3 | 4 | 5 | 9 | |
| Sieve | Max Cut | 6 | 10 | 4 | 5 | |
| Penrose | Reach | 6 | 8 | 4 | 12 | |
| Changeling | Pitch | 200 | 350 | 4 | 10 | |
| Penrose | Climb | 7 | 12 | 2 | 14 | |
| Thud | Make Room | 6 | 3 | 1 | 0 | |
| Thud | Level | -6 | 0 | 1 | 0 | |
| Sieve | Clean | 55 | 70 | 1 | 8 | |
| Sanctum | Litany Band Shape | 0 | 1 | 1 | 0 | |
| Sanctum | Binding Makeup | 3.5 | 0 | 1 | 0 | |
| Revenant | Tail Length | 2 | 3.5 | 1 | 12 | |
| Masquerade | Variation | 30 | 60 | 1 | 26 | |
| Lich | Rot | 15 | 6 | 1 | 0 | |
| Lich | Rot | 6 | 0 | 1 | 0 | |
| Lich | Rasp | 30 | 15 | 1 | 0 | |
| Aether | Weight | 50 | 0 | 1 | 18 | |
| Aether | Transient Focus | 70 | 0 | 1 | 18 | |
| Aether | Punch | 40 | 0 | 1 | 18 | |

Worth deciding first (many presets, big step): **Vault** Octave Up Mix 0 to 100 (32 presets; the changelog says the voice is now only on when its fader is up, so these probably sound as before: confirm), **Temper** stream angles 0 (about 49 presets; deliberate: they now sit in front on surround; only matters on 5.1 / 7.1 and Binaural), **Siegecraft** Battle Level 0 to +4 dB (19), **Penrose** Weave 0 to 40 and Bell 35 to 60 (8 to 12), **Changeling** eight defaults raised (4 to 10 each), **Exorcist** De-ess, Breath Reduce, De-plosive all stronger (11 to 14 presets), **Bonecrawl** Battle Sounds 50 to 0 (all 8 presets now have no battle sounds), **Reaver** Position 50 became Start Offset 0 (14 presets: Loop swings now cover the whole path), **Revenant** Look-ahead 1 to 2 (10), **Masquerade** Mood Intensity 0 to 100 (24; before, the mood sliders did nothing, and no preset sets a mood slider).

## 3. Settings no preset uses
Only plugins where under 80 % of the settings appear in at least one preset, leaving out Output / Ceiling / Seed / solo and export controls that are not preset material. Larger gaps first.

- **Gurdy** (5 presets, 11 % of 55 settings used): Lute Tone, Lute Body, Lute Course, Lute Ring, Hurdy-gurdy Tone, Hurdy-gurdy Body, Hurdy-gurdy Rasp, Hurdy-gurdy Buzz, Shawm Tone, Shawm Nasal, Shawm Breath, Shawm Growl, Bagpipe Tone, Bagpipe Nasal ... and 35 more
- **Sanctum** (10 presets, 17 % of 173 settings used): Input, Low Latency, Monitor, Veil In, Litany In, Litany High Freq, Litany Presence Freq, Litany Band Shape, Hush Freq, Hush Amount, Hush Auto, Hush Listen, Binding In, Binding Makeup ... and 126 more
- **Harbinger** (60 presets, 18 % of 245 settings used): File format, Start with host, Noise sweep motion, Noise sweep start angle, Noise sweep end angle, Noise sweep start distance, Noise sweep end distance, Noise sweep width, Shepard rise motion, Shepard rise start angle, Shepard rise end angle, Shepard rise start distance, Shepard rise end distance, Shepard rise width ... and 185 more
- **Puppeteer** (8 presets, 25 % of 102 settings used): Macro 1, Macro 2, Macro 3, Macro 4, Macro 5, Macro 6, Macro 7, Macro 8, LFO 1 Sync, LFO 1 Rate, LFO 1 Phase, LFO 1 Polarity, LFO 2 Phase, LFO 2 Polarity ... and 63 more
- **Slumber** (20 presets, 25 % of 99 settings used): Loop Rec, Loop Source, Loop Position, Whorl Mix, Whorl Delay Range, Whorl Delay Time, Whorl Delay, Whorl Reverb, Whorl Pitch, Whorl Mod, Whorl Texture, Whorl Color, Whorl Motion, Whorl Freeze ... and 59 more
- **Hallmark** (8 presets, 33 % of 6 settings used): Peak, Squash Alarm, Hear Original, Auto Export
- **Wayfarer** (14 presets, 36 % of 25 settings used): Sync, Body, Shoe, Texture, Trigger, Sensitivity, Walk, Step, Width, Length
- **Biome** (10 presets, 39 % of 44 settings used): Layer 5 Category, Layer 6 Category, Layer 1 Level, Layer 2 Level, Layer 3 Level, Layer 4 Level, Layer 5 Level, Layer 6 Level, Layer 5 Density, Layer 6 Density, Layer 2 Range, Layer 4 Range, Layer 5 Range, Layer 6 Range ... and 11 more
- **Forged** (8 presets, 40 % of 35 settings used): Low Cut, Velocity, Volume, Pad 1 Level, Pad 2 Level, Pad 3 Level, Pad 4 Level, Pad 5 Level, Pad 6 Level, Pad 7 Level, Pad 8 Level, Pad 9 Level, Pad 10 Level, Pad 11 Level ... and 7 more
- **Conflux** (70 presets, 44 % of 354 settings used): Void Dark, Decay Purify, Decay Tone, Decay Mode, Decay Bias, Decay Crush, Decay Fold, Many Lag, Many Harmonise, Many Key, Many Scale, Many Detune, Disturbance Sync, Displacement Stages ... and 182 more
- **Whorl** (26 presets, 44 % of 70 settings used): Mix Mode, Color Acts On, Delay Tone, Delay Spread, Reverb Damping, Follow Host Tempo, Free Tempo, LFO 1 Phase, LFO 2 Shape, LFO 2 Rate, LFO 2 Sync, LFO 2 Division, LFO 2 Phase, Env Attack ... and 24 more
- **Starchaser** (10 presets, 45 % of 42 settings used): Loop, Play With Song, Habit 5, Habit 6, Habit 7, Habit 8, Rate 5, Rate 6, Rate 7, Rate 8
- **Masquerade** (27 presets, 46 % of 28 settings used): Live Take, Mode, Pitch Steadiness, Glide, Pitch Tracking, Sibilance, Plosives, Mood Intensity, Calm - Panicked, Healthy - Injured, Fresh - Exhausted, Friendly - Hostile
- **Bramble** (15 presets, 50 % of 24 settings used): Leaf Size, Sensitivity, Rustle, Width
- **GoblinGate** (17 presets, 50 % of 10 settings used): Stop After Silence, Track, Loop
- **Atlas** (50 presets, 52 % of 212 settings used): Room 4 X, Room 4 Y, Room 4 Width, Room 4 Depth, Room 4 Height, Room 4 Walls, Room 4 Floor, Room 4 Ceiling, Door 3, Door 3 X, Door 3 Y, Door 3 Width, Door 3 Open, Door 3 Height ... and 84 more
- **Coven** (22 presets, 56 % of 18 settings used): Group, Link, Sidechain Holds, Max Cut, Keep Loudness, Manual Shift, Make-up
- **SirLongbody** (16 presets, 56 % of 9 settings used): Stop After Silence, Track
- **Failing** (19 presets, 58 % of 19 settings used): Dullness, Flatline, Stages, Mix
- **Congregation** (15 presets, 62 % of 16 settings used): Hush, Follow
- **Herald** (21 presets, 62 % of 16 settings used): Target, Mode, Scan, Delay
- **Leyline** (7 presets, 62 % of 8 settings used): Look-ahead, Hear Original
- **Delve** (11 presets, 63 % of 164 settings used): Location, Threat, Combat Level, Aftermath, One-Shot Level, Width, Place 1 Bed Level, Place 1 Event Level, Place 1 Distance, Place 1 Enemy Level, Place 1 Space, Place 1 Variation, Place 2 Bed Level, Place 2 Event Level ... and 40 more
- **Gnomicide** (12 presets, 64 % of 14 settings used): Smash, Smash Level, Moods Change
- **Lich** (39 presets, 67 % of 66 settings used): Rot Over Time, Sub Octave, Gate, De-Ess, Auto Level, Input, Creature, Squash, Punch, Crunch, Slam, Pitch Tracking, Glue, Beast ... and 6 more
- **Reckoner** (55 presets, 70 % of 174 settings used): Learn Mode, Learn Amount, Node 5 Type, Pair 1 Link, Pair 4 Link, Pair 5 Link, Pair 3 Mode, Pair 5 Mode, All Nodes Mode, All Nodes Gain, All Nodes Dynamic, All Nodes Threshold, Fix Layer, Fix Dynamic ... and 36 more
- **Corruption** (13 presets, 70 % of 10 settings used): 
- **Ouroboros** (17 presets, 70 % of 10 settings used): Pass input
- **Grindstone** (18 presets, 71 % of 14 settings used): Position, Pass input
- **Ono** (17 presets, 71 % of 14 settings used): Source
- **Sieve** (11 presets, 71 % of 14 settings used): 
- **Tongues** (19 presets, 73 % of 11 settings used): 
- **Beastiary** (30 presets, 74 % of 27 settings used): Answer Each Other, Charge / Flee, Fly-by Time, Fly-by Path, Charge Cue, Fly-by
- **Farcall** (37 presets, 74 % of 27 settings used): Doppler, Go, Barrier Body, Make-up
- **Chantry** (60 presets, 74 % of 97 settings used): Freeze, Line 1 Level, Line 2 Level, Line 9 Level, Line 10 Level, Line 11 Level, Line 12 Level, Line 13 Level, Line 14 Level, Line 15 Level, Line 16 Level, Line 9 Pan, Line 10 Pan, Line 11 Pan ... and 9 more
- **Vane** (48 presets, 75 % of 65 settings used): Headphone Preview, Sweep Turns, Fly Loop
- **Revenant** (22 presets, 76 % of 29 settings used): Longest Phrase, Sensitivity, Pause, Voice, Build Level, Blow Level
- **Loot** (39 presets, 78 % of 18 settings used): Trigger, Loot Level
- **Pestilence** (18 presets, 78 % of 18 settings used): 
- **Orbit** (18 presets, 79 % of 14 settings used): Decode LFE
- **Exorcist** (26 presets, 79 % of 19 settings used): Strength

The ones that look most like missed features rather than housekeeping:
- **Gurdy** (5 presets, unreleased): no preset touches an instrument's Tone / Body / voice controls, the Crypt, Well, Consort and Hearth effects, the Kit, Drone Level or Volume. Two presets ("Estampie", "Empty") are the defaults or close to them.
- **Slumber**: no preset uses any of Whorl's 70 controls (shimmer, gated reverb, LFOs, envelope, random and the matrix), although it is a whole card of the window.
- **Wayfarer**: no preset sets Body, Shoe, Texture, Sensitivity, Walk or Step, the surface and shoe controls that make footsteps distinct (36 % used).
- **Masquerade**: no preset sets the four mood sliders, Pitch Steadiness, Glide, Pitch Tracking, Sibilance or Plosives.
- **Lich**: Creature, Beast (Sound, Follow, Shape, Pitch), Mouth, Gate, De-Ess, Squash, Punch, Crunch, Slam, Leveler, Glue and Sub Octave are never set.
- **Sanctum** (10 chain presets, unreleased): 17 % of 173 settings; almost every card's own controls are at their defaults.
- **Forged / Carrion** (8 presets each, unreleased): presets only move the master section (Hall, Texture, Drive, Width, Tone); no preset uses the Pad Level controls or Low Cut / Velocity in Forged.
- **Biome** (10 presets): no Layer Level or Pitch Spread is set; layers 5 and 6 and Bed 2 are never used.
- **Herald**: Mode, Scan and Delay unused. **Hallmark**: Peak, Squash Alarm unused (6 settings, 8 presets).
- **Reckoner**: no preset sets Learn, the per-pair Link / Mode, All Nodes or any of the eight Fix helpers.

## 4. Thin presets
Presets that set three settings or fewer (not counting the first, which is the Init sound): Herald 14, Orbit 17, GoblinGate 16 (of 17), SirLongbody 15 (of 16), Hallmark 7, Leyline 6, Exorcist 9, Fray 7, Temper 8, Corruption 3, Masquerade 0. For the small plugins this is fine (GoblinGate and SirLongbody have 10 and 9 settings); for Herald, Orbit and Exorcist it means most presets are one or two dials.

## 5. Other things to look at
- **Output boosts**: Vessel has 16 presets with Output from +0.3 up to +21 dB ("Level: Even It Out" +21, "Loud: Slam" +16.5, "Tame: Harsh Highs" +16.3); the Output range was widened to +24 on 2026-12-02, so these may be makeup that now overshoots. Vane has three at +10 to +12 dB ("Stereo Envelope Wah", "Telephone Behind", "Band-Pass No LFE"); Lich 4 (up to +7), Harbinger 10 (up to +6; SFX layers), Nimbus "Radio From Afar" +2. Compare with the loudness of the other presets in the same plugin.
- **Duplicate**: Aether "Chipmunk" has the same values as "Octave Up".
- **Off the step**: Farcall "Footsteps Leaving" Speed 1.6 (step 0.5).
- **Freeze left on**: Slumber "Frozen Moment" and "Held Breath", Whorl "Frozen Pad"; the names say so, so probably intended (the rule that freeze is off in every preset is for the consoles).
- **Lich** builds every preset from a base (Rot 0, Dead 0, Rasp 0, Ribcage 35) and then overrides it, so Ribcage and Rasp appear twice by design.
- Short times and small values that looked like a lost scale at first (Castbound Charge Time 0.12, Siegecraft Wall Distance 6, Vault Decay 0.4 s for a closet, Starchaser Spacing 60) are real settings in the low end of log-scaled controls.

## 6. Per plugin
| Plugin | Presets | Settings | Settings used | Avg set per preset | Explicitly at default |
|---|---|---|---|---|---|
| Aether | 23 | 16 | 88 % | 5.0 | 1 |
| Anvil | 53 | 72 | 97 % | 12.9 | 134 |
| Atlas | 50 | 212 | 52 % | 46.0 | 734 |
| Beastiary | 30 | 27 | 74 % | 11.8 | 27 |
| BellOfSilence | 16 | 11 | 82 % | 5.6 | 4 |
| Biome | 10 | 44 | 39 % | 6.7 | 9 |
| Bonecrawl | 8 | 20 | 80 % | 9.0 | 3 |
| Bramble | 15 | 24 | 50 % | 4.5 | 1 |
| Carrion | 8 | 8 | 88 % | 3.8 | 0 |
| Castbound | 28 | 20 | 80 % | 9.9 | 15 |
| Cataclysm | 23 | 25 | 80 % | 7.9 | 10 |
| Changeling | 24 | 20 | 80 % | 7.8 | 16 |
| Chantry | 60 | 97 | 74 % | 8.2 | 34 |
| Conflux | 70 | 354 | 44 % | 21.8 | 270 |
| Congregation | 15 | 16 | 62 % | 5.8 | 5 |
| Corruption | 13 | 10 | 70 % | 4.0 | 1 |
| Coven | 22 | 18 | 56 % | 5.5 | 4 |
| Delve | 11 | 164 | 63 % | 53.3 | 61 |
| Exorcist | 26 | 19 | 79 % | 4.5 | 6 |
| Failing | 19 | 19 | 58 % | 5.1 | 14 |
| Farcall | 37 | 27 | 74 % | 6.4 | 10 |
| Forged | 8 | 35 | 40 % | 5.9 | 0 |
| Fray | 52 | 42 | 95 % | 7.0 | 25 |
| Gnomicide | 12 | 14 | 64 % | 3.8 | 3 |
| GoblinGate | 17 | 10 | 50 % | 1.7 | 2 |
| Grindstone | 18 | 14 | 71 % | 4.0 | 4 |
| Gurdy | 5 | 55 | 11 % | 2.8 | 0 |
| Hallmark | 8 | 6 | 33 % | 1.8 | 7 |
| Harbinger | 60 | 245 | 18 % | 10.4 | 28 |
| Herald | 21 | 16 | 62 % | 2.6 | 3 |
| Horizon | 10 | 13 | 85 % | 8.4 | 0 |
| Leyline | 7 | 8 | 62 % | 2.0 | 2 |
| Lich | 39 | 66 | 67 % | 11.8 | 109 |
| Liturgy | 48 | 42 | 95 % | 18.7 | 77 |
| Loot | 39 | 18 | 78 % | 6.8 | 19 |
| Masquerade | 27 | 28 | 46 % | 10.9 | 51 |
| Nimbus | 65 | 71 | 93 % | 10.3 | 58 |
| Ono | 17 | 14 | 71 % | 4.4 | 4 |
| Orbit | 18 | 14 | 79 % | 2.4 | 5 |
| Ouroboros | 17 | 10 | 70 % | 4.0 | 1 |
| Penrose | 16 | 19 | 84 % | 4.6 | 3 |
| Pestilence | 18 | 18 | 78 % | 9.3 | 27 |
| Prism | 54 | 113 | 89 % | 22.5 | 308 |
| Puppeteer | 8 | 102 | 25 % | 4.6 | 3 |
| Reach | 10 | 9 | 89 % | 6.1 | 5 |
| Reaver | 40 | 34 | 88 % | 6.0 | 12 |
| Reckoner | 55 | 174 | 70 % | 8.2 | 49 |
| Revenant | 22 | 29 | 76 % | 5.2 | 4 |
| Sanctum | 10 | 173 | 17 % | 10.7 | 3 |
| Shellshock | 22 | 21 | 81 % | 5.9 | 9 |
| Siegecraft | 32 | 38 | 84 % | 12.8 | 22 |
| Sieve | 11 | 14 | 71 % | 5.0 | 2 |
| SirLongbody | 16 | 9 | 56 % | 1.7 | 5 |
| Slumber | 20 | 99 | 25 % | 8.9 | 7 |
| Starchaser | 10 | 42 | 45 % | 9.2 | 8 |
| Temper | 50 | 72 | 92 % | 5.3 | 35 |
| Throng | 12 | 12 | 83 % | 6.4 | 4 |
| Thud | 69 | 47 | 87 % | 10.7 | 37 |
| Tongues | 19 | 11 | 73 % | 4.7 | 3 |
| Vane | 48 | 65 | 75 % | 6.5 | 19 |
| Vault | 53 | 47 | 81 % | 8.2 | 15 |
| Vessel | 37 | 40 | 80 % | 6.3 | 12 |
| Warden | 34 | 30 | 97 % | 8.2 | 56 |
| Wayfarer | 14 | 25 | 36 % | 5.2 | 11 |
| Whorl | 26 | 70 | 44 % | 5.4 | 10 |

## Status of the richer presets (2026-12-14)

New presets are appended at the end of each list (existing indices and sounds unchanged) and are unheard first guesses.
Done, in five commits on `claude/fervent-heisenberg-cqrbil`: Wayfarer, Masquerade, Lich, Delve, Forged, Slumber (with Whorl), Biome, Starchaser, Gurdy, Chantry, Reckoner, Exorcist, Herald, Prism, Vault, Beastiary, Revenant, Siegecraft.
By design, not touched: Hallmark (Peak, Squash Alarm and Auto Export are left alone by presets), Forged's Pad Levels (presets change the master section only), Herald's Mode / Scan / Look-ahead, Vessel's structural settings (Bands, Walls, Wall Height, Wall Leak), Exorcist's Listen.
Not done yet: Carrion, Sanctum, Puppeteer, Atlas, Conflux, Harbinger, Vane, Temper, Thud, Fray, Warden, Anvil, Nimbus, Cataclysm, Reaver, Farcall, the thin tables (Orbit, GoblinGate, SirLongbody, Leyline), and the standalones' own tables (Matterize, Warband, Apothecary, Upmix71, Hollow, Pan71, Masonry, DownmixCheck). Matterize already uses every parameter in its 19 presets; Conflagration's 63 starter patches all render (0 failed).

### Update (2026-12-14, later)
The old presets were edited in place, not only added to, across the plugins listed in `VERSIONS.md` under "Old presets enriched" (groups A, B and C, plus Wayfarer, Masquerade and Lich). Settings only were added; no value a preset already set was changed. On the merge with main, Carrion, Forged, Gurdy and Sanctum kept main's preset tables (main had reworked them), so their enrichment was dropped there. Chantry's old presets were not enriched: the edit broke its left / right symmetry test. Lich's Orc: Grunt and Orc: Warlord only gained Mouth (the 3 dB distinctness test). All numbers are unheard first guesses.
