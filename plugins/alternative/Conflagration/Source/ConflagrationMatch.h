#pragma once

// The match: struck, it plays the fire from 0 to 1 over a length in bars and lands on a bar line (or over some seconds, from now). Then the fire drops back,
// burns everything out to silence, or stays lit. Plain C++; everything here runs on the audio thread.
//   - Strike (a host switch) going on strikes. Going off does nothing during a burn, and puts out a fire that has landed.
//   - while the host plays a strike waits for the next bar line; one that comes just after a bar line (a block late) counts as on it
//   - the burn counts its own beats, so a loop that jumps back does not start it again; stopping the host ends it
//   - ways to burn: at once instead of on the bar line; held (it burns only while Strike is on, and stands at the top); there and back (up over
//     the length, down over the same again); repeat (it starts over until it is put out, or Repeat is switched off and the burn running finishes)

#include <algorithm>
#include <cmath>

namespace cfl
{
    class Match
    {
    public:
        enum State { cold = 0, waiting, burning, lit, burnt };
        enum Then { dropBack = 0, burnOut, stayLit };
        static constexpr int kLengths = 8;
        static constexpr double kLate = 0.25;                                              // beats after a bar line that still count as on it

        void prepare (double sampleRate) { sr = sampleRate; ashK = 1.0 - std::exp (-1.0 / (0.005 * sr)); cool(); ash = 1.0; }
        void cool() { state = cold; pos = 0.0; }                                           // put out, at once
        void setLength (int i) { length = std::clamp (i, 0, kLengths - 1); }
        void setThen (int i) { then = std::clamp (i, 0, 2); }
        void setWays (bool atOnce, bool held, bool thereAndBack, bool again) { now_ = atOnce; hold = held; back = thereAndBack; repeat = again; }
        void setSwitch (bool on, bool playing)                                             // once a block
        {
            if (! known) { known = true; was = on && ! playing; }                          // a session that opens with the switch on does not burn
            if (on && ! was) strike();
            else if (! on && was && (hold || state == lit || state == burnt)) cool();
            was = on;
        }
        void strike() { state = waiting; pos = run = 0.0; waited = 0.0; }

        // where the host is, for every sample: bpm, its place in quarter notes, the last bar line and how many quarter notes a bar has
        double tick (double bpm, bool playing, double ppq, double barStart, double barLength)
        {
            if (wasPlaying && ! playing) cool();
            wasPlaying = playing;
            const bool seconds = length >= 5;
            const double bar = barLength > 0.0 ? barLength : 4.0;
            if (state == waiting)
            {
                if (seconds || ! playing || now_) { state = burning; run = 0.0; }
                else
                {
                    double in = std::fmod (ppq - barStart, bar); if (in < 0.0) in += bar;
                    waited += bpm / 60.0 / sr;                                         // (a loop shorter than a bar may never pass a bar line)
                    if (in < kLate || in > bar - 1.0e-6 || waited > bar * 1.05) { state = burning; run = in < kLate ? in / (bars() * bar) : 0.0; }
                    else left = bar - in;
                }
            }
            if (state == burning)
            {
                const double whole = back ? 2.0 : 1.0;                                 // `run` counts lengths: up is 0 to 1, the way back 1 to 2
                run += seconds ? 1.0 / (sr * secs()) : bpm / 60.0 / sr / (bars() * bar);
                left = std::max (0.0, whole - run) * (seconds ? secs() : bars());
                if (run >= whole - 1.0e-9)
                {
                    const bool more = repeat || (hold && back);
                    if (more) run = std::max (0.0, run - whole);
                    else
                    {
                        run = whole; state = hold ? lit : then == burnOut ? burnt : (then == stayLit && ! back) ? lit : cold;
                        ashStep = 1.0 / std::max (1.0, 60.0 / std::max (1.0, bpm) * bar * sr);
                    }
                }
                pos = state == cold ? 0.0 : run <= 1.0 ? run : std::max (0.0, 2.0 - run);
                if (state == lit) pos = back ? 0.0 : 1.0;
                else if (state == burnt) pos = back ? 0.0 : 1.0;
            }
            // burnt out: the sound goes in one bar, and comes back when the match is put out or struck again
            if (state == burnt) { ash = std::max (0.0, ash - ashStep); if (ash <= 0.0) pos = 0.0; }
            else if (ash < 1.0) { ash += (1.0 - ash) * ashK; if (ash > 0.9999) ash = 1.0; }
            return pos;
        }

        double gain() const { return ash >= 1.0 ? 1.0 : ash * ash; }
        State now() const { return state; }
        double place() const { return pos; }
        double remaining() const { return left; }                                          // waiting: quarter notes to the bar line; burning: bars, or seconds
        bool inSeconds() const { return length >= 5; }

    private:
        double bars() const { static const double b[5] = { 1.0, 2.0, 4.0, 8.0, 16.0 }; return b[std::min (length, 4)]; }
        double secs() const { static const double s[3] = { 2.0, 5.0, 10.0 }; return s[std::clamp (length - 5, 0, 2)]; }
        State state = cold;
        bool now_ = false, hold = false, back = false, repeat = false;
        double run = 0.0, sr = 48000.0, pos = 0.0, left = 0.0, ash = 1.0, ashStep = 0.0, ashK = 0.004, waited = 0.0;
        int length = 2, then = dropBack;
        bool known = false, was = false, wasPlaying = false;
    };
}
