# Finding the plugins in your DAW

Every plugin declares VST3 categories (the first one is its main folder) and a one-line description. The categories live in each `plugin.cmake` (kit plugins: the third argument of `summoner_add_plugin`, `"A|B"`; standalones: `VST3_CATEGORIES`), the descriptions in `Common/descriptions.cmake`. Change both together.

| Host | What the categories do |
|---|---|
| Cubase / Nuendo | Plug-in browser groups by category. |
| Studio One | Browser can sort by category. |
| Bitwig | Plug-in browser filters by category. |
| REAPER | Text search matches plug-in names only. Merge `docs/reaper-fxtags-audio-summoner.ini` into `reaper-fxtags.ini` (REAPER closed) to file the plugins under REAPER's categories (unverified: test the result). |
| Ableton Live | Ignores VST3 categories. In Live 12, tag the plug-ins yourself (right-click > Tags); the suggested tags are the categories below. |
| Logic Pro | Not supported: Logic needs Audio Units, and the plugins are VST3 only. |

| Plugin | Categories | Description |
|---|---|---|
| Matterize | Distortion, Dynamics | Punch, crunch and sub designer: saturation, transient shaping and low end |
| Warband | Pitch Shift, Spatial | One vocal becomes an army: a spatial choir of shouting, chanting voices |
| Upmix71 | Up-Downmix, Surround, Spatial | Stereo to 7.1 upmixer, with a decorrelated Ambience Bed mode |
| QuickSolo71 | Tools, Surround | 7.1 channel solo utility: listen to any speaker or group |
| Downmix Check | Analyzer, Up-Downmix, Surround | Hear and measure a 7.1 mix folded to 5.1, stereo and mono, with LFE guard |
| Loudmark | Analyzer, Mastering, Dynamics | Loudness meter and matcher (EBU R128, ATSC, game, streaming), true peak |
| Masonry | Reverb, Delay, Spatial | Early reflections and slapback from room geometry, panned in 7.1 |
| Hollow | Reverb, Spatial | Room reverb tail from geometry: coupled rooms, open doors, corridors |
| Pan71 | Spatial, Surround | 7.1 panner by angle and distance, with orbit and fly-by motion |
| Apothecary | Mastering, Dynamics, Analyzer | Mix doctor for game, film and music buses: fixes, spec master, macros, mono to 7.1 |
| Beastiary | Pitch Shift, Modulation | One growl becomes a pack of creatures: size, snarl, breath, howl |
| Siegecraft | Spatial, Generator | A battle you walk through, built from your own sounds |
| Castbound | Generator, Reverb | One sound becomes a whole spell effect, rendered to drag out |
| Gauntlet | Modulation, Delay, Distortion | A chain of four playable effect rites |
| Loot | Generator, Pitch Shift | Any short sound becomes a game loot, coin or level-up jingle |
| Lich | Pitch Shift, Distortion | Undead and monster voice designer: ghoul, wraith, demon, dragon |
| Portal | Spatial, Reverb | 3D panner that carries a sound from our world into another realm |
| Legion | Spatial, Generator | An army on the march around you, built from your own sounds |
| Bonecrawl | Distortion, Modulation | A tiny dungeon crawl where the gear you find is the effect |
| Bramble | Generator | Bush and foliage foley from thousands of tiny leaf contacts |
| Gnomicide | Pitch Shift, Generator | A horde of tiny gnomes made of your sound |
| GoblinGate | Pitch Shift | Tape-style pitch and speed change, then drag the sound back out |
| Mimic | Modulation, Distortion | Open chests: every item you find is an effect on your track |
| SirLongbody | Pitch Shift, Tools | Time stretch any sound without changing its pitch |
| Sieve | EQ, Dynamics | Automatic many-band cleaner: unmuddies, tames harshness, adds punch and presence at the same loudness |
| Leyline | Dynamics, Tools | Voice leveler that listens ahead: set a loudness and every voice is brought to it before it plays; pauses and noise are never lifted |
| Hallmark | Dynamics, Tools | Export guard for the master bus: measures the sound, brings it to the studio standard (peak -1 dBFS, never under its loudness floor) and tells you if it is on standard |
| Behemoth | Distortion, Filter | Sub and octave weight locked to the pitch of any sound, without getting louder |
| Corruption | Distortion, Modulation | Take any sound from clean to cursed in five stages |
| Congregation | Generator, Spatial | A chanting cult in your key, as seamless loops; or drop in a voice and have the cult sing it |
| Farcall | Spatial, Filter, Reverb | Distance, walls, corners and water, a sound that approaches, leaves or passes by with Doppler, and an optional haunted place |
| Grindstone | Pitch Shift, Generator | Scrub through a sound by hand and turn a slice into a drone |
| Ono | Generator | Creature voices for games: pick a creature and a sound, get takes |
| Tongues | Pitch Shift, Generator | Your voice re-spoken in an invented fantasy language |
| Ouroboros | Tools, Generator | Seamless loops from any sound |
| Penrose | Pitch Shift, Modulation | Make any sound rise or fall forever, like a Shepard tone |
| Changeling | Fx, Modulation | Repetition killer for game audio: every hit of a repeated one-shot comes out slightly different |
| Wayfarer | Generator | Footstep generator for games and film: surfaces, footwear and gaits, walking by itself or triggered by your track |
| Quarrel | Generator | Projectile flyby and impact designer: arrows, bolts, bullets, axes, spells and fireballs with Doppler, pan, crack and a hit |
| Plate | Generator | Armour, cloth and gear foley generator: plate, mail, leather, coins, chains and keys moving, made from small events |
| Undercroft | Fx, Spatial, Reverb | A cult catacomb that should be empty: dim halls, unseen footsteps, doors and chanting, and a slip into another chamber |
| Bell of Silence | Fx, Dynamics | A hush for whoever wears it: footsteps, cloth and steel are swallowed before they are heard, with a muffled bell that closes the silence over everything |
| Aeolus | Fx, EQ, Dynamics | A ten-band frequency shaper with two curves, Calm and Gale: the EQ morphs between them with how loud the sound is, so a quiet passage and a loud one get different tone |
| Rift | Fx, Spatial | A stereo width tool on a drawn curve: width per frequency (keep the bass mono, open the highs), an Anchor that keeps the middle still, a Conjure mode that makes width from a mono sound, a Ward that keeps the mono fold-down safe, and a phase scope |
| Shroom | Fx, EQ, Dynamics | An EQ, a compressor and a transient shaper woven into one grid: eight bands by the three phases of a hit (attack, body, tail), each cell with a gain and a squeeze that compresses or expands against the band's own level |
| Fracture | Fx | An impact sound that remembers every hit: each hit damages a grid on the object, and the damage shows in the sound as holes in the spectrum, a sour detuned copy, a duller shorter ring, a rattle and fragments of its own tail, until a hit makes it collapse; exports the same hit from whole to shattered |
| Tumbler | Fx | A mechanism made of your own recordings that remembers how it was operated: pins, wheels, stages, seals or gears are set one at a time, with slips, jams, wear and an overwind, an automatic sequencer that works it by itself, and the whole sequence exported |
| Dwindling | Fx | A signal or a machine losing power: a radio that loses its signal or a machine that wears out, on a health you set or a course it runs by itself; noise, dropouts, grit, a sagging pitch, a scar that stays and a flatline; exports the same sound from clean to dead and the whole course |
| Conflagration | Fx, Modulation | A patch rack: draw fuses between sources, modulators, sequencers and effects (a Morse-code sequencer, a candle that burns down, a Lorenz butterfly, an endless stair, echo, reverb, pitch) and automate any dial through sixteen host Slots |
| Gallows | Fx, Modulation | Tension and release: your sound builds (the filter closes, the pitch sags, a pulse quickens), holds its breath in a hush, then the blow lands with a sub drop and a dark aftermath; renders the full take, the build only and the blow only |
| Vane | Fx, Filter | A surround filter: Conflagration's Filter (OTA, Ladder, Comb and Formant; low-pass, high-pass, band-pass and notch) on every channel of the track, each speaker with its own cutoff. Dark behind you, tilted to one side, or an Orbit: a bright spot that travels round the room, free or with the song. Drag a speaker's dot on the room screen; with Orbit Sync on, the Orbit Rate dial becomes the length of one turn. Mono, stereo, 5.1 and 7.1; 24 presets. |
| Chantry | Fx, Modulation | Chorus, flanger, comb filter, choir and reverb on one axis. Density runs a bank of one to sixteen modulated delay lines from a flanger through a chorus, a resonant comb and a choir of six singing lines to a reverb of sixteen mixed together, as a smooth morph. Tune snaps the lines to the notes of a scale, so a comb becomes a pipe, the choir a chord and the room a reverb that rings in a key. Spread places the lines round a stereo or surround room; drag a line's bar to give it its own level and pan; Freeze holds them as a pad. Tempo sync, pre-delay, low and high cut on the wet sound, and a duck. 24 presets. |
| Chisel | Fx, EQ | An EQ and a compressor built for sound design. Six EQ nodes, each with its own dials and its own type (bell, low or high shelf, notch, low cut, high cut: click the chosen node to change it) and its own MOVES key (fixed, moving with loudness, or chasing a peak that changes pitch), a Loud EQ (a second curve the EQ slides to when the sound gets loud), plus a high-pass and a low-pass, and the whole EQ able to work on the Mid or the Side only. A compressor whose Character runs from listening to the input to listening to its own output, with a sidechain high-pass, a knee, parallel mix and auto makeup, before or after the EQ. Carve turns this track down in the bands another instance on the computer is using. Learn: press LEARN, play a sound, press APPLY and the nodes and the compressor are placed for it (Fix evens out what is off in it, Copy gives its character to other sounds), with UNDO. 17 presets. |
| Nimbus | Fx, Delay | A real-time granular processor with a built-in reverb, after Clouds and Beads. Four modes (Granular, Stretch, Looping Delay, Spectral), Freeze, Trigger, a lush reverb. |
| Anvil | Fx, Dynamics | A multiband transient shaper with a saturator in every band. Attack and Sustain per band without a threshold, four saturators, Hit Sat, stereo Linked / Dual / Mid-Side, 5.1 and 7.1. |
| Throng | Fx | Any voice becomes a choir, a chant or a crowd. Up to sixteen people, each with a timing, a drifting tuning, a size of voice, a breath and a place of their own; a de-esser and plosive softener before the copies, a group that stays as loud as the voice, harmony by fixed intervals (octaves, fifths, major, minor) that works on speech, a hall, a chapel or open air, and 5.1 / 7.1 placement all round you |
| Sanctum | Fx, Tools | A mixing rack: eight 500-series bays in one lunchbox (filter, EQ, de-esser, compressor, saturator, reverb in a parallel lane, loudness target), chain presets by asset type, one Delta and Match for the whole chain. 0.1 is the window only: the sound passes through |
| Gurdy | Instrument, Synth | A medieval groovebox where every sound is synthesized: eight instruments locked to a key and mode, a drone, twelve drums and foley sounds, held punch-in effects and a 16-step pattern that follows the host |
| Colosseum | Instrument, Sampler | An action maker for game sound: choose an action, drop your own files into containers, and it performs the whole sequence with the hit on the frame you name, new every time; exports variations |
| Hailstone | Fx, Delay | A delay of 16 separate echoes for ricochets, debris and spell trails: draw each one's time, level, pitch, filter and place, throw a stone over ground you draw and hear every landing, break the echoes into pieces, or take the rhythm of a recording. Mono to 7.1 and binaural, exports variations |
| Forged | Instrument, Synth | Cinematic hits, swings, braams and risers from physical models (colliding objects, air, lip-driven brass): sixteen pads of up to four layers, a drive into a short metallic texture delay, a hall, stereo / 5.1 / 7.1 |
| Pestilence | Instrument, Synth | Swarms round the listener, all synthesized: up to four hundred rats, flies, locusts, beetles, spiders, bats, maggots or moths, six behaviours, actions on MIDI notes, stereo / binaural / 5.1 / 7.1, loops and ladders exported as WAV |
| Carrion | Instrument, Synth | Creature bodies in motion from physical models (wings, claws, scales, chitin, bone, flesh): sixteen pads of up to four layers, held loops, fly-bys and orbits, a Hall, stereo / 5.1 / 7.1, variations and ladders exported as WAV |
| Blinkstep | Modulation, Spatial | Playback buffer that fails, for hacking, broken robots and corrupted interfaces: one Damage dial goes from a rare glitch to total collapse as your sound skips like a scratched disc, drags like tape, drops data and decodes wrongly, in time with the song, on hits or on MIDI notes; every jump can be thrown round the listener (stereo, 5.1, 7.1), a seed repeats a glitch, and it renders game takes (seeds, a Damage ladder, loops) from a dropped sound |
| Crema | Dynamics | Three-band upward and downward compression, the loud-and-close sound, with a Pull that blends it into your sound, a Pull a Shot button for a moment of full crema, and level match so Pull changes the texture, not the level |
| Trim | Tools, Analyzer | A small utility with no latency: input gain from silence to +24 dB with a fine trim and a gliding fader, auto-gain that holds the loudness, a polarity flip and nudge for every channel up to 7.1, mid/side encode and decode with gain, width, mute, solo and mono bass, meters with phase correlation, and a one-click mono and Lt/Rt check |
| Effigy | Fx | Perform a sound with your mouth and hear it in steel, stone, flesh, fire or your own samples: plosives strike, breath moves, a pitched voice grinds and growls; variations exported as files |
| Gradient | Fx | Two to five sounds in order of intensity become phase-locked, levelled loops of one exact length that crossfade in Wwise or FMOD without beating or dips; makes the missing steps between them, with notes to rebuild the blend |
| Tank | Fx, Reverb | Spring reverb you can kick, stretch, overheat and break: one to six dispersive springs that chirp (lasers, thunder, metal doors, horror), howl, sag and snap; places the springs round the listener (stereo, 5.1, 7.1), takes MIDI kicks and exports game variations |
| Forsaken | Fx | Cut a sound at any moment and give it a deliberate ending made from its own last instant: spells, reloads, charges and engines cancelled halfway, live or as files that line up with the source |
| Scour | Restoration, Filter | Extreme restoration and removal: denoise, de-reverb, de-click, de-ess and crackle and hum, each able to cut past the clean point, to keep only what it removed, or to send it back at its own level or out on channels 3 and 4; a Morph from the original to the removed and a choice of chain order |
| Ashes | Instrument, Synth | A resynth in the spirit of Harmor: drop two sounds and play them from MIDI, rebuilt as partials and noise (Gilded, words stay clear), resonators (Tapestry), a vocoder (Voice) or wavetables (Pages); Blend morphs one into the other, paint on the pages to cut or raise parts of the sound |
| Ashes FX | Delay, Spatial, Pitch Shift | A spectral echo: it takes snapshots of the sound, plays each back as up to 33 tones, smears one into the next and sends them round an echo whose repeats remember fewer tones each time, until a ghost of the chord is left. Snapshots run free, on the tempo or on the hits; freeze one, warp its tones apart, or send MIDI to tune it to held notes or play it like an instrument. Shares its engine and setups with Ashes. |
| Deadfall | Instrument, Drum, Synth | A weight on a spring struck by a hammer: tuned kicks, 808 lines, bells and impacts from one modelled machine, with magnets that brake it, make it growl or drop it on the beat, stereo / 5.1 / 7.1, takes dragged out as WAV |
| Caltrop | Instrument, Drum, Synth | Snares, hi-hats, rolls and shakers from one modelled machine: something to strike, loose things on it and a lid that opens and shuts while it rings, with a step sequencer, stereo / 5.1 / 7.1, takes dragged out as WAV |
| Springald | Instrument, Synth | Bass lines, chord stabs and plucks from a bolt thrower with four strings: six kinds of string, ten chords, a note that lasts as long as its bolt flies and stops dead where it lands, and a target that is a step sequencer with a note for each step, stereo / 5.1 / 7.1, loops and takes dragged out as WAV |
| Testudo | Instrument, Drum, Synth | Claps, toms and cymbals from a wall of five shields struck by one to twelve hands, as a crowd or in order, with six kinds of wall and a roof that falls shut and cuts everything off, a step sequencer with a shield on each step, stereo / 5.1 / 7.1, takes dragged out as WAV |
| Prism | Fx, Delay | A four-line delay that can also be a crystallizer: Single, Ping Pong, Cascade and Adrift topologies, Fade, Doppler, Shimmer and De-Shimmer modes, reversed grains and a pitch that steps with every repeat, tempo sync, a duck and a freeze, and high pass, low pass, saturation, distortion, bit crush and a smear that work only on the echoes. Every line has its own row of settings (time, feedback, pitch, reverse and the echo effects) |
| Starchaser | Fx | An ambience bed built from your own one-shots, scattered over a day: eight sounds, each with a habit (dawn, midday, dusk, night), a rate, a level, a random pitch, place and distance, flurries, and a night sky you can place stars on; the bed loops without a seam and is exported as files |
| Horizon | Fx, Modulation | A sound falls into a black hole: time dilates so the sound slows for ever without quite stopping (its pitch falling or held), the highs close, echoes bend and ring on after the horizon, a disc of grains orbits and the sound erodes; renders the full take, the fall only and the last echo only |
| Reach | Fx | A voice reaches for a machine: one dial runs from your plain voice to a machine that hears it as pixels (bands, held frames, a few colours) and speaks them on a pitch of its own, with a spark where the gap is smallest; exports the voice at several settings and a sweep from voice to machine |
| Orbit | Fx, Spatial | First-order ambisonics for game and film mixes: encode the speakers of a quad, 5.1 or 7.1 track, place one sound as an object, turn the whole scene, and decode to speakers, headphones or a stereo pair |
| Temper | Filter | A spectral splitter: Transient, Freq, Loud and Harmonic Split, with a gain, pan, mute and solo for each stream and each stream exportable as a file |
| Conflux | Fx, Modulation, Delay, Reverb, Distortion | A modular ritual of nineteen occult effects on a radial ring: reverb, ageing echoes, decay, a choir, tape stops, stutters, bells, shimmer and more, linked by Omens, Bindings and Sigils, with tempo sync and a seeded Divination |
| Vessel | EQ, Dynamics, Distortion | An EQ, a compressor and a transient shaper in one vessel of liquid: the sound fills or drains the spectrum, three zones squash, shape and push loudness, with clipping, sizzle and a storm macro |
| Exorcist | Restoration, Dynamics, EQ | Recorded-voice cleanup for game and film VO: finds hum, hiss, mouth clicks, breaths, harsh S, plosives and room, removes them gently, and says in plain words what is still there, with a fix button for each |
| Herald | Dynamics, Tools | A dialogue rider for game and film voice-over: levels each line of a recording the way an editor sets clip gain, measures speech only, never lifts pauses, keeps a shout louder than a whisper, and tells you in plain words which lines are still off |
| Masquerade | Pitch Shift, Tools | A Voice tool for game NPCs: one voice actor becomes many background and minor characters, with pitch and vocal tract moved apart, speaking rate, breath, tone and wobble, rendered as up to 16 seeded variant takes to drag out or applied live (not for hero close-ups), with a plain verdict and a fix button for each note |
| Reaver | Spatial, Modulation | Your own sound thrown past you: a melee swing designer (an effect, it generates nothing) with a bendable path, true Doppler, kinetic weight and edge, and a clean gap before the hit |
| Augur | Fx | Room-tone filler for dialogue edits: learns the quiet sound of a room and fills the gaps between lines to match, leaving the voice alone |
| Canopy | Spatial, Surround | A live stereo or quad to 5.1 / 7.1 upmixer for film and games: the centre of the mix to the centre speaker, the room and the wide ambience behind you, a room built for the surrounds, hits kept in front, and the LFE from the low end |
| Puppeteer | Fx, Tools | Modulates the other Audio Summoner plugins: 8 macros, 4 LFOs, 2 step sequencers, a follower, a hit envelope, randoms, chaos, math and the linked plugins' own signals, threaded to any parameter of any linked plugin on any track |
| Atlas | Spatial, Reverb | A scene of rooms, doors and sound sources with a listener who walks a timed path, rendered like a game engine: distance, doors that open and close, sound through walls, the reverb of every room at its physical level, outdoor echoes, mono to 7.1 |
| Cataclysm | Fx, Distortion | A low end and weight effect for any sound: it makes a sub an octave below the sound (an octave divider that follows its pitch and level), harmonics of the lows that the ear hears as bass even on small speakers, a body boost, the punch of the hit and a tight, warm low bus, plus an optional drop on hits; everything is made from the sound's own low end and nothing above the low band is touched |
| Slumber | Delay, Reverb | An ambience bed from any sound: a soft drone, a 5 s looper, a filter and resonator, a Tape / BBD / Digital echo, a big soft fog, and Freeze to hold it all |
| Leviathan | Filter, Reverb, Modulation | One sound below the surface: your signal goes under water, whales sing it back, a sonar rings it, and a creature in the dark answers it |
| Revenant | Reverb, Modulation | A reversed-reverb swell before every phrase, made from the phrase itself (look-ahead, works in playback and bounce), pitch-able and with a file render |
| Aether | Pitch Shift, Tools | A live pitch and formant shifter that keeps sounds clean: tracked partials, kept hits, an untouched top end, a steady stereo image |
| Coven | Mastering, EQ, Analyzer | A layer-stack coordinator for sound-effect layering: put one on every layer track of one effect (Impact, Body, Tail, Air, Sub, Texture) and one optional Master on the bus, and the layers find each other (same host process or a sidechain) and keep the stack clean: spectral carving where layers pile up, low-end ownership, time alignment, polarity, a Weight balance, a plain verdict with fix buttons, and a bounce of the whole stack to drag out. |
| Liturgy | Fx, Modulation | A deep, cold machine voice intoned on a root note: vocoder, invented machine speech, choir, glitch and metal |
| Conjure | Synth (Instrument) | Sound-effects instrument for game audio: layered one-shots and loops with seeded variation, RTPC lanes, switches and batch render |


## Browser names
Every plugin is listed as `Name - Category` (for example `Lich - Pitch`). The names are in `Common/names.cmake`; change a line there to rename one. The `.vst3` file names and the plugin ids are unchanged. In REAPER, projects that already used a plugin may need it re-pointed once after a rescan.
