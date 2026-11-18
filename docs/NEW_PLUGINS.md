# Six new Audio Summoner plugins

Beastiary, Siegecraft, Haunt, Incant, Hearth and Weathercaller are VST3 effects
built from Warband's code and laid out like Warband: a live map on the left, and
tabbed slider pages on the right. Each one also has a row of four Grimoire sigil
knobs for its main controls. They open in the Grimoire style until you pick a
style, and the Classic | Grimoire switch is shared with the other plugins as before.

Every plugin has presets, a bypass, a look-ahead limiter at the Ceiling, and a
map you can drag (double-click resets).

## Stereo, binaural, 5.1 and 7.1
All six plugins support every output format. The host decides the format: put the plugin on a stereo, 5.1 or 7.1 track (or bus) and it adapts. The footer badge shows the current format.
- **Stereo**: the original output. It's bit-for-bit identical to the stereo-only version, which was checked sample by sample on every preset.
- **Binaural**: on a stereo output, switch on **Headphones (Binaural)** in the Output tab's *Listening* section. Sources are rendered through 12 virtual speakers (8 around you and 4 above you) with a head model: interaural time difference (up to about 0.67 ms at the side), head shadow, front/back colouring and a height cue. So "behind you" and "overhead" (Brood dragons, Haunt's presence, Siegecraft arrows flying past, rain on the tent roof) actually read as behind or above you on headphones. Use it for headphone listening, not for speakers.
- **5.1 / 7.1**: every source is panned between the nearest pair of speakers at its true angle. Reverb tails spread over all the surround speakers, each with its own decorrelated signal. **LFE Send** feeds a low-passed (100 Hz) mix to the LFE channel. Sources keep the same loudness in every format.
- **Input**: mono, stereo, 5.1 or 7.1. A surround input is folded down for the engines, and Dry and bypass pass the input straight through.
- Headphones and LFE Send aren't part of presets, so changing preset never changes how you're listening.

## Your own presets
Click the preset name and choose **Save as new preset...**. Your presets appear under *Your presets* in the same menu, after the factory ones, and the arrows step through both. **Save over** and **Delete** appear when one of your presets is loaded, and **Show presets folder** opens the folder. Presets are small `.aspreset` files you can copy between computers:
- Windows: `%APPDATA%\Audio Summoner\Presets\<Plugin>`
- macOS: `~/Library/Application Support/Audio Summoner/Presets/<Plugin>`

A user preset also stores the plugin's random seed, so loading it brings back the same creature personalities and random choices. Like factory presets, it leaves Ceiling alone. Sessions remember which user preset was loaded.

## Lock Randomness (repeatable renders)
In the Output tab, under *Listening & rendering*. With it on, the plugin restarts from exactly the same state every time playback starts, so the same passage renders identically every time. Each play, bounce or re-print matches the last, sample for sample. (This was checked in a host for all six plugins.) Notes:
- It's "same start point, same result": starting playback from a different place gives a different (but again repeatable) result from there.
- While locked, Siegecraft stops capturing new hits and Hearth stops learning new voices, so the material can't change between renders. Feed them first, then lock.
- **Reroll / Reseed** picks a new sequence, which then repeats in turn. The seed is saved with the session.
- A padlock shows in the footer while it's on.

## Beastiary — one growl becomes a pack
Warband's voice engine, with creature controls on top.
- **Size**: moves pitch and formants together, from rat swarm (+12 st) to behemoth (−24 st). **Throat** changes the chest and throat resonances without changing pitch.
- **Hunger**: snarl (fast rough flutter), grit and bite. **Breath**: air that follows each creature's loudness. **Wet Mouth**: wet clicks and smacks, more the louder each creature calls.
- **Gutter**: a growl an octave below each creature, made of its own voice (a false-cord death growl that follows your words). **Howl Back**: when you stop, each creature holds your last note and howls it back after its own reaction time, gliding down at its own pitch. **Harmony**: creature sizes Random, or locked to Octaves, Fifths, a Minor chord or Dissonant intervals, so the pack sings as a choir of beasts.
- **Formation**: Circle, Stalk, Flank, Behind, Brood (overhead, with an elevation cue) or Scatter. The pack really moves, and distance gives level, air absorption and time of flight, so you hear true doppler.
- **Follow Input**: when you're loud, the pack closes in and moves faster. The map shows each creature where the engine has it, and its eyes light up as it answers.
- Map: drag up/down for distance, sideways for prowl.
- **1.10, all off by default** (gear pop-up, PACK BEHAVIOUR): **Answer Each Other** (after you stop the creatures answer your last note one after another), **Charge / Flee** (a loud sound pulls the pack in and speeds it up, or sends it away; **Charge Cue** and CHARGE NOW fire a one-shot rush) and **Fly-by** (the pack runs past you with a stronger doppler: Time, Path L to R / R to L / Over you; the Fly-by switch or FLY-BY NOW fires it).

## Siegecraft - a battle you walk through, made of your own sounds
(1.9.0.) **Build From Input** (1.9, on by default, SOUNDS tab): Siegecraft listens to its track and builds its banks from what it hears, live (the kit's `SkForge.h`): hits become Steel (bright inharmonic modes and a clipped hit), Impacts and Drums (pitched down onto a low mode), Hooves (a short knock) and Siege (a slowed boom with a low rumble); voices become Voices (pitched apart), Horns (a buzzing brass tone at the voice's own pitch) and Crowd (layers at other pitches); noise becomes Flight (a swept band and a whistle). Empty slots fill first and the built takes keep being renewed as you play; loaded sounds always come first and are never touched. Built slots show as "from input" on the SOUNDS tab and paler on the map's strip. Off: only loaded sounds play.

**Folder** (1.17): the SOUNDS tab has FOLDER... and RESHUFFLE above the banks. Point it at a folder of your own sounds (or drop the folder on its bar) and each of the nine banks takes what fits it, from the file names, the sub-folder names below the one you chose, and how each sound behaves (a sharp hit, a held tone, a steady bed). Sounds you loaded by hand stay; RESHUFFLE picks others. See VERSIONS.md "point the banks at a folder".

Siegecraft makes **no sounds of its own** (other than what it builds from your input). You load them on the **SOUNDS** tab, in eight banks (22 slots, up to 3 s each, mono): **Steel** (4: sword and shield clashes), **Flight** (2: arrow whistles, shell rushes), **Impacts** (2), **Hooves** (2), **Siege** (2: cannon, trebuchet), **Drums** (3), **Horns** (2) and **Ambience** (5: wind, field tone, distant walla, battle bed). Drop files on a row or a tile, or click a tile. A bank with nothing in it is silent, so Siegecraft is silent until you load something. It opens on the SOUNDS tab while nothing is loaded, and dragging files over the window switches to it. Every play of a sound is varied (**Pitch Spread**, **Variation**: where it starts, how long it lasts, fades, level, tone, a slow wobble).

(2.0.0.) **No voices.** Siegecraft is a tool for foley and ambience, so the Voices bank and Battle Cries are gone (the grunts, screams, commands and roaring riders with them). **Distance Haze** (on THE FIELD card, 80 % by default) makes everything sound further away than it is: the air takes the top off even the near sounds and the occlusion (Warband's) deepens. **Murmur** (THE HOST card) is Warband's murmur: a low, dark, steady bed of your Ambience sounds that plays whatever the fight is doing. **MAJOR: the banks moved (22 slots, no Voices), so sounds saved in an old session are not where the new banks expect them.**
- Four **regiments** stand on the map and act on their own: **Shield Wall** (flurries of your Steel, re-pitched and cut short), **Archers** (the order, then volleys of your Flight sounds stretched over a real arc with doppler, landing as your Impacts), **Cavalry** (a charge of your Hooves and the odd Steel clink that sweeps across the field and closes in, riders roaring, a horn) and **Siege Engines** (your Siege sounds heard after their time of flight, a shell that is a Flight sound slowed right down, and a landing).
- Each regiment has a **Level** (0 = absent), a **Distance** and a **Bearing** (measured from where your route starts). Drag them on the map.
- **Everything travels**: every sound arrives after its own time of flight, is panned live as it and you move, and bends in pitch with its real speed (true doppler).
- **Journey**: you walk a **Route** (Advance, Flank Left, Flank Right) of **Route Length** through the fixed battlefield: automate **Journey**, drag YOU along the dotted route, or set a **Walk Time**.
- **Tide** pushes the whole battle toward you or away from you; **Ebb and Flow** lets the front surge and fall back by itself.
- **Fury** is how fierce the whole battle is, **Swell** lets it rise and fall by itself, **Spread** is how far each regiment spreads out around its place. The RNG never resets, so the battle never repeats exactly. NEW BATTLE reseeds it.
- **The host** (HOST tab): **Battle Cries** (your Voices: grunts in the clashes, screams, the archers' order, riders roaring, war cries, the wounded when the fighting dies down), **Army Roar** (overlapping slices of your Crowd sounds from where the fighting is, swelling with Fury and bursting at the clash), **War Drums** (your Drums: the enemy's drummers behind their lines and yours behind you at the muster; faster and harder with Fury, or **Drums on Tempo**) and **War Horns** (your Horns: call to arms and answer, advance, charge, clash, recall).
- **Battle Flow**: **Waves** (default) gives the battle an arc of **Wave Length** that repeats: muster, clash, melee, falter, lull. **Endless** rages on with Fury and Swell.
- Map: the regiments (with their spread, a pulse when they act, and a ghost showing where the tide has pushed them), you and your route, sparks where blades meet, arrows and shells in flight, hoofbeats, voices, drums and horn calls where they are, siege-fire flashes with the sound wave travelling toward you, the FURY gauge, TIDE readout, the wave's phase and the drums / horns / roar, and your sounds along the bottom (a tile for each slot, coloured by bank).

## Haunt — one sound inside an eerie, living space
- **Space**: Crypt, Cathedral, Cave, Flooded Tunnel (tunnel flutter), Catacombs (clustered passages) or Abyss. Each sets the reflections, the size and the colour of Warband's FDN tail. **Unrest** makes the tail move and breathe.
- **Echoes**: four answers from different walls. Each is re-pitched and re-coloured (**Drift**), and they feed back into each other, so each answer drifts further from the original.
- **Whispers**: a noise-vocoded copy of the input that trails behind you at long delays.
- **Presence**: a pitched-down, breathing shadow of the room's own sound that circles you and sometimes comes close (**Approach**). **Drips** fall somewhere in the dark (off in every preset; turn them up yourself).
- Map: a floor plan for each space. Drag to place the sound. You can see the echo ripples, the whispers, the drips and the presence.

## Incant — a spoken voice becomes a sorcerer's voice
- **Octaves**: Abyss (−2 oct), Deep (−1 oct), Fifth and High (+1 oct), refined from Warband's Giants and Octave Up layers.
- **Ghost**: a detuned, half-whispered double just behind you, thrown wide.
- **Resonance**: a YIN pitch tracker tunes two combs to your voice and its octave, so they sing along with whatever pitch you use.
- **Shimmer**: an FDN tail with a pitch shifter in its feedback (octave, fifth, twelfth or octave down).
- **Power**: a charge that builds while you speak and drains in silence. It pushes the layers, shimmer, drive, brightness and width, and throws **Sparks**. **Character** goes from demonic to angelic.
- Map: your pitch traced around a summoning circle, with a rune for each layer, the charge ring, sparks and rising shimmer. Drag up/down for power.

## Hearth — an ambience bed that sits under your sound
Put it on a dialogue, game or music bus with **Dry** at 100%: your sound passes through untouched and the scene sits underneath it.
- **Follow Input**: while the input is active (above the Voice Gate) the crowd talks, clatters and murmurs less, and fills the pauses back in.
- **Duck**: the whole scene dips up to 14 dB under the input. The dry is never touched.
- **Speech Clear**: carves 1-4 kHz out of the crowd and murmur bed while the input is active, so dialogue stays intelligible.
- **Setting**: Tavern, Village, Camp, Hall (stone, long reverb) or Street (town, walls throw it back).
- **Crowd maker** (CROWD page): up to 64 people. **Voice Mix** runs from low voices (men) to high voices (women, children); **Voice Variety** spreads their pitch; **Crowd Distance** pushes the crowd away (quieter, duller, more room). With Dry at 0 and Duck/Follow/Clear at 0 it renders a crowd on its own, for film and game walla (see the Crowd presets). Output to stereo, binaural, 5.1 or 7.1.
- The rest of the engine is unchanged:
- **Voices**: the input is learned into a 16-second voice memory, and only while someone is actually speaking. Patrons sit at tables and take turns. Each phrase is a re-pitched (sometimes reversed) slice of that memory, so the talk is your voice made unintelligible and many. Learned voices are **saved with the session**.
- **Murmur Bed**: Warband's Murmur engine running on the crowd.
- **Fire**, **Cups & Clatter**, **Footsteps** (on wood, cobbles or dirt depending on the setting) and **Wildlife** (birds by day, crickets and owls by night) are all synthesised.
- **Fire Type**: Hearth, Campfire (big slow pops, hissing steam), Torches (fluttering, whooshing), Bonfire (a roar, collapsing logs, bursts of sparks) or Brazier (iron pings). **FIRE SOUND** loads your own fire recording: its grains become the crackles and a bed under the roar, so it's never the same generated fire.
- **Setting** (Tavern, Village or Camp), **Day / Night** and **Crowd Size**. The time of day also changes who is out.
- Map: drag yourself anywhere in the scene, and every sound is heard from where you stand.

## Weathercaller — wind, rain and storm
- **Synth / Input**: wind made from synthesised noise or from your input. With Input, the input becomes the wind's breath, the raindrops are tiny grains of it and the thunder is it slowed right down.
- **Wind** has gusts that arrive from the **Gust Direction** and sweep past you, a **Howl** through gaps, leaves and grass, and canvas flapping in the tent. **Rain** is made of individual drops plus a dense wash.
- **Thunder** strikes at the **Storm Distance** and **Storm Bearing**. With **Speed of Sound** on, the thunder arrives after the true delay (about 3 s per km), and the map shows the flash and counts down to the thunder. Near strikes crack; far ones only roll. CALL LIGHTNING triggers a strike.
- **Shelter**: Open Field, Forest, Tent, Cave Mouth, Deep Cave or Stone Hall. Warband's distance occlusion is applied to everything outside, and each shelter adds its own sounds (canvas drumming, cave drips, rain on the roof and windows) and its own reverb.
- Map: drag around yourself to turn the gusts, or drag the storm cloud to move the storm.

## Code layout
- `Common/Source/SummonerKit/` holds the shared engine and editor frame:
  - `SkDsp.h`: Warband's grain pitch shifter, FDN reverb, occlusion filters and limiter, plus noise, resonators and envelopes.
  - `SkProcessor.h`: the processor template, including bypass, presets, state and the saving of captured audio.
  - `SkUI.h`: the editor frame, sliders, knobs and map helpers.
  - `SkSpatial.h`: the output formats. Engines mix into a bus of virtual channels; each source is placed by azimuth/elevation and carries its exact stereo gains.
- Each plugin folder has `*Params.h` (parameters and presets), `*Dsp.h` (plain C++ engine), a two-line processor and `*Editor.cpp` (the map).
- `Common/common.cmake` adds `summoner_add_plugin(...)`. Each new `plugin.cmake` calls it.
- `Grimoire.h` gained one optional switch, `GRIMOIRE_DEFAULT_STYLE`. Existing plugins are unchanged.
- CI: `.github/workflows/build-<name>.yml` for each plugin, the same as Warband's (Windows on push; macOS/Linux on demand).
