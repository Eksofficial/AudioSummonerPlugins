#pragma once

// Conflagration modules that cut time: Gutter (a tape that stops) and Seize (the last beat, held and repeated). Both are the sound itself
// until they are asked to act: no latency, and bit for bit what came in.

#include "ConflagrationGraph.h"
#include <cmath>
#include <vector>

namespace cfl
{
    // stereo memory of the last seconds; `ago` 1 is the sample just written
    struct Tape
    {
        std::vector<Val> b; size_t mask = 0; long long w = 0;
        void init (int need) { size_t n = 1024; while (n < (size_t) need) n <<= 1; b.assign (n, Val {}); mask = n - 1; w = 0; }
        void clear() { for (auto& v : b) v = {}; w = 0; }
        void push (const Val& v) { b[(size_t) w & mask] = v; ++w; }
        Val at (double pos) const                                    // a place counted from the start of time
        {
            const double f = std::floor (pos); const long long i = (long long) f; const double t = pos - f;
            const Val a = b[(size_t) i & mask], c = b[(size_t) (i + 1) & mask];
            return { a.l + (c.l - a.l) * t, a.r + (c.r - a.r) * t };
        }
        double room() const { return (double) b.size() - 8.0; }
    };

    //==========================================================================
    // Pull slows the tape: at 100 % it stands still. Time is how long a full stop takes; Curve how it gets there. Return: Cut jumps back to
    // the present when Pull is let go, Spin up runs the tape up to speed first.
    class GutterModule : public Module
    {
    public:
        const char* type() const override { return "gutter"; }
        const char* title() const override { return "Gutter"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        static inline const char* const kReturn[2] = { "Cut", "Spin" };
        std::vector<ParamDef> params() const override { return { { "pull", "Pull", 0.0f }, { "time", "Time", 0.5f }, { "curve", "Curve", 0.5f }, { "back", "Return", 0.25f, kReturn, 2 } }; }
        static double seconds (float v) { return 0.02 * std::pow (200.0, (double) v); }   // 20 ms to 4 s
        std::string valueText (int k, float v) const override
        {
            if (k != 1) return {};
            const double s = seconds (v); char t[24]; if (s < 1.0) std::snprintf (t, sizeof t, "%dms", (int) std::lround (s * 1000.0)); else std::snprintf (t, sizeof t, "%.1fs", s); return t;
        }
        void prepare (double s) override { Module::prepare (s); tape.init ((int) (12.0 * s)); reset(); }
        void reset() override { tape.clear(); x = 0.0; lag = 0.0; old = 0.0; oldLag = 0.0; }
        void process (const Context&, const Val* in, Val* out) override
        {
            tape.push (in[0]);
            const double want = param (0), step = 1.0 / (seconds (param (1)) * sr);
            const bool spin = stepOf (param (3), 2) == 1;
            if (want > x) x = std::min (want, x + step);
            else if (want < x)
            {
                if (spin) x = std::max (want, x - 2.0 * step);          // up to speed twice as fast as down
                else { if (want <= 0.0) jump(); x = want; }
            }
            if (x <= 0.0 && lag > 0.0) jump();
            const double k = 0.35 + 2.3 * param (2), speed = x <= 0.0 ? 1.0 : 1.0 - std::pow (x, k);
            lag = std::min (tape.room(), lag + 1.0 - speed);
            Val v = in[0];
            if (x > 0.0 || lag > 0.0)
            {
                v = tape.at ((double) (tape.w - 1) - lag);
                const double g = std::min (1.0, speed * 10.0) * fresh (lag);     // a tape that stands still is silent, not a held voltage
                v.l *= g; v.r *= g;
            }
            if (old > 0.0)                                                 // 20 ms across a jump back to the present
            {
                const Val o = tape.at ((double) (tape.w - 1) - oldLag);
                v.l += (o.l * oldGain - v.l) * old; v.r += (o.r * oldGain - v.r) * old;
                old = std::max (0.0, old - 1.0 / (0.02 * sr));
            }
            out[0] = v;
        }
    private:
        void jump()
        {
            if (lag <= 0.0) return;
            const double speed = 1.0 - std::pow (std::max (0.0, x), 0.35 + 2.3 * param (2));
            oldLag = lag; oldGain = std::clamp (speed * 10.0, 0.0, 1.0) * fresh (lag); old = 1.0; lag = 0.0;
        }
        Tape tape; double x = 0.0, lag = 0.0, old = 0.0, oldLag = 0.0, oldGain = 1.0;
    };

    //==========================================================================
    // Hold grabs the last Length of sound on the host's grid and repeats it. Shorten halves the repeat, up to three times; Speed and Flip
    // play it at half or double speed, or backwards; Smooth rounds the edges.
    class SeizeModule : public Module
    {
    public:
        const char* type() const override { return "seize"; }
        const char* title() const override { return "Seize"; }
        std::vector<PortDef> ins() const override { return { { "in", "In", Sig::Audio } }; }
        std::vector<PortDef> outs() const override { return { { "out", "Out", Sig::Audio } }; }
        static inline const char* const kHold[2] = { "Off", "On" };
        static inline const char* const kLen[6] = { "1/1", "1/2", "1/4", "1/8", "1/16", "1/32" };
        static inline const char* const kSpeed[3] = { "Half", "1x", "2x" };
        static inline const char* const kFlip[2] = { "Fwd", "Back" };
        std::vector<ParamDef> params() const override
        {
            return { { "hold", "Hold", 0.25f, kHold, 2 }, { "length", "Length", stepValue (2, 6), kLen, 6 }, { "shorten", "Shorten", 0.0f }, { "speed", "Speed", stepValue (1, 3), kSpeed, 3 },
                     { "flip", "Flip", 0.25f, kFlip, 2 }, { "smooth", "Smooth", 0.2f }, { "mix", "Mix", 1.0f } };
        }
        void prepare (double s) override { Module::prepare (s); tape.init ((int) (10.0 * s)); reset(); }
        void reset() override { tape.clear(); state = idle; gain = 0.0; ph = 0.0; len = 0.0; start = 0.0; lastBeat = -1; }
        void process (const Context& c, const Val* in, Val* out) override
        {
            static const double beats[6] = { 4.0, 2.0, 1.0, 0.5, 0.25, 0.125 };
            const double beat = sr * 60.0 / std::max (20.0, c.bpm), base = std::min (tape.room() * 0.5, beats[stepOf (param (1), 6)] * beat);
            const bool want = stepOf (param (0), 2) == 1;
            // the grid: the length's own, but never a longer wait than a beat
            const double grid = std::min (1.0, beats[stepOf (param (1), 6)]);
            const long long at = c.playing ? (long long) std::floor (c.ppq / grid + 1.0e-7) : 0;
            const bool line = ! c.playing || (lastBeat >= 0 && at != lastBeat);
            lastBeat = c.playing ? at : -1;
            if (state != holding) tape.push (in[0]);                          // what is held is never written over
            if (! want) { if (state == holding) state = letting; else state = idle; }
            else if (state != holding)
            {
                state = waiting;
                if (line && (double) tape.w > base + 1.0) { state = holding; start = (double) (tape.w - 1) - base; ph = 0.0; len = target (base); back = stepOf (param (4), 2) == 1; }
            }
            const double aim = state == holding ? 1.0 : 0.0;
            if (gain != aim) gain = aim > gain ? std::min (aim, gain + 1.0 / (0.003 * sr)) : std::max (aim, gain - 1.0 / (0.003 * sr));
            if (gain <= 0.0) { if (state == letting) state = idle; out[0] = in[0]; return; }
            static const double speeds[3] = { 0.5, 1.0, 2.0 };
            const double sp = speeds[stepOf (param (3), 3)];
            if (len < 2.0) { len = target (base); back = stepOf (param (4), 2) == 1; }
            const double p = std::min (ph, len - 1.0), read = back ? len - 1.0 - p : p;
            Val v = tape.at (start + read);
            const double fade = std::max (2.0, 0.001 * sr + param (5) * 0.25 * len);
            const double g = std::clamp (std::min (p, len - p) / fade, 0.0, 1.0) * fresh (0.0);
            v.l *= g; v.r *= g;
            ph += sp;
            if (ph >= len) { ph -= len; len = target (base); back = stepOf (param (4), 2) == 1; if (ph >= len) ph = 0.0; }   // a new length starts with a new round, so it stays on the beat
            const double m = gain * param (6);
            out[0] = { in[0].l + (v.l - in[0].l) * m, in[0].r + (v.r - in[0].r) * m };
        }
    private:
        double target (double base) const { return std::max (32.0, base / (double) (1 << std::clamp ((int) (param (2) * 3.999f), 0, 3))); }
        enum { idle = 0, waiting, holding, letting };
        Tape tape; int state = idle; double gain = 0.0, ph = 0.0, len = 0.0, start = 0.0; long long lastBeat = -1; bool back = false;
    };
}
