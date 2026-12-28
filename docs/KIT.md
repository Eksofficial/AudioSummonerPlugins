# The Summoner Kit in one page

`Common/Source/SummonerKit` (header-only). A plugin is a Traits struct, a
plain-C++ engine (`Dsp`) and an editor; `SkProcessor<Traits>` does the rest.

## Files
| File | What it is |
|---|---|
| `SkParams.h` | `ParamInfo` (`cont`, `toggle`, `choice`; optional trailing `automatable = false` hides a parameter from host automation but keeps it saved and in presets), `Preset` (only the values it changes). |
| `SkProcessor.h` | `SkProcessor<T>`: parameters, presets and user presets, bypass, latency, Lock Randomness, undo, licensing nag, state saving, events and commands to the engine, the engine's View for the UI, memory slots. |
| `SkDsp.h` | DSP blocks: `Rng`, `Biquad`, `Lp1`, `Env`, `Ring`, `Allpass`, `Shifter` (grain pitch), `Yin` (pitch tracker), `Resonator`, `Pink`, `Brown`, `Drift`, `Fdn8` (reverb), `Occluder`, `Limiter` (`prepare`: 1.5 ms look-ahead; `prepareBassSafe`: 8 ms, true peak, slow release, for bass-heavy sound), `resampleSinc`. |
| `SkShout.h` | Opt-in `Shout`: one synthetic human shout (roar, grunt, scream, chant, moan, command, howl) from a glottal saw and four formants; `polyBlep`. Nothing uses it now (Siegecraft and Legion play your own sounds). |
| `SkCardFx.h` | Opt-in card effects for wide-Hand editors (`Editor::enableCardFx`, `withFxSwitch` for the gear pop-up): stone grit, a finish per card (gilt, prism, spectral, void, moonsilver), pops on control changes and preset loads, a level-lit plate fog, carved stone knobs and sliders while on; a FULL / CALM / OFF switch with a TEXTURE row for wide and Grand Hand windows (ossuary bone or obsidian; a Rite is always stone) and an EMBERS row (`sk::fx::Extras`: a short burst on a sudden loud moment, with the controls cut out), kept in `AudioSummoner/card-effects.txt`, off by default. Finishes use Calm's strength in Full too and pop rarely; the card layer runs at 10 frames a second at rest. Rite windows opt in with `sk::rite::Editor::enableCardFx()` (the switch goes in the drawer; a Rite keeps its own dials, the stone goes behind them), or with `enableCardFx (mode, extras)` for a fixed look (no switch or rows; `sk::fx::fixLook`; its embers time the detector in seconds and rise where the dials hide them least: `Extras::steady`). Beastiary (the switch) and Aether (always Calm with embers). To revert a plugin, delete its one `enableCardFx` line; the branch `pre-card-fx` is the repo before card effects. |
| `SkBank.h` | Opt-in `ui::SoundBank<Proc>`: a page component showing an engine's memory slots grouped into banks; click a tile or drop files to load, click to replace or clear; drop files on a tile or a row. Optional `BankDef::tileNames` labels a bank's empty tiles (Legion's Beds); optional `setForged()` shows slots built from the input (SkForge) as "from input". `memoryEmpty()` says whether anything is loaded. Names are saved in the state tree (`bankName<slot>`). Siegecraft, Legion. |
| `SkUcs.h` | The official UCS v8.2.1 list (753 CatIDs: CatID, Category, SubCategory) as a sorted table with `sk::ucs::find (id)` (ignores case). Used by `SkFolder.h`'s `parseUcs`. |
| `SkFolder.h` / `SkFolderUI.h` | Opt-in "point the banks at a folder". `SkFolder.h` (plain C++): `analyze` (a sound -> `Features`), `Category` / `Target` (a bank's keywords, words to avoid, feature ranges; `Prof()` builds a profile), `score`, `assign` (best fits into free slots; a seed shuffles the near-best, the same seed repeats), `summary`. `SkFolderUI.h` (JUCE): `sk::ui::FolderPicker<Proc>`, a bar with FOLDER... and RESHUFFLE that scans on a background thread and loads the picks (`sk::render::setMemorySlots`); slots loaded by hand (a `bankName` without `bankFolder`) are kept. Siegecraft, Legion. Test: `tests/folder_test.cpp`. |
| `SkVary.h` | Opt-in `Vary`: roll the pitch (golden-ratio spread), start, length, fades, level, tone and wobble of each play of a sampled sound (ONO's take system, for your own sounds). Siegecraft, Legion. |
| `SkForge.h` | Opt-in `Forge`: builds an engine's banks from its input, live: an 8 s ring cut into hits / voices / textures, a recipe per bank (step, jingle, steel, thump, voice, horn, flight, hoof, boom, crowd, clank, fire, murmur, beast, air), forged into empty memory slots (meta flag 2) at 3x real time with no threads or allocation; never touches loaded (flag 1) or playing slots. Legion, Siegecraft. |
| `SkSpatial.h` | Output: stereo, binaural, 5.1, 7.1. Engines mix into a `Bus` with `Pan`s from `Spatial::place / placePan / bed / reverb`, then `render` (L R C LFE Ls Rs Lsr Rsr). `BinObj` for near-field sources. |
| `SkSlotPrep.h` | Opt-in (Siegecraft, Legion): checks the sounds in memory slots one at a time (DC offset, 1.5 ms end fades, silent head and tail, loudness, clipping and quiet warnings) and matches each bank's sounds to its median loudness. |
| `SkUI.h` | Big-plugin editor: `skc` colours and fonts, Grimoire style (Classic exists only in the standalones; kit plugins build with `GRIMOIRE_NO_CLASSIC`), `Editor` (frame 0 = war table, 1 = Codex with `book` ribbon, 2 = the Hand: the Codex with every heading drawn as a card; 3 = the wide Hand: a wide plate (the map, 860 x 212) with a row of cards under it, each with a numeral, a picture (`wideCard (page, name, subtitle, art)`), a dial (`dial()`), stacked rows and its name along the foot; `plate()` places option lists and captions on the plate (they are children of the map, so the rectangle is in the map's own coordinates; a blown-up map hides them), `setTightRows()` (rows 30 px apart instead of 33: a card then holds a dial and three rows, or six rows), `hideTabStrip()` (several pages without the tab strip: the plugin switches them from the plate with `selectTab()`; Legion's two Hands), `ChoiceGrid::setListStyle` draws a choice as a list; `bookNo` 1 to 4 sets the book's tone, wax, ribbon end, corners, card shape and pip), `MapBase`, `Row`, `ToggleRow`, `ChoiceGrid`, `Knob`, `TextButton`, `custom()` panels, `Emblem`s, `makeEditor`. Opt-in text hook `skc::translate` / `skc::tr()`: a plugin that sets it has labels, choices, units, headings, tabs, buttons and preset names passed through it at paint time (Inferno: Classic = Italian, Grimoire = English); null by default, so nothing else changes. |
| `SkRite.h` | Cantrips II ("Rites"; `settingsPage()` opts in to a second drawer page): a vector window with a ritual circle: `Stage` (the circle scene, you draw it), `Node` (a sigil dial standing on the ring), `RiteButton`, `Chip` (presets), `Row` / `ToggleRow` (drawer; `Row::valueFn` opt-in value text), `DragSet` (drag one or several rendered files out), `Editor`, smooth-scaling `Window`, `pal()`. For a window that lays itself out (Loot 3.0.0), opt-in: `Spec::keyR` (where ENTER KEY stands), `gearTip`, `trackOnly` (settings rows answer only on their track) and `Stage::wantsRepaint()` (false = rest while nothing moves). |
| `SkRiteWide.h` | Opt-in **wide Rite**, the shared 880 x 640 layout for a plugin that has outgrown the ring (Loot, Crema, Farcall, Wayfarer, Bramble, Starchaser, Revenant): what shapes everything across the top, the picture on the left, plates of controls on the right, buttons under them, undo in the header, only set-once things in the gear. `wide::spec`, `plate`, `Level`, `Segments`, `Arrow`, `ParamUndo`; the map is at the top of the file. |
| `SkRite2.h` | Opt-in "Rite 2.0" (Trim, Scour): a compact 560 x 660 Rite: the family header, a screen the plugin draws (a Stage) with three `Cell`s down each side (drag, on / off, menu or action; `valueFn`, `subFn`, `litFn`, `menuFn` hooks; `bind` to another setting at any time), three of the Rite's own dials (`knob (slot, ...)`, a `sk::rite::Node`; the middle one 1.45 times larger; calling it again puts a new dial in the slot; `knobGrey`), `Segments` and `Pill`s, one or two of the Rite's setting rows at the foot (`footRow`, a `sk::rite::Row`), the drawer (`setting`, `settingsPage`, `openSettingsPage`) and the about page. `slate()` sets the greys with an accent; `drawIcon` has the small pictures. Reuses `SkRite.h`'s palette, chip, rows and `Window`. |
| `SkRiteSound.h` | Opt-in helpers for rites that keep a sound of their own: `SoundBox` (load, forget, thumbnail, version) and `TakeSet` (a background render of a set of files that follows the sound and the settings; keep-or-delete on close). Grindstone, Ouroboros, Farcall. |
| `SkCutSpot.h` | Opt-in, plain C++: `sk::CutSpot`, where a sound is best cut: a mark every 2 ms from what came before it, `choose (look, early)` for the best of the last moments, `anchor()` lays the grid on the host's timeline. Forsaken's look-ahead (`docs/FORSAKEN.md`). |
| `SkSigil.h` | Plain C++: a name becomes a pattern on a ring of 12 nodes (`sk::sigil::fromName`, `nodeAt`), the same every time. Matterize draws it in its preset bar and menu (`drawSigil`, `sigilIcon` in `MatterizeUI.h`). Test: `tests/sigil_test.cpp`. |
| `SkUI.h` map expand | Opt-in: a `MapBase` calls `enableExpand()` for a button that blows it up to fill the wide Hand editor (`isExpanded()`, `expandSpot()`; the Editor lays it out with `mapBoundsFor`). Used by Legion and Siegecraft (they hide most of their writing until the map is expanded). |
| `SkSlam.h` | Opt-in `sk::Slam`, plain C++: a Matterize-style slam stage for a stereo signal (three-band squash, punch, crunch, a push into the ceiling). `set (squash, punch, crunch, slam)` (0..1), `process (l, r)` per sample; with all four at 0 it is skipped exactly. Used by Behemoth and Lich. |
| `SkCard.h` | Opt-in, JUCE: the "old black card" look: `sk::card::makeCard (w, h, bg, gold)` (grain, smudges, a worn gold border with beads, corner curls and diamonds, at 2x) and `sk::card::stipple (w, h, dots)` (a plain-C++ list of dots to a verdigris stipple image). Temper uses it (and the opt-in `Node::labelFn` / `valueFn` hooks of SkRite.h, a dial whose name and value text change with another setting); Bell of Silence has its own copy of the same drawing. |
| `SkOutputStrip.h` | Opt-in, JUCE: `sk::ui::OutputStrip (proc, ceilingParam, limiterGainFn)`: an optional Ceiling slider row, a peak meter of what the plugin sends out (60 dB bar, falls 20 dB a second, the number beside it) and a light for a limiter that is taking level off. Reads the processor's own output envelope (`getOutputEnv`), so an engine needs no change; put it on a plate or card (22 px high). Test: `tools/kit-verify/kit_test.cpp`. |
| `SkMeter.h` | Opt-in, plain C++: `sk::LoudMeter`, a stereo K-weighted loudness meter (momentary 400 ms and short-term 3 s, LUFS) with the 3 s sample peak and the crest factor (that peak minus the RMS). Temper and Aeolus show it in the footer. Test: `tests/meter_test.cpp`. |
| `SkAB.h` | Opt-in, JUCE: `sk::ABSlots`, A/B snapshots of every parameter (two slots saved with the session; the first visit to an empty slot copies what you have). Temper and Aeolus (A / B pills on the card). |
| `SkSigilUI.h` | JUCE side of the sigils: `sk::sigilui::draw` (a name's sigil in a square), `icon`, `menuItem` (a preset menu entry with its sigil). Every preset bar uses it (kit, Rite, Cantrip, Conjure, Conflux, Warband, the Fab bar of Upmix71/Masonry/Hollow/Pan71/Loudmark/DownmixCheck); Matterize keeps its own copy. |
| `SkInk.h` | Opt-in animated look (ink explosions, Lorenz attractor, marbled backdrop, gold HUD text): plain-C++ core (`Lorenz`, `Bloom`, `Marble`, `Particles`) plus `drawBloom` / `drawLorenz` / `drawMarble` / `drawHudText`, `Palette`, and the `Backdrop` component. Gauntlet draws with it; see Ink below. |
| `SkShepard.h` | Opt-in, plain C++: the maths of an endless rise (Shepard tone). `shep::layout` (voices one octave apart, bell levels, constant power), `phaseOf` (up / down / ping-pong), `LoopRender` (offline, circular: a loop with an exactly periodic climb), `Svf` (band-pass for the sweeping version). Penrose, Grindstone (Stairs), Ouroboros (Climb). |
| `SkCantrip.h` | Cantrip editor (480 x 420, half-step scaling): `Scene` (224 x 126 pixel scene; opt-in `Scene (proc, w, h, fps)` for another size, Sporedom 448 x 252), `Pix`, `makeSprite`, 5 x 7 pixel font, `Bar`, `BigButton`, drawer (`setting`, `settingButton`, opt-in `settingPage`/`settingRow`), `makeEditor`. |
| `SkRiteExport.h` | Opt-in `sk::rite::ExportSet`: a Rite that makes sound by itself renders N seeded variations in the background (job on a parameter snapshot) for the DragSet chip to drag out. Quarrel, Plate. |
| `SkRender.h` | One-shot renders and drag-out: `loadPacked`, `renderOneShot`, `Renderer` (background thread), `DragChip`, `OneShot`, `setMemorySlot`, `loadFileToSlot`, render folder cleanup. |
| `SkLayout.h` | `sk::Layout`: for engines with `processMulti` that treat channels by role (Exorcist, Herald, Masquerade, Coven): `set (mask)` from the kit's `setLayoutMask`, `channelsFor (numIn)` for tests and older callers, `count`, `hasC`, `hasLfe`, `processed (c)`. |
| Layouts (all kit plugins) | LFE only, mono, stereo, quad (L R Ls Rs), 5.0, 5.1, 7.1, channels placed by `AudioChannelSet` type. Quad, 5.0 and LFE-only are accepted with input = output; engines render them as 5.1 (quad folds the centre into L R, no LFE; LFE-only is a mono track); `processMulti` engines see quad and 5.0 as 5.1 with the empty slots empty. See VERSIONS.md "Channel layouts". |
| `kAllLayouts` (Traits) | Opt-in, with `processMulti`: the host's own layouts, input = output (LFE only, mono, stereo, quad, 5.0, 5.1, 7.1), channels placed by `AudioChannelSet` type, so quad is L R Ls Rs and not L R C LFE; optional `Dsp::setLayoutMask (mask)` says which kit slots exist. Hallmark. |
| `SkCapture.h` | ARM INPUT: record the next sound into memory slot 0. `setTidy (true)` after `prepare()` (new plugins: use it) trims and fades the take and learns the track's noise; then call `process()` for every sample, not only while armed. |
| `SkTake.h` | The ends of a sound: `take::tidy` trims near-silence at both ends and fades outside the sound (recorders, `loadPacked (..., true)`). |
| `SkInstrument.h` | Opt-in instrument layer, plain C++: a Traits `isInstrument = true` plus `Dsp::midiEvent (type, channel, d1, d2)` makes `SkProcessor` accept MIDI (sample-accurate) and drop the audio input to an optional bus; CMake `summoner_add_instrument()`. Helpers: `noteToHz`, `velToIntensity`, `KeyMap` (kit mode), `VoicePool<N>` (voices, steal oldest, choke groups). Test: `tests/instrument_test.cpp`. Conjure (planned). An effect can take MIDI too and keep its audio input: Traits `static constexpr bool kMidiInput = true;` plus `set(SUMMONER_MIDI_IN_<Name> TRUE)` before `summoner_add_plugin` (Blinkstep). |
| `SkRitePick.h` | Opt-in, Rite windows: `Pick` (a choice as a button that opens a list; wheel steps, Alt-click resets), `Bar` (a value as a slim bar), `openList` (a list at any button). `Editor::listChoices()` does the same for the choices in the drawer. |
| `SkSteps.h`, `SkStepsUI.h` | Opt-in step sequencer for an instrument. `SkSteps.h`, plain C++: `sk::steps::Pattern` (up to 32 steps, a velocity and an optional second state `mark` each; rate, swing, length, key; `save` / `load` as text for `saveExtra` / `loadExtra`) and `sk::steps::Player` (follows the host or runs alone, to the sample; `lead` for a sound that lands after its note). `SkStepsUI.h`: `sk::steps::Strip`, the row of steps with velocity sliders for a Rite window (88 px high; `markName`, `noteName`, `chooseKey`, `suggestKey`). How to wire it is at the top of both. Opt-in `Pattern::tuned`: a note for each step, as a row of a scale from the key (`scaleAt`, `noteOf`), with the scale and the notes on the strip and `Strip::ownPattern` for a preset's own pattern. Opt-in `Pattern::voices` (with `tuned`): a row is one of the engine's own sounds instead of a note, numbered on the strip, with a button for the next one (`Strip::pen`, `onPen`, `voiceName`, `drawMark`); `Pattern::markAlone` lets a mark play without a hit (`Hit::on`). Deadfall, Caltrop (shows `mark`), Springald (tuned) and Testudo (voices) use it. Test: `tests/steps_test.cpp`. |
| (steps, 2026-12-24) | `Pattern` has rows (`voices`, `cell (row, step)`), chance, repeats, slides (`tuned`) and four slots (`want`, `change`); `Player::begin` takes a shared position; `midiFile` writes one round. Up to eight rows (`kLanes`); `strokes` gives each step a stroke (`Hit::stroke`, saved in the cell's `row`; Palisade). `Strip`: `strokeNames`, `penStroke`, `voiceNames`, `voiceMenu`, `onSlot`, `midiEdit`, `midiMark`. |
| `SkScatter.h` | Opt-in random amount for a dial: `amount()` makes the parameter, `Throw` draws and applies the offsets for one hit, `Node::scatter` (`SkRite.h`) is the right-drag and the pale arc. |
| `SkMuster.h`, `SkMusterHost.h`, `SkMusterUI.h` | Opt-in (Traits `kMuster`, `kMusterShared`): instruments with a step pattern that play together, react to each other and share a panel. See `docs/MUSTER.md`. |
| `SkAffix.h` / `SkAffixItems.h` | Loot effects chain (Mimic, Bonecrawl) and item rolling/naming. |
| `SkExtras.h`, `SkHelp.h`, `SkTipTitles.h` | Shared extras; the `?` help switch and the hover tip card (`StyledTipWindow`: the window's colours, the parameter's name as heading, 90 % solid). |
| `SkLink.h` / `SkLinkHost.h` | Opt-in Summoner Link (Traits `static constexpr bool kLink = true;`): Puppeteer modulates the plugin. `SkLink.h` (plain C++): the shared `Bus` (Puppeteer slots: values, LFO/step definitions, phase anchors; target slots: name, track, parameters, signals, last touched parameter, a route bank per Puppeteer; one writer per slot, sequence locks, 3 s heartbeats), `Target` (`beginBlock`, `modulate` every 32 samples, `endBlock`, `publish`, `offsetOf` for the knobs), `evalPeriodic` (the same LFO and step maths on both sides). `SkLinkHost.h` (JUCE): `mapBus()` (a memory-mapped file in Audio Summoner/Link), `LinkSide` (heartbeat, the saved `linkId`, track name, gesture = LINK touch). The processor hands the engine host values + offsets; Rite `Node`, `Row` and `Knob` show a ring / line / arc on linked plugins only. Up to 384 parameters (layout 3). Optional Dsp `static const char* linkSignalName (int)` and `float linkSignal (int) const` (two signals). Slumber, Aether and every Book plugin (see docs/PUPPETEER.md). Test: `plugins/alternative/Puppeteer/tests/t_puppeteer.cpp`. |
| `SkStandaloneLink.h` | The Summoner Link for a plugin without the kit's processor (Masonry, Hollow, Pan71): `sk::sa::PuppetStrings` (`begin` / `at` / `end` around the block, `setTrack`). Such a plugin works its values out once per block, so it passes the block's length as `Target::modulate`'s last argument (`span`, 32 samples by default) and the smoothing keeps its 8 ms. |
| `SkDelta.h` | Opt-in `sk::Delta`, plain C++: Delta Solo. `process (dryL, dryR, latency, gain, wetL, wetR)` on an engine's final stereo output subtracts the latency-aligned dry (scaled by the output gain), 10 ms crossfade. Sieve, Behemoth, Corruption (Matterize has its own aligned dry). Test: `tests/delta_test.cpp`. |
| `SkOutStage.h` | Plain C++: the standalones' output stage (engine 8-ch kit order -> L R C LFE Lb Rb Ls Rs, Mix law, trim, 5.1 fold, headphone preview). Test: `tests/outstage_test.cpp`. |
| `SkStandalone.h` | JUCE side for own-code standalones: `layoutOk`, `readTransport`, `saveState` / `loadState`, `applyAsOneUndo`, `SK_STANDALONE_ENTRY(Class)` (defines `createPluginFilter()`). Masonry, Pan71, Hollow; DownmixCheck and Loudmark use state + entry only. |
| `SkRoom.h` | Plain C++ `.room` file (Masonry / Hollow room link): `RoomData`, materials, `toText` / `fromText`, `fitShelves` (a surface as two shelves), `earlyEnergy`. |
| `SkRoomLevel.h` | Plain C++. How loud Masonry's Room is (as before 1.28, or 10 dB lower) and the word in the shared room by which a linked Masonry tells Hollow. |
| `SkLicense.h` / `SkLicenseUI.h` | Offline Ed25519 keys (public key only), products, the key dialog. |
| `../Grimoire.h` | The Grimoire style (fonts, colours). |

## Traits (in `<Plugin>Processor.h`)
`Dsp`, `View`, `kNumParams`, `hasMemory`, `kCeilingParam` (presets leave it
alone, -1 none), optional `kKeepFirst` / `kKeepLast` (a run of parameters presets leave alone: Harbinger's Mute / Solo), optional `factoryKeeps (preset, i)` (factory presets only: Trim), `params()`, `presets()`, `name()`, `tailSeconds()` (or, opt-in, `tailFor (values, bpm)`: the tail with the settings as they are; Horizon),
`createEditor()`, optional `help(i)`, optional `product` (licensed; omit = free), optional `kLink` (Summoner Link: Puppeteer can modulate it). Optional `kSnapToggles` (toggles, Bypass, Headphones and Lock are `SnapBool`, always 0 or 1: a host writing 0.26 no longer breaks a state restore; Vessel). Optional `kSanitizeInput` (a NaN or infinite input sample counts as silence, and an engine whose output turns non-finite is restarted from its clean copy: one bad sample from a failing plugin upstream no longer stays in the engine's filters for good; all opt-in, off by default). Optional `EditorSpec::minScale` (the smallest window of a Hand frame as a share of its design size; default 0.7, the old limit; 0.85 keeps the smallest text at 11 px).

Two modes in one plugin (opt-in; Reaver): `kSideParam` (a two-way choice), `paramSide (i)` (0, 1, or -1 for shared) and `presetSide (i)`. A preset turns its side on and leaves the other's parameters alone, each side remembers its preset, the preset menu and arrows stay on the side that is on, undo starts afresh, and the Summoner Link cannot move the switch. `importsFrom()` with `importId (id)` offers another plugin's user presets in the menu. `kClearMemory`: a session saved without a sound clears the one that is loaded.

## Dsp contract (plain C++, no JUCE)
`prepare(sr)`, `reset()`, `regenerate(seed)`, `setParams(const float*)`
(called every block: cache and skip if unchanged), `setOutput(OutMode, lfe)`,
`process(inL, inR, double* out8)`, `getLatencySamples()`, `fillView(View&)`,
`command(int)`. Optional: `event(type,a,b,c)` (UI events), `setTransport
(bpm, ppq, playing)`, `maxLatencySamples()`, `finished()` (one-shot renders), `processMulti (in, numIn, out)` (every input channel in kit order instead of the stereo fold; Exorcist), `setPlayhead (long long samplePos, bool valid)` (the host's timeline position in samples of each block's first sample, valid = playing or recording; Herald's scanned map).
With `hasMemory`: `memSlots()`, `memSlotCap()`, `memAudio()`, `memMeta()` (3
floats per slot: length, peak, flag), `memorySwapped()`, `setCaptureAllowed()`.

Optional: `setOffline (bool)` hears of an offline bounce; a window can read and replace the saved engine state with `extraNow()` / `putExtra()` (Scour's dropped print). Optional: `memoryReady()` is called at the end of `prepareToPlay`, off the audio thread, once the saved sounds are back. `Kept` with
`keepSwap()` keeps chosen state through a Lock Randomness restart. `Traits::upgradePreset (xml, values)` puts right a user preset made by an older version (Cataclysm), as `upgradeState (tree)` does a session. `Traits::kLatencyFromParams = true` with `static int latencyFor (const float* params, double sr)`: the host hears of a latency that depends on parameters before audio runs. `Traits::kLinkKeepFirst`, `kLinkKeepLast`: parameters Summoner Link never moves (Forsaken). `Traits::linkSkips (int param)`: for a plugin with more than the 384 parameters the link carries, which ones it leaves out (Cabal); without it such a plugin offers its first 384. An engine with `setHostFlags (bool locked, bool bypassed)` is told of Lock Randomness and Bypass once per block (Coven).
`Traits::oldId (id)` names what a parameter was called before, so old
sessions and user presets still load. A plugin's own parameter must never be called `bypass`, `headphones`, `lfe` or `lock`: the kit has those.
`sk::Fdn8::restart()` is `reset()` plus the wobble, for engines that must repeat exactly.
Lock Randomness restarts the engine with `dsp = *pristine`: a Dsp with state of
its own beside the parameters (Conjure's kit keys, routes, Rack) gives itself an
`operator=` that restarts the engine and keeps that state. The editor can set the
seed with `proc.setSeed(n)` (opt-in; Conjure's rune codes use it).

Optional extra state (`HasExtra`, detected at compile time): an engine with
`std::string saveExtra() const` and `bool loadExtra (const std::string&)` has
it saved as the state tree's `extra` property. `saveExtra()` runs on the
message thread under `memoryLock`; the audio thread only try-enters that lock
and holds it for the block (UI events wait in the queue while a save holds
it). `loadExtra()` stages (returns false if an earlier restore is still
staged: the processor retries every 50 ms) and the engine takes it in at its
next `setParams()`; until then a save writes the staged text back unchanged.
Engines without both functions compile exactly as before. Gauntlet (takes,
best scores). Traits `kExtraLive = true` (Conflagration): `loadExtra()` acts at
once, saves always ask the engine, user presets carry the extra state, and an
optional `bool Dsp::extraEdited (int preset) const` drives the edited star.
`Dsp::setMeter (double lastBarStartPpq, double quartersPerBar)`, called just
before `setTransport`, gives an engine the host's bar lines.
Traits `static int startPreset()`: the factory preset a new instance holds.
Traits `presetGroupTitle (int)` with `presetGroups()`: a plugin's own headings
in the Rite windows' preset menu, and `<` `>` step in that order.

Cantrips and rites no longer show Headphones or LFE send in the drawer (the parameters remain). Traits may set an optional `kKeepParam`, a second parameter presets leave alone (ONO: Source).

`Capture::setScratch (true)` records into a buffer of its own and keeps the old sound until the take is done; `sk::render::OneShot::saveSound()` saves the sound as a WAV (Castbound, Reaver).
Open a gear pop-up through a `sk::ui::GearPopup` member, not `CallOutBox::launchAsynchronously`: with the bare box, a host that removes the plugin while it is open can crash or hang.

The processor also adds `bypass`, `headphones`, `lfe`, `lock` after the
plugin's own parameters (`headphonesParam()`, `lfeParam()`, `lockParam()`).
Engines must not allocate in `process` (a Lock Randomness restart copies the
engine).

## UI conventions
- Big plugins: map left (or right in Codex), tabbed pages (up to 8; seven or eight squeeze their names, Legion), gem/sigil knobs;
  `outputSection(page)` for listening settings; `footer()` for the status line.
- Cantrips: three main rows, one big button, everything else in the drawer;
  `?` text in the `Spec`.
- Everything that shapes the sound is a saved, automatable parameter, so
  renders match what you heard. Game state (runs, stashes) is saved in the
  state tree (`proc.state->state.setProperty`).
- Palettes are set in `createEditor` (`skc::classic()`, `grimoireAccent()`,
  or `sk::cantrip::pal()`).

## Plugins by type
- Kit, war-table frame: Beastiary, Siegecraft, Haunt, Incant, Hearth,
  Weathercaller (Batch I; licensed).
- Kit, Hand frame (`frame = 2`): Gauntlet, Castbound, Lich (Leviathan retired), Portal (Batch II, book 2); Beastiary, Siegecraft (Batch I, book 1); Legion, Inferno (Batch III, book 3); Liturgy, Harbinger (Batch IV, book 4). (Frame 1, the plain Codex, is now unused.)
- Kit, cantrips: Gnomicide, Mimic, Bonecrawl, It's Coming, Goblin Gate,
  Polymorph, Sir Longbody, Behemoth, Sieve, Sporedom.
- Kit, rites (Cantrips II, `SkRite.h`): Corruption, Congregation, ONO, Grindstone, Tongues, Ouroboros, Penrose, Changeling.
- Kit, wide Hand with `processMulti` (every input channel a placed source): Atlas.
- Kit, rites (Cantrips III, `SkRite.h`): Distance, Quarrel, Plate, Undercroft, Tumbler, Dwindling, Horizon, Reach.
- Kit, wide Rite (`SkRiteWide.h`): Loot, Crema; on its `Window` base class: Farcall, Wayfarer, Bramble, Starchaser (eight slots of your recordings, `setMemorySlots` for a multi-file drop), Revenant. New ones derive from `Window`: place controls with `level`, `choice`, `dial`, `number`, `key` and `flip`, dim them in `follow()`, and call `finish()` last.
- Memory (captured/loaded audio): Bramble, Castbound, Congregation, Corruption, Farcall, Goblin Gate, Grindstone, Ouroboros, ONO, Tongues,
  Hearth, Loot, Siegecraft, Legion.
- Own code (pre-kit): Warband, Upmix71, Matterize, QuickSolo71, DownmixCheck, Loudmark, Masonry, Pan71, Hollow (see `STANDALONES.md`).

## Ink (`SkInk.h`, opt-in)
A look from macro ink-explosion photos and a gold Lorenz attractor on black.
Only Gauntlet includes it (its own stage, not the Backdrop), so other plugins are unchanged.
- Core (namespace `ink`, no JUCE, fixed buffers, seeded): `Lorenz` (RK4,
  up to 8 heads with trails, sigma / rho / beta, speed, chaos, a slow camera
  sway or spin; `project()` to 2D), `Bloom` (hot core, up to 96 curling
  tendrils, sparks, decay; energy, hue within amber, radius, life, curl),
  `Marble` (swirling domain-warped field, `flow()` for particles),
  `ParticlePool<N>` / `Particles`. Test with `-DSK_INK_CORE_ONLY`.
- JUCE: `Palette::ember()` (gold on black), `warmLight()` (golden ground),
  `forStyle()` (Classic or Grimoire); `Sprites` (tinted glow and fur images,
  made once); `drawMarble`, `drawLorenz`, `drawBloom`, `drawHudText` (lines
  `"# TITLE"`, `"LABEL|value"` or equations), `lorenzHud()`.
- `Backdrop`: an opaque component (no clicks unless `setBloomOnClick`) with
  Marble + ambient Lorenz, `trigger(x, y, energy)` for blooms (0..1 coords,
  message thread), `setFrameRate`, `setBudgetMs` (steps quality 0-3 down when
  painting runs over), `setCheap`, `setHud`. Parts drop out on small windows.
  Call `setPalette(ink::Palette::forStyle())` again when the style changes.


## The maker's mark (Brand.h)
`Common/Source/Brand.h`: the version label and the website link shown by every plugin. The address lives only in `brand::siteUrl()`. Frames call `brand::mark(spot, rect)` while painting; one `brand::Hook brandHook { *this };` per editor opens the site on a click there. CMake defines `SK_PLUGIN_VERSION` per plugin from its `VERSION` file.


## The Rite Hand (deleted 2026-11-24)
`EditorSpec::riteHand` and layout 1 are gone: Changeling, its only user, moved to the Hand (frame 2). The layout ids 2 (Triptych) and 3 (Tome) keep their numbers.

## Skins (removed 2026-11-24)
The rune ring / flask knobs, rune slider, lantern and iron button (`skc::skin`, `SkSkin.h`) were tried on 18 plugins and taken out again: the original controls are the look. The Triptych and Tome layouts below are still in the kit but no plugin uses them.

## The Triptych and the Tome (opt-in, 2026-11-20)
`EditorSpec::layout`: 2 = the **Triptych**: a centre scene (the map, 420 x 332), a left panel (`side (c, r)`, 212 x 332) and a right panel (`side2 (c, r)`, 212 x 332), and a drawer of cards under them (`wideCard`, `row`; 186 high). 3 = the **Tome**: the scene as the left page (map, 426 x 526), the pages (tabs) of cards on the right page (426 wide, two cards a page with `wideCards = 2`), and under them a margin (`side (c, r)`, 426 x 188) that stays whatever the chapter; use `onTab` to change the left page with the chapter. `sideRow (param, rect, label, right)` puts a stacked slider row on a plate. Canopy is the first Triptych, Whorl the first Tome. A map must pair every `beginClip` with an `endClip`.

## Animations (2026-11-24, `SkAnim.h`)
Seven small animations in every kit plugin's own colours; each stops when `sk::motion::on()` is false and runs a timer only while it moves. Helpers: `Spring` (a number that springs and overshoots; `speed` 2 = twice as fast), `Pulse` (1 -> 0 after `fire()`), `Ramp` (a fixed-time smoothstep, the tab underline, 0.15 s), `ValueTick` (the hop and brightness of a number that just changed: `changed (text)`, then `offset()` and `colour (base, hi)`), `Embers` (sparks from up to eight meter tips: `feed (tip, hot 0..1, dirX, dirY, slot)`, then `draw (g, a, b)`). Hooks (a choice list pulses a ring from the chosen diamond; only button grids and segmented switches slide): the Hand's `ToggleRow` pill, `Row` and `Knob` values, `ChoiceGrid` (the block or the diamond slides) and `TextButton` tabs (SkUI.h); the Rite's `ToggleRow`, `Row`, `Node` and `Stage` (embers at the top of the ring when the output is hot; SkRite.h); the Cantrip `Bar` (SkCantrip.h); the motes' breath (`Ambient`, SkMotion.h); the preset flip (`sk::motion::presetLoaded()` is called by `applyPreset`, and `Tween` glides with a 0.11 s time constant for 0.8 s after it). `sk::motion::setIntensity (x)` scales the overshoot, hop, rings, sparks and breath for one plugin (none sets it now; Cataclysm 2.x set 2). The standalones use the same helpers (FabUI.h, the mini sliders, the segmented switches, Warband's pill, DownmixCheck's meters); 7 and 8 only in the Grimoire style.

## Tactile controls (2026-11-24, `SkTactile.h`)
On for every plugin built on the kit: ten detents on every slider (a notch flashes and the thumb bumps as it is dragged over one; visual only), a few runes drifting off a dial at its maximum (not on choice dials), four corner runes on every non-tab button (`CornerFx`). `sk::tactile::of (component)` keeps the state on the control and repaints it from a 30 Hz timer only while something moves. Colours come from the caller (the kit's `skc` colours, or a Rite's `pal()`). The standalones have it too (since 2026-11-24; the runes only in the Grimoire style, Classic has just the detents): in `FabUI.h` (`FabKnob`), each `*MiniSlider` / `*Slider` / `*TextButton` class, Matterize's `MzKnob` / `MzHSlider` and Warband's look-and-feel. QuickSolo71 has none of those controls.

## Checking a plugin (`tools/vessel-verify`, `tools/kit-verify`)
`tools/vessel-verify/build.sh` builds Vessel.vst3, the host test (`VesselHostTest`: state restore for every parameter, `--shot` draws the real editor at any window size with `SHOT_SET` / `SHOT_PLAY`) and `KitVerifyTest` (a dummy `SkProcessor` plugin, flags on and off: NaN input, engine NaN, `SnapBool`, `OutputStrip`). `ui_check.py` reads clipped text, text size and contrast from a screenshot and its component dump; `compare_render.py` compares reference renders. To check another plugin, copy the CMake lines and the plugin.cmake include.

## SkPairMulti.h: surround for a stereo engine
`using Dsp = sk::PairMulti<myns::Dsp>;` (second argument `true` passes the LFE through, delayed by the latency) in the Traits runs one engine per channel pair, (L R) (C) (LFE) (Ls Rs) (Lsr Rsr), for 5.1 and 7.1; stereo and mono are the bare engine bit for bit. Test it with `Common/tests/SkPairMultiCheck.h` (see Aether's `tests/t_multi.cpp`). An engine that must decide for the whole room (a leveler, a limiter) writes its own wrapper (Leyline's `lyl::Multi`, Vessel's `vsl::Multi`).

## Console extras (2026-12-09)
- `SkMonitor.h`: the console header's monitor key (Off, Binaural, Lo/Ro, Lt/Rt, Mono); the kit processor runs it when Traits `kBinaural` is on (`setMonitor`, `getMonitor`; `getBinaural()` is true for any mode but Off).
- `SkDistance.h`: Traits `static constexpr int kGameDistance = <param>;` applies one Distance curve to every output channel after the engine. Each plugin keeps its own value (the track link that shared it by track name was removed on 2026-12-12: it could load a value from another project with a track of the same name).
- `SkGameBand.h`: `gameBand (param, name)` on the GAME page (kit console; Prism and Temper have their own copy): the game dial, THE GAME SENDS with PREVIEW / SWEEP / HOLD, Distance, at y 64 to 190.
- `SkRandom.h`: the RND key (randomise the page shown, right-click locks). `SkPlaceClip.h`: PLACE copy / paste in the preset menu. `SkOcclusion.h` / `SkOcclusionUI.h`: Vane's wall for any engine's output.

## Light mode (2026-12-15, `SkLight.h`)
- Opt-in tone swap: `sk::lightmode::toLight` maps dark greys to light and light text to dark; `skc::applyStyle()` / `sk::rite::applyLight()` apply it to the colour tokens when `light-mode.txt` has `light=1`. Call `enableLightMode()` in the editor (Rite: pass the palette function) to add the key. Accents are untouched.
