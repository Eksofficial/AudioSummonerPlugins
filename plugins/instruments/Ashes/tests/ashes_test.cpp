// Ashes engine test (offline, no JUCE).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Ashes/Source plugins/instruments/Ashes/tests/ashes_test.cpp -o /tmp/ashes_test
// /tmp/ashes_test [speech.wav outdir [semitones]]   (with a WAV of speech: renders it back through each method for an intelligibility check)

#include "AshesDsp.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace ash;

static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<float> defaults()
{
    std::vector<float> v (kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def;
    return v;
}

struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>();
    std::vector<float> p = defaults();
    double sr;
    explicit Rig (double rate = 48000.0) : sr (rate) { d->prepare (sr); d->regenerate (7); d->setParams (p.data()); }
    void set (int i, float v) { p[(size_t) i] = v; d->setParams (p.data()); }
    void load (int slot, const std::vector<float>& a)
    {
        auto& m = d->memMeta(); auto& au = d->memAudio();
        const int cap = d->memSlotCap();
        const int n = std::min (cap, (int) a.size());
        std::copy (a.begin(), a.begin() + n, au.begin() + (long) slot * cap);
        m[(size_t) (slot * 3)] = (float) n; m[(size_t) (slot * 3 + 1)] = 1.0f; m[(size_t) (slot * 3 + 2)] = 1.0f;
        d->memorySwapped();
        d->finishAnalysis();
    }
    // renders n samples (stereo), calling setParams every 64 like a host
    void run (int n, std::vector<float>& L, std::vector<float>& R)
    {
        double out[8];
        for (int i = 0; i < n; ++i)
        {
            if ((i & 63) == 0) d->setParams (p.data());
            d->process (0, 0, out);
            L.push_back ((float) out[0]); R.push_back ((float) out[1]);
        }
    }
};

static double rms (const std::vector<float>& x, size_t a = 0, size_t b = 0)
{
    if (b == 0 || b > x.size()) b = x.size();
    double e = 0; for (size_t i = a; i < b; ++i) e += (double) x[i] * x[i];
    return b > a ? std::sqrt (e / (double) (b - a)) : 0.0;
}
static bool finite (const std::vector<float>& x) { for (auto v : x) if (! std::isfinite (v)) return false; return true; }

static bool readWav (const std::string& path, std::vector<float>& out, double& rate)
{
    std::ifstream f (path, std::ios::binary); if (! f) return false;
    std::vector<char> b ((std::istreambuf_iterator<char> (f)), {});
    if (b.size() < 44 || std::memcmp (b.data(), "RIFF", 4) != 0) return false;
    size_t p = 12; int ch = 1, bits = 16; rate = 22050;
    while (p + 8 <= b.size())
    {
        const char* id = &b[p]; std::uint32_t sz; std::memcpy (&sz, &b[p + 4], 4);
        if (std::memcmp (id, "fmt ", 4) == 0) { std::uint16_t c, bt; std::uint32_t r; std::memcpy (&c, &b[p + 10], 2); std::memcpy (&r, &b[p + 12], 4); std::memcpy (&bt, &b[p + 22], 2); ch = c; rate = r; bits = bt; }
        if (std::memcmp (id, "data", 4) == 0)
        {
            const size_t n = std::min ((size_t) sz, b.size() - p - 8) / (size_t) (bits / 8) / (size_t) ch;
            if (sz == 0xffffffffu || sz == 0) { }
            out.resize (n);
            for (size_t i = 0; i < n; ++i) { std::int16_t s; std::memcpy (&s, &b[p + 8 + i * (size_t) ch * 2], 2); out[i] = s / 32768.0f; }
            return true;
        }
        p += 8 + sz + (sz & 1);
    }
    return false;
}
static void writeWav (const std::string& path, const std::vector<float>& x, double rate)
{
    std::ofstream f (path, std::ios::binary);
    const std::uint32_t n = (std::uint32_t) x.size(), dataB = n * 2, r = (std::uint32_t) rate, br = r * 2, riff = 36 + dataB, fmtSz = 16;
    const std::uint16_t pcm = 1, ch = 1, ba = 2, bits = 16;
    f.write ("RIFF", 4); f.write ((const char*) &riff, 4); f.write ("WAVEfmt ", 8); f.write ((const char*) &fmtSz, 4);
    f.write ((const char*) &pcm, 2); f.write ((const char*) &ch, 2); f.write ((const char*) &r, 4); f.write ((const char*) &br, 4);
    f.write ((const char*) &ba, 2); f.write ((const char*) &bits, 2); f.write ("data", 4); f.write ((const char*) &dataB, 4);
    for (auto v : x) { const std::int16_t s = (std::int16_t) std::lround (std::clamp (v, -1.0f, 1.0f) * 32767.0f); f.write ((const char*) &s, 2); }
}
// linear resampling is enough for the test's input
static std::vector<float> resample (const std::vector<float>& x, double from, double to)
{
    const size_t n = (size_t) (x.size() * to / from); std::vector<float> y (n);
    for (size_t i = 0; i < n; ++i) { const double s = i * from / to; const size_t k = (size_t) s; const double t = s - k; y[i] = (float) (x[std::min (k, x.size() - 1)] * (1 - t) + x[std::min (k + 1, x.size() - 1)] * t); }
    return y;
}

// the frequency and amplitude of a steady sine in x (a long Hann DFT search around a guess)
static void measureSine (const std::vector<float>& x, size_t a, size_t n, double sr, double guess, double& hz, double& amp)
{
    double best = 0, bf = guess;
    for (double f = guess * 0.97; f <= guess * 1.03; f += guess * 0.00005)
    {
        double re = 0, im = 0, ws = 0;
        for (size_t i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (kTwoPi * i / n); re += x[a + i] * w * std::cos (kTwoPi * f * i / sr); im += x[a + i] * w * std::sin (kTwoPi * f * i / sr); ws += w; }
        const double m = 2.0 * std::sqrt (re * re + im * im) / ws;
        if (m > best) { best = m; bf = f; }
    }
    hz = bf; amp = best;
}

int main (int argc, char** argv)
{
    const double sr = 48000.0;
    std::printf ("Ashes engine test (synthetic signals unless a speech file is given)\n");

    // 1. built-in sounds analysed, every method plays, no NaN, sensible level
    {
        Rig r;
        CHECK (r.d->analysisDone(), "built-ins not analysed at prepare");
        const auto& a = r.d->soundOf (0);
        std::printf ("built-in A: %d frames, root %.1f Hz (made at 146.8)\n", a.frames, a.rootHz);
        CHECK (std::abs (a.rootHz / 146.8 - 1.0) < 0.03, "built-in A root %.1f", a.rootHz);
        for (int m = 0; m < kMethods; ++m)
        {
            Rig q; q.set (pMethod, (float) m); q.set (pEnd, endLoop);
            for (int n : { 48, 55, 60, 64 }) q.d->midiEvent (1, 1, n, 100);
            std::vector<float> L, R; q.run ((int) (sr * 2.0), L, R);
            for (int n : { 48, 55, 60, 64 }) q.d->midiEvent (2, 1, n, 0);
            q.run ((int) (sr * 1.0), L, R);
            const double lv = rms (L, (size_t) (sr * 0.2), (size_t) (sr * 2.0));
            std::printf ("  %-9s chord rms %.3f (%.1f dBFS), tail %.5f\n", kMethodChoices[m], lv, 20 * std::log10 (lv + 1e-12), rms (L, (size_t) (sr * 2.9)));
            CHECK (finite (L) && finite (R), "%s: non-finite", kMethodChoices[m]);
            CHECK (lv > 0.02 && lv < 0.9, "%s: level %.3f", kMethodChoices[m], lv);
            CHECK (rms (L, (size_t) (sr * 2.9)) < 1e-3, "%s: does not stop", kMethodChoices[m]);
        }
    }

    // 1b. 0.2.0: Stretch, Scatter and scrubbing
    {
        auto render = [&] (int method, int param, float val)
        {
            Rig q; q.set (pMethod, (float) method); q.set (pEnd, endLoop); if (param >= 0) q.set (param, val);
            q.d->midiEvent (1, 1, 57, 100);
            std::vector<float> L, R; q.run ((int) (sr * 1.5), L, R);
            return L;
        };
        for (int m : { (int) mGilded, (int) mTapestry })
        {
            const auto base = render (m, -1, 0), same = render (m, pStretch, 0);
            CHECK (base == same, "%s: Stretch 0 changes the sound", kMethodChoices[m]);
            for (int par : { (int) pStretch, (int) pScatter })
                for (float v : { -100.0f, 100.0f })
                {
                    if (par == pScatter && v < 0) continue;
                    const auto x = render (m, par, v);
                    double d = 0; for (size_t i = 0; i < x.size(); ++i) d += std::abs (x[i] - base[i]);
                    const double lv = rms (x, (size_t) (sr * 0.2));
                    CHECK (finite (x) && lv > 0.003 && lv < 1.0, "%s: param %d at %.0f: level %.4f", kMethodChoices[m], par, v, lv);
                    CHECK (d / (double) x.size() > 1e-3, "%s: param %d at %.0f does nothing (%.5f)", kMethodChoices[m], par, v, d / (double) x.size());
                }
        }
        // scrubbing: with the pointer at 90 % the note's position settles there, at 10 % it goes back, and leaving it returns to normal reading
        Rig q; q.set (pSpeed, 100); q.set (pEnd, endLoop); q.d->midiEvent (1, 1, 60, 100);
        std::vector<float> L, R; q.run (4800, L, R);
        q.d->event (Dsp::evScrub, 0.9f, 0, 0); q.run ((int) (sr * 0.3), L, R);
        Dsp::View v; q.d->fillView (v);
        double u1 = 0; for (int i = 0; i < kVoices; ++i) if (v.vOn[(size_t) i]) u1 = v.vPos[(size_t) i];
        q.d->event (Dsp::evScrub, 0.1f, 0, 0); q.run ((int) (sr * 0.3), L, R);
        q.d->fillView (v);
        double u2 = 0; for (int i = 0; i < kVoices; ++i) if (v.vOn[(size_t) i]) u2 = v.vPos[(size_t) i];
        CHECK (std::abs (u1 - 0.9) < 0.02 && std::abs (u2 - 0.1) < 0.02, "scrub: positions %.3f and %.3f", u1, u2);
        q.d->event (Dsp::evScrubOff, 0, 0, 0); q.run ((int) (sr * 0.3), L, R);
        q.d->fillView (v);
        double u3 = 0; for (int i = 0; i < kVoices; ++i) if (v.vOn[(size_t) i]) u3 = v.vPos[(size_t) i];
        CHECK (std::abs (u3 - u2) > 0.01, "scrub: the note does not move on after the pointer leaves");
        CHECK (finite (L) && finite (R), "scrub non-finite");
    }

    // 1d. 0.5.0: Likeness, the level hold, Twins and Comb on the breath and on Voice, the presets
    {
        auto render = [&] (std::vector<std::pair<int, float>> set, const std::vector<float>* snd = nullptr, int note = 57, double secs = 1.5)
        {
            Rig q; if (snd != nullptr) q.load (0, *snd);
            q.set (pEnd, endLoop); for (auto& kv : set) q.set (kv.first, kv.second);
            q.d->midiEvent (1, 1, note, 100);
            std::vector<float> L, R; q.run ((int) (sr * secs), L, R);
            return L;
        };
        auto diff = [] (const std::vector<float>& a, const std::vector<float>& b)
        {
            double e = 0, r = 0; for (size_t i = 4800; i < a.size(); ++i) { e += (a[i] - b[i]) * (double) (a[i] - b[i]); r += (double) b[i] * b[i]; }
            return std::sqrt (e / std::max (1e-20, r));
        };
        auto dB = [] (double x) { return 20.0 * std::log10 (x + 1e-12); };
        for (int m : { (int) mGilded, (int) mTapestry, (int) mVoice })
        {
            const auto b100 = render ({ { pMethod, (float) m }, { pLikeness, 100 } });
            const auto b40 = render ({ { pMethod, (float) m }, { pLikeness, 40 } }), b0 = render ({ { pMethod, (float) m }, { pLikeness, 0 } });
            const double d40 = diff (b40, b100), d0 = diff (b0, b100);
            const double l100 = rms (b100, 4800), l40 = rms (b40, 4800), l0 = rms (b0, 4800);
            std::printf ("Likeness %-9s: away from 100 %% by %.2f at 40, %.2f at 0; level %+.1f / %+.1f dB\n", kMethodChoices[m], d40, d0, dB (l40 / l100), dB (l0 / l100));
            CHECK (finite (b40) && finite (b0), "%s: Likeness non-finite", kMethodChoices[m]);
            CHECK (d40 > 0.1 && d0 > d40, "%s: Likeness barely changes the sound (%.3f, %.3f)", kMethodChoices[m], d40, d0);
            CHECK (std::abs (dB (l40 / l100)) < 3.0 && std::abs (dB (l0 / l100)) < 4.0, "%s: Likeness changes the level", kMethodChoices[m]);
        }
        // the level hold: the carving tools keep the loudness of the sound without them (Gilded, Likeness 100)
        {
            const auto base = render ({ { pLikeness, 100 } });
            for (auto kv : std::vector<std::pair<int, float>> { { pTwins, -100 }, { pTwins, 100 }, { pStretch, 100 }, { pStretch, -100 }, { pPrism, 100 }, { pComb, 100 }, { pFormant, -12 } })
            {
                const auto x = render ({ { pLikeness, 100 }, kv });
                const double d = dB (rms (x, 4800) / rms (base, 4800));
                std::printf ("  level hold: param %d at %.0f -> %+.1f dB\n", kv.first, kv.second, d);
                CHECK (std::abs (d) < 2.0, "level hold: param %d at %.0f is %+.1f dB", kv.first, kv.second, d);
            }
        }
        // Twins and Comb on the breath (Gilded's noise) and on Voice: the even harmonics of the note thinned
        {
            auto power = [&] (const std::vector<float>& x, double f)
            {
                double re = 0, im = 0; const size_t a = 9600, n = 38400;
                for (size_t i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (kTwoPi * i / n); re += x[a + i] * w * std::cos (kTwoPi * f * i / sr); im += x[a + i] * w * std::sin (kTwoPi * f * i / sr); }
                return re * re + im * im;
            };
            auto evenOdd = [&] (const std::vector<float>& x, double f0)
            {
                double e = 0, o = 0; for (int h = 2; h <= 12; ++h) (h % 2 == 0 ? e : o) += power (x, h * f0);
                return 10.0 * std::log10 (e / std::max (1e-30, o));
            };
            sk::Rng rn; rn.seed (3); std::vector<float> noise ((size_t) (sr * 2.0)); for (auto& v : noise) v = (float) (rn.bip() * 0.4);
            const double f0 = sk::inst::noteToHz (60);   // noise has no pitch: Auto Root plays it as middle C
            const auto plain = render ({ { pPartials, 4 } }, &noise, 60, 1.2), thin = render ({ { pPartials, 4 }, { pTwins, -100 } }, &noise, 60, 1.2);
            const double e0 = evenOdd (plain, f0), e1 = evenOdd (thin, f0);
            std::printf ("Twins on the breath: even against odd harmonics %.1f dB, with Twins -100 %.1f dB\n", e0, e1);
            CHECK (e1 < e0 - 10.0, "Twins does not thin the breath (%.1f, %.1f)", e0, e1);
            const auto v0 = render ({ { pMethod, mVoice }, { pCarrier, carBuzz } }, nullptr, 57, 1.2), v1 = render ({ { pMethod, mVoice }, { pCarrier, carBuzz }, { pTwins, -100 } }, nullptr, 57, 1.2);
            const double ve0 = evenOdd (v0, sk::inst::noteToHz (57)), ve1 = evenOdd (v1, sk::inst::noteToHz (57));
            std::printf ("Twins on Voice: even against odd %.1f dB, with Twins -100 %.1f dB; level %+.1f dB\n", ve0, ve1, dB (rms (v1, 4800) / rms (v0, 4800)));
            CHECK (ve1 < ve0 - 10.0, "Twins does not act on Voice (%.1f, %.1f)", ve0, ve1);
        }
        // every preset plays a chord, stays finite and in level; the first preset is the defaults
        {
            CHECK (presets()[0].values.empty(), "the first preset is not the defaults");
            for (const auto& pr : presets())
            {
                Rig q; q.p = sk::presetValues (pr, kParams, kNumParams); q.d->setParams (q.p.data());
                for (int n : { 48, 55, 60 }) q.d->midiEvent (1, 1, n, 100);
                std::vector<float> L, R; q.run ((int) (sr * 1.5), L, R);
                const double lv = rms (L, 4800);
                CHECK (finite (L) && finite (R) && lv > 0.003 && lv < 0.9, "preset %s: level %.4f", pr.name, lv);
            }
        }
    }

    // 2. the same seed renders the same; the parameters at rest leave Gilded as it is
    {
        std::vector<float> a, b, x, y;
        for (int k = 0; k < 2; ++k)
        {
            Rig r; r.set (pChoir, 60); r.set (pMethod, mTapestry);
            r.d->midiEvent (1, 1, 57, 90);
            r.run ((int) sr, k == 0 ? a : b, k == 0 ? x : y);
        }
        CHECK (a == b, "same seed differs");
    }

    // 3. a sine through Gilded comes back at its pitch and level
    {
        Rig r;
        std::vector<float> s ((size_t) (sr * 1.5)); for (size_t i = 0; i < s.size(); ++i) s[i] = (float) (0.5 * std::sin (kTwoPi * 440.0 * i / sr));
        r.load (0, s);
        r.set (pNoise, 0); r.set (pEnd, endHold);
        r.d->midiEvent (1, 1, 69, 127);
        r.set (pVelocity, 0);
        std::vector<float> L, R; r.run ((int) (sr * 1.0), L, R);
        double hz, amp; measureSine (L, (size_t) (sr * 0.3), 16384, sr, 440.0, hz, amp);
        const double cents = 1200 * std::log2 (hz / 440.0), dB = 20 * std::log10 (amp / 0.5);
        std::printf ("sine 440 Hz at 0.5 -> %.2f Hz (%.2f ct), %.2f dB\n", hz, cents, dB);
        CHECK (std::abs (cents) < 3.0, "sine pitch %.2f ct", cents);
        CHECK (std::abs (dB) < 1.0, "sine level %.2f dB", dB);
        // a fifth up plays a fifth up
        r.d->midiEvent (2, 1, 69, 0); r.run ((int) (sr * 0.6), L, R);
        L.clear(); R.clear(); r.d->midiEvent (1, 1, 76, 127); r.run ((int) (sr * 1.0), L, R);
        measureSine (L, (size_t) (sr * 0.3), 16384, sr, 659.26, hz, amp);
        std::printf ("  played at E5 -> %.2f Hz (%.2f ct from 659.26)\n", hz, 1200 * std::log2 (hz / 659.255));
        CHECK (std::abs (1200 * std::log2 (hz / 659.255)) < 3.0, "transposed sine");
    }

    // 4. Freeze: no clicks when it engages mid-note (no sample-to-sample jump beyond what the sound has)
    {
        Rig r; r.set (pEnd, endLoop);
        r.d->midiEvent (1, 1, 62, 100);
        std::vector<float> L, R; r.run ((int) (sr * 0.7), L, R);
        r.set (pFreeze, 1); r.run ((int) (sr * 0.7), L, R);
        double mx = 0; for (size_t i = (size_t) (sr * 0.6); i + 1 < (size_t) (sr * 0.8); ++i) mx = std::max (mx, (double) std::abs (L[i + 1] - L[i]));
        double mx0 = 0; for (size_t i = (size_t) (sr * 0.3); i + 1 < (size_t) (sr * 0.5); ++i) mx0 = std::max (mx0, (double) std::abs (L[i + 1] - L[i]));
        std::printf ("freeze: largest step around it %.4f, before %.4f\n", mx, mx0);
        CHECK (mx < mx0 * 2.0 + 0.01, "freeze click");
    }

    // 5. CPU: 16 notes at once, each method
    for (int m = 0; m < kMethods; ++m)
    {
        Rig r; r.set (pMethod, (float) m); r.set (pEnd, endLoop); r.set (pChoir, 40);
        for (int n = 0; n < kVoices; ++n) r.d->midiEvent (1, 1, 40 + n * 2, 100);
        std::vector<float> L, R; L.reserve ((size_t) sr * 4); R.reserve ((size_t) sr * 4);
        const auto t0 = std::chrono::steady_clock::now();
        r.run ((int) (sr * 3.0), L, R);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU %-9s 16 notes: %.1f %% of one core (3 s in %.3f s)\n", kMethodChoices[m], secs / 3.0 * 100.0, secs);
        CHECK (finite (L), "cpu run non-finite");
    }

    // 6. speech, if given: render it back through each method at its own pitch
    if (argc >= 3)
    {
        std::vector<float> sp; double rate = 0;
        if (! readWav (argv[1], sp, rate)) { std::printf ("cannot read %s\n", argv[1]); return 1; }
        auto s48 = resample (sp, rate, sr);
        writeWav (std::string (argv[2]) + "/orig.wav", s48, sr);
        for (int m = 0; m < kMethods; ++m)
        {
            Rig r; r.load (0, s48);
            const double root = r.d->soundOf (0).rootHz;
            const double nf = 69.0 + 12.0 * std::log2 ((root > 30 ? root : 261.63) / 440.0);
            const int shift = argc >= 4 ? std::atoi (argv[3]) : 0;   // play it this many semitones away (formants kept)
            const int note = (int) std::lround (nf) + shift;
            r.set (pMethod, (float) m); r.set (pFine, (float) ((nf + shift - note) * 100.0)); r.set (pEnd, endHold);
            r.set (pVelocity, 0); r.set (pAttack, 0); r.set (pRelease, 50);
            if (m == mVoice) r.set (pCarrier, carBuzz);
            r.d->midiEvent (1, 1, note, 127);
            std::vector<float> L, R; r.run ((int) s48.size() + 4800, L, R);
            CHECK (finite (L), "speech non-finite");
            writeWav (std::string (argv[2]) + "/" + kMethodChoices[m] + ".wav", L, sr);
            std::printf ("speech through %-9s root %.1f Hz, note %d, rms %.3f (original %.3f)\n", kMethodChoices[m], root, note, rms (L), rms (s48));
        }
    }

    // 1c. 0.3.0: the export path (a fresh engine fed a packed copy of the sounds, the painting and the settings) is finite and follows the painting
    {
        Rig src; std::vector<float> snd; for (int i = 0; i < 24000; ++i) snd.push_back (0.4f * (float) std::sin (i * 0.0613) * (1.0f - i / 24000.0f));
        src.load (0, snd);
        const int cap = src.d->memSlotCap();
        auto render = [&] (const std::string& mask, int nChord)
        {
            auto d = std::make_unique<Dsp>(); d->prepare (48000.0);
            const int len = (int) src.d->memMeta()[0];
            std::copy (src.d->memAudio().begin(), src.d->memAudio().begin() + len, d->memAudio().begin());
            d->memMeta()[0] = (float) len; d->memMeta()[1] = 1.0f; d->memMeta()[2] = 1.0f;
            d->memorySwapped(); d->finishAnalysis(); d->loadExtra (mask); d->regenerate (7); d->setParams (src.p.data());
            for (int k = 0; k < nChord; ++k) d->midiEvent (1, 0, 60 + 4 * k, 100);
            std::vector<float> L; double out[8];
            for (int i = 0; i < 48000; ++i) { if ((i & 63) == 0) d->setParams (src.p.data()); d->process (0, 0, out); L.push_back ((float) out[0]); }
            return L;
        };
        (void) cap;
        std::string clear = "ashes1:", cut = "ashes1:";
        for (size_t i = 0; i < (size_t) (kMaskCols * kB); ++i) { clear += "80"; cut += "00"; }
        auto a = render (clear, 1), b = render (cut, 1), ch = render (clear, 3);
        CHECK (finite (a) && finite (b) && finite (ch), "export render non-finite");
        CHECK (rms (a) > 0.002, "export render silent (%.4f)", rms (a));
        CHECK (rms (b) < rms (a) * 0.5, "export render ignores the painting (%.4f vs %.4f)", rms (b), rms (a));
        CHECK (rms (ch) > rms (a) * 0.8, "export chord thinner than a note");
    }

    std::printf (fails == 0 ? "ALL PASSED\n" : "%d FAILED\n", fails);
    return fails == 0 ? 0 : 1;
}
