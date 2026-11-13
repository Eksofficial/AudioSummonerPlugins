# Batch IV

Liturgy and Harbinger. Both are free, in `plugins/batch4/`, built from `.github/workflows/build-batch4.yml` (manual dispatch only). Both use the full-frame kit editor (`SkUI.h`, tabbed pages, Grimoire style). Params, Dsp and Processor do not depend on the editor frame.

## Liturgy - a cold machine voice
A deep, cold machine voice for games and film: ancient machine intelligences, intoned digital priests, a vast synthetic choir of one. It listens to your voice's loudness, bands and rhythm, ignores its pitch, and re-sings it on a **Root** and **Scale**. It is not Lich: no creature voices, growl, rasp, breath, ghost double or pitch-down demon. Lich turns a voice into a creature; Liturgy locks pitch like a chant, uses vocoder and formant carriers, and damages the sound with data glitches and tuned metal.
- **Awakening** (0 to 100) blends from your own voice (0 is a bit-exact pass-through) to full machine. **Root**, **Octave**, **Scale** (Drone, Fifth, Octaves, Minor Chord, Cluster), **Intone** (how hard pitch is locked).
- Three voices: **Vocoder** (20 bands over a chant stack: Stacked Saws, Choir Pulses, Square Drone, Comb Noise; Detune, Unison), **Cant** (seeded invented machine syllables fired by your rhythm; Cadence, Gate) and **Rite Choir** (a quiet formant choir on the root chord).
- **Depth** (sub-octave), **Metal** (root-tuned ring-mod and comb), **Crush**. **Glitch** (stutter, freeze, skip, bit-burst, dropout; Rate, Chance, Rate Sync). **Chamber** (small metallic reverb or Cathedral).
- Mix, Output, Ceiling, Delta Solo, tempo sync, 16 presets. Latency 72 samples. About 4% of a core.
- Editor (1.1.0): map of a centre gear (AWAKE) with four small gears and twelve vocoder-band bars; pages VOICE, CANT, GLITCH, DEPTH, CHAMBER, OUTPUT.
- Engine trims are set by RMS, not by ear.

**1.6:** *Voice Type* retunes the vocoder bands for low, high, child and whispered voices (Any is the original). *Might* adds the kit Slam stage and sub weight to the machine voice only.

## Harbinger - rise and impact
Makes the rise and the impact for trailers, games and film. One render is Build, an optional Pre-hit gap, the Hit and the Tail; the hit lands exactly at **Length** (seconds, or bars of the host tempo).
- Ring: Character (Cinematic, Horror, Fantasy, Sci-fi, Epic Drums, Bass Drop), Length, Intensity, Weight, Tail, Spread. Drawer: Brightness, Pre-hit gap, Length unit and Bars, Own sound (ARM INPUT or a dropped file layered into the hit), File format, Start with host, Output, Ceiling, NEW SEED.
- Build layers, each with its own spatial design: noise sweep orbiting and converging on the front; Shepard rise starting wide in the rears and narrowing to the front; accelerating pulses travelling back to front; reverse swell (the hit's reverb, rendered and reversed, a different line in every speaker); sub swell on front L/R plus LFE; metal scrape.
- The gap cuts the build, adds a reverse wash with independent noise per speaker, then drops to exact silence.
- Hit: sub boom (front L/R in quadrature plus a separately filtered LFE), crack with independent noise per front speaker plus a surround pressure burst, modal body with each mode placed separately, your own sound, and an Fdn8 tail with a different line in every speaker that opens wide.
- Stereo, binaural, 5.1 and 7.1. The file is rendered in the background in the track's layout (or the chosen File format) and dragged from the chip. 7.1 WAV order: L R C LFE Lsr Rsr Lss Rss.
- Tested offline: hit timing to the sample, LFE >99% below 150 Hz, mono fold-down within -0.1 to +2.7 dB of stereo, no two non-LFE channels above 0.73 correlated. Unlimited peak reaches about 1.6; the limiter works at the hit. Tune first by ear: layer gains in `Core::control` / `hit`, tail gain, orbit rates, the `kChars` table. Check the 7.1 channel order in a DAW.
- Editor (1.1.0): pages BUILD, HIT, TAIL, SPACE, OUTPUT; a layer timeline and a circular 7.1 speaker map with a live dot per layer.
- **Editable routes:** per route (noise, shep, pulse, rev, scrape, crack, body, tail) Motion (Auto, Static, Orbit cw / ccw, Converge, Diverge, Front-to-back, Back-to-front), start and end angle and distance, and Width, plus `sub_width` and `boom_width`. Select a layer on the map, timeline or list, drag its START and END handles, double-click to reset; RESET ROUTE / RESET ALL on SPACE. Defaults (Auto) are the composed design, bit-identical to 1.0.0. Sub swell and Boom stay on the front pair plus LFE and only take Width. Edits apply to the next audition or render.

**Harbinger 1.13:** *Thick* is a master stage (parallel squash, warm low end, low shelf) for a denser, more cinematic render; 0 is the composed sound.
