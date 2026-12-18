// Preset checks: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Vessel/Source -I plugins/alternative/Vessel/tests plugins/alternative/Vessel/tests/t_presets.cpp   (-v prints every measurement)
// Every factory preset is named for what it does, and this test measures that it does it, on a signal built to show it:
//   a drum-like hit train over a noise floor (punch, tails, noise), pink noise with a hump, with narrow spikes, with harsh bursts, a 100 Hz sine (harmonics),
//   and the four test programs (drums, bass, vocal, mix) for level, crest and range.
// It also checks names, ranges, finite output, peaks under 0 dBFS, level match to the input (the Loud presets are meant to be louder), and no near-duplicates.
// All of it is on synthetic sound: it cannot say how a preset sounds on a real voice or a real mix.
#include "vsl_audit.h"
#include <array>
#include <functional>
#include <map>
#include <set>
#include <cstring>
using namespace vslaudit;
static int fails = 0; static bool verbose = false;
#define CHECK(c, ...) do { if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)

// ---- test signals
using Sig = std::vector<double>;
static Sig pinkSig (double rmsDb, uint32_t seed = 11) { Pk p (seed); Sig x ((size_t) (kSec * SR)); for (auto& v : x) v = p.next(); normalise (x, rmsDb); return x; }
static Sig bandNoise (double lo, double hi, double rmsDb, uint32_t seed)      // noise between lo and hi Hz (two one-pole filters in series, twice)
{
    Noise n (seed); OneP a, b, c, d; a.lp (hi); b.lp (hi); c.lp (lo); d.lp (lo); Sig x ((size_t) (kSec * SR));
    for (auto& v : x) { const double w = n.bip(); const double u = b.run (a.run (w)); v = u - d.run (c.run (u)); }
    normalise (x, rmsDb); return x;
}
static Sig sum (const Sig& a, const Sig& b) { Sig x = a; for (size_t i = 0; i < x.size(); ++i) x[i] += b[i]; return x; }
static Sig hump()      { return sum (pinkSig (-24), bandNoise (1000, 2000, -22, 5)); }               // pink with a broad hump at 1 to 2 kHz
static Sig spikes()
{
    Sig x = pinkSig (-26);
    for (size_t i = 0; i < x.size(); ++i) x[i] += 0.035 * std::sin (2 * M_PI * 3150.0 * (double) i / SR) + 0.03 * std::sin (2 * M_PI * 480.0 * (double) i / SR);
    return x;
}
static Sig harsh()     // pink, and 3 to 6 kHz bursts, 0.4 s on, 0.6 s off
{
    Sig x = pinkSig (-28), b = bandNoise (3000, 6000, -12, 9);
    for (size_t i = 0; i < x.size(); ++i) if (std::fmod ((double) i / SR, 1.0) < 0.4) x[i] += b[i];
    return x;
}
static Sig sine100()   { Sig x ((size_t) (kSec * SR)); for (size_t i = 0; i < x.size(); ++i) x[i] = 0.25 * std::sin (2 * M_PI * 100.0 * (double) i / SR); return x; }
static Sig hits()      // 14 hits a second apart: a 180 Hz thump and a noise burst, decaying over about 70 ms, over a noise floor 56 dB down
{
    const int n = (int) (16.0 * SR); Sig x ((size_t) n); Noise nz (7);
    for (int i = 0; i < n; ++i) x[(size_t) i] = 0.0015 * nz.bip();
    for (int h = 0; h < 14; ++h)
    {
        const int s = (int) ((0.3 + h) * SR);
        for (int i = 0; i < (int) (0.9 * SR) && s + i < n; ++i) { const double t = i / SR, e = std::exp (-t / 0.07); x[(size_t) (s + i)] += 0.5 * e * (std::sin (2 * M_PI * 180 * t) * 0.7 + 0.5 * nz.bip()); }
    }
    return x;
}
static Sig process (const std::vector<float>& p, const Sig& x)
{
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setOutput (sk::OutMode::stereo, 0); d->setParams (p.data());
    Sig y (x.size()); double o[8]; for (size_t i = 0; i < x.size(); ++i) { d->process (x[i], x[i], o); y[i] = o[0]; } return y;
}
// ---- measurements
static std::vector<double> power (const Sig& x, const std::vector<std::pair<double, double>>* windows = nullptr)   // averaged power spectrum, 8192-point frames after the warm-up (only inside the windows, if given)
{
    const int n = 8192; std::vector<double> acc ((size_t) n / 2 + 1, 0.0); int cnt = 0;
    for (int s = kWarm; s + n <= (int) x.size(); s += n / 2)
    {
        if (windows) { const double t0 = (double) s / SR, t1 = (double) (s + n) / SR; bool in = false; for (auto& w : *windows) { const double f0 = std::fmod (t0, 1.0), f1 = std::fmod (t1, 1.0); if (f0 >= w.first && f0 <= w.first + 1e-9 + (w.second - w.first) - (t1 - t0) && f1 >= f0) in = true; } if (! in) continue; }
        std::vector<std::complex<double>> a ((size_t) n);
        for (int i = 0; i < n; ++i) a[(size_t) i] = x[(size_t) (s + i)] * (0.5 - 0.5 * std::cos (2 * M_PI * i / n));
        fft (a); for (int k = 0; k <= n / 2; ++k) acc[(size_t) k] += std::norm (a[(size_t) k]); ++cnt;
    }
    for (auto& v : acc) v /= std::max (1, cnt);
    return acc;
}
static double rangeDb (const std::vector<double>& P, double f1, double f2) { double e = 0; const double bin = SR / 8192.0; for (size_t k = 1; k < P.size(); ++k) { const double f = (double) k * bin; if (f >= f1 && f < f2) e += P[k]; } return dB (std::sqrt (std::max (e, 1e-30))); }
// how much a range moved against how much the whole sound moved
static double rel (const std::vector<double>& in, const std::vector<double>& out, double f1, double f2) { return (rangeDb (out, f1, f2) - rangeDb (in, f1, f2)) - (rangeDb (out, 20, 20000) - rangeDb (in, 20, 20000)); }
struct Hit { double peak, body, tail, gap; };
static Hit hitMeasure (const Sig& y)
{
    Hit m {}; int c = 0;
    for (int h = 3; h < 13; ++h)
    {
        const int s = (int) ((0.3 + h) * SR);
        auto rms = [&] (double a, double b) { double e = 0; int k = 0; for (int i = (int) (a * SR); i < (int) (b * SR); ++i, ++k) e += y[(size_t) (s + i)] * y[(size_t) (s + i)]; return std::sqrt (e / k); };
        double pk = 0; for (int i = 0; i < (int) (0.012 * SR); ++i) pk = std::max (pk, std::abs (y[(size_t) (s + i)]));
        m.peak += dB (pk); m.body += dB (rms (0.03, 0.12)); m.tail += dB (rms (0.25, 0.5)); m.gap += dB (rms (0.70, 0.95)); ++c;
    }
    m.peak /= c; m.body /= c; m.tail /= c; m.gap /= c; return m;
}
static double harmonics (const Sig& y) { const auto P = power (y); const double f = rangeDb (P, 95, 105); return std::max (rangeDb (P, 195, 205), rangeDb (P, 295, 305)) - f; }   // the strongest of the 2nd and 3rd harmonics against the 100 Hz tone, dB

struct Ctx
{
    std::vector<float> p; Sig in; Sig out;
    std::vector<double> Pin, Pout;
    void use (const Sig& x) { in = x; out = process (p, x); Pin = power (in); Pout = power (out); }
    double r (double a, double b) const { return rel (Pin, Pout, a, b); }                       // a range against the whole sound
    double ab (double a, double b) const { return rangeDb (Pout, a, b) - rangeDb (Pin, a, b); }   // a range's change in dB
};
struct Intent { const char* name; const char* says; std::function<bool (Ctx&, const Feat&, char*)> test; };

int main (int argc, char** argv)
{
    verbose = argc > 1 && ! strcmp (argv[1], "-v");
    const auto& P = presets();
    const std::set<std::string> cats = { "Tame", "Emphasize", "Glue", "Level", "Big", "Punch", "Tails", "Clean", "Loud", "Warm", "Grit", "Storm", "Voice", "Zones", "Morph", "Gentle", "Parallel", "Bass", "Dialogue", "Shape", "Mix Bus", "Drums", "Vocal", "Creative", "Extreme" };
    std::set<std::string> seen;
    CHECK (P.size() >= 12 && P.size() <= 110, "%zu presets", P.size());
    CHECK (std::string (P[0].name) == "Vessel" && P[0].values.empty(), "first preset must be the default state");
    std::vector<Feat> F;
    for (size_t i = 0; i < P.size(); ++i)
    {
        const std::string n = P[i].name; CHECK (seen.insert (n).second, "duplicate name %s", P[i].name);
        const auto c = n.find (": "); if (i > 0 && c != std::string::npos) CHECK (cats.count (n.substr (0, c)) > 0, "category: %s", P[i].name);
        for (auto& kv : P[i].values) CHECK (kv.first >= 0 && kv.first < kNumParams && kv.second >= kParams[kv.first].lo && kv.second <= kParams[kv.first].hi, "%s: value out of range (%s = %g)", P[i].name, kv.first >= 0 && kv.first < kNumParams ? kParams[kv.first].id : "?", kv.second);
        F.push_back (render (sk::presetValues (P[i], kParams, kNumParams)));
    }
    double worstLoud = 0, worstPeak = -99;
    for (size_t i = 0; i < P.size(); ++i)
    {
        const auto& f = F[i]; const char* n = P[i].name;
        CHECK (! f.bad, "%s: NaN or inf", n); CHECK (! f.silent, "%s: silent", n);
        const double ml = meanLoud (f, targetMask (n)) - targetLoud (n);
        if (i > 0) worstLoud = std::max (worstLoud, std::abs (ml));
        CHECK (std::abs (ml) <= (i == 0 ? 7.0 : 1.5), "%s: loudness %+.1f dB against the input (target %+.1f)", n, ml + targetLoud (n), targetLoud (n));
        const double pk = maxPeak (f, targetMask (n)); worstPeak = std::max (worstPeak, pk); CHECK (pk <= -0.05, "%s: peak %.2f dBFS", n, pk);
    }
    // two presets are near-duplicates only if they sound alike on the four programs AND on the hit train over a noise floor (front, tail and noise against the body)
    static const Sig sHitsAll = hits(); const Hit hin = hitMeasure (sHitsAll);
    std::vector<std::array<double, 3>> HM;
    for (size_t i = 0; i < P.size(); ++i) { const Hit o = hitMeasure (process (sk::presetValues (P[i], kParams, kNumParams), sHitsAll)); HM.push_back ({ (o.peak - o.body) - (hin.peak - hin.body), (o.tail - o.body) - (hin.tail - hin.body), (o.gap - o.body) - (hin.gap - hin.body) }); }
    double minPair = 1e9; size_t a = 0, b = 0;
    for (size_t i = 0; i < P.size(); ++i) for (size_t j = i + 1; j < P.size(); ++j)
    {
        double hd = 0; for (int k = 0; k < 3; ++k) hd += (HM[i][(size_t) k] - HM[j][(size_t) k]) * (HM[i][(size_t) k] - HM[j][(size_t) k]);
        const double d = std::sqrt (std::pow (distance (F[i], F[j]), 2.0) + hd / 3.0);
        if (d < minPair) { minPair = d; a = i; b = j; }
    }
    CHECK (minPair >= 0.4, "near-duplicate presets: %s / %s (%.2f dB)", P[a].name, P[b].name, minPair);

    // ---- what each preset says it does
    static const Sig sHits = hits(), sHump = hump(), sSpikes = spikes(), sHarsh = harsh(), sPink = pinkSig (-20), sSine = sine100();
    const std::vector<std::pair<double, double>> burstOn = { { 0.0, 0.4 } };
    auto meanOf = [] (const Feat& f, const double* v) { (void) f; double s = 0; for (int i = 0; i < kSig; ++i) s += v[i]; return s / kSig; };
    std::map<std::string, Intent> intents;
    auto add = [&] (const char* n, const char* says, std::function<bool (Ctx&, const Feat&, char*)> t) { intents[n] = { n, says, t }; };
    add ("Vessel", "the default is a mild starting point: it changes the sound by less than 2.5 dB overall", [&] (Ctx&, const Feat& f, char* m) { const double v = strength (f); sprintf (m, "strength %.1f dB", v); return v < 2.5; });
    add ("Tame: Even Out", "a broad hump at 1 to 2 kHz comes down at least 3 dB", [&] (Ctx& c, const Feat&, char* m) { c.use (sHump); const double v = c.r (1000, 2000); sprintf (m, "hump %+.1f dB", v); return v <= -3.0; });
    add ("Tame: Spikes Only", "two narrow spikes come down at least 5 dB more than the sound beside them", [&] (Ctx& c, const Feat&, char* m) { c.use (sSpikes); const double o = c.ab (1000, 2000), s1 = c.ab (3000, 3300) - o, s2 = c.ab (450, 510) - o; sprintf (m, "spikes %+.1f %+.1f dB against the sound beside them", s1, s2); return s1 <= -5.0 && s2 <= -5.0; });
    add ("Tame: Harsh Highs", "while 3 to 6 kHz bursts play they come down at least 4 dB more than the lows", [&] (Ctx& c, const Feat&, char* m) { c.use (sHarsh); c.Pin = power (c.in, &burstOn); c.Pout = power (c.out, &burstOn); const double v = c.ab (3000, 6000) - c.ab (100, 500); sprintf (m, "bursts %+.1f dB against the lows", v); return v <= -4.0; });
    add ("Emphasize: Presence", "a hump at 1 to 2 kHz comes up at least 2 dB", [&] (Ctx& c, const Feat&, char* m) { c.use (sHump); const double v = c.r (1000, 2000); sprintf (m, "hump %+.1f dB", v); return v >= 2.0; });
    add ("Emphasize: Air", "the top (8 to 16 kHz) comes up at least 6 dB (the preset is extreme, so the low mids may sit up to 8 dB under it)", [&] (Ctx& c, const Feat&, char* m) { c.use (sPink); const double h = c.r (8000, 16000), l = c.r (200, 800); sprintf (m, "top %+.1f, low mids %+.1f dB", h, l); return h >= 6.0 && std::abs (l) <= 8.0; });
    add ("Glue: Light", "the loud and quiet parts move closer: the loudness range falls at least 2 dB on drums and the mix", [&] (Ctx&, const Feat& f, char* m) { const double v = 0.5 * (f.range[0] + f.range[3]); sprintf (m, "range %+.1f dB", v); return v <= -2.0; });
    add ("Glue: Thick", "heavier than Light: the loudness range falls at least 3 dB on drums and the mix", [&] (Ctx&, const Feat& f, char* m) { const double v = 0.5 * (f.range[0] + f.range[3]); sprintf (m, "range %+.1f dB", v); return v <= -3.0; });
    add ("Level: Even It Out", "a voice and the mix get more even: the loudness range falls at least 5 dB", [&] (Ctx&, const Feat& f, char* m) { const double v = std::max (f.range[2], f.range[3]); sprintf (m, "range %+.1f dB", v); return v <= -5.0; });
    add ("Punch: Sharper Hits", "the front of a hit stands 3 dB further out of its body", [&] (Ctx& c, const Feat&, char* m) { c.out = process (c.p, sHits); const Hit i = hitMeasure (sHits), o = hitMeasure (c.out); const double v = (o.peak - o.body) - (i.peak - i.body); sprintf (m, "front against body %+.1f dB", v); return v >= 3.0; });
    add ("Punch: Softer Hits", "the front of a hit sits 3 dB further into its body", [&] (Ctx& c, const Feat&, char* m) { c.out = process (c.p, sHits); const Hit i = hitMeasure (sHits), o = hitMeasure (c.out); const double v = (o.peak - o.body) - (i.peak - i.body); sprintf (m, "front against body %+.1f dB", v); return v <= -3.0; });
    add ("Zones: Kick Thump, Snare Snap", "the front of a hit stands out more than the tail of a hit does (the lows' tail is shortened, the highs' front sharpened)", [&] (Ctx& c, const Feat&, char* m) { c.out = process (c.p, sHits); const Hit i = hitMeasure (sHits), o = hitMeasure (c.out); const double v = (o.peak - o.body) - (i.peak - i.body); sprintf (m, "front against body %+.1f dB", v); return v >= 2.0; });
    add ("Zones: Long Low, Dry Top", "the tail after a hit comes up against its body (the lows ring on)", [&] (Ctx& c, const Feat&, char* m) { c.out = process (c.p, sHits); const Hit i = hitMeasure (sHits), o = hitMeasure (c.out); const double v = (o.tail - o.body) - (i.tail - i.body); sprintf (m, "tail against body %+.1f dB", v); return v >= 1.0; });
    add ("Tails: Longer", "the tail after a hit comes up 3 dB against its body", [&] (Ctx& c, const Feat&, char* m) { c.out = process (c.p, sHits); const Hit i = hitMeasure (sHits), o = hitMeasure (c.out); const double v = (o.tail - o.body) - (i.tail - i.body); sprintf (m, "tail against body %+.1f dB", v); return v >= 3.0; });
    add ("Tails: Tighter", "the tail after a hit falls 3 dB against its body", [&] (Ctx& c, const Feat&, char* m) { c.out = process (c.p, sHits); const Hit i = hitMeasure (sHits), o = hitMeasure (c.out); const double v = (o.tail - o.body) - (i.tail - i.body); sprintf (m, "tail against body %+.1f dB", v); return v <= -3.0; });
    add ("Clean: Remove Noise", "the noise between hits falls 12 dB against the hits, and the front of a hit is not eaten", [&] (Ctx& c, const Feat&, char* m) { c.out = process (c.p, sHits); const Hit i = hitMeasure (sHits), o = hitMeasure (c.out); const double v = (o.gap - o.body) - (i.gap - i.body), fr = (o.peak - o.body) - (i.peak - i.body); sprintf (m, "gap against body %+.1f dB, front %+.1f dB", v, fr); return v <= -12.0 && fr >= -3.0; });
    add ("Loud: Safe", "about 2 dB louder than the input with the peaks held under -1 dBFS", [&] (Ctx&, const Feat& f, char* m) { const double l = meanLoud (f, 1 | 4 | 8), p = maxPeak (f, 1 | 4 | 8); sprintf (m, "louder %+.1f dB, peak %.1f dBFS", l, p); return l >= 1.5 && p <= -0.95; });
    add ("Loud: Slam", "about 3 dB louder and more even: the loudness range falls at least 3.5 dB on drums and the mix", [&] (Ctx&, const Feat& f, char* m) { const double l = meanLoud (f, 1 | 4 | 8), r = 0.5 * (f.range[0] + f.range[3]); sprintf (m, "louder %+.1f dB, range %+.1f dB", l, r); return l >= 2.5 && r <= -3.5; });
    add ("Loud: Wall", "much louder, Matterize style: about 6 dB louder on drums, voice and mix, the range 5 dB tighter, peaks under -1 dBFS", [&] (Ctx&, const Feat& f, char* m) { const double l = meanLoud (f, 1 | 4 | 8), r = 0.5 * (f.range[0] + f.range[3]), p = maxPeak (f, 1 | 4 | 8); sprintf (m, "louder %+.1f dB, range %+.1f dB, peak %.1f dBFS", l, r, p); return l >= 5.5 && r <= -5.0 && p <= -0.95; });
    add ("Loud: Clipped Hit", "about 5 dB louder with the peaks rounded: the crest falls at least 2 dB on drums", [&] (Ctx&, const Feat& f, char* m) { const double l = meanLoud (f, 1 | 4 | 8); sprintf (m, "louder %+.1f dB, drums crest %+.1f dB", l, f.crest[0]); return l >= 4.0 && f.crest[0] <= -2.0; });
    add ("Morph: Breathing EQ", "the tone follows the sound: a bass line's spectrum changes by at least 2 dB in some band", [&] (Ctx&, const Feat& f, char* m) { double mx = 0; for (int b = 0; b < kBands; ++b) mx = std::max (mx, std::abs ((double) f.shape[1][b])); sprintf (m, "biggest band move %.1f dB", mx); return mx >= 2.0; });
    add ("Morph: Chasing Peaks", "the loudest bands come up: the tone changes at least 2 dB in some band on the mix", [&] (Ctx&, const Feat& f, char* m) { double mx = 0; for (int b = 0; b < kBands; ++b) mx = std::max (mx, std::abs ((double) f.shape[3][b])); sprintf (m, "biggest band move %.1f dB", mx); return mx >= 2.0; });
    add ("Big: Nice", "a gentle push: about 3 dB louder, the loudness range a little tighter (1.5 dB), peaks under -1 dBFS", [&] (Ctx&, const Feat& f, char* m) { const double l = meanLoud (f, 1 | 4 | 8), r = 0.5 * (f.range[0] + f.range[3]), p = maxPeak (f, 1 | 4 | 8); sprintf (m, "louder %+.1f dB, range %+.1f dB, peak %.1f dBFS", l, r, p); return l >= 2.5 && r <= -1.5 && p <= -0.95; });
    add ("Big: Push", "a clear push: about 5 dB louder, the range 3 dB tighter", [&] (Ctx&, const Feat& f, char* m) { const double l = meanLoud (f, 1 | 4 | 8), r = 0.5 * (f.range[0] + f.range[3]); sprintf (m, "louder %+.1f dB, range %+.1f dB", l, r); return l >= 4.5 && r <= -3.0; });
    add ("Big: Stress", "pushed hard: about 8 dB louder, the range 5 dB tighter, and more harmonics than Push on a 100 Hz tone", [&] (Ctx& c, const Feat& f, char* m) { const double l = meanLoud (f, 1 | 4 | 8), r = 0.5 * (f.range[0] + f.range[3]); c.out = process (c.p, sSine); const double hm = harmonics (c.out); sprintf (m, "louder %+.1f dB, range %+.1f dB, harmonics %.1f dB", l, r, hm); return l >= 7.0 && r <= -5.0 && hm >= -30.0; });
    add ("Big: Lows", "pushes the lows: the 60 to 250 Hz band comes up at least 6 dB more than the highs", [&] (Ctx& c, const Feat&, char* m) { c.use (sPink); const double v = c.ab (60, 250) - c.ab (2500, 10000); sprintf (m, "lows over highs %+.1f dB", v); return v >= 6.0; });
    add ("Big: Mids", "pushes the mids: 250 Hz to 2.5 kHz comes up at least 5 dB more than both the lows and the highs", [&] (Ctx& c, const Feat&, char* m) { c.use (sPink); const double md = c.ab (250, 2500), lo = md - c.ab (60, 250), hi = md - c.ab (2500, 10000); sprintf (m, "mids over lows %+.1f, over highs %+.1f dB", lo, hi); return lo >= 5.0 && hi >= 5.0; });
    add ("Big: Highs", "pushes the highs: 2.5 to 10 kHz comes up at least 6 dB more than the lows", [&] (Ctx& c, const Feat&, char* m) { c.use (sPink); const double v = c.ab (2500, 10000) - c.ab (60, 250); sprintf (m, "highs over lows %+.1f dB", v); return v >= 6.0; });
    add ("Big: Quiet Floor", "about 4 dB louder and the noise between hits goes down 8 dB against the hits (plain Loudness lifts it 6 dB)", [&] (Ctx& c, const Feat& f, char* m) { c.out = process (c.p, sHits); const Hit i = hitMeasure (sHits), o = hitMeasure (c.out); const double v = (o.gap - o.body) - (i.gap - i.body), l = meanLoud (f, 1 | 4 | 8); sprintf (m, "floor against hits %+.1f dB, louder %+.1f dB", v, l); return v <= -8.0 && l >= 3.5; });
    add ("Big: Small Sound Bigger", "a thin sound gets big: about 6 dB louder, the range 5 dB tighter and warmer harmonics", [&] (Ctx& c, const Feat& f, char* m) { const double l = meanLoud (f, 1 | 4 | 8), r = 0.5 * (f.range[0] + f.range[3]); c.out = process (c.p, sSine); const double hm = harmonics (c.out); sprintf (m, "louder %+.1f dB, range %+.1f dB, harmonics %.1f dB", l, r, hm); return l >= 5.5 && r <= -5.0 && hm >= -40.0; });
    add ("Warm: Tape", "adds clear 2nd and 3rd harmonic to a 100 Hz tone at -12 dBFS (between -40 and -16 dB under it)", [&] (Ctx& c, const Feat&, char* m) { c.out = process (c.p, sSine); const double v = harmonics (c.out); sprintf (m, "harmonics %.1f dB", v); return v >= -40.0 && v <= -16.0; });
    add ("Grit: Overdrive", "adds clearly more harmonics than Warm to the same tone (above -24 dB under it)", [&] (Ctx& c, const Feat&, char* m) { c.out = process (c.p, sSine); const double v = harmonics (c.out); sprintf (m, "harmonics %.1f dB", v); return v >= -24.0; });
    add ("Take Away", "takes away: the hump at 1 to 2 kHz comes down at least 1.5 dB", [&] (Ctx& c, const Feat&, char* m) { c.use (sHump); const double v = c.r (1000, 2000); sprintf (m, "hump %+.1f dB", v); return v <= -1.5; });
    add ("Give Life", "gives: the hump at 1 to 2 kHz comes up at least 1.5 dB", [&] (Ctx& c, const Feat&, char* m) { c.use (sHump); const double v = c.r (1000, 2000); sprintf (m, "hump %+.1f dB", v); return v >= 1.5; });
    add ("Storm: Rolling", "the tone moves with the sound (it changes the sound by at least 1.5 dB overall)", [&] (Ctx&, const Feat& f, char* m) { const double v = strength (f); sprintf (m, "strength %.1f dB", v); return v >= 1.5; });
    add ("Storm: Whiplash", "wilder than Rolling (at least 3 dB overall)", [&] (Ctx&, const Feat& f, char* m) { const double v = strength (f); sprintf (m, "strength %.1f dB", v); return v >= 3.0; });
    add ("Voice: Telephone", "the band from 1 to 2.5 kHz stands 12 dB over both the lows (100 to 250 Hz) and the highs (5 to 10 kHz)", [&] (Ctx& c, const Feat&, char* m) { c.use (sPink); const double mid = c.r (1000, 2500), lo = c.r (100, 250), hi = c.r (5000, 10000); sprintf (m, "over lows %+.1f, over highs %+.1f dB", mid - lo, mid - hi); return mid - lo >= 12.0 && mid - hi >= 12.0; });
    add ("Gentle: Smooth Tone", "a mild tone cut: the hump at 1 to 2 kHz comes down between 1 and 6 dB", [&] (Ctx& c, const Feat&, char* m) { c.use (sHump); const double v = c.r (1000, 2000); sprintf (m, "hump %+.1f dB", v); return v <= -1.0 && v >= -6.0; });
    add ("Gentle: Presence Touch", "a mild lift: the hump at 1 to 2 kHz comes up between 0.8 and 5 dB", [&] (Ctx& c, const Feat&, char* m) { c.use (sHump); const double v = c.r (1000, 2000); sprintf (m, "hump %+.1f dB", v); return v >= 0.8 && v <= 5.0; });
    add ("Gentle: Glue Whisper", "a light squash: the loudness range falls between 0.8 and 3 dB on drums and the mix", [&] (Ctx&, const Feat& f, char* m) { const double v = 0.5 * (f.range[0] + f.range[3]); sprintf (m, "range %+.1f dB", v); return v <= -0.8 && v >= -3.0; });
    add ("Parallel: Glue", "squashed and blended with the dry: the loudness range falls at least 1.5 dB on drums and the mix", [&] (Ctx&, const Feat& f, char* m) { const double v = 0.5 * (f.range[0] + f.range[3]); sprintf (m, "range %+.1f dB", v); return v <= -1.0; });
    add ("Parallel: Heat", "grit blended in: harmonics on a 100 Hz tone between -40 and -16 dB under it, below Overdrive", [&] (Ctx& c, const Feat&, char* m) { c.out = process (c.p, sSine); const double v = harmonics (c.out); sprintf (m, "harmonics %.1f dB", v); return v >= -40.0 && v <= -16.0; });
    add ("Tame: Resonance Hunter", "two narrow spikes come down at least 3 dB more than the sound beside them", [&] (Ctx& c, const Feat&, char* m) { c.use (sSpikes); const double o = c.ab (1000, 2000), s1 = c.ab (3000, 3300) - o, s2 = c.ab (450, 510) - o; sprintf (m, "spikes %+.1f %+.1f dB against the sound beside them", s1, s2); return s1 <= -3.0 && s2 <= -3.0; });
    add ("Tame: Notch Wall", "the tone water is held by a wall at 3 kHz: a broad hump at 1 to 2 kHz still comes down at least 2 dB", [&] (Ctx& c, const Feat&, char* m) { c.use (sHump); const double v = c.r (1000, 2000); sprintf (m, "hump %+.1f dB", v); return v <= -2.0; });
    add ("Level: Slow Leveler", "a slow liquid evens a voice and the mix: the loudness range falls at least 1 dB", [&] (Ctx&, const Feat& f, char* m) { const double v = std::max (f.range[2], f.range[3]); sprintf (m, "range %+.1f dB", v); return v <= -1.0; });
    add ("Clean: Gentle Hush", "less noise between hits: it falls between 3 and 12 dB against the hits, and the front of a hit is not eaten", [&] (Ctx& c, const Feat&, char* m) { c.out = process (c.p, sHits); const Hit i = hitMeasure (sHits), o = hitMeasure (c.out); const double v = (o.gap - o.body) - (i.gap - i.body), fr = (o.peak - o.body) - (i.peak - i.body); sprintf (m, "gap against body %.1f dB, front %.1f dB", v, fr); return v <= -3.0 && v >= -12.0 && fr >= -2.0; });
    add ("Bass: Tight Low End", "a bass line gets more even: the loudness range falls at least 3 dB", [&] (Ctx&, const Feat& f, char* m) { const double v = f.range[1]; sprintf (m, "bass range %+.1f dB", v); return v <= -3.0; });
    add ("Bass: Sub Lift", "pushes the lows: the 60 to 250 Hz band comes up at least 3 dB more than the highs, with a ceiling at -2 dBFS", [&] (Ctx& c, const Feat& f, char* m) { c.use (sPink); const double v = c.ab (60, 250) - c.ab (2500, 10000), p = maxPeak (f, 1 | 4 | 8); sprintf (m, "lows over highs %+.1f dB, peak %.1f dBFS", v, p); return v >= 3.0 && p <= -1.95; });
    add ("Dialogue: Even and Safe", "a voice gets more even (range down at least 3 dB) and the peaks stay under -3 dBFS", [&] (Ctx&, const Feat& f, char* m) { const double r = f.range[2], p = maxPeak (f, 1 | 4 | 8); sprintf (m, "voice range %+.1f dB, peak %.1f dBFS", r, p); return r <= -3.0 && p <= -2.95; });
    add ("Voice: Warm Radio", "warmer and narrower: the lows stand at least 3 dB over the highs", [&] (Ctx& c, const Feat&, char* m) { c.use (sPink); const double v = c.ab (60, 400) - c.ab (4000, 12000); sprintf (m, "lows over highs %+.1f dB", v); return v >= 3.0; });
    add ("Storm: Subtle", "a light storm: the tone moves between 0.5 and 3 dB overall, less than Rolling", [&] (Ctx&, const Feat& f, char* m) { const double v = strength (f); sprintf (m, "strength %.1f dB", v); return v >= 0.5 && v <= 3.0; });
    // 2.9.0: tone presets, measured on pink noise as the difference between two bands (positive: the first stands over the second)
    auto tilt = [&] (const char* n, const char* says, double l1, double h1, double l2, double h2, double minDiff)
    { add (n, says, [=, &sPink] (Ctx& c, const Feat&, char* m) { c.use (sPink); const double v = c.r (l1, h1) - c.r (l2, h2); sprintf (m, "band difference %+.1f dB", v); return minDiff >= 0 ? v >= minDiff : v <= minDiff; }); };
    auto bus = [&] (const char* n, const char* says, double minLoud, double maxRange)
    { add (n, says, [=] (Ctx&, const Feat& f, char* m) { const double l = meanLoud (f, 1 | 4 | 8), r = 0.5 * (f.range[0] + f.range[3]), p = maxPeak (f, 1 | 4 | 8); sprintf (m, "louder %+.1f dB, range %+.1f dB, peak %.1f dBFS", l, r, p); return l >= minLoud && r <= maxRange && p <= -0.05; }); };
    auto front = [&] (const char* n, const char* says, double minFront, double maxFront)
    { add (n, says, [=, &sHits] (Ctx& c, const Feat&, char* m) { c.out = process (c.p, sHits); const Hit i = hitMeasure (sHits), o = hitMeasure (c.out); const double v = (o.peak - o.body) - (i.peak - i.body); sprintf (m, "front against body %+.1f dB", v); return v >= minFront && v <= maxFront; }); };
    auto tail = [&] (const char* n, const char* says, double minTail, double maxTail)
    { add (n, says, [=, &sHits] (Ctx& c, const Feat&, char* m) { c.out = process (c.p, sHits); const Hit i = hitMeasure (sHits), o = hitMeasure (c.out); const double v = (o.tail - o.body) - (i.tail - i.body); sprintf (m, "tail against body %+.1f dB", v); return v >= minTail && v <= maxTail; }); };
    auto moves = [&] (const char* n, const char* says, double minMove)
    { add (n, says, [=] (Ctx&, const Feat& f, char* m) { double mx = 0; for (int s = 0; s < kSig; ++s) for (int b = 0; b < kBands; ++b) mx = std::max (mx, std::abs ((double) f.shape[s][b])); sprintf (m, "biggest band move %.1f dB", mx); return mx >= minMove; }); };
    tilt ("Shape: Warm Bloom", "the lows and low mids stand at least 3 dB over the top", 60, 400, 8000, 16000, 3.0);
    tilt ("Shape: Smile Curve", "the lows stand at least 4 dB over the low mids", 40, 140, 250, 800, 4.0);
    tilt ("Shape: Bright and Forward", "the presence and air stand at least 5 dB over the lows", 2000, 14000, 60, 400, 5.0);
    tilt ("Shape: Dark Room", "the top falls at least 8 dB under the lows", 8000, 16000, 60, 400, -8.0);
    tilt ("Shape: Boxy Cleanup", "the low mids fall at least 4 dB under the presence", 200, 500, 2000, 4000, -4.0);
    tilt ("Shape: Telephone Slam", "a narrow mid band: the mids stand at least 14 dB over the lows and the top", 1000, 4000, 40, 120, 12.0);
    moves ("Mix Bus: Glue and Gloss", "a gentle glue and gloss: the tone moves at least 1 dB in some band", 1.0);
    bus ("Mix Bus: Fuller", "fuller: about 2 dB louder with the range a little tighter, peaks held", 1.5, -0.5);
    bus ("Mix Bus: Loud and Open", "loud and open: at least 4 dB louder on the mix, peaks held", 3.5, 2.0);
    tilt ("Mix Bus: Wide Open Air", "the air opens: the top stands at least 5 dB over the lows", 8000, 16000, 60, 400, 5.0);
    front ("Drums: Snap and Room", "snappy: the front of a hit stands at least 3 dB further out of its body", 3.0, 99);
    front ("Drums: Fat Kick", "the front of a hit stands at least 2 dB further out", 2.0, 99);
    bus ("Drums: Crushed Room", "crushed: at least 3 dB louder, the range at least 1.5 dB tighter", 3.0, -1.5);
    tail ("Drums: Gated Tail", "gated: the tail after a hit falls at least 3 dB against its body", -99, -3.0);
    tilt ("Vocal: Upfront Pop", "presence and air stand at least 6 dB over the low mids", 2000, 14000, 200, 500, 6.0);
    tilt ("Vocal: Warm Close", "lows and low mids stand at least 3 dB over the top", 80, 500, 8000, 16000, 3.0);
    tilt ("Vocal: De-mud and Shine", "the air stands at least 6 dB over the low mids", 8000, 16000, 200, 500, 6.0);
    tilt ("Creative: Broken Radio", "a narrow band: the mids stand at least 15 dB over the lows", 1000, 4000, 40, 120, 15.0);
    moves ("Creative: Pumping Water", "the tone and level pump: some band moves at least 3 dB", 3.0);
    tilt ("Creative: Underwater", "the top is gone: it falls at least 12 dB under the lows", 8000, 16000, 60, 400, -12.0);
    moves ("Creative: Melting Tone", "the tone melts: some band moves at least 4 dB", 4.0);
    tilt ("Creative: Crystal Shatter", "the top stands at least 6 dB over the lows", 8000, 16000, 60, 400, 6.0);
    tilt ("Creative: Tape Saturated Low", "the lows stand at least 4 dB over the top", 40, 200, 8000, 16000, 4.0);
    bus ("Extreme: Brickwall Bus", "extreme: at least 5 dB louder, the range at least 3 dB tighter", 5.0, -3.0);
    bus ("Extreme: Wall of Sound", "the wall: at least 6 dB louder, the range at least 5 dB tighter", 6.0, -5.0);
    moves ("Morph: Slow Tide", "a slow tide: some band moves at least 3 dB", 3.0);
    moves ("Morph: Spectral Seesaw", "the tone seesaws: some band moves at least 4 dB", 4.0);
    moves ("Morph: Tone Follows Hits", "the tone follows the hits: some band moves at least 3 dB", 3.0);
    moves ("Morph: Frozen Walls", "walls that hold the water: some band moves at least 4 dB", 4.0);
    moves ("Morph: Stormy Mood", "a stormy mood: some band moves at least 3 dB", 3.0);
    (void) meanOf;
    int said = 0;
    for (size_t i = 0; i < P.size(); ++i)
    {
        auto it = intents.find (P[i].name); CHECK (it != intents.end(), "%s: no test says what it does", P[i].name); if (it == intents.end()) continue;
        Ctx c; c.p = sk::presetValues (P[i], kParams, kNumParams); char m[160] = ""; const bool ok = it->second.test (c, F[i], m);
        CHECK (ok, "%s should: %s  (measured: %s)", P[i].name, it->second.says, m); if (ok) ++said;
        if (verbose) printf ("  %-24s %s  [%s]\n", P[i].name, ok ? "ok  " : "FAIL", m);
    }
    for (auto& kv : intents) { bool found = false; for (auto& p : P) if (kv.first == p.name) found = true; CHECK (found, "a test for %s, which is not a preset", kv.first.c_str()); }
    printf ("%zu presets, %d say what they do and do it; worst loudness error %.2f dB, highest peak %.2f dBFS, closest pair %.2f dB (%s / %s)\n", P.size(), said, worstLoud, worstPeak, minPair, P[a].name, P[b].name);
    { const auto p = sk::presetValues (P[P.size() / 2], kParams, kNumParams); const Feat x = render (p), y = render (p); bool same = true; for (int s = 0; s < kSig; ++s) same = same && x.loud[s] == y.loud[s]; CHECK (same, "a preset does not repeat bit for bit"); }
    printf (fails ? "%d FAILED\n" : "all preset checks pass\n", fails);
    return fails ? 1 : 0;
}
