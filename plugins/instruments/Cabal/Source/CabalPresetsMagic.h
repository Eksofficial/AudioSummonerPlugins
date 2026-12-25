#pragma once
// Cabal: factory presets, magic. How they are written: CabalPresets.h. Each has a cast, a body and an aftermath. Lane 1 is the power of it, lane 2 where it goes.
namespace cnc::factory
{
    inline const char* const kMagic[] = {
R"(Kindle Word
One hoarse word, and the air in front of the mouth takes fire with a deep whoomph. Try Word, and longer lengths.
fire, spell, cast, flame, voice
main 0.4
layer Word: Choir / Bass / Hard / from E / to O, velocity 100, Count 1, Air 45, Tension 75, Glide 260, Throat -3, mix 0, level 2.0, amp 0.005 0.4 0 0.12, drive 6
layer Catch: Legion / Sparks, velocity 100, Scatter 80, Density 78, Filter 80, mix -8, level 4.2, octave 1, delay 0.24, amp 0.002 0.22 0 0.2, to effects
layer Fire: Idol, velocity 95, Level 1 0, Noise 100, Colour 0.25, Drift 9, mix 0, level -2.7, delay 0.3, amp 0.18 1.2 45 0.8
layer Roar: Breath / Lips, velocity 95, Pressure 4, Growl 80, Bell 220, Hiss 40, mix -2, level -3.3, octave -2, delay 0.3, amp 0.15 1 60 0.7
layer Tongue: Idol, Shape 1 2, Level 1 70, Noise 80, Colour 0.1, Drift 20, octave -4, semitone 4, mute, amp 0.01 1 100 0.5
layer Embers: Legion / Sparks, velocity 100, Scatter 65, Density 34, Filter 55, Low cut 700, mix -9, level 4.0, drive 14, delay 0.9, amp 0.5 1 100 1.9, to effects
layer Boom: Legion / Bass drum, Attack 35, Brightness 25, Decay 75, velocity 100, mix -2, level -4.9, octave -2, semitone -5, delay 0.28, amp 0 1.4 0 1, to effects
layer Cinders: Legion / Droplets, Scatter 90, Density 65, Chord 70, Blend 100, velocity 85, mix -11, level -9.4, octave 1, delay 0.7, amp 0.05 1.6 0 1.2, to effects
tie Tongue > Fire ring 85, bias 35
tie Word > Roar vocode 70, bands 20, release 220
tie Fire > Word vocode 40, bands 26
filter 1: Ladder low-pass 12, cutoff 500, reso 18, drive 6, character 30
route lane 1 > f1.cutoff to 5200
route lane 1 > Roar.octave 6
route velocity > f1.cutoff 12
fx Compressor: threshold -26, ratio 3, attack 12, release 160, makeup 6
fx Reverb: Cave, size 34, decay 2.2, mix 18
gesture 2: once, key C3, pitch 0:-2 0.12:1 0.35:3 1:-4, level 0:1 0.6:1 1:0.35, lane 1 0:0.25 0.14:0.1 0.3:1:0.4 0.6:0.55 1:0.05
set Drift 16, Analog 29, Voice spread 16
random 2: rate 1.13, smooth 60, seed 420
route random 2 > f1.cutoff 2.9, both
fx Drive: Transformer, amount 4.0, bias 32
fx EQ: High shelf 10000 -4.2 0.7
macro Word: Word.level by 5, Word.decay to 0.9, Fire.level by -8, Roar.level by -5
macro Blaze: Fire.level by 5, f1.cutoff to 2600, Fire.Colour to 0.9
macro Dragon: Roar.level by 14, Roar.octave to -3, Fire.level by -6
macro Crackle: Embers.Density to 75, Catch.Density to 100, Fire.level by -9, Roar.level by -6, Embers.octave to 1
macro Flutter: Tongue.octave to -2, Tongue>Fire.bias to 0
macro Cold fire: Fire.Colour to 2.6, f1.reso to 70, Embers.octave to 2
macro Smoulder: f1.cutoff to 130, Catch.level by -20
macro Cavern: Reverb.mix to 60, Reverb.decay to 6
set Epic 65, Scale 5, Tail 45
)",
R"(Frost Lattice
Ice grows along a wall, locks with a deep crack, and sheds glittering splinters. Try Crack and Thin.
ice, frost, spell, crystal, freeze
main -2.4
layer Growth: Legion / Droplets, Scatter 60, Density 88, Chord 20, mix -3, level 2.0, octave 2, amp 0.1 0.9 0 0.2, to effects
layer Needles: Iron / Bar / Glass / Stick / Rings on, Hardness 95, Contact 0.2, Decay 1.4, Damping 10, Stretch 22, mix -4, level 0.3, octave 2, amp 0.001 1 100 0.8, pan -40
layer Creak: Strings / Bowed / Wire, Speed 3, Force 90, Rosin 95, Stiffness 70, Body mix 20, mix -7, level -1.3, octave 1, amp 0.05 0.95 0 0.1, pan 35
layer Lock: Iron / Plate / Glass / Hammer / Rings on, Hardness 100, Contact 0.3, Decay 2.6, Damping 12, Size -8, mix 0, level -2.9, delay 1.05, amp 0.001 1 100 1.4
layer Split: Idol, delay 1.05, Shape 1 3, Level 1 40, Noise 100, Colour 1.7, Drift 6, mix -5, level -2.3, octave 1, amp 0.001 0.07 0 0.05
layer Rime: Codex / Glass Rim / Spectral, Frame 20, Spread 2, Jitter 30, mix -12, level -14.2, octave 1, delay 1.05, amp 0.05 1 100 1.8, to effects
layer Boom: Legion / Bass drum, Attack 45, Brightness 25, Decay 75, velocity 85, mix -1, level -1.0, octave -2, semitone -5, delay 1.05, amp 0 1.6 0 1, to effects
layer Glitter: Legion / Droplets, Scatter 80, Density 75, Chord 20, Blend 100, velocity 85, mix -10, level -6.7, octave 2, delay 1.12, amp 0.05 2.2 0 1.2, to effects
tie Growth > Needles strike 90, own 0, threshold -38, hold 40, before 3
tie Creak > Needles excite 60
tie Lock > Rime vocode 60, bands 28, release 700
route lane 1 > Creak.Speed to 18
route lane 1 > Needles.semitone to 7
filter 1: State high-pass, cutoff 120, reso 5
fx Transient: Highs, attack 4
fx Reverb: Plate, size 24, decay 2.8, high decay 1.4, mix 24
gesture 1.7: once, key C3, pitch 0:-4 0.6:5 0.62:0 1:-1, lane 1 0:0 0.6:1 0.62:0 1:0
set Drift 14, Analog 19, Voice spread 14
random 2: rate 1.03, smooth 60, seed 898
route random 2 > f1.cutoff 2.0, both
fx Drive: Tape, amount 7.0, bias 29
fx EQ: High shelf 9666 -4.0 0.7
macro Crack: Split.level by 7, Lock.level by 3, Growth.level by -8
macro Thin: Lock.Size to 10, Needles.octave to 3
macro Glacier: Lock.Size to -24, Creak.octave to -1, Lock.level by 4
macro Creak: Creak.level by 9, Creak.decay to 1.7, Creak.octave to 0, Growth.level by -7, Needles.level by -8, Lock.level by -5
macro Shiver: Growth.level by 7, Growth.Density to 95, Growth.octave to 1
macro Rime: Rime.level by 13, Afterimage.mix to 40
macro Bent: Needles.Stretch to -45, Lock.Stretch to -40
macro Crypt: Reverb.mix to 65, Reverb.size to 60, Reverb.decay to 7
fx Afterimage: fade 4, smear 60, focus -45, mix 10
set Epic 60, Scale 6
)",
R"(Mending Hand
Warm light under a palm: three voices close over the hurt, a heartbeat steadies and sparks of light rise. Try Heart.
heal, light, warm, restore, gentle
main -1.6
layer Voices: Choir / Alto / Soft / from U / to A, Count 4, Air 30, Glide 700, Scatter 10, mix 0, level -1.6, amp 0.35 1 100 1.4
layer Third: Choir / High / Soft / from U / to A, Count 2, Air 35, Glide 900, mix -5, level -6.0, semitone 4, delay 0.35, amp 0.4 1 100 1.4, pan 35
layer Fifth: Codex / Glass Flute / Spectral, Frame 10, mix -7, level -9.0, semitone 7, delay 0.7, amp 0.35 1 100 1.6, pan -35
layer Beads: Idol, Shape 1 1, Level 1 80, Shape 2 0, Level 2 35, Tune 2 19, Drift 4, mix -5, level -5.5, octave 1, amp 0.003 0.247 0 0.6, loop
layer Heart: Iron / Drum / Skin / Mallet, Hardness 8, Contact 9, Decay 0.45, Damping 60, Size -14, mix -3, level 2.0, octave -1, amp 0.004 1 100 0.5, to effects
layer Pulse: Idol, Shape 1 3, Level 1 100, delay 0.2, amp 0 0.72 0 0.02, loop, mute, key follow 0
layer Warmth: Idol, Shape 1 0, Level 1 100, velocity 80, mix -8, level -14.2, octave -2, amp 0.6 1 100 1.4, to effects
layer Glitter: Legion / Droplets, Scatter 40, Density 55, Chord 90, Blend 100, velocity 85, mix -13, level -9.2, octave 2, delay 1.2, amp 0.3 2.4 0 1.2, to effects
tie Pulse > Heart strike 80, own 0, threshold -34, before 6
tie Beads > Voices ring 35, bias 65
tie Voices > Fifth vocode 55, bands 28, formant 3
tie Heart > Voices duck 45, threshold -30, release 260
steps 1: rate 1/8, count 8, values 0 0.333 0.583 1 0.583 1 0.75 0.333, per voice on
route steps 1 > Beads.semitone to 12
route lane 1 > Third.Vowel to 100
route lane 1 > Voices.Vowel to 80
route lane 1 > f1.cutoff to 6500
filter 1: OTA low-pass 12, cutoff 900, reso 8
fx Chorus: Ensemble, voices 4, rate 0.3, depth 4, mix 22
fx Reverb: Hall, size 36, decay 3, mix 26
gesture 2.4: once, key C3, pitch 0:-1 0.2:0 1:0, level 0:0.5 0.55:1 1:0.8, lane 1 0:0 0.6:1 1:0.5
set Drift 12, Analog 30, Voice spread 8
random 2: rate 0.81, smooth 60, seed 716
route random 2 > f1.cutoff 2.4, both
fx Drive: Tube, amount 3.6
fx EQ: High shelf 9000 -3.0 0.7
macro Heart: Heart.level by 4, Heart.Hardness to 70, Heart.Decay to 1.1, Heart>Voices.amount to 90, Voices.level by -6, Third.level by -8, Beads.level by -10, Warmth.level by -5
macro Chimes: Beads.level by 12, Beads.Shape 1 to 2, Beads.octave to 2
macro Choir: Voices.level by 6, Third.level by 8, Voices.Count to 8
macro Minor: Third.semitone to 3, Beads.semitone by -4
macro Glow: f1.cutoff to 5000, Fifth.level by 12
macro Murmur: f1.cutoff to 260, Beads.level by -20
macro Quicker: Pulse.decay to 0.36, Beads.decay to 0.12
macro Chapel: Reverb.mix to 65, Reverb.decay to 8
route lane 1 > Warmth.level 12
set Epic 40, Scale 5
)",
R"(Raised Ward
A dome of struck metal booms open overhead, shimmers and hums at anything that touches it. Try Touch and Iron dome.
shield, ward, protection, hum, barrier
main -7.6
layer Strike: Iron / Bell / Bronze / Mallet / Rings on, velocity 95, Hardness 55, Decay 5, Damping 15, Stretch -8, mix -2, level 2.0, octave -1, amp 0.001 1 100 1.6
layer Dome: Codex / Gong Bloom / Cross-fade, velocity 95, Frame 0, Spread 3, mix 0, level -2.4, amp 0.18 1 100 1.4, voices 4, detune 9
layer Hum: Flame / Algorithm 5, velocity 90, Level 1 80, Level 2 60, Ratio 2 1, Level 3 60, Ratio 3 2, Level 4 50, Ratio 4 3, Depth 40, Drift 4, mix -3, level -7.1, octave -1, amp 0.25 1 100 1.1
layer Skin: Idol, Level 1 0, Noise 100, Colour 1.4, Drift 10, velocity 90, mix -9, level -10.6, octave 1, amp 0.1 1 100 1
layer Touch: Legion / Zaps, Circuit 60, Dive 30, Tail 40, velocity 90, mix -8, level -5.7, octave 1, amp 0.001 1 100 0.4, to effects, pan 50
layer Knock: Idol, Shape 1 3, Level 1 100, delay 0.7, amp 0 0.31 0 0.02, loop, mute, key follow 0
layer Boom: Legion / Bass drum, Attack 15, Brightness 25, Decay 75, velocity 85, mix -4, level 2.0, octave -2, semitone -7, delay 0.02, amp 0 1.6 0 1, to effects
layer Glitter: Legion / Droplets, Scatter 80, Density 75, Chord 60, Blend 100, velocity 85, mix -11, level -3.1, octave 2, delay 0.35, amp 0.05 2.0 0 1.2, to effects
tie Knock > Touch strike 80, own 0, threshold -34, before 6
tie Strike > Dome fm 30, range 3, tone 900
tie Hum > Skin vocode 80, bands 28
tie Touch > Hum ring 50, bias 60, release 200
random 1: rate 3.2, seed 77
route random 1 > Knock.decay 14, both
route random 1 > Touch.pan 60, both
lfo 1: Sine, rate 5.5, rise 0.6
route lfo 1 > Dome.level 5, both
route lane 1 > Dome.Frame to 110
route lane 1 > f1.cutoff to 3400
filter 1: Phaser 4, cutoff 600, reso 45, mix 60
fx Reverb: Hall, size 40, decay 2.6, mix 22
gesture 2.2: once, key C3, pitch 0:-7 0.12:0 0.8:0 1:-2, level 0:1 0.75:0.8 1:0.4, lane 1 0:0 0.2:1 0.7:0.7 1:0.1
set Drift 13, Analog 28, Voice spread 12
random 2: rate 1.88, smooth 60, seed 671
route random 2 > f1.cutoff 2.7, both
fx Drive: Tube, amount 4.6
fx EQ: High shelf 9333 -3.6 0.7
macro Touch: Touch.level by 14
macro Iron dome: Strike.level by 6, Strike.Hardness to 95, Strike.Decay to 14
macro Thin skin: Hum.level by -20, Dome.octave to 1
macro Weight: Hum.octave to -2, Hum.level by 6
macro Shimmer: lfo 1.rate to 14, Skin.level by 14
macro Phase: f1.reso to 90, f1.mix to 100
macro Failing: Dome.Jitter to 100, Dome.fine to -80, Hum.Drift to 20
macro Vault: Reverb.mix to 65, Reverb.decay to 7
set Epic 60, Scale 6, Bass 22, Sub tune 40, Length 1.4
)",
R"(Elsewhere
The room is sucked into a point, a held breath of nothing, then a deep thud and someone is gone. Try Gap and Return.
teleport, implosion, vanish, space
main -2.5
layer Pull: Idol, Shape 1 2, Level 1 45, Shape 2 2, Level 2 45, Tune 2 0.2, Noise 75, Colour 0.8, Drift 4, mix -1, level 1.2, octave -1, velocity 90, amp 0.62 0.02 0 0.02, curve -70
layer Folding: Codex / Whistling Door / Cross-fade / then Sync, Frame 10, Sync 1, mix -4, level 2.0, velocity 90, amp 0.6 0.02 0 0.02, curve -60, voices 3
layer Dust: Legion / Falling grains, Scatter 80, Grains 60, Direction 90, mix -6, level -7.1, octave 1, velocity 90, amp 0.6 0.02 0 0.02, curve -40, to effects
layer Shut: Idol, delay 0.8, Shape 1 0, Level 1 100, Noise 12, Colour 0.6, Drift 4, mix 0, level -7.9, octave -1, drive 9, velocity 90, amp 0.001 0.24 0 0.1, to effects
layer Pop: Legion / Zaps, Circuit 30, Dive 85, Tail 30, mix -3, level -9.3, octave 1, delay 0.8, velocity 90, amp 0.001 1 100 0.3, to effects
layer Trace: Choir / High / Breath / from I / to U, Count 3, Air 90, Scatter 35, mix -8, level -0.1, delay 0.84, velocity 90, amp 0.02 0.7 0 0.6, to effects
layer Boom: Legion / Bass drum, Attack 55, Brightness 25, Decay 75, velocity 90, mix 1, level -1.9, octave -2, semitone -5, delay 0.8, amp 0 1.4 0 1, to effects
layer Glitter: Legion / Droplets, Scatter 80, Density 60, Chord 10, Blend 100, velocity 90, mix -10, level -7.7, octave 2, delay 0.9, amp 0.05 1.4 0 1.2, to effects
tie Folding > Pull ring 70, bias 25
tie Dust > Trace vocode 45, bands 24
route lane 1 > Folding.Sync to 9
route lane 1 > Folding.Frame to 120
route lane 1 > f1.cutoff to 7000
filter 1: OTA band-pass, cutoff 260, reso 45, character 25, drive 5
fx Afterimage: fade 2.6, smear 80, focus -48, bend 45, mix 28
fx Reverb: Room, size 28, decay 1.6, mix 14
gesture 1: once, key C3, pitch 0:-12 0.62:24:0.6 0.63:0 1:0, lane 1 0:0 0.62:1:0.5 0.64:0 1:0
set Drift 16, Analog 20, Voice spread 25
random 2: rate 1.88, smooth 60, seed 591
route random 2 > f1.cutoff 2.7, both
fx Drive: Transformer, amount 4.2, bias 21
fx EQ: High shelf 10166 -5.6 0.7
macro Gap: Shut.delay to 1.25, Pop.delay to 1.25, Trace.delay to 1.3, Boom.delay to 1.25, Glitter.delay to 1.35
macro Return: Trace.level by 6, Trace.octave to -1, Trace.attack to 0.25, Trace.decay to 2.6, Shut.level by -9, Pop.level by -12, Boom.level by -7
macro Crush: Shut.level by 6, Shut.octave to -2
macro Vacuum: Pull.level by 5, f1.reso to 85
macro Torn: Folding.level by 4, Folding.drive to 16, Folding.octave to -1, Pull.level by -9, Dust.level by -8
macro Snap: Pop.level by 9, Pop.octave to 3
macro Echo: Afterimage.mix to 85, Afterimage.fade to 9
macro Soft: Shut.level by -20, Pop.level by -14, Folding.level by -12
set Epic 60, Scale 4
)",
R"(Summoning Circle
Five strokes of chalk, a name said backwards, and the floor booms and answers in embers. Try Name, and low keys.
ritual, summon, dark, chant, arrival
main -0.2
layer Chalk: Strings / Bowed / Gut, Speed 40, Force 25, Rosin 100, Body mix 10, Stiffness 40, mix -4, level -11.2, octave 1, amp 0.06 0.3 0 0.1, loop, to effects, pan -60
layer Chant: Choir / Bass / Soft / Chant / from O / to E, Count 5, Throat -5, Tension 65, Scatter 16, mix -4, level -17.0, octave -1, amp 0.5 1 100 0.5
layer Name: Choir / Tenor / Breath / from E / to U, Count 1, Air 100, Glide 200, mix -2, level -8.4, delay 0.9, amp 0.5 0.03 0 0.05, curve -60, to effects, pan 30
layer Floor: Legion / Forged blow, Material 93, Size 92, Ring 65, velocity 85, mix 2, level 2.0, octave -1, delay 1.86, starts at delay, amp 0.001 1.6 0 1.6, to effects
layer Arrival: Legion / War horns, Section 10, Blow 85, Growl 70, velocity 90, mix -1, level -10.5, octave -1, delay 1.9, starts at delay, amp 0.06 1.1 60 1.2
layer Below: Idol, Shape 1 2, Level 1 80, Shape 2 2, Level 2 80, Tune 2 0.25, Sub 40, Drift 8, mix -9, level -22.0, octave -2, drive 7, amp 1.4 1 100 0.8
layer Boom: Legion / Bass drum, Attack 20, Brightness 25, Decay 85, velocity 85, mix 1, level -6.5, octave -2, semitone -7, delay 1.86, amp 0 2.5 0 1, to effects
layer Embers: Legion / Droplets, Scatter 95, Density 80, Chord 30, Blend 100, velocity 85, mix -12, level -14.3, octave 0, delay 2.0, amp 0.05 1.8 0 1.2, to effects
tie Chalk > Name vocode 30, bands 20
tie Chant > Arrival vocode 65, bands 18, release 260
tie Floor > Chant duck 70, threshold -34, release 500
tie Arrival > Chant ring 45, bias 50
route lane 1 > Chant.semitone to 3
route lane 1 > f1.cutoff to 3800
route lane 2 > Chalk.level -100
route lane 2 > Chalk.pan 60
filter 1: Growl, cutoff 420, reso 30, character 40, mix 55
fx Drive: Tube, amount 8
fx Compressor: threshold -18, ratio 3, attack 30, release 160, makeup 3
fx Reverb: Cave, size 60, decay 4.5, mix 24
gesture 2.6: once, key C3, pitch 0:0 0.68:2 0.72:0 1:-5, lane 1 0:0 0.7:0.5 0.74:1 1:0.1, lane 2 0:0 0.68:0 0.7:1 1:1
set Drift 20, Analog 20, Voice spread 17
random 2: rate 1.03, smooth 60, seed 426
route random 2 > f1.cutoff 2.9, both
fx EQ: High shelf 11000 -4.4 0.7
macro Name: Name.level by 8, Chant.level by -10, Below.level by -10, Name.delay to 0.5
macro Chalk: Chalk.level by 13
macro Chorus: Chant.level by 8, Chant.Count to 8
macro Beast: Arrival.level by 6, Arrival.octave to -3, f1.mix to 100
macro Floor: Floor.level by 10, Floor.Material to 22, Floor.Size to 100, Floor.Ring to 100
macro Small thing: Arrival.octave to 0, Floor.Size to 40, Chant.octave to 0
macro Haste: Chalk.decay to 0.09, Chalk.attack to 0.02, Chalk.level by 10
macro Under stone: Reverb.mix to 60, Reverb.decay to 12, f1.cutoff to 170
set Epic 70, Scale 7
)",
R"(Soul Draw
Something is pulled out of a chest by its own voice, and the hand closes with a deep thud. Try Struggle.
drain, soul, dark, siphon, voice
main -2.2
layer Soul: Choir / Alto / Breath / from A / to U, Count 3, Air 50, Scatter 25, Vibrato 90, Rate 7, velocity 100, mix 0, level -11.5, amp 0.3 1 100 0.5
layer Thread: Strings / Bowed / Nylon, Speed 14, Force 40, Rosin 40, Sympathy 60, velocity 100, mix -5, level -22.3, octave 1, amp 0.25 1 100 0.4, pan 30
layer Siphon: Idol / FM 45, Shape 1 2, Level 1 80, Shape 2 3, Level 2 50, Tune 2 0.3, Noise 20, Drift 7, velocity 100, mix -6, level -25.1, drive 6, octave -1, amp 0.5 1 100 0.15, curve -40
layer Vein: Idol, key follow 0, Shape 1 0.6, Level 1 100, Drift 7, velocity 90, mix -4, level -23.0, octave -2, amp 0.004 0.296 0 0.08, loop, to effects
layer Closed: Iron / Drum / Bone / Hand / Rings on, Hardness 50, Decay 0.7, Size -10, velocity 90, mix -1, level 2.0, delay 1.75, amp 0.001 1 100 0.7, to effects
layer Boom: Legion / Bass drum, Attack 35, Brightness 25, Decay 75, velocity 85, mix 0, level -1.0, octave -2, semitone -5, delay 1.75, amp 0 1.4 0 1, to effects
layer Wisps: Legion / Droplets, Scatter 80, Density 50, Chord 40, Blend 100, velocity 85, mix -11, level 2.0, octave 1, delay 1.8, amp 0.05 1.8 0 1.2, to effects
tie Vein > Soul duck 50, threshold -34, release 160
tie Siphon > Soul ring 75, bias 25
tie Soul > Thread vocode 60, bands 28
tie Soul > Siphon fm 45, range 5, tone 1800
random 1: rate 9, smooth 60
route random 1 > Soul.fine 80, both, via lane 2
route random 1 > Thread.Speed 25, both, via lane 2
route lane 1 > Vein.decay to 0.1
route lane 1 > f1.cutoff to 4800
route lane 1 > Soul.Vowel to 100
filter 1: Vowel Ah to Oh, cutoff 500, reso 45, mix 60
fx Afterimage: fade 3, smear 65, focus -42, bend -25, mix 28
fx Reverb: Hall, size 45, decay 3, mix 18
gesture 1.8: once, key C3, pitch 0:0 0.3:-2 0.95:14:0.5 0.97:0 1:0, level 0:0.5 0.95:1 0.97:0.3 1:0, lane 1 0:0 0.95:1:0.3 1:0, lane 2 0:0.1 0.6:1 0.95:0.5 1:0
set Drift 18, Analog 24, Voice spread 8
random 2: rate 2.09, smooth 60, seed 779
route random 2 > f1.cutoff 2.4, both
fx Drive: Tube, amount 5.8
fx EQ: High shelf 10500 -3.0 0.7
fx Compressor: threshold -36, ratio 2.4, attack 6, release 140, makeup 16
macro Struggle: Soul.fine by 40, Soul.Scatter to 50, Soul.Rate to 8, Thread.Force to 100, Thread.level by 6
macro Child: Soul.octave to 1, Soul.Throat to 6
macro Heartbeat: Vein.level by 9
macro Machine: Siphon.level by 12, Siphon.drive to 20, Siphon.Tune 2 to 7
macro Fist: Closed.level by 6, Closed.Size to -22, Closed.Decay to 4, Closed.Hardness to 100, Siphon.level by -8, Soul.level by -5
macro Silk: Thread.level by 14, Soul.level by -6
macro Remains: Afterimage.mix to 85, Afterimage.fade to 12
macro Buried: f1.cutoff to 140, f1.reso to 10, f1.mix to 100, Closed.level by -5
set Epic 65, Scale 6
)",
R"(Forked Spite
A bolt cracks, then leaps from one body to the next over rolling thunder. Try Leaps and Thunder.
lightning, electric, chain, spell, strike
main -7.0
layer Arc: Idol / FM 90 / Sync, velocity 95, Shape 1 2, Level 1 60, Shape 2 3, Level 2 80, Tune 2 13, Noise 45, Colour 1.4, Drift 6, mix 0, level 0.2, drive 8, amp 0 0.2 0 0.05, loop
layer Buzz: Codex / Torn Saw / Cross-fade / then Fold, Frame 90, Fold 60, Jitter 60, mix -4, level -2.7, octave -1, amp 0 0.2 0 0.08, loop
layer Body: Iron / Plate / Steel / Hammer / Rings on, Hardness 90, Contact 0.2, Decay 0.9, Damping 40, Size -6, mix -3, level -2.3, octave -1, amp 0.001 1 100 0.8
layer Clap: Idol, velocity 95, Shape 1 1, Level 1 60, Noise 100, Colour 0.5, Drift 6, mix 0, level 0.5, octave -1, amp 0 0.2 0 0.4, loop
layer Ozone: Legion / Sparks, Scatter 90, Density 45, Filter 85, Low cut 900, mix -12, level -9.4, octave 2, delay 0.2, amp 0.1 1 100 1.4, to effects
layer Crack: Idol, Level 1 0, Noise 100, Colour 2.6, velocity 95, mix -1, level 0.8, amp 0 0.09 0 0.08, to effects
layer Boom: Legion / Bass drum, Attack 60, Brightness 40, Decay 75, velocity 85, mix 0, level 2.0, octave -2, semitone -5, delay 0.015, amp 0 1.4 0 1, to effects
layer Thunder: Legion / Falling grains, Scatter 85, Grains 65, Direction 40, velocity 85, mix -6, level -3.4, octave -3, delay 0.18, amp 0.04 2.0 0 1.2, to effects
tie Arc > Body excite 100, own 0, colour 4, after 14
tie Buzz > Arc fm 50, range 6
random 1: rate 24, seed 31
route random 1 > Arc.semitone 100, both
route random 1 > Arc.Tune 2 30, both
route lane 1 > Arc.level by -14
route lane 1 > Buzz.level by -10
route lane 1 > Clap.level by -12
route lane 1 > Arc.decay to 0.36
route lane 1 > Buzz.decay to 0.36
route lane 1 > Clap.decay to 0.36
tie Arc > Clap ring 85, bias 15
route lane 1 > f1.cutoff to 1100
route lane 2 > Arc.pan 85, both
route lane 2 > Clap.pan 70, both
filter 1: State low-pass, cutoff 12000, reso 10, character 40
fx Drive: Hard clip, amount 6, mix 60
fx Reverb: Cave, size 42, decay 2.4, mix 20
gesture 1.5: once, key C3, pitch 0:7 0.1:0 1:-6, lane 1 0:0 1:1, lane 2 0:0 0.13:0.05 0.14:1 0.29:0.95 0.3:0.15 0.52:0.2 0.53:0.9 1:0.4
set Drift 14, Analog 28, Voice spread 28
random 2: rate 0.81, smooth 60, seed 444
route random 2 > f1.cutoff 2.9, both
macro Leaps: Arc.decay to 0.09, Buzz.decay to 0.09, Clap.decay to 0.09
macro Thunder: Clap.octave to -3, Clap.level by 5, Thunder.level by 9, Reverb.decay to 6
macro Wire: Buzz.level by 9, Buzz.Fold to 100
macro Metal: Body.level by 7, Body.Decay to 4
macro Static: Ozone.Density to 95, Clap.level by -12, Arc.level by -8, Body.level by -8, Ozone.release to 6
macro Blue: Arc.octave to 1, Body.Size to 8, Clap.level by -8
macro Fat: Arc.octave to -3, Buzz.octave to -2, Drive.amount to 18
macro Far: f1.cutoff to 900, Reverb.mix to 65
set Epic 70, Scale 6, Bass 35, Sub tune 45, Length 1.0
)",
R"(Stone Oath
Slabs grind up out of the ground and stand with a boom that shakes it. Try Grind, and low keys for whole walls.
earth, stone, wall, rumble, rise
main 5.9
layer Grind: Strings / Bowed / Gut / Two / Apart 60, Speed 6, Force 95, Rosin 100, Size -12, Body mix 90, mix -2, level -19.4, octave -2, amp 0.12 1 100 0.15, drive 10
layer Rock: Iron / Plate / Stone / Hammer / Rings on, Hardness 65, Decay 0.6, Damping 45, Size -14, Stretch 20, mix 4, level 2.0, amp 0.001 1 100 0.7
layer Gravel: Legion / Scrap metal, Object 20, Hardness 35, Damping 85, mix -6, level -25.6, octave -1, amp 0.05 1 100 0.5, to effects
layer Under: Idol, Shape 1 1.6, Level 1 90, Shape 2 2, Level 2 60, Tune 2 0.35, Noise 60, Colour 0, Drift 6, mix -2, level -20.4, octave -3, semitone 5, amp 0.3 1 100 0.5
layer Stand: Idol, delay 1.5, Shape 1 0.3, Level 1 100, Noise 20, Colour 0, Drift 6, mix 0, level -13.5, octave -2, drive 8, amp 0.002 0.5 0 0.3, to effects
layer Loose: Idol, Shape 1 3, Level 1 100, amp 0 0.07 0 0.015, loop, mute, key follow 0
layer Cue: Idol, Shape 1 3, Level 1 100, delay 1.5, amp 0 0.02 0 0.02, mute
layer Boom: Legion / Bass drum, Attack 30, Brightness 25, Decay 80, velocity 85, mix 2, level -9.0, octave -2, semitone -5, delay 1.5, amp 0 1.8 0 1, to effects
tie Grind > Rock excite 90, own 0, colour 5
tie Loose > Gravel strike 85, own 0, threshold -42, hold 30, before 3
tie Under > Grind ring 90, bias 10
tie Cue > Rock strike 100, threshold -34, own 0, before 6
random 1: rate 13, smooth 25
route random 1 > Grind.Speed 45, both
route random 1 > Grind.level 6, both
route random 1 > Loose.decay 25, both
route random 1 > Loose.level 12, both
route lane 1 > f1.cutoff to 2600
filter 1: Struck body, cutoff 300, reso 25, mix 50
fx Compressor: threshold -24, ratio 3, attack 15, release 180, makeup 5
fx Reverb: Cave, size 36, decay 1.8, mix 16
gesture 1.55: once, key C3, pitch 0:-5 0.9:7 0.97:0 1:0, level 0:0.3 0.85:1 0.96:1 1:0.2, lane 1 0:0 0.9:1 1:0.3
set Drift 22, Analog 25, Voice spread 13
random 2: rate 1.03, smooth 60, seed 723
route random 2 > f1.cutoff 2.0, both
fx Drive: Transformer, amount 3.4, bias 24
fx EQ: High shelf 11500 -3.8 0.7
macro Grind: Grind.level by 4, Grind.Speed to 1.5, Grind.drive to 20
macro Slab: Rock.level by 9, Rock.Decay to 6, Rock.Damping to 5, Grind.level by -8
macro Gravel: Gravel.level by 11
macro Quake: Under.level by 7, Under.octave to -4
macro Stand: Stand.level by 4, Grind.level by -10
macro Pebble: Grind.octave to 0, Rock.Size to 10, Stand.octave to 0
macro Crystal: Rock.Damping to 0, Rock.Decay to 8, Rock.Stretch to -30, Rock.Size to 6, Rock.level by 12, Grind.level by -10
macro Quarry: Reverb.mix to 60, Reverb.decay to 5
set Epic 65, Scale 4
)",
R"(Laid Curse
A sick interval drops into the skin with a dull blow and keeps whispering there. Try Whisper and Rot.
curse, dark, whisper, descent, debuff
main -7.5
layer Sting: Strings / Bowed / Steel / Two / Apart 100, Speed 60, Force 75, Rosin 80, mix 0, level 2.0, amp 0.005 0.5 0 0.3, semitone 6
layer Sink: Idol, Shape 1 2, Level 1 80, Shape 2 3, Level 2 70, Tune 2 0.4, Width 2 30, Noise 6, Drift 4, mix 0, level 0.7, drive 5, octave -1, amp 0.03 1.3 30 0.6
layer Bile: Idol, Shape 1 3, Level 1 80, Width 1 20, Sub 60, Drift 4, mix -5, level -3.1, octave -2, semitone 1, amp 0.1 1 100 0.7
layer Whisper: Choir / Tenor / Breath / from I / to O, Count 2, Air 100, Tension 20, Scatter 40, Glide 90, mix -4, level -0.7, delay 0.5, amp 0.2 1 100 1.7, to effects, pan -45
layer Reply: Choir / High / Breath / from E / to A, Count 1, Air 100, Glide 60, mix -8, level -4.7, delay 0.9, amp 0.2 1 100 1.9, to effects, pan 60
layer Lips: Idol, Shape 1 3, Level 1 100, amp 0.03 0.17 0 0.02, loop, mute, octave -1
layer Boom: Legion / Bass drum, Attack 10, Brightness 15, Decay 85, velocity 85, mix -3, level -1.0, octave -2, semitone -6, delay 0.02, amp 0 1.8 0 1, to effects
layer Seep: Legion / Falling grains, Scatter 70, Grains 40, Direction 15, velocity 85, mix -9, level -5.7, octave -2, delay 0.3, amp 0.3 2.0 0 1, to effects
tie Sting > Sink ring 55, bias 30, release 300
tie Bile > Sink fm 40, range 4, tone 1200
tie Lips > Whisper vocode 25, bands 16
tie Sink > Bile vocode 65, bands 16
random 1: rate 6.5, seed 5
random 2: rate 5.1, seed 240, smooth 15
route random 1 > Whisper.Vowel 100
route random 1 > Whisper.level 10, both
route random 2 > Reply.Vowel 100
route random 2 > Reply.level 13, both
route lane 1 > f1.cutoff to 380
route lane 1 > Sink.Width 2 to 8
route lane 1 > Sink.Tune 2 to -1.1
filter 1: Ladder low-pass 24, cutoff 4200, reso 45, drive 8, character 55
fx Chorus: Flanger, rate 0.13, depth 4, feedback -60, mix 25
fx Reverb: Hall, size 32, decay 2.4, mix 20
gesture 2.2: once, key C3, pitch 0:5 0.08:0 0.7:-13:-0.3 1:-15, level 0:1 0.4:0.9 1:0.5, lane 1 0:0 0.7:1 1:1
set Drift 20, Analog 26, Voice spread 22
fx Drive: Tube, amount 3.8
fx EQ: High shelf 11166 -5.2 0.7
macro Whisper: Whisper.level by 13, Reply.level by 13
macro Rot: Bile.level by 10, Bile.Width 1 to 50, Bile.drive to 16
macro Sting: Sting.level by 8, Sting.decay to 1.8, Sting.octave to 1, Sink.level by -6
macro Thirst: f1.reso to 85, f1.drive to 18
macro Deeper: Sink.octave to -2, Sting.octave to -1, Whisper.octave to -1
macro Insects: Chorus.mix to 80, Chorus.rate to 6, Whisper.octave to 1
macro Clean cut: Whisper.level by -30, Reply.level by -30
macro Crypt: Reverb.mix to 62, Reverb.decay to 8
set Epic 60, Scale 6, Bass 30, Sub tune 36, Drop 30, Length 1.8
)",
R"(Tide Called
A long call goes down into the water, and the water stands up and crashes. Try Call and Undertow.
water, wave, call, spell, sea
main -5.7
layer Call: Breath / Flute / Breath, Pressure 1.4, Vibrato 60, Hiss 25, Bell 90, velocity 95, mix -4, level -4.2, amp 0.12 0.9 0 0.4, to effects
layer Drops: Legion / Droplets, Scatter 85, Density 72, Chord 0, velocity 95, mix -6, level -1.7, octave 1, delay 0.4, amp 0.5 1 100 1.2
layer Swell: Idol, Level 1 0, Noise 100, Colour 0.5, Drift 7, velocity 95, mix 0, level -1.0, delay 0.5, amp 0.75 0.9 25 1.4
layer Bubbles: Legion / Zaps, Circuit 10, Dive 5, Tail 25, velocity 95, mix -6, level -6.0, octave 1, amp 0.001 1 100 0.2, pan -30
layer Deep: Codex / Slow Tide / Spectral, Frame 0, Spread 2, velocity 95, mix -3, level 0.0, octave -2, delay 0.4, amp 0.7 1 60 1
layer Many: Idol, Shape 1 3, Level 1 100, delay 0.6, amp 0 0.07 0 0.02, loop, mute, key follow 0
layer Boom: Legion / Bass drum, Attack 15, Brightness 25, Decay 85, velocity 95, mix 0, level 2.0, octave -2, semitone -5, delay 1.42, amp 0 2.0 0 1, to effects
layer Foam: Idol, Level 1 0, Noise 100, Colour 2.2, velocity 85, mix -9, level -3.8, delay 1.44, amp 0.03 1.1 0 0.8, to effects
tie Many > Bubbles strike 85, own 0, threshold -40, hold 20, before 3
tie Drops > Swell ring 95, bias 15
tie Call > Deep fm 40, range 3, tone 1500
tie Swell > Drops vocode 85, bands 20
random 1: rate 11, smooth 10
route random 1 > Bubbles.semitone 100, both
route random 1 > Many.decay 30, both
route random 1 > Bubbles.pan 80, both
route lane 1 > f1.cutoff to 3600
route lane 1 > Deep.Frame to 120
filter 1: Pipe, cutoff 240, reso 35, mix 65
fx Afterimage: fade 2.5, smear 50, focus -40, bend 15, mix 18
fx Reverb: Hall, size 55, decay 3.4, high decay 0.3, mix 26
gesture 2.3: once, key C3, pitch 0:-3 0.12:5 0.35:-7 0.7:3 1:-9, lane 1 0:0 0.2:0 0.62:1 1:0.05
set Drift 12, Analog 25, Voice spread 9
random 2: rate 1.99, smooth 60, seed 375
route random 2 > f1.cutoff 3.7, both
fx Drive: Transformer, amount 4.6, bias 27
fx EQ: High shelf 9166 -3.2 0.7
macro Call: Call.level by 10, Call.decay to 1.8
macro Undertow: Deep.level by 9, Deep.octave to -3
macro Spray: Swell.Colour to 2.2, f1.mix to 15
macro Bubbles: Bubbles.level by 14
macro Rain: Drops.level by 13, Drops.octave to 3
macro Narrow: f1.reso to 85, f1.mix to 100
macro Boil: Many.decay to 0.03, Bubbles.octave to -1, Bubbles.level by 9
macro Sea cave: Reverb.mix to 65, Reverb.decay to 9
set Epic 65, Scale 6
)",
R"(Stopped Hour
A clock slows down until one tick booms for ever, and everything hangs glittering in it. Try Hang.
time, slow, clock, freeze, spell
main -3.5
layer Tick: Iron / Bar / Steel / Stick / Rings on, Hardness 85, Contact 0.3, Decay 0.3, Damping 30, mix -1, level 2.0, octave 1, amp 0.001 1 100 0.3, pan -20
layer Tock: Iron / Bell / Bronze / Mallet / Rings on, Hardness 45, Decay 0.7, Damping 35, Size 3, mix -3, level -5.2, amp 0.001 1 100 0.5, pan 20
layer Hands: Idol, Shape 1 3, Level 1 100, amp 0 0.09 0 0.02, loop, mute, key follow 0
layer Slur: Idol, Shape 1 1.4, Level 1 80, Shape 2 1.4, Level 2 60, Tune 2 0.12, Drift 5, mix -4, level -8.8, drive 8, amp 0.3 1 100 0.5, key follow 200
layer Hang: Codex / Chime Ladder / Spectral, Frame 30, Spread 4, mix 0, level 0.3, delay 1.25, amp 0.12 1 100 2.2, voices 4, detune 12
layer Halt: Iron / Bell / Bronze / Hammer / Rings on, Hardness 50, Decay 6, Damping 25, Place 22, mix 0, level -0.2, octave -1, delay 1.3, amp 0.001 1 100 2
layer Boom: Legion / Bass drum, Attack 30, Brightness 25, Decay 85, velocity 85, mix 0, level -4.6, octave -2, semitone -5, delay 1.3, amp 0 2.6 0 1, to effects
layer Dust: Legion / Droplets, Scatter 50, Density 45, Chord 85, Blend 100, velocity 85, mix -11, level -6.7, octave 2, delay 1.34, amp 0.05 2.8 0 1.2, to effects
tie Hands > Tick strike 85, own 0, threshold -36, hold 40, before 6
tie Tick > Tock strike 70, own 0, threshold -30, hold 30, delay 45, before 6
tie Tock > Slur ring 65, bias 25, release 180
tie Halt > Hang vocode 55, bands 28, release 900
route lane 1 > Hands.decay to 0.62
route lane 1 > Tick.Size to -12
route lane 1 > Tock.Size to -14
route lane 1 > Slur.level by -24
filter 1: State notch, cutoff 900, reso 20
route lane 1 > f1.cutoff to 300
fx Afterimage: fade 7, smear 45, focus -50, mix 30
fx Reverb: Plate, size 30, decay 3, mix 18
gesture 1.6: once, key C3, pitch 0:0 0.8:-24:0.3 0.82:0 1:0, lane 1 0:0 0.8:1:-0.3 1:1
set Drift 13, Analog 33, Voice spread 8
random 2: rate 1.24, smooth 60, seed 213
route random 2 > f1.cutoff 3.2, both
fx Drive: Transformer, amount 5.4, bias 23
fx EQ: High shelf 9333 -3.0 0.7
macro Hang: Hang.level by 8, Hang.release to 5
macro Bell: Halt.level by 5, Halt.octave to -2
macro Clockwork: Tick.level by 7, Tock.level by 9
macro Reel: Slur.level by 8, Slur.Shape 1 to 2.6
macro Faster: Hands.decay to 0.035
macro Tiny: Tick.octave to 3, Tock.octave to 1, Halt.octave to 1
macro Wooden: Tick.Damping to 95, Tock.Damping to 95, Tick.Hardness to 25
macro For ever: Afterimage.mix to 95, Afterimage.fade to 28
set Epic 65, Scale 8
)",
R"(Familiar Returns
A small bright spirit pops in, chatters in its own tongue and leaves a trail of sparkles. Try Mood.
fairy, sprite, creature, playful, cute
main -4.3
layer Chirp: Idol / FM 35, velocity 90, Shape 1 1, Level 1 80, Shape 2 0, Level 2 50, Tune 2 12, Noise 4, Drift 8, mix 0, level -1.9, octave 1, amp 0.004 0.121 0 0.06, loop
layer Tongue: Choir / High / Hard / from I / to O, Count 1, Throat 10, Tension 60, Glide 40, mix -1, level 0.3, octave 1, velocity 90, amp 0.004 0.121 0 0.08, loop
layer Wings: Idol, Shape 1 1, Level 1 60, Noise 70, Colour 1.8, Drift 8, mix -15, level -13.4, octave 1, velocity 90, amp 0.05 1 100 0.3
layer Glint: Iron / Bar / Glass / Mallet / Rings on, velocity 90, Hardness 80, Decay 1.6, Damping 8, mix -4, level 2.0, octave 2, amp 0.001 1 100 1.2, to effects
layer Poof: Idol, Level 1 0, Noise 100, Colour 0.9, velocity 90, mix -5, level -1.2, amp 0.008 0.16 0 0.12, to effects
layer Hop: Legion / Bass drum, Attack 35, Brightness 40, Decay 35, velocity 90, mix -7, level -2.6, octave -1, delay 0.015, amp 0 0.4 0 0.2, to effects
layer Sparkle: Legion / Droplets, Scatter 80, Density 60, Chord 80, Blend 100, velocity 90, mix -10, level -2.6, octave 2, delay 0.12, amp 0.05 1.8 0 1.2, to effects
tie Tongue > Chirp fm 30, range 4
tie Chirp > Tongue vocode 85, bands 24
tie Chirp > Glint strike 60, own 0, threshold -24, hold 200, before 3
steps 1: rate 1/16, count 16, both ways on, values 0.3333 0.75 0 0.3333 1 0.5833 0 0 0 0.1667 0.5833 0 0.75 0 0 0, per voice on
steps 2: rate 1/16, count 16, both ways on, values 1 1 -1 1 1 1 -1 -1 1 1 1 -1 1 -1 -1 -1, per voice on
route steps 1 > Chirp.semitone 50, both
route steps 1 > Tongue.semitone 50, both
route steps 1 > Glint.semitone 50, both
route steps 2 > Chirp.level 40, both
route steps 2 > Tongue.level 40, both
route steps 1 > Chirp.Tune 2 12, both
route steps 1 > Tongue.Vowel 60, both
lfo 1: Triangle, rate 27
route lfo 1 > Wings.level 11, both
route lane 2 > Chirp.pan 70, both
route lane 2 > Wings.pan 80, both
route lane 1 > Wings.level by -30
filter 1: State high-pass, cutoff 300, reso 8
fx Delay: Clean, ms, Ping-pong, 1 time 0.19, 1 level 60, feedback 35, mix 16
fx Reverb: Hall, size 22, decay 1.9, mix 20
gesture 2: once, key C3, pitch 0:9 0.12:0 0.3:2 0.5:0 1:0, lane 1 0:0 0.7:0.1 1:1, lane 2 0:1 0.3:0.2 0.6:0.7 1:0.5
set Drift 12, Analog 21, Voice spread 21
random 2: rate 0.60, smooth 60, seed 227
route random 2 > f1.cutoff 3.7, both
fx Drive: Tube, amount 5.4
fx EQ: High shelf 9000 -5.0 0.7
macro Mood: Chirp.semitone to -5, Tongue.semitone to -5, Chirp.octave to 0
macro Talk: Tongue.level by 13, Chirp.level by -14
macro Wings: Wings.level by 15, Chirp.level by -5, lfo 1.rate to 38
macro Glint: Glint.level by 4, Glint.Decay to 4, Glint.Hardness to 100, Chirp.level by -6, Tongue.level by -12, Poof.level by -10
macro Bigger: Chirp.octave to 0, Tongue.octave to 0, Tongue.Throat to -4
macro Imp: Chirp.drive to 14, Chirp.Shape 1 to 3, Tongue.drive to 14, Tongue.Tension to 100
macro Echo: Delay.mix to 60, Delay.feedback to 75
macro Woods: Reverb.mix to 60, Reverb.decay to 5
set Epic 35, Scale 3
)",
R"(Last Blessing
A bell, an open sky and voices that know your name; then the light goes back. Try Sky and Organ.
holy, light, choir, blessing, divine
main -6.3
layer Bell: Iron / Bell / Bronze / Mallet / Rings on, Hardness 50, Contact 1.4, Decay 7, Damping 20, mix -2, level -0.5, amp 0.001 1 100 2.5, to effects
layer Low voices: Choir / Tenor / Soft / from O / to A, Count 6, Glide 900, Scatter 9, mix -2, level -0.6, octave -1, delay 0.25, amp 0.4 1 100 1.4
layer High voices: Choir / High / Soft / from O / to A, Count 6, Glide 700, Scatter 11, mix 0, level 2.0, semitone 7, delay 0.45, amp 0.5 1 100 1.8
layer Pipes: Breath / Flute / Slurred, Pressure 1, Hiss 20, Bell 60, mix -7, level -11.5, octave 1, semitone 4, delay 0.45, amp 0.3 1 100 1.2, pan -30
layer Rays: Codex / Drawbars / Spectral, Frame 60, Spread 3, mix -8, level -11.7, octave 1, amp 0.6 1 100 2, to effects
layer Ground: Idol, Shape 1 1, Level 1 100, velocity 85, mix -8, level -12.8, octave -2, amp 0.5 1 100 1.6, to effects
layer Stars: Legion / Droplets, Scatter 45, Density 55, Chord 90, Blend 100, velocity 85, mix -12, level -10.0, octave 2, delay 0.8, amp 0.3 2.8 0 1.2, to effects
tie Bell > Low voices strike 40, threshold -20
tie High voices > Rays vocode 70, bands 32, formant 5
tie Bell > High voices ring 40, bias 65, release 900
tie Low voices > Pipes excite 70, own 40
lfo 1: Sine, rate 0.9
route lfo 1 > Rays.Frame 25, both
route lane 1 > f1.cutoff to 9000
route lane 1 > Rays.level by 8
filter 1: OTA low-pass 24, cutoff 700, reso 10
fx EQ: High shelf 7000 4 0.7, Bell 350 -3 0.8, High shelf 10166 -4.4 0.7
fx Chorus: Ensemble, voices 6, rate 0.25, depth 5, mix 25
fx Reverb: Hall, size 75, decay 5, high decay 0.8, mix 32
gesture 3: once, key C3, pitch 0:0 1:0, level 0:0.6 0.55:1 1:0.45, lane 1 0:0 0.5:1 1:0.25
set Drift 16, Analog 30, Voice spread 17
random 2: rate 1.24, smooth 60, seed 285
route random 2 > f1.cutoff 3.9, both
fx Drive: Transformer, amount 5.8, bias 35
macro Sky: Rays.level by 9, High voices.octave to 1
macro Organ: Pipes.level by 16, Pipes.Pressure to 1.6
macro Bell: Bell.level by 6.5, Bell.Decay to 12, Bell.Hardness to 85, Low voices.level by -6, High voices.level by -6, Ground.level by -8, Rays.level by -6
macro Crowd: Low voices.Count to 8, Low voices.level by 7, Low voices.Scatter to 40
macro Sorrow: Pipes.semitone to 3, High voices.semitone to 3
macro Dim: f1.cutoff to 180, Rays.level by -20
macro Trembling: High voices.Vibrato to 100, Low voices.Vibrato to 100, lfo 1.rate to 8, High voices.Rate to 7.5
macro Dome: Reverb.mix to 75, Reverb.decay to 14
route lane 1 > Ground.level 10
set Epic 60, Scale 7, Bass 30, Sub tune 44, Drop 6, Length 2.5
)",
    };
}
