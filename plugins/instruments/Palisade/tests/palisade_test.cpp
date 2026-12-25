// Palisade's engine: palisade_test <part> [dir]   parts: stones keys takes random steps surround cpu presets render
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Palisade/Source plugins/instruments/Palisade/tests/palisade_test.cpp
#include <memory>
#include "../Source/PalisadeRender.h"
#include "common.h"
static Dsp& engine() { static std::unique_ptr<Dsp> d; d = std::make_unique<Dsp>(); return *d; }
static std::vector<float> values (int preset) { std::vector<float> v; for (const auto& p : kParams) v.push_back (p.def); if (preset >= 0) for (const auto& q : presets()[(size_t) preset].values) v[(size_t) q.first] = q.second; return v; }
struct Run { std::vector<double> l, r; double peak = 0; int bad = 0; };
template <class F> static Run go (Dsp& d, std::vector<float>& v, double sr, double secs, bool host, double bpm, F&& each, int block = 128)
{
    Run o; const long n = (long) (secs * sr); double y[8];
    for (long i = 0; i < n; ++i) { if (i % block == 0) { d.setTransport (bpm, (double) i / sr * bpm / 60, host); d.setParams (v.data()); } each (i); d.process (0, 0, y); for (double x : y) { if (! std::isfinite (x)) ++o.bad; o.peak = std::max (o.peak, std::abs (x)); } o.l.push_back (y[0]); o.r.push_back (y[1]); }
    return o;
}
static double level (const Run& x) { double e = 0; for (size_t i = 0; i < x.l.size(); ++i) e += x.l[i] * x.l[i] + x.r[i] * x.r[i]; return std::sqrt (e / (2.0 * x.l.size())); }
struct Landing { long at; int stake; double v; };
static std::vector<Landing> landings (StoneSet set, int stake, double v, double sr, double secs, double bpm, bool host, double from = 0, unsigned take = 5)
{ Stones s; std::vector<Landing> o; long i = 0; double beat = from; const double bps = bpm / 60; auto land = [&] (int k, double q) { o.push_back ({ i, k, q }); }; s.drop (stake, v, take, set, beat, bps, host, land); for (; i < (long) (secs * sr); ++i) { s.tick (set, beat, bps, 1 / sr, land); beat += bps / sr; } if (s.flying()) o.push_back ({ -1, 0, 0 }); return o; }

static void stonesPart()
{
    StoneSet s; s.bounce = 0.6; auto a = landings (s, 2, 1, 48000, 30, 120, false); bool falls = true; for (size_t i = 1; i < a.size(); ++i) falls = falls && a[i].v < a[i - 1].v; check (falls && a.back().at > 0 && a.size() > 5, "a free stone loses speed at every landing and comes to rest (landings)", (double) a.size());
    bool closer = true; for (size_t i = 2; i < a.size(); ++i) closer = closer && a[i].at - a[i - 1].at <= a[i - 1].at - a[i - 2].at; check (closer, "the landings come closer together", closer);
    for (double sr : { 44100.0, 96000.0 }) { auto b = landings (s, 2, 1, sr, 30, 120, false); double off = 0; for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) off = std::max (off, std::abs (a[i].at / 48000.0 - b[i].at / sr)); check (a.size() == b.size() && off < 0.0008, "the same at another rate (s apart)", off); }
    int wrong = 0, count = 0; for (int g = 1; g < 7; ++g) for (int path = 0; path < kNumPaths; ++path) { StoneSet q; q.bounce = 0.8; q.count = 3; q.grid = kGrid[g]; q.path = path; const double bpm = 97, from = 13.37; auto b = landings (q, 3, 1, 48000, 12, bpm, true, from); for (const auto& e : b) if (e.at > 0) { const double beat = from + e.at * bpm / 60 / 48000, k = beat / q.grid, d = (k - std::round (k)) * q.grid / (bpm / 60) * 48000; ++count; wrong += std::abs (d) > 1.01; if (e.stake < 0 || e.stake > 7) ++wrong; } } check (wrong == 0 && count > 200, "snapped landings fall on the project's grid to the sample", count);
    { StoneSet q; q.bounce = 0.8; q.grid = 0.25; auto b = landings (q, 3, 1, 48000, 6, 120, false, 5.123); int off = 0; for (const auto& e : b) if (e.at >= 0 && std::abs (std::remainder ((double) e.at, 6000.0)) > 1.01) ++off; check (off == 0, "with the project stopped they keep the beat they were dropped on", off); }
    { StoneSet q; q.bounce = 1; q.count = 3; auto b = landings (q, 0, 0.6, 48000, 60, 120, false); check (b.back().at == -1, "at the top they never rest (landings in a minute)", (double) b.size()); double lo = 1; for (const auto& e : b) if (e.at >= 0) lo = std::min (lo, e.v); check (lo > 0.35, "nor grow or fade", lo); }
    { StoneSet q; q.path = wandering; q.count = 3; auto x = landings (q, 4, 1, 48000, 8, 120, false, 0, 9), y = landings (q, 4, 1, 48000, 8, 120, false, 0, 9), z = landings (q, 4, 1, 48000, 8, 120, false, 0, 10); auto same = [] (const std::vector<Landing>& a, const std::vector<Landing>& b) { if (a.size() != b.size()) return false; for (size_t i = 0; i < a.size(); ++i) if (a[i].at != b[i].at || a[i].stake != b[i].stake) return false; return true; }; check (same (x, y) && ! same (x, z), "a take repeats, another one wanders elsewhere", 1); }
}
static void keysPart()
{
    { auto v = values (-1), w = values (0); double d = 0; for (size_t i = 0; i < v.size(); ++i) d += std::abs (v[i] - w[i]); check (d == 0, "the controls start at the first preset", d); }
    auto v = values (0); v[pTakes] = 1; v[pVary] = 0; v[pYard] = 0; v[pRail] = 0;
    auto key = [&] (int note, int before = -1) { auto& d = engine(); d.prepare (48000); return go (d, v, 48000, 0.7, false, 120, [&] (long i) { if (i == 0 && before >= 0) d.midiEvent (1, 1, before, 1); if (i == 30000 / 100 * 10 - 1) {} if (i == 2400) d.midiEvent (1, 1, note, 110); }); };
    int silent = 0; for (int n = 24; n < 32; ++n) silent += key (n).peak < 1e-3; for (int n = 36; n < 47; ++n) silent += key (n).peak < 1e-3; for (int n = 48; n < 109; n += 5) silent += key (n).peak < 1e-3; check (silent == 0, "every key sounds", silent);
    { auto x = key (40); size_t first = 0; while (first < x.l.size() && std::abs (x.l[first]) + std::abs (x.r[first]) < 1e-9) ++first; check (first >= 2400 && first <= 2402, "with no latency", (double) first - 2400); }
    { double worst = 0; auto w = v; w[at (4, oRing)] = 90; w[pBody] = 0; for (int n : { 55, 67, 79, 91 }) { auto& d = engine(); d.prepare (48000); auto x = go (d, w, 48000, 1.4, false, 120, [&] (long i) { if (i == 0) d.midiEvent (1, 1, 40, 1); if (i == 100) d.midiEvent (1, 1, n, 110); }); double best = 0, at = 0; for (double c = -20; c <= 20; c += 0.5) { const double p = power (x.l, 48000, hzOf (n) * std::exp2 (c / 1200), 0.3, 1.3); if (p > best) { best = p; at = c; } } worst = std::max (worst, std::abs (at)); } check (worst <= 3, "the melody keys are in tune (cents)", worst); }
    { auto& d = engine(); d.prepare (48000); auto w = v; w[at (0, oRing)] = 90; w[pBody] = 0; w[pPress] = 7; auto x = go (d, w, 48000, 1.5, false, 120, [&] (long i) { if (i == 0) d.midiEvent (1, 1, 36, 110); if (i == 4800) d.midiEvent (4, 1, 1, 127); }); const double up = power (x.l, 48000, hzOf (57), 0.4, 1.2), was = power (x.l, 48000, hzOf (50), 0.4, 1.2); check (up > 20 * was, "the mod wheel presses it up by the range", up / was); }
    { auto& d = engine(); d.prepare (48000); auto w = v; w[at (0, oRing)] = 90; w[pBody] = 0; auto x = go (d, w, 48000, 1.5, false, 120, [&] (long i) { if (i == 0) d.midiEvent (5, 1, 0, 0); if (i == 200) d.midiEvent (1, 1, 36, 110); }); check (power (x.l, 48000, hzOf (48), 0.3, 1.2) > 20 * power (x.l, 48000, hzOf (50), 0.3, 1.2), "the pitch wheel down tunes down two semitones", 1); }
    { auto w = v; w[pStones] = 2; w[pBounce] = 70; auto& d = engine(); d.prepare (48000); bool flew = false; go (d, w, 48000, 0.5, false, 120, [&] (long i) { if (i == 10) d.midiEvent (1, 1, 46, 120); if (i == 6000) flew = d.stonesNow().flying(); if (i == 6001) d.midiEvent (1, 1, 47, 120); }); check (flew && ! d.stonesNow().flying(), "46 drops the stones, 47 catches them", 1); }
    { auto w = v; w[pThrow] = 1; w[pBounce] = 70; auto& d = engine(); d.prepare (48000); go (d, w, 48000, 0.2, false, 120, [&] (long i) { if (i == 10) d.midiEvent (1, 1, 38, 120); }); check (d.stonesNow().flying() && d.motionTrace().evAt.load() == 1, "with every hit: the hand strikes once and the stones go on", d.motionTrace().evAt.load()); }
    { auto& d = engine(); d.prepare (48000); go (d, v, 48000, 0.5, false, 120, [&] (long i) { if (i == 10) d.nudge (1); }); check (d.motionTrace().evAt.load() == 0, "a shaken row is no hit of its own", 0); auto x = go (d, v, 48000, 12, false, 120, [] (long) {}); check (! d.sounding(), "and it sleeps when all is still", x.peak); }
}
static void takesPart()
{
    auto shot = [] (int mode, int nth) { auto v = values (1); v[pTakes] = (float) mode; v[pVary] = 60; v[pYard] = 0; auto& d = engine(); d.prepare (48000); d.regenerate (11); d.skipTakes (nth); return go (d, v, 48000, 0.4, false, 120, [&] (long i) { if (i == 0) d.midiEvent (1, 1, 37, 100); }).l; };
    check (shot (0, 0) == shot (0, 0) && shot (0, 0) != shot (0, 1), "new each hit: takes differ and repeat", 1); check (shot (1, 0) == shot (1, 5), "the same: they are alike", 1); check (shot (2, 1) == shot (2, 9) && shot (2, 1) != shot (2, 2), "eight in turn", 1);
    render::Job j; j.params = values (28); j.stones = true; j.takes = 2; const auto a = render::take (j, 0), b = render::take (j, 0), c = render::take (j, 1); check (a == b && a != c && a.size() > 48000, "a rendered take of the stones repeats (s)", a.size() / 96000.0); j.format = 2; const auto e = render::take (j, 0); check (e.size() % 8 == 0 && ! e.empty(), "7.1 too", e.size() / 384000.0); j.params = values (30); j.maxSec = 6; j.format = 0; check (render::take (j, 0).size() == 6 * 96000, "stones that never rest end at the limit", 6);
}
static void randomPart (int seed)
{
    Rng r; r.seed ((unsigned) seed, 77); int bad = 0, silent = 0, over = 0; for (int q = 0; q < 36; ++q)
    {
        const double sr = q % 3 == 0 ? 44100 : q % 3 == 1 ? 48000 : 96000; auto dice = [&] { std::vector<float> v; for (const auto& p : kParams) v.push_back (p.kind ? (float) (int) (r.u() * (p.hi + 0.999)) : p.lo + (float) r.u() * (p.hi - p.lo)); v[pVolume] = 0; for (int i = 0; i < kStakes; ++i) v[(size_t) at (i, oLevel)] = (float) (-12 * r.u()); for (int i = pRandom; i < pRandomEnd; ++i) if (r.u() < 0.6) v[(size_t) i] = 0; return v; };
        auto& d = engine(); d.prepare (sr); d.setOutput (q % 2 ? sk::OutMode::surround71 : sk::OutMode::stereo, 0.5); auto v = dice(); for (int i = 0; i < 40; ++i) { d.pattern().on[(size_t) (r.u() * 256)] = 1; d.pattern().mark[(size_t) (r.u() * 256)] = r.u() < 0.2; d.pattern().row[(size_t) (r.u() * 256)] = (std::uint8_t) (r.u() * 4); }
        auto x = go (d, v, sr, 1.6, q % 4 != 0, 60 + 120 * r.u(), [&] (long i) { if (i == (long) (sr * 0.8)) v = dice(); if (i % 5003 == 0) d.midiEvent (1, 1, 24 + (int) (r.u() * 80), 1 + (int) (r.u() * 126)); if (i % 3001 == 0) d.midiEvent (4, 1, 1, (int) (r.u() * 127)); if (i % 9001 == 0) d.midiEvent (5, 1, (int) (r.u() * 16383), 0); if (i % 20011 == 0) d.nudge (r.u()); });
        bad += x.bad; silent += x.peak < 1e-3; over += x.peak > 0.9501;
    }
    check (bad == 0, "36 random settings, changed while they play: no bad samples", bad); check (silent == 0, "none silent", silent); check (over == 0, "none over the ceiling", over);
}
static void stepsPart()
{
    auto v = values (0); v[pTakes] = 1; v[pVary] = 0; v[pStones] = 0; v[pVelocity] = 100;
    auto played = [&] (bool byStep) { auto& d = engine(); d.prepare (48000); if (byStep) { auto& p = d.pattern(); for (int k = 0; k < 4; ++k) { const int c = sk::steps::Pattern::cell (k, 4 * k); p.on[c] = 1; p.row[c] = (std::uint8_t) (k == 1 ? slap : open); p.velocity[c] = 100; } } return go (d, v, 48000, 1.9, byStep, 120, [&] (long i) { if (! byStep && i % 24000 == 0 && i / 24000 < 4) d.midiEvent (1, 1, i / 24000 == 1 ? 25 : 36 + (int) (i / 24000), 100); }); };
    check (played (true).l == played (false).l, "a step and a key sound the same to the sample, strokes too", 1);
    { auto& d = engine(); d.prepare (48000); auto w = values (0); auto& p = d.pattern(); p.mark[sk::steps::Pattern::cell (7, 0)] = 1; go (d, w, 48000, 0.1, true, 120, [] (long) {}); check (d.stonesNow().flying() && d.motionTrace().evStake[0].load() == 7, "a marked step drops the stones on its stake", 7); }
    { sk::steps::Pattern p, q; preparePattern (p); preparePattern (q); Rng r; r.seed (4, 4); for (int i = 0; i < 90; ++i) { const int c = (int) (r.u() * 256); p.on[c] = 1; p.row[c] = (std::uint8_t) (r.u() * 4); p.velocity[c] = (std::uint8_t) (1 + r.u() * 126); p.mark[c] = r.u() < 0.3; p.chance[c] = 70; } p.length = 32; const auto s = p.save(); q.load (s); check (q.save() == s && ! s.empty(), "eight rows with strokes are saved and come back", (double) s.size()); int bad = 0; for (int c = 0; c < 256; ++c) bad += p.row[c].load() != q.row[c].load() || p.on[c].load() != q.on[c].load(); check (bad == 0, "every cell", bad); }
}
static void surroundPart()
{
    for (int f = 0; f < 3; ++f) { auto v = values (0); v[pYard] = 50; auto& d = engine(); d.prepare (48000); d.setOutput (f == 2 ? sk::OutMode::surround71 : f == 1 ? sk::OutMode::surround51 : sk::OutMode::stereo, 0.5); double y[8], e[8] {}; for (int i = 0; i < 48000; ++i) { if (i % 128 == 0) d.setParams (v.data()); if (i % 9600 == 0) d.midiEvent (1, 1, 36 + i / 9600, 120); d.process (0, 0, y); for (int c = 0; c < 8; ++c) e[c] += y[c] * y[c]; } int live = 0; for (double x : e) live += x > 1e-6; check (live == (f == 0 ? 2 : f == 1 ? 6 : 8), f == 0 ? "stereo fills two channels" : f == 1 ? "5.1 fills six" : "7.1 fills eight", live); }
}
static void cpuPart()
{
    auto time = [] (const char* what, std::vector<float> v, double sr, bool all) { auto& d = engine(); d.prepare (sr); const auto t0 = std::chrono::steady_clock::now(); go (d, v, sr, 6, true, 120, [&] (long i) { if (i % (long) (sr / 8) == 0) { if (all) for (int k = 0; k < 8; ++k) d.midiEvent (1, 1, 36 + k, 110); else if (i == 0) d.midiEvent (1, 1, 46, 127); } }); const double c = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 6 * 100; check (c < 25, what, c); };
    time ("CPU: three stones that never rest, 48 kHz (% of a core)", values (30), 48000, false); time ("CPU: all eight stakes eight times a second", values (0), 48000, true); auto v = values (1); time ("CPU: eight skins eight times a second", v, 48000, true); time ("CPU: the same at 96 kHz", v, 96000, true); time ("CPU: at rest", [] { auto w = values (0); w[pStones] = 0; return w; }(), 48000, false);
}
static void presetsPart (const std::string& dir)
{
    int bad = 0; double lo = 1, hi = 0; for (int i = 0; i < kNumPresets; ++i)
    {
        auto v = values (i); auto& d = engine(); d.prepare (48000); showOff (d.pattern(), i); auto x = go (d, v, 48000, 8, true, i % 3 == 0 ? 104 : 116, [] (long) {}); const double e = level (x); lo = std::min (lo, e); hi = std::max (hi, e); bad += x.bad; double red = 1; Dsp::View w; d.fillView (w); red = w.reduction; int hits = (int) d.motionTrace().evAt.load();
        std::printf ("LEVEL %d %-18s %.2f dB  limiter %.1f dB  hits %d\n", i, presetMade (i).name, 20 * std::log10 (e), 20 * std::log10 (red), hits); if (! dir.empty()) wav (dir + "/" + (i < 10 ? "0" : "") + std::to_string (i) + ".wav", x.l, x.r, 48000);
    }
    check (bad == 0, "every preset is clean", bad); check (hi / lo < 3.6, "and they are about as loud as each other, dry sticks quieter (times)", hi / lo);
}
// every preset's own pattern: something plays, every value in range, and it comes back from the saved text
static void patterns()
{
    int silent = 0, out = 0, lost = 0; auto d = std::make_unique<Dsp>(), e = std::make_unique<Dsp>(); auto& p = d->pattern(); auto& q = e->pattern();
    for (int i = 0; i < kNumPresets; ++i)
    {
        showOff (p, i); if (p.empty()) ++silent;
        const int n = p.length.load(); if (n < 1 || n > sk::steps::kMax || p.note.load() < 0 || p.note.load() > 127 || p.swing.load() < 0 || p.swing.load() > 100) ++out;
        for (int c = 0; c < sk::steps::kCells; ++c) if (p.velocity[c] < 1 || p.velocity[c] > 127 || p.row[c] >= p.rows() || p.chance[c] > 100 || p.repeats[c] < 1 || p.repeats[c] > sk::steps::kRepeats) ++out;
        const auto s = p.save(); if (! q.load (s) || q.save() != s) ++lost;
    }
    check (silent == 0, "every preset's pattern has a step on", silent); check (out == 0, "every preset's pattern is in range", out); check (lost == 0, "every preset's pattern survives saving and loading", lost);
}
int main (int n, char** a)
{
    const std::string p = n > 1 ? a[1] : "stones", x = n > 2 ? a[2] : "";
    if (p == "stones") stonesPart();
    if (p == "keys") keysPart();
    if (p == "takes") takesPart();
    if (p == "random") randomPart (x.empty() ? 1 : std::atoi (x.c_str()));
    if (p == "steps") stepsPart();
    if (p == "surround") surroundPart();
    if (p == "cpu") cpuPart();
    if (p == "presets") presetsPart (x);
    if (p == "patterns" || p == "all") patterns();
    std::printf ("%s: %d failed\n", p.c_str(), failed); return failed > 0;
}
