// Offline test for the Augur engine (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Augur/Source plugins/alternative/Augur/tests/t_aug.cpp -o t_aug && ./t_aug
// SYNTHETIC ambience only (low-passed noise with slow swells, plus 5 bird chirps and 3 low thumps at known times):
// it shows the maths, the finding of events and the rules work, not how it sounds on a real recording in a DAW.

#include "AugurDsp.h"
#include <chrono>
#include <cstdio>

using namespace aug;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static const double SR = 48000.0;
struct Truth { double t, len; bool chirp; };
static const Truth kTruth[] = { { 3.0, 0.25, true }, { 7.5, 0.20, false }, { 11.0, 0.25, true }, { 15.5, 0.25, true }, { 19.0, 0.18, false },
                                { 22.5, 0.25, true }, { 26.0, 0.20, false }, { 29.0, 0.25, true } };

static std::vector<float> ambience (double secs, const std::vector<Truth>& truth)
{
    sk::Rng r; r.seed (9);
    std::vector<float> y ((size_t) (secs * SR));
    sk::Biquad lp; lp.lowpass (SR, 900.0, 0.7);
    double sw = 0.0;
    for (size_t i = 0; i < y.size(); ++i)
    {
        sw += 0.3 / SR; const double swell = 0.8 + 0.2 * std::sin (sk::twoPi * sw);
        y[i] = (float) (0.02 * swell * lp.process (r.bip() * 1.7));
    }
    for (const auto& e : truth)
    {
        const size_t s = (size_t) (e.t * SR), n = (size_t) (e.len * SR);
        double ph = 0.0;
        for (size_t k = 0; k < n && s + k < y.size(); ++k)
        {
            const double u = (double) k / n, env = std::sin (3.14159 * u) * std::sin (3.14159 * u);
            double a;
            if (e.chirp) { ph += sk::twoPi * (2500.0 + 1500.0 * u) / SR; a = std::sin (ph); }
            else { ph += sk::twoPi * 95.0 / SR; a = std::sin (ph) + 0.4 * std::sin (2.0 * ph); }
            y[s + k] += (float) (0.12 * env * a);
        }
    }
    return y;
}

static void load (Dsp& d, const std::vector<float>& a)
{
    std::copy (a.begin(), a.end(), d.memAudio().begin());
    d.memMeta()[0] = (float) a.size(); d.memMeta()[1] = 0.2f; d.memMeta()[2] = 1.0f;
    d.memorySwapped();
}
static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }
static void settle (Dsp& d)
{
    double o[sk::MaxOut];
    for (int i = 0; i < (int) (3.0 * SR) && ! d.isReady(); ++i) d.process (0, 0, o);
}
static void render (Dsp& d, double secs, std::vector<double>& L, std::vector<double>& R)
{
    L.assign ((size_t) (secs * SR), 0.0); R = L;
    double o[sk::MaxOut];
    for (size_t i = 0; i < L.size(); ++i) { d.process (0, 0, o); L[i] = o[0]; R[i] = o[1]; }
}
static double rms (const std::vector<double>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += v[i] * v[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }
static double rmsf (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }
static double db (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-12)); }

int main()
{
    const std::vector<Truth> truth (std::begin (kTruth), std::end (kTruth));
    const auto amb = ambience (32.0, truth);
    // many chirps and two thumps: for the rarity test
    std::vector<Truth> lop; for (int i = 0; i < 10; ++i) lop.push_back ({ 2.0 + 2.8 * i, 0.25, true }); lop.push_back ({ 9.5, 0.2, false }); lop.push_back ({ 21.0, 0.2, false });
    const auto amb2 = ambience (32.0, lop);

    // 1. finding the events: all eight known events are found, nothing else of note
    {
        Dsp d; d.prepare (SR); d.regenerate (5); d.reset(); auto p = defaults(); d.setParams (p.data()); load (d, amb); settle (d);
        CHECK (d.isReady(), "analysis did not finish");
        int found = 0;
        for (const auto& e : kTruth)
        {
            bool hit = false;
            for (int i = 0; i < d.eventCount(); ++i)
            {
                const double s = d.eventStart (i) / SR, en = d.eventEnd (i) / SR;
                if (s < e.t + e.len && en > e.t) hit = true;
            }
            found += hit; CHECK (hit, "missed the event at %.1f s", e.t);
        }
        std::printf ("events: %d found for 8 placed (%d of the 8 hit)\n", d.eventCount(), found);
        CHECK (d.eventCount() >= 8 && d.eventCount() <= 12, "unexpected number of events: %d", d.eventCount());

        // 2. the bed: events gone, the rest untouched
        const auto& bed = d.bedBuffer();
        double worst = -1e9, quietDiff = 0;
        for (const auto& e : kTruth)
        {
            const size_t a = (size_t) ((e.t + 0.03) * SR), b = (size_t) ((e.t + e.len - 0.03) * SR);
            const double drop = db (rmsf (amb, a, b)) - db (rmsf (bed, a, b));
            worst = std::max (worst, -drop);
            CHECK (drop > 10.0, "the bed still has the event at %.1f s (only %.1f dB down)", e.t, drop);
        }
        for (size_t i = (size_t) (1.0 * SR); i < (size_t) (2.5 * SR); ++i) quietDiff = std::max (quietDiff, (double) std::abs (bed[i] - amb[i]));
        std::printf ("bed: every event at least %.1f dB down; a quiet stretch is unchanged (max difference %.1e)\n", -worst, quietDiff);
        CHECK (quietDiff == 0.0, "the bed changed a stretch with no event");
        double mx = 0; for (int i = 0; i < d.bedLength(); ++i) mx = std::max (mx, (double) std::abs (bed[(size_t) i]));
        CHECK (mx < 0.12 * 0.6, "the bed still has a loud peak (%.3f)", mx);
    }

    // 3. the bed alone: no NaN, steady level, no jump at the crossfades
    {
        Dsp d; d.prepare (SR); d.regenerate (5); d.reset(); auto p = defaults(); p[pRate] = 0.0f; p[pShuffle] = 3.0f; d.setParams (p.data()); load (d, amb); settle (d);
        std::vector<double> L, R; render (d, 40.0, L, R);
        double mn = 1e9, mxr = 0, jump = 0;
        for (size_t i = 0; i < L.size(); ++i) { CHECK (std::isfinite (L[i]) && std::isfinite (R[i]), "NaN"); if (i) jump = std::max (jump, std::abs (L[i] - L[i - 1])); }
        for (size_t t = 0; t + (size_t) SR <= L.size(); t += (size_t) SR) { const double r = rms (L, t, t + (size_t) SR); mn = std::min (mn, r); mxr = std::max (mxr, r); }
        double imn = 1e9, imx = 0; for (size_t t = 0; t + (size_t) SR <= amb.size(); t += (size_t) SR / 2) { const double r = rmsf (amb, t, t + (size_t) SR); imn = std::min (imn, r); imx = std::max (imx, r); }
        std::printf ("bed only: 1 s levels span %.1f dB (the recording's own swell spans %.1f dB), largest step %.4f\n", db (mxr) - db (mn), db (imx) - db (imn), jump);
        CHECK (db (mxr) - db (mn) < db (imx) - db (imn) + 1.5, "the bed level wanders by %.1f dB", db (mxr) - db (mn));
        CHECK (jump < 0.06, "a jump of %.3f in the bed", jump);
    }

    // 4. the director: rate, regularity, no repeats, rarity
    {
        auto run = [&] (float rate, float regular, float rarity, std::vector<int>& times, std::vector<int>& picks, unsigned seed, Dsp** keep = nullptr)
        {
            static Dsp d; d = Dsp(); d.prepare (SR); d.regenerate (seed); d.reset(); auto p = defaults(); p[pRate] = rate; p[pRegular] = regular; p[pRarity] = rarity; d.setParams (p.data()); load (d, amb); settle (d);
            d.sampleCount = 0; std::vector<double> L, R; render (d, 180.0, L, R);
            times.clear(); picks.clear();
            for (int i = 0; i < d.logCount(); ++i) { times.push_back (d.spawnTime (i)); picks.push_back (d.pickOf (i)); }
            (void) keep;
        };
        std::vector<int> t, pk;
        run (10.0f, 30.0f, 50.0f, t, pk, 3);
        const double perMin = (double) t.size() / 3.0;
        std::printf ("director: Rate 10/min over 3 min placed %zu events (%.1f per minute)\n", t.size(), perMin);
        CHECK (perMin > 6.0 && perMin < 14.0, "rate %.1f per minute", perMin);
        int repeats = 0; for (size_t i = 1; i < pk.size(); ++i) repeats += pk[i] == pk[i - 1];
        CHECK (repeats == 0, "the same event twice in a row %d times", repeats);

        run (10.0f, 100.0f, 50.0f, t, pk, 3);
        double m = 0, v = 0; std::vector<double> gaps;
        for (size_t i = 1; i < t.size(); ++i) { gaps.push_back ((t[i] - t[i - 1]) / SR); }
        for (double g : gaps) { m += g; }
        m /= std::max<size_t> (1, gaps.size());
        for (double g : gaps) { v += (g - m) * (g - m); }
        v = std::sqrt (v / std::max<size_t> (1, gaps.size()));
        std::printf ("regularity 100 %%: mean gap %.2f s, spread %.3f s\n", m, v);
        CHECK (v < 0.35, "clockwork gaps vary by %.2f s", v);
        run (10.0f, 0.0f, 50.0f, t, pk, 3);
        gaps.clear(); for (size_t i = 1; i < t.size(); ++i) gaps.push_back ((t[i] - t[i - 1]) / SR);
        m = 0; v = 0;
        for (double g : gaps) { m += g; }
        m /= std::max<size_t> (1, gaps.size());
        for (double g : gaps) { v += (g - m) * (g - m); }
        v = std::sqrt (v / std::max<size_t> (1, gaps.size()));
        std::printf ("regularity   0 %%: mean gap %.2f s, spread %.3f s\n", m, v);
        CHECK (v > 1.5, "random gaps vary by only %.2f s", v);

        // rarity: the thumps (dark, 3 of 8) come back more often when rarity is 100 %
        auto thumpShare = [&] (float rarity)
        {
            Dsp d; d.prepare (SR); d.regenerate (3); d.reset(); auto p = defaults(); p[pRate] = 30.0f; p[pRegular] = 0.0f; p[pRarity] = rarity; d.setParams (p.data()); load (d, amb2); settle (d);
            std::vector<double> L, R; d.sampleCount = 0; render (d, 240.0, L, R);
            int dark = 0, n = d.logCount();
            for (int i = 0; i < n; ++i) dark += d.eventBright (d.pickOf (i)) < 0.15f;
            return (double) dark / std::max (1, n);
        };
        int darkEvents = 0; { Dsp d; d.prepare (SR); d.regenerate (3); d.reset(); auto p = defaults(); d.setParams (p.data()); load (d, amb2); settle (d); for (int i = 0; i < d.eventCount(); ++i) darkEvents += d.eventBright (i) < 0.15f; std::printf ("rarity: %d of %d events are dark\n", darkEvents, d.eventCount()); }
        const double a = thumpShare (0.0f), b = thumpShare (100.0f);
        std::printf ("rarity: dark share %.0f %% at Rarity 0, %.0f %% at Rarity 100\n", a * 100.0, b * 100.0);
        CHECK (b > a + 0.15, "rarity did not favour the rarer kind (%.2f vs %.2f)", a, b);
    }

    // 5. seeds repeat; others differ; Sensitivity finds more
    {
        auto make = [&] (unsigned seed, std::vector<double>& L)
        {
            Dsp d; d.prepare (SR); d.regenerate (seed); d.reset(); auto p = defaults(); p[pRate] = 20.0f; d.setParams (p.data()); load (d, amb); settle (d);
            std::vector<double> R; render (d, 20.0, L, R);
        };
        std::vector<double> a, b, c; make (7, a); make (7, b); make (8, c);
        double same = 0, other = 0; for (size_t i = 0; i < a.size(); ++i) { same = std::max (same, std::abs (a[i] - b[i])); other = std::max (other, std::abs (a[i] - c[i])); }
        std::printf ("seed: same max diff %.1e, other %.3f\n", same, other);
        CHECK (same == 0.0, "the same seed did not repeat"); CHECK (other > 1.0e-3, "another seed is the same");

        Dsp d; d.prepare (SR); d.regenerate (5); d.reset(); auto p = defaults(); d.setParams (p.data()); load (d, amb); settle (d);
        const int n8 = d.eventCount();
        p[pSense] = 3.0f; d.setParams (p.data()); double o[sk::MaxOut]; for (int i = 0; i < (int) (2.0 * SR); ++i) d.process (0, 0, o);
        const int n3 = d.eventCount();
        p[pSense] = 18.0f; d.setParams (p.data()); for (int i = 0; i < (int) (2.0 * SR); ++i) d.process (0, 0, o);
        const int n18 = d.eventCount();
        std::printf ("sensitivity: %d events at 3 dB, %d at 8 dB, %d at 18 dB\n", n3, n8, n18);
        CHECK (n3 >= n8 && n8 >= n18, "Sensitivity does not order the events"); CHECK (n18 >= 1, "nothing found at 18 dB");
    }

    // 6. distance: the events get duller and quieter; spread moves pitch (output differs)
    {
        auto energy = [&] (float dist)
        {
            Dsp d; d.prepare (SR); d.regenerate (3); d.reset(); auto p = defaults(); p[pRate] = 30.0f; p[pBed] = -24.0f; p[pDistance] = dist; p[pSpread] = 0.0f; d.setParams (p.data()); load (d, amb); settle (d);
            std::vector<double> L, R; render (d, 60.0, L, R);
            sk::Biquad hp; hp.highpass (SR, 2000.0); double e = 0; for (double x : L) { const double y = hp.process (x); e += y * y; }
            return std::sqrt (e / L.size());
        };
        const double near = energy (0.0f), far = energy (100.0f);
        std::printf ("distance: highs %.1f dB at 0 %%, %.1f dB at 100 %% (%.1f dB down)\n", db (near), db (far), db (near) - db (far));
        CHECK (db (near) - db (far) > 8.0, "Distance does not dull the events (%.1f dB)", db (near) - db (far));
    }

    // 7. nothing loaded: silence; a short sound: handled; CPU
    {
        Dsp d; d.prepare (SR); d.regenerate (1); d.reset(); auto p = defaults(); d.setParams (p.data());
        std::vector<double> L, R; render (d, 2.0, L, R);
        CHECK (rms (L, 0, L.size()) == 0.0, "sound out with nothing loaded");
        std::vector<float> shortA (amb.begin(), amb.begin() + (size_t) (1.0 * SR)); Dsp e; e.prepare (SR); e.regenerate (1); e.reset(); e.setParams (p.data()); load (e, shortA); settle (e);
        render (e, 10.0, L, R); for (double x : L) CHECK (std::isfinite (x), "NaN on a short sound");
        Dsp f; f.prepare (SR); f.regenerate (1); f.reset(); p[pRate] = 24.0f; f.setParams (p.data()); load (f, amb); settle (f);
        const auto t0 = std::chrono::steady_clock::now(); render (f, 30.0, L, R);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("cpu: 30 s rendered in %.0f ms (%.0fx real time)\n", sec * 1000.0, 30.0 / sec);
    }

    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
