# Ashes (0.5.0)

A resynthesis instrument in the spirit of Harmor: drop up to two sounds (pages A and B, up to 30 s each, saved with the session),
Ashes reads them and plays them back from MIDI, rebuilt by one of four methods. Blend morphs A into B. Group `instruments`. Kit
instrument (`SkInstrument.h`): MIDI in, stereo out, VST3, plugin code `Ashe`. Free (no licence key). Owner's brief: "a resynth, takes
any sound and remakes it in various possible ways ... a little more like Harmor, just offering various reconstruction methods", "an
experimental UI and animations", and "make sure the quality is high enough that words would still be audible".

## Files
- `Source/AshesAnalysis.h`: the analysis, plain C++, run on the audio thread a little each block with nothing allocated after
  `prepare()`. Per frame (hop 5.3 ms at 48 kHz): up to 96 partials tracked frame to frame (2048-point Hann FFT at 44.1 / 48 kHz,
  twice and four times that at 96 / 192 kHz, peaks to a fraction of a bin by a parabola through the log magnitudes); 32 bands from
  30 Hz to 16 kHz, their power and the part the partials do not explain (the noise), from a window a quarter as long above 700 Hz so
  consonants stay sharp; the pitch (a harmonic sieve; the sound's root is the median of its voiced frames). Then 64 single-cycle tables
  (2048 samples, 7 band-limited levels each) cut from the partials at the root. The picture the window draws is written as it goes.
- `Source/AshesEngine.h`: one note, the four methods, in blocks of 32 samples with every level ramped across the block.
- `Source/AshesDsp.h`: the kit's Dsp contract: the two memory slots (built-in sounds until you drop one: a sung vowel glide on A, a
  bell on B), 16 voices or mono with a note stack and glide, the sustain pedal, the pitch wheel (two semitones), the mod wheel (adds to
  Drift Depth), the drift modulator, the painting (64 times x 32 bands, saved with the session as `ashes1:` + hex), a peak limiter.
- `Source/AshesParams.h`: 41 parameters, 16 presets, help for every control (it says which methods each one acts on).
- `Source/AshesProcessor.*`, `Source/AshesEditor.*`: the plugin and the window.
- `tests/ashes_test.cpp`: the offline test. `g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Ashes/Source
  plugins/instruments/Ashes/tests/ashes_test.cpp -o ashes_test && ./ashes_test` runs the checks; `./ashes_test speech.wav outdir [semitones]`
  also renders a spoken file through every method (`orig.wav` and one WAV per method).

## The methods
- **Gilded** (additive): up to 96 sine partials that follow the ones it heard (frequency and level, born and dying at zero), plus the
  noise in 32 bands (shared noise filtered once per block for all voices, each voice weighting the bands). Keep Formants corrects each
  partial's level by the sound's spectral envelope at its new frequency, so the vowels stay where they were. Prism pulls the partials
  onto the note's harmonic series or pushes them off it, Twins thins odd or even harmonics, Comb cuts a repeating pattern, Pluck makes the
  high partials die faster, Blur smears the motion in time, Choir detunes and spreads each partial. Blend rebuilds both sounds, each in a
  colour between its own and the other's.
- **Tapestry**: 48 resonators at the note's harmonics, excited by noise and shaped by the sound's 32-band spectrum; Thread sets how narrow
  they are (from breath to ringing tones).
- **Voice** (a vocoder): a carrier (Buzz, Pulse, three detuned Saws, Noise) through a fixed bank of 32 bands, each band held at the
  sound's level by a fast follower; the sound's noise is added back in the same bands.
- **Pages** (wavetables): the 64 tables scanned by position, crossfaded, band-limited for the note; Choir plays three detuned tables.
  Pages moves the formants with the pitch, like a sampler.
- Shared: Start, Speed (-400 to 400 %, independent of the pitch; 0 stands still), Freeze, End (Hold, Fade, Loop, Bounce between Loop
  From and Loop To), Pitch, Fine, Formant, Auto Root / Root, a low-pass with resonance, Brightness (a tilt), an envelope, Velocity, Mono
  and Glide, Drift (a sine on Position, Pitch, Formant, Blend or Cutoff), Painting, Output, Ceiling.

## Speech (synthetic test)
Spoken English from espeak-ng (a synthetic voice, not a recording; three sentences), rendered through each method at its own pitch and
scored with STOI / ESTOI (pystoi, the original as the reference). For scale, the same speech with white noise at 5 dB SNR scores
0.941 / 0.807 and at 0 dB SNR 0.893 / 0.689.

| Method | STOI | ESTOI |
|---|---|---|
| Gilded | 0.905 | 0.80 |
| Tapestry | 0.838 | 0.659 |
| Voice (Buzz) | 0.817 | 0.641 |
| Pages | 0.552 | 0.344 |

Gilded transposed with Keep Formants: -7 st 0.804 / 0.610, +5 st 0.831 / 0.630, +12 st 0.797 / 0.575. So Gilded keeps words about as
clear as speech under light noise; Tapestry and Voice stay understandable; Pages is not meant for words (one table per 1/64 of the
sound). A real recorded voice may score differently.

## Other checks (synthetic, 48 kHz)
- A 440 Hz sine through Gilded plays 440.00 Hz at the same level (0.01 dB); E5 lands within 0.01 cent.
- Every method plays a chord, stays finite and stops; the same seed renders the same audio; Freeze adds no click.
- CPU for 16 held notes, Choir 40, one core of the test machine: Gilded 37.5 %, Tapestry 25 %, Voice 25 %, Pages 1.5 %.

## The window
The house's wide Hand (`sk::ui::Editor`, frame 3) in the soft skin, ember gold. The plate is an illuminated manuscript:
- **Pages A and B** (left and right): the picture of each sound as the analysis wrote it (low pitches at the foot, time across; the
  strongest partials as threads of gold leaf, brightest in Gilded; the pitch as a red line in Tapestry and Voice; the table divisions in
  Pages). While a sound is read, the scribe's quill moves across and writes it; dropping a new sound burns the old page away from the
  left. A candle burns for each note at the place it reads (dimmer on the page Blend leaves out), the Start ribbon hangs at the top, the
  loop's bracket shows with Loop or Bounce, frost covers the page when frozen. OPEN and FORGET in each page's header; the line under the
  page gives the length, the note the sound sings and its share of the mix.
- **Painting**: drag on a page to cut that part of the sound (soot), right-drag or Shift-drag to gild it (louder, gold wash), Alt-drag
  to rub it out. The painting is time x band and applies to both pages (Gilded, Tapestry and Voice); Painting sets how strongly. UNDO
  STROKE and RESTORE PAGES are on the Craft card.
- **The illumination** (middle): gold leaves for Gilded (each partial of the newest note at its pitch, as long as it is loud), a loom for
  Tapestry (its resonators as threads shaking with their level), a stone mask for Voice (eyes burning with the level, the bands in its
  mouth), a book for Pages (each leaf one cycle of the table, turning when the note reads into another). Torn between A's gold and B's
  ash where Blend is; flakes rise while notes play. Press it to hear the sound at its own pitch. Above it the four methods, under it
  Blend, FREEZE and the gear (Auto Root, Root, MIDI notes, the card effects' switch).
- **Cards**, page LIKENESS: I the reading (Start, Speed, End, Loop From, Loop To), II the pitch (Pitch, Fine, Formant, Keep Formants),
  III the gilding (Partials, Noise, Prism, Blur, Choir), IV the relic (Twins, Comb, Comb Space, Pluck, Brightness), V the craft (Thread,
  Carrier, Painting, UNDO STROKE, RESTORE PAGES). Page BODY: I the breath (Attack, Decay, Sustain, Release, Velocity), II the tone
  (Cutoff, Resonance), III the hands (Mono, Glide), IV the drift (target, rate, depth), V the output (Output, Ceiling, Lock Randomness).
  Rows that do not act on the chosen method are dimmed with the reason. Each card's picture is live (the envelope's shape, the filter
  curve, a candle per note, the drift's phase, an urn that glows with the level).
- Card effects on at Calm with Ashes's own ON / OFF switch in the gear; a card wakes while the pointer is on it.

## 0.2.0: hands on the sound
- **The pages play.** Each page has four tools in its corner. PLAY (the default): press and drag across the page and the held note follows your pointer through the sound (the engine glides the note's position to the pointer in about 25 ms, even with Freeze on). SOOT cuts, GILD raises, RUB takes paint off; Shift or right-drag still gilds and Alt-drag still rubs. The last chip is the brush size (1 to 4, click or scroll over the page); size 1 is the old brush.
- **Undo goes 24 strokes back** (RESTORE PAGES is one stroke too).
- **Press and drag the illumination**: left to right is Blend from A to B, up and down is Formant (plus or minus an octave); a plain press only plays.
- **Stretch** (Gilded, Tapestry): partial n sits at n^(1 + 0.35 x Stretch) times the note, so +100 % is a bar or a bell and -100 % squeezes the harmonics into a cluster; the sound's vowels follow the new places. **Scatter**: every partial gets its own fixed place off the series, up to a semitone. Both are saved parameters on the Relic card; Brightness and Pluck moved to the Tone card on the BODY page to make room.
- Four presets: Voice into bell, Struck bar choir, Swarm of ghosts, Squeezed throat.
- Tested offline (synthetic): Stretch 0 changes nothing, Stretch and Scatter change Gilded and Tapestry and stay finite, the scrubbed note settles on the pointer (0.9 then 0.1) and stays there after the pointer leaves.

## To do
- A build to play it, then tuning from listening notes (every level, default and preset is a first guess).
- Pages for words: more tables, or tables cut at the sound's own pitch frame by frame.
- Bend painting (pitch warp along a page; needs an engine layer). Smear is done (0.3.0).
- Export of a phrase (0.3.0 exports a held note, a chord or a low note).

## 0.3.0
Drop sounds anywhere on the illumination (one fills the first built-in page, two fill A and B). The pages show the built-in sounds at once (a private engine reads them while the host is idle). EXPORT WAV renders a note or chord offline. The SMEAR tool bleeds paint into its neighbours. The pages and illumination are animated (scrub playhead, soot, gold, dust, motes, drag crosshair).

## 0.5.0: remaking, not only copying
An audit (2026-12-21) found Ashes kept too much of every sound: the defaults were a faithful likeness, every method put the sound's own
32-band spectrum and timing back on each block, Scatter and Choir were too small to hear, the noise layer ignored the carving tools, and
the strong settings lost 5 to 20 dB. Measured on four synthetic sounds (mel spectrogram correlation with the original, 1.00 = the same):
the old default 0.95, a 1.5 kHz low-pass 0.87, most tools at full 0.83 to 0.95.
- **Likeness** (`pLikeness`, default 40, the first preset Remade in ash): per block, each partial's level (Gilded), resonator's (Tapestry)
  or band's (Voice) is moved, on a log scale, from the sound's own colour toward a plain one at the same power: in Gilded and Tapestry
  the colour is divided out and 1 / f put in its place (harmonic n at 1 / n), in Voice the carrier's own fall from the note up, and pink
  for the noise. Likeness also smooths the motion: Gilded's Blur is at least 0.4 x (1 - Likeness), Tapestry's and Voice's levels follow
  with up to 80 ms. A session or user preset from before 0.5.0 has no Likeness: sessions load at 100 (`AshesProcessor.h`); user presets
  saved before 0.5.0 open at the new default (40).
- **Ranges** (`scatterSemis`, `choirSemis` in `AshesParams.h`): Scatter s + 11 s^3 semitones (12 at 100), Choir 0.3 c + 0.7 c^3 (1 at
  100) for every method (Pages 0.6 of it); Prism + adds 0.08 (h - 1) / sqrt h to every harmonic h on top of 0.0015 h^2.
- **Twins and Comb on what has no partials** (`combBlock`): a delay of half a period (Twins: y = x -/+ a x(n - T/2), so the even or odd
  harmonics go) and one of T / Comb Spacing (Comb), each scaled to keep the power of a flat spectrum, on Gilded's noise and on Voice's whole
  output. Stretch reads Gilded's noise from where the stretched harmonics came from.
- **Level hold** (`levelHold`): the power of the partials (or resonators, or bands) with the tools and without them (the transposition
  only), each followed over 40 ms; the ratio, within 12 dB, scales the note. Exactly 1 when no tool moves the level, so Likeness 100
  with no tools is the 0.4.0 sound (the difference is below one 16-bit step).
- Tools for the audit: `/mnt/project-files/ashes/audit-2026-12-21/` (harness, sounds, results) outside the repo.
