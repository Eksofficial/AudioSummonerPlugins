#pragma once
// Cabal: factory presets, whooshes. How they are written: CabalPresets.h. Lane 1 is where the sound is from left to right, lane 2 how near or how strong it is.
namespace cnc::factory
{
    inline const char* const kWhooshes[] = {
R"(Blade Pass
A long blade parts the air with a low shove, passes, and rings off to the right. Try Heavy and Steel.
sword, swing, air, fast
main -0.4
layer Air: Legion / Tuned noise, Filter 55, Clock 80, Resonance 45, pan -85, mix 0, level -0.6, octave 1, velocity 90, amp 0.005 1 100 0.1
layer Edge: Iron / Bar / Steel / Stick / Rings on, Hardness 85, Decay 3, Damping 12, Place 20, pan -95, mix -3, level 2.0, octave 2, velocity 90, amp 0.12 1 100 0.4, Noise 0
layer Body: Idol, Level 1 0, Noise 100, Colour 0.6, pan -80, mix -11, level -11.4, velocity 90, amp 0.01 1 100 0.1
tie Air > Edge excite 100, own 0, colour 6
tie Edge > Air ring 70, bias 40
filter 1: State low to high, cutoff 700, reso 35, character 50
route lane 2 > f1.cutoff to 4800
route lane 2 > Air.Resonance to 80
route lane 1 > Air.pan to 85
route lane 1 > Edge.pan to 95
route lane 1 > Body.pan to 80
set filter balance 40
fx Reverb: Room, size 14, decay 0.6, mix 10
gesture 0.55: once, key C3, pitch 0:-5 0.45:5 0.6:2 1:-7, level 0:0 0.42:1:0.4 0.55:0.85 1:0:-0.3, lane 1 0:0 0.35:0.1 0.65:0.9 1:1, lane 2 0:0 0.45:1 1:0.1
macro Steel: Edge.level by 9, Edge.Hardness to 100, Air.level by -10
macro Heavy: Body.level by 9, Body.Colour to 0, f1.cutoff to 260
macro Whistle: f1.reso to 95, Air.Resonance to 100, f1.character to 15
macro Bright: Air.octave to 3, f1.cutoff to 2600
macro Room: Reverb.mix to 55, Reverb.decay to 2.5
macro Tremble: Edge>Air.amount to 100, Edge>Air.bias to 0
macro Dull: Air.High cut to 700, Edge.level by -20, Body.Colour to 0
macro Saw: Air.Grit to 100, Air.Blend to 100, Air.level by 5, Under.level by -6
random 2: rate 2.00, smooth 47, seed 140
route random 2 > f1.cutoff 6, both
route random 2 > Air.fine 5, both
route random 2 > Edge.fine -7, both
route random 2 > Body.level 4, both
lfo 6: Sine, rate 0.403, phase 235
route lfo 6 > f1.cutoff 5, both
fx Drive: Tape, amount 4, bias 22
set Drift 12, Analog 24, Voice spread 18
layer Under: Idol, Shape 1 0, Level 1 100, octave -1, pan -60, level -50.0, velocity 90, amp 0.02 1 100 0.15, to effects
layer Whuff: Idol, Level 1 0, Noise 100, Colour 0, level -37.8, velocity 90, amp 0.02 1 100 0.15, to effects
route lane 2 > Under.level 40
route lane 2 > Whuff.level 45
route lane 1 > Whuff.pan to 70
route lane 1 > Under.pan to 50
set Epic 56
set Voices 11
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 24, OTT 42
)",
R"(Cloak Turn
Heavy cloth thrown round a shoulder: a deep billow and two flaps. Try Flaps and Leather.
cloth, fabric, movement, close
main -0.3
layer Cloth: Idol, Level 1 0, Noise 100, Colour 1.2, pan -70, mix 0, level 2.0, velocity 90, amp 0.01 1 100 0.1, to f1
layer Flap: Legion / Hand drum, Skin 15, Hit 45, Damping 75, pan 60, mix -5, level -0.9, octave -1, velocity 90, amp 0.001 1 100 0.1, to f2
layer Rustle: Legion / Shakers, Object 10, Shake 45, Decay 90, mix -5, level 0.5, velocity 90, amp 0.05 1 100 0.1, to f1
layer Beat: Idol, Shape 1 3, Level 1 100, key follow 0, amp 0 0.17 0 0.02, loop, mute
tie Beat > Flap strike 70, own 0, threshold -40, hold 90, before 6
tie Flap > Cloth vocode 45, bands 12, release 140

lfo 1: Triangle, rate 9, phase 40, rise 0.05
route lfo 1 > Cloth.level 22, both, via lane 2
route lane 2 > Cloth.Colour to 2.1
route lane 1 > Cloth.pan to 70
route lane 1 > Flap.pan to -60
filter 1: OTA band-pass, cutoff 650, reso 15, character 30, drive 4
filter 2: Ladder low-pass 12, cutoff 1400
route lane 2 > f1.cutoff to 1900
set filter routing Parallel
fx Reverb: Room, size 7, decay 0.35, mix 9
gesture 0.8: once, key C3, pitch 0:0 0.4:4 1:-3, level 0:0 0.2:0.7 0.45:1 0.7:0.5 1:0, lane 1 0:0.1 0.5:0.7 1:1, lane 2 0:0.1 0.4:1 1:0.2
tie Beat > Rustle strike 80, own 30, threshold -40, hold 90, before 6
macro Flaps: Flap.level by 8, Beat.decay to 0.08, f2.cutoff to 6000
macro Leather: f1.cutoff to 300, Cloth.Colour to 0.3
macro Silk: f1.cutoff to 3500, Flap.level by -20
macro Rustle: Rustle.level by 12, Cloth.level by -8
macro Wind: lfo 1.depth to 0, Flap>Cloth.amount to 0, f1.reso to 70
macro Hall: Reverb.mix to 55, Reverb.size to 40, Reverb.decay to 2
macro Buzz: lfo 1.rate to 45, Cloth.level by 4, Billow.level by -12
macro Coarse: f1.drive to 24, Cloth.drive to 24, f1.level to -8, Rustle.level by 5, Flap.level by 5
random 2: rate 2.12, smooth 55, seed 500
route random 2 > f1.cutoff 2, both
route random 2 > Cloth.fine 9, both
route random 2 > Flap.fine -9, both
route random 2 > Rustle.level 5, both
set Drift 15, Analog 27, Voice spread 10
layer Billow: Idol, Level 1 0, Noise 100, Colour 0, pan -40, level -34.9, velocity 90, amp 0.03 1 100 0.15, to effects
layer Weight: Legion / Hand drum, Skin 40, Hit 25, Damping 45, level 0.6, octave -2, delay 0.33, velocity 90, amp 0.004 0.45 0 0.2, to effects
route lane 2 > Billow.level 35
route lane 1 > Billow.pan to 45
set Epic 42, Scale 2
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Ricochet, mix 15
set Bass 24, OTT 42
)",
R"(Club Swing
A tree trunk swung past your chest: a wall of pressure and a gust as it goes by. Try low keys and Growl.
heavy, low, swing, monster
main 0.3
layer Push: Legion / Wandering wave, Points 60, Height walk 45, Time walk 35, pan -55, mix 0, level 2.0, octave -3, velocity 90, Low cut 35, amp 0.02 1 100 0.15
layer Air: Idol, velocity 90, Level 1 0, Noise 100, Colour 0.2, pan -80, mix -3, level -2.7, amp 0.02 1 100 0.15
layer Bore: Breath / Flute, Pressure 0.7, Hiss 80, Bell 90, pan -80, mix -7, level -9.4, octave -2, velocity 90, amp 0.1 1 100 0.2
tie Air > Bore excite 100, own 0
tie Push > Air ring 100, bias 10
tie Push > Bore fm 30, range 4, tone 700
filter 1: Ladder low-pass 24, cutoff 160, reso 30, drive 8, character 40
route lane 2 > f1.cutoff to 1300
route lane 1 > Push.pan to 55
route lane 1 > Air.pan to 80
route lane 1 > Bore.pan to 80
fx Compressor: threshold -22, ratio 3, attack 20, release 120, makeup 4
fx Reverb: Cave, size 18, decay 0.9, mix 12
gesture 0.95: once, key C3, pitch 0:-4 0.5:6 0.62:3 1:-8, level 0:0 0.5:1:0.5 0.62:0.9 1:0, lane 1 0:0 0.4:0.15 0.65:0.9 1:1, lane 2 0:0 0.52:1 1:0
macro Growl: Push.level by 6, Push.Height walk to 100, f1.drive to 22
macro Mass: Push.octave to -4, Push.level by 5
macro Air: Air.level by 9, f1.cutoff to 420
macro Hollow: Bore.level by 9, f1.reso to 65
macro Near: Compressor.ratio to 10, Compressor.threshold to -30, Compressor.makeup to 14, f1.cutoff to 420
macro Cave: Reverb.mix to 60, Reverb.decay to 5
macro Flutter: Bore.Growl to 100, Bore.Vibrato to 100, Push.Time walk to 100
macro Thin: Push.level by -24, Bore.octave to 0
random 2: rate 2.50, smooth 46, seed 268
route random 2 > f1.cutoff 6, both
route random 2 > Push.fine 9, both
route random 2 > Air.fine -7, both
route random 2 > Bore.level 4, both
lfo 6: Sine, rate 0.333, phase 176
route lfo 6 > f1.cutoff 6, both
fx Drive: Tape, amount 5, bias 23
set Drift 10, Analog 24, Voice spread 13
layer Chest: Idol, Shape 1 0, Level 1 100, octave -2, pan -40, level -33.6, velocity 90, amp 0.03 1 100 0.2, to effects
layer Gust: Idol, Level 1 0, Noise 100, Colour 1.1, velocity 90, pan -80, level -34.1, amp 0.03 1 100 0.2, to effects
layer Buffet: Legion / Bass drum, Attack 10, Brightness 25, Decay 45, level -4.0, octave -2, delay 0.47, velocity 90, amp 0.02 0.6 0 0.3, to effects
route lane 2 > Chest.level 35
route lane 2 > Gust.level 45
route lane 1 > Gust.pan to 80
route lane 1 > Chest.pan to 40
route velocity > f1.cutoff 30
set Epic 61
set Voices 5
set Bass 24, OTT 42
)",
R"(Passing Ghost
Something that was once a voice goes by on a cold, deep wake. Try long lengths and Words.
ghost, voice, horror, eerie
main -2.7
layer Wind: Legion / Tuned noise, Filter 35, Clock 95, Resonance 20, pan -80, mix -4, level 2.0, octave 1, velocity 90, amp 0.05 1 100 0.4
layer Throat: Choir / Tenor / Breath / from U / to A, Count 3, Scatter 30, Air 75, Glide 700, pan -90, mix 0, level 1.1, velocity 90, amp 0.15 1 100 0.5
layer Child: Choir / High / Soft / from I / to O, Count 2, Scatter 20, Air 60, Vibrato 55, Rate 6.4, pan 80, mix -10, level -11.6, velocity 90, amp 0.3 1 100 0.5
layer Glow: Legion / Harmonics, Bumps 40, Harmonic 55, Width 30, mix -14, level -5.8, octave 1, velocity 90, amp 0.3 1 100 0.6
tie Wind > Throat vocode 80, bands 24, unvoiced 40
tie Throat > Glow vocode 65, bands 28, formant 4
tie Throat > Child ring 35, bias 50
filter 1: Whisper, cutoff 1400, reso 40, character 55, mix 45
route lane 2 > Throat.Vowel to 100
route lane 2 > f1.cutoff to 3600
route lane 1 > Throat.pan to 90
route lane 1 > Wind.pan to 80
route lane 1 > Child.pan to -80
fx Afterimage: fade 3.5, smear 70, focus -45, bend -30, mix 45
fx Reverb: Hall, size 50, decay 4.5, mix 32
gesture 1.8: once, key C3, pitch 0:3 0.4:2 0.6:-1 1:-5, level 0:0 0.45:1:0.3 0.6:0.8 1:0, lane 1 0:0.05 0.45:0.4 0.6:0.75 1:1, lane 2 0:0 0.5:1 1:0.15
macro Words: lfo 1.depth to 100, lfo 2.depth to 100
macro Air: Wind.level by 8, Throat.Air to 100
macro Child: Child.level by 10
macro Image: Afterimage.mix to 95, Afterimage.fade to 14
macro Demon: Throat.Throat to -12, Throat.octave to -1, Child.octave to -1
macro Glass: Glow.level by 12, Glow.octave to 2
macro Dry: Reverb.mix to 0, Afterimage.mix to 0
macro Choke: f1.reso to 95, f1.mix to 100
lfo 1: Square, rate 7.3, smooth 30, depth 0
lfo 2: Triangle, rate 2.9, depth 0
route lfo 1 > Throat.Vowel 55, both
route lfo 2 > Throat.Open 70, both
route lfo 1 > Wind.level -25
random 2: rate 2.50, smooth 54, seed 614
route random 2 > f1.cutoff 6, both
route random 2 > Wind.fine 6, both
route random 2 > Throat.fine -5, both
route random 2 > Glow.level 3, both
lfo 6: Sine, rate 0.287, phase 230
route lfo 6 > f1.cutoff 8, both
fx Drive: Tape, amount 5, bias 26
set Drift 12, Analog 31, Voice spread 16
layer Wake: Legion / Falling grains, Scatter 60, Grains 45, Direction 30, pan -70, level -24.6, octave -3, velocity 90, amp 0.3 1 100 0.8, to effects
layer Depth: Idol, Shape 1 1, Level 1 100, octave -2, pan -50, level -41.7, velocity 90, amp 0.3 1 100 0.6, to effects
route lane 2 > Wake.level 30
route lane 2 > Depth.level 30
route lane 1 > Wake.pan to 70
set Epic 71, Scale 6
set Voices 11
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 24, OTT 42
)",
R"(Arrow Near
An arrow rips past the ear: a tight thump of air, then feathers buzzing away. Try pairs a third apart, and Volley.
arrow, flyby, small, fast
main 0.4
layer Shaft: Breath / Flute, Pressure 0.9, Hiss 90, Chiff 60, Bell 14, pan -100, mix -2, level 0.5, octave 1, velocity 90, amp 0.01 1 100 0.06
layer Feather: Legion / Pulse voice, Formant 60, Pulse 25, Clusters 45, pan -100, mix -3, level 2.0, octave -1, velocity 90, amp 0.01 1 100 0.06
layer Air: Idol, Level 1 0, Noise 100, Colour 1.8, pan -100, mix 0, level 0.8, velocity 90, amp 0.01 1 100 0.06
tie Feather > Air vocode 60, bands 24
tie Feather > Shaft fm 80, range 12
lfo 1: Sine, rate 31
route lfo 1 > Shaft.pan 20, both
filter 1: State high-pass, cutoff 500, reso 20
route lane 2 > f1.cutoff to 1500
filter 2: Phaser 4, cutoff 2400, reso 40, mix 60
route lane 1 > f2.cutoff to 500
route lane 1 > Air.pan to 100
route lane 1 > Shaft.pan to 100
route lane 1 > Feather.pan to 100
fx Delay: Clean, ms, 1 time 0.08, 1 level 100, 2 time 0.19, 2 level 85, 3 time 0.27, 3 level 60, 1 pan 60, 2 pan -70, feedback 0, mix 0
fx Reverb: Hall, size 30, decay 1, mix 8
gesture 0.42: once, key C3, pitch 0:4 0.4:3 0.6:-4 1:-7, level 0:0 0.45:1:0.7 0.56:0.9 1:0:-0.5, lane 1 0:0.05 0.4:0.15 0.6:0.85 1:1, lane 2 0:0 0.5:1 1:0.2
macro Volley: Delay.mix to 50
macro Feathers: Feather.level by 9, Air.level by -14, Feather.octave to 0
macro Bolt: Feather.octave to -2, Shaft.octave to 0, f1.cutoff to 130
macro Sizzle: Air.Colour to 3, Air.drive to 24
macro Field: Reverb.mix to 50, Reverb.decay to 4
macro Wobble: lfo 1.rate to 12, Shaft.Vibrato to 100, Shaft.Growl to 100, Shaft.level by 11, Feather.level by -10, f2.mix to 100
macro Whistler: Shaft.level by 14, Shaft.Hiss to 0, Air.level by -12
macro Phase: f2.reso to 92, f2.mix to 100
random 2: rate 2.12, smooth 51, seed 407
route random 2 > f1.cutoff 5, both
route random 2 > Shaft.fine 6, both
route random 2 > Feather.fine -8, both
route random 2 > Air.level 5, both
lfo 6: Sine, rate 0.264, phase 4
route lfo 6 > f1.cutoff 7, both
fx Drive: Tape, amount 5, bias 22
set Drift 9, Analog 23, Voice spread 10
layer Zip: Idol, Level 1 0, Noise 100, Colour 0.4, pan -80, level -50.0, velocity 90, amp 0.01 1 100 0.06, to effects
layer Thup: Idol, Shape 1 0, Level 1 100, octave -1, pan -30, level -50.0, velocity 90, amp 0.01 1 100 0.08, to effects
route lane 2 > Zip.level 45
route lane 2 > Thup.level 45
route lane 1 > Zip.pan to 80
set Epic 42, Scale 1.5
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 24, OTT 42
)",
R"(Furnace Breath
A sheet of fire whoomphs up and rolls over your head, crackling. Try Crackle, and long lengths for a flame thrower.
fire, flame, burning, wide
main -0.2
layer Roar: Idol, Level 1 0, Noise 100, Colour 1.0, velocity 90, pan -60, mix 0, level -5.6, amp 0.03 1 100 0.5
layer Tongue: Legion / Wandering wave, Points 90, Height walk 85, Time walk 95, pan -50, mix -7, level -14.9, octave -3, velocity 90, amp 0.05 1 100 0.5
layer Crackle: Legion / Sparks, Scatter 95, Density 75, Filter 90, drive 22, octave 3, mix -4, level 2.0, velocity 90, amp 0.1 1 100 0.7, to f2
layer Rush: Legion / Tuned noise, Filter 25, Clock 90, Resonance 5, pan -80, mix -8, level -11.3, octave 1, velocity 90, amp 0.1 1 100 0.5
tie Tongue > Roar ring 95, bias 10, rectify 40
tie Tongue > Rush ring 55, bias 20
tie Crackle > Roar excite 60, colour 5
random 1: rate 13, smooth 70
route random 1 > Roar.level -28
route random 1 > f1.cutoff 18, both
filter 1: OTA low-pass 12, cutoff 380, reso 20, drive 10, character 50
filter 2: State high-pass, cutoff 1400
route lane 2 > f1.cutoff to 3400
route lane 1 > Roar.pan to 60
route lane 1 > Rush.pan to 80
route lane 1 > Tongue.pan to 50
set filter routing Parallel
fx Drive: Tube, amount 12, mix 80
fx Reverb: Cave, size 30, decay 1.4, mix 14
gesture 1.7: once, key C3, pitch 0:-4 0.45:3 1:-6, level 0:0 0.3:0.75:0.3 0.5:1 0.75:0.55 1:0, lane 1 0:0.1 0.5:0.5 1:1, lane 2 0:0.05 0.45:1 1:0.1
macro Crackle: Crackle.level by 3, Crackle.Density to 95, Roar.level by -8
macro Dragon: Tongue.level by 7, Tongue>Roar.bias to 0, Tongue>Roar.amount to 100
macro Gas: Rush.level by 10, Rush.Resonance to 70
macro Dark: f1.cutoff to 90, Rush.High cut to 700
macro Calm: Tongue>Roar.amount to 0, Crackle.level by -24, Roar.Colour to 0.2
macro Tunnel: Reverb.mix to 60, Reverb.decay to 6
macro White: f1.cutoff to 2500, Roar.Colour to 2
macro Burnt: Drive.amount to 36, Drive.output to -8
random 2: rate 2.00, smooth 69, seed 844
route random 2 > f1.cutoff 5, both
route random 2 > Roar.fine 8, both
route random 2 > Tongue.fine -6, both
route random 2 > Rush.level 3, both
lfo 6: Sine, rate 0.264, phase 256
route lfo 6 > f1.cutoff 6, both
set Drift 11, Analog 24, Voice spread 16
layer Belly: Idol, Shape 1 0, Level 1 100, octave -2, level -41.4, velocity 90, amp 0.1 1 100 0.5, to effects
layer Whoomph: Legion / Bass drum, Attack 5, Brightness 30, Decay 70, level -3.6, octave -2, delay 0.6, velocity 90, amp 0.05 1.4 0 0.5, to effects
route lane 2 > Belly.level 30
set Epic 71, Scale 4
set Voices 5
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 24, OTT 42
)",
R"(Reverse Tide
Everything is pulled back into one point, then cut. Put it before a hit; try Pull.
reverse, suck, transition, trailer
main 0.1
layer Tide: Idol, Level 1 0, Noise 100, Colour 0.8, velocity 90, pan -60, mix -2, level -1.7, amp 0.1 1 100 0.03
layer Cymbal: Legion / Cymbal, Colour 60, Tone 55, Spread 40, pan 60, mix -1, level 2.0, velocity 90, amp 0.2 1 100 0.03
layer Strings: Legion / String machine, Chord 30, Filter 45, Registers 60, mix -6, level 0.9, octave -1, velocity 90, amp 0.3 1 100 0.03, voices 2
layer Under: Legion / Folded sine, Fold 45, Curve 40, mix -6, level -7.5, octave -2, velocity 90, amp 0.3 1 100 0.02, to effects
tie Cymbal > Strings vocode 85, bands 32
tie Under > Tide ring 90, bias 15
tie Strings > Under fm 35, range 4
filter 1: Ladder low-pass 12, cutoff 240, reso 25
route lane 2 > f1.cutoff to 9500
route lane 2 > Under.Fold to 90
route lane 1 > Tide.pan to 60
route lane 1 > Cymbal.pan to -60
fx Chorus: Flanger, rate 0.05, depth 5, delay 4, feedback 60, mix 30
route lane 2 > Chorus.delay to 0.6
fx Reverb: Plate, size 20, decay 0.5, mix 10
set voice spread 0
gesture 2: once, exact, key C3, pitch 0:-7 0.7:-3 1:9, level 0:0.05 0.6:0.4:-0.3 0.955:1 1:0, lane 1 0:0 0.5:0.7 1:1, lane 2 0:0 0.7:0.4 1:1
macro Pull: Under.level by 6, Under.octave to -3, Under.semitone to 12
macro Pitch: Strings.level by 9, Strings.octave to 0
macro Flange: Chorus.mix to 90, Chorus.feedback to 90
macro Metal: Cymbal.level by 9, Cymbal.Tone to 85
macro Dark: Cymbal.level by -20, Tide.Colour to 0, Strings.Filter to 10
macro Wash: Reverb.mix to 65, Reverb.decay to 4
macro Sour: Strings.Chord to 75, Strings.detune to 80, Strings.fine to 70, Strings.level by 7, Cymbal>Strings.amount to 0
macro Hollow: f1.reso to 85
random 2: rate 2.12, smooth 68, seed 658
route random 2 > f1.cutoff 6, both
route random 2 > Tide.fine 8, both
route random 2 > Cymbal.fine -9, both
route random 2 > Under.level 4, both
lfo 6: Sine, rate 0.264, phase 154
route lfo 6 > f1.cutoff 4, both
fx Drive: Tape, amount 4, bias 23
set Drift 10, Analog 28, Voice spread 8
layer Deep: Idol, Shape 1 0, Level 1 100, octave -2, level -7.9, velocity 90, amp 1.9 1 100 0.02, curve -40, to effects
set Epic 42
set Voices 6
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 24, OTT 42
)",
R"(Leather Wing
Two deep beats of a great wing over your head. Try Bones and Thump; long keys do not matter.
wing, dragon, flap, creature
main -1.5
layer Skin: Idol, velocity 90, Level 1 0, Noise 100, Colour 0.5, pan -60, mix 0, level -14.0, amp 0.005 1 100 0.2
layer Drum: Iron / Drum / Skin / Hand, Hardness 25, Contact 6, Decay 0.5, Size -12, mix -5, level 2.0, delay 0.17, velocity 90, amp 0.001 1 100 0.3, to f2
layer Creak: Strings / Bowed / Gut, Speed 5, Force 80, Rosin 80, Size -6, pan -60, mix -14, level -17.8, octave -1, velocity 90, amp 0.1 1 100 0.2, to f2
layer Air: Legion / Tuned noise, Filter 45, Clock 60, Resonance 35, pan 70, mix -6, level -17.8, velocity 90, amp 0.01 1 100 0.2

tie Drum > Air excite 60
tie Creak > Skin ring 90, bias 20
filter 1: State low-pass, cutoff 260, reso 25
filter 2: Ladder low-pass 24, cutoff 900
route lane 2 > f1.cutoff to 2300
route lane 2 > Skin.level 40
route lane 2 > Air.level 45
route lane 1 > Skin.pan to 60
route lane 1 > Air.pan to -70
route lane 1 > Creak.pan to 60
set filter routing Parallel
fx Drive: Transformer, amount 8
fx Reverb: Hall, size 45, decay 1.6, mix 14
gesture 1.5: once, key C3, pitch 0:-3 0.15:4 0.45:-5 0.62:5 1:-6, level 0:0 0.14:1 0.4:0.25 0.5:0.2 0.63:0.95 1:0, lane 1 0:0.3 0.3:0.8 0.5:0.4 0.8:1 1:0.9, lane 2 0:0 0.15:1 0.42:0.1 0.5:0.1 0.63:1 1:0
layer Beat one: Legion / Bass drum, Attack 10, Brightness 30, Decay 45, level 2.2, octave -2, delay 0.17, velocity 90, amp 0.015 0.5 0 0.2, to effects
layer Beat two: Legion / Bass drum, Attack 10, Brightness 25, Decay 55, level 2.5, octave -2, semitone -3, delay 0.9, velocity 90, amp 0.015 0.8 0 0.3, to effects
layer Again: Iron / Drum / Skin / Hand, Hardness 30, Contact 6, Decay 0.6, Size -17, mix -6, level -1.4, delay 0.93, velocity 90, amp 0.001 1 100 0.3, to f2
macro Bones: Creak.level by 14, Creak.octave to 0
macro Thump: Drum.level by 9, Skin.level by -6, Air.level by -10
macro Bat: Skin.Colour to 2.2, f1.cutoff to 900, Drum.Size to 5
macro Feather: Drum.level by -20, Skin.level by -8, Air.level by 6, Creak.level by -20
macro Sky: Reverb.mix to 55, Reverb.decay to 5
macro Wet: Drum>Air.amount to 100, Air.Resonance to 95, Air.level by 10, Skin.level by -5
macro Rip: Drive.amount to 34, Drive.output to -6
macro Far: f1.cutoff to 90, f2.cutoff to 250
random 2: rate 2.88, smooth 51, seed 160
route random 2 > f1.cutoff 5, both
route random 2 > Skin.fine 7, both
route random 2 > Drum.fine -6, both
lfo 6: Sine, rate 0.310, phase 31
route lfo 6 > f1.cutoff 7, both
set Drift 9, Analog 28, Voice spread 15
set Epic 61
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Arrow Volley, mix 15
set Bass 24, OTT 42
)",
R"(Data Sweep
A clean scan line sweeps the screen over a soft low hum. Try Steps and high keys for menus.
sci-fi, scan, clean, digital
main 0.6
layer Line: Legion / Comb saw, Resonance 60, Comb pitch 30, Source 60, pan -90, mix 0, level 2.0, octave -1, velocity 90, amp 0.02 1 100 0.15
layer Bits: Legion / Toy keys, Mangle 50, Crush 45, Clock 60, pan -90, mix -7, level -8.7, octave 1, velocity 90, amp 0.05 1 100 0.15
layer Hiss: Legion / Tuned noise, Filter 80, Clock 70, Resonance 70, pan 90, mix -6, level -7.8, octave 2, velocity 90, amp 0.02 1 100 0.15
tie Bits > Line fm 30, range 4
tie Bits > Hiss ring 80
steps 1: rate 1/64, values 0 0.7 0.3 1 0.2 0.8 0.5 0.9
route steps 1 > Bits.semitone 40, both
route lane 2 > Line.Comb pitch to 95
route lane 2 > Hiss.Clock to 100
filter 1: Comb plus, cutoff 180, reso 55, character 15, mix 55
route lane 1 > f1.cutoff to 2600
route lane 1 > Line.pan to 90
route lane 1 > Bits.pan to 90
route lane 1 > Hiss.pan to -90
fx EQ: Low cut 160 0 0.7, High shelf 8000 3 0.7
fx Delay: Clean, ms, Ping-pong, 1 time 0.15, 1 level 80, feedback 35, mix 16
fx Reverb: Plate, size 12, decay 1.2, mix 14
gesture 0.75: once, key C3, pitch 0:-12 0.7:7:0.3 1:12, level 0:0 0.2:0.6 0.7:1 1:0, lane 1 0:0 1:1, lane 2 0:0 0.8:1 1:0.8
macro Steps: Bits.level by 10, Line.level by -6
macro Teeth: f1.reso to 92, f1.mix to 100
macro Glitch: Bits>Line.amount to 100, Bits>Line.range to 14, Bits.Crush to 90
macro Air: Hiss.level by 9
macro Echo: Delay.mix to 60, Delay.feedback to 75
macro Deep: Line.octave to -3, Bits.octave to -1, EQ.1 freq to 30
macro Soft: Line.High cut to 1200, Hiss.level by -18, Bits.level by -12
macro Space: Reverb.mix to 60, Reverb.decay to 5
random 2: rate 2.38, smooth 52, seed 237
route random 2 > f1.cutoff 6, both
route random 2 > Line.fine 7, both
route random 2 > Bits.fine -8, both
route random 2 > Hiss.level 4, both
lfo 6: Sine, rate 0.380, phase 293
route lfo 6 > f1.cutoff 5, both
fx Drive: Tape, amount 3, bias 24
set Drift 12, Analog 23, Voice spread 10
layer Hum: Idol, Shape 1 0, Level 1 100, octave -2, pan -60, level -12.1, velocity 90, amp 0.05 1 100 0.15, to effects
route lane 2 > Hum.level 30
route lane 1 > Hum.pan to 60
set Epic 42
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 24, OTT 42
)",
R"(Tunnel Express
A train tears through a station: a wall of air and iron slams past. Try longer lengths, and Horn.
train, vehicle, pass, huge
main -1.7
layer Wheels: Legion / Scrap metal, Object 40, Hardness 50, Damping 50, pan -90, mix 0, level -3.1, octave -1, velocity 90, amp 0.05 1 100 0.5
layer Clock: Idol, Shape 1 3, Level 1 100, key follow 0, amp 0 0.19 0 0.02, loop, mute
layer Mass: Legion / Saw crowd, Scatter 90, Density 60, Overlap 60, pan -70, mix -3, level 2.0, octave -3, velocity 90, amp 0.05 1 100 0.6
layer Wind: Idol, Level 1 0, Noise 100, Colour 0.3, pan -90, mix 0, level -4.0, velocity 90, amp 0.05 1 100 0.6
layer Horn: Breath / Reed / Slurred, Pressure 3.4, Bell 220, pan -100, mix -7, level -11.3, semitone 3, velocity 90, amp 0.15 1 100 0.3, voices 2, detune 40
layer Rail: Strings / Bowed / Steel, Speed 45, Force 70, Rosin 70, pan -100, mix -7, level -11.9, octave 1, velocity 90, amp 0.1 1 100 0.4
tie Clock > Wheels strike 85, own 0, threshold -40, before 6, hold 60
tie Mass > Wind ring 100, bias 0
tie Wheels > Rail excite 55, own 100
tie Wheels > Mass duck 35, threshold -24, slope 4, release 60
filter 1: Ladder low-pass 12, cutoff 300, reso 15, drive 6
route lane 2 > f1.cutoff to 7000
route lane 1 > Wind.pan to 90
route lane 1 > Mass.pan to 70
route lane 1 > Wheels.pan to 90
route lane 1 > Horn.pan to 100
route lane 1 > Rail.pan to 100
fx Delay: Dark, ms, 1 time 0.07, 1 level 60, 2 time 0.11, 2 level 50, 1 pan -80, 2 pan 80, feedback 40, mix 18
fx Reverb: Cave, size 50, decay 2.8, mix 24
gesture 3: once, key C3, pitch 0:2 0.4:1.8 0.6:-2.4 1:-3, level 0:0 0.35:0.6:-0.3 0.5:1 0.65:0.8 1:0:0.3, lane 1 0:0 0.4:0.1 0.6:0.9 1:1, lane 2 0:0 0.35:0.4 0.5:1 0.65:0.6 1:0
macro Horn: Horn.level by 16, Horn.Bell to 290
macro Rails: Rail.level by 12, Rail.octave to 2
macro Speed: Clock.decay to 0.09, Mass.octave to -2
macro Freight: Mass.level by 5, Mass.octave to -4, Clock.decay to 0.42
macro Tunnel: Reverb.mix to 65, Reverb.decay to 9
macro Outside: Reverb.mix to 0, Delay.mix to 0, Epic to 0
macro Muffled: f1.cutoff to 40
macro Rust: f1.drive to 24, f1.level to -12, Wheels.Grit to 100
random 2: rate 2.38, smooth 46, seed 263
route random 2 > f1.cutoff 7, both
route random 2 > Wheels.fine 7, both
route random 2 > Mass.fine -8, both
route random 2 > Rail.level 5, both
lfo 6: Sine, rate 0.287, phase 310
route lfo 6 > f1.cutoff 4, both
fx Drive: Tape, amount 4, bias 22
set Drift 16, Analog 23, Voice spread 15
layer Thunder: Idol, Shape 1 1, Level 1 100, octave -2, semitone -3, pan -60, level -24.6, velocity 90, amp 0.05 1 100 0.6, to effects
layer Blast: Idol, Level 1 0, Noise 100, Colour 0.9, pan -90, level -25.1, velocity 90, amp 0.05 1 100 0.5, to effects
route lane 2 > Thunder.level 40
route lane 2 > Blast.level 45
route lane 1 > Blast.pan to 90
route lane 1 > Thunder.pan to 50
set Epic 76, Scale 5
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 24, OTT 42
)",
R"(Sand Veil
A heavy gust drags a veil of sand across stone. Try Grit and low speeds; layer it under footsteps.
sand, wind, desert, soft
main 2.4
layer Sand: Legion / Shakers, Object 40, Shake 85, Decay 95, pan -70, mix 0, level 2.0, velocity 90, amp 0.05 1 100 0.3
layer Gust: Breath / Flute, Pressure 0.45, Hiss 100, Bell 60, mix -8, level -21.9, octave -1, velocity 90, amp 0.1 1 100 0.4
layer Dust: Codex / Shifting Sand / Spectral, Frame 20, Spread 14, Jitter 80, pan 60, mix -6, level -15.1, octave 1, velocity 90, amp 0.1 1 100 0.3
layer Bed: Idol, Level 1 0, Noise 100, Colour 1.6, pan -90, mix -5, level -17.4, velocity 90, amp 0.05 1 100 0.3
tie Sand > Dust vocode 80, bands 32, release 15
tie Gust > Sand ring 40, bias 55
tie Sand > Bed ring 70, bias 20
filter 1: State low to high, cutoff 1200, character 65, reso 15
route lane 2 > f1.cutoff to 3600
route lane 2 > Dust.Frame to 110
route lane 1 > Sand.pan to 70
route lane 1 > Bed.pan to 90
route lane 1 > Dust.pan to -60
fx Grain: size 60, density 60, scatter 500, mix 35
fx Reverb: Hall, size 40, decay 1.3, mix 10
gesture 1.6: once, key C3, pitch 0:-2 0.5:3 1:-4, level 0:0 0.4:0.9 0.55:1 0.75:0.4 1:0, lane 1 0:0 1:1, lane 2 0:0.1 0.5:1 1:0
fx Compressor: threshold -26, ratio 3, attack 10, release 120, makeup 8
macro Grit: Sand.level by 7, Bed.level by -16, Dust.level by -12
macro Wind: Gust.level by 12
macro Fine: f1.cutoff to 4500, f1.character to 100
macro Storm: Bed.level by 8, Bed.Colour to 0.3
macro Cloud: Grain.mix to 95, Grain.scatter to 1800, Grain.octaves to 60
macro Canyon: Reverb.mix to 55, Reverb.decay to 6
macro Crushed: Dust.level by 5, Dust.drive to 14, Sand.level by -10
macro Mud: Sand.High cut to 1200, Bed.Colour to 0, f1.character to 0
random 2: rate 2.00, smooth 46, seed 343
route random 2 > f1.cutoff 6, both
route random 2 > Sand.fine 7, both
route random 2 > Gust.fine -8, both
route random 2 > Bed.level 3, both
lfo 6: Sine, rate 0.356, phase 320
route lfo 6 > f1.cutoff 7, both
fx Drive: Tape, amount 3, bias 25
set Drift 16, Analog 29, Voice spread 17
layer Press: Idol, Level 1 0, Noise 100, Colour 0, pan -60, level -50.0, velocity 90, amp 0.1 1 100 0.4, to effects
route lane 2 > Press.level 18
route lane 1 > Press.pan to 60
set Epic 42
set Voices 10
fx Delay: Stones: Ricochet, mix 15
set Bass 24, OTT 42
)",
R"(Rope Swing
A heavy rope whirls overhead, thrumming low on each pass, while the key is held. Try Whistle.
rope, loop, swing, circling
main 0.5
layer Air: Legion / Tuned noise, Filter 30, Clock 70, Resonance 50, mix 0, level 2.0, velocity 90, amp 0.05 1 100 0.3
layer Hum: Breath / Flute, Pressure 0.35, Hiss 60, Bell 30, mix -7, level -9.6, octave -1, velocity 90, amp 0.05 1 100 0.3
layer Fibre: Strings / Bowed / Gut, Speed 12, Force 35, Rosin 60, mix -7, level -2.7, octave -1, velocity 90, amp 0.1 1 100 0.3
tie Air > Hum excite 100, own 0
tie Fibre > Air ring 95, bias 15
filter 1: State notch, cutoff 700, reso 30, character 30
filter 2: OTA low-pass 12, cutoff 700
route lane 2 > f2.cutoff to 5200
route lane 2 > f1.cutoff to 2600
route lane 1 > Air.pan 100, both
route lane 1 > Hum.pan 90, both
route lane 1 > Fibre.pan 90, both
fx Reverb: Room, size 20, decay 0.8, mix 10
hold 2.2
gesture 0.62: loop, key C3, pitch 0:-3 0.5:4 1:-3, level 0:0.3 0.5:1 1:0.3, lane 1 0:0.05 0.25:0.2 0.5:0.5 0.75:0.8 1:0.95, lane 2 0:0.1 0.5:1 1:0.1
fx EQ: Low cut 45 0 0.7
macro Whistle: Air.Resonance to 95, Hum.level by 9
macro Chain: Fibre.level by 14, Fibre.Rosin to 100
macro Heavy: Air.octave to -2, Hum.octave to -2
macro Bright: f2.cutoff to 8000, Air.octave to 1, Hum.octave to 0
macro Notch: f1.reso to 100, f1.character to 100, f1.cutoff to 260
macro Hall: Reverb.mix to 60, Reverb.decay to 4
macro Buzz: Fibre>Air.amount to 100, Fibre>Air.bias to 0
macro Dull: f2.cutoff to 120
random 2: rate 2.38, smooth 70, seed 407
route random 2 > f1.cutoff 5, both
route random 2 > Air.fine 9, both
route random 2 > Hum.fine -9, both
route random 2 > Fibre.level 5, both
lfo 6: Sine, rate 0.380, phase 193
route lfo 6 > f1.cutoff 5, both
fx Drive: Tape, amount 5, bias 22
set Drift 15, Analog 25, Voice spread 11
layer Whum: Idol, Shape 1 1, Level 1 100, octave -2, level -35.0, velocity 90, amp 0.05 1 100 0.3, to effects
route lane 2 > Whum.level 35
route lane 1 > Whum.pan 60, both
set Epic 42, Scale 2
set Voices 5
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 24, OTT 42
)",
R"(Glass Comet
A bright comet roars past on a low core, dragging glittering dust. Try chords, and Tail.
magic, tonal, bright, shimmer
main -1.3
layer Core: Legion / Bent phase, Ratio 45, Bend 40, Lean 60, pan -85, mix -2, level -3.3, octave 1, velocity 90, amp 0.05 1 100 0.3
layer Rim: Codex / Glass Rim / Spectral, Frame 10, Spread 6, pan -60, mix -4, level 2.0, octave 1, velocity 90, amp 0.1 1 100 0.5, voices 3, detune 18
layer Dust: Legion / Falling grains, Scatter 75, Grains 80, Direction 80, pan 80, mix -8, level -8.9, octave 1, velocity 90, amp 0.1 1 100 0.6
layer Air: Idol, Level 1 0, Noise 100, Colour 2.4, pan -90, mix -8, level -2.6, velocity 90, amp 0.05 1 100 0.3
tie Core > Rim fm 70, range 8
tie Rim > Air vocode -60, bands 24
tie Dust > Core ring 40, bias 50
filter 1: State high-pass, cutoff 220, reso 10
route lane 2 > Rim.Frame to 120
route lane 2 > Core.Bend to 90
route lane 1 > Core.pan to 85
route lane 1 > Rim.pan to 60
route lane 1 > Dust.pan to -80
route lane 1 > Air.pan to 90
fx Delay: Tape, ms, Ping-pong, 1 time 0.21, 1 level 80, 2 time 0.34, 2 level 60, feedback 45, mix 22
fx Afterimage: fade 2.5, smear 30, focus -42, tilt 3, mix 30
fx Reverb: Hall, size 40, decay 3.5, mix 24
gesture 1.3: once, key C3, pitch 0:0 0.35:12:0.3 0.6:7 1:0, level 0:0 0.35:1 0.6:0.6 1:0, lane 1 0:0 0.6:0.8 1:1, lane 2 0:0 0.4:1 1:0.3
macro Tail: Dust.level by 11, Dust.release to 2
macro Heat: Core.level by 4, Core>Rim.amount to 100, Core>Rim.range to 16, Rim.level by 6
macro Echo: Delay.mix to 60, Delay.feedback to 80
macro Ice: Rim.level by 8, Core.level by -14
macro Fall: Core.octave to -1, Rim.octave to -1, Dust.octave to -1
macro Air: Air.level by 12
macro Freeze: Afterimage.mix to 90, Afterimage.fade to 12
macro Dry: Reverb.mix to 0, Delay.mix to 0, Afterimage.mix to 0
random 2: rate 2.50, smooth 61, seed 97
route random 2 > f1.cutoff 5, both
route random 2 > Core.fine 9, both
route random 2 > Rim.fine -7, both
route random 2 > Air.level 4, both
lfo 6: Sine, rate 0.403, phase 34
route lfo 6 > f1.cutoff 8, both
fx Drive: Tape, amount 5, bias 31
set Drift 9, Analog 26, Voice spread 10
layer Head: Idol, Shape 1 1, Level 1 100, octave -2, pan -60, level -34.9, velocity 90, amp 0.05 1 100 0.4, to effects
layer Burn: Legion / Falling grains, Scatter 70, Grains 70, Direction 60, pan -80, level -23.3, octave -2, velocity 90, amp 0.03 1 100 0.5, to effects
route lane 2 > Head.level 30
route lane 2 > Burn.level 30
route lane 1 > Burn.pan to 80
route velocity > Core.Bend 35
set Epic 71, Scale 6
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 24, OTT 42
)",
R"(Storm Gate
A great door groans open on a storm, then slams shut with a boom. Wide and slow; try Rain, and Slam.
storm, wide, wind, transition
main -4.2
layer Left: Legion / Tuned noise, Filter 20, Clock 75, Resonance 30, mix -2, level -0.0, pan -80, velocity 90, amp 0.05 1 100 0.5
layer Right: Legion / Tuned noise, Filter 28, Clock 65, Resonance 38, mix -2, level 0.0, semitone 5, pan 80, velocity 90, amp 0.05 1 100 0.5
layer Howl: Breath / Flute / Overblow 1, Pressure 0.8, Hiss 70, Bell 40, mix -7, level -5.7, octave -1, velocity 90, amp 0.2 1 100 0.5
layer Rain: Legion / Droplets, Scatter 100, Density 90, Chord 70, mix -8, level -6.0, octave 2, velocity 90, amp 0.1 1 100 0.5
layer Slam: Iron / Plate / Wood / Hammer / Rings on, Hardness 45, Decay 0.5, Size -16, Noise 40, mix 0, level 2.0, velocity 90, amp 0 1 100 0.5, to effects
tie Left > Howl excite 85, own 40
tie Howl > Right vocode 55, bands 18
tie Rain > Left ring 60, bias 50
lfo 1: Drawn, rate 0.35, draw 0:0.4 0.1:0.9 0.22:0.15 0.35:0.7 0.47:0.3 0.6:1 0.73:0 0.88:0.75 1:0.4
route lfo 1 > Left.Resonance 90, both
route lfo 1 > Howl.level 30, both
filter 1: Ladder band-pass, cutoff 420, reso 20, character 40
route lane 2 > f1.cutoff to 2600
route lane 2 > Left.pan to -20
route lane 2 > Right.pan to 20
fx EQ: Low shelf 140 4 0.7, Bell 2500 -3 0.8
fx Reverb: Cave, size 65, decay 3.8, mix 26
gesture 2: once, key C3, pitch 0:-4 0.5:3 0.75:0 1:-5, level 0:0 0.35:0.8 0.55:1 0.76:0.35 0.78:1 1:0, lane 1 0:0 1:1, lane 2 0:0 0.5:1 0.75:0.1 1:0
layer Cue: Idol, Shape 1 3, Level 1 100, delay 1.55, amp 0 0.02 0 0.02, mute
tie Cue > Slam strike 100, own 0, threshold -34, hold 400, before 6
macro Rain: Rain.level by 13
macro Howl: Howl.level by 12, Howl.Growl to 50
macro Slam: Slam.level by 9, Shut.level by 6, Slam.Hardness to 95, Slam.Size to -4
macro Wide: Left.octave to -1, Right.octave to 1, EQ.1 gain to 12
macro Keyhole: f1.reso to 75, f1.cutoff to 900
macro Gusts: lfo 1.rate to 2, Howl.level by 7
macro Nave: Reverb.mix to 65, Reverb.decay to 12
macro Calm: Left.High cut to 400, Right.High cut to 400, Rain.level by -20, Howl.level by -12
random 2: rate 2.38, smooth 68, seed 730
route random 2 > f1.cutoff 4, both
route random 2 > Left.fine 9, both
route random 2 > Right.fine -9, both
route random 2 > Slam.level 3, both
lfo 6: Sine, rate 0.403, phase 103
route lfo 6 > f1.cutoff 8, both
fx Drive: Tape, amount 3, bias 32
set Drift 15, Analog 26, Voice spread 18
layer Shut: Legion / Bass drum, Attack 45, Brightness 20, Decay 80, level -11.0, octave -3, delay 1.55, velocity 90, amp 0 1.8 0 0.6, to effects
set Epic 81, Scale 5, Bass 24, Sub tune 38, Length 1.0
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Skipping Stone, mix 15
set OTT 42
)",
R"(Throat Wind
A vast tunnel breathes out over you, rumbling into a growl. Try Growl and the lowest octave.
breath, tunnel, growl, dark
main -2.1
layer Lung: Breath / Lips / Breath, Pressure 2.6, Opening 2.2, Hiss 85, Growl 45, pan -50, mix 0, level 2.0, octave -1, velocity 90, amp 0.15 1 100 0.5
layer Wind: Idol, Level 1 0, Noise 100, Colour 0.5, pan -80, mix -3, level -4.4, velocity 90, amp 0.1 1 100 0.5
layer Rasp: Legion / Loopback, Ratio 30, Depth 70, Delay 55, mix -9, level -3.6, octave -2, velocity 90, amp 0.2 1 100 0.5
tie Wind > Lung vocode 70, bands 20, formant -4, unvoiced 30
tie Rasp > Wind ring 55, bias 35
tie Lung > Rasp vocode 60, bands 16
filter 1: Growl, cutoff 520, reso 45, character 50, mix 65
route lane 2 > f1.cutoff to 1500
route lane 2 > Lung.Growl to 85
route lane 1 > Lung.pan to 50
route lane 1 > Wind.pan to 80
fx Drive: Tape, amount 9
fx Reverb: Cave, size 70, decay 3.2, high decay 0.3, mix 26
gesture 2.2: once, key C3, pitch 0:-3 0.45:2 1:-9, level 0:0 0.4:1:0.2 0.6:0.85 1:0, lane 1 0:0.2 1:1, lane 2 0:0 0.45:1 1:0
macro Growl: Rasp.level by 13, f1.character to 100, f1.mix to 100
macro Air: Wind.level by 9, Lung.level by -8
macro Beast: Lung.octave to -2, f1.cutoff to 220
macro Sick: Lung.Vibrato to 100, Rasp.Depth to 100, Rasp.level by 6, Lung.Tension to 600
macro Pipe: f1.reso to 90, f1.mix to 100
macro Sewer: Reverb.mix to 65, Reverb.decay to 9
macro Hot: Drive.amount to 34, Drive.output to -6
macro Asleep: f1.cutoff to 130, Wind.level by -14, Rasp.level by -14
random 2: rate 2.75, smooth 63, seed 423
route random 2 > f1.cutoff 5, both
route random 2 > Lung.fine 8, both
route random 2 > Wind.fine -6, both
route random 2 > Rasp.level 4, both
lfo 6: Sine, rate 0.333, phase 12
route lfo 6 > f1.cutoff 8, both
set Drift 15, Analog 30, Voice spread 17
layer Gullet: Idol, Shape 1 1, Level 1 100, octave -2, semitone -5, level -33.7, velocity 90, amp 0.2 1 100 0.5, to effects
layer Rush: Idol, Level 1 0, Noise 100, Colour 1.4, pan -70, level -37.2, velocity 90, amp 0.2 1 100 0.5, to effects
route lane 2 > Gullet.level 30
route lane 2 > Rush.level 40
route lane 1 > Rush.pan to 70
set Epic 66, Scale 6
set Voices 5
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 24, OTT 42
)",
R"(Wire Whip
A heavy cable thrums round and cracks with a hard low snap. Try Crack and Yard.
whip, crack, cable, violent
main 1.4
layer Swing: Legion / Tuned noise, Filter 65, Clock 78, Resonance 60, pan -80, mix -4, level -1.2, octave 1, velocity 90, amp 0.02 1 100 0.1
layer Wire: Strings / Plucked / Wire, Force 60, Decay 3, Stiffness 50, Buzz 40, pan -90, mix -3, level -1.8, octave 1, velocity 90, amp 0.1 1 100 0.3
layer Crack: Legion / Snare drum, Noise 80, Shell 70, Decay 20, pan -45, mix 2, level 2.0, octave 1, velocity 90, amp 0 1 100 0.1, to effects
layer Snap: Flame / Algorithm 0 / Waves Sine Sine Square Pulse, Level 1 100, Level 2 90, Level 3 70, Ratio 2 5.3, Ratio 3 11, Depth 90, mix -2, level -2.9, octave 2, delay 0.466, velocity 90, amp 0 0.05 0 0.05, to effects
tie Swing > Wire excite 85, own 20, colour 3
tie Snap > Crack strike 100, own 0, threshold -34
tie Snap > Wire excite 100, own 100
filter 1: Phaser 4, cutoff 900, reso 55, character 40, mix 70
route lane 2 > f1.cutoff to 5200
route lane 1 > Swing.pan to 80
route lane 1 > Wire.pan to 90
route lane 1 > Crack.pan to 45
fx Transient: Highs, attack 6
fx Delay: Dark, ms, 1 time 0.33, 1 level 70, 2 time 0.52, 2 level 45, 2 pan 50, feedback 20, mix 14
fx Reverb: Cave, size 45, decay 1.6, mix 16
gesture 0.7: once, key C3, pitch 0:-8 0.6:7:0.4 0.68:12 1:-5, level 0:0 0.55:0.6:0.5 0.66:1 0.8:0.5 1:0, lane 1 0:0 0.65:0.8 1:1, lane 2 0:0 0.65:1 1:0.1
macro Crack: Crack.level by 5, Snap.level by 7, Crack.Decay to 70
macro Cable: Wire.level by 11, Wire.Buzz to 100
macro Air: Swing.level by 8
macro Leather: Snap.octave to 0, Crack.octave to -1, Crack.High cut to 3500
macro Yard: Delay.mix to 55, Delay.feedback to 45
macro Hall: Reverb.mix to 60, Reverb.decay to 5
macro Phase: f1.reso to 95, f1.mix to 100
macro Slow burn: Crack.level by -24, Snap.level by -24, Wire.level by -10
random 2: rate 2.50, smooth 65, seed 910
route random 2 > f1.cutoff 7, both
route random 2 > Swing.fine 8, both
route random 2 > Wire.fine -9, both
route random 2 > Snap.level 3, both
lfo 6: Sine, rate 0.356, phase 15
route lfo 6 > f1.cutoff 6, both
fx Drive: Tape, amount 3, bias 28
set Drift 10, Analog 27, Voice spread 8
layer Sling: Idol, Shape 1 1, Level 1 100, octave -2, pan -60, level -32.3, velocity 90, amp 0.02 1 100 0.1, to effects
layer Smack: Legion / Bass drum, Attack 55, Brightness 40, Decay 35, level -0.6, octave -2, delay 0.466, velocity 90, amp 0 0.4 0 0.15, to effects
route lane 2 > Sling.level 35
route lane 1 > Sling.pan to 60
set Epic 56, Scale 3
set Voices 11
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Bass 24, OTT 42
)",
R"(Scythe Turn
A long curved blade comes round, thin metal singing in its wake.
blade, swing, metal, whoosh
main 1.5
layer Air: Legion / Forged swing, Weapon 8, Speed 65, Length 70, mix 0, level 2.0, amp 0.12 0.5 0 0.2
layer Edge: Iron / Bar / Steel / Stick / Rings on, Hardness 40, Decay 1.2, Damping 25, octave 2, mix -14, level -5.9, amp 0.2 0.6 0 0.3
layer Wind: Noise / Space, Colour 65, Grain 10, Movement 40, mix -8, level -14.5, amp 0.22 0.4 0 0.2, to f1
filter 1: State low to high, cutoff 900, reso 25
env 2: attack 0.25, decay 0.3, sustain 0
route env 2 > f1.cutoff 35
fx Reverb: Room, size 14, decay 0.8, mix 12
gesture 0.9: once, key C3, pitch 0:-4 0.4:3 1:-6, level 0:0 0.35:1 1:0
fx Drive: Tape, amount 2
random 1: rate 1.4, smooth 50, seed 411
route random 1 > Air.fine 8, both
route random 1 > Edge.level 6, both
route velocity > f1.cutoff 13
macro Heavier: Air.Length to 100, Air.octave to -1
macro Sing: Edge.level by 10, Edge.Decay to 4
macro Faster: Air.Speed to 95
macro Gale: Wind.level by 9
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 320
macro Heat: Drive.amount to 21, Drive.output to -6
macro Stretch: Air.decay to 1.5, Edge.decay to 1.8
set Drift 9, Voice spread 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Arrow Volley, mix 15
set Epic 42, Bass 24, OTT 42
)",
R"(Wraith Rush
Something without a body goes by, and takes the warmth with it.
ghost, pass, cold, horror
main 0.7
layer Breathe: Choir / Alto / Breath / from U / to I, Count 3, Air 100, Scatter 30, mix -2, level 2.0, amp 0.5 0.4 40 0.7, to f1
layer Chill: Noise / Space, Colour 70, Movement 80, Speed 3, mix -4, level -2.0, amp 0.6 0.3 30 0.6, to f1
layer Keen: Codex / Whistling Door / Cross-fade, Frame 30, octave 1, mix -13, level -10.8, amp 0.55 0.4 0 0.5
filter 1: State low to high, cutoff 700, reso 40, character 30
lfo 1: Sine, rate 7
route lfo 1 > Keen.fine 25, both
env 2: attack 0.55, decay 0.6, sustain 0
route env 2 > f1.cutoff 30
fx Reverb: Cave, size 40, decay 3, mix 28
gesture 1.8: once, key C3, pitch 0:-3 0.45:2 0.6:-2 1:-7, level 0:0 0.45:1 0.7:0.5 1:0
fx Drive: Tape, amount 2
random 1: rate 1.7, smooth 33, seed 412
route random 1 > Breathe.fine 8, both
route random 1 > Chill.level 6, both
route velocity > f1.cutoff 11
macro Voice: Breathe.Air to 40, Breathe.level by 5
macro Scream: Keen.level by 10
macro Colder: f1.reso to 70
macro Distant: f1.cutoff to 350, Reverb.mix to 55
macro Heat: Drive.amount to 21, Drive.output to -6
macro Stretch: Breathe.decay to 1.2, Chill.decay to 0.9
macro Detune: Breathe.fine to 30, Chill.fine to -40
macro Spread: Breathe.pan to -55, Chill.pan to 55
set Drift 9, Voice spread 11
set Voices 11
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 42, Bass 24, OTT 42
)",
R"(War Banner
Heavy cloth cracks in a gust above the line.
cloth, flag, wind, flap
main 0.7
layer Cloth: Legion / Forged swing, Weapon 75, Speed 40, Length 85, mix 0, level 2.0, amp 0.05 0.9 60 0.3
layer Snap: Legion / Snare drum, Noise 80, Shell 5, Decay 15, octave -1, mix -8, level 0.8, delay 0.35, starts at delay, amp 0.004 0.1 0 0.04
layer Gust: Noise / Colours, Colour 30, Grain 15, Movement 90, Speed 1.6, High cut 6000, mix -7, level -12.2, amp 0.3 1 60 0.5
steps 1: rate 1/16, count 7, values 1 0.3 0.8 0.2 0.9 0.5 0.1
route steps 1 > Cloth.level 30
fx Reverb: Room, size 24, decay 1, mix 10
gesture 1.6: once, key C3, pitch 0:-2 0.3:3 1:-4, level 0:0 0.2:1 0.7:0.7 1:0
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
random 1: rate 4.2, smooth 70, seed 413
route random 1 > Cloth.fine 8, both
route random 1 > Snap.level 6, both
route velocity > f1.cutoff 17
macro Cracks: Snap.level by 10
macro Gale: Gust.level by 8
macro Silk: Cloth.octave to 1, Snap.level by -10
macro Canvas: Cloth.Weapon to 92, Cloth.Length to 100
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 313
macro Heat: Drive.amount to 19, Drive.output to -6
macro Stretch: Cloth.decay to 2.7, Snap.decay to 0.6
set Drift 8, Voice spread 16
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 42, Bass 24, OTT 42
)",
R"(Sling and Stone
The whirr of a sling going round, then the release.
sling, spin, throw, rope
main 2.1
layer Whirr: Legion / Forged swing, Weapon 58, Speed 75, Length 40, mix 0, level 6.0, amp 0.3 1 80 0.1
layer Stone: Idol, Level 1 0, Noise 100, Colour 1.1, mix -5, level -7.4, delay 0.95, starts at delay, amp 0.02 0.35 0 0.1, to f1
layer Cord: Strings / Plucked / Gut, Force 80, Damping 70, octave -1, mix -10, level -6.5, delay 0.93, starts at delay, amp 0 0.2 0 0.08
lfo 1: Sine, rate 5
route lfo 1 > Whirr.level 35, both
route lfo 1 > Whirr.fine 30, both
filter 1: State high-pass, cutoff 500, reso 15
gesture 1.5: once, key C3, pitch 0:-5 0.6:2 0.65:6 1:-3, level 0:0.2 0.55:0.8 0.64:1 0.7:0.3 0.8:0.6 1:0
fx Drive: Tape, amount 2
fx Reverb: Room, size 21, decay 1.3, mix 12
random 1: rate 4.7, smooth 44, seed 414
route random 1 > Whirr.fine 8, both
route random 1 > Stone.level 6, both
route velocity > f1.cutoff 14
macro Faster: lfo 1.rate to 11
macro Bigger: Whirr.Length to 90, Whirr.octave to -1
macro Whistle: Stone.drive to 14, f1.reso to 70
macro Twang: Cord.level by 11
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 370
macro Heat: Drive.amount to 19, Drive.output to -6
macro Stretch: Whirr.decay to 3.0, Stone.decay to 1.0
set Drift 11, Voice spread 14
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Ricochet, mix 15
set Epic 42, Bass 24, OTT 42
)",
R"(Portal Draft
Air is pulled through a hole that should not be there.
portal, suck, magic, riser
main -3.2
layer Suck: Legion / Forged iron, Kind 90, Tone 45, Tension 60, octave -1, mix -3, amp 0.9 0.05 0 0.06, curve 55
layer Rush: Noise / Space, Colour 40, Movement 60, mix -1, level -1.2, amp 1 0.05 0 0.05, curve 60, to f1
layer Glimmer: Codex / Glass Flute / Spectral, Frame 50, Jitter 50, octave 2, mix -14, level -7.3, amp 0.9 0.1 0 0.1, curve 50
layer Shut: Legion / Bass drum, Attack 40, Brightness 25, Decay 40, octave -1, mix -3, level 2.0, delay 1.02, starts at delay, amp 0.001 0.45 0 0.1, to direct
filter 1: State low-pass, cutoff 300, reso 35
env 2: attack 1, decay 0.05, sustain 0
route env 2 > f1.cutoff 60
fx Reverb: Hall, size 30, decay 1.6, mix 16
gesture 1.8: once, key C3, pitch 0:-9 0.56:4 0.6:0 1:0
fx Drive: Tape, amount 2
random 1: rate 4.0, smooth 45, seed 415
route random 1 > Suck.fine 8, both
route random 1 > Rush.level 6, both
route velocity > f1.cutoff 14
macro Larger: Suck.octave to -2, Shut.level by 6
macro Stars: Glimmer.level by 11
macro Open: f1.cutoff to 2000
macro Roar: Suck.drive to 14, Rush.drive to 10
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 21, Drive.output to -6
macro Stretch: Suck.decay to 0.6, Rush.decay to 0.6
macro Detune: Suck.fine to 30, Rush.fine to -30
set Drift 7, Voice spread 16
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 42, Bass 24, OTT 42
)",
R"(Dragon Pass
A very large wing and belly go over, low and slow.
dragon, wing, huge, pass
main -0.9
layer Belly: Noise / Colours, Colour 15, Grain 20, Movement 70, Speed 2, High cut 2500, mix 0, level 2.0, amp 0.9 0.7 30 0.9
layer Wing: Legion / Forged swing, Weapon 75, Speed 20, Length 100, octave -2, mix -2, level 1.3, amp 0.5 1 50 0.8
layer Growl: Breath / Lips, Pressure 3, Growl 90, Bell 260, Hiss 45, octave -2, mix -9, level -0.0, amp 0.8 0.8 30 0.8, to f1
filter 1: State low-pass, cutoff 800, reso 18
env 2: attack 1, decay 1, sustain 0
route env 2 > f1.cutoff 25
lfo 1: Sine, rate 2.1
route lfo 1 > Wing.level 25, both
fx Drive: Tube, amount 4
fx Reverb: Hall, size 50, decay 2.4, mix 18
gesture 2.8: once, key C3, pitch 0:-3 0.42:1 0.58:-3 1:-9, level 0:0 0.45:1 0.62:0.7 1:0
random 1: rate 1.6, smooth 30, seed 416
route random 1 > Belly.fine 8, both
route random 1 > Wing.level 6, both
route velocity > f1.cutoff 18
macro Roar: Growl.level by 9
macro Flap: lfo 1.rate to 3.6
macro Closer: f1.cutoff to 2800
macro Weight: Belly.octave to -1, Wing.level by 4
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 22, Drive.output to -6
macro Stretch: Belly.decay to 2.1, Wing.decay to 3.0
macro Detune: Belly.fine to 45, Wing.fine to -40
set Drift 13, Voice spread 8
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 42, Bass 24, OTT 42
)",
R"(Quick Flick
A tiny fast swipe for a hand, a menu or a dagger.
short, swipe, light, ui
main -0.1
layer Flick: Idol, Level 1 0, Noise 100, Colour 1.4, mix 0, level 2.0, amp 0.05 0.09 0 0.04, to f1
layer Tone: Idol, Shape 1 0, Level 1 70, octave 1, mix -14, level -6.2, amp 0.04 0.1 0 0.04
layer Tick: Iron / Bar / Steel / Stick, Hardness 80, Decay 0.05, octave 2, mix -15, level -2.0, delay 0.09, starts at delay, amp 0 0.05 0 0.02
filter 1: State low to high, cutoff 1500, reso 30
env 2: attack 0.07, decay 0.08, sustain 0
route env 2 > f1.cutoff 35
route env 2 > Tone.fine 80
gesture 0.35: once, key C3
fx Drive: Tape, amount 2
fx Reverb: Room, size 10, decay 0.5, mix 9
random 1: rate 1.7, smooth 32, seed 417
route random 1 > Flick.fine 8, both
route random 1 > Tone.level 6, both
route velocity > f1.cutoff 15
macro Slower: Flick.attack to 0.14, Flick.decay to 0.25, env 2.attack to 0.18
macro Metal: Tick.level by 12, Tick.Decay to 0.4
macro Whistle: f1.reso to 75
macro Soft: f1.cutoff to 600
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 18, Drive.output to -6
macro Stretch: Flick.decay to 0.6, Tone.decay to 0.6
macro Detune: Flick.fine to 45, Tone.fine to -40
set Drift 6, Voice spread 14
route velocity > Flick.level 22
route velocity > Tick.level 22
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Skipping Stone, mix 15
set Epic 42, Bass 24, OTT 42
)",
R"(Arrow Storm
A volley goes over, a dozen shafts with their own hiss.
arrows, volley, many, battle
main -1.5
layer Shafts: Legion / Forged swing, Weapon 58, Speed 85, Length 30, mix 0, level 2.0, amp 0.2 0.8 30 0.3
layer Fletch: Noise / Tape, Colour 75, Grain 60, Low cut 2000, mix -6, level -11.5, amp 0.3 0.7 20 0.3
layer Twang: Strings / Plucked / Gut / Two / Apart 60, Force 85, Damping 50, mix -7, level -1.9, amp 0 0.35 0 0.1
layer Land: Legion / Falling grains, Scatter 60, Grains 40, Direction 70, octave -1, mix -7, level -0.6, delay 0.95, starts at delay, amp 0.01 0.5 0 0.2
random 1: rate 22, smooth 10, seed 303
route random 1 > Shafts.level 25, both
route random 1 > Shafts.fine 60, both
fx Reverb: Room, size 30, decay 1.2, mix 12
gesture 1.6: once, key C3, pitch 0:2 0.5:0 1:-5, level 0:1 0.3:0.9 0.55:1 1:0.2
filter 1: State low-pass, cutoff 16000
fx Drive: Tape, amount 2
route velocity > f1.cutoff 15
macro Thicker: Shafts.fine to 80, Fletch.level by 7
macro Bows: Twang.level by 9
macro Strikes: Land.level by 10
macro Heavy: Shafts.octave to -1, Shafts.Length to 70
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 401
macro Heat: Drive.amount to 19, Drive.output to -6
macro Stretch: Shafts.decay to 2.4, Fletch.decay to 2.1
set Drift 10, Voice spread 16
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 42, Bass 24, OTT 42
)",
R"(Titan Swing
A weapon as long as a tree going past, air torn open behind it.
heavy, swing, big, air
main 1.1
layer Swing: Legion / Forged swing, Weapon 85, level -3, amp 0.2 1.6 60 0.3, to effects
layer Torn: Breath / Flute / Breath, Pressure 0.7, Hiss 100, Bell 60, octave -1, level -9, amp 0.4 1 70 0.3, to effects
layer Belly: Breath / Lips / Breath, Pressure 4.5, Growl 85, Hiss 35, Bell 180, octave -2, level -12, amp 0.3 1 70 0.3, to f1
layer Wake: Noise / Colours, Colour 35, Grain 45, Movement 60, Resonance 25, level -11, amp 0.5 1 70 0.4, to effects
route lane 1 > f1.cutoff 30
filter 1: State low-pass, cutoff 12000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Hall, size 40, decay 2.2, mix 14
gesture 3: once, key C3, pitch 0:-7 0.6:4 1:-14, level 0:0 0.4:0.5 0.65:1 0.85:0.35 1:0, lane 1 0:0 0.65:1 1:0
macro Weight: Swing.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Torn: Torn.level by +8
macro Belly: Belly.level by +8
set Epic 45, Bass 26, OTT 45, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Wraith Choir Pass
Something that was many people goes by your ear.
ghost, choir, pass, dark
main -1.0
layer Many: Choir / Bass / Hard / from U / to A, Count 4, Throat -4, Air 30, Tension 70, Vibrato 15, Glide 300, octave 0, level -6, amp 0.5 1 100 0.5, to f1
layer Low: Choir / Bass / Hard / from O / to E, Count 4, Throat -8, Air 30, Tension 70, Vibrato 15, Glide 300, octave -1, level -9, amp 0.5 1 100 0.5, to f1
layer Sheet: Breath / Flute / Breath, Pressure 0.7, Hiss 100, Bell 60, octave 0, level -9, amp 0.4 1 80 0.4, to effects
layer Chill: Noise / Colours, Colour 75, Grain 45, Movement 60, Resonance 25, level -14, amp 0.5 1 80 0.4, to effects
layer Undertow: Breath / Lips / Breath, Pressure 4.5, Growl 85, Hiss 35, Bell 180, octave -2, level -13, amp 0.5 1 80 0.4, to f1
filter 1: State low-pass, cutoff 11000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Delay: Stones: Spell Trail, mix 16
fx Reverb: Cave, size 60, decay 4, mix 28
gesture 3: once, key C3, pitch 0:-7 0.6:4 1:-14, level 0:0 0.4:0.5 0.65:1 0.85:0.35 1:0, lane 1 0:0 0.65:1 1:0
macro Weight: Many.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Low: Low.level by +8
macro Sheet: Sheet.level by +8
set Epic 45, Bass 26, OTT 45, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Chain Storm
A flail on a long chain, circling twice before it flies.
chain, metal, spin, weapon
main 1.0
layer Swing: Legion / Forged swing, Weapon 40, level -4, amp 0.1 1.6 70 0.3, to effects
layer Links: Legion / Forged iron, Kind 30, Tone 55, Tension 70, level -10, amp 0.1 1.6 60 0.3, to effects
layer Rattle: Legion / Shakers, Object 55, Shake 75, Decay 75, Spread 80, level -12, amp 0.1 1.5 0 0.3, to effects
layer Cut: Breath / Flute / Breath, Pressure 0.7, Hiss 100, Bell 60, octave 0, level -10, amp 0.3 1 70 0.3, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -2, level -12, amp 0.006 1 0 0.4, delay 0.9, starts at delay, to direct
filter 1: State low-pass, cutoff 11000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Delay: Stones: Ricochet, mix 16
fx Reverb: Room, size 35, decay 1.5, mix 14
gesture 3: once, key C3, pitch 0:-7 0.6:4 1:-14, level 0:0 0.4:0.5 0.65:1 0.85:0.35 1:0, lane 1 0:0 0.65:1 1:0
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Swing: Swing.level by +8
macro Links: Links.level by +8
set Epic 45, Bass 26, OTT 45, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Fire Passing
A ball of pitch and flame roaring past low.
fire, roar, projectile, magic
main -2.4
layer Flame: Noise / Colours, Colour 25, Grain 45, Movement 60, Resonance 25, level -3, amp 0.15 1.5 80 0.3, to effects
layer Roar: Breath / Lips / Breath, Pressure 6, Growl 85, Hiss 35, Bell 180, octave -2, level -7, amp 0.15 1.5 80 0.3, to f1
layer Sparks: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, level -11, amp 0.2 1.5 60 0.3, to effects
layer Draft: Breath / Flute / Breath, Pressure 0.7, Hiss 100, Bell 60, octave -1, level -12, amp 0.3 1 70 0.3, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -2, level -10, amp 0.006 1.6 0 0.4, delay 0.4, starts at delay, to direct
route lane 1 > f1.cutoff 35
filter 1: State low-pass, cutoff 8000, reso 8, drive 5
fx Drive: Tape, amount 12
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Hall, size 35, decay 1.8, mix 14
gesture 1.8: once, key C3, pitch 0:-9 0.5:3 1:-10, level 0:0 0.3:0.45 0.55:1 0.75:0.4 1:0, lane 1 0:0 0.55:1 1:0
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Flame: Flame.level by +8
macro Roar: Roar.level by +8
set Epic 45, Bass 26, OTT 45, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(War Banner Gale
Heavy cloth and a horn carried off by the wind.
cloth, horn, wind, army
main 0.3
layer Swing: Legion / Forged swing, Weapon 95, level -5, amp 0.2 1.6 70 0.4, to effects
layer Horns: Legion / War horns, Section 40, Blow 80, Growl 65, level -12, amp 0.6 1 80 0.6, to effects
layer Gale: Breath / Flute / Breath, Pressure 0.7, Hiss 100, Bell 60, octave 0, level -6, amp 0.5 1 80 0.5, to effects
layer Grit: Noise / Colours, Colour 60, Grain 45, Movement 60, Resonance 25, level -13, amp 0.5 1 80 0.5, to effects
layer Snap: Legion / Hand drum, Skin 35, Hit 70, Damping 45, octave -1, level -8, amp 0.001 0.25 0 0.2, delay 1.1, starts at delay, to effects
filter 1: State low-pass, cutoff 11000, reso 8, drive 5
fx Drive: Tape, amount 6
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Hall, size 50, decay 2.6, mix 18
gesture 3: once, key C3, pitch 0:-7 0.6:4 1:-14, level 0:0 0.4:0.5 0.65:1 0.85:0.35 1:0, lane 1 0:0 0.65:1 1:0
macro Weight: Swing.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Horns: Horns.level by +8
macro Gale: Gale.level by +8
set Epic 45, Bass 26, OTT 45, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
R"(Meteor Flyover
It takes a long while to cross the sky and it is very heavy.
meteor, huge, long, sub
main -2.5
layer Burn: Noise / Colours, Colour 30, Grain 45, Movement 60, Resonance 25, level -4, amp 1.2 1 90 0.6, to effects
layer Mass: Breath / Lips / Breath, Pressure 4.5, Growl 85, Hiss 35, Bell 180, octave -3, level -8, amp 1.2 1 90 0.6, to f1
layer Howl: Idol / Springald FM, Shape 1 1.4, Width 1 30, Width 2 60, octave -1, level -11, amp 1 1 90 0.6, to f1
layer Embers: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, octave -1, level -11, amp 1 1 80 0.6, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -7, amp 0.006 2.4 0 0.4, delay 1.4, starts at delay, to direct
route lane 1 > f1.cutoff 30
filter 1: State low-pass, cutoff 9000, reso 8, drive 5
fx Drive: Tape, amount 10
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Delay: Stones: Falling Stars, mix 16
fx Reverb: Hall, size 70, decay 4, mix 22
gesture 3: once, key C3, pitch 0:-7 0.6:4 1:-14, level 0:0 0.4:0.5 0.65:1 0.85:0.35 1:0, lane 1 0:0 0.65:1 1:0
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Burn: Burn.level by +8
macro Mass: Mass.level by +8
set Epic 45, Bass 26, OTT 45, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 50, Scale 4
)",
    };
}
