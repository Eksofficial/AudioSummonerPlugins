// Every creature and sound, from Auto Voice and from grunts: no broken samples, levels, lengths, no holes, seeds repeat, takes differ, cancel.
#include "ono_test.h"
using namespace ono;

static double rmsDb (const std::vector<float>& a) { double s = 1.0e-20; for (float v : a) s += (double) v * v; return 10.0 * std::log10 (s / std::max<size_t> (1, a.size())); }
// average level in 16 bands, their mean taken out: the tone of a take
static std::array<double, 16> tone (const std::vector<float>& a, double sr)
{
    std::array<double, 16> o {};
    double m = 0.0;
    for (int b = 0; b < 16; ++b)
    {
        const double f = 150.0 * std::pow (1.32, b), R = std::exp (-kPiOno * f * 0.3 / sr), c = 2.0 * R * std::cos (2.0 * kPiOno * f / sr);
        double s1 = 0, s2 = 0, e = 1.0e-20;
        for (float x : a) { const double v = x + c * s1 - R * R * s2; s2 = s1; s1 = v; e += v * v; }
        o[(size_t) b] = 10.0 * std::log10 (e) + 20.0 * std::log10 (f); m += o[(size_t) b] / 16.0;
    }
    for (auto& v : o) v -= m;
    return o;
}
static double apart (const std::vector<NewTake>& t, double sr)
{
    double s = 0; int n = 0;
    std::vector<std::array<double, 16>> q;
    for (auto& k : t) q.push_back (tone (k.audio, sr));
    for (size_t i = 0; i < q.size(); ++i) for (size_t j = 0; j < i; ++j) { double d = 0; for (int b = 0; b < 16; ++b) d += (q[i][(size_t) b] - q[j][(size_t) b]) * (q[i][(size_t) b] - q[j][(size_t) b]); s += std::sqrt (d / 16); ++n; }
    return n ? s / n : 0.0;
}

static std::vector<float> eight (double sr)
{
    std::vector<float> x;
    const double hz[8] = { 210, 320, 150, 410, 260, 180, 520, 120 }, len[8] = { 0.4, 0.8, 1.2, 0.3, 0.9, 1.5, 0.6, 1.0 };
    for (int i = 0; i < 8; ++i) { add (x, shout (sr, len[i], hz[i], 0.8, (uint64_t) i + 3)); quiet (x, sr, 0.3); }
    return x;
}

static void check (const std::vector<NewTake>& t, double sr, const Params& p, const char* what)
{
    for (size_t i = 0; i < t.size(); ++i)
    {
        double pk = 0.0, dc = 0.0; bool ok = true;
        for (float v : t[i].audio) { ok = ok && std::isfinite (v); pk = std::max (pk, (double) std::abs (v)); dc += v; }
        const double lv = kSound[p.sound].level;
        CHECK (ok, "%s c%d s%d take %d: broken sample", what, p.creature, p.sound, (int) i);
        CHECK (pk < lv + 0.001 && pk > 0.4 * lv, "%s c%d s%d take %d: peak %.3f, level %.2f", what, p.creature, p.sound, (int) i, pk, lv);
        CHECK (std::abs (dc / std::max<size_t> (1, t[i].audio.size())) < 0.01, "%s c%d s%d: DC", what, p.creature, p.sound);
        CHECK (t[i].seconds > 0.1 && t[i].seconds < 9.7, "%s c%d s%d take %d: %.2f s", what, p.creature, p.sound, (int) i, t[i].seconds);
        CHECK (rmsDb (t[i].audio) > -34.0, "%s c%d s%d take %d: only %.1f dB rms", what, p.creature, p.sound, (int) i, rmsDb (t[i].audio));
        CHECK (std::abs (t[i].audio.front()) < 0.001f && std::abs (t[i].audio.back()) < 0.001f, "%s: starts or ends with a click", what);
        int hole = 0, worst = 0;
        for (float v : t[i].audio) { if (std::abs (v) < 0.0008 * pk) ++hole; else { worst = std::max (worst, hole); hole = 0; } }
        CHECK (worst < 0.13 * sr || p.sound == 5, "%s c%d s%d take %d: a hole of %.0f ms", what, p.creature, p.sound, (int) i, 1000.0 * worst / sr);
    }
}

int main()
{
    std::vector<std::thread> th;
    for (int k = 0; k < 4; ++k)
        th.emplace_back ([k]
        {
            for (int j = k; j < kCreatures * kSounds; j += 4)
            {
                Params p; p.creature = j / kSounds; p.sound = j % kSounds; p.takes = 3;
                const double sr = j % 5 == 0 ? 96000.0 : (j % 3 == 0 ? 44100.0 : 48000.0);
                std::vector<NewTake> t;
                CHECK (renderNewTakes (p, nullptr, 0, sr, 11u + (unsigned) j, t, nullptr) && (int) t.size() == 3, "no takes");
                check (t, sr, p, "auto");
                for (auto& q : t) CHECK (q.grunt == -1, "auto take with a grunt");
                p.source = 1;
                const auto src = eight (sr);
                CHECK (renderNewTakes (p, src.data(), (int) src.size(), sr, 11u + (unsigned) j, t, nullptr), "no takes");
                check (t, sr, p, "grunt");
                for (auto& q : t) CHECK (q.grunt >= 0 && q.grunt < 8, "grunt %d", q.grunt);
            }
        });
    // the ends of every dial, together and alone
    th.emplace_back ([]
    {
        const double sr = 48000.0;
        const auto src = eight (sr);
        for (int j = 0; j < 40; ++j)
        {
            Rng r ((uint64_t) j + 1);
            Params p; p.creature = j % kCreatures; p.sound = (j / 3) % kSounds; p.takes = 1; p.source = j % 2;
            double* d[7] = { &p.size, &p.spread, &p.length, &p.rasp, &p.breath, &p.body, &p.variation };
            for (int q = 0; q < 7; ++q) *d[q] = r.uni() < 0.5 ? 0.0 : 100.0;
            p.pitch = r.uni() < 0.5 ? -12.0 : 12.0;
            std::vector<NewTake> t;
            renderNewTakes (p, src.data(), (int) src.size(), sr, 5u, t, nullptr);
            check (t, sr, p, "ends");
        }
    });
    for (auto& t : th) t.join();

    const double sr = 48000.0;
    Params p; p.creature = 3; p.sound = 1; p.takes = 8; p.source = 1;
    const auto src = eight (sr);
    std::vector<NewTake> a, b, c;
    renderNewTakes (p, src.data(), (int) src.size(), sr, 7u, a, nullptr);
    renderNewTakes (p, src.data(), (int) src.size(), sr, 7u, b, nullptr);
    renderNewTakes (p, src.data(), (int) src.size(), sr, 8u, c, nullptr);
    bool same = true, diff = false;
    for (size_t i = 0; i < 8; ++i) { same = same && a[i].audio == b[i].audio; diff = diff || a[i].audio != c[i].audio; }
    CHECK (same, "a seed does not repeat");
    CHECK (diff, "another seed gives the same takes");
    unsigned used = 0;
    for (auto& t : a) used |= 1u << t.grunt;
    CHECK (used == 0xffu, "eight takes do not use eight grunts (%x)", used);
    p.source = 0;
    renderNewTakes (p, nullptr, 0, sr, 7u, b, nullptr);
    std::vector<Take> old;
    renderTakes (p, nullptr, 0, sr, 7u, old, nullptr);
    std::vector<NewTake> o;
    for (auto& t : old) { NewTake n; static_cast<Take&> (n) = t; o.push_back (n); }
    std::printf ("tone between takes (Orc, Hit): Retro %.1f dB, Auto %.1f dB, eight grunts %.1f dB\n", apart (o, sr), apart (b, sr), apart (a, sr));
    CHECK (apart (b, sr) > 1.5 * apart (o, sr) && apart (a, sr) > 1.5 * apart (o, sr), "the takes are as alike as in Ono 1");

    // cancel stops it; silence and a click are no grunts, and Ono falls back to Auto Voice instead of failing
    std::atomic<bool> stop { true };
    CHECK (! renderNewTakes (p, nullptr, 0, sr, 1u, b, &stop), "cancel is ignored");
    p.source = 1; p.takes = 2;
    std::vector<float> none (48000, 0.0f), click (48000, 0.0f); click[2000] = 0.9f;
    for (auto* x : { &none, &click }) { CHECK (renderNewTakes (p, x->data(), 48000, sr, 1u, b, nullptr) && b[0].grunt == -1, "silence"); check (b, sr, p, "silence"); }
    // a whisper has no pitch to move
    Rng r (4);
    std::vector<float> wh (40000);
    for (size_t i = 0; i < wh.size(); ++i) wh[i] = (float) (0.1 * r.gauss() * std::sin (kPiOno * i / wh.size()));
    CHECK (renderNewTakes (p, wh.data(), (int) wh.size(), sr, 1u, b, nullptr) && b[0].grunt == 0, "whisper"); check (b, sr, p, "whisper");
    // Size does what it says, for a grunt too
    p.takes = 1; p.variation = 0; p.size = 10; renderNewTakes (p, src.data(), (int) src.size(), sr, 3u, a, nullptr); p.size = 90; renderNewTakes (p, src.data(), (int) src.size(), sr, 3u, b, nullptr);
    CHECK (b[0].f0 < 0.8 * a[0].f0, "a bigger creature is not lower: %.0f and %.0f Hz", a[0].f0, b[0].f0);
    return done ("t_takes");
}
