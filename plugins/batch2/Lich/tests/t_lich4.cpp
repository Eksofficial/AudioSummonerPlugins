// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch2/Lich/Source plugins/batch2/Lich/tests/t_lich4.cpp -o t && ./t
// Lich 4 on a made-up voice (a pulse train through moving resonances, with S sounds and pauses). It cannot show that a real voice sounds
// right: that was measured on recordings, see docs/LICH.md.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include "LichRender.h"

static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; const bool ok_ = (c); if (! ok_) ++fails; printf (ok_ ? "  ok    " : "  FAIL  "); printf (__VA_ARGS__); printf ("\n"); } while (0)
using V = std::vector<float>;
using namespace lch;

static V defaults() { V p; for (auto& i : kParams) p.push_back (i.def); return p; }
static V preset (const char* n) { for (auto& q : presets()) if (! strcmp (q.name, n)) return sk::presetValues (q, kParams, kNumParams); printf ("no preset %s\n", n); exit (2); }
static double db (double x) { return 20.0 * std::log10 (x + 1.0e-12); }

static V voice (double sr, double secs, double f0 = 120.0, double level = 0.2)
{
    V x ((size_t) (sr * secs));
    struct R { double a = 0, b = 0, c = 0, y1 = 0, y2 = 0; void set (double sr, double f, double bw) { const double r = std::exp (-M_PI * bw / sr); a = 2 * r * std::cos (2 * M_PI * f / sr); b = -r * r; c = 1 - r; } double p (double v) { const double y = c * v + a * y1 + b * y2; y2 = y1; y1 = y; return y; } } r[3];
    sk::Rng g; g.seed (5);
    double ph = 0, lp = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = i / sr, u = std::fmod (t, 1.0);
        const bool vow = u > 0.1 && u < 0.6, ess = u >= 0.6 && u < 0.72;
        if (i % 64 == 0) { r[0].set (sr, 500 + 220 * std::sin (t * 7), 90); r[1].set (sr, 1500 + 500 * std::sin (t * 5), 120); r[2].set (sr, 2600, 160); }
        ph += f0 * (1 + 0.1 * std::sin (t * 4)) / sr; if (ph >= 1) ph -= 1;
        lp += ((ph < 0.6 ? ph / 0.6 : 1 - (ph - 0.6) / 0.4) * 2 - 1 - lp) * std::min (1.0, 12000.0 / sr);
        const double e = vow ? std::sin (M_PI * (u - 0.1) / 0.5) : 0.0, s = lp * e;
        x[i] = (float) (level * (4 * (r[0].p (s) + r[1].p (s) + 0.6 * r[2].p (s)) + (ess ? 0.25 * g.bip() * std::sin (M_PI * (u - 0.6) / 0.12) : 0.0)) + 1.0e-4 * g.bip());
    }
    return x;
}

struct Run
{
    V L; double peak = 0, rms = 0; bool finite = true, extra = false; double secs = 0; std::vector<double> ch = std::vector<double> (8, 0.0);
    std::unique_ptr<Dsp> d;
};
static Run run (const V& x, const V& p, double sr = 48000, sk::OutMode m = sk::OutMode::stereo, unsigned seed = 7, std::function<void (Dsp&, size_t)> each = {})
{
    Run r; r.d = std::make_unique<Dsp>();
    auto& d = *r.d; d.prepare (sr); d.setOutput (m, 0.5); d.regenerate (seed); d.setParams (p.data()); d.reset(); d.setParams (p.data());
    double o[8]; const int no = m == sk::OutMode::surround71 ? 8 : m == sk::OutMode::surround51 ? 6 : 2;
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < x.size(); ++i)
    {
        if (each) each (d, i);
        for (double& q : o) q = 9.0;
        d.process (x[i], x[i], o);
        for (int c = 0; c < 8; ++c)
        {
            if (! std::isfinite (o[c])) r.finite = false;
            if (c < no) { r.peak = std::max (r.peak, std::abs (o[c])); r.ch[(size_t) c] += o[c] * o[c]; r.rms += o[c] * o[c]; } else if (o[c] != 0.0) r.extra = true;
        }
        r.L.push_back ((float) o[0]);
    }
    r.secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    r.rms = std::sqrt (r.rms / x.size());
    for (auto& c : r.ch) c = std::sqrt (c / x.size());
    return r;
}
static double pitchOf (const V& y, size_t a, size_t n, double sr, double lo, double hi)
{
    double best = -1, bl = 1;
    for (int l = (int) (sr / hi); l <= (int) (sr / lo); ++l) { double xy = 0, xx = 1e-9, yy = 1e-9; for (size_t i = a; i < a + n; ++i) { xy += y[i] * y[i + l]; xx += y[i] * y[i]; yy += y[i + l] * y[i + l]; } const double q = xy / std::sqrt (xx * yy) - 0.00005 * l; if (q > best) { best = q; bl = l; } }
    return sr / bl;
}

int main (int argc, char** argv)
{
    const std::string part = argc > 1 ? argv[1] : "";
    auto on = [&] (const char* s) { return part.empty() || part == s; };
    const V x = voice (48000, 4);

    if (on ("presets"))
    {
        printf ("Presets\n");
        double worst = 0, lo = 99, hi = -99; bool fin = true, beastFree = true, extra = false;
        const Run in = run (x, [] { V p = defaults(); p[pMix] = 0; return p; }());
        for (auto& q : presets())
        {
            const V p = sk::presetValues (q, kParams, kNumParams); const Run r = run (x, p);
            fin = fin && r.finite; extra = extra || r.extra; worst = std::max (worst, r.peak); beastFree = beastFree && p[pBeast] == 0.0f;
            if (p[pDistance] < 1) { lo = std::min (lo, db (r.rms / in.rms)); hi = std::max (hi, db (r.rms / in.rms)); }
            const Run again = run (x, p); if (again.L != r.L) CHECK (false, "%s repeats with its seed", q.name);
        }
        CHECK (presets().size() == 31, "Init and 30 presets");
        CHECK (fin, "all finite"); CHECK (! extra, "unused channels silent");
        CHECK (worst <= sk::dbToLin (-1.0) * 1.0001, "none passes the ceiling (highest %.2f dB)", db (worst));
        CHECK (hi - lo < 9.0, "unweighted level %.1f to %.1f dB against the dry voice", lo, hi);
        CHECK (beastFree, "none needs a recording");
    }
    if (on ("creatures"))
    {
        printf ("Creature voices\n");
        std::vector<V> out; bool fin = true; double worst = 0; bool inRange = true;
        for (int c = 0; c < kNumCreatures; ++c)
        {
            V p = defaults(); p[pCreature] = (float) c;
            for (int i = 0; i < kNumVoiceParams; ++i)
            {
                const int id = kVoiceParams[i]; const float v = creatureVoice (c)[i];
                inRange = inRange && v >= kParams[id].lo && v <= kParams[id].hi; p[(size_t) id] = v;
            }
            const Run r = run (x, p); fin = fin && r.finite; worst = std::max (worst, r.peak); out.push_back (r.L);
        }
        bool differ = true; for (size_t a = 0; a < out.size(); ++a) for (size_t b = a + 1; b < out.size(); ++b) differ = differ && out[a] != out[b];
        CHECK (inRange, "every value inside its control's range");
        CHECK (fin, "all finite"); CHECK (differ, "no two sound the same");
        CHECK (worst <= sk::dbToLin (-1.0) * 1.0001, "none passes the ceiling (highest %.2f dB)", db (worst));
    }
    if (on ("rates"))
    {
        printf ("Rates and speakers\n");
        for (double sr : { 44100.0, 88200.0, 96000.0, 192000.0 })
        {
            const V y = voice (sr, 2.0); V p = preset ("Eldritch: Many Mouths"); p[pGrowl] = 60;
            const Run r = run (y, p, sr);
            CHECK (r.finite && r.peak > 0.02 && r.peak < 0.9, "%.0f Hz: peak %.1f dB, latency %.1f ms, CPU %.1f %%", sr, db (r.peak), 1000.0 * r.d->getLatencySamples() / sr, 100 * r.secs / 2.0);
        }
        for (auto m : { sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 })
        {
            const Run r = run (x, preset ("Gremlin: Swarm"), 48000, m), s = run (x, preset ("Gremlin: Swarm"));
            CHECK (r.finite && ! r.extra && std::abs (db (r.rms / s.rms)) < 4.0, "mode %d: level %+.1f dB against stereo", (int) m, db (r.rms / s.rms));
            if (m != sk::OutMode::binaural) CHECK (r.ch[2] > 0.3 * r.ch[0] && std::abs (db (r.ch[0] / r.ch[1])) < 3.0 && r.ch[4] > 0.0, "        voice in the centre, sides within 3 dB, pack behind (%.1f %.1f %.1f %.1f %.1f)", db (r.ch[0]), db (r.ch[1]), db (r.ch[2]), db (r.ch[4]), db (r.ch[5]));
        }
    }
    if (on ("voice"))
    {
        printf ("The voice\n");
        for (double st : { -12.0, -5.0, 0.0, 7.0, 12.0 })
        {
            V s (48000 * 2); double ph = 0; for (auto& q : s) { ph += 150.0 / 48000; if (ph >= 1) ph -= 1; q = 0; for (int h = 1; h < 20; ++h) q += (float) (0.12 * std::sin (2 * M_PI * h * ph) / h); }
            V p = defaults(); p[pPitch] = (float) st; p[pAlive] = 0; p[pChest] = 0;
            const Run r = run (s, p); const double want = 150 * st2r (st), got = pitchOf (r.L, 60000, 6000, 48000, want * 0.7, want * 1.45);
            CHECK (std::abs (12 * std::log2 (got / want)) < 0.12, "%+.0f st: %.1f Hz, asked %.1f", st, got, want);
            V f = p; f[pInput] = 1; const Run r2 = run (s, f); const double g2 = pitchOf (r2.L, 60000, 6000, 48000, want * 0.7, want * 1.45);
            CHECK (r2.finite && std::abs (12 * std::log2 (g2 / want)) < 0.5, "        Anything Else: %.1f Hz", g2);
        }
        V p = defaults(); p[pMix] = 0;
        V imp (24000, 0.0f); imp[1000] = 0.5f; const Run r = run (imp, p);
        size_t at = 0; for (size_t i = 0; i < r.L.size(); ++i) if (std::abs (r.L[i]) > std::abs (r.L[at])) at = i;
        CHECK ((int) at - 1000 == r.d->getLatencySamples() && std::abs (r.L[at] - 0.5f) < 0.02f, "Mix 0 is the input, %d samples late as reported", (int) at - 1000);
        const Run q = run (V (96000, 0.0f), preset ("Demon: Archdemon")); CHECK (q.peak < 1.0e-5, "silence in, silence out");
        V tail (x); tail.resize (48000 * 12, 0.0f); const Run t = run (tail, preset ("Wraith: Haunting")); double e = 0; for (size_t i = 48000 * 11; i < tail.size(); ++i) e = std::max (e, (double) std::abs (t.L[i])); CHECK (e < 1.0e-3, "the room has died away 7 s later (%.0f dB)", db (e));
        V k = defaults(); k[pIdle] = 1; const Run id = run (V (48000 * 5, 0.0f), k); CHECK (id.rms > 1.0e-4 && id.peak < 0.4, "Idle breathes in silence (peak %.0f dB)", db (id.peak));
    }
    if (on ("moves"))
    {
        printf ("Moving things while it plays\n");
        // the hardest step from one sample to the next, against the same preset left alone
        auto step = [] (const V& y) { double m = 0; for (size_t i = 24000; i + 1 < y.size(); ++i) m = std::max (m, (double) std::abs (y[i + 1] - 2 * y[i] + y[i - 1])); return m; };
        V s (48000 * 3); double ph = 0; for (auto& q : s) { ph += 130.0 / 48000; if (ph >= 1) ph -= 1; q = (float) (0.2 * std::sin (2 * M_PI * ph) + 0.05 * std::sin (4 * M_PI * ph)); }
        V base = defaults(); base[pAlive] = 0; base[pEcho] = 30; base[pPack] = 50; base[pRoomAmount] = 20;
        const double still = step (run (s, base).L);
        struct M { const char* n; int p; float a, b; };
        for (auto& m : { M { "Creature", pCreature, 2, 6 }, M { "Room Kind", pRoom, 0, 1 }, M { "Room", pRoomAmount, 0, 60 }, M { "How Many", pPackCount, 1, 6 }, M { "Pack", pPack, 0, 80 }, M { "Pack Pitch", pPackPitch, 0, 3 }, M { "Loose", pLoose, 0, 100 }, M { "Spread", pWidth, 0, 100 },
                         M { "Under", pUnder, 0, 80 }, M { "Under Depth", pUnderDepth, 0, 2 }, M { "Chest", pChest, 0, 100 }, M { "Mix", pMix, 100, 0 }, M { "Output", pOutput, 0, -12 }, M { "Echo Time", pEchoTime, 200, 600 }, M { "Distance", pDistance, 0, 70 }, M { "Pitch", pPitch, -5, 0 }, M { "Size", pSize, 0, -6 }, M { "Input", pInput, 0, 1 } })
        {
            const Run r = run (s, base, 48000, sk::OutMode::stereo, 7, [&] (Dsp& d, size_t i) { if (i % 9600 == 0) { V p = base; p[(size_t) m.p] = (i / 9600) % 2 ? m.a : m.b; d.setParams (p.data()); } });
            const double k = step (r.L) / still;
            CHECK (r.finite && k < 6.0, "%-12s flipped 5 times a second: hardest step %.1f times the still one", m.n, k);
        }
    }
    if (on ("beast"))
    {
        printf ("Beast and renders\n");
        const V bz = [] { V b (48000 * 2); sk::Rng g; g.seed (3); double l = 0; for (size_t i = 0; i < b.size(); ++i) { l += (g.bip() - l) * 0.1; b[i] = (float) (l * (0.6 + 0.4 * std::sin (2 * M_PI * 23 * i / 48000.0))); } return b; }();
        const V take = voice (48000, 1.5);
        V audio (take), meta { 48000.0f, 2.0f, (float) take.size(), 0.5f, 1.0f, (float) bz.size(), 0.5f, 1.0f }; audio.insert (audio.end(), bz.begin(), bz.end());
        V p = defaults(); p[pBeast] = 100;
        auto beast = [&] (bool load) { Run r; auto d = std::make_unique<Dsp>(); d->prepare (48000); d->regenerate (7); if (load) d->loadPacked (audio, meta); d->setParams (p.data()); double o[8]; double sum = 0, gap = 0; for (size_t i = 0; i < x.size(); ++i) { d->process (x[i], x[i], o); r.L.push_back ((float) o[0]); sum += o[0] * o[0]; const double u = std::fmod (i / 48000.0 - 0.074, 1.0); if (u > 0.88) gap += o[0] * o[0]; if (! std::isfinite (o[0])) r.finite = false; } r.rms = std::sqrt (sum / x.size()); r.peak = std::sqrt (gap / x.size()); return r; };
        const Run a = beast (true), b = beast (false); double diff = 0; for (size_t i = 0; i < a.L.size(); ++i) diff += std::pow (a.L[i] - b.L[i], 2);
        CHECK (a.finite && std::sqrt (diff / a.L.size()) > 0.1 * b.rms, "a loaded recording is heard (%.0f dB under the voice)", db (std::sqrt (diff / a.L.size()) / b.rms));
        CHECK (a.peak < 0.05 * a.rms, "it is silent in the pauses (%.0f dB)", db (a.peak / a.rms));
        std::vector<V> L, R; std::vector<std::string> names; V pr = preset ("Orc: Raw");
        const bool ok = lch::render::renderTakes (pr, audio, meta, 48000, 11, L, R, names);
        bool fin = ok && L.size() == 4; double pk = 0; for (auto& l : L) for (float q : l) { fin = fin && std::isfinite (q); pk = std::max (pk, (double) std::abs (q)); }
        CHECK (fin && pk > 0.05 && L[0] != L[1], "four takes, finite, take 2 differs (peak %.1f dB)", db (pk));
        double e0 = 0; for (int i = 0; i < 3000; ++i) e0 = std::max (e0, (double) std::abs (L[0][(size_t) i])); CHECK (e0 < 0.2 * pk, "a render starts with the take, no latency");
    }
    if (on ("old"))
    {
        printf ("Sessions of 3.x\n");
        float v[kNumParams]; auto none = [] (const char*, double f) { return f; };
        upgrade (none, v); CHECK (v[pPitch] == -5.0f && v[pSize] == -3.0f && std::abs (v[pGrowl] - 9.0f) < 0.1f && v[pPack] > 5, "3.x's own Init: pitch %.0f, size %.0f, growl %.0f, pack %.0f", v[pPitch], v[pSize], v[pGrowl], v[pPack]);
        sk::Rng g; g.seed (4); bool in = true;
        for (int k = 0; k < 2000; ++k) { upgrade ([&g] (const char*, double f) { return g.chance (0.5) ? f : g.range (-30.0, 130.0); }, v); for (int i = 0; i < kNumParams; ++i) in = in && v[i] >= kParams[i].lo && v[i] <= kParams[i].hi; }
        CHECK (in, "any old values land inside the new ranges");
        upgrade ([] (const char* id, double f) { return ! strcmp (id, "size") ? 3.0 : ! strcmp (id, "tier") ? 2.0 : ! strcmp (id, "growl") ? 40.0 : ! strcmp (id, "growlType") ? 3.0 : f; }, v);
        CHECK (v[pPitch] == -14.0f && v[pSize] == -11.0f && v[pGrowl] == 60.0f && v[pGrowlType] == 3.0f && v[pUnder] == 75.0f, "a Colossal Boss with Gargle: pitch %.0f, size %.0f, Wet growl %.0f, Under %.0f", v[pPitch], v[pSize], v[pGrowl], v[pUnder]);
    }
    if (on ("cpu"))
    {
        printf ("CPU (this machine)\n");
        for (double sr : { 48000.0, 96000.0 }) { const V y = voice (sr, 4); double worst = 0; const char* n = ""; for (auto& q : presets()) { const Run r = run (y, sk::presetValues (q, kParams, kNumParams), sr); if (r.secs > worst) { worst = r.secs; n = q.name; } }
            CHECK (worst / 4 < 0.4, "%.0f Hz: the heaviest preset, %s, %.1f %%", sr, n, 25 * worst); }
        V p = preset ("Eldritch: Many Mouths"); p[pInput] = 1; const Run r = run (x, p); CHECK (r.secs / 4 < 0.4, "Anything Else with six in the pack: %.1f %%", 25 * r.secs);
    }
    printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
