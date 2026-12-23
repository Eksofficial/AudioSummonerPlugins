// Afterimage test (offline, synthetic signals; it cannot say how it sounds).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Ashes/Source plugins/instruments/Ashes/tests/image_test.cpp -o /tmp/image_test && /tmp/image_test
#include "AshesDsp.h"
#include <chrono>
#include <ctime>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>
using namespace ash;

static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
using Vec = std::vector<float>;

struct Fx
{
    std::unique_ptr<Dsp> d; Vec p; double sr; bool effect; long long at = 0; bool playing = false; double bpm = 120.0;
    Vec L, R; int block = 64;
    explicit Fx (double rate = 48000.0, bool asEffect = true) : sr (rate), effect (asEffect)
    {
        if (asEffect) d = std::make_unique<FxDsp>(); else d = std::make_unique<Dsp>();
        for (int i = 0; i < kNumParams; ++i) p.push_back ((asEffect ? fxParams() : kParams)[i].def);
        d->prepare (sr); d->regenerate (7); d->setParams (p.data());
    }
    void set (int i, double v) { p[(size_t) i] = (float) v; }
    // the plain picture: the afterimage alone, no echo, no hits, no noise, no spread
    void plain() { set (pImgMix, 100); set (pImgEcho, 0); set (pImgHits, 0); set (pImgBreath, 0); set (pImgSpread, 0); }
    void restart() { d->setParams (p.data()); d->reset(); at = 0; }
    void run (int n, const std::function<double (long long)>& x, const std::function<void (long long)>& each = {})
    {
        double out[8];
        for (int i = 0; i < n; ++i, ++at)
        {
            if (i % block == 0) { d->setTransport (bpm, at / sr * bpm / 60.0, playing); d->setParams (p.data()); }
            const double v = x ? x (at) : 0.0;
            if (each) each (at);
            d->process (v, v, out); L.push_back ((float) out[0]); R.push_back ((float) out[1]);
        }
    }
};
static double rms (const Vec& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b && i < x.size(); ++i) e += (double) x[i] * x[i]; return std::sqrt (e / std::max<double> (1, (double) (b - a))); }
static double db (double x) { return 20 * std::log10 (x + 1e-12); }
static double magAt (const Vec& x, size_t a, size_t n, double hz, double sr)
{
    double re = 0, im = 0, w = 0; const double c = 2 * M_PI * hz / sr;
    for (size_t i = 0; i < n; ++i) { const double h = 0.5 - 0.5 * std::cos (2 * M_PI * i / n); re += h * x[a + i] * std::cos (c * i); im += h * x[a + i] * std::sin (c * i); w += h; }
    return 2 * std::sqrt (re * re + im * im) / w;
}
static double findHz (const Vec& x, size_t a, size_t n, double guess, double sr)
{
    double best = 0, bf = guess, span = 0.03, step = 0.002;
    for (int pass = 0; pass < 4; ++pass) { const double c = bf; for (double f = c * (1 - span); f <= c * (1 + span); f += c * step) { const double m = magAt (x, a, n, f, sr); if (m > best) { best = m; bf = f; } } span = step * 1.5; step /= 8; best = 0; }
    return bf;
}

// This thread's own CPU time, so other work on the machine does not count.
static std::chrono::duration<double> cpuNow() { timespec t; clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t); return std::chrono::duration<double> ((double) t.tv_sec + 1e-9 * (double) t.tv_nsec); }

int main()
{
    auto sine = [] (double hz, double sr, double a) { return [=] (long long i) { return a * std::sin (2 * M_PI * hz * i / sr); }; };
    auto chord = [] (double sr) { return [=] (long long i) { double s = 0; for (int k = 1; k <= 45; ++k) s += std::sin (2 * M_PI * 131.3 * k * (1 + 0.002 * k) * i / sr + k * k) / std::sqrt ((double) k); return 0.06 * s; }; };

    std::printf ("1. pitch at Warp 0 (cents off), each rate\n");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (double hz : { 82.4, 220.0, 440.0, 1234.5, 5000.0 })
        {
            Fx f (sr); f.plain(); f.set (pImgSmear, 50); f.restart(); f.run ((int) (sr * 1.2), sine (hz, sr, 0.3));
            const size_t a = (size_t) (sr * 0.6), n = (size_t) (sr * 0.5);
            const double got = findHz (f.L, a, n, hz, sr), ct = 1200 * std::log2 (got / hz), lv = db (magAt (f.L, a, n, got, sr) / 0.3);
            std::printf ("  %6.0f Hz at %5.0f: %+.2f ct, level %+.2f dB\n", hz, sr, ct, lv);
            CHECK (std::abs (ct) < 3.0, "%.0f Hz at %.0f: %.2f cents", hz, sr, ct); CHECK (std::abs (lv) < 1.0, "%.0f Hz level %.2f dB", hz, lv);
        }

    std::printf ("2. tone count\n");
    for (int t : { 1, 3, 8, 20, 33 })
    {
        Fx f; f.plain(); f.set (pImgTones, t); f.set (pImgSmear, 0); f.restart(); f.run (48000, chord (48000));
        const int n = f.d->image().tonesOf (0);
        // counted in the sound too: peaks of a long spectrum
        int heard = 0; const size_t a = 24000, len = 19200; double mx = 0; Vec m; for (double hz = 60; hz < 9000; hz += 2.5) { m.push_back ((float) magAt (f.L, a, len, hz, 48000)); mx = std::max (mx, (double) m.back()); }
        for (size_t i = 2; i + 2 < m.size(); ++i) if (m[i] > mx * 0.012 && m[i] > m[i - 1] && m[i] >= m[i + 1] && m[i] > m[i - 2] && m[i] > m[i + 2]) ++heard;
        std::printf ("  Tones %2d: %d set, %d heard, rms %.1f dB\n", t, n, heard, db (rms (f.L, 24000, 48000)));
        CHECK (n == t, "Tones %d gives %d", t, n); CHECK (heard <= t && heard >= t * 0.8, "Tones %d: %d heard", t, heard);
    }

    std::printf ("3. snapshots on the clock\n");
    for (int block : { 64, 37, 512 })
        for (int div : { 4, 6, 9 })
        {
            Fx f; f.block = block; f.plain(); f.set (pImgClock, icDiv + div - 2); f.playing = true; f.bpm = 131.0; f.restart();
            std::vector<long long> got; int last = 0;
            f.run (48000 * 4, sine (300, 48000, 0.2), [&] (long long t) { const int c = f.d->image().snapCount(); if (c != last) { last = c; got.push_back (t - 1 - kLag); } });
            const double step = divBeats (div - 2) * 60.0 / 131.0 * 48000.0; double worst = 0;
            // the first sample at or after the beat (the engine allows a millionth of a beat for a host's rounding)
            for (size_t i = 0; i < got.size(); ++i) worst = std::max (worst, std::abs (got[i] - std::ceil (i * step - 1.0e-6 * 60.0 / 131.0 * 48000.0 * divBeats (div - 2))));
            std::printf ("  %-6s blocks of %3d: %zu snapshots, worst %.0f samples off\n", kClockChoices[icDiv + div - 2], block, got.size(), worst);
            CHECK (worst == 0 && got.size() == (size_t) (48000 * 4 / step) + 1, "clock: %zu snapshots, %.1f off", got.size(), worst);
        }
    {
        Fx f; f.plain(); f.set (pImgClock, icHits); f.restart(); std::vector<long long> got; int last = 0;
        f.run (48000 * 2, [] (long long i) { const long long k = i % 24000; return 0.6 * std::exp (-k / 4000.0) * std::sin (2 * M_PI * 500 * k / 48000.0); }, [&] (long long t) { const int c = f.d->image().snapCount(); if (c != last) { last = c; got.push_back (t); } });
        std::printf ("  Hits: 4 strikes, %zu snapshots\n", got.size()); CHECK (got.size() == 4, "Hits: %zu for 4 strikes", got.size());
    }

    std::printf ("4. the echo: every repeat has fewer tones\n");
    for (int loss : { 0, 30, 60, 100 })
    {
        Fx f; f.plain(); f.set (pImgSmear, 0); f.set (pImgEcho, 90); f.set (pImgEchoTime, 200); f.set (pImgLoss, loss); f.restart(); f.run (48000 * 3, chord (48000));
        std::printf ("  Loss %3d:", loss); int prev = 99; bool ok = true;
        for (int k = 0; k < kIL; ++k) { const int n = f.d->image().tonesOf (k); std::printf (" %d", n); if (k > 0 && loss > 0 && ! (n < prev || n == 3)) ok = false; if (loss == 0 && n != 33) ok = false; prev = n; }
        std::printf ("\n"); CHECK (ok, "Loss %d: not fewer each time", loss);
    }
    {   // one short burst comes back at the echo's time
        Fx f; f.plain(); f.set (pImgSlice, 20); f.set (pImgSmear, 5); f.set (pImgEcho, 80); f.set (pImgEchoTime, 400); f.set (pImgLoss, 50); f.restart();
        auto c = chord (48000); f.run (48000 * 3, [&] (long long i) { return i < 4800 ? c (i) : 0.0; });
        std::printf ("  a 100 ms burst, level at each repeat:"); double prev = 1; bool ok = true;
        for (int k = 0; k < 6; ++k) { const size_t a = (size_t) (k * 19200 + 3400); const double on = rms (f.L, a, a + 3000), off = rms (f.L, a + 9600, a + 12600); std::printf (" %.1f/%.0f", db (on), db (off)); ok = ok && on > 20 * off && on < prev * 1.05; prev = on; }
        std::printf (" dB (on / between)\n"); CHECK (ok, "the repeats do not stand apart or do not fall");
    }

    std::printf ("5. Freeze holds\n");
    for (int e : { 0, 60 })
    {
        Fx f; f.plain(); f.set (pImgEcho, e); f.restart(); auto c = chord (48000); f.run (48000, c); f.set (pImgFreeze, 1); f.run (48000 * 9, {});
        double lo = 1e9, hi = 0; for (int s = 5; s < 10; ++s) { const double r = rms (f.L, (size_t) s * 48000, (size_t) (s + 1) * 48000); lo = std::min (lo, r); hi = std::max (hi, r); }
        std::printf ("  Echo %d: %.2f dB, moves %.2f dB over 5 s of silence\n", e, db (hi), db (hi / lo)); CHECK (hi > 0.01 && db (hi / lo) < 0.3, "Freeze moves %.2f dB", db (hi / lo));
        if (e == 0)
        {   // saved and restored
            const auto x = f.d->saveExtra(); Fx g; g.p = f.p; CHECK (g.d->loadExtra (x), "loadExtra refused"); g.run (48000 * 2, {});
            const double a = rms (f.L, 48000 * 8, 48000 * 9), b = rms (g.L, 48000, 48000 * 2); std::printf ("  restored from the session: %.2f dB against %.2f, %zu characters\n", db (b), db (a), x.size());
            CHECK (std::abs (db (b / a)) < 0.3, "restored picture level"); f.d->reset(); f.L.clear(); f.run (48000 * 2, {}); CHECK (std::abs (db (rms (f.L, 48000, 96000) / a)) < 0.3, "a restart loses the held picture");
        }
    }

    std::printf ("6. silence in, silence out; latency\n");
    {
        Fx f; f.set (pImgEcho, 100); f.set (pImgBreath, 100); f.set (pImgHits, 100); f.restart(); f.run (96000, {}); double pk = 0; for (auto x : f.L) pk = std::max (pk, (double) std::abs (x)); CHECK (pk == 0.0, "silence gives %g", pk);
        auto c = chord (48000); f.set (pImgSmear, 100); f.set (pImgEchoTime, 100); f.run (48000, c); f.run (48000 * 6, {}); const double t = rms (f.L, f.L.size() - 24000, f.L.size()); std::printf ("  after the sound stops: %.0f dB\n", db (t)); CHECK (t < 1e-5, "does not end: %.1f dB", db (t));
        f.set (pImgClock, icHits); f.run (48000, c); f.run (48000 * 6, {}); CHECK (rms (f.L, f.L.size() - 24000, f.L.size()) < 1e-5, "Hits does not end");
        for (double sr : { 44100.0, 48000.0, 96000.0 })
            for (bool on : { false, true })
            {
                Fx g (sr); g.set (pImage, on ? 1 : 0); g.set (pImgMix, 0); g.restart(); g.run (9000, {}); g.L.clear(); const long long t0 = g.at + 1000; g.run (4000, [&] (long long i) { return i == t0 ? 0.5 : 0.0; });
                size_t m = 0; for (size_t i = 0; i < g.L.size(); ++i) if (std::abs (g.L[i]) > std::abs (g.L[m])) m = i;
                const int lat = (int) m - 1000; std::printf ("  %.0f, Afterimage %s: dry arrives after %d samples (%.2f ms), reported %d, level %.3f\n", sr, on ? "on" : "off", lat, lat / sr * 1000, g.d->getLatencySamples(), g.L[m]); CHECK (lat == g.d->getLatencySamples(), "latency"); CHECK (std::abs (g.L[m] - 0.5) < 0.01, "dry level");
            }
    }

    std::printf ("7. blocks, seeds, random settings, clicks\n");
    {
        auto c = chord (48000); auto render = [&] (int block, unsigned seed) { Fx f; f.block = block; f.d->regenerate (seed); f.playing = true; f.set (pImgClock, icDiv + 4); f.set (pImgWarp, 40); f.set (pImgSpread, 80); f.set (pImgEcho, 80); f.restart(); f.run (48000 * 2, [&] (long long i) { return c (i) * (0.6 + 0.4 * std::sin (i * 0.0003)); }); return f.L; };
        const auto a = render (64, 7), b = render (333, 7), e = render (64, 8); double d = 0, d2 = 0; for (size_t i = 0; i < a.size(); ++i) { d = std::max (d, (double) std::abs (a[i] - b[i])); d2 = std::max (d2, (double) std::abs (a[i] - e[i])); }
        std::printf ("  blocks of 64 against 333: %g apart; another seed: %g\n", d, d2); CHECK (d < 1e-6 && d2 > 0.01, "block size or seed");
        for (double sr : { 44100.0, 48000.0, 96000.0 })
            for (int fx = 0; fx < 2; ++fx)
            {
                Fx f (sr, fx == 1); sk::Rng r; r.seed ((unsigned) (sr + fx)); double pk = 0; bool ok = true;
                for (int k = 0; k < 60; ++k)
                {
                    for (int i = 0; i < kNumParams; ++i) if (r.uni() < 0.3 && i != pOutput && i != pCeiling) f.p[(size_t) i] = kParams[i].lo + (float) r.uni() * (kParams[i].hi - kParams[i].lo);
                    if (k & 1) f.set (pImage, 1); f.playing = r.uni() < 0.5; f.bpm = 40 + 200 * r.uni();
                    if (r.uni() < 0.5) f.d->midiEvent (1, 1, 30 + (int) (r.uni() * 60), 100); if (r.uni() < 0.3) f.d->midiEvent (3, 1, 0, 0); f.d->midiEvent (5, 1, (int) (r.uni() * 16383), 0);
                    f.L.clear(); f.R.clear(); f.run (6000, [&] (long long) { return r.bip() * 0.8; }); for (size_t i = 0; i < f.L.size(); ++i) { ok = ok && std::isfinite (f.L[i]) && std::isfinite (f.R[i]); pk = std::max ({ pk, (double) std::abs (f.L[i]), (double) std::abs (f.R[i]) }); }
                }
                CHECK (ok && pk <= 0.9662, "random at %.0f: peak %.3f", sr, pk);
            }
        // a steady sine in, switches thrown: the largest step between samples stays near the sound's own
        Fx f; f.plain(); f.set (pImgSmear, 40); f.restart(); auto s = sine (300, 48000, 0.25); f.run (48000, s); auto jump = [&] (size_t a) { double m = 0; for (size_t i = a + 2; i < f.L.size(); ++i) m = std::max (m, (double) std::abs (f.L[i] - 2 * f.L[i - 1] + f.L[i - 2])); return m; };
        const double base = jump (24000); double worst = 0; const size_t from = f.L.size();
        for (auto [i, v] : std::vector<std::pair<int, float>> { { pImage, 0 }, { pImage, 1 }, { pImgFreeze, 1 }, { pImgTones, 3 }, { pImgFreeze, 0 }, { pImgMix, 20 }, { pImgMix, 100 }, { pImgEcho, 60 }, { pImgEcho, 0 }, { pImgShift, 1 }, { pImgSpread, 100 }, { pImgWarp, 30 } }) { f.set (i, v); f.run (7200, s); }
        worst = jump (from); std::printf ("  switches: largest bend in the wave %.5f against %.5f steady\n", worst, base); CHECK (worst < base * 6, "a click: %.4f against %.4f", worst, base);
    }

    std::printf ("8. notes\n");
    {
        auto c = chord (48000); Fx f; f.plain(); f.set (pImgTones, 12); f.restart(); for (int n : { 57, 61, 64 }) f.d->midiEvent (1, 1, n, 100); f.run (96000, c);   // A major
        Afterimage::View v; f.d->image().fillView (v); double worst = 0; for (int i = 0; i < v.lay[0].n; ++i) { if (v.lay[0].a[(size_t) i] < 0.003) continue; double b = 99; for (int n : { 57, 61, 64 }) { double d = v.lay[0].st[(size_t) i] - n; d -= 12 * std::round (d / 12); b = std::min (b, std::abs (d)); } worst = std::max (worst, b); }
        std::printf ("  Tune: every tone within %.2f cents of the chord\n", worst * 100); CHECK (worst < 0.05, "Tune: %.2f st off", worst);
        Fx g; g.plain(); g.set (pImgNotes, inPlay); g.set (pImgSmear, 50); g.restart(); g.run (48000, sine (440, 48000, 0.3)); const double idle = rms (g.L, 24000, 48000); g.set (pImgFreeze, 1); g.run (4800, {}); g.d->midiEvent (1, 1, 67, 127); g.run (48000, {}); const double hz = findHz (g.L, 60000, 36000, 440 * std::exp2 (7 / 12.0), 48000);
        g.d->midiEvent (2, 1, 67, 0); g.run (96000, {}); const double end = rms (g.L, g.L.size() - 4800, g.L.size());
        std::printf ("  Play: silent before a note (%.0f dB), G4 plays A4 at %.2f Hz (%.2f wanted), after it %.0f dB\n", db (idle), hz, 440 * std::exp2 (7 / 12.0), db (end)); CHECK (idle < 1e-4 && end < 1e-4 && std::abs (1200 * std::log2 (hz / (440 * std::exp2 (7 / 12.0)))) < 3, "Play");
        Fx q (48000, false); q.set (pImage, 1); q.plain(); q.restart(); q.d->midiEvent (1, 1, 60, 100); q.run (96000, {}); std::printf ("  Ashes: the pages through the image %.1f dB\n", db (rms (q.L, 48000, 96000))); CHECK (rms (q.L, 48000, 96000) > 0.01, "the instrument's image is silent");
        Fx h (48000, false); h.set (pImage, 1); h.restart(); h.run (96000, c); CHECK (rms (h.L, 48000, 96000) > 0.01, "Ashes: the input bus is not heard with Afterimage on");
    }
    {   // a surround track
        auto d = std::make_unique<FxDsp>(); Vec p; for (int i = 0; i < kNumParams; ++i) p.push_back (fxParams()[i].def); p[pImage] = 0; d->prepare (48000); d->setParams (p.data()); d->reset(); d->setOutput (sk::OutMode::surround71, 0);
        const int lat = d->getLatencySamples(); double err = 0; sk::Rng r; std::vector<std::array<double, 8>> in; auto c = [&] { std::array<double, 8> x; for (auto& y : x) y = 0.2 * r.bip(); return x; };
        double out[8]; for (int i = 0; i < 20000; ++i) { in.push_back (c()); d->processMulti (in.back().data(), 8, out); if (i > 9000) for (int k = 0; k < 8; ++k) err = std::max (err, std::abs (out[k] - in[(size_t) (i - lat)][(size_t) k])); }
        CHECK (err < 1e-3, "7.1 dry off by %g", err); p[pImage] = 1; p[pImgMix] = 100; p[pImgHits] = 0; double e[8] {}; auto ch = chord (48000);
        for (int i = 0; i < 144000; ++i) { if (i % 64 == 0) d->setParams (p.data()); std::array<double, 8> x {}; x[2] = ch (i); d->processMulti (x.data(), 8, out); if (i > 96000) for (int k = 0; k < 8; ++k) e[k] += out[k] * out[k] / 48000; }
        std::printf ("  7.1, a voice in the centre, image alone:"); for (double x : e) std::printf (" %.0f", db (std::sqrt (x))); std::printf (" dB (L R C LFE Ls Rs Lsr Rsr); dry error %g\n", err); CHECK (e[0] > 1e-5 && e[4] > 1e-6 && e[2] < 1e-7, "7.1 image");
    }

    std::printf ("9. CPU (one core, share of real time)\n");
    for (double sr : { 44100.0, 96000.0 })
        for (int w = 0; w < 5; ++w)
        {
            Fx f (sr); const char* what[] = { "Afterimage off", "defaults", "worst: slice 10 ms, 8 full repeats", "worst, Play, 6 notes", "defaults, Play, 6 notes" };
            if (w == 0) f.set (pImage, 0); if (w == 2 || w == 3) { f.set (pImgSlice, 10); f.set (pImgEcho, 100); f.set (pImgLoss, 0); f.set (pImgBreath, 100); f.set (pImgWarp, 50); f.set (pImgWave, 2); f.set (pImgSpread, 100); f.set (pImgEchoTime, 100); }
            if (w >= 3) f.set (pImgNotes, inPlay);
            f.restart(); if (w >= 3) for (int n : { 48, 52, 55, 60, 64, 67 }) f.d->midiEvent (1, 1, n, 100);
            auto c = chord (sr); Vec in; for (int i = 0; i < (int) sr; ++i) in.push_back ((float) c (i)); f.run ((int) sr, [&] (long long i) { return in[(size_t) (i % (long long) in.size())]; });
            double worst = 0; const auto t0 = cpuNow(); double out[8]; const int n = (int) (sr * 2);
            for (int i = 0; i < n; i += 128) { const auto a = cpuNow(); f.d->setParams (f.p.data()); for (int j = 0; j < 128; ++j) { const double x = in[(size_t) ((i + j) % (int) sr)]; f.d->process (x, x, out); } worst = std::max (worst, std::chrono::duration<double> (cpuNow() - a).count()); }
            const double t = std::chrono::duration<double> (cpuNow() - t0).count() / 2.0; std::printf ("  %5.0f %-36s %5.2f %%, worst block of 128: %4.1f %%\n", sr, what[w], t * 100, worst / (128 / sr) * 100); CHECK (t < (w == 3 ? 0.85 : 0.35), "CPU %.2f", t);
        }
    std::printf ("%d checks, %d failed\n", checks, fails); return fails != 0;
}
