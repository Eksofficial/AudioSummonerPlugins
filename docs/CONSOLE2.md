# Console II

The second set of slate consoles (`plugins/console2/`): Warden, Vault and Fray. Same kit, skin, page 2 EXTRAS, Link rings, drop-down choice keys and
surround support (mono through 7.1) as the first Console set (`plugins/console/`). Paid, 25 USD each; bundle key `console2` (product 207).

## Warden (1.0.0): gate / expander, de-esser, limiter
The chain runs gate, de-esser, then limiter. The sound is delayed 5 ms (2 for the gate's look-ahead, 3 for the limiter's), reported to the host.
- **Gate / Expander:** Off, Gate (closes to Range) or Expander (by Ratio). A sidechain high-pass and low-pass, Threshold, Hysteresis, Hold, Attack, Release.
- **De-esser:** Split Band (turns the sibilant band down), Wide Band (turns the whole sound down), Clicks (softens short bright bursts: mouth clicks, cable ticks).
  Frequency, Width, Threshold, Ratio, Range, Attack, Release; Listen plays the band; Find the S moves the band to where the hiss is (three detectors, 5, 7 and 9.5 kHz).
- **Limiter:** Input push, Ceiling, Release (or Auto Release: faster after a lone peak, slower after a long loud passage), Character (Clean, Soft clip, Warm), Link,
  Safe Export (ceiling can never be above -1 dB). True peak is found between samples (a cubic through four samples).
- **Link:** 100 % makes every channel follow the loudest: the limiter turns all channels down together, the gate and de-esser follow the loudest channel's level.
- **Report:** the highest peak, the most the limiter took off, the momentary loudness, where the de-esser listens. RESET REPORT clears it.
- **Surround:** mono, stereo, 5.1 and 7.1; the LFE is left alone by the gate and de-esser unless switched on, always counted by the limiter.
Not done: a batch pass over a folder, loudness targets beyond Safe Export.
