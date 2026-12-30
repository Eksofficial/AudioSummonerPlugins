// Offline test of the Siegecraft engine (no JUCE):
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch1/Siegecraft/Source plugins/batch1/Siegecraft/tests/t_sgc.cpp -o t_sgc && ./t_sgc
// Siegecraft makes no sounds of its own, so the test loads stand-in "user" sounds (decaying
// noise and tone bursts, different in each bank and slot). Renders every preset (Waves and
// Endless), each element of the host alone, and an empty engine (must be silent); checks NaN,
// levels, CPU and that a seed repeats.
#include "SiegecraftDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>

using namespace sgc;
static const double SR = 48000.0;

// stand-in user sounds: a burst per slot, its length, pitch and decay depending on the bank
static void loadSounds (Dsp& d, bool all = true)
{
    auto& a = d.memAudio();
    auto& m = d.memMeta();
    const int cap = d.memSlotCap();
    sk::Rng r; r.seed (1234u);
    static const double lenS[kBanks] = { 0.5, 0.9, 0.3, 0.2, 1.6, 0.7, 2.0, 2.5, 0.9, 1.2 };
    static const double tone[kBanks] = { 1800, 3200, 400, 120, 70, 90, 140, 250, 600, 300 };
    for (int bk = 0; bk < kBanks; ++bk)
        for (int k = 0; k < kBankCount[bk]; ++k)
        {
            const int s = kBankFirst[bk] + k;
            if (! all) { m[(size_t) (s * 3)] = m[(size_t) (s * 3 + 1)] = m[(size_t) (s * 3 + 2)] = 0.0f; continue; }
            const int len = std::min (cap - 1, (int) ((lenS[bk] * (0.7 + 0.3 * k)) * SR));
            float pk = 0;
            for (int i = 0; i < len; ++i)
            {
                const double t = i / SR, f = tone[bk] * (1.0 + 0.3 * k);
                const double env = bk >= 6 ? std::min (1.0, t / 0.08) * std::min (1.0, (len - i) / (0.1 * SR)) : std::exp (-t / (lenS[bk] * 0.25));
                const double x = (0.6 * r.bip() + std::sin (6.2831853 * f * t)) * env;
                a[(size_t) s * (size_t) cap + (size_t) i] = (float) x;
                pk = std::max (pk, (float) std::abs (x));
            }
            m[(size_t) (s * 3)] = (float) len; m[(size_t) (s * 3 + 1)] = pk; m[(size_t) (s * 3 + 2)] = 1.0f;
        }
}

struct Stats { double bright = 0; double peak = 0, rms = 0, cpu = 0; bool bad = false; double hash = 0; std::vector<double> sec; };

// A stand-in performance for Build From Input: thuds, bright clashes, a pitched voice, noise, in a 12 s loop
// (noise from the sample index, so it is the same every time).
static double performance (long i)
{
    const double t = std::fmod (i / SR, 12.0);
    sk::Rng r; r.seed ((uint32_t) i * 2654435761u + 99u);
    if (t < 4.0) { const double u = std::fmod (t, 0.5); return (0.5 * r.bip() + std::sin (6.2831853 * 90.0 * u)) * std::exp (-u / 0.03) * 0.5; }
    if (t < 6.0) { const double u = std::fmod (t - 4.0, 0.7); return r.bip() * std::exp (-u / 0.05) * 0.6 + std::sin (6.2831853 * 2300.0 * u) * std::exp (-u / 0.2) * 0.2; }
    if (t < 9.0) { const double u = std::fmod (t - 6.0, 1.5); const double ph = std::fmod ((140.0 + 30.0 * u) * u, 1.0);
                   return u < 1.4 ? (2.0 * ph - 1.0) * 0.3 * std::min (1.0, u / 0.05) * std::min (1.0, (1.4 - u) / 0.1) : 0.0; }
    return r.bip() * 0.08;
}

static Stats render (std::vector<float> v, double seconds, unsigned seed = 7u, bool input = false, bool sounds = true, bool perform = false, Dsp** keep = nullptr)
{
    auto d = std::make_unique<Dsp>();
    d->prepare (SR);
    loadSounds (*d, sounds);
    d->regenerate (seed);
    d->setOutput (sk::OutMode::stereo, 0.0);
    d->setTransport (120.0, 0.0, true);
    Stats st;
    const long n = (long) (seconds * SR);
    double out[8], acc = 0, secAcc = 0, dAcc = 0, prev = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (long i = 0; i < n; ++i)
    {
        if ((i & 511) == 0) d->setParams (v.data());
        double x = 0.0;
        if (input && (i % 24000) < 400) x = std::sin (i * 0.3) * (1.0 - (i % 24000) / 400.0) * 0.8;
        if (perform) x = performance (i);
        d->process (x, x, out);
        dAcc += (out[0] - prev) * (out[0] - prev); prev = out[0];
        for (int c = 0; c < 2; ++c)
        {
            if (! std::isfinite (out[c])) st.bad = true;
            st.peak = std::max (st.peak, std::abs (out[c]));
            acc += out[c] * out[c];
            secAcc += out[c] * out[c];
            st.hash += out[c] * (double) ((i % 97) + 1);
        }
        if ((i + 1) % (long) SR == 0) { st.sec.push_back (10.0 * std::log10 (secAcc / (2.0 * SR) + 1e-20)); secAcc = 0; }
    }
    st.cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / seconds;
    st.rms = 10.0 * std::log10 (acc / (2.0 * n) + 1e-20);
    st.bright = 10.0 * std::log10 (dAcc / (acc / 2.0 + 1e-20) + 1e-20);   // the share of the high end (first difference over level)
    if (keep != nullptr) *keep = d.release();
    return st;
}

static std::vector<float> defaults()
{
    std::vector<float> v (kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
    v[pCeiling] = 0.0f;
    return v;
}

int main()
{
    // each element alone (Endless, Fury 70), against the forged steel of the Shield Wall
    struct Solo { const char* name; std::vector<std::pair<int, float>> set; };
    const std::vector<std::pair<int, float>> none = { { pWall, 0 }, { pArchers, 0 }, { pCavalry, 0 }, { pSiege, 0 }, { pMurmur, 0 }, { pRoar, 0 }, { pDrums, 0 }, { pHorns, 0 },
                                                      { pFlow, 0 }, { pFury, 70 }, { pReverb, 0 } };
    const std::vector<Solo> solos = {
        { "wall (steel)",    { { pWall, 100 } } },
        { "murmur",          { { pMurmur, 100 } } },
        { "roar",            { { pRoar, 100 } } },
        { "drums",           { { pDrums, 100 } } },
        { "horns",           { { pHorns, 100 } } },
        { "archers",         { { pArchers, 100 } } },
        { "cavalry",         { { pCavalry, 100 } } },
        { "siege",           { { pSiege, 100 } } },
    };
    std::printf ("%-18s %8s %8s %6s\n", "solo", "rms dB", "peak", "cpu%");
    for (auto& s : solos)
    {
        auto v = defaults();
        for (auto& p : none) v[(size_t) p.first] = p.second;
        for (auto& p : s.set) v[(size_t) p.first] = p.second;
        auto st = render (v, 30.0);
        std::printf ("%-18s %8.1f %8.3f %6.1f %s\n", s.name, st.rms, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "");
    }

    std::printf ("\n%-26s %6s %8s %8s %6s  per-10s dB (Waves arc)\n", "preset", "flow", "rms dB", "peak", "cpu%");
    for (auto& pr : presets())
    {
        auto v = defaults();
        for (auto& pv : pr.values) v[(size_t) pv.first] = pv.second;
        v[pCeiling] = 0.0f;
        auto st = render (v, 60.0, 7u, true);
        std::printf ("%-26s %6s %8.1f %8.3f %6.1f %s ", pr.name, v[pFlow] > 0.5f ? "waves" : "endls", st.rms, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "");
        for (size_t k = 0; k < st.sec.size(); k += 10) std::printf (" %5.0f", st.sec[k]);
        std::printf ("\n");
    }

    {   // Build From Input: nothing loaded, a performance plays in
        Dsp* d = nullptr;
        auto v = defaults(); v[pArchers] = 80; v[pCavalry] = 60; v[pSiege] = 60;
        const auto st = render (v, 40.0, 5u, false, false, true, &d);
        Dsp::View w; d->fillView (w);
        int built = 0; std::printf ("\nbuild from input (nothing loaded, 40 s of a stand-in performance):\n  ");
        for (int bk = 0; bk < kBanks; ++bk)
        {
            int n = 0; for (int k = 0; k < kBankCount[bk]; ++k) n += w.slotFlag[(size_t) (kBankFirst[bk] + k)] == 2;
            built += n; std::printf ("%s %d/%d  ", kBankNames[bk], n, kBankCount[bk]);
        }
        bool fin = true;
        for (int s = 0; s < kSlots; ++s) if (w.slotFlag[(size_t) s] == 2)
            for (int i = 0; i < (int) d->memMeta()[(size_t) (s * 3)]; ++i) if (! std::isfinite (d->memAudio()[(size_t) s * (size_t) d->memSlotCap() + (size_t) i])) fin = false;
        std::printf ("\n  slots built %d/%d, takes finite %s; render rms %.1f dB peak %.3f cpu %.1f%% %s\n", built, kSlots, fin ? "yes" : "NO", st.rms, st.peak, st.cpu * 100.0, st.bad ? "NaN!" : "ok");
        delete d;
        auto dl = std::make_unique<Dsp>(); dl->prepare (SR); loadSounds (*dl, true); dl->regenerate (5u);
        const auto before = dl->memAudio();
        double out[8];
        for (long i = 0; i < (long) (20 * SR); ++i) { if ((i & 511) == 0) dl->setParams (v.data()); const double in = performance (i); dl->process (in, in, out); }
        bool same = true;
        for (int s = 0; s < kSlots; ++s) { const int L = (int) dl->memMeta()[(size_t) (s * 3)]; for (int i = 200; i < L - 200; ++i) if (std::abs (dl->memAudio()[(size_t) s * (size_t) dl->memSlotCap() + (size_t) i] - before[(size_t) s * (size_t) dl->memSlotCap() + (size_t) i]) > 0.05f) { same = false; break; } }
        std::printf ("  loaded sounds kept (only their ends faded and any DC offset taken off by the sound check): %s\n", same ? "yes" : "NO");
        auto off = v; off[pFromInput] = 0;
        const auto so = render (off, 10.0, 5u, false, false, true);
        std::printf ("  Build From Input off, nothing loaded: peak %.6f %s\n", so.peak, so.peak < 1e-6 ? "(silent)" : "NOT SILENT");
        const auto r1 = render (v, 20.0, 8u, false, false, true), r2 = render (v, 20.0, 8u, false, false, true);
        std::printf ("  same input and seed repeat: %s\n", r1.hash == r2.hash ? "yes" : "NO");
    }
    {
        auto v = defaults();
        const auto e = render (v, 20.0, 5u, false, false);
        std::printf ("\nno sounds loaded: peak %.6f %s\n", e.peak, e.peak < 1e-6 ? "(silent, as it must be)" : "NOT SILENT");
    }
    {   // Variation: at 0 every play of a sound is the same sound, at 100 it is not
        auto lo = defaults(), hi = defaults();
        lo[pVariation] = 0; hi[pVariation] = 100; lo[pPitchSpread] = 0;
        const auto a = render (lo, 15.0, 9u), b = render (hi, 15.0, 9u);
        std::printf ("\nvariation 0: rms %.1f dB, variation 100: rms %.1f dB, differ: %s\n", a.rms, b.rms, a.hash != b.hash ? "yes" : "NO");
    }
    {   // Distance Haze: the same battle, duller and further back as it goes up
        auto v0 = defaults(); v0[pWall] = 100; v0[pWallDist] = 25; v0[pArchers] = 0; v0[pCavalry] = 0; v0[pSiege] = 0; v0[pRoar] = 0; v0[pMurmur] = 0; v0[pDrums] = 0; v0[pHorns] = 0; v0[pReverb] = 0;
        double br[3]; int k = 0;
        for (float hz : { 0.0f, 80.0f, 100.0f }) { auto v1 = v0; v1[pHaze] = hz; const auto r = render (v1, 30.0, 4u); br[k++] = r.bright; std::printf ("haze %3.0f: wall at 25 m, brightness %.1f dB, rms %.1f dB\n", (double) hz, r.bright, r.rms); }
        std::printf ("haze darkens: %s\n", (br[0] > br[1] + 2.0 && br[1] > br[2]) ? "yes" : "NO");
    }
    {   // Murmur: a steady dark bed with every regiment off
        auto v0 = defaults(); v0[pWall] = 0; v0[pArchers] = 0; v0[pCavalry] = 0; v0[pSiege] = 0; v0[pRoar] = 0; v0[pDrums] = 0; v0[pHorns] = 0; v0[pReverb] = 0;
        auto v1 = v0; v1[pMurmur] = 0; auto v2 = v0; v2[pMurmur] = 100;
        const auto a = render (v1, 20.0, 4u), b = render (v2, 20.0, 4u);
        double mn = 1e9; for (size_t q = 5; q < b.sec.size(); ++q) mn = std::min (mn, b.sec[q]);
        std::printf ("murmur 0: %.1f dB, murmur 100: %.1f dB (quietest second after 5 s: %.1f dB: steady)\n", a.rms, b.rms, mn);
    }
    {   // Distant Echo: the scene comes back dark and late; a Haze of 0 and an Echo of 0 is the near, clear battle
        auto v0 = defaults(); v0[pWall] = 100; v0[pWallDist] = 90; v0[pArchers] = 0; v0[pCavalry] = 0; v0[pSiege] = 0; v0[pRoar] = 0; v0[pMurmur] = 0; v0[pDrums] = 0; v0[pHorns] = 0; v0[pReverb] = 0;
        auto e0 = v0, e1 = v0; e0[pEcho] = 0; e1[pEcho] = 100;
        const auto a0 = render (e0, 30.0, 4u), a1 = render (e1, 30.0, 4u);
        std::printf ("echo 0: rms %.1f dB, brightness %.1f dB; echo 100: rms %.1f dB, brightness %.1f dB\n", a0.rms, a0.bright, a1.rms, a1.bright);
        std::printf ("echo adds level and darkens: %s\n", (a1.rms > a0.rms + 0.5 && a1.bright < a0.bright && ! a1.bad) ? "yes" : "NO");
        auto close = v0, far = v0; close[pHaze] = 0; close[pEcho] = 0; far[pHaze] = 100; far[pEcho] = 100;
        const auto c = render (close, 30.0, 4u), f = render (far, 30.0, 4u);
        std::printf ("a wall at 90 m, Haze 0 / Echo 0: brightness %.1f dB;  Haze 100 / Echo 100: %.1f dB (%.1f dB darker)\n", c.bright, f.bright, c.bright - f.bright);
    }
    auto v = defaults();
    const auto a = render (v, 20.0, 11u), b = render (v, 20.0, 11u), c = render (v, 20.0, 12u);
    std::printf ("\nseed repeats: %s, new seed differs: %s\n", a.hash == b.hash ? "yes" : "NO", a.hash != c.hash ? "yes" : "NO");
    for (int m = 1; m <= 3; ++m)
    {
        auto d = std::make_unique<Dsp>();
        d->prepare (SR); loadSounds (*d); d->regenerate (3u); d->setOutput ((sk::OutMode) m, 0.5);
        double out[8]; bool bad = false; double pk = 0;
        for (long i = 0; i < (long) (30 * SR); ++i)
        {
            if ((i & 511) == 0) d->setParams (v.data());
            d->process (0, 0, out);
            for (int ch = 0; ch < 8; ++ch) { if (! std::isfinite (out[ch])) bad = true; pk = std::max (pk, std::abs (out[ch])); }
        }
        std::printf ("out mode %d: peak %.3f %s\n", m, pk, bad ? "NaN!" : "ok");
    }
}
