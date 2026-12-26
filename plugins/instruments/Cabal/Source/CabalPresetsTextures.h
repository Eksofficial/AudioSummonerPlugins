#pragma once
// Cabal: factory presets, textures. How they are written: CabalPresets.h. Surfaces rather than places: they run for as long as the key is held.
namespace cnc::factory
{
    inline const char* const kTextures[] = {
R"(Rust Bloom
Iron going soft: flakes lift, scrape and fall in slow patches. Try Flakes and Acid.
metal, rust, scrape, slow, organic
main 0.6
layer Sheet: Strings / Bowed / Steel / Two / Apart 85, Speed 4, Force 80, Rosin 100, Size -5, Stiffness 80, Body mix 20, mix 0, level 2.0, amp 1 1 100 1.4, to f1, pan -25
layer Flakes: Legion / Scrap metal, Object 60, Hardness 45, Damping 70, mix -3, level -3.1, octave 1, amp 0.001 1 100 0.6, to effects, pan 35
layer Peel: Idol, Shape 1 3, Level 1 100, amp 0 0.3 0 0.02, loop, mute, key follow 0
layer Plate: Iron / Plate / Steel / Hand / Rings on, Hardness 20, Decay 2.4, Damping 35, Size -9, Stretch 12, mix -1, level 1.0, amp 0.6 1 100 2, to f1
layer Under: Idol, Shape 1 2, Level 1 60, Shape 2 1.4, Level 2 60, Tune 2 6.1, Noise 20, Colour 0.7, Drift 10, mix -5, level -3.0, octave -1, drive 7, amp 1.5 1 100 1.8, to f2
tie Peel > Flakes strike 70, own 0, threshold -40, hold 30, before 6
tie Sheet > Plate excite 90, own 0, after 16
tie Under > Sheet ring 50, bias 35
tie Flakes > Under duck 40, threshold -34, release 240
random 2: rate 0.44, seed 312, smooth 50
route random 1 > Peel.level 26, both
route random 1 > Peel.decay 14, both
route random 1 > Flakes.Object 25, both
route random 1 > Flakes.pan 70, both
route random 2 > Sheet.Speed 28, both
route random 2 > Sheet.semitone 18, both
route random 2 > Sheet.level 9, both
lfo 1: Sine, rate 0.063
lfo 2: Sine, rate 0.109, phase 90
route lfo 1 > f1.cutoff 13, both
route lfo 2 > f2.cutoff 14, both
route lfo 2 > Plate.Size 14, both
route lfo 1 > Under.level 9, both
filter 1: Comb minus, cutoff 520, reso 48, drive 5, mix 65
filter 2: Ladder low-pass 24, cutoff 800, reso 30, drive 10
set filter routing Parallel
fx Reverb: Room, size 22, decay 1.2, mix 16
hold 8
set Drift 18, Analog 37, Voice spread 17
fx Drive: Transformer, amount 4.2, bias 34
fx EQ: High shelf 10666 -4.4 0.7
macro Flakes: Flakes.level by 9, Peel.decay to 0.12
macro Acid: f1.reso to 85, Under.drive to 14
macro Ring: Plate.level by 14, Plate.Decay to 9, Under.level by -10, Girder.level by -8
macro Scrape: Sheet.level by 4, Sheet.Speed to 20
macro Dig: Under.octave to -2, Under.level by 8, Girder.level by 5, Bass to 60
macro Copper: Plate.Size to 6, Sheet.octave to 1, Flakes.octave to 2
macro Dust: Sheet.level by -16, Plate.level by -10, Flakes.Damping to 100
macro Silo: Reverb.mix to 60, Reverb.decay to 6
layer Girder: Strings / Bowed / Steel, Speed 5, Force 75, Rosin 85, Size -12, Body mix 50, octave -3, mix -9, level -11.0, amp 1.2 1 100 2
layer Ground: Idol, Shape 1 0, Level 1 100, Shape 2 1.4, Level 2 25, Tune 2 0.08, Drift 10, octave -3, drive 6, mix -17, level -16.8, amp 1.5 1 100 2
random 1: rate 3.1, seed 311
lfo 3: Sine, rate 0.037, phase 40
route lfo 3 > Girder.level 12, both
route random 2 > Girder.Speed 12, both
route lfo 1 > Ground.level 10, both
set Bass 22, Length 2.2, Drop 10, Epic 36, Scale 5
set Voices 6
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 40
)",
R"(Silk Static
Charge crawling over cloth: warm, close and a little bit alive. Try Charge and Skin.
static, electric, soft, close, noise
main 0.9
layer Cloth: Idol, velocity 85, Level 1 0, Noise 100, Colour 1.2, Drift 4, mix 0, level -1.9, amp 0.8 1 100 1, to f1
layer Charge: Legion / Sparks, Scatter 95, Density 62, Filter 70, Low cut 500, mix -3, level 2.0, octave 1, amp 1 1 100 0.8, to effects, pan 30
layer Skin: Idol / FM 40, velocity 85, Shape 1 0.5, Level 1 70, Shape 2 0, Level 2 60, Tune 2 0.3, Drift 4, mix -4, level -4.9, octave -1, amp 1.4 1 100 1.4, to f2
layer Purr: Idol, Shape 1 1.5, Level 1 100, octave -4, semitone 9, mute, amp 0.4 1 100 1
layer Glisten: Codex / Murmuration / Spectral, Frame 50, Spread 6, Jitter 25, mix -8, level -3.0, octave 1, amp 2 1 100 1.8, voices 3, detune 20, to f2, pan -30
tie Purr > Cloth ring 95, bias 10
tie Charge > Glisten strike 25, threshold -36
tie Purr > Skin ring 60, bias 30
tie Cloth > Glisten vocode 90, bands 28, unvoiced 15
random 1: rate 1.7, smooth 70, seed 61
random 2: rate 0.36, seed 62, smooth 60
route random 1 > Purr.semitone 28, both
route random 1 > Cloth.level 9, both
route random 1 > Cloth.pan 60, both
route random 2 > Charge.Density 16, both
route random 2 > f1.cutoff 14, both
route random 2 > Skin.fine 30, both
lfo 1: Sine, rate 0.087
lfo 2: Sine, rate 0.055, phase 150
route lfo 1 > Glisten.Frame 45, both
route lfo 1 > Charge.pan 55, both
route lfo 2 > Skin.level 9, both
route lfo 2 > Glisten.level 11, both
filter 1: OTA band-pass, cutoff 1500, reso 30, drive 6
filter 2: Ladder low-pass 12, cutoff 1800, reso 12, drive 6
set filter routing Parallel
fx Chorus: Ensemble, voices 4, rate 0.23, depth 5, mix 24
fx Reverb: Room, size 12, decay 0.6, mix 12
hold 8
set Drift 21, Analog 29, Voice spread 14
fx Drive: Transformer, amount 3.4, bias 20
fx EQ: High shelf 11333 -4.0 0.7
macro Charge: Charge.level by 9, Charge.Density to 90, Cloth.level by -4
macro Skin: Skin.level by 9
macro Purr: Purr.octave to -3, Cloth.level by 4
macro Glisten: Glisten.level by 12, Glisten.octave to 2, Cloth.level by -7
macro Wool: f1.cutoff to 420, Charge.level by -14
macro Arc: Charge.Grit to 100, Skin.drive to 16, Charge.octave to 0, Charge.Density to 85
macro Smooth: Purr.level by -60, Charge.level by -30, f1.reso to 0, f1.cutoff to 700
macro Far cloth: Reverb.mix to 65, Reverb.size to 60, Reverb.decay to 5
layer Weight: Idol, Shape 1 0.6, Level 1 80, Shape 2 0.6, Level 2 60, Tune 2 0.07, Drift 10, octave -3, semitone 7, mix -14, level -9.0, amp 1.5 1 100 1.6
lfo 3: Sine, rate 0.047, phase 200
route lfo 3 > Weight.level 12, both
set Bass 18, Length 1.8, Drop 8, Epic 28, Scale 3
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Glass Rain, mix 15
set OTT 40
)",
R"(Swarm of Glass
Hundreds of slivers turning in the air without ever touching the floor. Try Cut and Slow.
glass, swarm, bright, dangerous, shimmer
main -1.1
layer Slivers: Iron / Bar / Glass / Stick / Rings on, Hardness 95, Contact 0.15, Decay 0.5, Damping 12, Stretch 18, velocity 100, mix 0, level 2.0, octave 1, amp 0.001 1 100 0.7, to f1
layer More: Iron / Bell / Glass / Stick / Rings on, Hardness 85, Contact 0.2, Decay 0.9, Damping 15, Stretch -14, velocity 100, mix -2, level -0.9, octave 1, semitone 5, amp 0.001 1 100 0.9, to f1
layer Hand: Idol, Shape 1 3, Level 1 100, amp 0 0.11 0 0.015, loop, mute, key follow 0
layer Other: Idol, Shape 1 3, Level 1 100, delay 0.07, amp 0 0.17 0 0.015, loop, mute, key follow 0
layer Air: Idol, Shape 1 1, Level 1 30, Noise 100, Colour 1.6, Drift 9, velocity 100, mix -9, level -9.4, amp 1 1 100 1, to f2
layer Rim: Codex / Glass Rim / Spectral, Frame 30, Spread 5, velocity 100, mix -5, level -9.6, amp 1.5 1 100 1.6, voices 3, detune 18, to f2
tie Hand > Slivers strike 65, own 0, threshold -40, hold 18, before 6
tie Other > More strike 60, own 0, threshold -40, hold 18, before 6
tie Slivers > Rim ring 55, bias 40, release 200
tie More > Air vocode 75, bands 28, release 260
random 1: rate 9.7, seed 811
random 2: rate 6.1, seed 812
route random 1 > Slivers.semitone 50, both
route random 1 > Hand.level 20, both
route random 1 > Hand.decay 6, both
route random 1 > Slivers.pan 85, both
route random 2 > More.semitone 40, both
route random 2 > Other.level 20, both
route random 2 > Other.decay 7, both
route random 2 > More.pan 85, both
lfo 1: Sine, rate 0.073
lfo 2: Triangle, rate 0.121, phase 200
route lfo 1 > f1.cutoff 13, both
route lfo 2 > Hand.level 12, both
route lfo 1 > Other.level -14, both
route lfo 2 > Rim.Frame 40, both
route lfo 1 > Rim.level 9, both
filter 1: State low to high, cutoff 2400, reso 18, character 45, drive 5
filter 2: State low-pass, cutoff 5000, reso 8, drive 4
set filter routing Parallel
fx Reverb: Hall, size 34, decay 2.2, mix 22
hold 8
set Drift 13, Analog 33, Voice spread 18
macro Cut: Slivers.level by 5, f1.character to 100
macro Slow: Hand.decay to 0.6, Other.decay to 0.9
macro Rim: Rim.level by 11
macro Storm: Hand.decay to 0.03, Other.decay to 0.04, Air.level by 12
macro Bottles: Slivers.octave to -1, More.octave to -1, Slivers.Hardness to 50
macro Crooked: Slivers.Stretch to 50, More.Stretch to -50
macro Sugar: Slivers.Damping to 90, More.Damping to 90, Rim.level by -10
macro Halls: Reverb.mix to 65, Reverb.decay to 8, Epic to 80
layer Deep: Iron / Bell / Glass / Mallet / Rings on, Hardness 30, Decay 5, Damping 20, Size -8, octave -2, velocity 100, mix -4, level -0.4, amp 0.3 1 100 1.5, to f2
layer Toll: Idol, delay 0.2, amp 0 1.7 0 0.02, loop, mute, key follow 0
tie Toll > Deep strike 55, own 0, threshold -34, before 6
route random 1 > Toll.decay 6, both
route velocity > f1.cutoff 22
set Bass 20, Length 2.5, Drop 12, Epic 36, Scale 6
set Voices 6
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 40
)",
R"(Molten Choir
Voices poured into a mould and still moving. Try Heat and Skin over.
voices, lava, dark, thick, organic
main -2.8
layer Pour: Idol, Shape 1 2, Level 1 80, Shape 2 1.7, Level 2 80, Tune 2 0.16, Sub 50, Noise 8, Colour 0.5, Drift 6, mix -3, level 1.5, octave -2, drive 9, amp 1.2 1 100 2, to f1
layer Men: Choir / Bass / Soft / from O / to U, Count 5, Throat -4, Scatter 35, Tension 70, mix 0, level 2.0, octave -1, amp 1.4 1 100 1.8, to f2, pan -20
layer Glow: Choir / Alto / Breath / from U / to E, Count 3, Scatter 40, Air 70, mix -5, level -2.9, amp 2.4 1 100 2, to f2, pan 35
layer Bubble: Idol, Shape 1 0.3, Level 1 100, Drift 6, mix -2, level -6.9, octave -1, amp 0.01 0.19 0 0.1, loop, curve -60, to effects
layer Slow: Idol, Shape 1 1.2, Level 1 80, Noise 60, Colour 0, octave -4, mute, amp 1 1 100 1.5
tie Pour > Men vocode 60, bands 18, unvoiced 10
tie Slow > Glow ring 80, bias 35
tie Bubble > Pour duck 45, threshold -34, release 200
tie Men > Pour fm 16, range 2, tone 900
random 1: rate 5.3, seed 700
random 2: rate 0.27, seed 701, smooth 70
route random 1 > Bubble.fine 100, both
route random 1 > Bubble.decay 12, both
route random 1 > Bubble.level 16, both
route random 1 > Bubble.semitone 40, both
route random 2 > Men.Vowel 80
route random 2 > Men.semitone 9, both
route random 2 > Glow.Vowel 100
route random 2 > f1.cutoff 11, both
lfo 1: Sine, rate 0.049
lfo 2: Sine, rate 0.083, phase 110
route lfo 1 > Men.level 7, both
route lfo 2 > Glow.level 10, both
route lfo 2 > Glow.fine 40, both
route lfo 1 > Pour.pan 30, both
filter 1: Ladder low-pass 24, cutoff 420, reso 35, drive 11
filter 2: Vowel Ee to Oo, cutoff 700, reso 35, mix 50, drive 5
set filter routing Parallel
fx Afterimage: fade 2.5, smear 75, focus -40, bend -15, mix 22
fx Reverb: Cave, size 40, decay 2.6, mix 18
hold 8
set Drift 18, Analog 36, Voice spread 13
fx Drive: Transformer, amount 6.0, bias 26
fx EQ: High shelf 10500 -3.8 0.7
macro Heat: f1.cutoff to 1800, Pour.level by 3
macro Skin over: f1.cutoff to 130, Bubble.level by -14, Glow.level by -10
macro Bubbles: Bubble.level by 9, Bubble.decay to 0.09
macro Mouths: Men.level by 6, Glow.level by 9
macro Sour melt: Glow.semitone to 1, Men.Scatter to 50, Pour.Tune 2 to 1.1
macro Deep pour: Pour.octave to -3, Men.octave to -2, Gloop.level by 5, Bass to 65
macro Slag: Pour.drive to 20, f2.drive to 20, f2.level to -7
macro Smoke: Afterimage.mix to 80, Afterimage.fade to 9
layer Gloop: Legion / Bass drum, Attack 15, Brightness 20, Decay 55, octave -3, mix -4, level 0.3, amp 0.001 1 100 0.6, to direct
layer Swell: Idol, delay 0.3, amp 0 1.35 0 0.02, loop, mute, key follow 0
tie Swell > Gloop strike 75, own 0, threshold -34, before 6
route random 1 > Swell.decay 9, both
route random 1 > Gloop.semitone 12, both
set Bass 25, Length 3, Drop 14, Punch 70, Epic 36, Scale 5
set Voices 6
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 40
)",
R"(Paper Moths
A box of dry wings, opened a crack. Try Panic and Box.
wings, paper, dry, light, insects
main -0.0
layer Wings: Idol, Level 1 0, Noise 100, Colour 1.6, Drift 8, velocity 100, mix 0, level -6.2, amp 0.1 1 100 0.8, to f1, pan -40
layer Wings two: Idol, Level 1 0, Noise 100, Colour 1.1, Drift 8, velocity 100, mix -3, level -9.9, amp 0.1 1 100 1, to f1, pan 40
layer Beat: Idol, Shape 1 1.4, Level 1 100, Drift 20, octave -4, semitone 11, mute, amp 0.05 1 100 0.3
layer Beat two: Idol, Shape 1 1.2, Level 1 100, Drift 20, octave -3, semitone 2, mute, amp 0.05 1 100 0.3
layer Paper: Strings / Plucked / Nylon, Place 4, Force 40, Decay 0.12, Damping 100, Stiffness 90, Body mix 60, velocity 100, mix -4, level 1.4, octave 1, amp 0.001 1 100 0.1, to effects
layer Legs: Idol, Shape 1 3, Level 1 100, amp 0 0.09 0 0.01, loop, mute, key follow 0
layer Box: Iron / Plate / Wood / Hand / Rings on, Hardness 25, Decay 0.18, Damping 55, Size -4, velocity 100, mix -6, level 2.0, drive 8, amp 0.001 1 100 0.2, to effects
tie Beat > Wings ring 100, bias 0
tie Beat two > Wings two ring 100, bias 0
tie Legs > Paper strike 55, own 0, threshold -40, hold 20, before 6
tie Paper > Box excite 85, own 0, after 14
random 1: rate 2.3, seed 901
random 2: rate 1.6, seed 902, smooth 30
route random 1 > Wings.level 22, both
route random 1 > Beat.semitone 35, both
route random 1 > Legs.level 28, both
route random 1 > Legs.decay 6, both
route random 2 > Wings two.level 24, both
route random 2 > Beat two.semitone 35, both
route random 2 > Paper.semitone 40, both
route random 2 > Paper.pan 80, both
route random 1 > f1.cutoff 9, both
lfo 1: Sine, rate 0.13
route lfo 1 > Wings.pan 50, both
route lfo 1 > Wings two.level 9, both
filter 1: OTA band-pass, cutoff 1300, reso 22, drive 5
fx Transient: Highs, attack 3
fx Reverb: Room, size 5, decay 0.25, mix 14
hold 8
set Drift 12, Analog 21, Voice spread 25
fx Drive: Transformer, amount 3.0, bias 31
macro Panic: Beat.octave to -3, Beat two.octave to -2, Legs.decay to 0.03
macro Box: Box.level by 4, Box.drive to 20, Box.Decay to 0.6, Box.Damping to 25, Paper.level by 4, f1.level to -7
macro Legs: Paper.level by 18, Paper.Decay to 0.25, Wings.level by -6, Wings two.level by -6
macro Large ones: Beat.semitone to -5, f1.cutoff to 420, Beat two.octave to -4, Shade.level by 8, Bass to 55
macro Foil: Wings.Colour to 3, f1.cutoff to 4500, Paper.Damping to 20
macro One left: Wings two.level by -40, Legs.level by -16, Wings.level by -5, Paper.level by -12, Shade.level by -30
macro Leather: Wings.drive to 16, Wings two.drive to 16, f1.drive to 18, f1.cutoff to 600, f1.level to -5
macro Attic: Reverb.mix to 60, Reverb.size to 30, Reverb.decay to 2
layer Shade: Iron / Drum / Skin / Hand, Hardness 25, Decay 0.5, Damping 45, Size -10, velocity 100, octave -2, mix -3, level 2.0, amp 0.001 1 100 0.4, to effects
route random 1 > Shade.pan 70, both
route velocity > f1.cutoff 10
set Bass 18, Length 0.8, Drop 10
tie Legs > Shade strike 65, own 0, threshold -40, hold 450, before 6
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 28, OTT 40
)",
R"(Burning Film
An old reel jams in the gate and the picture blisters. Try Gate and Blister.
film, burn, lo-fi, projector, crackle
main 1.1
layer Projector: Idol, Shape 1 2, Level 1 40, Noise 60, Colour 0.8, Drift 10, velocity 100, mix -2, level 0.5, octave -1, amp 0.2 1 100 0.3, to f1
layer Gate: Idol, Shape 1 3, Level 1 100, amp 0 0.042 0 0.01, loop, mute, key follow 0
layer Claw: Iron / Plate / Steel / Stick / Rings on, Hardness 60, Decay 0.05, Damping 60, Size -6, velocity 100, mix -2, level 2.0, amp 0.001 1 100 0.05, to f1
layer Blister: Legion / Sparks, Scatter 80, Density 45, Filter 50, Low cut 300, mix -4, level 0.5, amp 0.4 1 100 0.6, to effects
layer Score: Idol, Shape 1 1.6, Level 1 70, Shape 2 1.6, Level 2 70, Tune 2 0.1, Drift 10, velocity 100, mix 0, level -1.1, amp 0.8 1 100 0.8, voices 2, detune 12, to f2
layer Score low: Idol, Shape 1 1.9, Level 1 80, Sub 40, Drift 10, velocity 100, mix -4, level -0.3, octave -1, semitone -5, amp 0.8 1 100 0.8, to f2, pan -20
tie Gate > Claw strike 60, own 0, threshold -40, hold 12, before 6
tie Claw > Projector ring 60, bias 40, release 25
tie Blister > Score duck 65, threshold -40, release 90
tie Projector > Score low ring 85, bias 20
random 1: rate 1.1, seed 640, smooth 25
random 2: rate 4.3, seed 641, smooth 60
route random 1 > Score.fine 45, both
route random 1 > Score low.fine 60, both
route random 1 > Blister.Density 26, both
route random 1 > Gate.decay 2, both
route random 2 > Score.level 7, both
route random 2 > f2.cutoff 6, both
lfo 1: Sine, rate 0.71
lfo 2: Sine, rate 0.067
lfo 3: Sine, rate 0.093, phase 60
route lfo 1 > Score.fine 11, both
route lfo 1 > Score low.fine 9, both
route lfo 2 > Score.semitone 16, both
route lfo 2 > f2.cutoff 12, both
route lfo 3 > Blister.level 10, both
route lfo 3 > Projector.level 7, both
filter 1: State low-pass, cutoff 2600, reso 10, drive 6
filter 2: Telephone, cutoff 900, reso 20, mix 80, drive 8
set filter routing Parallel
fx Delay: Tape, ms, 1 time 0.0625, 1 level 60, feedback 10, waver 100, mix 30
fx Reverb: Room, size 14, decay 0.7, mix 12
hold 8
set Drift 20, Analog 24, Voice spread 13
fx Drive: Tube, amount 3.5
fx EQ: High shelf 11000 -3.8 0.7
macro Gate: Claw.level by 15, Gate.decay to 0.12, Claw.Decay to 0.25, Projector.level by -6
macro Blister: Blister.Density to 85, Blister.level by 9, Score.level by -7, Projector.level by -5
macro Score: Score.level by 6, Score low.level by 8
macro Slipping: lfo 1.rate to 4.5, Score.fine to 100, Score low.fine to -100, Projector.fine to 100, Score.level by 5
macro Melted: Score.octave to -1, Score low.octave to -2, f2.cutoff to 320, Bass to 60
macro Silent era: Score.level by -40, Score low.level by -40, Claw.level by 4
macro Bright lamp: f1.cutoff to 9000, f2.cutoff to 2400
macro Balcony: Reverb.mix to 60, Reverb.size to 40, Reverb.decay to 2.6
layer Reel: Legion / Bass drum, Attack 30, Brightness 25, Decay 30, octave -2, mix -6, level -2.9, amp 0.001 1 100 0.3, to direct
layer Turn: Idol, amp 0 0.5 0 0.02, loop, mute, key follow 0
tie Turn > Reel strike 70, own 0, threshold -34, before 6
route random 1 > Turn.decay 2, both
route random 1 > Reel.level 8, both
set Bass 20, Length 1.2, Drop 12, Epic 28, Scale 2.5
route velocity > f1.cutoff 22
set Voices 4
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 40
)",
R"(Gut and Bow
Four bad bows on four worse strings, none of them listening. Try Bows and Rosin.
strings, scrape, horror, organic, tension
main 0.3
layer One: Strings / Bowed / Gut / Two / Apart 40, Speed 6, Force 85, Rosin 90, Place 4, Size -4, mix 0, level 2.0, octave -1, amp 0.7 1 100 0.9, pan -60
layer Two: Strings / Bowed / Gut, Speed 12, Force 70, Rosin 95, Place 2, Size 2, mix -2, level -2.6, semitone 1, amp 1.1 1 100 0.9, pan 50
layer Three: Strings / Bowed / Wire, Speed 3, Force 100, Rosin 80, Place 9, mix -4, level -3.7, octave 1, semitone -5, amp 1.6 1 100 0.8, pan 15
layer Box: Iron / Plate / Wood / Hand / Rings on, Hardness 30, Decay 0.5, Damping 50, Size -8, mix -4, level -0.5, octave -1, amp 0.5 1 100 0.8
layer Sub: Idol, Shape 1 1.4, Level 1 80, Shape 2 1.4, Level 2 70, Tune 2 0.31, Noise 14, Colour 0.3, Drift 6, mix -5, level -8.7, octave -2, drive 8, amp 1.5 1 100 1.4
tie One > Box excite 100, own 0, after 18
tie One > Two ring 85, bias 15
tie Two > Three excite 45, own 70
tie Sub > One ring 75, bias 30
random 1: rate 4.7, seed 501, smooth 40
random 2: rate 3.1, seed 502, smooth 50
route random 1 > One.Speed 28, both
route random 1 > Two.Place 30, both
route random 1 > Three.Force 35, both
route random 2 > Two.Speed 28, both
route random 2 > One.fine 45, both
route random 2 > Three.fine 80, both
lfo 1: Sine, rate 0.17
lfo 2: Sine, rate 0.113, phase 120
lfo 3: Sine, rate 0.079, phase 240
route lfo 1 > One.level 10, both
route lfo 2 > Two.level 12, both
route lfo 3 > Three.level 13, both
route lfo 3 > f1.cutoff 9, both
filter 1: State low-pass, cutoff 3000, reso 10, drive 6
fx Reverb: Room, size 18, decay 0.9, mix 16
hold 8
set Drift 21, Analog 36, Voice spread 20
fx EQ: High shelf 11333 -4.8 0.7
macro Bows: One.Speed to 45, Two.Speed to 60
macro Rosin: One.Rosin to 0, Two.Rosin to 0, Three.Rosin to 0, One.Force to 20
macro Teeth: Three.level by 8, Three.octave to 2
macro Box: Box.level by 12, Box.Decay to 2, One.level by -8, Two.level by -8
macro Cellos: One.octave to -2, Two.octave to -1, Sub.level by 7, Deep.level by 5, Bass to 55
macro Unison: Two.semitone to 0, Three.semitone to 0, Two.octave to -1, Three.octave to -1
macro Muted: f1.cutoff to 420
macro Theatre: Reverb.mix to 60, Reverb.size to 60, Reverb.decay to 4
layer Deep: Strings / Bowed / Gut, Speed 5, Force 80, Rosin 75, Size -10, Body mix 50, octave -3, mix -5, level -3.3, amp 1.8 1 100 1.4
route random 1 > Deep.level 8, both
route random 1 > Two.Speed 10, both
route random 2 > One.Force 12, both
route random 2 > Three.level 7, both
set Bass 20, Length 2, Drop 8, Epic 36, Scale 4
set Voices 5
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Debris Field, mix 15
set OTT 40
)",
R"(Velvet Dark
Nothing at all, but with a grain to it, and it is slowly turning to look at you. Try Look.
dark, low, soft, suspense, minimal
main -3.9
layer Pile: Idol, Shape 1 1.1, Level 1 60, Shape 2 1.3, Level 2 60, Tune 2 0.09, Noise 55, Colour 0.3, Drift 6, velocity 100, mix 0, level -0.8, octave -1, amp 2 1 100 2.6, to f1
layer Turning: Codex / Fog / Spectral, Frame 20, Spread 3, velocity 100, mix -3, level 0.1, octave -1, semitone 3, amp 3 1 100 3, voices 3, detune 15, to f1, pan -25
layer Eye: Idol, Shape 1 0, Level 1 80, Shape 2 0, Level 2 60, Tune 2 0.05, Drift 6, mix -8, level -10.4, octave 2, semitone 2, amp 3.5 1 100 2.4, to effects, pan 30
layer Swallow: Breath / Lips / Breath, Pressure 0.9, Hiss 100, Bell 300, Growl 40, velocity 100, mix -3, level 2.0, octave -2, amp 2.5 1 100 2.2, to f2
layer Nap: Idol, Shape 1 0.8, Level 1 70, Noise 80, Colour 0, octave -4, mute, amp 1 1 100 2
tie Nap > Pile ring 75, bias 30
tie Pile > Turning vocode 60, bands 22, unvoiced 10
tie Turning > Eye ring 45, bias 55
tie Pile > Swallow excite 90, own 40
random 1: rate 0.31, seed 221, smooth 80
random 2: rate 0.19, seed 222, smooth 70
route random 1 > Eye.fine 70, both
route random 1 > Eye.level 13, both
route random 2 > Turning.semitone 10, both
route random 2 > Turning.Frame 40, both
route random 1 > Swallow.Pressure 10, both
route random 2 > f1.cutoff 11, both
lfo 1: Sine, rate 0.041
lfo 2: Sine, rate 0.067, phase 100
lfo 3: Sine, rate 0.61
route lfo 1 > Pile.level 6, both
route lfo 2 > Turning.level 10, both
route lfo 2 > Turning.pan 45, both
route lfo 1 > Swallow.level 12, both
route lfo 3 > Eye.fine 8, both
filter 1: Ladder low-pass 24, cutoff 640, reso 18, drive 8
filter 2: Ladder low-pass 12, cutoff 700, reso 15, drive 6
set filter routing Parallel
fx Reverb: Hall, size 50, decay 4, high decay 0.3, mix 22
hold 8
set Drift 20, Analog 28, Voice spread 13
fx EQ: High shelf 11166 -3.8 0.7
macro Look: Eye.level by 14, Eye.semitone to 1
macro Closer: Swallow.level by 9, Swallow.Pressure to 2.4, Pile.level by -6, f2.cutoff to 2000
macro Turning: Turning.level by 10, Turning.semitone to 6
macro Nap: Pile.Colour to 1.6, f1.cutoff to 2400
macro Deeper: Pile.octave to -2, f1.cutoff to 300, Bass to 65
macro Teeth: f1.reso to 85, f1.drive to 20
macro Asleep: Eye.level by -30, Swallow.level by -20, Turning.level by -14
macro Hall: Reverb.mix to 65, Reverb.decay to 12, Epic to 90
set Bass 20, Length 4, Drop 8, Epic 46, Scale 8
route velocity > f1.cutoff 20
set Voices 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 40
)",
R"(Boiling Lead
Heavy bubbles rise, swell and burst, each one too slow. Try Size and Boil.
liquid, bubbles, heavy, metal, viscous
main -0.7
layer Big: Idol, velocity 100, Shape 1 0.2, Level 1 100, Noise 3, Drift 9, mix 0, level -1.9, octave -1, amp 0.09 0.33 0 0.1, loop, curve -30, pan -30, drive 5, to f1
layer Mid: Idol, velocity 100, Shape 1 0.1, Level 1 100, Drift 9, mix -2, level 2.0, amp 0.05 0.21 0 0.08, loop, curve -30, delay 0.12, pan 40, drive 5, to f1
layer Spit: Legion / Droplets, Scatter 70, Density 55, Chord 0, mix -7, level -3.2, octave 1, amp 0.5 1 100 0.5, to effects
layer Pot: Iron / Drum / Steel / Mallet / Rings on, Hardness 25, Decay 1, Damping 45, Size -14, velocity 100, mix -3, level 2.0, drive 8, octave -1, amp 0.3 1 100 1.2, to f2
layer Fume: Idol, Level 1 0, Noise 100, Colour 0.7, Drift 9, mix -4, level -6.0, amp 1 1 100 1.5, to f2
tie Big > Pot excite 90, own 0, after 18
tie Mid > Pot excite 60, own 0, after 12
tie Mid > Fume ring 60, bias 45, release 120
tie Big > Mid duck 45, threshold -34, release 150
random 1: rate 2.6, seed 44
random 2: rate 3.9, seed 45
route random 1 > Big.semitone 35, both
route random 1 > Big.decay 14, both
route random 1 > Big.level 12, both
route random 2 > Mid.semitone 45, both
route random 2 > Mid.decay 13, both
route random 2 > Mid.level 14, both
route random 2 > Pot.Size 9, both
env 2: attack 0.09, decay 0.33, sustain 0, loop on
env 3: attack 0.05, decay 0.21, sustain 0, loop on, delay 0.12
route env 2 > Big.fine 100
route env 3 > Mid.fine 100
lfo 1: Sine, rate 0.071
lfo 2: Sine, rate 0.13, phase 180
route lfo 1 > Fume.level 9, both
route lfo 1 > Spit.Density 18, both
route lfo 2 > f2.cutoff 11, both
filter 1: OTA low-pass 12, cutoff 1300, reso 25, drive 8
filter 2: Ladder low-pass 12, cutoff 900, reso 20, drive 6
set filter routing Parallel
fx Reverb: Room, size 16, decay 0.8, mix 14
hold 8
set Drift 20, Analog 26, Voice spread 14
fx Drive: Tube, amount 3.6
fx EQ: High shelf 11166 -4.0 0.7
macro Size: Big.octave to -2, Mid.octave to -1, Pot.Size to -24, Gulp.level by 5, Bass to 70
macro Boil: Big.decay to 0.1, Mid.decay to 0.06, Spit.Density to 95, Spit.level by 8, Big.octave to 0
macro Pot: Pot.level by 4, Pot.drive to 18, Pot.Decay to 5, Pot.Damping to 15, f1.level to -12, Fume.level by -14, Gulp.level by -8
macro Spit: Spit.level by 14
macro Fumes: Fume.level by 7, f2.cutoff to 2200
macro Mercury: Big.octave to 1, Mid.octave to 1, f1.reso to 60
macro Tar: Big.attack to 0.4, Mid.level by -14, f1.cutoff to 300, Big.octave to -2, Fume.level by -8
macro Foundry: Reverb.mix to 60, Reverb.size to 60, Reverb.decay to 4
layer Gulp: Legion / Bass drum, Attack 15, Brightness 25, Decay 40, octave -3, mix -3, level 1.0, amp 0.001 1 100 0.4, to direct
layer Surface: Idol, delay 0.2, amp 0 0.8 0 0.02, loop, mute, key follow 0
tie Surface > Gulp strike 75, own 0, threshold -34, before 6
route random 1 > Surface.decay 11, both
route random 1 > Gulp.semitone 14, both
route random 1 > Spit.level 10, both
set Bass 25, Length 1.6, Drop 16, Punch 75, Epic 28, Scale 3
route velocity > f1.cutoff 22
set Voices 6
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 40
)",
R"(Nerve Garden
Thin bronze stems touched by too many fingers; it tightens when you press harder. Try Fingers and Squeal.
horror, bronze, nervous, bowed, cluster
main -1.8
layer Stems: Legion / Water rods, velocity 100, Water 30, Bow 40, Rods 100, mix 0, level 2.0, amp 0.6 1 100 4, to f1, pan -35
layer More stems: Legion / Water rods, velocity 100, Water 50, Bow 34, Rods 85, mix -2, level 1.4, semitone 1, amp 0.9 1 100 4, to f1, pan 35
layer Thorns: Legion / Water rods, Water 20, Bow 62, Rods 70, mix -9, level -9.4, octave 1, semitone -1, delay 1.1, amp 0.3 1.3 0 0.5, loop, to f1
layer Fingers: Idol, Shape 1 2.3, Level 1 70, Noise 60, Colour 1.1, Drift 6, mix -8, level -5.2, octave -1, amp 0.03 0.21 0 0.06, loop, to f2, pan -15
layer Soil: Idol, velocity 90, Shape 1 1.4, Level 1 75, Tune 1 -0.09, Shape 2 1.1, Level 2 70, Tune 2 0.1, Drift 8, mix -4, level -4.1, octave -2, drive 9, amp 1 1 100 2.5, to f2
layer Twig: Iron / Bar / Bone / Stick / Rings on, Hardness 85, Contact 0.3, Decay 0.12, Damping 50, mix -6, level 2.0, drive 12, octave 1, amp 0.001 1 100 0.3, to effects, pan 50
tie Fingers > Stems excite 100, own 10
tie Fingers > Twig strike 70, own 0, threshold -44, hold 90
tie Soil > More stems ring 70, bias 25
tie Thorns > Fingers duck 60, threshold -40, release 400
random 1: rate 3.7, smooth 20, seed 351
random 2: rate 0.31, smooth 70, seed 352
lfo 1: Sine, rate 0.071
lfo 2: Sine, rate 0.113, phase 90
route random 1 > Fingers.decay 14, both
route random 1 > Twig.Size 30, both
route random 1 > Stems.Bow 12, both
route random 2 > Thorns.decay 10, both
route random 2 > More stems.fine 40, both
route random 2 > Fingers.level 8, both
route lfo 1 > More stems.level 7, both
route lfo 2 > f1.cutoff 10, both
route lfo 1 > Soil.level 5, both
route velocity > f1.cutoff 25
route wheel > Thorns.level 14
filter 1: State low-pass, cutoff 3400, reso 16, drive 7, key follow 40
filter 2: Ladder low-pass 24, cutoff 700, reso 28, drive 10
set filter routing Parallel
fx Reverb: Plate, size 26, decay 2.2, mix 18
fx EQ: Low cut 24 0 0.7, High shelf 11000 -3 0.7
hold 7
set Drift 24, Analog 36
fx Compressor: threshold -30, ratio 2, attack 15, release 180, makeup 6
macro Fingers: Fingers.level by 13, Fingers.decay to 0.06, Twig.level by 10, Soil.level by -6, More stems.level by -5
macro Squeal: Thorns.level by 11, Thorns.Bow to 100
macro Tighten: Stems.fine to 60, More stems.fine to -60, Stems.Bow to 70
macro Soil: Soil.level by 8, Soil.drive to 18, f2.cutoff to 1800, Bass to 55
macro Watered: Stems.Water to 100, More stems.Water to 100
macro Twigs: Twig.level by 4, Twig.drive to 24, Twig.Decay to 0.8, Twig.Damping to 15, Twig.octave to 0, Soil.level by -10, f1.level to -8
macro Asleep: Stems.Bow to 15, More stems.Bow to 15, Thorns.level by -30, Fingers.level by -20, Twig.level by -20, f1.cutoff to 700
macro Greenhouse: Reverb.mix to 70, Reverb.decay to 8
layer Taproot: Idol, Shape 1 0, Level 1 100, Shape 2 1, Level 2 30, Tune 2 0.07, Drift 10, octave -3, mix -18, level -16.3, amp 1.5 1 100 2.5, to direct
lfo 3: Sine, rate 0.043, phase 300
route lfo 3 > Taproot.level 12, both
set Bass 20, Length 2.4, Drop 10, Epic 36, Scale 6
set Voices 7
set OTT 40
)",
R"(Moss on Tape
A soft old loop that has been left in the garden, and is being digested. Try Worn and Root.
lo-fi, tape, warm, nostalgic, tonal
main -0.5
layer Loop: Idol, Shape 1 1.4, Level 1 70, Shape 2 0.8, Level 2 60, Tune 2 12.04, Noise 4, Drift 8, velocity 100, mix 0, level 0.8, amp 0.25 1.7 25 0.8, loop, to f1
layer Reply: Flame / Algorithm 5, Level 1 80, Level 2 30, Ratio 2 3, Level 3 50, Ratio 3 2, Level 4 20, Ratio 4 2, Depth 30, Drift 14, velocity 100, mix -4, level 2.0, delay 0.9, amp 0.05 2.3 0 0.7, loop, pan 25, to f1
layer Root: Idol, Shape 1 1.2, Level 1 90, Sub 30, Drift 8, velocity 100, mix -3, level -12.6, octave -1, amp 0.8 1 100 1.2, to f1
layer Hiss: Idol, Level 1 0, Noise 100, Colour 1.5, Drift 8, mix -12, level -6.1, amp 0.3 1 100 0.8, to effects
layer Moss: Legion / Droplets, Scatter 90, Density 48, Chord 0, High cut 3500, velocity 100, mix -9, level -3.0, amp 1 1 100 1, to f2, pan -40
layer Rot: Idol, Shape 1 1, Level 1 60, Noise 90, Colour 0, octave -4, semitone 3, mute, amp 0.5 1 100 1
tie Rot > Loop ring 55, bias 45
tie Loop > Hiss duck 45, threshold -36, release 350
tie Reply > Root fm 14, range 2
tie Moss > Reply duck 40, threshold -40, release 200
steps 1: rate 1 bar, count 7, values 0 0.25 0.5833 0.4167 0 0.8333 0.5833
steps 2: rate 1/2, count 11, values 0.5833 0.8333 1 0.5833 0.4167 0.25 1 0.8333 0.25 0 0.4167
route steps 1 > Loop.semitone to 12
route steps 2 > Reply.semitone to 12
random 1: rate 1.3, smooth 60, seed 71
random 2: rate 0.35, seed 72, smooth 60
route random 1 > Loop.fine 22, both
route random 1 > Reply.fine 28, both
route random 1 > Loop.level 7, both
route random 2 > f1.cutoff 9, both
route random 2 > Reply.level 10, both
route random 2 > Loop.decay 12, both
route random 2 > Reply.decay 14, both
lfo 1: Sine, rate 0.53
lfo 2: Sine, rate 6.7
route lfo 1 > Loop.fine 14, both
route lfo 1 > Root.fine 10, both
route lfo 2 > Loop.fine 4, both
route lfo 2 > Reply.fine 4, both
filter 1: Ladder low-pass 12, cutoff 1300, reso 14, drive 9
filter 2: State low-pass, cutoff 2400, reso 5
set filter routing Parallel
fx Delay: Tape, ms, Ping-pong, 1 time 0.47, 1 level 60, feedback 45, waver 80, high cut 3000, mix 22
fx Reverb: Spring, size 20, decay 1.6, mix 16
hold 8
set Drift 18, Analog 30, Voice spread 9
fx Drive: Tape, amount 4.6, bias 35
fx EQ: High shelf 10500 -3.2 0.7
macro Worn: Rot>Loop.bias to 0, Loop.fine by 35, Hiss.level by 10
macro Root: Root.level by 5, Root.drive to 14, Bass to 35
macro Moss: Moss.level by 15
macro Bright day: f1.cutoff to 9000, f1.drive to 3, Hiss.level by 9, Moss.level by 6
macro Digested: f1.cutoff to 280, f1.drive to 18
macro Music box: Reply.level by 9, Reply.octave to 2, Loop.level by -10
macro Half speed: Loop.octave to -1, Reply.octave to -1, Root.octave to -2
macro Garden: Delay.mix to 40, Reverb.mix to 40, Reverb.decay to 4, Loop.level by -3
route velocity > f1.cutoff 25
set Bass 18, Length 2, Drop 8, Epic 28, Scale 4
set Voices 9
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set OTT 40
)",
R"(Beetle Engine
A nest that has learned to hum like a transformer. Try Legs and Hum.
insects, machine, buzz, pulse, sci-fi
main 3.9
layer Hum: Idol, velocity 100, Shape 1 2.6, Level 1 70, Width 1 30, Shape 2 2, Level 2 70, Tune 2 0.21, Sub 30, Drift 4, mix -2, level -5.8, octave -2, drive 9, amp 0.8 1 100 0.9, to f1
layer Shells: Iron / Bar / Bone / Stick / Rings on, velocity 100, Hardness 75, Contact 0.4, Decay 0.07, Damping 40, mix -1, level 0.5, drive 14, octave 1, amp 0.001 1 100 0.08, to f2
layer Legs: Idol, Shape 1 3, Level 1 100, amp 0 0.055 0 0.01, loop, mute, key follow 0
layer Wing case: Idol, Shape 1 2.8, Level 1 70, Width 1 12, Noise 45, Colour 1.4, Drift 4, velocity 100, mix -4, level -6.7, octave 1, amp 0.5 1 100 0.5, to f2, pan 35
layer Gate: Idol, Shape 1 2.4, Level 1 100, octave -4, semitone -2, mute, amp 0.1 1 100 0.5
layer Queen: Breath / Reed / Slurred, Pressure 4, Growl 60, Bell 40, velocity 100, mix -6, level -9.0, octave -1, amp 1.6 1 100 1.2, to f1, pan -30
tie Legs > Shells strike 60, own 0, threshold -40, hold 14, before 6
tie Gate > Wing case ring 90, bias 5
tie Hum > Queen vocode 65, bands 20
tie Shells > Hum duck 35, threshold -34, release 60
random 1: rate 6.7, seed 321
random 2: rate 0.6, seed 322, smooth 40
route random 1 > Shells.Size 30, both
route random 1 > Shells.pan 85, both
route random 1 > Legs.level 24, both
route random 1 > Legs.decay 4, both
route random 2 > Wing case.semitone 20, both
route random 2 > Gate.semitone 25, both
route random 2 > Wing case.level 14, both
route random 2 > Queen.Growl 50, both
lfo 1: Sine, rate 0.091
lfo 2: Sine, rate 0.147, phase 60
lfo 3: Triangle, rate 3.3
route lfo 1 > Hum.level 7, both
route lfo 1 > f1.cutoff 12, both
route lfo 2 > Queen.level 12, both
route lfo 2 > Legs.level 13, both
route lfo 3 > Hum.fine 20, both
filter 1: Growl, cutoff 600, reso 30, mix 60, drive 7
filter 2: Phaser 4, cutoff 1500, reso 50, mix 60, drive 4
set filter routing Parallel
fx Compressor: threshold -26, ratio 1.8, attack 8, release 90, makeup 4
fx Reverb: Room, size 11, decay 0.5, mix 14
hold 8
set Drift 20, Analog 24, Voice spread 12
fx Drive: Transformer, amount 4.8, bias 20
fx EQ: High shelf 11166 -3.6 0.7
macro Legs: Shells.level by 5, Shells.drive to 24, Legs.decay to 0.028, f1.level to -9, Wing case.level by -10
macro Hum: Hum.level by 6, Hum.Tune 2 to 0.6, Belly.level by 5, Bass to 60
macro Wings: Wing case.level by 10, Gate.octave to -3
macro Queen: Queen.level by 12, Hum>Queen.amount to 20, Queen.Growl to 90, Hum.level by -9, Wing case.level by -10, Belly.level by -6
macro Larvae: Shells.Damping to 100, Shells.octave to 0, Wing case.level by -14, f1.cutoff to 260
macro Current: f1.drive to 24, f1.mix to 100, f1.reso to 65, f2.reso to 85, lfo 3.rate to 11, Hum.Shape 1 to 3, f1.level to -3
macro Dormant: Legs.level by -50, Wing case.level by -20
macro Warehouse: Reverb.mix to 60, Reverb.size to 60, Reverb.decay to 4
layer Belly: Idol, Shape 1 0, Level 1 100, Shape 2 2, Level 2 30, Tune 2 0.1, Drift 8, octave -3, mix -17, level -23.0, amp 0.6 1 100 1, to direct
route random 1 > Belly.level 10, both
route random 2 > Legs.decay 2.5, both
set Bass 18, Length 1.4, Drop 14, Punch 70, Epic 28, Scale 2.5
route velocity > f1.cutoff 28
set Voices 7
fx Delay: Stones: Glass Rain, mix 15
set OTT 40
)",
R"(Wind Harp
Strings that nobody plays: a wandering wind draws them. Hold a chord and wait.
wind, strings, eerie, air
main -3.1
layer Wind: Noise / Space, Colour 45, Grain 10, Movement 70, Speed 0.4, mix -14, level -23.0, amp 0.8 1 100 3, mute
layer Harp: Strings / Bowed / Gut, mix 0, level 2.0, amp 0.6 1 100 4
layer Air: Noise / Space, Colour 60, Grain 45, Movement 60, High cut 9000, mix -12, level -18.2, amp 1.5 1 100 3
tie Wind > Harp excite 70
fx Reverb: Hall, size 45, decay 5, mix 35
hold 4
macro Gale: Wind.Movement to 100, Air.level by 6
macro Bow: Harp.Pickup to 4, Harp.level by 3
macro Grit: Wind.Grain to 70, Air.Grain to 80
macro Bright: Harp.Pickup to 45, Wind.Colour to 75
macro Hall: Reverb.mix to 90, Reverb.size 40
macro Low: Harp.level by 4, Wind.Colour to 15
macro Stir: Wind.Speed to 2, Air.Speed to 1.5
macro Far: Air.level by 6, Reverb.decay 8
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 28, Bass 18, OTT 40
)",
R"(Rain On The Gate
Vinyl crackle falls on an iron plate, drop by drop. Low keys make a bigger gate.
rain, metal, iron, patter
main 1.3
layer Rain: Noise / Vinyl, Grain 75, Colour 60, Low cut 400, mix -10, level -13.4, amp 0.3 1 100 1.5, mute
layer Gate: Iron / Plate, Hardness 60, Decay 1.6, mix 0, level 2.0, amp 0.001 1 100 3
layer Sheet: Noise / Tape, Colour 55, Grain 5, Low cut 900, mix -16, level -28.6, amp 1 1 100 2
tie Rain > Gate excite 75
fx Reverb: Cave, size 30, decay 3, mix 25
hold 4
macro Downpour: Rain.Grain to 100, Rain>Gate.amount to 95
macro Gate: Gate.Decay to 5
macro Tin: Gate.Size to -14, Gate.Hardness to 95
macro Hiss: Sheet.level by 9
macro Muffle: Rain.High cut to 2500, Sheet.High cut to 2500
macro Cave: Reverb.mix to 85, Reverb.size 60
macro Storm: Sheet.Movement to 90, Sheet.level by 6
macro Heavy: Gate.level by 4
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 28, Bass 18, OTT 40
)",
R"(Furnace Throat
A brown roar tuned to the key blows a bell until it howls.
roar, bell, fire, drone
main 0.7
layer Roar: Noise / Colours, Colour 8, Movement 60, Resonance 65, Tone 220, Key track 100, mix -8, level -6.5, amp 1 1 100 3
layer Bell: Iron / Bell / Bronze, Hardness 35, Decay 5, mix -2, level 2.0, amp 0.5 1 100 4
tie Roar > Bell excite 45
route lfo 1 > Roar.Tone 8, both
lfo 1: Sine, rate 0.13
hold 4
macro Stoke: Roar.level by 9, Roar.Movement to 100
macro Howl: Roar.Resonance to 90
macro Throat: Roar.Tone to 700
macro Coal: Roar.Grain to 100, Roar.Resonance to 10, Roar.level by 4
macro Bell: Bell.level by 5
macro Ring: Bell.Size to -18, Bell.level by 5
macro Bright: Roar.Colour to 50, Bell.Hardness to 80
macro Under: Bell.Size to 20
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Reverb: Hall, size 35, decay 2.4, mix 14
set Epic 28, Bass 18, OTT 40
)",
R"(Cobweb
Fine dry threads that catch and tear. Play high and soft.
texture, dry, delicate, web
main 1.0
layer Threads: Strings / Bowed / Nylon, Speed 3, Force 70, Rosin 90, Stiffness 30, octave 1, mix -2, level 2.0, amp 1 1 100 1.5, to f1
layer Ticks: Geiger / Classic, Rate 22, Bursts 40, Tube 4200, Ring 20, Scatter 90, mix -7, level -0.9, amp 0.5 1 100 1
layer Dust: Legion / Falling grains, Scatter 80, Grains 20, Direction 50, octave 2, mix -9, level -20.5, amp 1 1 100 1.5, to effects
layer Breath: Noise / Tape, Colour 80, Grain 30, Low cut 2000, mix -14, level -23.9, amp 1.5 1 100 2
filter 1: State low to high, cutoff 1800, reso 30
random 2: rate 1.7, smooth 60, seed 208
lfo 1: Sine, rate 0.11
route random 2 > Threads.Force 25, both
route random 2 > Ticks.level 30, both
route lfo 1 > f1.cutoff 20, both
route lfo 1 > Dust.level 30, both
fx Reverb: Plate, size 22, decay 1.6, mix 16
hold 8
fx Drive: Tape, amount 2
random 1: rate 1.6, smooth 49, seed 469
route random 1 > Threads.fine 8, both
route random 1 > Ticks.level 6, both
route velocity > f1.cutoff 14
macro Thicker: Threads.level by 6, Dust.level by 6
macro Tearing: Threads.drive to 16, Threads.Speed to 20
macro Spider: Ticks.level by 10, Ticks.Rate to 60
macro Attic: Reverb.mix to 50, Reverb.decay to 5
macro Muffle: f1.cutoff to 433
macro Heat: Drive.amount to 24, Drive.output to -6
macro Bloom: Threads.attack to 8, Ticks.attack to 9
macro Detune: Threads.fine to 45, Ticks.fine to -30
set Drift 7, Voice spread 12
set Voices 7
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 28, Bass 18, OTT 40
)",
R"(Magma Skin
A crust moving slowly over something bright and very hot.
texture, lava, fire, rumble
main -0.3
layer Flow: Noise / Colours, Colour 8, Grain 40, Movement 90, Speed 0.8, High cut 1500, mix 0, level -4.1, amp 1 1 100 2
layer Crust: Legion / Scrap metal, Object 10, Hardness 20, Damping 80, octave -2, mix -7, level -9.3, amp 0.3 1 100 1, to f1
layer Pops: Legion / Droplets, Scatter 70, Density 30, Chord 0, octave -2, mix -7, level 2.0, amp 0.5 1 100 1.5, to effects
layer Core: Idol, Shape 1 2, Level 1 80, octave -2, mix -8, level -14.3, drive 10, amp 2 1 100 2, to f1
filter 1: Ladder low-pass 24, cutoff 500, reso 30, drive 10
random 2: rate 0.9, smooth 70, seed 210
lfo 1: Sine, rate 3.7
route random 2 > f1.cutoff 18, both
route random 2 > Core.level 25, both
route lfo 1 > Crust.level 35, both
route lfo 1 > Pops.fine 60, both
fx Drive: Tube, amount 6
fx Reverb: Cave, size 30, decay 2, mix 14
hold 8
random 1: rate 0.6, smooth 52, seed 470
route random 1 > Flow.fine 8, both
route random 1 > Crust.level 6, both
route velocity > f1.cutoff 12
macro Eruption: f1.cutoff to 2500, Flow.High cut to 6000
macro Bubbling: Pops.level by 10, Pops.Density to 70
macro Cracking: Crust.level by 9
macro Deep earth: Core.octave to -3
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 20, Drive.output to -6
macro Bloom: Flow.attack to 8, Crust.attack to 9
macro Detune: Flow.fine to 45, Crust.fine to -40
set Drift 7, Voice spread 14
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
fx Delay: Stones: Debris Field, mix 15
set Epic 28, Bass 18, OTT 40
)",
R"(Glass Organism
Something crystalline that grows and chimes against itself.
texture, glass, alien, crystal
main -0.0
layer Cells: Codex / Glass Rim / Spectral, Frame 20, Spread 6, Jitter 40, mix -2, level -9.2, amp 1 1 100 2, voices 4, detune 18
layer Growth: Legion / Droplets, Scatter 90, Density 50, Chord 90, octave 2, mix -7, level 2.0, amp 1 1 100 2, to effects
layer Rub: Iron / Bell / Glass / Stick / Rings on, Hardness 30, Decay 5, octave 1, mix -9, level -6.5, amp 0.001 1 100 2
layer Clock: Idol, amp 0 0.9 0 0.02, loop, mute
tie Clock > Rub strike 75, own 0
filter 1: State low to high, cutoff 1500, reso 25
lfo 1: Sine, rate 0.09
random 2: rate 2.2, smooth 40, seed 212
route lfo 1 > Cells.Frame 70
route lfo 1 > f1.cutoff 18, both
route random 2 > Cells.level 20, both
route random 2 > Rub.fine 90, both
fx Afterimage: fade 3, smear 60, mix 22
fx Reverb: Hall, size 45, decay 3, mix 22
hold 8
fx Drive: Tape, amount 2
random 1: rate 4.9, smooth 34, seed 471
route random 1 > Cells.fine 8, both
route random 1 > Growth.level 6, both
route velocity > f1.cutoff 14
macro Alive: lfo 1.rate to 0.5, Cells.fine to 30
macro Bloom: Growth.level by 9
macro Ringing: Rub.level by 9, Clock.decay to 0.35
macro Frozen: Reverb.mix to 55, Reverb.decay to 9
macro Muffle: f1.cutoff to 457
macro Heat: Drive.amount to 23, Drive.output to -6
macro Detune: Cells.fine to 35, Growth.fine to -30
macro Spread: Cells.pan to -55, Growth.pan to 55
set Drift 14, Voice spread 13
set Voices 11
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 28, Bass 18, OTT 40
)",
R"(Sand in the Gears
Grit working through a slow mechanism.
texture, grit, mechanical, loop
main 4.8
layer Sand: Noise / Vinyl, Grain 90, Colour 45, Low cut 500, mix -2, level -20.5, amp 0.5 1 100 1, to f1
layer Grind: Legion / Comb saw, Resonance 60, Comb pitch 30, Source 40, octave -2, mix -5, level -16.8, amp 0.8 1 100 1.2, to f1
layer Cog: Iron / Plate / Steel / Stick, Hardness 60, Decay 0.08, Damping 80, semitone -5, mix -6, level 2.0, amp 0 0.1 0 0.05
layer Clock: Idol, amp 0 0.23 0 0.02, loop, mute
tie Clock > Cog strike 80, own 0
filter 1: State low-pass, cutoff 3000, reso 20
steps 1: rate 1/8, count 7, values 1 0.3 0.7 0 0.9 0.5 0.2
route steps 1 > Grind.level 35
route steps 1 > f1.cutoff 15
random 2: rate 11, smooth 20, seed 213
route random 2 > Cog.fine 60, both
route random 2 > Sand.level 20, both
fx Drive: Transformer, amount 5
fx Reverb: Room, size 16, decay 1, mix 14
hold 8
random 1: rate 4.5, smooth 42, seed 472
route random 1 > Sand.fine 8, both
route random 1 > Grind.level 6, both
route velocity > f1.cutoff 17
macro Jammed: Grind.drive to 20, f1.reso to 60
macro Faster: Clock.decay to 0.1
macro Sandstorm: Sand.level by 9
macro Heavy cogs: Cog.octave to -1, Cog.level by 5
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Muffle: f1.cutoff to 249
macro Heat: Drive.amount to 20, Drive.output to -6
macro Bloom: Sand.attack to 8, Grind.attack to 9
set Drift 10, Voice spread 10
set Voices 10
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 28, Bass 18, OTT 40
)",
R"(Breathing Loam
The ground inhales. Damp, slow and close.
texture, earth, organic, breath
main -0.2
layer Soil: Legion / Shakers, Object 90, Shake 40, Decay 70, octave -2, mix -4, level 2.0, amp 1 1 100 2, to f1
layer Lung: Noise / Colours, Colour 25, Grain 20, Movement 40, mix -3, level -17.2, amp 1.5 1 100 2, to f1
layer Roots: Strings / Bowed / Gut, Speed 3, Force 85, Rosin 100, octave -2, mix -8, level -3.5, amp 2 1 100 2, to f1
layer Worms: Legion / Droplets, Scatter 60, Density 20, Chord 0, octave -1, mix -11, level -4.9, amp 1 1 100 2, to effects
filter 1: State low-pass, cutoff 800, reso 22
lfo 1: Sine, rate 0.19
route lfo 1 > f1.cutoff 30, both
route lfo 1 > Lung.level 35, both
route lfo 1 > Soil.level 25, both
random 2: rate 3, smooth 50, seed 214
route random 2 > Roots.Force 20, both
route random 2 > Worms.fine 80, both
fx Reverb: Room, size 24, decay 1.4, mix 16
hold 8
fx Drive: Tape, amount 2
random 1: rate 1.9, smooth 33, seed 473
route random 1 > Soil.fine 8, both
route random 1 > Lung.level 6, both
route velocity > f1.cutoff 10
macro Faster breath: lfo 1.rate to 0.7
macro Open: f1.cutoff to 3500
macro Creaking: Roots.level by 9
macro Crawling: Worms.level by 11
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 23, Drive.output to -6
macro Bloom: Soil.attack to 8, Lung.attack to 9
macro Detune: Soil.fine to 45, Lung.fine to -30
set Drift 10, Voice spread 12
fx Compressor: threshold -22, ratio 3.5, attack 12, release 130, makeup 4
set Epic 28, Bass 18, OTT 40
)",
R"(Crawling Depths
Wet stone, small legs and a long groan beneath.
texture, organic, wet, crawl
main 3.0
layer Legs: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, level -8, amp 1 1 100 2, to effects
layer Wet: Legion / Droplets, Scatter 80, Density 80, Chord 60, octave -1, level -10, amp 1 1 100 2, to effects
layer Below: Breath / Lips / Breath, Pressure 2.5, Growl 85, Hiss 35, Bell 180, octave -3, level -10, amp 2 1 100 2, to f1
layer Whispers: Dust / Curious, Density 40, Size 180, Stereo 80, Position 30, level -15, amp 2 1 100 2, to effects
layer Creak: Strings / Bowed / Gut, Force 95, Speed 14, Rosin 90, octave -2, level -14, amp 2 1 100 2, to f1
random 1: rate 0.4, smooth 70
route random 1 > Legs.level 10, both
route random 1 > Creak.Force 25, both
filter 1: State low-pass, cutoff 8000, reso 8, drive 5
fx Drive: Tape, amount 8
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Cave, size 40, decay 2.6, mix 20
macro Weight: Legs.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Wet: Wet.level by +8
macro Below: Below.level by +8
set Epic 30, Bass 18, OTT 42, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 4
)",
R"(Ember Choir
Voices inside a fire that will not go out.
texture, fire, choir, warm
main -0.4
layer Ash: Choir / Bass / Hard / from A / to O, Count 4, Throat -8, Air 30, Tension 70, Vibrato 15, Glide 300, octave -1, level -8, amp 2 1 100 2, to f1
layer Fire: Noise / Colours, Colour 28, Grain 45, Movement 60, Resonance 25, level -8, amp 1 1 100 2, to effects
layer Pops: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, octave 1, level -12, amp 1 1 100 2, to effects
layer Heat: Strings / Bowed / Gut, Force 45, Speed 14, Rosin 90, octave -1, level -13, amp 3 1 100 3, to f1
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -13, amp 0.006 9 0 0.4, to direct
lfo 1: Sine, rate 0.11
route lfo 1 > Ash.Vowel 60, both
filter 1: State low-pass, cutoff 9000, reso 8, drive 5
fx Drive: Tape, amount 7
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Hall, size 55, decay 4, mix 24
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Ash: Ash.level by +8
macro Fire: Fire.level by +8
set Epic 30, Bass 18, OTT 42, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 4
)",
    };
}
