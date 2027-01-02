// Conflagration's fire, Mix, trims, undo and saved state. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/t_fire.cpp
#include "ConflagrationDsp.h"
#include "ConflagrationLevel.h"
#include <cstdio>
using namespace cfl;
static int fails = 0;
static void check (bool ok, const std::string& w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; }

struct Rig
{
    Dsp d; double sr; level::TestSound src; float v[kNumParams]; long long n = 0; int block;
    explicit Rig (double rate, int preset, int blockSize = 256) : sr (rate), src (rate), block (blockSize)
    { d.prepare (sr); if (preset >= 0) d.presetApplied (preset); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); }
    // fire follows a function of the time; returns the outputs' loudness and writes them out
    template <class F> double run (double seconds, F fire, std::vector<double>* keep = nullptr, bool sound = true, bool playing = true)
    {
        level::Meter m; m.prepare (sr); double out[8];
        for (const long long end = n + (long long) (seconds * sr); n < end; ++n)
        {
            if (n % block == 0) { v[pFire] = (float) fire ((double) n / sr) * 100.0f; d.setParams (v); d.setTransport (120.0, playing ? (double) n / sr * 2.0 : 0.0, playing); }
            const double x = sound ? src.next() : 0.0; d.process (x, x, out);
            for (double o : out) if (! std::isfinite (o) || std::abs (o) > 1.0) bad = true;
            m.add (out[0], out[1]); if (keep != nullptr) keep->push_back (out[0]);
        }
        return m.lufs();
    }
    bool bad = false;
};
static double diffDb (const std::vector<double>& a, const std::vector<double>& b, size_t from, size_t to)
{ double e = 0, s = 1e-20; for (size_t i = from; i < to; ++i) { e += (a[i] - b[i]) * (a[i] - b[i]); s += a[i] * a[i]; } return 10.0 * std::log10 (e / s + 1e-20); }

// t_fire [part parts]: one share of the patches, to run several at once
int main (int argc, char** argv)
{
    const int part = argc > 2 ? std::atoi (argv[1]) : 0, parts = argc > 2 ? std::atoi (argv[2]) : 1;
    const int first = defaultStarter(), all = (int) starters().size();
    auto none = [] (double) { return 0.0; };
    for (int s = first + part; s < all; s += parts)
    {
        const std::string nm = starters()[(size_t) s].name;
        for (double sr : { 44100.0, 96000.0 })
        {
            Rig a (sr, s); const std::string before = a.d.saveExtra(); std::vector<double> o;
            const double rest = a.run (4.0, none), burnt = a.run (8.0, [] (double t) { return std::min (1.0, (t - 4.0) / 8.0); });
            const double drop = a.run (2.0, none), after = a.run (4.0, none);
            check (! a.bad, nm + ": finite and under the ceiling at " + std::to_string ((int) sr));
            check (a.d.saveExtra() == before, nm + ": the dials and the saved patch are as they were");
            check (std::abs (burnt - rest) < 6.0 && std::abs (after - rest) < 1.5, nm + ": level " + std::to_string (rest) + ", burning " + std::to_string (burnt) + ", drop " + std::to_string (drop) + ", after " + std::to_string (after));
        }
        {   // two plays of the same burn are the same, and a render in other block sizes too when the fire stands still
            auto ramp = [] (double t) { return std::min (1.0, t / 5.0); };
            Rig a (48000.0, s), b (48000.0, s); std::vector<double> x, y; a.run (6.0, ramp, &x); b.run (6.0, ramp, &y); check (x == y, nm + ": the same burn twice is the same");
            Rig c (48000.0, s, 64), e (48000.0, s, 1024); std::vector<double> p, q; auto still = [] (double) { return 0.6; }; c.run (4.0, still, &p); e.run (4.0, still, &q); check (diffDb (p, q, 48000, p.size()) < -60.0, nm + ": block size changes nothing");
        }
        {   // the first card is heard in the first quarter of the burn, and the first bar of play is not silent
            Rig a (48000.0, s), b (48000.0, s); std::vector<double> x, y; a.run (6.0, none, &x); b.run (6.0, [] (double t) { return t < 2.0 ? 0.0 : 0.25; }, &y);
            check (diffDb (x, y, 96000 + 48000, x.size()) > -20.0, nm + ": a quarter of the fire is heard");
            Rig c (48000.0, s); check (c.run (2.0, none) > -30.0, nm + ": sounds in the first bar");
            Rig e (48000.0, s); const double mid = e.run (4.0, [] (double) { return 0.7; }); check (mid > -34.0 && ! e.bad, nm + ": play started in the middle of a burn");
        }
        {   // loop jumps and a stopped host
            Rig a (48000.0, s); a.run (3.0, [] (double) { return 1.0; }); a.n = 0; a.run (3.0, [] (double t) { return t / 3.0; }); a.run (2.0, none, nullptr, true, false); check (! a.bad, nm + ": loop jump and a stopped host");
        }
        {   // every card kept from the fire: the knob does only what the level trim does
            Rig a (48000.0, s), b (48000.0, s); for (auto* r : { &a, &b }) { r->d.graph().setTrim ({}); for (int id : r->d.graph().ids()) r->d.graph().setFireproof (id, true); }
            std::vector<double> x, y; a.run (3.0, none, &x); b.run (3.0, [] (double) { return 1.0; }, &y); check (x == y && a.d.graph().fireSteps() == 0, nm + ": kept cards do not burn");
        }
    }
    {   // Mix 0 is the sound that came in, held back by the latency; Mix 100 with Fire 0 adds nothing
        Rig a (48000.0, first); a.v[pMix] = 0.0f; double out[8], err = 0.0; std::vector<double> in; const int lat = a.d.getLatencySamples(); a.d.setParams (a.v);
        for (int i = 0; i < 96000; ++i) { const double x = 0.5 * a.src.next(); in.push_back (x); a.d.process (x, x, out); if (i > 48000 && std::abs (in[(size_t) (i - lat)]) < 0.4) err = std::max (err, std::abs (out[0] - in[(size_t) (i - lat)])); }
        check (err < 1.0e-3, "Mix 0: the input, in time (error " + std::to_string (err) + ")");
    }
    if (part == 0)
    {   // no clipping between the samples either: full-band noise bursts, far too loud, through a patch that burns (read at 8 times the rate)
        Dsp d; d.prepare (48000.0); d.presetApplied (first + 9); float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pFire] = 60.0f; d.setParams (v);
        std::mt19937 r (5); std::vector<double> o; double out[8]; for (int i = 0; i < 48000; ++i) { const double x = (i % 12000 < 1500 ? 1.8 : 0.0) * ((double) (r() % 20001) / 10000.0 - 1.0); d.process (x, x, out); o.push_back (out[0]); }
        double pk = 0.0; for (size_t i = 64; i + 64 < o.size(); ++i) if (std::abs (o[i]) > 0.3) for (int p = 0; p < 8; ++p) { double y = 0.0; for (int k = -47; k <= 48; ++k) { const double t = (double) k - p / 8.0, u = 3.14159265358979 * t; y += o[i + (size_t) (k + 64) - 64] * (std::abs (t) < 1e-9 ? 1.0 : std::sin (u) / u * (0.5 + 0.5 * std::cos (u / 49.0))); } pk = std::max (pk, std::abs (y)); }
        check (pk < 1.0, "the peak between the samples stays under full scale (" + std::to_string (pk) + ")");
    }
    {   // undo: a preset is one step, and a restored session cannot be undone into an empty patch
        Dsp d; d.prepare (48000.0); check (! d.graph().canUndo(), "a new instance has nothing to undo");
        const std::string start = d.saveExtra(); d.presetApplied (3); d.graph().undo (makeModule); check (d.saveExtra() == start, "one undo takes a preset back");
        Dsp e; e.loadExtra (start); e.prepare (48000.0); check (! e.graph().canUndo() && e.saveExtra() == start, "a restored session: its patch, nothing to undo");
        Dsp f; f.prepare (48000.0); f.loadExtra (start); check (f.saveExtra() == start, "restored after prepare");
        check (! d.extraEdited (first), "a preset as loaded is not edited"); d.graph().setFireproof (d.graph().ids().front(), ! d.graph().isFireproof (d.graph().ids().front())); check (d.extraEdited (first), "an edit is seen");
    }
    {   // the letters of the menu: one for every preset
        const std::string g = starterGroups(); check ((int) g.size() == all && g.find_first_not_of ("VDIPXBWTRKUYSL") == std::string::npos, "a group for every preset");
        int silent = 0; for (int s = 0; s < all; ++s) if (g[(size_t) s] != 'S' && g[(size_t) s] != 'L') { Graph p; p.prepare (48000.0); loadStarter (p, s); if (! level::usesTrack (p)) ++silent; }
        check (silent == 0, "every preset made to burn or for your sound uses the track");
    }
    std::printf ("%d failed\n", fails); return fails;
}
