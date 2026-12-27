// Starchaser offline tests: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Starchaser/Source plugins/cantrips3/Starchaser/tests/t_stc.cpp
#include "StarchaserDsp.h"
#include <chrono>
#include <cstdio>
#include <map>
#include <memory>

static int fails = 0, checks = 0;
#define CHECK(c) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

using namespace stc;
static const double SR = 48000.0;

// synthetic recordings: a chirp (a bird), a drip, a noise creak, a bell, a cricket burst, a low thud, a rustle, a hoot
static std::vector<float> synth (int kind, double sr)
{
    const int n = (int) (sr * (kind == 3 ? 3.0 : kind == 7 ? 1.2 : 0.5));
    std::vector<float> v ((size_t) n);
    unsigned rs = 99u + kind;
    double ph = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr, e = std::exp (-t * (kind == 3 ? 1.2 : 7.0));
        double s = 0.0;
        switch (kind)
        {
            case 0: ph += 2 * 3.14159265 * (3000.0 + 2000.0 * std::sin (t * 30.0)) / sr; s = std::sin (ph) * e; break;
            case 1: s = std::sin (2 * 3.14159265 * 900.0 * t) * std::exp (-t * 30.0); break;
            case 2: rs = rs * 1664525u + 1013904223u; s = ((rs >> 8) / 16777216.0 - 0.5) * 0.5 * std::exp (-t * 4.0) * (0.5 + 0.5 * std::sin (t * 90.0)); break;
            case 3: s = std::sin (2 * 3.14159265 * 660.0 * t) * e * 0.8 + std::sin (2 * 3.14159265 * 1660.0 * t) * e * 0.3; break;
            case 4: s = std::sin (2 * 3.14159265 * 4200.0 * t) * (std::fmod (t * 40.0, 1.0) < 0.5 ? 1.0 : 0.0) * std::exp (-t * 3.0); break;
            case 5: s = std::sin (2 * 3.14159265 * 60.0 * t) * std::exp (-t * 14.0); break;
            case 6: rs = rs * 1664525u + 1013904223u; s = ((rs >> 8) / 16777216.0 - 0.5) * 0.4 * std::exp (-t * 6.0); break;
            default: s = std::sin (2 * 3.14159265 * 400.0 * t) * std::sin (3.14159265 * t / 1.2) * 0.7; break;
        }
        v[(size_t) i] = (float) (s * 0.8);
    }
    return v;
}

static void defaults (std::vector<float>& p)
{
    p.resize ((size_t) kNumParams);
    const sk::ParamInfo* t = paramTable();
    for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = t[i].def;
}

static void load (Dsp& d, int slots)
{
    for (int s = 0; s < slots; ++s)
    {
        auto v = synth (s, d.memSlotCap() > 0 ? SR : SR);
        std::copy (v.begin(), v.end(), d.memAudio().begin() + (long) s * d.memSlotCap());
        d.memMeta()[(size_t) (s * 3)] = (float) v.size(); d.memMeta()[(size_t) (s * 3 + 1)] = 0.8f; d.memMeta()[(size_t) (s * 3 + 2)] = 1.0f;
    }
    d.memorySwapped();
}

static std::vector<double> render (Dsp& d, int samples, bool left = true)
{
    std::vector<double> o; o.reserve ((size_t) samples);
    double out[8];
    const int lat = d.getLatencySamples();
    for (int i = 0; i < samples + lat; ++i)
    {
        d.process (0.0, 0.0, out);
        if (i >= lat) o.push_back (left ? out[0] : out[1]);
    }
    return o;
}

static std::unique_ptr<Dsp> make (const std::vector<float>& p, int slots, bool exact = false)
{
    auto d = std::make_unique<Dsp>();
    d->prepare (SR);
    d->setExact (exact);
    d->setParams (p.data());
    load (*d, slots);
    d->rebuildNow();
    return d;
}

int main()
{
    std::vector<float> p; defaults (p);

    // ---- the schedule ----
    {
        auto d = make (p, 8);
        CHECK (d->theBed().count() > 50);
        // sorted
        bool sorted = true; for (int i = 1; i < d->theBed().count(); ++i) if (d->theBed().event (i).start < d->theBed().event (i - 1).start) sorted = false;
        CHECK (sorted);
        std::printf ("default: %d events in %.0f s\n", d->theBed().count(), (double) p[pLength]); CHECK (d->theBed().count() < 600);
    }
    // same seed, same schedule; another seed, another
    {
        auto a = make (p, 8), b = make (p, 8);
        bool same = a->theBed().count() == b->theBed().count();
        for (int i = 0; same && i < a->theBed().count(); ++i) same = a->theBed().event (i).start == b->theBed().event (i).start && a->theBed().event (i).st == b->theBed().event (i).st;
        CHECK (same);
        auto q = p; q[pSeed] = 8;
        auto c = make (q, 8);
        bool diff = c->theBed().count() != a->theBed().count();
        for (int i = 0; ! diff && i < a->theBed().count(); ++i) diff = c->theBed().event (i).start != a->theBed().event (i).start;
        CHECK (diff);
    }
    // a slot's events do not move when another slot changes
    {
        auto q = p; q[pRate0 + 3] = 40; q[pHabit0 + 3] = 0;
        auto a = make (p, 8), b = make (q, 8);
        auto of = [] (Dsp& d, int slot) { std::vector<int64_t> v; for (int i = 0; i < d.theBed().count(); ++i) if (d.theBed().event (i).slot == slot) v.push_back (d.theBed().event (i).start); return v; };
        CHECK (of (*a, 0) == of (*b, 0));
        CHECK (of (*a, 5) == of (*b, 5));
        CHECK (of (*a, 3) != of (*b, 3));
    }
    // habits: a dawn slot happens near hour 6, a night slot away from it, a midday slot near noon
    {
        auto q = p; q[pLength] = 240; q[pStart] = 0; q[pSpan] = 24; q[pDensity] = 200;
        for (int s = 0; s < 8; ++s) q[(size_t) (pRate0 + s)] = 0;
        q[pRate0 + 0] = 40; q[pHabit0 + 0] = 1;   // dawn
        q[pRate0 + 1] = 40; q[pHabit0 + 1] = 3;   // midday
        q[pRate0 + 2] = 40; q[pHabit0 + 2] = 6;   // night
        q[pRate0 + 3] = 40; q[pHabit0 + 3] = 0;   // all day
        q[pClump] = 0;
        auto d = make (q, 8);
        double sumDawn = 0, sumMid = 0; int nd = 0, nm = 0, nightDay = 0, nightAll = 0, nAllHalf[2] = { 0, 0 };
        for (int i = 0; i < d->theBed().count(); ++i)
        {
            const auto& e = d->theBed().event (i);
            const double hour = (double) e.start / SR / 240.0 * 24.0;
            if (e.slot == 0) { sumDawn += hour; ++nd; }
            if (e.slot == 1) { sumMid += hour; ++nm; }
            if (e.slot == 2) { ++nightAll; if (hour > 7.0 && hour < 17.0) ++nightDay; }
            if (e.slot == 3) ++nAllHalf[hour < 12.0 ? 0 : 1];
        }
        std::printf ("dawn mean hour %.2f (%d), midday mean %.2f (%d), night events by day %d of %d, all-day halves %d / %d\n", sumDawn / nd, nd, sumMid / nm, nm, nightDay, nightAll, nAllHalf[0], nAllHalf[1]);
        CHECK (nd > 20 && std::abs (sumDawn / nd - 5.8) < 0.6);
        CHECK (nm > 20 && std::abs (sumMid / nm - 12.5) < 0.8);
        CHECK (nightAll > 20 && nightDay * 20 < nightAll);
        CHECK (std::abs (nAllHalf[0] - nAllHalf[1]) < 0.3 * (nAllHalf[0] + nAllHalf[1]));
    }
    // Start and Span: a four hour dawn chorus holds dawn events across the bed
    {
        auto q = p; q[pStart] = 4; q[pSpan] = 4; q[pLength] = 120; q[pDensity] = 100;
        for (int s = 0; s < 8; ++s) q[(size_t) (pRate0 + s)] = 0;
        q[pRate0] = 30; q[pHabit0] = 1; q[pClump] = 0;
        auto d = make (q, 8);
        int mid = 0, edge = 0;
        for (int i = 0; i < d->theBed().count(); ++i) { const double u = (double) d->theBed().event (i).start / SR / 120.0; if (u > 0.3 && u < 0.7) ++mid; else ++edge; }
        std::printf ("dawn chorus: %d in the middle, %d at the ends\n", mid, edge);
        CHECK (mid > edge * 0.6);
    }
    // Spacing keeps single events of a sound apart (flurries off); Density 0 and Rate 0 are silent; an empty slot makes nothing
    {
        auto q = p; q[pClump] = 0; q[pGap] = 3000; q[pLength] = 300;
        auto d = make (q, 8);
        bool ok = true; int64_t last[8]; for (auto& l : last) l = -1000000000;
        for (int i = 0; i < d->theBed().count(); ++i) { const auto& e = d->theBed().event (i); if (! e.star && e.start - last[e.slot] < (int64_t) (2.99 * SR) && last[e.slot] > -1000000000) ok = false; last[e.slot] = e.start; }
        CHECK (ok);
        q = p; q[pDensity] = 0; CHECK (make (q, 8)->theBed().count() == 0);
        CHECK (make (p, 3)->theBed().count() > 0);
        auto d3 = make (p, 3); bool onlyLoaded = true; for (int i = 0; i < d3->theBed().count(); ++i) if (d3->theBed().event (i).slot >= 3) onlyLoaded = false;
        CHECK (onlyLoaded);
        CHECK (make (p, 0)->theBed().count() == 0);
    }
    // flurries: more events, closer together
    {
        auto a = p; a[pClump] = 0; auto b = p; b[pClump] = 100;
        CHECK (make (b, 8)->theBed().count() > make (a, 8)->theBed().count() * 1.5);
    }
    // stars
    {
        auto d = make (p, 8);
        const int n0 = d->theBed().count();
        d->event (evAddStar, 0.5f, 2.0f, 5.0f);
        d->rebuildNow();
        CHECK (d->theBed().count() == n0 + 1);
        int found = 0;
        for (int i = 0; i < d->theBed().count(); ++i) { const auto& e = d->theBed().event (i); if (e.star) { ++found; CHECK (e.slot == 2 && std::abs (e.st - 5.0f) < 1e-5f); CHECK (std::abs ((double) e.start / SR - 0.5 * p[pLength]) < 0.01); } }
        CHECK (found == 1);
        const std::string saved = d->saveExtra();
        auto d2 = make (p, 8);
        CHECK (d2->loadExtra (saved));
        d2->setParams (p.data());      // (the staged stars land at the next setParams)
        d2->rebuildNow();
        CHECK (d2->theBed().count() == n0 + 1);
        CHECK (d2->saveExtra() == saved);
        d2->event (evRemoveStar, 0.5f, 0.05f, 5.2f);
        d2->rebuildNow();
        CHECK (d2->theBed().count() == n0);
        d2->event (evAddStar, 0.1f, 1.0f, 0.0f); d2->command (cmdClearStars); d2->rebuildNow();
        CHECK (d2->theBed().count() == n0);
    }
    // sound: finite, makes sound, stays under the ceiling, CPU
    {
        auto q = p; q[pLength] = 30; q[pDry] = 0; q[pDensity] = 200;
        auto d = make (q, 8);
        d->command (cmdPlay);
        const int N = (int) (SR * 60);
        auto t0 = std::chrono::steady_clock::now();
        auto o = render (*d, N);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        bool finite = true; double pk = 0, rms = 0;
        for (double x : o) { if (! std::isfinite (x)) finite = false; pk = std::max (pk, std::abs (x)); rms += x * x; }
        rms = std::sqrt (rms / o.size());
        std::printf ("default bed: peak %.3f rms %.4f, %.0fx real time\n", pk, rms, 60.0 / secs);
        CHECK (finite); CHECK (pk > 0.05); CHECK (pk <= std::pow (10.0, -1.0 / 20.0) + 1e-3); CHECK (rms > 0.002);
    }
    // loop: with the exact pre-roll the second pass equals the first (no seam, tails carried over)
    {
        auto q = p; q[pLength] = 20; q[pDry] = 0; q[pLoop] = 1; q[pDensity] = 200; q[pRoom] = 60;
        auto d = make (q, 8, true);
        d->command (cmdPlay);
        const int Ls = (int) (20 * SR);
        auto o = render (*d, 2 * Ls);
        double err = 0, ref = 0;
        for (int i = 0; i < Ls; ++i) { err = std::max (err, std::abs (o[(size_t) i] - o[(size_t) (i + Ls)])); ref = std::max (ref, std::abs (o[(size_t) i])); }
        std::printf ("loop: first pass vs second pass, worst difference %.2g of peak %.3f\n", err, ref);
        CHECK (ref > 0.05 && err < 1.0e-3 * ref);
        // the cheap start carries the recordings over too (the room only starts empty): the first 0.5 s is close
        auto e = make (q, 8, false); e->command (cmdPlay);
        auto o2 = render (*e, Ls);
        double d2 = 0; for (int i = 0; i < Ls; ++i) d2 = std::max (d2, std::abs (o2[(size_t) i] - o[(size_t) i]));
        std::printf ("cheap start vs exact start: worst difference %.3f\n", d2);
        CHECK (d2 < 0.35 * ref);
    }
    // no loop: plays once and ends by itself, silent afterwards
    {
        auto q = p; q[pLength] = 12; q[pLoop] = 0; q[pDry] = 0; q[pDensity] = 200; q[pSpan] = 6; q[pStart] = 6;
        auto d = make (q, 8);
        d->command (cmdPlay);
        auto o = render (*d, (int) (SR * 30));
        int lastLoud = 0; for (int i = 0; i < (int) o.size(); ++i) if (std::abs (o[(size_t) i]) > 1.0e-4) lastLoud = i;
        std::printf ("no loop: last sound at %.2f s of 12 s\n", lastLoud / SR);
        CHECK (lastLoud < (int) (SR * 21));
        CHECK (d->idle());
        CHECK (lastLoud > (int) (SR * 3));
    }
    // Dry passes the track through, the bed does not play until asked
    {
        auto q = p; q[pDry] = 100; q[pOutput] = 0;
        auto d = make (q, 8);
        double out[8]; double pk = 0;
        for (int i = 0; i < 4800; ++i) { d->process (0.25, -0.25, out); pk = std::max (pk, std::abs (out[0])); }
        CHECK (std::abs (pk - 0.25) < 0.01);
        CHECK (d->idle());
    }
    // seeds repeat in audio
    {
        auto q = p; q[pLength] = 15; q[pDry] = 0; q[pDensity] = 200;
        auto a = make (q, 8, true), b = make (q, 8, true);
        a->command (cmdPlay); b->command (cmdPlay);
        auto x = render (*a, (int) (SR * 5)), y = render (*b, (int) (SR * 5));
        CHECK (x == y);
    }
    // ARM INPUT records into a slot
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (p.data());
        d->command (3);
        double out[8];
        for (int i = 0; i < (int) (SR * 1.5); ++i) { const double in = i > 4800 && i < 24000 ? 0.5 * std::sin (i * 0.2) : 0.0; d->process (in, in, out); }
        CHECK (d->memMeta()[3 * 3] > 4000.0f);
        Dsp::View v; d->fillView (v);
        CHECK (v.filled[3] && ! v.filled[0]);
    }
    // every preset and extreme parameter set: finite, in range
    {
        const auto& ps = presets();
        const sk::ParamInfo* t = paramTable();
        for (size_t k = 0; k < ps.size() + 2; ++k)
        {
            std::vector<float> q;
            if (k < ps.size()) q = sk::presetValues (ps[k], t, kNumParams);
            else { q.resize ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) q[(size_t) i] = k == ps.size() ? t[i].lo : t[i].hi; if (k == ps.size() + 1) q[pLength] = 600; }
            q[pLength] = std::min (q[pLength], 60.0f); q[pDry] = 0;
            auto d = make (q, 8);
            d->command (cmdPlay);
            auto o = render (*d, (int) (SR * 6));
            bool finite = true; double pk = 0; for (double x : o) { if (! std::isfinite (x)) finite = false; pk = std::max (pk, std::abs (x)); }
            CHECK (finite); CHECK (pk <= 1.001);
            Dsp::View v; d->fillView (v); CHECK (v.nDots <= kDots);
        }
    }
    // the sky view: dots in range, stars flagged
    {
        auto d = make (p, 8); d->event (evAddStar, 0.3f, 1.0f, -3.0f); d->rebuildNow();
        Dsp::View v; d->fillView (v);
        CHECK (v.nDots > 0); int st = 0;
        for (int i = 0; i < v.nDots; ++i) { CHECK (v.dots[(size_t) i].x >= 0.0f && v.dots[(size_t) i].x <= 1.0f); if (v.dots[(size_t) i].star) ++st; }
        CHECK (st == 1);
    }
    // 1.7.2: Lock Randomness restarts the engine from a clean copy; the stars you placed stay
    {
        auto d = std::make_unique<Dsp>(); d->prepare (48000.0);
        float v[kNumParams]; const sk::ParamInfo* tab = paramTable(); for (int i = 0; i < kNumParams; ++i) v[i] = tab[i].def;
        d->setParams (v); d->loadExtra ("stars 0.25000,0,2.00 0.50000,1,-3.00"); d->setParams (v);
        const std::string placed = d->saveExtra();
        auto clean = std::make_unique<Dsp>(); clean->prepare (48000.0);
        *d = *clean; d->setParams (v);
        CHECK (placed.size() > 20 && d->saveExtra() == placed);
    }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
