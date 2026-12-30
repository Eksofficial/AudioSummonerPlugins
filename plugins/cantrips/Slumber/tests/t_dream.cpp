// Slumber 1.0.0 offline test: presets, dreams, accidents, level. No DAW, synthetic sound.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/Slumber/Source plugins/cantrips/Slumber/tests/t_dream.cpp
#include "SlumberDsp.h"
#include <cstdio>
#include <memory>
#include <set>
using namespace slm;
using V = std::array<float, kNumParams>;
static int fails = 0;
static void check (bool ok, const char* w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }

// a phrase of three buzzing notes every 2 s, with a pause; silent from `stop` on
static double phrase (double t, double stop = 1.0e9)
{
    if (t >= stop) return 0.0;
    const double u = std::fmod (t, 2.0); if (u > 1.5) return 0.0;
    const double f = u < 0.5 ? 196.0 : (u < 1.0 ? 233.1 : 293.7), q = std::fmod (u, 0.5), ph = t * f;
    return 0.35 * std::exp (-3.0 * q) * std::min (1.0, q * 200.0) * ((ph - std::floor (ph)) * 2.0 - 1.0);
}
struct R { std::vector<float> o; double peak = 0, in = 0, out = 0; bool ok = true; std::vector<std::pair<double, int>> acc; };
static R run (const V& v, double secs, double from = 0.0, double sr = 48000.0, int block = 256, double stop = 1.0e9, bool host = true)
{
    auto d = std::make_unique<Dsp>(); d->prepare (sr); d->regenerate (3); R r; int last = -1; double e[8], mi = 0, mo = 0; Dsp::View w;
    const long n = (long) (secs * sr), n0 = (long) std::llround (from * sr);
    for (long i = 0; i < n; ++i)
    {
        if (i % block == 0) { d->setParams (v.data()); d->setPlayhead (n0 + i, host); }
        const double t = (double) (n0 + i) / sr, x = phrase (t, stop); d->process (x, 0.8 * x, e);
        if (i % 64 == 0) { d->fillView (w); if (w.accident != last) { last = w.accident; if (last >= 0) r.acc.push_back ({ t, last }); } }
        for (int k = 0; k < 8; ++k) if (! std::isfinite (e[k]) || (k > 1 && e[k] != 0.0)) r.ok = false;
        r.peak = std::max ({ r.peak, std::abs (e[0]), std::abs (e[1]) }); r.o.push_back ((float) e[0]); r.o.push_back ((float) e[1]);
        mi += 1.64 * x * x; mo += e[0] * e[0] + e[1] * e[1];
        if ((i + 1) % (long) sr == 0) { r.in = std::max (r.in, mi); if (i > sr) r.out = std::max (r.out, mo); mi = mo = 0; }
    }
    return r;
}
static V preset (int k, int dream = 0, float restless = 0) { V v; for (auto& kv : presets()[(size_t) k].values) v[(size_t) kv.first] = kv.second; v[pDream] = (float) dream; v[pRestless] = restless; return v; }
static double rms (const std::vector<float>& o, double a, double b) { double s = 0; long n = 0; for (long i = (long) (a * 96000); i < (long) (b * 96000) && i < (long) o.size(); ++i, ++n) s += o[(size_t) i] * o[(size_t) i]; return std::sqrt (s / (double) std::max (1l, n)); }

int main()
{
    // the table and the presets
    {
        bool all = presets().size() == 16, follow = true, def = true;
        for (auto& p : presets()) { if ((int) p.values.size() != kNumParams) all = false; for (auto& kv : p.values) { if (kv.first == pFollow && kv.second != 100.0f) follow = false; if ((kv.first == pFreeze || kv.first == pLoopRec || kv.first == pClassic || kv.first == pDream) && kv.second != 0.0f) follow = false; } }
        for (auto& kv : presets()[0].values) if (kParams[kv.first].def != kv.second) def = false;
        check (all, "16 presets, each says every value"); check (follow, "Follow is 100 in every preset; none is frozen, recording, dreaming or in the old sound"); check (def, "a new Slumber is the first preset");
    }
    // Follow is 100 whatever the hidden control says (outside the old sound)
    {
        V a = preset (12), b = a; b[pFollow] = 20; check (run (a, 4).o == run (b, 4).o, "Follow is always 100");
        V c = a; c[pClassic] = 1; V e = c; e[pFollow] = 20; check (run (c, 4).o != run (e, 4).o, "in the old sound Follow still counts");
        // the drone falls quiet with the sound: nothing but tails 12 s after it
        V q = preset (12); q[pEcho] = q[pFog] = 0; q[pW0 + whl::pMix] = 0; const auto r = run (q, 14, 0, 48000, 256, 1.5); check (rms (r.o, 12, 14) < 1.0e-4, "in silence the drone is silent");
    }
    // every preset: bounded, about as loud as the input, and it does something
    {
        bool ok = true, lv = true; for (int k = 0; k < 16; ++k) { const auto r = run (preset (k), 8); const double L = 10 * std::log10 (r.out / r.in); if (! r.ok || r.peak > 1.0) ok = false; if (std::abs (L) > 6.0) { lv = false; std::printf ("   %s %.1f dB\n", presets()[(size_t) k].name, L); } }
        check (ok, "every preset is finite and under full scale"); check (lv, "every preset is within 6 dB of the input");
    }
    // the loop plays without being recorded
    { V v = preset (5), w = v; w[pLoop] = 0; check (run (v, 6).o != run (w, 6).o, "Backwards Dream's loop plays by itself"); }
    // dreams
    {
        bool same = true, ok = true; std::set<double> seen; int off = 0, n = 0; double lo = 99, hi = -99;
        for (int k = 0; k < 16; ++k) for (int d : { 1 + k * 7, 400 + k, 999 - k * 3 })
        {
            const auto r = run (preset (k, d, 100), 6); ++n; if (! r.ok || r.peak > 1.0) ok = false; seen.insert (r.out);
            const double L = 10 * std::log10 (r.out / r.in); lo = std::min (lo, L); hi = std::max (hi, L); if (std::abs (L) > 6.0) ++off;
            if (k % 5 == 0 && run (preset (k, d, 100), 6).o != r.o) same = false;
        }
        std::printf ("   %d dreams: %.1f to %.1f dB against the input, %d more than 6 dB off\n", n, lo, hi, off);
        check (ok, "dreams are finite and under full scale"); check (same, "a dream is the same every time"); check ((int) seen.size() == n, "every dream is another sound"); check (off <= n / 8, "dreams are about as loud as the input");
        V v = preset (3); dreamt (v); check (v == preset (3), "dream 0 is the preset itself");
    }
    // rolling over while it plays: no step sharper than the sound itself makes
    {
        bool ok = true;
        for (int k = 0; k < 16; ++k)
        {
            double worst = 0, own = 0;   // the sharpest corner around the roll, and in the sound before and well after it
            auto d = std::make_unique<Dsp>(); d->prepare (48000); d->regenerate (3); V v = preset (k); double e[8], l1 = 0, l2 = 0;
            for (long i = 0; i < 5 * 48000; ++i)
            {
                if (i == 100000) v[pDream] = (float) (50 + k * 31);
                if (i % 256 == 0) { d->setParams (v.data()); d->setPlayhead (i, true); }
                const double x = 0.3 * std::sin (6.2831853 * 220.0 * (double) i / 48000.0); d->process (x, x, e);
                const double c = std::abs (e[0] - 2 * l1 + l2); l2 = l1; l1 = e[0];
                if ((i > 60000 && i < 99000) || i > 104500) own = std::max (own, c); if (i > 99900 && i < 103500) worst = std::max (worst, c);
            }
            if (worst > std::max (0.01, 1.5 * own)) { ok = false; std::printf ("   %s: %.4f at the roll, %.4f around it\n", presets()[(size_t) k].name, worst, own); }
        }
        check (ok, "rolling over does not click");
    }
    // accidents: when and which belong to the place in the song
    {
        const V v = preset (0, 7, 80); const auto a = run (v, 30), b = run (v, 18, 12.0); std::vector<std::pair<double, int>> tail; for (auto& x : a.acc) if (x.first > 14.0) tail.push_back (x);
        std::vector<std::pair<double, int>> t2; for (auto& x : b.acc) if (x.first > 14.0) t2.push_back (x);
        bool eq = tail.size() == t2.size() && tail.size() > 2; for (size_t i = 0; eq && i < tail.size(); ++i) eq = tail[i].second == t2[i].second && std::abs (tail[i].first - t2[i].first) < 0.003;
        check (eq, "playing from another place gives the same accidents at the same places");
        const auto c = run (v, 30, 0, 48000, 512), e = run (v, 30, 0, 48000, 64); check (c.o == a.o && e.o == a.o, "the host's block size changes nothing");
        check (run (preset (0, 7, 0), 30).acc.empty(), "Restless 0: nothing happens");
        size_t n40 = 0, n100 = 0; for (int d = 1; d < 9; ++d) { n40 += run (preset (0, d, 40), 30).acc.size(); n100 += run (preset (0, d, 100), 30).acc.size(); }
        std::printf ("   one every %.1f s at Restless 40, every %.1f s at 100\n", 240.0 / (double) n40, 240.0 / (double) n100); check (n40 > 20 && n100 > n40, "more Restless, more accidents");
        std::set<int> kinds; for (int d = 1; d < 9; ++d) for (auto& x : run (preset (0, d, 100), 30).acc) kinds.insert (x.second); check (kinds.size() == 6, "all six happen");
        check (run (v, 30, 0, 48000, 256, 6.0).acc.back().first < 21.0, "when nothing is played it sleeps on");
        check (run (v, 12, 0, 48000, 256, 1e9, false).acc.size() > 1, "without a host position they come too");
        const auto p = run (v, 6, -4.0); check (p.ok, "a pre-roll below zero is fine");
    }
    // hold, other rates
    {
        V v = preset (3); v[pFreeze] = 1; bool ok = true; for (double sr : { 44100.0, 96000.0, 192000.0 }) { const auto r = run (preset (13, 55, 100), 4, 0, sr); if (! r.ok || r.peak > 1.0) ok = false; } check (ok && run (v, 4).ok, "44.1, 96 and 192 kHz, and held");
    }
    std::printf ("%d failed\n", fails); return fails;
}
