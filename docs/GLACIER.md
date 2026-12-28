# Glacier

Your sound rings inside another, and that ring can be frozen and slid up or down in pitch. In `plugins/alternative/Glacier`, wide Hand
window (frame 3), plugin code `Glac`. Mono, stereo, binaural, 5.1, 7.1. Free for now. It took Hailstone's place and keeps its colours.

## Signal path
input -> convolved with the ice, plus the frozen moment -> Current (feedback) into the shifter or ring modulator -> width and speakers
-> duck, distance, mix -> limiter.

## The ice
- Your sound (memory slot 0, up to 8 s, dropped or armed) or Crack, Drip, Glass, Slab, Frost (made in `GlacierIce.h`, the same every time).
- Start, Length, Stretch (25 to 400 %), Reverse, Melt. The result is at most 8 s and is scaled to unit energy.
- A change is rendered into a spare bank a little each block and faded in over 2048 samples, so it never clicks or stalls.
- With "Your sound" chosen and nothing loaded, Glass is used.

## Freeze, shift, Current
- Freeze plays the spectrum of the moment (4096 samples of the ice) with new phases each time; it sounds with no input, at least as
  loud as the ring was. Drift wanders. The seed (RE-ROLL) changes the phases and the wander.
- Shift moves every frequency by Shift x Range (20, 200 or 2000 Hz); Ring mixes with a tone of that pitch. Split moves the right and the
  rear speakers by other amounts.
- Current feeds the shifted ring back after Tide, through Tone and Low cut, up to 95 %. It always dies away.

## Engine
`GlacierConv.h`: two-stage partitioned convolution (128 and 2048 samples), the long blocks' work spread over sixteen short ones.
Latency 128 samples plus the limiter. About 25 MB at 96 kHz. `restart()` instead of a second copy of the engine for Lock Randomness.

## Test
`tests/t_glacier.cpp`: the convolver against a direct one, every ice at 44.1 and 96 kHz in every layout, the Current at 95 %, the shift's
pitch, Freeze, changing the ice under a tone, seeds and restart, CPU, every preset and the export. All on synthetic sound.

## Not in it
A live second track as the ice (a changing sound needs another engine; the kit has a sidechain input to start from).
