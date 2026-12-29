// Mood and Moods Change, offline (no JUCE):
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/Gnomicide/Source plugins/cantrips/Gnomicide/tests/t_mood.cpp -o t_mood && ./t_mood
// The picked mood stays with Moods Change off, and is what they come back to with it on, on a quiet and on a loud track; and the five
// moods sound different. "t_mood presets" prints every preset's level and the share of time in each mood instead.
#include "GnomicideDsp.h"
#include <cstdio>
#include <cstring>
#include <vector>
using namespace gnm;
static int fails = 0;
static void check (bool ok, const char* what, int a = -1, int b = -1) { if (! ok) { ++fails; std::printf ("FAIL %s (%d, %d)\n", what, a, b); } }

struct Run
{
    Dsp d; std::vector<float> v; double sr = 48000.0; long t = 0; double e = 0.0, peak = 0.0; long n = 0; long in[5] = {}; bool finite = true; uint64_t hash = 1469598103934665603ull;
    explicit Run (int preset = -1)
    {
        for (auto& p : kParams) v.push_back ((float) p.def);
        if (preset >= 0) for (auto& s : presets()[(size_t) preset].values) v[(size_t) s.first] = (float) s.second;
        d.prepare (sr); d.regenerate (7);
    }
    // a phrase-like tone with a slow swell (no sharp peaks), rms in dB; below -100 = silence
    void go (double seconds, double db)
    {
        d.setParams (v.data());
        const double g = db < -100.0 ? 0.0 : 1.6 * std::pow (10.0, db / 20.0);
        for (long k = (long) (seconds * sr); --k >= 0; ++t)
        {
            const double tt = t / sr, x = g * (0.75 + 0.25 * std::sin (6.2832 * 1.7 * tt)) * (std::sin (6.2832 * 180.0 * tt) + 0.5 * std::sin (6.2832 * 540.0 * tt) + 0.3 * std::sin (6.2832 * 1330.0 * tt)) / 1.3;
            double o[8] = {}; d.process (x, x, o);
            finite = finite && std::isfinite (o[0]) && std::isfinite (o[1]);
            e += 0.5 * (o[0] * o[0] + o[1] * o[1]); peak = std::max (peak, std::max (std::abs (o[0]), std::abs (o[1]))); ++n;
            float f = (float) o[0]; uint32_t u; std::memcpy (&u, &f, 4); hash = (hash ^ u) * 1099511628211ull;
            if (t % 64 == 0) ++in[mood()];
        }
    }
    int mood() const { Dsp::View w; d.fillView (w); return w.mood; }
    double level() const { return 10.0 * std::log10 (e / (double) std::max (1L, n) + 1e-20); }
};

int main (int argc, char** argv)
{
    if (argc > 1)
    {
        for (int p = 0; p < (int) presets().size(); ++p)
            for (double db : { -30.0, -18.0 })
            {
                double pw = 0.0, pk = 0.0; long in[5] = {}, all = 0;   // three seeds
                for (unsigned s : { 7u, 21u, 63u }) { Run r (p); r.v[pMix] = 100.0f; r.d.regenerate (s); r.go (20.0, db); pw += r.e / (double) r.n / 3.0; pk = std::max (pk, r.peak); for (int m = 0; m < 5; ++m) { in[m] += r.in[m]; all += r.in[m]; } }
                std::printf ("%-20s track %3.0f dB: gnomes %6.2f dB, peak %5.2f; moods", presets()[(size_t) p].name, db, 10.0 * std::log10 (pw + 1e-20), 20.0 * std::log10 (pk + 1e-20));
                for (int m = 0; m < 5; ++m) if (in[m]) std::printf (" %s %.0f%%", kMoods[m], 100.0 * (double) in[m] / (double) all);
                std::printf ("\n");
            }
        return 0;
    }
    for (double db : { -40.0, -12.0 })
        for (int swing = 0; swing < 2; ++swing)
        {
            uint64_t h[5];
            for (int m = 0; m < 5; ++m)
            {
                Run r; r.v[pMood] = (float) m; r.v[pMoodSwing] = (float) swing; r.v[pMix] = 100.0f; r.v[pReact] = 0.0f;
                r.go (12.0, db); h[m] = r.hash;
                check (r.mood() == m && r.in[m] * 64 >= r.n - 640, "the picked mood holds on a steady track", m, r.mood());
                check (r.finite && r.peak <= 1.0, "finite and under full scale", m);
                // silence, then sound again
                r.go (7.0, -200.0); check (r.mood() == (swing ? 0 : m), "a long silence: curious only with Moods Change", m, r.mood());
                r.go (1.0, db);     check (r.mood() == m, "back to the picked mood after a silence", m, r.mood());
                // a click on a gnome, a smash
                r.d.event (evHappy, 0, 0, 0); r.go (1.0, db); check (r.mood() == (swing ? 4 : m), "a click makes them happy only with Moods Change", m, r.mood());
                r.go (8.0, db);     check (r.mood() == m, "back after a click", m, r.mood());
                r.d.command (cmdSmash); r.go (1.0, db); check (r.mood() == (swing ? 3 : m), "a smash makes a mob furious only with Moods Change", m, r.mood());
                r.go (20.0, db);    check (r.mood() == m, "back after a smash", m, r.mood());
                r.d.command (cmdScatter); r.go (0.5, db); check (r.mood() == (swing ? 2 : m), "a fright makes them panic only with Moods Change", m, r.mood());
                r.go (12.0, db);    check (r.mood() == m, "back after a fright", m, r.mood());
                // picking another mood while it plays
                const int o = (m + 2) % 5; r.v[pMood] = (float) o; r.go (0.5, db); check (r.mood() == o, "a new pick is heard at once", o, r.mood());
            }
            for (int a = 0; a < 5; ++a) for (int b = 0; b < a; ++b) check (h[a] != h[b], "two moods sound the same", a, b);
        }
    std::printf (fails ? "%d FAILED\n" : "ALL PASSED\n", fails);
    return fails ? 1 : 0;
}
