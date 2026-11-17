# Coven

*A layer-stack coordinator for sound effects: every layer finds the others and gives way, so the stack is clean, in step and in phase.*

**8** roles, Impact to Master · **24** bands carved, per layer · **22** presets · **Key** one-time, works offline

## What it is

Coven is a layer-stack coordinator for sound-effect layering. One instance per layer track (Impact, Body, Tail, Air, Sub, Texture) and an optional Master on the bus: the layers carve each other's spectrum, share the low end, line up in time, fix polarity, and a plain verdict names what is left, with fix buttons.


## Install

1. Copy Coven.vst3 into C:\Program Files\Common Files\VST3.
2. Rescan plugins in your DAW.
3. Insert one on every layer track of one effect.

## First minute

1. Pick each layer's Role and give all of them the same Group.
2. Same process hosts need nothing more; Bitwig and sandboxed hosts: set hosting to Within Bitwig or Together, or send pre-FX audio to each instance's sidechain and set Link to Sidechain.
3. Turn up Role Shape on card V to fit each layer into its role's range; read lost / made up on card VI and use Make-up if it got quieter.
4. Play the effect, read the verdict and press the fix buttons.
5. On a Master instance, CAPTURE a bounce of the stack and drag it to a track.

## Good to know

- Fixed latency 21.3 ms at 48 kHz.
- Host blocks up to 2048 samples for exact, repeatable results.
- The sidechain does not know the other layers' roles.
- Licensed: paste your key in the window (works offline).

## More

The full manual is in Coven_Manual.pdf. Questions and updates: audiosummoner.com.


Audio Summoner · audiosummoner.com
