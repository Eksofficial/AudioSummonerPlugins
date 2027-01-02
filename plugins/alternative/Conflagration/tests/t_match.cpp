// Conflagration's match: where a strike starts and lands, and what comes after. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Conflagration/Source plugins/alternative/Conflagration/tests/t_match.cpp
#include "ConflagrationDsp.h"
#include "ConflagrationLevel.h"
#include <cstdio>
using namespace cfl;
static int fails = 0;
static void check (bool ok, const std::string& w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; }

struct Host
{
    Match m; double sr, bpm, ppq = 0.0, bar; bool playing = true; int block; long long n = 0;
    double start = -1.0, end = -1.0; Match::State last = Match::cold;
    Host (double rate, double tempo, int blockSize, double barLength = 4.0) : sr (rate), bpm (tempo), bar (barLength), block (blockSize) { m.prepare (sr); }
    template <class S> void run (double seconds, S strikeOn)
    {
        double at = ppq; int k = 0;
        for (long long e = n + (long long) (seconds * sr); n < e; ++n)
        {
            if (k == 0) { ppq = at; m.setSwitch (strikeOn (ppq), playing); }
            const double p = ppq + (playing ? k * bpm / 60.0 / sr : 0.0);
            m.tick (bpm, playing, p, std::floor (p / bar) * bar, bar);
            if (m.now() == Match::burning && last != Match::burning) start = p;
            if (last == Match::burning && m.now() != Match::burning) end = p;
            last = m.now(); at = p + (playing ? bpm / 60.0 / sr : 0.0);
            if (++k == block) k = 0;
        }
        ppq = at;
    }
};

int main()
{
    for (double sr : { 44100.0, 96000.0 }) for (double bpm : { 87.3, 174.0 }) for (int block : { 64, 2048 })
    {
        Host h (sr, bpm, block); h.m.setLength (1); h.run (20.0 * 60.0 / bpm, [] (double p) { return p >= 5.3; });
        check (std::abs (h.start - 8.0) < 0.001 && std::abs (h.end - 16.0) < 0.001, "struck at 5.3: starts at " + std::to_string (h.start) + ", lands at " + std::to_string (h.end));
        Host g (sr, bpm, block); g.m.setLength (0); g.run (14.0 * 60.0 / bpm, [] (double p) { return p >= 4.0 && p < 4.5; });
        check (g.start >= 4.0 && g.start < 4.0 + 2.0 * block * bpm / 60.0 / sr && std::abs (g.end - 8.0) < 0.001, "automated on the bar line, seen a block late: lands at " + std::to_string (g.end));
    }
    { Host h (48000.0, 120.0, 256, 3.0); h.m.setLength (1); h.run (8.0, [] (double p) { return p > 1.0; }); check (std::abs (h.start - 3.0) < 0.001 && std::abs (h.end - 9.0) < 0.001, "three four"); }
    { Host h (48000.0, 120.0, 256); h.m.setLength (2); h.run (3.0, [] (double p) { return p > 1.0; }); h.ppq = 4.0; h.last = h.m.now(); h.run (7.1, [] (double) { return true; });
      check (h.m.now() == Match::cold && std::abs (h.end - 18.0) < 0.002, "a loop that jumps back does not start it again: ends at " + std::to_string (h.end)); }
    { Host h (48000.0, 120.0, 256); h.m.setLength (0); h.m.setThen (Match::stayLit); h.run (5.0, [] (double p) { return p > 1.0; }); check (h.m.now() == Match::lit && h.m.place() == 1.0, "stays lit"); h.run (0.1, [] (double) { return false; }); check (h.m.now() == Match::cold, "the switch going off puts it out"); }
    { Host h (48000.0, 120.0, 256); h.m.setLength (0); h.run (3.0, [] (double p) { return p > 1.0; }); h.playing = false; h.run (0.1, [] (double) { return true; }); check (h.m.now() == Match::cold && h.m.place() == 0.0, "stopping the host ends it"); }
    { Host h (48000.0, 120.0, 256); h.playing = false; h.run (1.0, [] (double) { return true; }); check (h.m.now() == Match::cold, "a session that opens with the switch on does not burn"); h.m.setLength (5); h.m.strike(); h.run (1.0, [] (double) { return true; }); check (std::abs (h.m.place() - 0.5) < 0.001, "struck while stopped, in seconds"); h.run (1.1, [] (double) { return true; }); check (h.m.now() == Match::cold, "and lands"); }

    // through the engine, on the five patches: the flame, the drop, silence, block sizes
    for (int s = defaultStarter(); s < (int) starters().size(); ++s)
    {
        const std::string nm = starters()[(size_t) s].name;
        auto play = [&] (int end, int block, std::vector<double>& out, double& before, double& lastBar, double& after, double& late)
        {
            const double sr = 48000.0; Dsp d; d.prepare (sr); d.presetApplied (s); float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pLength] = 1; v[pThen] = (float) end;
            level::TestSound src (sr); level::Meter m[4]; for (auto& q : m) q.prepare (sr); double o[8]; const std::string text = d.saveExtra();
            for (int n = 0; n < (int) (sr * 14.0); ++n)
            {
                const double t = n / sr; if (n % block == 0) { v[pStrike] = t > 2.5 && t < 3.0; d.setParams (v); d.setMeter (std::floor (t * 2.0 / 4.0) * 4.0, 4.0); d.setTransport (120.0, t * 2.0, true); }
                const double x = src.next(); d.process (x, x, o); out.push_back (o[0]);
                const int k = t < 4.0 ? (t > 1.0 ? 0 : -1) : t < 6.0 ? -1 : t < 8.0 ? 1 : t < 9.9 ? 2 : t > 10.5 ? 3 : -1; if (k >= 0) m[k].add (o[0], o[1]);
            }
            check (d.saveExtra() == text, nm + ": the patch is as it was"); before = m[0].lufs(); lastBar = m[1].lufs(); after = m[2].lufs(); late = m[3].lufs();
        };
        double a, b, c, e; std::vector<double> x, y, z, w;
        play (0, 256, x, a, b, c, e); play (0, 1024, y, a, b, c, e); double worst = 0.0; for (size_t i = 0; i < x.size(); ++i) worst = std::max (worst, std::abs (x[i] - y[i]));
        check (worst < 1.0e-4, nm + ": the same in blocks of 256 and 1024 (" + std::to_string (worst) + ")");
        check (std::abs (c - a) < 1.5 && std::abs (b - a) < 6.0, nm + ": before " + std::to_string (a) + ", last bar " + std::to_string (b) + ", after the drop " + std::to_string (c));
        play (1, 256, z, a, b, c, e); check (e < -100.0, nm + ": burnt out is silent (" + std::to_string (e) + ")");
        play (2, 256, w, a, b, c, e); bool stops = false; { Graph q; q.prepare (48000.0); loadStarter (q, s); for (int id : q.ids()) if (std::string (q.get (id)->type()) == "gutter") stops = true; }
        if (stops) check (e < -60.0, nm + ": a stopped tape stays stopped while lit (" + std::to_string (e) + ")");
        else check (std::abs (e - b) < 5.0, nm + ": stays lit at " + std::to_string (e) + " (last bar " + std::to_string (b) + ")");
    }
    std::printf ("%d failed\n", fails); return fails;
}
