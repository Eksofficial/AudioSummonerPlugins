// Offline test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Tongues/Source plugins/cantrips2/Tongues/tests/t_tng.cpp
#include <memory>
#include <cstdio>
#include <chrono>
#include "TonguesVoice.h"

// a made-up "speech": voiced syllables with changing pitch, vowel-like formants, and noisy consonants between
static std::vector<float> speech (double sr, int syl)
{
    std::vector<float> a; ono::Rng r (5);
    double ph = 0;
    for (int s = 0; s < syl; ++s)
    {
        const int cn = (int) (0.07 * sr), vn = (int) (0.16 * sr);
        for (int i = 0; i < cn; ++i) a.push_back ((float) (0.25 * r.gauss() * std::sin (3.14159 * i / cn)));
        const double base = 110 + 25 * std::sin (s * 0.9);
        double y1 = 0, y2 = 0;
        for (int i = 0; i < vn; ++i)
        {
            const double u = (double) i / vn, f0 = base * (1.0 + 0.2 * (u - 0.5));
            ph += f0 / sr; if (ph >= 1.0) ph -= 1.0;
            const double src = (ph < 0.5 ? ph * 4 - 1 : 3 - ph * 4);           // triangle-ish glottal
            const double f = 500 + 300 * std::sin (s * 1.3), w = 2 * 3.14159 * f / sr, rr = 0.97;
            const double y = src * 0.2 + 2 * rr * std::cos (w) * y1 - rr * rr * y2; y2 = y1; y1 = y;
            a.push_back ((float) (y * 0.12 * std::sin (3.14159 * u)));
        }
    }
    return a;
}

int main()
{
    const double sr = 48000;
    auto sp = speech (sr, 9);
    printf ("speech %.2f s\n", sp.size() / sr);
    int bad = 0;
    for (int lang = 0; lang < tng::kLanguages; ++lang)
        for (int cfg = 0; cfg < 3; ++cfg)
        {
            tng::Params p; p.language = lang; p.takes = cfg == 0 ? 6 : 8;
            if (cfg == 1) { p.mumble = 100; p.lilt = 100; p.variety = 0; p.size = 100; p.breath = 100; }
            if (cfg == 2) { p.mumble = 0; p.lilt = 0; p.variety = 100; p.size = 0; p.pitch = 12; p.rasp = 100; }
            std::vector<tng::Take> t1, t2;
            auto t0 = std::chrono::steady_clock::now();
            if (! tng::renderTakes (p, sp.data(), (int) sp.size(), sr, 42, t1, nullptr)) { printf ("%s FAILED\n", tng::kLanguageNames[lang]); ++bad; continue; }
            const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
            tng::renderTakes (p, sp.data(), (int) sp.size(), sr, 42, t2, nullptr);
            bool nan = false, rep = t1.size() == t2.size(); double mnr = 9, mxr = 0, pkmax = 0;
            for (size_t k = 0; k < t1.size(); ++k)
            {
                double s = 0, pk = 0;
                for (size_t i = 0; i < t1[k].audio.size(); ++i) { const float v = t1[k].audio[i]; if (! std::isfinite (v)) nan = true; s += v * v; pk = std::max (pk, (double) std::abs (v)); }
                const double rms = std::sqrt (s / t1[k].audio.size());
                mnr = std::min (mnr, rms); mxr = std::max (mxr, rms); pkmax = std::max (pkmax, pk);
                if (rep && t1[k].audio != t2[k].audio) rep = false;
            }
            // how different are two takes (normalised difference)
            double diff = 0;
            if (t1.size() > 1) { size_t n = std::min (t1[0].audio.size(), t1[1].audio.size()); double d = 0, e = 0; for (size_t i = 0; i < n; ++i) { d += std::pow (t1[0].audio[i] - t1[1].audio[i], 2.0); e += std::pow (t1[0].audio[i], 2.0); } diff = d / std::max (1e-9, e); }
            printf ("%-9s cfg%d takes=%zu syl=%d len=%.2fs rms %.3f..%.3f pk<=%.2f  take0-vs-1 diff %.2f  %5.0f ms  %s %s\n", tng::kLanguageNames[lang], cfg, t1.size(), t1[0].syllables, t1[0].seconds, mnr, mxr, pkmax, diff, ms, nan ? "NAN" : "ok", rep ? "repeats" : "NO-REPEAT");
            if (nan || ! rep) ++bad;
        }
    printf (bad ? "FAIL\n" : "all ok\n");
    return bad;
}
