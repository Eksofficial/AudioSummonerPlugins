// The pitch wheel: it must bend what you hear by two semitones, once, in every method and in every way Afterimage takes the notes.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Ashes/Source plugins/instruments/Ashes/tests/bend_test.cpp -o /tmp/bend_test
#include "AshesDsp.h"
#include <complex>
#include <cstdio>
#include <memory>
#include <thread>
using namespace ash;
static const double sr = 48000.0;
// the loudest frequency from lo to hi: a Hann-windowed scan, then a parabola
static double peak (const std::vector<float>& x, double lo, double hi)
{
    const int n = (int) x.size(); double best = -1, at = 0;
    auto mag = [&] (double f) { double re = 0, im = 0; const std::complex<double> w = std::polar (1.0, -6.283185307179586 * f / sr); std::complex<double> z = 1; for (int i = 0; i < n; ++i) { const double h = x[(size_t) i] * (0.5 - 0.5 * std::cos (6.283185307179586 * i / n)); re += h * z.real(); im += h * z.imag(); z *= w; } return std::hypot (re, im); };
    const double st = sr / n * 0.5; for (double f = lo; f <= hi; f += st) { const double m = mag (f); if (m > best) { best = m; at = f; } }
    const double a = std::log (mag (at - st)), b = std::log (mag (at)), c = std::log (mag (at + st)); return at + st * 0.5 * (a - c) / (a - 2 * b + c);
}
struct Case { const char* name; bool fx, image, freeze; int notes, method, ev; double want; };
static double cents (const Case& c, double& jump)
{
    auto d = std::make_unique<Dsp> (c.fx); std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    p[pMethod] = (float) c.method; p[pEnd] = (float) endLoop; p[pImage] = c.image ? 1.f : 0.f; p[pImgMix] = 100; const bool later = c.notes == inPlay && ! c.fx; p[pImgNotes] = (float) (later ? inTune : c.notes); p[pImgEcho] = 0; p[pSustain] = 100; p[pImgFreeze] = 0;
    d->prepare (sr); d->regenerate (7); d->setParams (p.data());
    const int len = 96000; auto& a = d->memAudio(); auto& m = d->memMeta(); for (int i = 0; i < len; ++i) a[(size_t) i] = (float) (0.4 * std::sin (6.283185307179586 * 261.6256 * i / sr) + 0.1 * std::sin (6.283185307179586 * 523.2511 * i / sr));
    m[0] = (float) len; m[1] = 0.5f; m[2] = 1.f; d->memorySwapped(); d->finishAnalysis();
    double o[8], ph = 0; std::vector<float> x; jump = 0; double last = 0;
    auto go = [&] (double sec, bool keep) { x.clear(); for (int i = 0, n = (int) (sec * sr); i < n; ++i) { if ((i & 63) == 0) d->setParams (p.data()); ph += 261.6256 / sr; const double in = c.fx ? 0.4 * std::sin (6.283185307179586 * ph) : 0.0; d->process (in, in, o); if (keep) x.push_back ((float) o[0]); jump = std::max (jump, std::abs (o[0] - last)); last = o[0]; } };
    if (c.fx) go (0.5, false);   // (Play needs something to hold)
    if (! c.fx || c.notes != inPages) d->midiEvent (1, 1, 60, 100);
    go (1.0, false); if (c.freeze) { p[pImgFreeze] = 1; go (0.3, false); }
    if (later) { d->midiEvent (2, 1, 60, 0); p[pImgNotes] = (float) inPlay; go (0.5, false); d->midiEvent (1, 1, 60, 100); go (0.5, false); }   // (Play sounds what the image holds)
    go (0.5, true); const double f0 = peak (x, 180, 400);
    for (int k = 1; k <= 32; ++k) { d->midiEvent (c.ev, 1, 8192 + (k * 8191) / 32, 0); go (0.005, false); }
    go (0.8, false); go (0.5, true); const double f1 = peak (x, 180, 400);
    d->midiEvent (c.ev, 1, 8192, 0); go (0.8, false); go (0.5, true); const double f2 = peak (x, 180, 400);
    const double tol = c.method == mVoice ? 25 : 6;   // (the voice method wanders by up to 18 cents on a sine with the wheel still)
    if (! (std::abs (1200 * std::log2 (f2 / f0)) < tol)) return -9999;   // it must come back
    return 1200 * std::log2 (f1 / f0);
}
int main()
{
    const int ev = (int) sk::inst::bend;
    std::vector<Case> cs;
    for (int k = 0; k < 4; ++k) cs.push_back ({ "pages, no image", false, false, false, inPages, k, ev, 200 });
    cs.push_back ({ "image on, notes on Pages", false, true, false, inPages, 0, ev, 200 }); cs.push_back ({ "image on, Tune", false, true, false, inTune, 0, ev, 200 });
    cs.push_back ({ "image frozen, Tune", false, true, true, inTune, 0, ev, 200 });
    cs.push_back ({ "effect, notes on Pages", true, true, false, inPages, 0, ev, 200 }); cs.push_back ({ "effect, Tune", true, true, false, inTune, 0, ev, 200 });
    cs.push_back ({ "effect, Play", true, true, false, inPlay, 0, ev, 200 }); cs.push_back ({ "image frozen, Play", false, true, true, inPlay, 0, ev, 200 });
    std::vector<double> r (cs.size()), j (cs.size()); std::vector<std::thread> t;
    for (size_t w = 0; w < 4; ++w) t.emplace_back ([&, w] { for (size_t i = w; i < cs.size(); i += 4) r[i] = cents (cs[i], j[i]); });
    for (auto& x : t) x.join();
    int bad = 0; for (size_t i = 0; i < cs.size(); ++i) { const bool g = std::abs (r[i] - cs[i].want) < (cs[i].method == mVoice ? 25 : 8); bad += ! g; std::printf ("%s %-26s method %d: %7.1f cents, largest step %.3f\n", g ? "ok  " : "FAIL", cs[i].name, cs[i].method, r[i], j[i]); }
    std::printf ("%s\n", bad ? "FAILED" : "all ok"); return bad;
}
