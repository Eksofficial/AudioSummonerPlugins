# Version B: Hollow B, Masonry B and Atlas B (2026-11-20; RETIRED the same day, now in `retired/`)

The reverb audit's fixes (`docs/REVERB_AUDIT_2.md`), built as **separate plugins** so you can build both sets and compare them in REAPER: `Hollow B - Reverb`, `Masonry B - Reverb`, `Atlas B - Spatial` (folder `plugins/versionb`, workflow **Build Version B**, also in Build All and Build Set 4). The originals are untouched. The B plugins link to each other (the live room link uses its own file, `room-2.bin`), never to the originals, so you can have an A and a B instance of the same room side by side. Everything below was tested offline on synthetic sounds only; none of it has been heard.

> **2026-11-20 (later): the originals now have all of this** (Hollow 1.10.0, Masonry 1.12.0, Atlas 1.2.0: the fixes are bug fixes). B is therefore the same sound as A; what remains different is the names, the plugin codes, the room-link file (B instances link only to B) and the version. To hear the old behaviour, build an older commit of the originals; B can be retired once you have compared.

## What differs
| | A (original) | B |
|---|---|---|
| Hollow: decay | 3 bands (350 Hz, 2.8 kHz crossovers) | **7 octave bands, 125 Hz to 8 kHz** (a shelf, five bells and a shelf in every line, gains solved so each band's response is what it needs and never above 0 dB), air absorption per band from ISO 9613 |
| Hollow: pre-delay and onset | dials | **Auto Timing** (on): the pre-delay is the first echo's excess path over the direct sound (from the Source and Listener), the onset is when the early field reaches 1000 echoes a second, `sqrt (1000 V / (4 pi c^3))`; the dials multiply them (10 ms and 40 ms = x1) |
| Masonry: bounces, scattering | default order 3; classic scatter numbers | **default order 4**; **scattering from the material** (stone 0.10, wood 0.30, plaster 0.20, tapestry and carpet 0.70, glass and metal 0.05) |
| Atlas: routes | the one best way through the doors | the **best two, blended** (no jump when two ways are nearly as loud) |
| Atlas: openings | a bend law at the door's centre | **edge path**: straight through the opening where the line crosses it, round the nearer jamb where it does not (Maekawa: loss 10 log10 (3 + 20 N) dB at 1 kHz, darker with the extra path); an opening has a **Height** (windows) |
| Atlas: objects | none | **four objects** (boxes with a material) in rooms or outdoors: the sound goes through (the material's loss) or round the corner, whichever is louder |
| Atlas: early echoes | order 2, 12 taps | **order 3, 16 taps, with scattering** (a share of each echo arrives later and duller, by the material's roughness; Scattering dial 0 to 2) |
| Atlas: reverb through a door | one mono channel | **two channels** about 30 degrees apart (the opening has a width) |
| Atlas: outdoors | echoes only | **Outdoor Air** (Courtyard, Canyon, Forest, Open air: Hollow's exterior tail), heard outside and through doors from inside |
| Atlas: timing | fixed 6 ms and 30 ms | **Auto Timing** per room, a Timing Scale |
| Atlas: smoothing | 1.3 ms ramps | **Smoothing 10 to 250 ms (30 ms)** for gains, tones and places |

## Numbers (offline, synthetic)
- Hollow B: every band of the RT60 test within 30 % of its prediction (the 125 Hz and 8 kHz bands are now predicted separately; the old tests' three bands passed within 15 %); CPU 4.6 % of a core (A: 3.3 %).
- Atlas B: all of Atlas A's tests pass; walking through a door 3.9 dB biggest jump between 100 ms windows (A: 5.1); an opening 1 m wide, listener 0.4 m off the axis but in line with it: the same level (0.0 dB); 2.5 m off: 29 dB quieter and darker; two doors, one closing: 0.9 dB biggest change; a 2 m stone object between a source and you: 15 dB quieter (A: no object); auto timing: a tenth of the tail's energy is in by 22 ms in a small room and 175 ms in a cathedral; the tail heard through a door has left/right correlation 0.77 (A: 1.00); courtyard air 130 dB above silence; a 0.4 m high opening lets 3 dB less reverb out than a 2.1 m one; a door opened at once takes 10 ms to rise 12 dB with Smoothing 10 ms and 120 ms with 250 ms. CPU 12.5 % of real time in the worst scene (A: 10 %).
- Masonry B: all of Masonry's tests pass; CPU 3.9 %.

## To compare in REAPER
1. Build the originals and Version B (Actions: Build Version B, or Build All). 2. Put an A and a B instance of the same plugin on two tracks (or one after the other on the same track with the dry muted), the same source, the same room (the A instances link to each other; the B instances to each other, so set the room once in each pair). 3. Things to listen for: the tail's start in a big room (B later, thinner); a door seen off-axis; an object in the way; walking through a door (B smoother); an outdoor scene with Outdoor Air; the 125 Hz and 8 kHz parts of a long tail; a source close to a stone wall (scattering).
Numbers that are first guesses and the thing to say if they sound wrong: the Maekawa loss and its cut-off, the objects' transmission losses, the scattering table, the auto onset, the width of the door's two channels, the Smoothing default.

## Not done
Obstruction by objects in the early echoes; elevation for the floor and ceiling echoes; allpass diffusion before the FDN (the audit's 4.6); Masonry B's smoothing (it already smooths gains over 5 ms and delays over 15 ms); an object's effect on the reverb. The map draws and moves objects, but the window code (map, popups, cards) is not compiled (no JUCE here).
