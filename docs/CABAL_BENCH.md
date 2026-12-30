# Cabal Bench

Two test tools for judging Cabal's parts one at a time. Not for sale: no website page, manual or licence.
They run Cabal's own processor, engine and panels (`plugins/instruments/Cabal/Source`, `CABAL_BENCH=1`), so a fix made
there is a fix in Cabal. The window is `CabalBench.cpp`.

The window is one column (622 wide): Source, Filter or Effect in the main panel, one at a time (in Filter and Effect the source
keeps playing as set on Source), one modulator panel (ENV 1, ENV 2, LFO 1, LFO 2), then the keyboard or the track controls.

| | Cabal Bench (instrument) | Cabal Bench FX (track effect, `CABAL_FX=1`) |
|---|---|---|
| Source | one of the 13, on one layer | none |
| Filter | Cabal's two filters after the source | on the track |
| Effect | one of the ten after the source | on the track |
| ENV | 1 is the volume, 2 is free | both free, restarted by hits louder than Hit level |
| LFO | 2 | 2, running all the time |

- Drag an envelope or LFO tab onto a dial to move it; right-click the dial to change or remove it.
- **Clean bench** switches everything off again. Module presets (the source's and the effect's) are Cabal's own, in the same folders.
- Off on the bench: ties, the other effects, sends, Impact, the low clean-up and mono bass. Cabal's output limiter stays.
- On a track a muted silent note is always held, so that the LFOs run with nothing playing; the track goes into the effects
  (Cabal FX only let it join after them). Test: `tests/bench_test.cpp`.
- Build: `Build Selected` (CabalBench CabalBenchFX), `Build Instruments` or `Build Set 5`.
