// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Congregation/Source plugins/cantrips2/Congregation/tests/t_cng.cpp
// With -DCNG_CHECKSUM it only prints a checksum of the invented voices (to compare an old engine with a new one).
#include <memory>
#include <cstring>
#include <cstdio>
#include <chrono>
#include <vector>
#include "CongregationDsp.h"

static const double sr = 48000;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)

static std::vector<float> defaults()
{
    std::vector<float> p ((size_t) cng::kNumParams);
    for (int i = 0; i < cng::kNumParams; ++i) p[(size_t) i] = cng::kParams[i].def;
    return p;
}
static std::unique_ptr<cng::Dsp> make (const std::vector<float>& p, sk::OutMode m = sk::OutMode::stereo, unsigned seed = 1u)
{
    auto d = std::make_unique<cng::Dsp>(); d->prepare (sr); d->regenerate (seed); d->setOutput (m, 0); d->setParams (p.data()); return d;
}
struct Out { std::vector<double> L, R; double peak = 0; bool bad = false; };
static Out run (cng::Dsp& d, int n, int ch = 2)
{
    Out o; o.L.resize ((size_t) n); o.R.resize ((size_t) n); double b[8];
    for (int i = 0; i < n; ++i)
    {
        d.process (0.0, 0.0, b);
        o.L[(size_t) i] = b[0]; o.R[(size_t) i] = b[1];
        for (int c = 0; c < ch; ++c) { if (! std::isfinite (b[c])) o.bad = true; o.peak = std::max (o.peak, std::abs (b[c])); }
    }
    return o;
}
static double rms (const std::vector<double>& v, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += v[(size_t) i] * v[(size_t) i]; return std::sqrt (s / std::max (1, b - a)); }

#ifdef CNG_CHECKSUM
int main()
{
    unsigned long long h = 1469598103934665603ull;
    for (int variant = 0; variant < 4; ++variant)
    {
        auto p = defaults();
        if (variant == 1) { p[cng::pFervour] = 100; p[cng::pFaithful] = 32; p[cng::pDiscord] = 80; }
        if (variant == 2) { p[cng::pFervour] = 10; p[cng::pFaithful] = 5; p[cng::pScale] = 3; }
        if (variant == 3) { p[cng::pFervour] = 60; p[cng::pDistance] = 90; p[cng::pReact] = 0; }
        auto d = make (p, variant == 3 ? sk::OutMode::surround71 : sk::OutMode::stereo, 7u + variant);
        double b[8];
        for (int i = 0; i < 10 * 48000; ++i)
        {
            d->process (0.0, 0.0, b);
            for (int c = 0; c < 8; ++c) { float f = (float) b[c]; unsigned u; memcpy (&u, &f, 4); h = (h ^ u) * 1099511628211ull; }
        }
    }
    printf ("checksum %llx\n", h);
}
#else
// a made-up voice: a vowel-ish harmonic tone at f0 with a little vibrato, a breath before and after
static void voiceSample (std::vector<float>& a, double f0, double secs)
{
    const int n = (int) (secs * sr); a.assign ((size_t) n, 0.0f); sk::Rng r; r.seed (9);
    double ph = 0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        const double env = std::min (1.0, t / 0.3) * std::min (1.0, (secs - t) / 0.3);
        const double f = f0 * (1.0 + 0.012 * std::sin (6.2831853 * 5.2 * t));
        ph += f / sr; ph -= std::floor (ph);
        double v = 0;
        for (int h = 1; h < 24; ++h) { const double fh = f * h; const double formant = std::exp (-std::pow ((fh - 700.0) / 300.0, 2.0)) + 0.6 * std::exp (-std::pow ((fh - 1200.0) / 300.0, 2.0)); v += formant * std::sin (6.2831853 * ph * h) / h; }
        a[(size_t) i] = (float) ((v * 0.7 + r.bip() * 0.01) * env);
    }
}
static void giveVoice (cng::Dsp& d, const std::vector<float>& a)
{
    std::vector<float> meta { (float) sr, 1.0f, (float) a.size(), 0.5f, 1.0f };
    d.setVoice (a, meta);
}
static double yinPitch (const std::vector<double>& x, int from, int len)
{
    sk::Yin y; y.prepare (sr); for (int i = 0; i < len; ++i) y.push (x[(size_t) (from + i)]);
    return y.voiced ? y.f0 : 0.0;
}

int main()
{
    // 1. the invented voices still work in every preset and mode, with no voice loaded
    for (auto mode : { sk::OutMode::stereo, sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 })
        for (auto& pr : cng::presets())
        {
            auto p = sk::presetValues (pr, cng::kParams, cng::kNumParams);
            auto d = make (p, mode); auto o = run (*d, 6 * 48000, mode == sk::OutMode::stereo || mode == sk::OutMode::binaural ? 2 : 6);
            CHECK (! o.bad && o.peak < 1.0, "%s: bad or hot (%.3f)", pr.name, o.peak);
        }
    // 2. analysis finds the voice and its pitch, and builds a loop
    std::vector<float> voice;
    voiceSample (voice, 180.0, 4.0);
    {
        auto d = make (defaults()); giveVoice (*d, voice); cng::Dsp::View v; d->fillView (v);
        printf ("analysis: ready %d, pitch %.1f Hz (180), loop %.2f s\n", v.voiceReady, v.voiceHz, v.voiceSec);
        CHECK (v.voiceReady && ! v.analysing, "voice not ready");
        CHECK (std::abs (v.voiceHz - 180.0) < 6.0, "voice pitch %.1f", v.voiceHz);
        CHECK (v.voiceSec > 0.3 && v.voiceSec < 0.8, "loop length %.2f", v.voiceSec);
    }
    // 3. the incremental analysis finishes by itself while it plays
    {
        auto d = make (defaults()); std::vector<float> meta { (float) sr, 1.0f, (float) voice.size(), 0.5f, 1.0f };
        auto& a = d->memAudio(); auto& m = d->memMeta(); for (size_t i = 0; i < voice.size(); ++i) a[i] = voice[i];
        m[0] = (float) voice.size(); m[1] = 0.5f; m[2] = 1.0f; d->memorySwapped();
        cng::Dsp::View v; d->fillView (v); CHECK (v.analysing, "should be analysing");
        run (*d, 3 * 48000); d->fillView (v);
        printf ("incremental analysis: ready %d after 3 s\n", v.voiceReady);
        CHECK (v.voiceReady && ! v.analysing, "incremental analysis did not finish");
    }
    // 4. a lone chanter sings the voice on a note of the scale
    {
        auto p = defaults(); p[cng::pFaithful] = 1; p[cng::pFervour] = 100; p[cng::pDiscord] = 0; p[cng::pDistance] = 0; p[cng::pSwell] = 0; p[cng::pDry] = 0; p[cng::pScale] = 0; p[cng::pKey] = 2;
        double bad = 0; int checked = 0;
        for (unsigned seed = 1; seed <= 8; ++seed)
        {
            auto d = make (p, sk::OutMode::stereo, seed); giveVoice (*d, voice); auto o = run (*d, 6 * 48000);
            const double f = yinPitch (o.L, 4 * 48000, 24000);
            if (f <= 0.0) continue;
            const double st = 12.0 * std::log2 (f / 73.416);                // semitones above D
            double pc = std::fmod (st, 12.0); if (pc < 0) pc += 12.0;
            const double off = std::min ({ std::abs (pc - 0.0), std::abs (pc - 7.0), std::abs (pc - 12.0) });
            printf ("  seed %u: %.1f Hz = %.2f semitones above D (pitch class %.2f)\n", seed, f, st, pc);
            ++checked; if (off > 0.6) ++bad;
        }
        CHECK (checked >= 5 && bad == 0, "pitch classes off the scale: %.0f of %d", bad, checked);
    }
    // 5. levels: the voice choir is about as loud as the invented one, never hot; seeds repeat; Your Voice 0 is the invented choir
    {
        auto p = defaults(); p[cng::pFervour] = 100; p[cng::pFaithful] = 16; p[cng::pDry] = 0;
        p[cng::pVoice] = 0; auto a = make (p); giveVoice (*a, voice); auto oa = run (*a, 10 * 48000);
        p[cng::pVoice] = 100; auto b = make (p); giveVoice (*b, voice); auto ob = run (*b, 10 * 48000);
        auto b2 = make (p); giveVoice (*b2, voice); auto ob2 = run (*b2, 10 * 48000);
        auto c = make (p); auto oc = run (*c, 10 * 48000);   // no voice loaded
        const double ra = rms (oa.L, 5 * 48000, 10 * 48000), rb = rms (ob.L, 5 * 48000, 10 * 48000);
        printf ("level: invented %.4f, your voice %.4f (%.1f dB), peaks %.3f / %.3f\n", ra, rb, 20 * std::log10 (rb / ra), oa.peak, ob.peak);
        CHECK (std::abs (20 * std::log10 (rb / ra)) < 6.0, "level differs by %.1f dB", 20 * std::log10 (rb / ra));
        CHECK (! ob.bad && ob.peak < 1.0, "voice choir hot");
        CHECK (ob.L == ob2.L && ob.R == ob2.R, "seed does not repeat with a voice");
        CHECK (oa.L == oc.L, "Your Voice 0 is not the invented choir");
        CHECK (ob.L != oa.L, "the voice makes no difference");
    }
    // 6. other modes with a voice, a hard tail, a silent sample
    {
        for (auto mode : { sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 })
        {
            auto p = defaults(); p[cng::pFaithful] = 32; p[cng::pFervour] = 100; auto d = make (p, mode); giveVoice (*d, voice);
            auto o = run (*d, 6 * 48000, mode == sk::OutMode::binaural ? 2 : 6); CHECK (! o.bad && o.peak < 1.0, "mode %d with a voice", (int) mode);
        }
        std::vector<float> quiet ((size_t) (2 * sr), 0.0f);
        auto d = make (defaults()); giveVoice (*d, quiet); cng::Dsp::View v; d->fillView (v); auto o = run (*d, 48000);
        CHECK (! v.voiceReady && ! o.bad, "a silent sample should not make a voice");
        std::vector<float> tiny (200, 0.1f); auto e = make (defaults()); giveVoice (*e, tiny); auto oe = run (*e, 48000); CHECK (! oe.bad, "tiny sample");
        std::vector<float> noise ((size_t) (3 * sr)); sk::Rng r; r.seed (4); for (auto& x : noise) x = (float) (r.bip() * 0.3);
        auto f = make (defaults()); giveVoice (*f, noise); f->fillView (v); auto of = run (*f, 4 * 48000);
        printf ("unvoiced noise as a voice: ready %d, pitch %.1f\n", v.voiceReady, v.voiceHz);
        CHECK (! of.bad && of.peak < 1.0, "noise as a voice");
    }
    // 7. CPU
    {
        auto p = defaults(); p[cng::pFaithful] = 32; p[cng::pFervour] = 100;
        auto d = make (p, sk::OutMode::surround71); giveVoice (*d, voice);
        const auto t0 = std::chrono::steady_clock::now();
        auto o = run (*d, 10 * 48000, 6);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        printf ("CPU 7.1, 32 faithful with your voice: %.2f %% of real time\n", s / 10.0 * 100.0);
        auto e = make (p, sk::OutMode::surround71);
        const auto t1 = std::chrono::steady_clock::now();
        run (*e, 10 * 48000, 6);
        printf ("CPU 7.1, 32 faithful, invented voices only: %.2f %%\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count() / 10.0 * 100.0);
    }
    printf (fails ? "FAILED (%d)\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
#endif
