#pragma once
// Conclave: factory presets, interface. How they are written: ConclavePresets.h
namespace cnc::factory
{
    inline const char* const kInterface[] = {
R"(Small Latch
A tiny metal latch: two clicks a hair apart. Try it for tick boxes; high keys are smaller.
click, metal, small, dry
main 5.9
layer First: Iron / Bar / Steel / Stick, Hardness 90, Contact 0.2, Decay 0.25, Damping 25, mix -4, level 2.0, octave 2, velocity 100, amp 0 0.12 0 0.03
layer Second: Iron / Plate / Bronze / Stick, Hardness 75, Contact 0.3, Decay 0.4, Damping 30, Size 2, velocity 100, mix 0, level 1.3, octave 1, amp 0 1 100 0.05
layer Seat: Legion / Hand drum, Skin 40, Hit 30, Damping 85, mix -5, level -0.4, octave 1, amp 0 1 100 0.04
layer Cue: Idol, Shape 1 3, Level 1 100, delay 0.055, amp 0 0.02 0 0.02, mute
tie Second > Seat ring 45, bias 60
filter 1: Ladder high-pass, cutoff 260, reso 10
fx Transient: Highs, attack 4
fx Reverb: Room, size 4, decay 0.18, mix 10
gesture 0.2: once, key C3
tie Cue > Second strike 100, own 0, threshold -34, before 6
tie Cue > Seat strike 90, own 0, threshold -34, before 6
fx Compressor: threshold -30, ratio 3, attack 0.1, release 50, makeup 10
macro Spring: Second.Decay to 1.6, Second.Damping to 5, First.Decay to 1
macro Bigger: First.octave to 1, Second.octave to 0, Seat.octave to 0
macro Plastic: First.Damping to 100, Second.Damping to 100, First.Contact to 4, Second.Contact to 6, Second.Hardness to 5
macro Seat: Seat.level by 9, f1.cutoff to 60
macro Apart: Cue.delay to 0.12
macro Room: Reverb.mix to 55, Reverb.decay to 0.8
macro Bent: First.Stretch to 45, Second.Stretch to 45
macro Tick: Second.level by -24, Seat.level by -24
)",
R"(Warm Yes
Two soft notes, a fourth up: accepted. Try other keys to fit your music, and Glow.
confirm, positive, soft, tonal
main 0.8
layer Bell: Flame / Algorithm 5 / Phase reset, Level 1 100, Level 2 35, Ratio 2 4, Level 3 60, Ratio 3 2, Level 4 25, Ratio 4 6, Depth 30, mix 0, level -4.6, op1 0:1 0.35:0.3 1:0, amp 0.002 1 100 0.4
layer Wood: Legion / Struck body, Material 25, Brightness 45, Damping 60, mix -5, level 2.0, amp 0 0.4 0 0.3
layer Breath: Legion / Sung vowel, Brightness 35, Vowel 60, Chorus 20, mix -13, level -3.3, amp 0.03 0.4 0 0.4
tie Wood > Bell fm 20, range 3
tie Bell > Breath vocode 55, bands 20
steps 1: rate 1/16, count 2, values 0 1, per voice on
route steps 1 > Bell.semitone to 5
route steps 1 > Wood.semitone to 5
route steps 1 > Breath.semitone to 5
layer Beat: Idol, Shape 1 3, Level 1 100, key follow 0, amp 0 0.125 0 0.02, loop, mute
tie Beat > Wood strike 85, threshold -30, hold 90, own 0, before 6
filter 1: Ladder low-pass 12, cutoff 4200, reso 5
fx Delay: Clean, ms, Ping-pong, 1 time 0.2, 1 level 60, feedback 25, mix 12
fx Reverb: Plate, size 10, decay 1.1, mix 18
gesture 0.35: once, key C4
tie Wood > Bell strike 90, own 0, threshold -40, before 6
macro Glow: Breath.level by 14, Breath.decay to 1
macro Wood: Wood.level by 8, Bell.level by -12
macro Metal: Bell.Ratio 2 to 7.3, Bell.Depth to 75
macro Longer: Bell.release to 2.5, Reverb.decay to 3, Wood.Damping to 10
macro Echo: Delay.mix to 50, Delay.feedback to 65
macro Hall: Reverb.mix to 60, Reverb.decay to 4
macro Muted: f1.cutoff to 600
macro Bigger: Bell.octave to -1, Wood.octave to -1, Breath.octave to -1
)",
R"(Refusal
A short, dull no: two grey tones that rub. Try Harsh for alarms, low keys for doors.
error, negative, low, buzz
main 8.0 1.4
layer Rub: Idol / Ring, Shape 1 3, Shape 2 3, Level 1 70, Level 2 70, Tune 1 0, Tune 2 1.1, velocity 80, Width 1 35, mix 0, level 2.0, octave -1, amp 0.002 0.12 0 0.06
layer Buzz: Legion / Pulse voice, Formant 35, Pulse 55, Clusters 30, mix -6, level -2.0, octave -1, amp 0.002 0.12 0 0.06
layer Knock: Legion / Bass drum, Attack 60, Brightness 30, Decay 25, mix -4, level -6.9, octave -1, amp 0 0.12 0 0.08
layer Again: Idol, Shape 1 3, Level 1 80, Width 1 25, Sub 40, velocity 80, mix -1, level -5.5, octave -1, semitone -1, delay 0.15, amp 0.002 0.18 0 0.08
tie Buzz > Rub ring 95, bias 10
tie Rub > Again fm 45, range 3
tie Knock > Buzz duck 40, threshold -20, slope 3, release 30
filter 1: Ladder low-pass 24, cutoff 1500, reso 20, drive 6, character 30
fx Drive: Soft clip, amount 6
fx Reverb: Room, size 6, decay 0.3, mix 8
gesture 0.4: once, key C3, pitch 0:0 0.35:0 0.4:-1 1:-2
macro Harsh: f1.cutoff to 7000, Drive.amount to 28, Drive.output to -6
macro Once: Again.level by -30
macro Drop: Again.semitone to -7
macro Hum: Rub.decay to 0.5, Again.decay to 0.6, Rub.sustain to 30
macro Robot: Buzz.level by 10, Buzz.Formant to 90, Rub.level by -12
macro Soft: f1.cutoff to 380, Knock.level by -12
macro Hall: Reverb.mix to 55, Reverb.size to 30, Reverb.decay to 2.2
macro Sour: Rub.Tune 2 to 6.3, Rub.Level 2 to 100
)",
R"(Rune Select
Stone, a breath of choir and a spark: a carved sign lights up. Try scales for a wheel of runes.
magic, select, stone, fantasy
main 8.0 10.6
layer Stone: Iron / Bar / Stone / Mallet, Hardness 55, Decay 0.25, Damping 40, Noise 25, mix 0, level 2.0, amp 0 0.3 0 0.2
layer Light: Choir / Alto / Soft / from O / to A, Count 4, Glide 200, Scatter 14, Air 45, mix -6, level -17.3, amp 0.02 0.5 0 0.5
layer Spark: Legion / Six-tone FM, Sound 60, Brightness 70, Envelope 40, mix -8, level -19.9, octave 1, amp 0.001 0.6 0 0.5
tie Stone > Light excite 55, own 100
tie Spark > Light ring 30, bias 60
tie Stone > Spark strike 70, own 0, threshold -40, after 6
filter 1: State low to high, cutoff 300, character 60, reso 5
env 2: attack 0.02, decay 0.45, sustain 0
route env 2 > Light.Vowel to 100
fx Chorus: Ensemble, voices 4, rate 0.6, depth 3, mix 25
fx Afterimage: fade 1.6, smear 40, focus -40, mix 25
fx Reverb: Hall, size 28, decay 2.4, mix 26
gesture 0.6: once, key C3, pitch 0:-0.5 0.15:0 1:0
fx Compressor: threshold -30, ratio 3, attack 6, release 120, makeup 8
macro Light: Light.level by 6, Light.decay to 1
macro Spark: Spark.level by 9
macro Stone: Stone.level by 5, Stone.Size to -12
macro Whisper: Light.Air to 100, Light.Tension to 0
macro Linger: Afterimage.mix to 90, Afterimage.fade to 8
macro Temple: Reverb.mix to 65, Reverb.decay to 9
macro Blur: Chorus.mix to 90, Chorus.depth to 16
macro Dark: f1.character to 0, Light.octave to -1, Spark.octave to -1
)",
R"(Tally
Beads run up a wire while a number counts. Hold the key as long as it counts; let go to stop.
count, score, repeat, wood
main 4.3
layer Bead: Iron / Bar / Bone / Stick, Hardness 35, Contact 4, Decay 0.5, Damping 18, Size 5, mix 0, velocity 90, level 2.0, octave 1, amp 0.001 1 100 0.08, velocity 70
layer Beat: Idol, Shape 1 3, Level 1 100, key follow 0, amp 0 0.075 0 0.02, loop, mute
layer Coin: Legion / Bent phase, Ratio 60, Bend 55, Lean 40, mix -2, level -16.5, octave 2, velocity 90, amp 0.001 1 100 0.05
tie Beat > Bead strike 85, own 0, threshold -34, hold 40, before 6, velocity 80
tie Bead > Coin strike 90, own 0, threshold -36, hold 40, before 4
random 1: rate 20
route random 1 > Bead.fine 60, both
route lane 1 > Bead.semitone to 12
route lane 1 > Coin.semitone to 12
filter 1: State high-pass, cutoff 300
fx Compressor: threshold -26, ratio 3, attack 0.3, release 60, makeup 8
fx Reverb: Room, size 6, decay 0.25, mix 10
hold 1.4
gesture 1.4: hold, key C3, lane 1 0:0 1:1
fx Drive: Soft clip, amount 12
macro Coins: Coin.level by 11, Coin.Bend to 90
macro Speed: Beat.decay to 0.035
macro Marble: Bead.Size to -6, Bead.Damping to 15, Bead.Decay to 0.4
macro Flat: Bead.octave to 0, Coin.octave to 1
macro Loose: Bead.fine to 80, Bead.Place to 95, Bead.Stretch to 35
macro Hall: Reverb.mix to 45, Reverb.decay to 2, Bead.level by -3, Coin.level by -3
macro Thin: f1.cutoff to 2200
macro Pitch up: Bead.semitone to 7, Coin.octave to 3
)",
R"(Drawer Slide
A panel glides open and settles on felt. Try short lengths for tabs, and Rail.
slide, open, soft, mechanical
main 8.0 9.6
layer Rail: Strings / Bowed / Nylon, Speed 25, Force 40, Rosin 40, mix -5, level -12.6, amp 0.02 0.3 40 0.05
layer Felt: Legion / Tuned noise, Filter 30, Clock 60, Resonance 15, mix 0, level 2.0, amp 0.02 0.3 60 0.04
layer Stop: Legion / Hand drum, Skin 25, Hit 40, Damping 75, mix 2, level -9.4, octave -1, amp 0 1 100 0.1, to effects
layer Tray: Iron / Plate / Wood / Hand, Hardness 25, Decay 0.12, Damping 60, Size -4, mix -3, level -13.5, amp 0 1 100 0.1, to effects
tie Rail > Felt ring 35, bias 65
layer Cue: Idol, Shape 1 3, Level 1 100, delay 0.27, amp 0 0.02 0 0.02, mute
tie Felt > Rail excite 40, own 100
filter 1: OTA band-pass, cutoff 700, reso 25, character 20
route lane 1 > f1.cutoff to 2400
route lane 1 > Felt.pan to 25
fx EQ: Low shelf 200 3 0.7, High shelf 6000 -3 0.7
fx Reverb: Room, size 5, decay 0.25, mix 9
gesture 0.4: once, key C3, pitch 0:-3 0.65:4 1:0, level 0:0 0.2:0.8 0.62:0.5 0.67:1 1:1, lane 1 0:0 0.6:1 1:0.2
tie Cue > Stop strike 95, own 0, threshold -34, before 6
tie Cue > Tray strike 90, own 0, threshold -34, before 6
macro Rail: Rail.level by 12
macro Stone: Felt.octave to -2, f1.reso to 70, Tray.Size to -16
macro Metal: Tray.Damping to 0, Tray.Decay to 4, Tray.Hardness to 100, Tray.level by 12
macro Silent: Stop.level by -24, Tray.level by -24
macro Air: f1.cutoff to 3500, Felt.level by 6
macro Heavy: Stop.level by 7, Stop.octave to -2
macro Room: Reverb.mix to 55, Reverb.size to 20, Reverb.decay to 1.4
macro Glass: Rail.octave to 2, Rail.level by 0.5, Felt.octave to 2, Felt.level by -7
)",
    };
}
