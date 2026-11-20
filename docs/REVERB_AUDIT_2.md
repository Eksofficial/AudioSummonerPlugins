# Reverb audit 2: Hollow, Masonry and Atlas against the reference brief (2026-11-19)

Written from the code and from the offline measurements (`plugins/standalones/Hollow/tests/room_audit.cpp`, `plugins/alternative/Atlas/tests/atlas_test.cpp`), all synthetic. Nothing here has been heard in a game or a film. It follows the brief's format. It does not repeat `docs/ROOM_AUDIT.md` (the first audit, whose fixes shipped as Hollow 1.8.0 and Masonry 1.10.0).

## 1. The architecture today (a hybrid already, not a plain algorithmic reverb)
- **Masonry** = early reflections only: image sources (shoebox, orders 1 to 4, 128 images, up to 96 taps), fractional-delay reads, per-tap one-pole low-pass and high-pass from the shared absorption table (`sqrt (1 - alpha)`), an optional diffuse jitter plus micro-taps, panned to a ring (stereo, 5.1, 7.1) or rendered binaural.
- **Hollow** = late tail only: a 16-line FDN in four axis groups (x, y, z, oblique) with an orthogonal feedback matrix (stable by construction), prime delay lengths 1.5 to 240 ms, per-line three-band decay from Eyring plus air, a velvet-noise onset injector (the diffusion), seeded sine modulation through an allpass interpolator, a per-speaker velvet decorrelator, a coupled chamber FDN and an exterior FDN. Pre-delay and onset are dials.
- **Atlas** = the scene on top of both: routes between rooms through doors (shortest of up to three portals, with a gain and a darkening per bend and per door opening), the wall path with the material's transmission loss, 24 first and second order images in the room you stand in (twelve strongest), outdoor echo images across three distant planes, one Hollow tail per room at its physical level, rolloff, air absorption, Doppler, binaural.
- So the answer to the brief's first question: this is not a conventional musical reverb. Geometry, materials, openings, movement and distance are all modelled, in a simplified way. The weak spots are specific (below).

## 2. Current behaviour against the reference model
| Item | Status | How it is done now | Audible? | Recommendation | Priority | CPU |
|---|---|---|---|---|---|---|
| A. Distance attenuation | present | (ref / d) ^ rolloff, fade past Maximum Distance | yes | none | - | 0 |
| A. Air absorption | partial | 2-pole low-pass, fc = 1 / sqrt (1/20k^2 + 4e-10 d): 5 kHz at 100 m; same filter on every path | at 50 m+ | make it per-band exp (-gamma (f) d) with gamma from the table (see 4.3); it already matches within 2 dB at 100 m | low | 0 |
| A. Occlusion / transmission | partial | wall voice: 10^(-TL/20) with one 2-pole low-pass; a closed door leaks -18 dB | yes | frequency-dependent TL per material (mass law, 6 dB per octave); transmission as the third term of `R^2 + alpha + tau = 1` | medium | small |
| A. Diffraction | partial | bend law: gain cos (theta / 2)^1.2, cut-off 14 kHz exp (-theta / 40 deg), measured at the door's centre | yes | a first-order edge path (see 4.5), blended with the straight path by a soft occlusion weight | medium | 2 voices per door |
| A. Obstruction by objects in a room | absent | rooms are empty boxes | when walking round furniture, pillars | a few "baffle" boxes with the same transmission and edge model | low | per baffle |
| B. Early reflection count and order | partial | Masonry order 4 (128 images, 96 taps); Atlas order 2 (12 taps) | Atlas: yes in big rooms (20 to 60 ms thin) | Atlas to order 3 with a scattering stage (see 4.2) | medium | 12 to 30 voices |
| B. Geometric path | partial | shoebox image sources only | non-box rooms | accept boxes (corridors and halls are boxes); an L shape = two rooms and a door, already supported | - | - |
| B. Fractional delay | present | Hermite 4-point in Atlas, interpolated reads in Masonry | no | none | - | - |
| B. Surface material filtering | present (since 1.8/1.10) | `sqrt (1 - alpha)` mean over 500 to 2 kHz, plus one-pole LP and HP matched to 125/250 and 4k/8k | yes | a 3-band shelf fit instead of LP + HP would match the 7 bands better | low | small |
| B. Scattering | partial | Masonry: per-material jitter and micro-taps (classic scatter values); Atlas: none | Atlas: reflections too regular, "comb" in small rooms | add the scattering of 4.2 to Atlas | medium | small |
| B. Directional rendering | present | azimuth to Spatial (stereo, 5.1, 7.1, binaural); no elevation | floor and ceiling bounces sit in the horizontal plane | elevation for 7.1 and binaural (floor and ceiling images) | low | small |
| B. Decorrelation | present in Hollow (per speaker velvet), partial in Atlas (the reverb heard through a door is mono) | the door's reverb is one mono voice | yes, narrow image from the door | feed the door voice from two Hollow channels (L and R of the room), panned apart | medium | +1 voice per room |
| B. Dynamic updating | partial | linear ramps over 64 samples (1.3 ms) for gain, delay and pan | a door that moves quickly clicks softly; a jump in position is heard as a zip | smoothing time per control: gains 30 ms, filters 30 ms, delays slew-limited (see 4.7) | high | 0 |
| C. Doorway transmission | present | `apertureGain (open)` = open^0.8 + leak; coupling sqrt (area / 8 pi) for the reverb | yes | none | - | - |
| C. Window | present (a door with a width; no height field) | all openings 2.1 m high | windows too tall | a Height field per opening (0.4 to 3 m) | low | 0 |
| C. Edge diffraction | partial | see A | | | | |
| C. Corridor | partial | Hollow's anisotropy (axis groups) plus order-2 images | long corridors: the guided reflections are the thing | Atlas early to order 3 along the long axis only | low | small |
| C. Indoor / outdoor | partial | outside has no tail; the room's tail leaves by the door; outdoor echoes by three planes | a courtyard has no "air" | an outdoor ambience tail (Hollow's exterior FDN, already written) on the outside node | medium | one Hollow exterior |
| C. Open / close interpolation | present | the Open parameter is continuous | the route score can swap (see 3.1) | blend the two best routes | high | 1 more voice |
| D. Frequency-dependent absorption | present, 7 bands in the table; Hollow reduces it to 3 | | high band mixes 4k and 8k | 7-band decay in Hollow (see 4.4) | medium | +4 filters per line |
| D. Transmission per material | partial | one TL number per material, mid-band | | per-band TL (3 numbers) | low | 0 |
| D. Smooth material interpolation | partial | changes jump the filter; Hollow glides delay lengths | brief click at a material change | crossfade the two filter sets over 150 ms | low | small |
| E. FDN, delays, matrix stability | present | 16 + 8 + 8 lines, Hadamard blocks plus a skew-orthogonal cross scatter | no | none | - | - |
| E. RT60 control | present (Eyring plus air, per band, with a 30 s cap) | measured: mid band within 3 % of the formula | no | the cap stops a cathedral's lows (35.7 s asked, 30 s given) | low | 0 |
| E. Diffusion | partial | velvet onset injector (sparse FIR to 300 ms), no allpass chain before the FDN | density at 10 ms is 0.5 of Gaussian (0.86 at 30 ms) | optional 4-stage allpass before the FDN (4.6) | low | 4 allpasses |
| E. Modulation | present | sine LFOs 0.06 to 0.40 Hz, +-0.35 ms | no | none | - | - |
| E. Pre-delay and mixing time | partial | pre-delay and onset are dials; Atlas fixes them (6 ms, 30 ms) | yes: a large hall needs a later onset | derive both from the geometry (4.1) | high | 0 |
| F. Direct-to-reverb ratio | present since 1.8/1.10 (Natural Level) | critical distance 0.65 to 1.27 m in the test rooms | no | none | - | - |
| F. Source distance cues | partial | level, air, ratio, early density | the early-to-late delay gap | the geometry-based pre-delay of 4.1 | high | 0 |
| F. Smooth movement | partial | see B | | | | |
| G. Performance | fine | Atlas worst case 10 % of real time (7.1, two rooms, eight sources, wild changes); Hollow 3.3 % per room; Masonry 3.9 % | | none | | |
| G. Denormals, sample-rate independence | present | `ScopedNoDenormals` in the processors; rates tested at 44.1, 48 and 96 kHz | | none | | |

## 3. What is missing or weak, in order
1. **Route switching** (Atlas): `findRoute` returns one best route by `gain / length`. When two routes are nearly equal (two doors to the same room, or a long way round against a closed door) the score swaps and the voice jumps. Blend the best two with a softmax weight.
2. **Pre-delay and onset do not follow the room** (Atlas fixed 6 ms and 30 ms; Hollow dials). A big room's tail should start later and thinner; a small room's early.
3. **Parameter smoothing is too fast for geometry changes** (1.3 ms ramps).
4. **Atlas early field**: order 2, twelve taps, no scattering: regular in small rooms, thin from 20 to 60 ms in big ones.
5. **The reverb through a door is mono.**
6. **Diffraction is a bend law at the door's centre**, not an edge path; a door seen at a grazing angle should have a different, frequency-dependent level.
7. **Hollow decays in three bands**; the 125 and 250 Hz octaves and the 4k and 8k octaves share a coefficient.
8. **No obstruction by objects inside a room; the outside has no air.**

## 4. The improvements, with the equations
### 4.1 Pre-delay and onset from the room (physical plausibility, perceived realism)
Mean free path `mfp = 4 V / S`. Mixing time (the brief's estimate, kept as the upper bound) `t_mix = 0.05 V / (c A)` with A the equivalent absorption area in m2 (Sabine). Practical settings:
```
preDelay_ms  = clamp (1000 * (d_first_reflection - d_direct) / c, 2, 80)   // Atlas knows both distances per source
onset_ms     = clamp (1000 * min (t_mix, 0.5 * RT60_mid), 10, 120)
```
For the hall (V 432 m3, A about 50 m2): t_mix = 0.05 * 432 / (343 * 50) = 1.3 ms is not the usual choice; use the echo-density criterion instead: `onset = time at which the Atlas early field reaches 1000 reflections per second`, `N' (t) = 4 pi c^3 t^2 / V`, so `t_onset = sqrt (1000 V / (4 pi c^3))`: 33 ms for the hall, 14 ms for the living room, 150 ms for the cathedral (V 12800 m3). Default: use `t_onset`, user dial multiplies it (0.25 to 4). Cost: none.

### 4.2 Scattering for Atlas' early reflections
Per image, with scattering fraction `s` (stone 0.1, wood 0.3, plaster 0.2, tapestry 0.7, glass 0.05, metal 0.05, carpet 0.7, earth 0.6): specular gain `sqrt (1 - s^2) R`; the rest, `s R`, goes to a second tap of the same image delayed by `U (1, 8) ms * s` with a random sign and a 1-pole low-pass at 3 kHz (the diffuse part is darker). Two taps per image, same cost as order 3 at one tap. Unit: pressure gain. Stable (no feedback).

### 4.3 Air absorption per band
`gamma (f) = alpha_ISO (f)`: 0.00023, 0.0018 and 0.010 /m (the values Hollow already uses, intensity) at about 200 Hz, 500 Hz to 2 kHz and 4 kHz and above. Pressure gain `exp (-gamma d / 2)` per band; implement as the current 2-pole low-pass for the high band plus a gain for the mid band (the lows hardly change). Already close; the change matters only beyond 50 m.

### 4.4 Seven-band decay in Hollow
Replace the three-band (LR4 at 350 Hz / 2.8 kHz) decay filter in each line by a cascade of two shelves and one peak per octave pair, or by the Jot design: per line `H_l (z) = g_l * sum_b w_b G_b (z)` with `g_{l,b} = 10^(-3 M_l / (RT_b fs))`, the bands fitted by a 7-point graphic EQ cascade (125, 250, 500, 1k, 2k, 4k, 8k, one biquad each, gains solved like Aeolus' ridge inverse so overlapping bells do not stack). Stability: each biquad's gain `<= 1` at every frequency, and the loop gain `|g_l H_l| < 1`. Cost: 7 biquads per line instead of 3 (16 lines: 112 against 48). Do it for the main FDN only: Hollow 3.3 % to about 5 %.

### 4.5 First-order edge diffraction at a door
Edges `E1, E2` are the two jambs. Path `d_e = |S - E| + |E - L|`. Amplitude `a_e (f) = D (f, theta) / sqrt (d_e)` with the simple Biot-Tolstoy-like law `D = 0.5 * (1 + cos phi) ^ 0.5 * exp (-(f / f_c (theta)) ^ 2)` and `f_c = 20000 / (1 + (theta / 25 deg)^2)`. Render as two voices per door at the jamb positions (each a delay, a gain, a low-pass) in place of today's one centre voice when the line of sight through the opening is blocked, and fade them out as the line opens (`O = smoothstep (0, 1, clearance / (0.5 w))`, clearance the distance of the straight line from the nearest jamb). Blend: `y = O y_direct + (1 - O) (y_edge1 + y_edge2) + T y_wall`. CPU: +2 voices per door in the route (about 3 % worst case).

### 4.6 Allpass diffusion before the FDN (optional)
Four allpasses `y = -g x + x[n - D] + g y[n - D]` with `D = {113, 211, 307, 421} * fs / 48000`, `g = 0.5 .. 0.65`, a 0.3 Hz modulation of +-1 sample: raises the echo density at 10 ms from 0.5 to about 0.9. Cost: 4 delay lines. Musical usability rather than physical.

### 4.7 Smoothing
Gains and filter coefficients: one-pole with time `tau = 0.03 s` toward the control-rate target (every 64 samples); delays: `d += clamp ((d_target - d) * k, -r, r)` with `r = 0.002` samples per sample (no pitch shift) or the physical rate (Doppler on); a door's Open: slew `1 / openSpeed`; a scene preset switch: crossfade two Atlas states 150 ms. Pan: 30 ms.

### 4.8 Route blending
```
for the best two routes r1, r2 (score s):   w1 = s1^k / (s1^k + s2^k),  k = 4
voice gains: g1 = w1 * gain (r1),  g2 = (1 - w1) * gain (r2); delays and directions each its own
```
Two direct voices per source instead of one; stable; +8 voices.

### 4.9 Reverb through a door in two channels
Take Hollow channels L and R (and Ls, Rs for 5.1+) of the room, feed two voices at the door's position panned `+-12 deg` apart: the same sound, decorrelated, so the door has a width. +1 voice per room.

## 5. Parameters (new, defaults that change nothing audible unless noted)
- Pre-delay: `Auto` on (new), multiplier 0.25 to 4, default 1. Onset: `Auto` on, multiplier 0.25 to 4.
- Scattering: per material table (above); a global `Scatter` 0 to 2, default 1.
- Early order: 1 to 3 (Atlas), default 3.
- Opening height: 0.4 to 3 m, default 2.1.
- Smoothing: `Fast` 30 ms / `Slow` 250 ms (a dial: 10 to 250 ms), default 30 ms.

## 6. Stability rules (already true; keep true)
Every FDN loop `|g_l H_l (e^jw)| < 1` at all frequencies and settings (Hollow clamps RT to 0.05 .. 30 s, 120 s with Endless); the feedback matrix is orthogonal; nothing in Atlas feeds back (every voice is a read of a past input), so Atlas cannot oscillate; new filters (4.4) must be clamped to unit gain at every band; denormals are removed by `ScopedNoDenormals` and a 1e-18 offset.

## 7. CPU and memory
4.1 and 4.3 free; 4.2 +12 taps per source (+3 %); 4.4 +1.7 % per room; 4.5 +3 %; 4.7 free; 4.8 +8 voices (+2 %); 4.9 +1 %. Total worst case Atlas 10 % to about 20 % of real time (7.1, eight sources, two rooms). Memory: nothing above 1 MB.

## 8. Test plan (offline first; the listening is for you)
Each is a scene in `tests/atlas_test.cpp`; checks are numbers, listening checks marked (L).
1. Small furnished room (living room preset): early field density at 20 ms >= 250 per second; the first reflection within 1 dB of the image source; (L) is it a room, not a box?
2. Large hall and cathedral: onset time within 20 % of `t_onset`; RT60 within 5 % of Eyring (25 % low band: the cap); (L) is the tail late and thin enough for the size?
3. Corridor (40 x 3 x 3 m): the first-order echo spacing along the long axis; the tail longer on the long axis (Hollow `rtAxis`).
4. Doorway: level through the open door within 1 dB of `apertureGain * bend`; the sound arrives from the door (pan); (L) a talker behind a door.
5. Window (height 1.2 m): level and darkness against the door of the same width and half the area.
6. Outdoor to indoor: walking in along the Cave Mouth path; no jump over 4 dB between 100 ms windows; the outdoor tail on the outside node (new).
7. Moving source and moving listener: Doppler to within 0.5 %; no zipper (sample-to-sample step under 1.5 times the static step, as `hollow_test`'s click test).
8. Door opening and closing (automation, 0.3 s): no click; the level follows `apertureGain`; two nearly equal routes do not swap (4.8): a test with two doors to one room, closing one then the other.
9. All of the above in stereo, binaural, 5.1 and 7.1; finite, under the ceiling, repeatable.

## 9. Minimal first milestone (improves realism, breaks nothing)
Atlas 1.2.0 and Hollow 1.10.0, no new dependencies, every new behaviour off by default except the automatic pre-delay (on for new Atlas scenes):
1. Auto pre-delay and onset from the geometry (4.1): Atlas and a Hollow "Auto" toggle.
2. Smoothing times of 4.7 (30 ms gains, filters and pans).
3. Route blending (4.8).
4. Scattering and order 3 in Atlas early reflections (4.2).
5. The door's reverb in two channels (4.9).
Then, in a second milestone: the 7-band decay (4.4), edge diffraction (4.5), the outdoor tail, opening height, baffles. Not recommended: ray tracing in the plugin, wave or boundary-element simulation, a general mesh room (a box and a door cover the cases listed), allpass diffusion (4.6) unless you hear a graininess at the tail's start.

## 10. By kind of change
- **Physical plausibility**: 4.1, 4.3, 4.4, per-band transmission, opening height.
- **Perceived realism**: 4.2 scattering, 4.5 edges, 4.8 route blending, 4.9, the outdoor tail, smoothing.
- **Musical usability**: auto pre-delay with a multiplier, 4.6 allpass diffusion, the smoothing dial.
- **Too expensive or unnecessary here**: wave-based and boundary-element simulation, per-block ray tracing, non-box room meshes, UTD diffraction, per-sample HRTF for reflections beyond order 1.
