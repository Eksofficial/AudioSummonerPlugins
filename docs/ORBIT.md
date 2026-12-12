# Orbit - first-order ambisonics

`plugins/alternative/Orbit`, free, wide Hand (`kAllLayouts`: quad, 5.0, 5.1, 7.1 and the others, passed through when under four channels). Engine `OrbitDsp.h` (plain C++), tests `tests/orbit_test.cpp`.

## What it is
Ambisonics here means AmbiX first order: four channels, W (everything), Y (left), Z (up), X (front), SN3D. The four channels sit on the **first four channels of the track** (the k-th channel of the track carries ambisonic channel k, whatever the channel is called), so use a **quad, 5.1 or 7.1 track**. A track with fewer than four channels passes through and the window says so.

## Modes
- **Encode:** the speaker channels of the track (L R C Ls Rs Lsr Rsr) become W Y Z X. Angles: quad 45 / 135, 5.x 30 / 110, 7.1 30 / 90 / 150. The LFE goes into W only (-3 dB). Not normalised: a point source is W = s, so Encode then Decode (Speakers) on the same layout keeps each speaker within about 1 dB (quad exact).
- **Object:** the first channel (Left) is one sound, placed by Azimuth (+ right), Elevation, Distance (inverse distance, loudest at 0.5 m, duller beyond 2 m) and Size (the first-order channels turned down and W raised so the power stays the same; 100 % = omni). All smoothed over about 10 ms; automatable, so Puppeteer can drive them.
- **Rotate:** the scene turned (Yaw clockwise from above, Pitch front up, Roll right up, Spin in turns per minute, added to Yaw). Yaw, Pitch, Roll and Spin act in every mode (after the encode, before the decode).
- **Decode:** Speakers (on the horizontal plane, a decoder per layout: energy-preserving AllRAD, with tables optimised offline for 5.x and 7.x, so a point source has the same level from every direction (5.x within 0.3 dB, direction within about 19 degrees; 7.x within 0.03 dB and 2 degrees); Sharpness: 0 % is in-phase, 37 % max-rE, 100 % basic, with the 2D weights 0.5 / 0.707 / 1; the LFE gets a low-passed W at Decode LFE), Binaural (eight virtual speakers on a cube through the kit's `BinObj` head model, in channels 1 and 2), Stereo (two virtual cardioid-ish microphones 110 degrees apart).
- The limiter (Ceiling) acts in Decode only (not on a track with fewer than four channels, which passes through); its 1.5 ms latency is there in every mode.

## What it does not do
- **It does not make other plugins ambisonic.** The kit's plugins fold a multichannel track to a stereo input and write only the front pair (the rest goes silent) unless they are built for the layout, so they do not belong between Encode and Decode. Use them on the normal tracks, then Orbit last (encode, rotate, decode). Plugins that treat every channel the same and independently (a linked EQ, a gain) would keep the scene.
- Only the layouts the kit takes (quad, 5.0, 5.1, 7.1, mono, stereo, LFE only). A host's dedicated Ambisonic bus type, if it has one, is probably not accepted: use a quad / 5.1 / 7.1 track (not checked in a DAW).
- No higher orders, no Doppler, no height speakers in the Speakers decode (the Z channel is dropped), no head tracking input (Puppeteer can drive Yaw, Pitch and Roll).
- Binaural is the kit's parametric head model, not measured HRTFs: it gives a time and level difference and some front/back colour, not elevation cues beyond a small boost.
- Tested offline on synthetic sound only; the window and processor are not compiled; levels (the binaural gain is set to put a front source 3 dB under the source in each ear) and the decoder choices are first guesses.
