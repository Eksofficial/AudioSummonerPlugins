// Conflagration's Gutter (tape stop) and Seize (beat loop).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/t_cuts.cpp
#include "ConflagrationRack.h"
#include <cstdio>
using namespace cfl;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

struct Rig
{
    std::unique_ptr<Module> m; double sr = 48000.0; long long n = 0; bool playing = true; std::vector<double> in, out; double step = 0.0, phase = 0.0;
    explicit Rig (const char* type) { m = makeModule (type); m->applyDefaults(); m->prepare (sr); m->reset(); }
    void set (int k, float v) { m->setParam (k, v); }
    void run (double sec)
    {
        for (long long end = n + (long long) (sec * sr); n < end; ++n)
        {
            m->beginParams(); m->tickParams (1.0); m->tickCool();
            Context c; c.sr = sr; c.bpm = 120.0; c.playing = playing; c.ppq = (double) n / sr * 2.0;
            phase += 6.283185307 * (200.0 + 55.0 * std::floor ((double) n / sr * 2.0)) / sr; const double x = 0.5 * std::sin (phase);   // a new note every beat, no clicks of its own
            Val i { x, x }, o; m->process (c, &i, &o);
            if (! out.empty()) step = std::max (step, std::abs (o.l - out.back()));
            in.push_back (x); out.push_back (o.l);
        }
    }
    bool same (double from, double to) const { for (size_t i = (size_t) (from * sr); i < (size_t) (to * sr); ++i) if (in[i] != out[i]) return false; return true; }
    double rms (double from, double to) const { double e = 0; for (size_t i = (size_t) (from * sr); i < (size_t) (to * sr); ++i) e += out[i] * out[i]; return std::sqrt (e / ((to - from) * sr)); }
};

int main()
{
    {
        Rig r ("gutter"); r.run (1.0); check (r.same (0.0, 1.0), "Gutter at rest is the sound, bit for bit");
        r.set (1, 0.5f); r.set (0, 1.0f); r.run (1.0); check (r.rms (1.6, 2.0) < 1.0e-6, "pulled all the way it stands silent");
        r.set (0, 0.0f); r.run (1.0); check (r.same (2.1, 3.0), "Cut: back to the present");
        r.set (3, 0.75f); r.set (0, 1.0f); r.run (1.0); r.set (0, 0.0f); r.run (1.0); check (r.same (4.5, 5.0), "Spin up: back to the present too");
        std::printf ("     biggest step %.4f\n", r.step); check (r.step < 0.1, "no clicks");
    }
    {
        Rig r ("seize"); r.run (2.1); check (r.same (0.0, 2.1), "Seize at rest is the sound, bit for bit");
        r.set (0, 0.75f); r.run (2.0);                                              // grabbed at the beat line after 2.1 s: 2.5 s
        const size_t L = 24000, a = 2 * 48000 + 24000 + 2000; bool loops = true; for (size_t i = a; i < a + 40000; ++i) if (std::abs (r.out[i] - r.out[i + L]) > 1.0e-9) loops = false;
        check (loops, "it repeats the last beat, a beat at a time");
        bool grabbed = true; for (size_t i = 2000; i < 20000; ++i) if (std::abs (r.out[120000 + i] - r.in[96000 + i]) > 1.0e-9) grabbed = false;
        check (grabbed, "what repeats is the beat before the line");
        check (r.same (2.1, 2.49), "until the line it plays on");
        r.set (2, 1.0f); r.run (2.0); bool roll = true; for (size_t i = 5 * 48000; i < 5 * 48000 + 20000; ++i) if (std::abs (r.out[i] - r.out[i + 3000]) > 1.0e-9) roll = false;
        check (roll, "Shorten: an eighth of it, as a roll");
        r.set (4, 0.75f); r.run (1.0); r.set (3, 0.1f); r.run (1.0); r.set (3, 0.9f); r.run (1.0);
        r.set (0, 0.25f); r.run (1.0); check (r.same ((double) r.n / r.sr - 0.9, (double) r.n / r.sr - 0.01), "let go: the sound again");
        std::printf ("     biggest step %.4f\n", r.step); check (r.step < 0.25, "no clicks");
    }
    std::printf ("%d failed\n", fails); return fails;
}
