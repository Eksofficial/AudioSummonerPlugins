// Blinkstep's offline tests (synthetic signals: they cannot say how it sounds).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Blinkstep/Source plugins/cantrips3/Blinkstep/tests/t_blinkstep.cpp -o t_bks
// ./t_bks (everything), or ./t_bks a | b | c (a third each, to run side by side)

#include "BlinkstepRender.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <set>

using namespace bks;
static int fails = 0, checks = 0;
static void check (bool ok, const char* what, double v = 0.0, double w = 0.0)
{
    ++checks; if (! ok) ++fails;
    std::printf ("%s %s  (%.4g, %.4g)\n", ok ? "ok  " : "FAIL", what, v, w);
}
using Sig = std::vector<std::array<double, 2>>;
static std::vector<float> P (std::initializer_list<std::pair<int, float>> v = {})
{
    std::vector<float> p; for (auto& i : kParams) p.push_back (i.def);
    for (auto& x : v) p[(size_t) x.first] = x.second;
    return p;
}
// a drum loop at 120, a voice-like buzz in syllables, a steady chord
static Sig beat (double sr, double secs)
{
    Sig s ((size_t) (sr * secs)); sk::Rng r; r.seed (5); double lp = 0;
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double t = i / sr, b = std::fmod (t, 0.5), h = std::fmod (t, 0.125), sn = std::fmod (t + 0.5, 1.0), n = r.bip();
        lp += 0.4 * (n - lp);
        const double k = 0.6 * std::sin (sk::twoPi * (50 * b + 9 * (1 - std::exp (-b * 30)))) * std::exp (-b * 9);
        const double hh = 0.12 * (n - lp) * std::exp (-h * 60), sd = 0.35 * (lp + 0.5 * std::sin (sk::twoPi * 190 * sn)) * std::exp (-sn * 14);
        s[i] = { 0.7 * (k + hh + sd), 0.7 * (k + 0.6 * hh + sd) };
    }
    return s;
}
static Sig voice (double sr, double secs)
{
    Sig s ((size_t) (sr * secs)); double ph = 0; sk::Biquad f1, f2; f1.peaking (sr, 600, 3, 14); f2.peaking (sr, 1700, 4, 12);
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double t = i / sr; ph = sk::frac (ph + (130 + 25 * std::sin (sk::twoPi * 0.7 * t)) / sr);
        const double syl = 0.15 + 0.85 * std::pow (std::max (0.0, std::sin (sk::pi * std::fmod (t * 3.7, 1.0))), 0.6);
        const double v = 0.09 * syl * f2.process (f1.process (2 * ph - 1));
        s[i] = { v, v };
    }
    return s;
}
static Sig chord (double sr, double secs)
{
    Sig s ((size_t) (sr * secs));
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double t = i / sr; double a = 0, b = 0;
        for (double f : { 110.0, 164.8, 220.3, 277.6 }) for (int h = 1; h <= 5; ++h) { a += std::sin (sk::twoPi * f * h * t) / h; b += std::sin (sk::twoPi * f * 1.003 * h * t + h) / h; }
        s[i] = { 0.07 * a, 0.07 * b };
    }
    return s;
}
struct Opt { double sr = 48000, bpm = 120; int block = 256; unsigned seed = 7; sk::OutMode mode = sk::OutMode::stereo; int lane = -2, mde = 0; bool play = true; std::function<void (Dsp&, size_t)> hook {}; };
struct Out { std::vector<std::array<double, 8>> y; double active = 0; int lat = 0; std::vector<char> bad; };
static Out run (const Sig& x, const std::vector<float>& p, Opt o = {})
{
    auto d = std::make_unique<Dsp>(); d->prepare (o.sr); d->regenerate (o.seed); d->setOutput (o.mode, 0.0); d->setTransport (o.bpm, 0, false); d->setParams (p.data()); d->reset();
    if (o.lane > -2) d->testOnly (o.lane, o.mde);
    Out r; r.lat = d->getLatencySamples(); r.y.resize (x.size()); r.bad.resize (x.size()); size_t n = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        if (i % (size_t) o.block == 0) d->setTransport (o.bpm, (double) i / o.sr * o.bpm / 60.0, o.play);
        if (o.hook) o.hook (*d, i);
        d->process (x[i][0], x[i][1], r.y[i].data());
        r.bad[i] = d->badNow(); n += d->badNow();
    }
    r.active = (double) n / x.size();
    return r;
}
static double db (double x) { return 20 * std::log10 (x + 1e-12); }
static double rms (const Out& o, size_t a = 0, size_t b = 0) { if (! b) b = o.y.size(); double s = 0; for (size_t i = a; i < b; ++i) s += o.y[i][0] * o.y[i][0] + o.y[i][1] * o.y[i][1]; return std::sqrt (s / (2.0 * (b - a))); }
static double rms (const Sig& o) { double s = 0; for (auto& v : o) s += v[0] * v[0] + v[1] * v[1]; return std::sqrt (s / (2.0 * o.size())); }
static double peak (const Out& o) { double m = 0; for (auto& v : o.y) for (double z : v) { if (! std::isfinite (z)) return 1e9; m = std::max (m, std::abs (z)); } return m; }
static double diffDb (const Sig& x, const Out& o)   // how far the output is from the input, relative to the input
{
    double s = 0, e = 0; for (size_t i = (size_t) o.lat; i < x.size(); ++i) for (int c = 0; c < 2; ++c) { const double a = x[i - (size_t) o.lat][(size_t) c], d = o.y[i][(size_t) c] - a; s += d * d; e += a * a; }
    return 10 * std::log10 (s / e + 1e-15);
}
static bool same (const Out& a, const Out& b) { for (size_t i = 0; i < a.y.size(); ++i) for (int c = 0; c < 8; ++c) if (a.y[i][(size_t) c] != b.y[i][(size_t) c]) return false; return true; }

//==================================================================================================
static void partA()
{
    const double sr = 48000; const auto bt = beat (sr, 32), vc = voice (sr, 32), ch = chord (sr, 32);
    // ---- 0 is the input to the bit
    for (auto start : { 0, 1, 2 }) { const auto o = run (bt, P ({ { pDamage, 0 }, { pStart, (float) start } })); double m = 0; for (size_t i = (size_t) o.lat; i < bt.size(); ++i) for (int c = 0; c < 2; ++c) m = std::max (m, std::abs (o.y[i][(size_t) c] - bt[i - (size_t) o.lat][(size_t) c])); check (m == 0.0, "Damage 0 is the input to the bit", m, o.lat); }
    // ---- Damage rises steadily
    std::printf ("damage  time broken %%  change dB   level dB  (8 seeds, beat)\n");
    double lastA = -1, lastD = -100; bool up = true, upEach = true; std::array<double, 8> each {}; each.fill (-1);
    for (int D = 0; D <= 100; D += 10)
    {
        double a = 0, df = 0, lv = 0;
        for (unsigned s = 0; s < 8; ++s) { const auto o = run (bt, P ({ { pDamage, (float) D } }), { 48000, 120, 256, 11 + s * 37 }); a += o.active / 8; df += std::pow (10, diffDb (bt, o) / 10) / 8; lv += db (rms (o) / rms (bt)) / 8; if (o.active < each[s] - 0.02) upEach = false; each[s] = o.active; }
        std::printf ("%5d   %6.1f   %7.1f   %6.2f\n", D, 100 * a, 10 * std::log10 (df + 1e-15), lv);
        if (a < lastA + (D > 0 && D < 95 ? 0.01 : 0)) up = false;
        if (D >= 10 && 10 * std::log10 (df + 1e-15) < lastD - 0.7) up = false;
        lastA = a; lastD = 10 * std::log10 (df + 1e-15);
        if (D == 10) check (a > 0.01 && a < 0.16, "10 is a rare glitch", a);
        if (D == 50) check (a > 0.35 && a < 0.8, "50 breaks about half", a);
        if (D == 100) { check (a > 0.95, "100 breaks everything", a); check (std::abs (lv) < 4.0, "100 holds the level (dB from dry)", lv); }
    }
    check (up, "broken time and change rise with every step of Damage"); check (upEach, "and for each seed by itself");
    { double few = 0; for (unsigned s = 0; s < 8; ++s) few += run (bt, P ({ { pDamage, 3 } }), { 48000, 120, 256, 11 + s * 37 }).active / 8; check (few > 0.0 && few < 0.05, "3 still glitches now and then", few); }
    {   // the first four glitches of a seed are not all of one kind (Default weights)
        int one = 0, three = 0; for (unsigned s = 1; s <= 200; ++s) { Dsp d; d.prepare (8000); d.regenerate (s); auto q = P ({ { pDamage, 35 }, { pVary, 0 } }); d.setParams (q.data()); d.reset(); std::set<int> f; Dsp::View v; d.rankOf (0); d.fillView (v); for (auto b : v.plan) if (b) f.insert (b); one += f.size() < 2; three += f.size() >= 3; }
        check (one == 0 && three > 120, "Default: kinds of failure in one turn, 200 seeds (with one kind, with three or more)", one, three);
    }
    // ---- 100 is a collapse, not a silence and not a wall of noise
    for (auto* sg : { &ch, &vc })
    {
        double hush = 0, var = 0; const size_t W = 4800;
        for (unsigned s = 0; s < 6; ++s)
        {
            const auto o = run (*sg, P ({ { pDamage, 100 } }), { 48000, 120, 256, 3 + s * 11 }); std::vector<double> w;
            for (size_t i = 48000; i + W < o.y.size(); i += W) { const double v = db (rms (o, i, i + W)); hush += v < db (rms (*sg)) - 35; w.push_back (std::max (-60.0, v)); }
            double m = 0, q = 0; for (double v : w) m += v / w.size(); for (double v : w) q += (v - m) * (v - m) / w.size(); var += std::sqrt (q) / 6; hush /= s == 5 ? 6.0 * w.size() : 1;
        }
        check (hush < 0.25, "100: tenths of a second that are silent (share)", hush); check (var > 2.0, "100: the level moves (standard deviation dB)", var);
    }
    // ---- seeds and blocks
    const auto p = P ({ { pDamage, 80 }, { pVary, 60 } });
    const auto a = run (bt, p), b = run (bt, p), c = run (bt, p, { 48000, 120, 256, 8 }), e = run (bt, p, { 48000, 120, 64 }), f = run (bt, p, { 48000, 120, 1111 });
    check (same (a, b), "the same seed is the same sound to the bit"); check (! same (a, c), "another seed is another sound"); check (same (a, e) && same (a, f), "blocks of 64, 256 and 1111 give the same sound to the bit");
    // ---- the clock is on the sample
    for (double rate : { 44100.0, 48000.0, 96000.0 }) for (double bpm : { 97.3, 120.0, 171.0 }) for (int ck : { 1, 2, 3, 4 })
    {
        Sig one ((size_t) (rate * 6)); for (auto& v : one) v = { 0.5, 0.5 };
        Opt o; o.sr = rate; o.bpm = bpm; o.lane = 1; o.mde = dDead;
        const auto y = run (one, P ({ { pDamage, 100 }, { pClock, (float) ck }, { pTicks, 100 }, { pThrow, 0 } }), o);
        const double S = kClockBeats[ck] * 60 / bpm * rate; double worst = 0; int n = 0;
        for (size_t i = (size_t) y.lat + 1; i < y.y.size(); ++i)
            if (y.y[i - 1][0] > 0.4999 && y.y[i][0] < 0.4999) { const double at = (double) i - y.lat, k = std::round (at / S); worst = std::max (worst, std::abs (at - k * S)); ++n; }
        // (Dead cuts whole short sectors, so a cut that follows a cut has no edge: long sectors are the ones counted)
        if (S > 0.3 * rate) { if (worst > 1.01 || n < 2) check (false, "a gap starts on the grid (samples off, gaps)", worst, n); else { ++checks; } }
    }
    for (double bpm : { 97.3, 120.0, 171.0 })   // short sectors: the first sample that changes in each plan sector that breaks
    {
        Dsp d; d.prepare (44100); d.regenerate (5); d.setTransport (bpm, 0, true); auto q = P ({ { pDamage, 40 }, { pTicks, 100 } }); d.setParams (q.data()); d.reset(); d.testOnly (0, hJump); d.setTransport (bpm, 0, true);
        const double S = d.sectorSamples(); double o8[8], worst = 0; bool was = false; int n = 0;
        for (int i = 0; i < 44100 * 20; ++i) { d.process (0.3, 0.3, o8); if (d.badNow() && ! was) { const double k = std::round (i / S); worst = std::max (worst, std::abs (i - k * S)); ++n; } was = d.badNow(); }
        check (worst <= 1.0 && n > 5, "a jump starts on the grid (samples off, starts)", worst, n);
    }
}

//==================================================================================================
static void partB()
{
    const double sr = 48000; const auto bt = beat (sr, 16), vc = voice (sr, 16), ch = chord (sr, 16);
    // ---- every failure by itself
    std::printf ("failure       change dB (beat voice chord)   level dB (beat voice chord)\n");
    for (int lane = 0; lane < 3; ++lane) for (int m = 0; m < (lane == 0 ? (int) kNumHead : lane == 1 ? (int) kNumDrop : (int) kNumCor); ++m)
    {
        const char* nm = lane == 0 ? kHeadNames[m] : lane == 1 ? kDropNames[m] : kCorNames[m];
        double c[3], l[3]; int k = 0;
        for (auto* s : { &bt, &vc, &ch }) { Opt o; o.lane = lane; o.mde = m; const auto y = run (*s, P ({ { pDamage, 70 }, { pThrow, 0 }, { pTicks, 30 } }), o); c[k] = diffDb (*s, y); l[k] = db (rms (y) / rms (*s)); if (peak (y) > 0.892) check (false, nm, peak (y)); ++k; }
        std::printf ("%-12s  %6.1f %6.1f %6.1f     %6.2f %6.2f %6.2f\n", nm, c[0], c[1], c[2], l[0], l[1], l[2]);
        const double low = lane == 1 ? -9.0 : -5.0;   // gaps lose level by nature
        check (std::min ({ c[0], c[1], c[2] }) > -14 && std::min ({ l[0], l[1], l[2] }) > low && std::max ({ l[0], l[1], l[2] }) < 3.5, nm, std::min ({ c[0], c[1], c[2] }), std::min ({ l[0], l[1], l[2] }));
    }
    // ---- Ticks: 0 has no clicks (a slow sine: the steepest step against the sine's own), 100 has
    {
        Sig s ((size_t) (sr * 16)); for (size_t i = 0; i < s.size(); ++i) s[i] = { 0.5 * std::sin (sk::twoPi * 60 * i / sr), 0.5 * std::sin (sk::twoPi * 60 * i / sr) };
        double st[3]; int k = 0;
        for (float t : { 0.0f, 40.0f, 100.0f }) { const auto y = run (s, P ({ { pDamage, 70 }, { pTicks, t }, { pCorrupt, 0 }, { pDrag, 0 }, { pThrow, 60 } })); double m = 0; for (size_t i = 1; i < y.y.size(); ++i) m = std::max (m, std::abs (y.y[i][0] - y.y[i - 1][0])); st[k++] = m; }
        std::printf ("steepest step, Ticks 0 / 40 / 100: %.4f %.4f %.4f (the sine itself %.4f)\n", st[0], st[1], st[2], 0.5 * sk::twoPi * 60 / sr);
        check (st[0] < 0.02, "Ticks 0 has no clicks", st[0]); check (st[2] > 0.2 && st[1] > st[0], "Ticks 100 cuts hard", st[2]);
    }
    // ---- silence, tails, extremes
    { Sig z ((size_t) (sr * 8)); for (auto& v : z) v = { 0, 0 }; Opt o; o.hook = [] (Dsp& d, size_t i) { if (i == 5000) d.midiEvent (1, 1, 60, 127); }; const auto y = run (z, P ({ { pDamage, 100 }, { pTicks, 100 } }), o); check (peak (y) == 0.0, "silence in is silence out", peak (y)); }
    { auto s = bt; for (size_t i = s.size() / 2; i < s.size(); ++i) s[i] = { 0, 0 }; const auto y = run (s, P ({ { pDamage, 100 } })); double t = 0; for (size_t i = s.size() - 48000 * 3; i < s.size(); ++i) t = std::max (t, std::abs (y.y[i][0])); check (t < 1e-4, "it goes quiet after the sound", t); }
    {
        sk::Rng r; r.seed (99); double pk = 0; bool fin = true;
        for (double rate : { 44100.0, 48000.0, 96000.0 }) for (int k = 0; k < 12; ++k)
        {
            const auto s = beat (rate, 3); auto p = P(); Opt o; o.sr = rate; o.seed = (unsigned) r.next(); o.mode = (sk::OutMode) (k % 4); o.bpm = 40 + 200 * r.uni(); auto rr = r;
            o.hook = [&p, rr] (Dsp& d, size_t i) mutable { if (i % 256 == 0 && rr.chance (0.25)) { const int j = rr.below (kNumParams); if (j != pCeiling) p[(size_t) j] = (float) std::round (rr.range (kParams[j].lo, kParams[j].hi)); if (j == pOutput) p[pOutput] = 6; d.setParams (p.data()); if (rr.chance (0.05)) d.regenerate (rr.next()); if (rr.chance (0.05)) d.midiEvent (1 + (int) rr.below (2), 1, 60 + (int) rr.below (12), 90); if (rr.chance (0.03)) d.setTransport (90, rr.range (-5, 200), true); } };
            const auto y = run (s, p, o); const double q = peak (y); if (q > 1e8) fin = false; pk = std::max (pk, q); r.next();
        }
        check (fin, "random settings, notes, seeds and locates: always finite"); check (pk <= sk::dbToLin (-1.0) + 1e-9, "and never over the ceiling", pk);
    }
    // ---- hits and notes
    {
        Sig s ((size_t) (sr * 30)); for (size_t i = 0; i < s.size(); ++i) { const double t = std::fmod (i / sr, 0.75); const double v = 0.6 * std::exp (-t * 7) * std::sin (sk::twoPi * 180 * t); s[i] = { v, v }; }
        double last = -1; bool up = true, on = true;
        for (float D : { 0.f, 15.f, 30.f, 50.f, 70.f, 100.f }) { Opt o; const auto y = run (s, P ({ { pDamage, D }, { pStart, sHits } }), o); int n = 0; bool was = false; for (size_t i = 0; i < s.size(); ++i) { if (y.bad[i] && ! was) { ++n; const double t = std::fmod (i / sr, 0.75); if (D <= 30 && t > 0.01) on = false; } was = y.bad[i]; } std::printf ("  hits: Damage %.0f broken %.1f %%, %d starts of 40 hits\n", D, 100 * y.active, n); if (y.active <= last) up = false; last = y.active; }
        check (up, "Hits: more hits break, for longer, with Damage"); check (on, "Hits: a glitch starts within 10 ms of the hit");
        Opt o; o.hook = [] (Dsp& d, size_t i) { if (i == 48000) d.midiEvent (1, 1, 61, 100); if (i == 48000 * 3) d.midiEvent (2, 1, 61, 0); };
        const auto y = run (bt, P ({ { pDamage, 0 }, { pStart, sMidi } }), o); int before = 0, in = 0, after = 0;
        for (size_t i = 0; i < bt.size(); ++i) (i < 48000 ? before : i < 48000 * 3 ? in : i > 48000 * 4 ? after : before) += y.bad[i] && ! (i >= 48000 * 3 && i <= 48000 * 4);
        check (before == 0 && in > 48000 * 2 * 0.95 && after == 0 && y.bad[48000], "MIDI: a held note glitches from its first sample until it is let go", in / 96000.0, after);
        auto on1 = P ({ { pDamage, 0 }, { pGlitch, 1 } }), off = P ({ { pDamage, 0 } }); Opt g; g.hook = [&] (Dsp& d, size_t i) { if (i == 50000) d.setParams (on1.data()); if (i == 50480) d.setParams (off.data()); };
        const auto z = run (bt, off, g); int n = 0; for (size_t i = 0; i < z.bad.size(); ++i) n += z.bad[i]; check (z.bad[50000] && n >= 11000 && n < 60000, "GLITCH: a 10 ms click gives one whole glitch at Damage 0 (seconds)", n / sr);
    }
    // ---- Freeze and Keep
    {
        auto fr = P ({ { pDamage, 0 }, { pFreeze, 1 }, { pFreezeLen, 1 }, { pTicks, 0 } }), off = P ({ { pDamage, 0 } }); Opt o; o.hook = [&] (Dsp& d, size_t i) { if (i == 96000) d.setParams (fr.data()); if (i == 96000 * 4) d.setParams (off.data()); };
        const auto y = run (bt, off, o); double m = 0, e = 0; for (size_t i = 96000 * 2; i < 96000 * 3; ++i) { m = std::max (m, std::abs (y.y[i][0] - y.y[i - 24000][0])); e = std::max (e, std::abs (y.y[i][0])); }
        check (m < 1e-9 && e > 0.05, "Freeze goes round every 2 sectors exactly", m, e);
        double w = 0; for (size_t i = 96000 * 4 + 4800; i < bt.size(); ++i) w = std::max (w, std::abs (y.y[i][0] - bt[i - (size_t) y.lat][0])); check (w == 0.0, "and lets go to the input to the bit", w);
        auto turns = [&] (std::vector<float> p) { const auto q = run (chord (sr, 36), p); std::set<std::vector<char>> s; const size_t T = 96000 * 2; for (size_t k = T; k + T <= q.bad.size(); k += T)   /* (from the second turn: the last glitch of a turn may run into the next) */ { std::vector<char> v; for (size_t i = 0; i < T; i += 500) v.push_back (q.bad[k + i + 250]); s.insert (v); } return (double) s.size(); };
        const double v = turns (P ({ { pDamage, 45 }, { pVary, 100 } })), k = turns (P ({ { pDamage, 45 }, { pVary, 100 }, { pKeep, 1 }, { pKept, 4 } })), z = turns (P ({ { pDamage, 45 }, { pVary, 0 } }));
        check (v >= 3 && k == 1 && z == 1, "Vary 100 changes from turn to turn; Keep and Vary 0 repeat one pattern", v, k);
        // Freeze already on when audio starts (a session opened again, a bounce): it waits until it has a full length of sound
        {
            const auto frz = P ({ { pDamage, 0 }, { pFreeze, 1 }, { pFreezeLen, 1 }, { pTicks, 0 } });
            Sig x ((size_t) (48000 * 8), { 0.0, 0.0 }); const size_t a = 48000 * 2, b = 48000 * 5;
            for (size_t i = a; i < b; ++i) x[i] = bt[i - a];
            const auto f = run (x, frz);
            check (rms (f, b + 48000, x.size()) > 0.02, "Freeze on from the start: two seconds of silence first, the sound is still caught", rms (f, b + 48000, x.size()));
            double m2 = 0; for (size_t i = b + 48000; i < x.size(); ++i) m2 = std::max (m2, std::abs (f.y[i][0] - f.y[i - 24000][0]));
            check (m2 < 1e-9, "and what goes round is a full two sectors", m2);
            double d2 = 0; for (size_t i = a; i < a + 12000; ++i) d2 = std::max (d2, std::abs (f.y[i + (size_t) f.lat][0] - x[i][0]));
            check (d2 == 0.0, "until it has that much, the sound passes", d2);
        }
    }
}

//==================================================================================================
static void partC()
{
    const double sr = 48000; const auto bt = beat (sr, 9), vc = voice (sr, 9), ch = chord (sr, 9);
    // ---- every preset, in every layout
    std::printf ("preset                broken %%   level dB beat / voice / chord   CPU %% stereo / 7.1\n");
    double lo = 99, hi = -99, worst = 0;
    for (auto& pr : presets())
    {
        const auto p = sk::presetValues (pr, kParams, kNumParams); double l[3], act = 0; int k = 0; bool ok = true;
        double cpu[2];
        for (auto* s : { &bt, &vc, &ch }) { const auto t0 = std::chrono::steady_clock::now(); const auto y = run (*s, p); cpu[0] = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 9 * 100; l[k++] = db (rms (y) / rms (*s)); act += y.active / 3; ok = ok && peak (y) < 0.892; for (auto& v : y.y) for (int c = 2; c < 8; ++c) ok = ok && v[(size_t) c] == 0.0; }
        for (int m = 1; m < 4; ++m) { Opt o; o.mode = (sk::OutMode) m; const auto t0 = std::chrono::steady_clock::now(); const auto y = run (bt, p, o); cpu[1] = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 9 * 100; ok = ok && peak (y) < 0.892; }
        std::printf ("%-20s  %5.1f     %6.2f %6.2f %6.2f               %.2f / %.2f\n", pr.name, 100 * act, l[0], l[1], l[2], cpu[0], cpu[1]);
        const double av = (l[0] + l[1] + l[2]) / 3; lo = std::min (lo, av); hi = std::max (hi, av); worst = std::max (worst, cpu[1]);
        if (! ok || act < 0.005) check (false, pr.name, act); else ++checks;
    }
    check (lo > -5.0 && hi < 2.0, "the presets' level against the dry sound (lowest, highest dB)", lo, hi); check (worst < 6.0, "CPU % of one core, the worst preset in 7.1 (with the test's own work)", worst);
    // ---- the throw
    for (int m : { 2, 3 })
    {
        Opt o; o.mode = (sk::OutMode) m; const auto a = run (ch, P ({ { pDamage, 80 }, { pThrow, 100 } }), o), b = run (ch, P ({ { pDamage, 80 }, { pThrow, 0 } }), o);
        std::array<double, 8> e {}; double tot = 0, quiet = 0; for (auto& v : a.y) for (int c = 0; c < 8; ++c) { e[(size_t) c] += v[(size_t) c] * v[(size_t) c]; tot += v[(size_t) c] * v[(size_t) c]; } for (auto& v : b.y) for (int c = 2; c < 8; ++c) quiet = std::max (quiet, std::abs (v[(size_t) c]));
        double least = 1; for (int c = 4; c < (m == 2 ? 6 : 8); ++c) least = std::min (least, e[(size_t) c] / tot);
        check (least > 0.04, m == 2 ? "5.1: Throw reaches every rear speaker (smallest share)" : "7.1: Throw reaches every rear speaker (smallest share)", least); check (quiet == 0.0, "Throw 0 stays in the front pair", quiet);
        check (std::abs (db (std::sqrt (tot / b.y.size()) / (std::sqrt (2.0) * rms (b)))) < 2.5, "the throw keeps the level (dB)", db (std::sqrt (tot / b.y.size()) / (std::sqrt (2.0) * rms (b))));
    }
    { double w[2]; int k = 0; for (float t : { 0.f, 100.f }) { const auto y = run (vc, P ({ { pDamage, 80 }, { pThrow, t } })); double s = 0, m = 0; for (auto& v : y.y) { s += (v[0] - v[1]) * (v[0] - v[1]); m += (v[0] + v[1]) * (v[0] + v[1]); } w[k++] = 10 * std::log10 (s / m + 1e-12); } check (w[0] < -60 && w[1] > -12, "stereo: a mono voice stays in the middle at 0 and leaps at 100 (side against mid dB)", w[0], w[1]); }
    // ---- the settings that shape it: every one changes the sound
    { const auto base = P ({ { pDamage, 75 } }); const auto y0 = run (ch, base); for (int i = 0; i < kNumParams; ++i) { if (i == pKept || i == pClockMs || i == pSense || i == pFreezeLen || i == pTakeSet || i == pLoop || i == pLoud || i == pMono || i == pCeiling) continue; auto p = base; p[(size_t) i] = p[(size_t) i] > 0.5f * (kParams[i].lo + kParams[i].hi) ? kParams[i].lo : kParams[i].hi; Opt o; const auto y = run (ch, p, o); double s = 0, e = 0; for (size_t k = 0; k < y.y.size(); ++k) { const double d = y.y[k][0] - y0.y[k][0]; s += d * d; e += y0.y[k][0] * y0.y[k][0]; } const double c = 10 * std::log10 (s / e + 1e-15); std::printf ("%s %.0f  ", kParams[i].name, c); if (c < (i == pTicks ? -30 : -20)) check (false, kParams[i].name, c); else ++checks; } std::printf ("(change dB, one end of each setting)\n"); }
    // ---- the takes
    {
        std::vector<float> src; for (auto& v : beat (sr, 1.4)) src.push_back ((float) v[0]);
        std::vector<render::Take> t; auto p = P ({ { pDamage, 50 }, { pTakeSet, tEight } });
        check (render::renderTakes (p, src, sr, 5, 120, t) && t.size() == 8, "8 takes", (double) t.size());
        double least = 99; for (size_t a = 0; a < t.size(); ++a) for (size_t b = 0; b < a; ++b) { double s = 0, e = 0; for (size_t i = 0; i < t[a].L.size(); ++i) { s += std::pow (t[a].L[i] - t[b].L[i], 2); e += std::pow (t[a].L[i], 2); } least = std::min (least, 10 * std::log10 (s / e + 1e-12)); }
        check (least > -20 && t[0].L.size() == src.size(), "all different, as long as the sound (closest pair dB)", least);
        std::vector<render::Take> t2; render::renderTakes (p, src, sr, 5, 120, t2); bool eq = true; for (size_t a = 0; a < t.size(); ++a) eq = eq && t[a].L == t2[a].L; check (eq, "and the same again");
        for (unsigned sd : { 5u, 6u, 7u })
        {
            p[pTakeSet] = tLadder; p[pLoud] = 0; auto lp = p; render::renderTakes (lp, src, sr, sd, 120, t);
            double lv = 0; std::array<double, 5> d {}; for (int k = 0; k < 5; ++k) { render::Take r; auto q = p; q[pDamage] = 25.f * k; render::renderOne (q, src, sr, sd, 120, false, r, nullptr); double s = 0, e = 0; for (size_t i = 0; i < src.size() - 300; ++i) { s += std::pow (r.L[i] - src[i], 2); e += std::pow (src[i], 2); } d[(size_t) k] = 10 * std::log10 (s / e + 1e-12); lv = std::max (lv, std::abs (render::lufs (t[(size_t) k].L, t[(size_t) k].R, sr) - render::lufs (t[2].L, t[2].R, sr))); }
            std::printf ("  ladder, change dB: %.1f %.1f %.1f %.1f %.1f\n", d[0], d[1], d[2], d[3], d[4]);
            check (t.size() == 5 && d[0] < -60 && d[1] > -14 && d[4] >= d[1] - 1.0, "the ladder: 0 is clean, 25 already breaks, 100 most", d[1], d[4]); check (lv < 1.0, "matched to its middle step (LU)", lv);
        }
        p = P ({ { pDamage, 60 }, { pLoop, 2 }, { pLoud, 2 }, { pMono, 1 } }); render::renderTakes (p, src, sr, 5, 120, t);
        double seam = 0, in = 0, lr = 0; for (auto& x : t) { const size_t n = x.L.size(); seam = std::max (seam, (double) std::abs (x.L[0] - x.L[n - 1])); for (size_t i = 1; i < n; ++i) { in = std::max (in, (double) std::abs (x.L[i] - x.L[i - 1])); lr = std::max (lr, (double) std::abs (x.L[i] - x.R[i])); } }
        check (t.size() == 4 && t[0].L.size() == (size_t) (sr * 4), "2 bars at 120 are 4 seconds to the sample", t[0].L.size() / sr); check (seam <= in, "the loop's seam is no bigger than the sound's own steps", seam, in);
        check (lr == 0 && std::abs (render::lufs (t[0].L, t[0].R, sr) + 18) < 1.0, "mono, at -18 LUFS", render::lufs (t[0].L, t[0].R, sr));
    }
}

int main (int argc, char** argv)
{
    const char w = argc > 1 ? argv[1][0] : '*';
    if (w == 'a' || w == '*') partA();
    if (w == 'b' || w == '*') partB();
    if (w == 'c' || w == '*') partC();
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
