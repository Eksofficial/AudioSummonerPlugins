// Warband 2.3.0: the muster roll's engine side: a take is recorded before the Pre EQ, a take can be ended by hand, and the
// fast sample-rate conversion is the same filter as the general one (offline, no JUCE).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I Common/Source -I plugins/standalones/Warband/Source plugins/standalones/Warband/tests/t_roll.cpp
#include "WarbandDsp.h"
#include "WarbandParams.h"
#include <chrono>
#include <cstdio>
#include <memory>
using namespace wb;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::unique_ptr<WarbandDsp> make (float preLow)
{
    auto d = std::make_unique<WarbandDsp>();
    d->prepare (48000.0); d->regenerate (1u);
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
    v[pSize] = 1.0f; d->setParams (v);
    const float pre[3] = { preLow, 0.0f, 0.0f }, post[3] = {};
    d->setTone (pre, post, 0.0, 0.0f);
    return d;
}
static double inAt (int i) { return i < 9600 ? 0.0 : 0.2 * std::sin (2.0 * 3.14159265358979 * 100.0 * (i - 9600) / 48000.0); }

int main()
{
    // the take is the voice as it came in, with a strong Pre EQ on or off
    for (float eq : { 0.0f, 12.0f })
    {
        auto d = make (eq); d->armEnlist(); double out[sk::MaxOut];
        const int N = 9600 + 48000 + 24000;
        for (int i = 0; i < N; ++i) { const double x = i < 57600 ? inAt (i) : 0.0; d->process (x, x, out); }
        std::vector<float> t; const bool ok = d->takeEnlist (t);
        double pk = 0.0; for (float s : t) pk = std::max (pk, (double) std::abs (s));
        CHECK (ok && std::abs (pk - 0.2) < 0.002, "Pre EQ %+.0f dB: take peak %.4f, expected 0.2", eq, pk);
        CHECK (t.size() > 48000 && t.size() < 48000 + 28800, "take length %zu", t.size());
        // it starts with up to 40 ms before the first sound, in order (no jump inside)
        double jump = 0.0; for (size_t i = 1; i < t.size(); ++i) jump = std::max (jump, (double) std::abs (t[i] - t[i - 1]));
        CHECK (jump < 0.01, "a jump of %.4f inside the take", jump);
    }
    // ended by hand: while audio runs, and after it has stopped
    for (bool stopped : { false, true })
        for (int len : { 2400, 24000 })
        {
            auto d = make (0.0f); d->armEnlist(); double out[sk::MaxOut];
            for (int i = 0; i < 9600 + len; ++i) d->process (inAt (i), inAt (i), out);
            CHECK (d->enlistState() == 2, "recording");
            d->finishEnlist (stopped);
            if (! stopped) d->process (0.0, 0.0, out);
            CHECK (d->enlistState() == (len > 9600 ? 3 : 0), "ended by hand (%s, %d samples): state %d", stopped ? "stopped" : "running", len, d->enlistState());
        }
    // the fast conversion against the general one (a rate that is not a whole number takes the general path)
    for (auto pr : { std::pair<double, double> { 44100, 48000 }, { 96000, 48000 }, { 48000, 44100 }, { 88200, 48000 }, { 48000, 192000 } })
    {
        RecruitSound s; s.rate = pr.first; s.data.resize ((size_t) (0.5 * pr.first));
        unsigned r = 7; for (auto& x : s.data) { r = r * 1664525u + 1013904223u; x = (float) ((r >> 8) / 16777216.0 - 0.5); }
        const auto fast = resampleRecruit (s, pr.second);
        auto q = s; q.rate = pr.first + 1.0e-6;
        const auto slow = resampleRecruit (q, pr.second + 1.0e-6 * pr.second / pr.first);
        double e = 0.0; const size_t n = std::min (fast.data.size(), slow.data.size());
        for (size_t i = 0; i < n; ++i) e = std::max (e, (double) std::abs (fast.data[i] - slow.data[i]));
        CHECK (n + 1 >= fast.data.size() && e < 2.0e-5, "%.0f to %.0f: largest difference %.2e", pr.first, pr.second, e);
    }
    {
        RecruitSound s; s.rate = 44100; s.data.assign (30 * 44100, 0.1f);
        const auto t0 = std::chrono::steady_clock::now(); const auto o = resampleRecruit (s, 48000.0);
        std::printf ("30 s from 44.1 to 48 kHz: %.0f ms\n", std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count());
        CHECK (std::abs (o.data[700000] - 0.1f) < 1.0e-5f, "level kept");
    }
    // 2.4.0: eight recruits at 50 %: every one has soldiers; a first whisper brings a handful; a short line lasts a long phrase
    {
        auto d = make (0.0f); d->regenerate (3u);
        float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        v[pSize] = 24.0f; d->setParams (v);
        RecruitBank bank; for (auto& s : bank.slot) { s.rate = 48000; s.data.resize (24000); for (int i = 0; i < 24000; ++i) s.data[(size_t) i] = (float) (0.2 * std::sin (0.03 * i)); }
        bank.makeRings (d->ringSize()); d->setRecruitMix (0.5, false); d->setRecruits (&bank);
        double out[sk::MaxOut]; double early = 0.0, late = 0.0;
        for (int i = 0; i < 9600 + 48000 * 4; ++i) { const double x = inAt (i); d->process (x, x, out); if (i > 19200 && i < 28800) early += out[0] * out[0]; if (i > 9600 + 48000 * 3 && i < 19200 + 48000 * 3) late += out[0] * out[0]; }
        std::array<WarbandDsp::VoiceView, WarbandDsp::NV> vw; d->fillView (vw);
        int have[kMaxRecruits] = {}; for (int i = 0; i < 24; ++i) if (vw[(size_t) i].src >= 0) ++have[vw[(size_t) i].src];
        int n = 0; for (int h : have) n += h > 0; CHECK (n == 8, "%d of 8 recruits have soldiers", n);
        d->setRecruitMix (1.0, false); early = late = 0.0;
        for (int i = 0; i < 48000; ++i) d->process (0, 0, out);
        for (int i = 0; i < 48000 * 4; ++i) { const double x = 0.2 * std::sin (0.013 * i); d->process (x, x, out); if (i > 12000 && i < 24000) early += out[0] * out[0]; if (i > 156000 && i < 168000) late += out[0] * out[0]; }
        CHECK (late > early * 0.2, "a 0.5 s line under a 4 s phrase: %.1f dB after 3 s", 10.0 * std::log10 (late / early));
    }
    for (double amp : { 0.0126, 0.2 })
    {
        auto d = make (0.0f); float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        v[pSize] = 64.0f; d->setParams (v); d->setRally (1.0); double out[sk::MaxOut];
        for (int i = 0; i < 48000 * 2; ++i) { const double x = amp * std::sin (0.013 * i); d->process (x, x, out); }
        CHECK (amp < 0.1 ? d->liveVoices() < 25 : d->liveVoices() > 50, "Rally: %d voices at %.0f dB", d->liveVoices(), 20.0 * std::log10 (amp));
    }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails != 0;
}
