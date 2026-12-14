// Offline checks: ARM INPUT over silence and noise floors, a block without the memory lock, loop files.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/GoblinGate/Source plugins/cantrips/GoblinGate/tests/t_capture.cpp
// Extra checks for the Goblin Gate fixes (old vs new: compile against either header)
#define private public
#include "GoblinGateDsp.h"
#undef private
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>
using namespace ggt;
static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }
static std::vector<float> preset (int k) { auto v = defaults(); for (auto& pv : presets()[(size_t) k].values) v[(size_t) pv.first] = pv.second; return v; }
static unsigned long long fnv (const float* a, size_t n) { unsigned long long h = 1469598103934665603ull; for (size_t i = 0; i < n; ++i) { unsigned u; std::memcpy (&u, &a[i], 4); h ^= u; h *= 1099511628211ull; } return h; }
// a capture scenario: floor (dB, -999 = digital silence), a sound kind; prints what was kept (bit hash)
static void scenario (const char* name, double floorDb, int kind, double sr = 48000.0)
{
    auto d = std::make_unique<Dsp>(); d->prepare (sr); auto v = defaults(); d->setParams (v.data());
    d->command (cmdArm);
    sk::Rng r; r.seed (5); const double fl = floorDb < -900 ? 0.0 : std::pow (10.0, floorDb / 20.0);
    double out[8];
    for (long i = 0; i < (long) (12 * sr); ++i)
    {
        const double t = i / sr - 1.0;
        double x = fl * r.bip() * 1.7, y = x;
        if (kind == 0 && t >= 0 && t < 0.4) { x += 0.5 * std::sin (6.2831853 * 300 * t) * std::exp (-t * 8.0); y = x; }                 // a hit
        if (kind == 1 && t >= 0 && t < 2.0) { const double e = std::min (1.0, t / 1.5); x += 0.3 * e * std::sin (6.2831853 * 220 * t); y += 0.25 * e * std::sin (6.2831853 * 330 * t); }   // a slow swell
        if (kind == 2 && t >= 0 && t < 1.5) { const double e = 0.2 * (0.5 + 0.5 * std::sin (6.2831853 * 4 * t)); x += e * r.bip(); y += e * r.bip(); }   // a breathy word
        if (kind == 3 && t >= 0 && t < 0.3) { x += 0.004 * std::sin (6.2831853 * 1000 * t); y = x; }   // a very quiet blip
        d->process (x, y, out);
    }
    const int n = (int) d->mMeta[0];
    std::printf ("%-34s captures %d recording %d kept %6d samples (%.3f s) hash %016llx\n", name, d->captures, (int) d->recording, n, n / sr,
                 n > 0 ? fnv (d->mAudio.data(), (size_t) n) ^ fnv (d->mAudio.data() + d->cap, (size_t) n) : 0ull);
}
int main (int argc, char** argv)
{
    const char* only = argc > 1 ? argv[1] : "";
    auto want = [&] (const char* n) { return *only == 0 || std::strcmp (only, n) == 0; };
    if (want ("same"))
    {
        const char* kinds[] = { "hit", "swell", "word", "quiet blip" };
        for (double fdb : { -999.0, -120.0, -90.0, -80.0, -75.0, -66.0, -60.0, -50.0, -40.0 })
            for (int k = 0; k < 4; ++k) { char nm[64]; std::snprintf (nm, sizeof nm, "floor %5.0f dB, %s", fdb, kinds[k]); scenario (nm, fdb, k); }
        scenario ("silence, hit, 96 kHz", -999.0, 0, 96000.0);
    }
    if (want ("late"))
    {   // 1.12.0: armed over a noise floor with nothing above it for 6 s, then a hit: the hit is kept (the floor alone no longer ends the take)
        for (double fdb : { -50.0, -40.0 })
        {
            const double sr = 48000.0;
            auto d = std::make_unique<Dsp>(); d->prepare (sr); auto v = defaults(); d->setParams (v.data());
            d->command (cmdArm);
            sk::Rng r; r.seed (5); const double fl = std::pow (10.0, fdb / 20.0); double out[8];
            for (long i = 0; i < (long) (12 * sr); ++i)
            {
                const double t = i / sr - 6.0;
                double x = fl * r.bip() * 1.7;
                if (t >= 0 && t < 0.4) x += 0.5 * std::sin (6.2831853 * 300 * t) * std::exp (-t * 8.0);
                d->process (x, x, out);
            }
            const int n = (int) d->mMeta[0];
            float pk = 0; for (int i = 0; i < n; ++i) pk = std::max (pk, std::abs (d->mAudio[(size_t) i]));
            std::printf ("floor %3.0f dB, 6 s of floor then a hit: captures %d recording %d kept %.3f s peak %.2f %s\n", fdb, d->captures, (int) d->recording,
                         n / sr, pk, d->captures == 1 && pk > 0.4 && n / sr < 1.0 ? "ok" : "FAIL");
        }
    }
    if (want ("lock2"))
    {   // a 1 s tone with one block without the lock 0.5 s in, against the same with none
        for (int miss : { 0, 1 })
        {
            const double sr = 48000.0;
            auto d = std::make_unique<Dsp>(); d->prepare (sr); auto v = defaults(); d->setParams (v.data());
            for (int i = 0; i < 48000; ++i) d->mAudio[(size_t) i] = d->mAudio[(size_t) (d->cap + i)] = 0.457f;
            d->mMeta = { 48000, 0.457f, 1, 48000, 0.457f, 1 };
            d->command (cmdArm);
            double out[8]; float midSeen = -1; float midLen = -1;
            for (long i = 0; i < (long) (4 * sr); ++i)
            {
                if (i % 512 == 0) d->setCaptureAllowed (! (miss && i >= 24576 && i < 24576 + 512));
                const double x = i < 48000 ? 0.4 * std::sin (6.2831853 * 1000.0 * i / sr) : 0.0;
                d->process (x, x, out);
                if (i == 24576 + 100) { midLen = d->mMeta[0]; midSeen = d->mAudio[2000]; }   // what a save in that block would store
            }
            std::printf ("%s: captures %d recording %d len %.0f hash %016llx; during the missed block a save would store length %.0f (sample 2000 = %.3f, new take)\n",
                         miss ? "one block without the lock" : "no miss                  ", d->captures, (int) d->recording, d->mMeta[0],
                         fnv (d->mAudio.data(), (size_t) d->mMeta[0]), midLen, midSeen);
        }
    }
    if (want ("loop2"))
    {   // the loop file: where is the tape when it ends (should be one turn exactly)
        std::atomic<bool> cancel { false };
        for (int k : { 0, 10, 12, 14, 16 })
        {
            const double sr = 48000.0;
            auto v = preset (k); v[pLoop] = 1;
            std::vector<float> L (96000), R (96000), a, m, oL, oR;
            for (int i = 0; i < 96000; ++i) { L[i] = (float) (0.5 * std::sin (6.2831853 * 220.0 * i / sr)); R[i] = L[i]; }
            a = L; a.insert (a.end(), R.begin(), R.end()); m = { (float) sr, 2, 96000, 1, 1, 96000, 1, 1 };
            renderTape (a, m, v, 7u, sr, cancel, oL, oR);
            // replay the tape for the same number of samples
            TapeSettings s = TapeSettings::from (v.data()); s.ramp &= ~1;
            TapeVoice tv; tv.start (L.data(), R.data(), 96000, sr, s, 7u);
            double o1, o2; for (size_t n = 0; n < oL.size(); ++n) tv.next (o1, o2);
            double err = tv.pos; if (err > 48000) err -= 96000;
            std::printf ("loop file %-22s %zu samples: the tape is %+.2f samples (%+.3f ms) from the loop point at its end\n", presets()[(size_t) k].name, oL.size(), err, err / sr * 1000);
        }
    }
    if (want ("windown"))
    {   // loop + Tape Stop: stopping the audition winds it down over Ramp Time
        const double sr = 48000.0;
        std::vector<float> L (96000), R (96000);
        for (int i = 0; i < 96000; ++i) L[i] = R[i] = (float) (0.5 * std::sin (6.2831853 * 220.0 * i / sr));
        for (int ramp : { 0, 2 })
        {
            auto d = std::make_unique<Dsp>(); d->prepare (sr);
            auto& ma = d->memAudio(); for (int i = 0; i < 96000; ++i) { ma[(size_t) i] = L[i]; ma[(size_t) (d->cap + i)] = R[i]; }
            d->mMeta = { 96000, 0.5f, 1, 96000, 0.5f, 1 }; d->memorySwapped();
            auto v = defaults(); v[pLoop] = 1; v[pRamp] = (float) ramp; v[pRampTime] = 1.0f; v[pSpeed] = 0; v[pDry] = 0; d->setParams (v.data());
            d->command (cmdPlay);
            double out[8]; long stopAt = (long) (3 * sr), endAt = -1;
            for (long i = 0; i < (long) (6 * sr); ++i) { if (i == stopAt) d->command (cmdPlay); d->process (0, 0, out); if (i > stopAt && endAt < 0 && ! d->playing) endAt = i; }
            std::printf ("loop, ramp %d, stopped at 3 s: it ends %.3f s later\n", ramp, (endAt - stopAt) / sr);
        }
    }
    return 0;
}
