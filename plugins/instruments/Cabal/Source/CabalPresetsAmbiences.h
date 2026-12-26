#pragma once
// Cabal: factory presets, ambiences. How they are written: CabalPresets.h. They run for as long as the key is held and never come round to the same moment twice.
namespace cnc::factory
{
    inline const char* const kAmbiences[] = {
R"(Drowned Belfry
Bells under a lake, and something large that moans as it circles them. Hold a key; try Current and Tolling.
underwater, bells, deep, eerie
main -2.0
layer Lake: Idol, Shape 1 1.2, Level 1 45, Shape 2 1.8, Level 2 40, Tune 2 0.2, Noise 90, Colour 0.1, Drift 7, velocity 80, mix -4, level -7.9, octave -2, amp 1.8 1 100 2.5
layer Great: Iron / Bell / Bronze / Mallet / Rings on, Hardness 30, Contact 4, Decay 9, Damping 35, Size -7, velocity 85, mix 0, level 0.7, octave -1, amp 0.001 1 100 4, pan -30
layer Small: Iron / Bell / Bronze / Mallet / Rings on, Hardness 45, Contact 2, Decay 6, Damping 40, Size 4, velocity 85, mix -1, level 1.3, amp 0.001 1 100 3, pan 45
layer Rope: Idol, Shape 1 3, Level 1 100, delay 0.4, amp 0 3.7 0 0.02, loop, mute, key follow 0
layer Fish: Idol, Shape 1 3, Level 1 100, delay 1.9, amp 0 2.3 0 0.02, loop, mute, key follow 0
layer Bubbles: Legion / Droplets, Scatter 90, Density 30, Chord 0, High cut 2200, mix -5, level 2.0, octave 1, amp 3 1 100 1.5
layer Swimmer: Choir / Bass / Soft / from O / to U, Count 1, Throat -10, Air 35, Vibrato 25, Glide 100, velocity 80, mix -3, level -3.8, octave -1, delay 3.2, amp 1.4 6.5 0 2, loop, curve -40, pan 35, to f1
tie Rope > Great strike 75, own 0, threshold -40, hold 300, before 6
tie Fish > Small strike 60, own 0, threshold -40, hold 300, before 6
tie Great > Lake vocode 55, bands 24, release 900, unvoiced 45
tie Lake > Small ring 35, bias 55
route random 2 > Swimmer.semitone 24, both
route lfo 1 > Swimmer.pan 60, both
random 1: rate 0.43, seed 88
route random 1 > Rope.decay 14, both
route random 1 > Rope.level 14, both
route random 1 > Small.semitone 20, both
random 2: rate 0.31, seed 19, smooth 50
route random 2 > Fish.decay 16, both
route random 2 > Fish.level 16, both
route random 2 > Bubbles.level 14, both
lfo 1: Sine, rate 0.071
lfo 2: Sine, rate 0.113, phase 130
route lfo 1 > f1.cutoff 9, both
route lfo 2 > Great.fine 14, both
route lfo 2 > Lake.pan 40, both
route lfo 1 > Small.fine 18, both
filter 1: Ladder low-pass 24, cutoff 1100, reso 22, drive 6
fx Chorus: Ensemble, voices 4, rate 0.17, depth 9, mix 30
fx Reverb: Cave, size 70, decay 5.5, high decay 0.2, mix 32
hold 8
set Drift 15, Analog 26, Voice spread 16, Width 60, Epic 51, Clip 0, Tail 70, Scale 7
fx EQ: Low cut 34 0 0.7, High shelf 9833 -4.2 0.7
macro Current: Lake.level by 6, f1.reso to 60, lfo 1.rate to 0.4
macro Tolling: Rope.decay to 1.3, Great.level by 5
macro Surface: f1.cutoff to 4200
macro Shoal: Bubbles.level by 13, Bubbles.Density to 70
macro Chimes: Small.level by 7.5, Fish.decay to 0.7
macro Abyss: Great.octave to -2, Small.octave to -1, f1.cutoff to 240
macro Bent: Great.Stretch to -40, Small.Stretch to 35
macro Silt: Great.level by -18, Small.level by -14
set Voices 10
set Bass 16, OTT 35
)",
R"(Moor at Dusk
Wind over heather, a far bird, and something heavy that walks and breathes when the wind drops. Try Gust and Bird.
wind, outdoor, lonely, bird
main 4.9
layer Wind: Idol, velocity 85, Level 1 0, Noise 100, Colour 0.6, Drift 9, mix 0, level -15.2, amp 2 1 100 3, to f1
layer Heather: Idol, Level 1 0, Noise 100, Colour 2.2, Drift 9, mix -11, level -16.8, amp 2 1 100 2.5, to f2, pan 40
layer Whistle: Breath / Flute / Breath, Pressure 0.7, Hiss 80, Bell 40, mix -4, level -26.3, amp 3 1 100 2, pan -35, to f1
layer Bird: Breath / Reed / Slurred, Pressure 3, Vibrato 30, Bell 30, Hiss 20, mix 1, level -13.1, octave 1, semitone 5, delay 2.6, amp 0.12 0.9 0 0.4, pan 60, to effects, loop
layer Bulk: Choir / Bass / Breath / from U / to O, Count 2, Air 85, Throat -9, mix -3, level 2.0, octave -2, amp 2.5 1 100 2, to f2
layer Footfall: Legion / Hand drum, Skin 20, Hit 30, Damping 35, mix -1, level -4.7, octave -2, amp 0.001 1 100 1, pan -30, to effects
layer Gait: Idol, Shape 1 3, Level 1 100, delay 4.4, amp 0 3.3 0 0.02, loop, mute, key follow 0
tie Wind > Whistle excite 100, own 10
tie Wind > Bulk duck 75, threshold -30, release 700
tie Whistle > Heather ring 55, bias 45
tie Gait > Footfall strike 75, own 0, threshold -40, hold 300, before 6
route random 2 > Gait.decay 12, both
random 1: rate 0.6, smooth 85, seed 12
random 2: rate 0.23, seed 71, smooth 20
route random 1 > Wind.level 10, both
route random 1 > f1.cutoff 13, both
route random 1 > Heather.level 9, both
route random 2 > Bird.semitone 14, both
route random 2 > Bird.decay 40, both
route random 2 > Bird.level 16, both
route random 2 > Whistle.semitone 12, both
lfo 1: Sine, rate 0.09
lfo 2: Triangle, rate 0.057, phase 90
route lfo 1 > Wind.pan 45, both
route lfo 2 > f1.cutoff 9, both
route lfo 2 > Bulk.level 10, both
env 2: attack 0.18, decay 0.5, sustain 0, loop on
route env 2 > Bird.fine 80, both
filter 1: OTA band-pass, cutoff 480, reso 38, drive 7
filter 2: State low-pass, cutoff 3200, reso 5, drive 3
set filter routing Parallel
fx Delay: Dark, ms, 1 time 0.62, 1 level 60, feedback 35, waver 40, mix 12
fx Reverb: Hall, size 80, decay 4, mix 24
hold 8
set Drift 14, Analog 23, Voice spread 9, Width 55, Epic 46, Clip 0, Tail 65, Scale 7
fx EQ: Low cut 36 0 0.7, High shelf 9666 -3.2 0.7
macro Gust: Wind.level by 6, f1.cutoff to 900, Heather.level by 6
macro Bird: Bird.level by 9, Bird.octave to 2
macro Beast: Bulk.level by 18, Bulk.drive to 10, f2.cutoff to 5000
macro Howl: f1.reso to 85, Whistle.level by 8
macro Still: Wind.level by -7, Heather.level by -8, f1.cutoff to 220
macro Reeds: Heather.level by 15, f2.cutoff to 7000
macro Night: Bird.octave to -1, f2.cutoff to 900, Whistle.octave to -1
macro Valley: Reverb.mix to 65, Delay.mix to 40
set Voices 9
set Bass 16, OTT 35
)",
R"(The Well Listens
Bronze rods round a bowl of black water, drips, and a bow that keeps losing its grip. Try Depth and Grip.
horror, bronze, water, bowed, dread
main -10.1
layer Rods: Legion / Water rods, Water 30, Bow 0, Rods 50, velocity 85, mix 0, level -5.0, octave -1, amp 1.2 1 100 4, to f1, pan -25
layer Near rod: Legion / Water rods, Water 35, Bow 28, Rods 85, velocity 85, mix -1, level -4.8, octave -1, semitone 1, delay 2.6, amp 0.8 3.1 0 1.8, loop, to effects, pan 40
layer Third rod: Legion / Water rods, Water 70, Bow 25, Rods 40, velocity 85, mix -6, level -11.0, octave -1, semitone 6, amp 2.5 1 100 4.5, to f1, pan 10
layer Shaft: Idol, Level 1 0, Noise 100, Colour 0.4, Drift 8, velocity 85, mix -7, level -11.9, amp 3 1 100 3, to f2
layer Low water: Idol, Shape 1 0.6, Level 1 90, Shape 2 0.4, Level 2 60, Tune 2 0.21, Drift 9, mix -7, level -4.7, octave -2, drive 7, amp 3 1 100 4, to f2
layer Grip: Idol, Shape 1 1.4, Level 1 70, Noise 12, Colour 0.6, octave -1, amp 1.6 3.4 35 1.6, loop, mute
layer Drip: Legion / Droplets, Scatter 100, Density 16, Chord 0, High cut 3000, mix -5, level 2.0, amp 1 1 100 1, pan 50, to effects
tie Grip > Rods excite 70
tie Rods > Shaft vocode 85, bands 24, unvoiced 25
tie Low water > Third rod ring 60, bias 45
tie Near rod > Low water duck 65, threshold -40, release 1200
random 1: rate 0.43, smooth 60, seed 311
random 2: rate 0.19, smooth 80, seed 312
lfo 1: Sine, rate 0.047
lfo 2: Sine, rate 0.083, phase 110
route random 1 > Grip.level 5, both
route random 2 > Rods.Water 16, both
route random 1 > Near rod.decay 9, both
route random 2 > Near rod.fine 45, both
route random 1 > Grip.decay 8, both
route lfo 1 > Third rod.level 14, both
route lfo 2 > f1.cutoff 12, both
route lfo 1 > Shaft.level 8, both
route lfo 2 > Near rod.pan 50, both
route velocity > Grip.level 6
route wheel > Rods.Bow 35
filter 1: State low-pass, cutoff 1900, reso 14, drive 6, key follow 30
filter 2: Ladder low-pass 24, cutoff 420, reso 22, drive 7
set filter routing Parallel
fx Reverb: Cave, size 52, decay 4, mix 28
fx EQ: Low cut 32 0 0.7, High shelf 9800 -4 0.7
hold 9
set Drift 20, Analog 34, Width 55, Epic 51, Clip 0, Tail 70, Scale 7, Bass 30, Punch 0, Drop 5, Length 5, Sub tune 45
macro Depth: Rods.Water to 100, Near rod.Water to 100, Third rod.level by 8
macro Grip: Grip.drive to 14, Rods.Bow to 60, Near rod.level by 5
macro Near rod: Near rod.level by 10, Near rod.Bow to 60, Near rod.delay to 0.4, Rods.level by -9, Third rod.level by -8, Shaft.level by -6
macro Shaft: Shaft.level by 11, f2.cutoff to 1300
macro Low water: Low water.level by 9, Low water.octave to -3
macro Cluster: Third rod.level by 11, Third rod.semitone to 2, Near rod.level by 5
macro Covered: f1.cutoff to 320, Near rod.level by -14
macro Echoing: Reverb.mix to 62, Reverb.decay to 8
set Voices 9
set OTT 35
)",
R"(Rain on Canvas
You are dry, just. Rain on a tent, a slow gutter, and thunder that rolls round the hills. Try Pour.
rain, tent, weather, cosy, thunder
main 8.0 3.0
layer Cloth: Legion / Droplets, Scatter 100, Density 85, Chord 0, velocity 78, mix -1, level -10.4, octave 0, amp 1.2 1 100 1.5, to f1
layer Sheet: Idol, Level 1 0, Noise 100, Colour 1.3, Drift 8, velocity 78, mix -4, level -17.2, amp 1.5 1 100 2, to f1
layer Canvas: Iron / Drum / Skin / Hand / Rings on, Hardness 35, Decay 0.12, Damping 70, Size 3, mix -3, level -16.3, amp 0.001 1 100 0.3, to f1
layer Gutter: Iron / Bar / Wood / Mallet / Rings on, Hardness 25, Decay 0.16, Damping 30, mix 1, level 2.0, octave 1, amp 0.001 1 100 0.3, pan -60, to effects
layer Drip: Idol, Shape 1 3, Level 1 100, amp 0 0.85 0 0.02, loop, mute, key follow 0
layer Roll: Idol, Shape 1 0.8, Level 1 25, Noise 100, Colour 0, Drift 8, velocity 78, mix 0, level -12.5, octave -2, delay 3.5, amp 1.6 7.5 0 2.5, loop, curve -55, to f2
tie Cloth > Canvas strike 80, own 0, threshold -46, hold 25, before 6
tie Drip > Gutter strike 70, own 0, threshold -40, hold 120, before 6
tie Roll > Cloth duck 35, threshold -28, release 900
tie Sheet > Canvas ring 40, bias 60
random 1: rate 1.3, seed 9
random 2: rate 0.5, seed 301, smooth 90
route random 1 > Drip.decay 14, both
route random 1 > Gutter.Size 12, both
route random 1 > Canvas.Size 15, both
route random 2 > Sheet.level 8, both
route random 2 > Roll.level 8, both
lfo 1: Sine, rate 0.049, phase 200
lfo 2: Sine, rate 0.077
lfo 3: Triangle, rate 0.6
route lfo 1 > Roll.level 8, both
route lfo 2 > Sheet.pan 40, both
route lfo 3 > f2.cutoff 9, both
route lfo 2 > Cloth.Density 9, both
filter 1: State low-pass, cutoff 3600, reso 4, drive 4
filter 2: Ladder low-pass 24, cutoff 190, reso 24, drive 9
set filter routing Parallel
fx Reverb: Room, size 9, decay 0.5, mix 14
hold 8
set Drift 12, Analog 37, Voice spread 20, Width 55, Epic 31, Clip 0, Tail 55, Scale 5
fx EQ: Low cut 42 0 0.7, High shelf 9000 -4.8 0.7
macro Pour: Sheet.level by 7, Cloth.Density to 100, f1.cutoff to 6500
macro Easing: Sheet.level by -16, Cloth.Density to 60, Cloth.level by -4
macro Thunder: Roll.level by 8, Roll.drive to 10
macro Gutter: Gutter.level by 13, Drip.decay to 0.3
macro Tin roof: Canvas.Damping to 5, Canvas.Decay to 1, Canvas.Size to 14, Canvas.level by 10, Sheet.level by -8, Roll.level by -4
macro Under wool: f1.cutoff to 600
macro Hail: Canvas.Hardness to 100, Canvas.level by 8, Cloth.octave to 2
macro Barn: Reverb.mix to 60, Reverb.size to 40, Reverb.decay to 2.4
set Voices 10
set Bass 16, OTT 35
)",
R"(Reactor Vigil
Nobody has touched the desk for years; it is still counting, and now and then it vents. Try Count and Core.
reactor, science, hum, counter, tension
main -2.9
layer Core: Idol, velocity 85, Shape 1 2, Level 1 80, Shape 2 2, Level 2 80, Tune 2 0.11, Sub 60, Drift 4, mix -2, level -3.0, octave -3, semitone 7, amp 1.5 1 100 2, to f1
layer Fifth: Idol, velocity 85, Shape 1 1.3, Level 1 70, Shape 2 1.3, Level 2 70, Tune 2 -0.08, Drift 4, mix -5, level -6.2, octave -2, semitone 2, amp 3 1 100 2.5, to f1, pan 25
layer Coolant: Idol, Level 1 0, Noise 100, Colour 0.9, Drift 4, velocity 85, mix -7, level -7.5, amp 2 1 100 2, to f2
layer Count: Legion / Sparks, Scatter 40, Density 26, Filter 70, drive 12, mix -8, level 4.0, octave 1, amp 1 1 100 0.5, to effects, pan -50
layer Relay: Iron / Bar / Steel / Stick / Rings on, Hardness 80, Contact 0.3, Decay 0.12, Damping 50, drive 12, mix -8, level 4.0, octave 1, amp 0.001 1 100 0.2, to effects, pan 60
layer Lamp: Flame / Algorithm 10, Level 1 70, Level 2 0, Ratio 1 4, Drift 8, mix -8, level -10.7, amp 0.03 1.9 0 0.6, delay 2.5, loop, to effects
layer Vent: Idol, Level 1 0, Noise 100, Colour 1.7, Drift 6, velocity 85, mix -4, level -5.8, delay 4.2, amp 0.25 7.4 0 0.8, loop, curve -85, pan -35, to effects
tie Count > Relay strike 55, own 0, threshold -50, hold 450, before 6
tie Core > Coolant ring 80, bias 20
tie Core > Fifth ring 60, bias 25
tie Relay > Lamp ring 35, bias 65, release 300
random 1: rate 0.9, seed 60
random 2: rate 0.4, seed 90, smooth 70
route random 1 > Relay.Size 20, both
route random 1 > Lamp.level 12, both
route random 1 > Lamp.decay 18, both
route random 2 > Count.Density 12, both
route random 2 > Core.level 4, both
lfo 1: Sine, rate 0.061
lfo 2: Sine, rate 0.137, phase 60
lfo 3: Sine, rate 5.1
route lfo 1 > f1.cutoff 10, both
route lfo 2 > f2.cutoff 12, both
route lfo 2 > Fifth.level 9, both
route lfo 3 > Fifth.level 4, both
filter 1: Ladder low-pass 24, cutoff 300, reso 32, drive 13
filter 2: Comb plus, cutoff 340, reso 55, mix 70
set filter routing Parallel
fx Reverb: Room, size 60, decay 3, mix 20
hold 8
set Drift 22, Analog 26, Voice spread 16, Width 55, Epic 41, Clip 0, Tail 60, Scale 6
fx EQ: Low cut 36 0 0.7, High shelf 11500 -4.2 0.7
macro Count: Count.Density to 75, Count.drive to 24, Count.level to 6, Relay.level to 6, Core.level by -8, Coolant.level by -8, Vent.level by -6
macro Core: f1.cutoff to 1500, Core.drive to 14, Core.level by 6, Coolant.level by -8, Vent.level by -5
macro Alarmed: Lamp.level by 14, Lamp.decay to 0.4, Lamp.octave to 1, Core.level by -8
macro Coolant: Coolant.level by 9
macro Critical: Core.octave to -2, Fifth.semitone to 3, f1.reso to 70
macro Relays: Relay.level by 10, Relay.Decay to 0.6, Core.level by -8, Fifth.level by -6
macro Dead air: Core.level by -14, Fifth.level by -14
macro Dome: Reverb.mix to 65, Reverb.decay to 9
set Voices 8
set Bass 16, OTT 35
)",
R"(Pine Cathedral
Tall trees lean on the wind and complain about it; far off, an owl. Try Timber and Needles.
forest, wind, wood, creak, nature
main 8.0
layer Crowns: Idol, Level 1 0, Noise 100, Colour 0.9, Drift 7, mix -3, level -16.9, amp 2 1 100 3, to f1
layer Needles: Idol, Level 1 0, Noise 100, Colour 2.6, Drift 7, mix -10, level -19.6, amp 3 1 100 2.5, to effects, pan 30
layer Trunk: Strings / Bowed / Gut, Speed 1.6, Force 100, Rosin 95, Size -12, Body mix 100, Stiffness 30, mix 1, level -3.7, octave -2, delay 0.8, amp 0.5 1.6 0 0.6, loop, pan -45, to f2
layer Bough: Strings / Bowed / Gut, Speed 2.4, Force 90, Rosin 90, Size -7, Body mix 90, Stiffness 55, mix 1, level -7.8, octave -1, delay 3.1, amp 0.3 2.4 0 0.5, loop, pan 55, to f2
layer Knock: Iron / Bar / Wood / Hand / Rings on, Hardness 30, Contact 3, Decay 0.35, Damping 35, Size -9, mix 3, level 2.0, amp 0.001 1 100 0.6, pan 10, to f2
layer Hollow: Breath / Flute / Breath, Pressure 0.5, Hiss 100, Bell 200, mix -5, level -14.5, octave -2, amp 3 1 100 3, to f1
layer Lean: Idol, Shape 1 3, Level 1 100, delay 1.4, amp 0 2.7 0 0.1, loop, mute, key follow 0
layer Owl: Breath / Flute / Slurred, Pressure 0.9, Hiss 25, Bell 120, Vibrato 12, mix -5, level -22.4, semitone -5, delay 5, amp 0.08 7.6 0 0.5, loop, curve -92, pan 45, to effects
tie Lean > Knock strike 70, own 0, threshold -36, hold 500, before 6
tie Crowns > Hollow excite 100, own 0
tie Crowns > Needles ring 90, bias 0
tie Trunk > Crowns duck 80, threshold -42, slope 6, release 700
route velocity > f1.cutoff 30
route velocity > Crowns.level 12
random 1: rate 3.7, smooth 45, seed 14
random 2: rate 0.29, seed 142
route random 1 > Trunk.Speed 20, both
route random 1 > Bough.Speed 25, both
route random 2 > Trunk.semitone 20, both
route random 2 > Trunk.decay 20, both
route random 2 > Bough.level 16, both
route random 2 > Knock.Size 20, both
lfo 1: Sine, rate 0.067
lfo 2: Sine, rate 0.109, phase 45
route lfo 1 > Crowns.level 9, both
route lfo 1 > f1.cutoff 12, both
route lfo 2 > Crowns.pan 50, both
route lfo 2 > Trunk.level 12, both
filter 1: OTA low-pass 12, cutoff 900, reso 18, drive 6
filter 2: Struck body, cutoff 240, reso 20, mix 45
set filter routing Parallel
fx Reverb: Hall, size 60, decay 2.4, mix 20
hold 8
set Drift 12, Analog 25, Voice spread 14, Width 55, Epic 46, Clip 0, Tail 65, Scale 7
fx EQ: Low cut 36 0 0.7, High shelf 9166 -4.0 0.7
route random 1 > Lean.decay 14, both
macro Timber: Trunk.level by 9, Bough.level by 10, Crowns.level by -8
macro Needles: Needles.level by 11
macro Storm: Crowns.level by 4, f1.cutoff to 2300, Crowns.drive to 6
macro Old growth: Trunk.octave to -3, Bough.octave to -2, Hollow.level by 8, Trunk.level by -3
macro Splitting: Trunk.Speed to 9, Bough.Speed to 12, Trunk.level by 3, Bough.level by 6
macro Still air: Crowns.level by -14, Needles.level by -10
macro Resin: Bough.octave to 1, Bough.level by 9, Trunk.octave to 0
macro Nave: Reverb.mix to 65, Reverb.decay to 8
set Voices 8
set Bass 16, OTT 35
)",
R"(Tavern Below
Talk, a fiddle, a poor fire and somebody's cup, all through a wooden floor. Try Crowd and Upstairs.
crowd, voices, tavern, interior, fire
main 8.0 8.1
layer Men: Choir / Bass / Hard / from O / to E, Count 6, Scatter 50, Timing 150, Glide 60, Air 30, Tension 60, Size mix 100, mix 0, level -22.3, octave -1, amp 0.6 1 100 1.2, to f1, pan -30
layer Others: Choir / Tenor / Hard / from E / to U, Count 5, Scatter 50, Timing 150, Glide 50, Air 40, Size mix 100, mix -3, level -27.3, octave -1, semitone 5, amp 0.9 1 100 1.2, to f1, pan 35
layer Babble: Idol, Shape 1 2, Level 1 50, Noise 70, Colour 0.7, Drift 4, mix -5, level -30.5, octave -1, amp 0.5 1 100 1, to f1
layer Hearth: Legion / Sparks, Scatter 85, Density 26, Filter 50, Low cut 500, mix -4, level 2.0, amp 1 1 100 0.8, to effects, pan 65
layer Cup: Iron / Plate / Bronze / Stick / Rings on, Hardness 70, Contact 0.4, Decay 0.6, Damping 40, Size 8, mix 0, level -20.7, octave 1, amp 0.001 1 100 0.7, to effects, pan -60
layer Table: Iron / Plate / Wood / Hand / Rings on, Hardness 30, Decay 0.25, Damping 50, Size -10, mix 1, level -3.9, octave -1, amp 0.001 1 100 0.4, to effects
layer Toast: Idol, Shape 1 3, Level 1 100, delay 1.2, amp 0 1.7 0 0.02, loop, mute, key follow 0
layer Fiddle: Strings / Bowed / Gut, Speed 16, Force 45, Rosin 45, Body mix 80, mix -8, level -26.3, delay 2.6, amp 0.2 9 60 1.2, loop, pan 25, to f1
tie Toast > Cup strike 60, own 0, threshold -40, hold 160, before 6
tie Toast > Table strike 75, own 0, threshold -40, hold 160, delay 50, before 6
tie Men > Babble vocode 85, bands 22, release 60
tie Babble > Others ring 45, bias 40
steps 1: rate 1/8, count 16, values 0 0.17 0.33 0.58 0.33 0.17 0 0 0.58 0.75 0.58 0.33 0.17 0.33 0.17 0
route steps 1 > Fiddle.semitone 50
random 1: rate 5.3, smooth 30, seed 3
random 2: rate 4.1, smooth 25, seed 4
route random 1 > Men.Vowel 100
route random 1 > Men.semitone 24, both
route random 2 > Men.level 12, both
route random 2 > Others.Vowel 100
route random 2 > Others.semitone 28, both
route random 1 > Others.level 15, both
route random 1 > Toast.decay 22, both
route random 2 > Toast.level 22, both
route random 2 > Cup.Size 15, both
lfo 1: Sine, rate 0.09
route lfo 1 > Babble.level 9, both
route lfo 1 > f1.cutoff 5, both
filter 1: State low-pass, cutoff 700, reso 8, drive 5
fx Reverb: Room, size 18, decay 0.8, mix 24
hold 8
set Drift 16, Analog 35, Voice spread 25, Width 45, Epic 28, Clip 0, Tail 40, Scale 1.8
fx Drive: Transformer, amount 4.6, bias 21
fx EQ: Low cut 45 0 0.7, High shelf 10000 -5.6 0.7
macro Crowd: Babble.level by 8, Men.Count to 8, Others.level by 5
macro Upstairs: f1.cutoff to 220
macro Door open: f1.cutoff to 3800
macro Fire: Hearth.Density to 70, Hearth.level by 8, Men.level by -8, Babble.level by -7, Others.level by -6
macro Toasts: Cup.level by 13, Toast.decay to 0.6
macro Women: Others.octave to 0, Others.level by 7, Men.level by -8
macro Brawl: Table.level by 14, Table.Size to -20, Toast.decay to 0.4
macro Cellar: Reverb.mix to 60, Reverb.decay to 3
set Voices 5
set Bass 16, OTT 35
)",
R"(After the Battle
Smoke, far guns, one torn banner, crows, and a horn still calling for someone. Try Guns and Banner.
war, aftermath, wind, distant, bleak
main -6.9
layer Smoke: Idol, velocity 90, Level 1 0, Noise 100, Colour 0.6, Drift 5, mix -4, level -0.2, amp 1.8 1 100 2.5, to f1
layer Guns: Idol, Shape 1 0.6, Level 1 90, Noise 70, Colour 0, Drift 5, velocity 90, mix 0, level 2.0, octave -2, drive 8, delay 0.7, amp 0.01 3.4 0 1.5, loop, to f2, curve -45, pan -50
layer Banner: Idol, Level 1 0, Noise 100, Colour 1.1, Drift 5, velocity 80, mix -6, level -7.0, amp 1 1 100 0.6, to effects, pan 45
layer Wind flap: Idol, Shape 1 1.4, Level 1 100, Shape 2 1.2, Level 2 80, Tune 2 5.3, Noise 30, Colour 0, octave -4, semitone 6, mute, amp 0.2 1 100 0.6
layer Crow: Breath / Reed / Tongued, Pressure 7, Growl 70, Bell 40, Hiss 40, mix -4, level -3.1, delay 3.3, amp 0.02 0.3 0 0.15, loop, to effects, pan 70
layer Ember: Legion / Sparks, Scatter 80, Density 34, Filter 55, Low cut 500, drive 16, mix -5, level 2.0, amp 2 1 100 1, to effects
layer Mourner: Choir / Alto / Breath / from U / to O, Count 2, Air 60, Vibrato 60, mix -6, level 0.0, amp 3 1 100 3, to f1, pan -20
layer Far horn: Breath / Lips / Slurred, Pressure 3.6, Bell 220, Hiss 12, Vibrato 8, mix -5, level -1.2, octave -1, semitone -5, delay 6, amp 0.6 9.5 0 1.5, loop, curve -82, pan 40, to effects
tie Wind flap > Banner ring 100, bias 0
tie Guns > Smoke duck 50, threshold -30, release 1200
tie Smoke > Mourner vocode 55, bands 20
route velocity > f2.cutoff 30
route velocity > Smoke.level 9
random 1: rate 0.35, seed 21
random 2: rate 0.8, seed 77, smooth 80
route random 1 > Guns.decay 16, both
route random 1 > Guns.level 14, both
route random 1 > Guns.pan 45, both
route random 1 > Crow.decay 30, both
route random 1 > Crow.level 18, both
route random 1 > Mourner.semitone 20, both
route random 2 > Wind flap.semitone 45, both
route random 2 > Banner.level 15, both
lfo 1: Sine, rate 0.053
lfo 2: Sine, rate 0.096, phase 220
route lfo 1 > f1.cutoff 11, both
route lfo 2 > Smoke.pan 40, both
route lfo 2 > Mourner.level 12, both
filter 1: Ladder band-pass, cutoff 420, reso 20, drive 6
filter 2: Ladder low-pass 24, cutoff 260, reso 15, drive 10
set filter routing Parallel
fx Reverb: Cave, size 80, decay 4.5, mix 26
hold 8
set Drift 18, Analog 33, Voice spread 14, Width 60, Epic 56, Clip 0, Tail 70, Scale 9, Bass 32, Punch 0, Drop 9, Length 5, Sub tune 42
fx EQ: Low cut 34 0 0.7, High shelf 10666 -4.0 0.7
macro Guns: Guns.level by 4, Guns.decay to 1.1, f2.cutoff to 480, Banner.level by -14, Smoke.level by -5
macro Banner: Banner.level by 14
macro Mourner: Mourner.level by 6, Mourner.attack to 1, Smoke>Mourner.amount to 0, f1.level to 6, Banner.level by -14, Guns.level by -7, Far horn.level by -6
macro Crows: Crow.level by 9, Crow.delay to 0.8, Crow.decay to 0.8, Banner.level by -12, Guns.level by -7, Smoke.level by -5
macro Embers: Ember.Density to 90, Ember.drive to 24, Ember.level by 4, Ember.octave to 1, Smoke.level by -10, Banner.level by -14, Guns.level by -7
macro Closer: f2.cutoff to 1400, Guns.drive to 18, Guns.level by 3, Reverb.mix to 6, Epic to 10, Banner.level by -5
macro Wind: Smoke.level by 6, f1.reso to 75, f1.cutoff to 900, f1.level to 5, Smoke.Colour to 1.3, Banner.level by -6, Guns.level by -8
macro Hours later: Guns.level by -30, Reverb.mix to 55
set Voices 5
set OTT 35
)",
R"(Glacier Talk
Kilometres of ice shifting: it groans, cracks, booms and sheds rubble. Low keys are bigger. Try Pings and Weight.
ice, cold, groan, deep, creature
main -1.5
layer Groan: Strings / Bowed / Wire / Two / Apart 80, Speed 3, Force 100, Rosin 85, Size -12, Body mix 60, Sympathy 70, mix 0, level -6.7, octave -2, amp 1.2 3.1 20 1.8, loop, to f1
layer Weight: Idol, Shape 1 1.5, Level 1 70, Shape 2 1.5, Level 2 70, Tune 2 -0.3, Noise 30, Colour 0, Drift 6, mix -8, level -19.7, octave -2, semitone 4, amp 2 1 100 3, to f1
layer Ping: Idol, Shape 1 0, Level 1 90, Shape 2 0, Level 2 50, Tune 2 7.4, Drift 6, mix -3, level -16.1, octave 2, delay 1.7, amp 0.001 2.6 0 0.5, loop, curve -60, to effects, pan 40
layer Crack: Iron / Plate / Glass / Hammer / Rings on, Hardness 80, Contact 0.3, Decay 1.8, Damping 25, Size -12, Stretch 25, mix 1, level -3.7, amp 0.001 1 100 2, pan -50, to f2
layer Snow: Idol, Level 1 0, Noise 100, Colour 1.6, Drift 6, mix -12, level -18.8, amp 3 1 100 2.5, to effects
layer Fault: Idol, Shape 1 3, Level 1 100, delay 2.4, amp 0 4.3 0 0.02, loop, mute, key follow 0
layer Boom: Legion / Bass drum, Attack 25, Brightness 20, Decay 85, mix 0, level -5.4, octave -2, amp 0.001 1 100 1.5, to effects
layer Rubble: Legion / Shakers, Object 75, Shake 60, Decay 80, mix -5, level 2.0, octave -1, delay 2.6, amp 0.05 4.3 0 0.5, loop, curve -55, pan 30, to effects
tie Fault > Crack strike 70, own 0, threshold -40, hold 300, before 6
tie Groan > Crack excite 35, own 60
tie Weight > Groan ring 55, bias 45
tie Crack > Snow vocode 50, unvoiced 60, bands 24
tie Fault > Boom strike 70, own 0, threshold -40, hold 300, delay 30, before 6
route random 1 > Rubble.level 8, both
random 1: rate 0.41, seed 200
random 2: rate 2.7, seed 201, smooth 65
route random 1 > Ping.semitone 25, both
route random 1 > Ping.decay 25, both
route random 1 > Ping.level 14, both
route random 1 > Fault.decay 16, both
route random 1 > Fault.level 18, both
route random 1 > Crack.Size 20, both
route random 2 > Groan.Speed 22, both
route random 2 > Groan.fine 60, both
env 2: attack 0.005, decay 0.35, sustain 0
lfo 1: Sine, rate 0.059
lfo 2: Sine, rate 0.041, phase 80
route lfo 1 > f1.cutoff 11, both
route lfo 2 > Weight.semitone 9, both
route lfo 2 > Snow.pan 60, both
filter 1: State low-pass, cutoff 700, reso 15, drive 7
filter 2: State high-pass, cutoff 250, reso 5
set filter routing Parallel
fx Afterimage: fade 5, smear 55, focus -44, bend 20, mix 18
fx Reverb: Cave, size 80, decay 6, high decay 0.8, mix 28
hold 8
set Drift 12, Analog 34, Voice spread 22, Width 60, Epic 51, Clip 0, Tail 65, Scale 9
fx EQ: Low cut 34 0 0.7, High shelf 9000 -5.2 0.7
macro Pings: Ping.level by 10, Ping.decay to 0.9
macro Weight: Weight.level by 6, Weight.drive to 14
macro Fracture: Crack.level by 11, Fault.decay to 1
macro Creature: Groan.octave to -1, Groan.Speed to 14, f1.cutoff to 2000
macro Snow: Snow.level by 20
macro Meltwater: Ping.decay to 0.16, Ping.level by 8, Groan.level by -10
macro Deep field: Afterimage.mix to 75
macro Muffled: f1.cutoff to 180, Ping.level by -20
set Voices 10
set Bass 16, OTT 35
)",
R"(Harbour Fog
A horn with nobody at it, a bell on a buoy, a gull, water slapping at piles. Try Horn.
sea, fog, harbour, night, bell
main -2.2
layer Water: Idol, Level 1 0, Noise 100, Colour 0.5, Drift 8, mix -2, level -5.1, amp 1.5 1 100 2, to f1
layer Slap: Idol, Level 1 0, Noise 100, Colour 1.2, Drift 8, mix -4, level -6.0, delay 0.3, amp 0.05 1.4 0 0.3, loop, curve -40, to f1, pan -35
layer Horn: Breath / Lips / Slurred, Pressure 4, Bell 280, Hiss 10, Growl 15, mix -1, level -4.3, octave -3, semitone 5, delay 1.5, amp 0.35 7 0 1.2, loop, curve -80, to f2
layer Horn body: Idol, Shape 1 2, Level 1 70, Shape 2 2, Level 2 70, Tune 2 0.09, Drift 8, mix -4, level -9.4, octave -2, semitone -7, delay 1.5, amp 0.4 6.95 0 1.2, loop, curve -80, to f2
layer Buoy: Iron / Bell / Bronze / Hammer / Rings on, Hardness 45, Decay 3, Damping 35, mix 0, level 2.0, amp 0.001 1 100 2, pan 55, to effects
layer Swell: Idol, Shape 1 3, Level 1 100, delay 0.9, amp 0 1.9 0 0.02, loop, mute, key follow 0
layer Mooring: Strings / Bowed / Gut, Speed 2, Force 95, Rosin 100, Size -8, mix -4, level -10.6, delay 2, amp 0.4 1.9 0 0.4, loop, pan 20, to effects
layer Gull: Breath / Reed / Slurred, Pressure 4, Bell 20, Hiss 25, Vibrato 45, Growl 25, mix -8, level -12.2, octave 1, semitone 3, delay 4.3, amp 0.04 8.8 0 0.3, loop, curve -93, pan -55, to effects
tie Swell > Buoy strike 60, own 0, threshold -40, hold 200, before 6
tie Slap > Mooring excite 50
tie Horn > Horn body vocode 60, bands 18
tie Horn > Water duck 40, threshold -26, release 800
route random 1 > Gull.semitone 14, both
random 1: rate 0.77, seed 9
random 2: rate 0.53, smooth 70, seed 10
route random 1 > Swell.decay 18, both
route random 1 > Swell.level 16, both
route random 1 > Slap.decay 14, both
route random 1 > Slap.level 10, both
route random 1 > Mooring.semitone 18, both
route random 2 > Water.level 8, both
route random 2 > Mooring.level 14, both
lfo 1: Sine, rate 0.13
lfo 2: Sine, rate 0.085, phase 100
route lfo 1 > f1.cutoff 12, both
route lfo 2 > Water.pan 45, both
filter 1: OTA low-pass 12, cutoff 700, reso 15, drive 4
filter 2: Ladder low-pass 12, cutoff 520, reso 15, drive 8
set filter routing Parallel
fx Delay: Dark, ms, 1 time 0.74, 1 level 55, feedback 30, waver 25, mix 14
fx Reverb: Hall, size 80, decay 5, high decay 0.3, mix 26
hold 8
set Drift 14, Analog 35, Voice spread 21, Width 60, Epic 56, Clip 0, Tail 70, Scale 10
fx EQ: Low cut 36 0 0.7, High shelf 9666 -5.0 0.7
macro Horn: Horn.level by 8, Horn body.level by 8
macro Tide: Water.level by 6, Slap.level by 9
macro Buoy: Buoy.level by 4, Swell.decay to 1.3, Water.level by -9, Slap.level by -9, Horn.level by -7, Horn body.level by -7
macro Mooring: Mooring.level by 18
macro Bigger ship: Horn.octave to -4, Horn body.octave to -3, f2.cutoff to 250
macro Clear night: f2.cutoff to 2400, f1.cutoff to 2400
macro No ships: Horn.level by -40, Horn body.level by -40
macro Thick fog: Reverb.mix to 70, f1.cutoff to 260
set Bass 16, OTT 35
)",
R"(Night Insects
Small singers, never together, a frog who runs the pond and a bird that will not sleep. Try Swarm and Frog.
insects, night, frogs, nature, warm
main 6.1
layer Cricket: Idol, key follow 40, Shape 1 1, Level 1 90, Shape 2 0, Level 2 40, Tune 2 0.4, Drift 4, mix 0, level -19.1, octave 2, semitone 9, amp 0.6 1 100 0.3, pan -45, to effects
layer Katydid: Idol, key follow 40, Shape 1 2, Level 1 30, Noise 100, Colour 2.4, Drift 4, mix -8, level -23.0, octave 3, amp 1.2 1 100 0.3, pan 50, to effects
layer Reedling: Codex / Moth Wing / Cross-fade, key follow 40, Frame 40, mix -7, level -19.2, octave 3, semitone 6, amp 2 1 100 0.4, pan 15, to effects
layer Frog: Breath / Lips / Tongued, key follow 40, Pressure 3, Growl 100, Bell 30, mix 3, level 2.0, octave -1, delay 0.8, amp 0.01 0.6 0 0.12, loop, pan -15, to f1
layer Second frog: Idol, key follow 40, Shape 1 3, Level 1 80, Width 1 15, Drift 4, mix 0, level -5.2, octave -2, semitone 4, delay 1.3, amp 0.02 0.9 0 0.1, loop, curve -60, pan 65, to f1
layer Air: Idol, Level 1 0, Noise 100, Colour 0.4, Drift 4, mix -8, level -19.4, amp 2 1 100 2, to f2
layer Wing: Idol, Shape 1 3, Level 1 100, Width 1 35, octave -4, semitone 7, mute, amp 0.05 1 100 0.3
layer Nightjar: Breath / Flute / Tongued, Pressure 1.2, Hiss 20, Bell 40, Vibrato 60, mix -5, level -19.3, semitone 7, delay 4.6, amp 0.03 7.2 0 0.4, loop, curve -90, pan 35, to effects
tie Wing > Cricket ring 100, bias 0
tie Wing > Katydid ring 90, bias 10, stereo Mid only
tie Frog > Second frog vocode 70, bands 20
tie Frog > Cricket duck 60, threshold -34, release 700
route random 2 > Nightjar.semitone 10, both
lfo 1: Square, rate 1.9, smooth 10
lfo 2: Square, rate 0.83, smooth 15, phase 70
lfo 3: Sine, rate 0.11
lfo 4: Sine, rate 0.063, phase 120
random 1: rate 0.67, seed 33
random 2: rate 0.45, seed 34
route lfo 1 > Cricket.level 14, both, via lfo 3
route lfo 2 > Katydid.level 18, both
route lfo 3 > Cricket.level 8, both
route lfo 4 > Reedling.level 13, both
route lfo 4 > Katydid.level 9, both
route random 1 > Frog.decay 30, both
route random 1 > Frog.level 13, both
route random 1 > Frog.semitone 8, both
route random 2 > Second frog.decay 25, both
route random 2 > Second frog.level 15, both
route random 2 > Wing.semitone 8, both
filter 1: Vowel Ah to Oh, cutoff 400, reso 45, drive 5, mix 80
filter 2: State low-pass, cutoff 700, reso 5
set filter routing Parallel
fx Reverb: Hall, size 45, decay 1.6, mix 12
hold 8
set Drift 12, Analog 30, Voice spread 20, Width 60, Epic 34, Clip 0, Tail 55, Scale 4
fx EQ: Low cut 70 0 0.7, High shelf 9000 -4.8 0.7
macro Swarm: Cricket.level by 6, Katydid.level by 9, Reedling.level by 10
macro Frog: Frog.level by 13, Frog.decay to 0.25
macro Swamp: Second frog.level by 15, Second frog.octave to -3, Frog.octave to -2
macro Heat: Cricket.semitone to 0, lfo 1.rate to 4, lfo 2.rate to 2.6
macro Hush: Cricket.level by -14, Katydid.level by -14, Reedling.level by -10
macro Breeze: Air.level by 8
macro Alien: Wing.octave to -2, Reedling.octave to 1, Reedling.level by 8
macro Clearing: Reverb.mix to 55, Reverb.decay to 5
set Voices 10
set Bass 16, OTT 35
)",
R"(Deep Station
Air, plates, patient machines and a radio nobody answers, a very long way from anyone. Try Hull and Console.
space, ship, station, hum, sci-fi
main -3.2
layer Engine: Idol, velocity 85, Shape 1 2, Level 1 70, Shape 2 1.5, Level 2 70, Tune 2 7.02, Sub 50, Drift 7, mix -7, level -6.0, octave -3, amp 2 1 100 2.5, to f1
layer Vent: Idol, velocity 85, Level 1 0, Noise 100, Colour 0.8, Drift 7, mix -5, level -5.9, amp 2 1 100 2, to f2
layer Field: Codex / Phaser Rows / Spectral, Frame 20, Spread 3, mix -5, level -4.5, octave -1, amp 3 1 100 3, voices 3, detune 10, to f2, pan 20
layer Console: Idol, Shape 1 1, Level 1 80, Shape 2 3, Level 2 20, Tune 2 12, Drift 7, mix 0, level -3.5, octave 2, delay 1, amp 0.004 0.21 0 0.1, loop, to effects, pan -60
layer Hull: Iron / Plate / Steel / Hand / Rings on, Hardness 20, Contact 6, Decay 5, Damping 30, Size -20, mix 3, level 2.0, octave 0, amp 0.001 1 100 4, to effects
layer Strain: Idol, Shape 1 3, Level 1 100, delay 1.8, amp 0 4.7 0 0.02, loop, mute, key follow 0
layer Radio: Legion / Talker, Model 25, Size 40, Sound 55, mix -7, level -6.7, delay 4.8, amp 0.08 7.7 0 0.4, loop, curve -75, pan 55, to effects
tie Strain > Hull strike 75, own 0, threshold -40, hold 300, before 6
tie Engine > Hull excite 25, own 70
tie Vent > Field vocode 90, bands 30, unvoiced 10
tie Engine > Vent ring 90, bias 10
route random 1 > Radio.Sound 45, both
route random 1 > Radio.decay 14, both
steps 1: rate 1/16, count 23, both ways on, values 0 -1 0.58 -1 -1 0 -1 -1 -1 -1 1 -1 -1 0.25 -1 -1 -1 -1 0 0 -1 -1 -1
random 1: rate 0.27, seed 4
route steps 1 > Console.level 45, both
route random 1 > Console.semitone 28, both
route random 1 > Console.level 18, both
route random 1 > Strain.decay 16, both
route random 1 > Strain.level 16, both
route random 1 > Hull.Size 15, both
lfo 1: Sine, rate 0.047
lfo 2: Sine, rate 0.073, phase 140
lfo 3: Sine, rate 0.19
route lfo 1 > f1.cutoff 9, both
route lfo 2 > f2.cutoff 11, both
route lfo 2 > Field.Frame 45, both
route lfo 3 > Engine.level 4, both
route lfo 1 > Field.level 9, both
filter 1: Ladder low-pass 24, cutoff 240, reso 25, drive 8
filter 2: Phaser 8, cutoff 700, reso 45, mix 70
set filter routing Parallel
fx Reverb: Hall, size 65, decay 4.5, mix 22
hold 8
set Drift 12, Analog 20, Voice spread 8, Width 60, Epic 46, Clip 0, Tail 65, Scale 9
fx EQ: Low cut 32 0 0.7, High shelf 9000 -3.0 0.7
macro Hull: Hull.level by 11, Strain.decay to 1.2, Engine.level by -8
macro Console: Console.level by 13, Console.octave to 3, Vent.level by -8, Engine.level by -4
macro Thrust: Engine.level by 8, Engine.drive to 10, f1.cutoff to 1000, Vent.level by -8, Field.level by -6
macro Vents: Vent.level by 8, Field.level by -8
macro Field: Field.level by 12, f2.reso to 85, Engine.level by -8, Vent.level by -5
macro Alarm: Console.octave to 1, Console.level by 17, Console.Shape 1 to 3, Console.decay to 0.09
macro Drifting: Engine.level by -22, Vent.level by -8
macro Hangar: Reverb.mix to 65, Reverb.decay to 10
set Voices 10
set Bass 16, OTT 35
)",
R"(Cold Lanterns
Wet bronze sings by itself in a flooded chapel; a lantern knocks and a deep bell answers. Try Procession.
horror, bronze, water, struck, chapel
main -6.1
layer Lantern: Legion / Water rods, Water 40, Bow 0, Rods 45, velocity 80, mix 0, level -5.4, amp 0.001 1 100 5, to effects, pan -35
layer Far lantern: Legion / Water rods, Water 30, Bow 0, Rods 50, velocity 75, mix 1, level -9.5, octave -1, semitone 3, amp 2.2 1 100 4.5, to f1, pan 20
layer Halo: Codex / Cold Nave / Cross-fade, Frame 20, mix -7, level -10.7, octave -1, amp 3 1 100 3.5, to f1
layer Breath: Choir / Alto / Breath / from O / to U, Count 3, Air 80, mix -6, level -5.7, octave -1, amp 2.4 3.2 25 2.6, loop, to f1, pan -10
layer Floor: Idol, Shape 1 0.8, Level 1 80, Shape 2 1, Level 2 60, Tune 2 0.11, Noise 8, Colour 0.3, Drift 8, mix -4, level -8.2, octave -2, drive 6, amp 2.8 1 100 4, to f2
layer Steps: Idol, Shape 1 3, Level 1 100, amp 0 1.9 0 0.06, loop, mute, key follow 0
layer Slow steps: Idol, Shape 1 1.2, Level 1 80, octave -1, semitone 3, delay 0.4, amp 1.9 3.6 25 1.8, loop, mute
layer Toll: Iron / Bell / Bronze / Mallet / Rings on, Hardness 30, Contact 4, Decay 7, Damping 35, Size -5, mix -3, level 2.0, octave -1, delay 3.4, amp 0.001 1 100 4, pan 25, to effects
tie Steps > Lantern strike 75, own 30, threshold -36, hold 400, before 6
tie Slow steps > Far lantern excite 70
tie Lantern > Halo vocode 80, bands 26, unvoiced 10
tie Floor > Breath ring 65, bias 35
random 1: rate 0.61, smooth 0, seed 321
random 2: rate 0.23, smooth 70, seed 322
lfo 1: Sine, rate 0.059
lfo 2: Sine, rate 0.037, phase 200
route random 1 > Steps.decay 14, both
route random 1 > Slow steps.decay 12, both
route random 1 > Lantern.semitone 7, both
route random 2 > Slow steps.level 5, both
route random 2 > Lantern.Water 35, both
route random 1 > Lantern.pan 55, both
route lfo 1 > Halo.level 9, both
route lfo 2 > Floor.level 6, both
route lfo 1 > f1.cutoff 10, both
route wheel > Far lantern.Bow 35
route velocity > f1.cutoff 12
filter 1: OTA low-pass 12, cutoff 1500, reso 20, drive 6, key follow 25
filter 2: Ladder low-pass 24, cutoff 380, reso 24, drive 8
set filter routing Parallel
fx Reverb: Hall, size 58, decay 4, mix 30
fx EQ: Low cut 34 0 0.7, High shelf 10500 -3.5 0.7
hold 9
set Drift 20, Analog 28, Width 55, Epic 56, Clip 0, Tail 70, Scale 7
macro Procession: Steps.decay to 0.3, Slow steps.decay to 0.6, Lantern.level by 3
macro Lantern: Lantern.level by 9, Lantern.octave to 1
macro Flooded: Lantern.Water to 100, Far lantern.Water to 100, Far lantern.level by 5
macro Breath: Breath.level by 13, Halo.level by -5
macro Halo: Halo.level by 13, Halo.Frame to 80
macro Floor: Floor.level by 9, f2.cutoff to 900
macro Snuffed: Far lantern.level by -12, Lantern.level by -6
macro Nave: Reverb.mix to 80, Reverb.decay to 8, Breath.level by 5
set Voices 7
set Bass 16, OTT 35
)",
R"(Singing Dunes
Hot sand sliding until the whole slope hums one note, then letting go in great falls. Try Slide and Glare.
desert, heat, sand, drone, sun
main 0.3
layer Sand: Idol, velocity 85, Level 1 0, Noise 100, Colour 1.9, Drift 9, mix -3, level -9.6, amp 0.6 1 100 2, to f1
layer Grains: Legion / Falling grains, Scatter 70, Grains 75, Direction 60, High cut 6000, mix 0, level 4.0, octave 1, amp 1.2 1 100 1.5, to f1, pan -40
layer Hum: Idol, velocity 85, Shape 1 1.4, Level 1 80, Shape 2 1.4, Level 2 80, Tune 2 0.14, Noise 6, Drift 9, mix 0, level -16.0, octave -1, amp 2.5 1 100 3, to f2
layer Slope: Idol, Shape 1 2, Level 1 80, Shape 2 1, Level 2 50, Tune 2 -0.22, Drift 9, mix -8, level -22.0, octave -2, semitone 7, amp 3.5 1 100 3, to f2, pan 30
layer Glare: Strings / Bowed / Steel, Speed 12, Force 20, Rosin 40, Place 4, Body mix 10, mix -5, level -19.7, octave 2, semitone 2, amp 4 1 100 2.5, to effects, pan 20
layer Footing: Idol, Shape 1 0.5, Level 1 30, Noise 100, Colour 0.1, octave -3, mute, amp 1 1 100 1
layer Fall: Idol, Level 1 0, Noise 100, Colour 1.2, Drift 8, mix 0, level -12.7, delay 3, amp 1.8 6.5 0 1.5, loop, curve -55, pan 40, to effects
layer Slip: Legion / Falling grains, Scatter 60, Grains 90, Direction 40, High cut 900, mix -3, level -12.5, octave -2, delay 3.3, amp 1.5 6.5 0 1.5, loop, curve -55, pan -20, to effects
tie Footing > Hum ring 45, bias 55
tie Sand > Glare ring 55, bias 30
tie Hum > Sand vocode 45, bands 24, unvoiced 70
tie Slope > Grains duck 45, threshold -34, release 400
route lfo 2 > Fall.pan 60, both
random 1: rate 0.8, smooth 90, seed 501
random 2: rate 0.21, smooth 60, seed 502
route random 1 > Sand.level 10, both
route random 1 > f1.cutoff 9, both
route random 2 > Hum.level 7, both
route random 2 > Hum.fine 30, both
route random 1 > Slope.level 8, both
lfo 1: Sine, rate 0.043
lfo 2: Sine, rate 0.071, phase 90
lfo 3: Sine, rate 6.3
route lfo 1 > f2.cutoff 10, both
route lfo 2 > Grains.level 11, both
route lfo 2 > Sand.pan 55, both
route lfo 3 > Hum.fine 4, both
route lfo 1 > Glare.level 12, both
filter 1: OTA band-pass, cutoff 2600, reso 26, drive 3, level 4
filter 2: OTA low-pass 24, cutoff 420, reso 30, drive 11
set filter routing Parallel
fx Chorus: Ensemble, voices 3, rate 0.21, depth 6, mix 20
fx Reverb: Hall, size 70, decay 3, mix 18
hold 8
set Drift 20, Analog 35, Voice spread 26, Width 60, Epic 44, Clip 0, Tail 60, Scale 6
fx EQ: Low cut 36 0 0.7, High shelf 11000 -5.8 0.7
macro Slide: Sand.level by 6, Grains.level by 2, Grains.drive to 6, f1.cutoff to 4200
macro Glare: Glare.level by 12, f1.level to -3
macro Song: f2.cutoff to 2600, Hum.Shape 1 to 2, Hum.octave to 0
macro Quake: Slope.octave to -3, Slope.level by 7, Slope.drive to 12
macro Mirage: Chorus.mix to 90, Chorus.depth to 16, lfo 3.rate to 3
macro Wind: f1.cutoff to 700, f1.reso to 65, Sand.level by 9
macro Dusk: f2.cutoff to 160, Sand.level by -8
macro Horizon: Reverb.mix to 65, Reverb.decay to 8
set Voices 8
set Bass 16, OTT 35
)",
R"(Storm Cellar
The storm is upstairs: thunder, boards that rattle, dust that falls, a hatch that holds for now. Try Hatch.
storm, wind, shelter, rattle, tension
main 3.5
layer Storm: Idol, velocity 85, Shape 1 1.6, Level 1 30, Noise 100, Colour 0.3, Drift 6, mix -2, level -8.4, octave -2, amp 1.2 1 100 2, to f1
layer Howl: Breath / Flute / Breath / Overblow 1, Pressure 1.3, Hiss 60, Bell 30, Vibrato 40, mix -4, level -12.5, octave -1, amp 2 1 100 1.8, to f1, pan 35
layer Boards: Iron / Bar / Wood / Hand / Rings on, Hardness 45, Decay 0.12, Damping 50, Size -5, mix 3, level 2.0, drive 8, amp 0.001 1 100 0.2, to f2, pan -40
layer Hatch: Iron / Plate / Armour / Hammer / Rings on, Hardness 40, Contact 3, Decay 0.7, Damping 45, Size -14, mix 4, level 3.0, drive 8, octave -1, amp 0.001 1 100 1, to f2, pan 10
layer Push: Idol, Shape 1 3, Level 1 100, delay 1.1, amp 0 2.9 0 0.02, loop, mute, key follow 0
layer Shake: Idol, Shape 1 3, Level 1 100, amp 0 0.075 0 0.015, loop, mute, key follow 0
layer Dust: Idol, Level 1 0, Noise 100, Colour 2.2, Drift 6, mix -7, level -13.0, amp 1 1 100 1, to effects, pan 30
layer Thunder: Idol, Shape 1 0.5, Level 1 30, Noise 100, Colour 0.1, Drift 8, mix 0, level -6.5, octave -2, drive 6, delay 4, amp 0.04 8.4 0 2, loop, curve -75, pan -20, to effects
tie Shake > Boards strike 60, own 0, threshold -34, hold 30, before 6
tie Push > Hatch strike 85, own 0, threshold -40, hold 250, before 6
tie Boards > Dust vocode 70, unvoiced 25, bands 20, release 350
tie Storm > Howl excite 80, own 40
tie Hatch > Storm duck 55, threshold -26, release 500
route random 2 > Thunder.level 8, both
random 1: rate 1.9, smooth 55, seed 640
random 2: rate 0.58, seed 641
route random 1 > Shake.level 34, both
route random 1 > Shake.decay 6, both
route random 1 > f1.cutoff 13, both
route random 1 > Storm.level 7, both
route random 1 > Howl.semitone 16, both
route random 2 > Push.decay 16, both
route random 2 > Push.level 18, both
route random 2 > Hatch.Size 10, both
lfo 1: Sine, rate 0.08
route lfo 1 > Storm.pan 45, both
route lfo 1 > Howl.level 11, both
route random 2 > Boards.Size 14, both
filter 1: Ladder low-pass 12, cutoff 360, reso 42, drive 8
filter 2: Struck body, cutoff 280, reso 15, mix 40
set filter routing Parallel
fx Compressor: threshold -26, ratio 2.5, attack 20, release 200, makeup 3
fx Reverb: Room, size 14, decay 0.7, mix 16
hold 8
set Drift 16, Analog 29, Voice spread 26, Width 50, Epic 36, Clip 0, Tail 50, Scale 3, Bass 30, Punch 0, Drop 14, Length 5, Sub tune 45
fx EQ: Low cut 34 0 0.7, High shelf 10166 -5.8 0.7
macro Hatch: Hatch.level by 3, Hatch.drive to 16, Hatch.Decay to 1.6, Hatch.Hardness to 75, Push.decay to 0.9, f1.level to -8
macro Boards: Boards.level by 4, Boards.drive to 20, Boards.Decay to 0.45, f1.level to -8, Thunder.level by -8
macro Howl: Howl.level by 14, f1.reso to 75
macro Outside: f1.cutoff to 1900, Storm.level by 3
macro Dust: Dust.level by 19
macro Lull: Storm.level by -12, Boards.level by -20, Push.decay to 8
macro Deep hole: Reverb.mix to 60, Reverb.size to 45, Reverb.decay to 3.5
macro Tin shed: Boards.Damping to 0, Boards.Decay to 1, Boards.Size to 12, Hatch.Size to 4
set Voices 9
set OTT 35
)",
R"(Wire Valley
Miles of wire between poles, humming in the gusts, with half a voice caught in it. Try Voice and Strain.
wires, radio, static, desolate, tone
main -8.1
layer Wire: Strings / Bowed / Wire / Two / Apart 45, Speed 9, Force 30, Rosin 35, Place 6, Sympathy 100, Body mix 15, mix 0, level -4.5, octave -1, amp 2 1 100 3, to f1
layer Pole: Idol, Shape 1 0.8, Level 1 70, Shape 2 1.9, Level 2 50, Tune 2 0.12, Drift 7, mix -11, level -9.9, octave -2, amp 2.5 1 100 2.5, to f1
layer Carrier: Idol / Ring, Shape 1 0, Level 1 70, Shape 2 1, Level 2 60, Tune 2 15.3, Noise 15, Colour 1.6, Drift 7, mix -4, level -7.6, octave 1, amp 1.5 1 100 1, to f2, pan -40
layer Voice: Legion / Talker, Model 20, Size 45, Sound 40, mix -1, level 2.0, octave -1, delay 1.4, amp 0.2 1.7 0 0.4, loop, to f2, pan 40
layer Static: Idol, Level 1 0, Noise 100, Colour 1.4, Drift 7, mix -9, level -10.6, amp 1 1 100 0.8, to f2
layer Snap: Idol, Shape 1 3, Level 1 40, Noise 100, Colour 2, Drift 7, mix -6, level -5.9, delay 0.6, amp 0 0.9 0 0.02, loop, curve -98, to effects, pan 60
layer Gust: Idol, Level 1 0, Noise 100, Colour 0.7, Drift 8, mix -4, level -5.1, delay 2.2, amp 2.2 5.5 0 2, loop, curve -35, pan -25, to effects
tie Voice > Static vocode 90, unvoiced 35, bands 18
tie Voice > Wire excite 35
tie Carrier > Voice ring 65, bias 30
tie Pole > Wire ring 65, bias 25
route lfo 2 > Gust.pan 50, both
tie Gust > Wire excite 30
random 1: rate 0.9, seed 77
random 2: rate 0.37, seed 78, smooth 40
route random 1 > Voice.Sound 45, both
route random 1 > Voice.decay 20, both
route random 1 > Voice.level 13, both
route random 1 > Snap.decay 25, both
route random 1 > Snap.level 18, both
route random 2 > Wire.Speed 14, both
route random 2 > Wire.level 4, both
route random 2 > Carrier.Tune 2 30, both
lfo 1: Sine, rate 0.053
lfo 2: Sine, rate 0.082, phase 170
lfo 3: Sine, rate 0.6
route lfo 1 > f1.cutoff 12, both
route lfo 2 > f2.cutoff 9, both
route lfo 2 > Carrier.level 9, both
route lfo 3 > Wire.fine 7, both
filter 1: State low to high, cutoff 1100, reso 15, character 15, drive 5
filter 2: Telephone, cutoff 1300, reso 30, drive 8
set filter routing Parallel
fx Delay: Tape, ms, 1 time 0.33, 1 level 55, feedback 45, waver 60, mix 15
fx Reverb: Spring, size 40, decay 3.4, mix 22
hold 8
set Drift 14, Analog 32, Voice spread 22, Width 60, Epic 46, Clip 0, Tail 65, Scale 8
fx Drive: Transformer, amount 3.6, bias 27
fx EQ: Low cut 40 0 0.7, High shelf 9500 -5.2 0.7
macro Voice: Voice.level by 11, Voice.decay to 4, Wire.level by -9, Pole.level by -5
macro Strain: Wire.Force to 90, Wire.Speed to 40
macro Static: Static.level by 16, Snap.level by 12
macro Carrier: Carrier.level by 14
macro Poles: Pole.level by 8, Pole.drive to 14
macro Other band: f2.cutoff to 3400, Voice.octave to 1
macro Snowed in: f1.cutoff to 320, Wire.level by -8, Static.level by 10
macro Far line: Delay.mix to 55, Reverb.mix to 60
set Voices 8
set Bass 16, OTT 35
)",
R"(Sunken Chapel
Water stands in the nave; far voices and drops. Hold a low chord.
ambience, water, chapel, dungeon
main -5.0
layer Room tone: Noise / Space, Colour 30, Movement 40, mix -5, level -9.9, amp 2 1 100 3
layer Drips: Legion / Droplets, Scatter 85, Density 25, Chord 40, mix -4, level 2.0, amp 0.5 1 100 2, to effects
layer Voices: Choir / Alto / Soft / from U / to O, Count 4, Air 50, Scatter 18, mix -8, level -7.4, amp 3 1 100 3, to f1
layer Hull: Idol, Shape 1 0, Level 1 100, octave -2, mix -9, level -10.4, amp 3 1 100 3
layer Knock: Iron / Drum / Stone / Mallet, Hardness 15, Decay 1.5, Size -20, mix -8, level 6.0, amp 0.001 2 0 1, to effects
layer Clock: Idol, amp 0 6.3 0 0.02, loop, mute
tie Clock > Knock strike 70, own 0
filter 1: State low-pass, cutoff 1600, reso 10
lfo 1: Sine, rate 0.07
route lfo 1 > Voices.level 30, both
route lfo 1 > Voices.Vowel 30, both
random 2: rate 0.6, smooth 70, seed 201
route random 2 > Drips.level 30, both
route random 2 > Room tone.level 12, both
fx Delay: Dark, ms, 1 time 0.7, 1 level 45, feedback 40, mix 14
fx Reverb: Cave, size 60, decay 6, mix 34
hold 8
fx Drive: Tape, amount 2
random 1: rate 1.3, smooth 42, seed 449
route random 1 > Room tone.fine 8, both
route random 1 > Drips.level 6, both
route velocity > f1.cutoff 16
macro Flooded: Drips.level by 9, Drips.Density to 70
macro Congregation: Voices.level by 9
macro Bell below: Knock.level by 9, Clock.decay to 3
macro Far off: f1.cutoff to 500
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 19, Drive.output to -6
macro Bloom: Room tone.attack to 8, Drips.attack to 9
macro Detune: Room tone.fine to 45, Drips.fine to -30
set Drift 13, Voice spread 9
set Voices 11
set Epic 28, Bass 16, OTT 35
)",
R"(Night Watch Fire
A small fire, wind beyond the wall, something out there now and then.
ambience, fire, camp, night
main -8.5
layer Flames: Noise / Colours, Colour 18, Grain 25, Movement 85, Speed 3.5, High cut 3000, mix -4, level -3.3, amp 1 1 100 2
layer Crackle: Noise / Vinyl, Grain 85, Colour 60, Low cut 900, mix -5, level 2.0, amp 0.5 1 100 1.5
layer Wind: Noise / Space, Colour 55, Movement 90, Speed 0.2, mix -9, level -12.5, amp 3 1 100 3, to f1
layer Owl: Breath / Flute, Pressure 0.4, mix -12, level -6.6, amp 0.15 0.5 0 0.4, loop, to effects, octave 0
layer Low: Idol, Level 1 0, Noise 100, Colour 0.1, mix -10, level -3.8, amp 2 1 100 2
filter 1: State low to high, cutoff 600, reso 30
lfo 1: Sine, rate 0.09
route lfo 1 > f1.cutoff 20, both
route lfo 1 > Wind.level 25, both
random 2: rate 0.8, smooth 50, seed 202
route random 2 > Crackle.level 30, both
route random 2 > Flames.level 14, both
env 3: attack 6, decay 0.1, sustain 100
route env 3 > Owl.level 10
fx Reverb: Hall, size 45, decay 2.4, mix 16
hold 8
fx Drive: Tape, amount 2
random 1: rate 0.8, smooth 70, seed 450
route random 1 > Flames.fine 8, both
route random 1 > Crackle.level 6, both
route velocity > f1.cutoff 12
macro Bigger fire: Flames.level by 7, Crackle.level by 6
macro Storm: Wind.level by 10, lfo 1.rate to 0.3
macro Owls: Owl.level by 9
macro Indoors: Reverb.mix to 6, Wind.level by -9
macro Muffle: f1.cutoff to 421
macro Heat: Drive.amount to 18, Drive.output to -6
macro Bloom: Flames.attack to 8, Crackle.attack to 9
macro Detune: Flames.fine to 30, Crackle.fine to -40
set Drift 6, Voice spread 8
set Voices 11
set Epic 28, Bass 16, OTT 35
)",
R"(Engine Deck
Below decks on something very large and not quite of this world.
ambience, sci-fi, ship, hum
main -6.7
layer Turbine: Idol, Shape 1 2, Level 1 70, Shape 2 3, Level 2 50, Tune 2 0.08, octave -2, mix -3, level 2.0, drive 6, amp 1.5 1 100 2, to f1
layer Vents: Noise / Tape, Colour 45, Grain 4, Hum 30, mix -7, level -7.8, amp 2 1 100 2
layer Pings: Iron / Bell / Glass / Stick / Rings on, Hardness 40, Decay 2, octave 2, mix -15, level -4.4, amp 0.001 1.2 0 1, to effects
layer Relays: Geiger / Classic, Rate 3, Bursts 80, Tube 2600, mix -13, level 0.9, amp 0.5 1 100 1, to effects
layer Throb: Idol, Shape 1 0, Level 1 100, octave -2, fine 8, mix -5, level -6.4, amp 2 1 100 2
layer Clock: Idol, amp 0 4.7 0 0.02, loop, mute
tie Clock > Pings strike 70, own 0
filter 1: Ladder low-pass 24, cutoff 700, reso 30, drive 6
lfo 1: Sine, rate 0.11
route lfo 1 > f1.cutoff 12, both
lfo 2: Sine, rate 1.6
route lfo 2 > Throb.level 20, both
fx Reverb: Plate, size 40, decay 2.4, mix 18
hold 8
fx Drive: Tape, amount 2
random 1: rate 0.6, smooth 38, seed 451
route random 1 > Turbine.fine 8, both
route random 1 > Vents.level 6, both
route velocity > f1.cutoff 17
macro Full power: f1.cutoff to 2600, Turbine.drive to 16
macro Alerts: Pings.level by 10, Clock.decay to 1.6
macro Geiger deck: Relays.level by 9, Relays.Rate to 30
macro Hull breach: Vents.level by 10, Vents.Colour to 85
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 23, Drive.output to -6
macro Bloom: Turbine.attack to 8, Vents.attack to 9
macro Detune: Turbine.fine to 30, Vents.fine to -30
set Drift 7, Voice spread 13
set Voices 11
set Epic 28, Bass 16, OTT 35
)",
R"(Swamp at Midnight
Frogs, insects and bad water. Nothing here is friendly.
ambience, swamp, insects, frogs
main -3.7
layer Crickets: Flame / Algorithm 5, Level 1 80, Level 2 60, Ratio 2 3, Depth 30, octave 3, mix -10, level 4.4, amp 0.5 1 100 1.5
layer Frogs: Legion / Talker, Model 20, Size 75, Sound 35, octave -1, mix -5, level 2.0, amp 0.02 0.25 0 0.1, loop, to f1
layer Mire: Legion / Droplets, Scatter 70, Density 30, Chord 0, octave -1, mix -8, level 4.9, amp 0.5 1 100 2, to effects
layer Air: Noise / Space, Colour 40, Movement 50, mix -8, level -9.1, amp 2 1 100 2
layer Swell: Choir / Bass / Breath / from U / to O, Count 3, Air 90, octave -1, mix -13, level -7.0, amp 3 1 100 3, to effects
filter 1: Vowel Ah to Oh, cutoff 500, reso 40
steps 1: rate 1/16, count 6, values 1 0 1 0 1 0
route steps 1 > Crickets.level 60
random 2: rate 1.4, smooth 30, seed 203
route random 2 > Frogs.level 45, both
route random 2 > Frogs.fine 90, both
route random 2 > Crickets.fine 20, both
fx Reverb: Hall, size 50, decay 2.6, mix 20
hold 8
fx Drive: Tape, amount 2
random 1: rate 2.0, smooth 49, seed 452
route random 1 > Crickets.fine 8, both
route random 1 > Frogs.level 6, both
route velocity > f1.cutoff 15
macro Frog chorus: Frogs.level by 8, Frogs.decay to 0.5
macro Hot night: Crickets.level by 9
macro Bubbling: Mire.level by 10
macro Fog: f1.cutoff to 250, Swell.level by 9
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 19, Drive.output to -6
macro Bloom: Crickets.attack to 8, Frogs.attack to 9
macro Detune: Crickets.fine to 35, Frogs.fine to -30
set Drift 9, Voice spread 16
set Epic 28, Bass 16, OTT 35
)",
R"(Iron Market
A far square: hammers, carts and murmur, heard from a high window.
ambience, town, smithy, fantasy
main -6.1
layer Murmur: Choir / Tenor / Breath / from A / to O, Count 8, Scatter 50, Timing 150, Air 60, mix -5, level 2.0, amp 1.5 1 100 2, to f1
layer Smith: Iron / Bar / Steel / Hammer / Rings on, Hardness 85, Decay 1, octave 1, mix -9, level 0.8, amp 0.001 0.7 0 0.5, to effects
layer Cart: Legion / Shakers, Object 80, Shake 60, Decay 60, octave -2, mix -9, level 6.0, amp 1 1 100 1, to f1
layer Breeze: Noise / Space, Colour 50, Movement 60, mix -8, level -7.3, amp 2 1 100 2
layer Clock: Idol, amp 0 1.3 0 0.02, loop, mute
tie Clock > Smith strike 80, own 0
filter 1: State low-pass, cutoff 2400, reso 8
random 1: rate 6, smooth 60, seed 204
route random 1 > Murmur.Vowel 50, both
route random 1 > Murmur.level 18, both
random 2: rate 0.25, smooth 60, seed 205
route random 2 > Smith.level 40, both
route random 2 > Cart.level 45, both
fx Reverb: Hall, size 40, decay 1.8, mix 24
hold 8
fx Drive: Tape, amount 2
route velocity > f1.cutoff 13
macro Busy: Murmur.level by 7, Clock.decay to 0.6
macro Forge: Smith.level by 9
macro Wagons: Cart.level by 10
macro Shutters: f1.cutoff to 600
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 24, Drive.output to -6
macro Bloom: Murmur.attack to 8, Smith.attack to 9
macro Detune: Murmur.fine to 45, Smith.fine to -40
set Drift 12, Voice spread 16
set Epic 28, Bass 16, OTT 35
)",
R"(Wind on the Pass
High cold wind that whistles in the rocks.
ambience, wind, mountain, cold
main -13.8
layer Gale: Noise / Space, Colour 45, Movement 90, Speed 0.5, mix 0, level -0.3, amp 2 1 100 3, to f1
layer Whistle: Noise / Colours, Resonance 92, Tone 900, Movement 60, mix -8, level -8.6, amp 3 1 100 3
layer Second: Noise / Colours, Resonance 90, Tone 1350, Movement 70, Speed 0.4, mix -12, level -11.7, amp 4 1 100 3
layer Rumble: Noise / Colours, Colour 5, High cut 400, Movement 80, mix -7, level 2.0, amp 2 1 100 3
filter 1: State low to high, cutoff 800, reso 35
lfo 1: Sine, rate 0.13
lfo 2: Sine, rate 0.083
route lfo 1 > f1.cutoff 25, both
route lfo 1 > Whistle.Tone 8, both
route lfo 2 > Whistle.level 40, both
route lfo 2 > Second.Tone 6, both
random 2: rate 0.5, smooth 70, seed 206
route random 2 > Gale.level 22, both
route random 2 > Second.level 35, both
fx Reverb: Hall, size 70, decay 3, mix 18
hold 8
fx Drive: Tape, amount 2
random 1: rate 1.8, smooth 64, seed 454
route random 1 > Gale.fine 8, both
route random 1 > Whistle.level 6, both
route velocity > f1.cutoff 15
macro Howl: Whistle.level by 9, Second.level by 9
macro Blizzard: Gale.level by 6, f1.cutoff to 3500
macro Thunder far: Rumble.level by 9
macro Shelter: f1.cutoff to 250, Whistle.level by -9
macro Hall: Reverb.mix to 50, Reverb.decay to 8
macro Heat: Drive.amount to 22, Drive.output to -6
macro Bloom: Gale.attack to 8, Whistle.attack to 9
macro Detune: Gale.fine to 35, Whistle.fine to -30
set Drift 11, Voice spread 12
set Epic 28, Bass 16, OTT 35
)",
R"(Siege At Dawn
A battle far off: horns, dull blows and smoke on the wind.
ambience, battle, distant, war
main 1.8
layer Horns: Legion / War horns, Section 30, Blow 80, Growl 65, octave -1, level -12, amp 4 1 100 4, to effects
layer Catapults: Legion / Bass drum, Attack 30, Brightness 15, Decay 70, octave -2, level -8, amp 0.002 1.5 0 0.6, loop, to effects, pan -30
layer Fire: Legion / Falling grains, Scatter 60, Grains 65, Direction 15, Spread 90, level -13, amp 3 1 100 3, to effects
layer Smoke: Noise / Colours, Colour 30, Grain 45, Movement 60, Resonance 25, level -13, amp 3 1 100 3, to effects
layer Voices: Dust / Panic, Density 40, Size 180, Stereo 80, Position 30, level -18, amp 3 1 100 3, to effects
random 1: rate 0.3, smooth 60
route random 1 > Catapults.decay 20, both
filter 1: State low-pass, cutoff 3500, reso 8, drive 5
fx Drive: Tape, amount 4
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Delay: Stones: Cavern Collapse, mix 16
fx Reverb: Cave, size 80, decay 5, mix 32
macro Weight: Horns.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Catapults: Catapults.level by +8
macro Fire: Fire.level by +8
set Epic 28, Bass 16, OTT 36, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 4
)",
R"(Goblin Warren
Dripping tunnels, scheming voices and a drum somewhere deeper.
ambience, cave, goblin, crowd
main 2.7
layer Gossip: Dust / Mischief, Density 40, Size 180, Stereo 80, Position 30, level -10, amp 1 1 100 2, to effects
layer Drips: Legion / Droplets, Scatter 80, Density 80, Chord 60, level -13, amp 1 1 100 2, to effects
layer Deep drum: Legion / Hand drum, Skin 25, Hit 50, Damping 45, octave -2, level -9, amp 0.002 1.8 0 0.6, loop, to effects
layer Air: Noise / Colours, Colour 25, Grain 45, Movement 60, Resonance 25, level -15, amp 2 1 100 2, to effects
layer Echo: Choir / Bass / Hard / from U / to U, Count 4, Throat -8, Air 30, Tension 70, Vibrato 15, Glide 300, octave -2, level -18, amp 4 1 100 4, to f1
filter 1: State low-pass, cutoff 8000, reso 8, drive 5
fx Drive: Tape, amount 3
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Reverb: Cave, size 60, decay 4, mix 30
macro Weight: Gossip.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 78
macro Drips: Drips.level by +8
macro Deep drum: Deep drum.level by +8
set Epic 28, Bass 16, OTT 36, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 4
)",
R"(Frozen Citadel
Wind through broken towers, a bell that rings itself.
ambience, ice, wind, ruin
main 0.1
layer Gale: Breath / Flute / Breath, Pressure 0.7, Hiss 100, Bell 60, octave -1, level -8, amp 3 1 100 3, to effects
layer Whistle: Breath / Flute / Breath, Pressure 0.7, Hiss 100, Bell 60, octave 1, level -15, amp 4 1 100 4, to effects
layer Snow: Noise / Colours, Colour 75, Grain 45, Movement 60, Resonance 25, level -14, amp 3 1 100 3, to effects
layer Far bell: Legion / Tower bell, Detune 65, Ring 85, Brightness 30, octave -1, level -12, amp 0.002 6 0 3, loop, to effects
layer Deep: Idol, Shape 1 0, Level 1 100, Level 2 0, octave -3, level -14, amp 0.006 9 0 0.4, to direct
random 1: rate 0.2, smooth 80
route random 1 > Gale.level 8, both
route random 1 > f1.cutoff 15, both
filter 1: State low-pass, cutoff 9000, reso 8, drive 5
fx Drive: Tape, amount 2
fx Compressor: threshold -24, ratio 4, attack 14, release 160, makeup 5
fx Delay: Stones: Spell Trail, mix 16
fx Reverb: Hall, size 80, decay 6, mix 30
macro Weight: Deep.level by +5, Bass to 75
macro Muffle: f1.cutoff to 260
macro Hall: Reverb.mix to 55, Reverb.decay to 11
macro Grind: Drive.amount to 30, Drive.output to -8
macro Crush: OTT to 85
macro Giant: Scale to 9, Tail to 90, Reverb.size to 30
macro Gale: Gale.level by +8
macro Whistle: Whistle.level by +8
set Epic 28, Bass 16, OTT 36, Clip 45, Width 35, Room 10, Drift 12, Voice spread 14, Sub tune 40, Tail 0
hold 4
)",
    };
}
