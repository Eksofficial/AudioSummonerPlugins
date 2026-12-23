// Offline tests of Colosseum's engine (no JUCE). All sounds are synthetic. Build and run each part by itself (or several at once):
//   g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I plugins/alternative/Colosseum/Source \
//       plugins/alternative/Colosseum/tests/colosseum_test.cpp -o colosseum_test
//   ./colosseum_test align | random | blocks | presets | edges | cpu | edits | state | export | audio [folder: writes WAVs]
#include <chrono>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <thread>
#include <cstdlib>
#include <new>
#include "ColosseumRender.h"
#include "ColosseumStandins.h"

// every allocation is counted, so the audio side can be shown to make none
static thread_local long gAllocs = 0;
void* operator new (std::size_t n) { ++gAllocs; if (void* p = std::malloc (n)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { if (p != nullptr) ++gAllocs; std::free (p); }
void operator delete (void* p, std::size_t) noexcept { if (p != nullptr) ++gAllocs; std::free (p); }

using namespace col;
static int bad = 0;
#define CHECK(c, ...) do { if (! (c)) { ++bad; std::printf ("  FAIL "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

using S = std::shared_ptr<const Sample>;
static std::vector<float> defaults() { std::vector<float> v; for (int i = 0; i < kNumParams; ++i) v.push_back (params()[i].def); return v; }
static std::vector<float> presetV (const sk::Preset& p) { auto v = defaults(); for (auto& kv : p.values) v[(size_t) kv.first] = kv.second; return v; }

static void put (Library& lib, int lane, const std::vector<S>& s)
{
    static int serial = 0; std::vector<std::string> names; for (size_t i = 0; i < s.size(); ++i) names.push_back ("/t/" + std::string (kLane[lane].key) + std::to_string (++serial) + ".wav");
    lib.add (lane, names); std::uint32_t id; std::string path; size_t i = 0;
    while (lib.nextToLoad (id, path)) lib.finish (id, Status::ready, s[i++], "");
}
static void fill (Library& lib, int per = 4) { for (int l = 0; l < kLanes; ++l) { std::vector<S> s; for (int k = 0; k < per; ++k) s.push_back (standin (l, k)); put (lib, l, s); } lib.publish(); }
struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); std::vector<float> v = defaults(); double sr = 48000;
    void start (double rate = 48000) { sr = rate; d->prepare (rate); d->regenerate (4243); d->setOutput (sk::OutMode::stereo, 0.3); d->setParams (v.data()); }
    std::vector<double> run (long n, int block = 256)      // L only is enough for most checks; interleaved L R
    {
        std::vector<double> o; o.reserve ((size_t) n * 2); double x[8];
        for (long i = 0; i < n; ++i) { if (i % block == 0) d->setParams (v.data()); d->process (0, 0, x); o.push_back (x[0]); o.push_back (x[1]); }
        return o;
    }
    std::vector<double> play (int ev = Dsp::evPlay, double maxSec = 30, int block = 256)
    {
        d->setParams (v.data()); d->event (ev, 1, 0, 0);
        const long n = (long) (std::min (maxSec, d->lastPlan().length + 0.1) * sr) + d->getLatencySamples();
        return run (n, block);
    }
};
static S click (int silence, double rate, int len = 4000)
{
    std::vector<float> a ((size_t) len, 0.0f);
    for (int i = 0; i < 40; ++i) a[(size_t) (silence + i)] = (float) (std::exp (-i / 4.0) * std::cos (0.9 * i));
    return makeSample (a.data(), nullptr, len, rate);
}
static long peakAt (const std::vector<double>& o) { long k = 0; double m = 0; for (size_t i = 0; i < o.size(); i += 2) if (std::abs (o[i]) > m) { m = std::abs (o[i]); k = (long) (i / 2); } return k; }

static void align()
{
    std::puts ("align: an impact lands on its frame");
    long worst = 0; double worstMs = 0; int cases = 0;
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 }) for (double fr : { 44100.0, 48000.0, 96000.0 })
        for (int mode = 1; mode <= 2; ++mode) for (int k = 0; k < 6; ++k)
        {
            Rig r; r.v[pSub] = 0; r.v[pRoom] = 0; r.v[pHitMode] = (float) mode; r.v[pAction] = (float) (k % 2 ? aHeavy : aLight);
            r.v[pHitFrame] = (float) (3 + 7 * k); r.v[pFps] = (float) (k % 9); r.v[pHitTime] = 137.0f + 211 * k; r.v[pPitch + lImpact] = (float) (k - 3); r.v[pArmour] = 30;
            r.start (sr); put (r.d->library(), lImpact, { click (100 + 777 * k % 3000, fr) }); r.d->library().publish();
            const auto o = r.play();
            const double want = (mode == 1 ? r.v[pHitFrame] / kFps[(int) r.v[pFps]] : r.v[pHitTime] * 0.001) * sr;
            const long err = std::abs (peakAt (o) - r.d->getLatencySamples() - std::lround (want)); worst = std::max (worst, err); worstMs = std::max (worstMs, err * 1000.0 / sr); ++cases;
        }
    std::printf ("  %d cases, worst error %ld samples (%.4f ms)\n", cases, worst, worstMs);
    CHECK (worstMs <= 0.05, "alignment");
    // a whoosh whose loudest moment is late, and an impact with silence in front, with stand-ins of every length
    double wo = 0;
    for (int k = 0; k < 12; ++k)
    {
        Rig r; r.v[pAction] = aMiss; r.v[pRoom] = 0; r.start(); auto s = standin (lWhoosh, k); put (r.d->library(), lWhoosh, { s }); r.d->library().publish();
        const auto o = r.play(); const double at = (r.d->lastPlan().hitTime) * 48000 + r.d->getLatencySamples();
        // energy centre of the loudest 30 ms
        long best = 0; double e = 0, m = 0; const long w = 1440; for (long i = 0; i < (long) o.size() / 2; ++i) { e += o[(size_t) (2 * i)] * o[(size_t) (2 * i)]; if (i >= w) e -= o[(size_t) (2 * (i - w))] * o[(size_t) (2 * (i - w))]; if (e > m) { m = e; best = i - w / 2; } }
        wo = std::max (wo, std::abs (best - at) / 48.0);
    }
    std::printf ("  whoosh: loudest 30 ms at most %.1f ms from the moment\n", wo); CHECK (wo < 30, "whoosh peak");
    // walking: every step on its own beat; a combo's hits as planned
    for (int a : { (int) aWalk, (int) aRun, (int) aCombo })
    {
        Rig r; r.v[pAction] = (float) a; r.v[pGap] = 400; r.v[pCount] = 5; r.v[pSub] = r.v[pRoom] = 0; r.v[pHitMode] = 2; r.v[pHitTime] = 500; r.start();
        put (r.d->library(), a == aCombo ? lImpact : lFeet, { click (200, 48000) }); r.d->library().publish(); const auto o = r.play();
        const auto& p = r.d->lastPlan(); CHECK (p.nHits == 5, "hits %d", p.nHits); double w = 0;
        for (int h = 0; h < p.nHits; ++h) { const long c = std::lround ((0.5 + p.hit[h]) * 48000) + r.d->getLatencySamples(); long k = c; double m = 0; for (long i = c - 200; i < c + 200; ++i) if (std::abs (o[(size_t) (2 * i)]) > m) { m = std::abs (o[(size_t) (2 * i)]); k = i; } w = std::max (w, (double) std::abs (k - c)); }
        std::printf ("  %s: worst step %.0f samples off\n", kActionNames[a], w); CHECK (w <= 2, "steps");
    }
}

static void randomTest()
{
    std::puts ("random: no repeats, seeds repeat, locks hold");
    for (int n : { 1, 2, 3, 4, 7, 20, 200 })
    {
        int repeats = 0, closest = 99999; std::map<int, int> last, count;
        for (int k = 0; k < 4000; ++k) { const int f = pickFile (77, (std::uint32_t) k, n); if (last.count (f)) { const int d = k - last[f]; closest = std::min (closest, d); repeats += d == 1; } last[f] = k; ++count[f]; }
        int lo = 9999, hi = 0; for (auto& c : count) { lo = std::min (lo, c.second); hi = std::max (hi, c.second); }
        std::printf ("  %3d files: back-to-back repeats %d, nearest reuse %d plays, uses %d to %d\n", n, repeats, closest, lo, hi);
        CHECK ((n == 1 || repeats == 0) && (int) count.size() == n && hi - lo <= 1, "bag of %d", n);
    }
    Rig a, b; for (Rig* r : { &a, &b }) { r->v[pAction] = aHeavy; r->start(); fill (r->d->library(), 6); }
    for (int i = 0; i < 4; ++i) { const auto x = a.play(), y = b.play(); CHECK (x == y, "same seed, play %d", i); }
    // the same take again is the same sound; a new one is not
    const auto x = a.play (Dsp::evAgain); a.run (60000); const auto y = a.play (Dsp::evAgain); a.run (60000);
    double dif = 0, tot = 0; for (size_t i = 0; i < x.size(); ++i) { dif += (x[i] - y[i]) * (x[i] - y[i]); tot += x[i] * x[i]; }
    std::printf ("  the same take twice in a row: difference %.0f dB\n", 10 * std::log10 (dif / tot + 1e-30)); CHECK (dif / tot < 1e-6, "again");
    // locks
    Rig r; r.v[pAction] = aHeavy; r.v[pLock + lVoice] = 1; r.start(); fill (r.d->library(), 6); r.play (Dsp::evPlay, 0.01);
    auto pic = [&] (int l) { std::vector<std::pair<const Sample*, double>> q; const auto& p = r.d->lastPlan(); for (int i = 0; i < p.n; ++i) if (p.ev[i].lane == l) q.push_back ({ p.ev[i].s, p.ev[i].ratio }); return q; };
    const auto voice = pic (lVoice); auto whoosh = pic (lWhoosh); int moved = 0;
    for (int i = 0; i < 8; ++i) { r.play (Dsp::evReroll, 0.01); CHECK (pic (lVoice) == voice, "locked layer changed"); if (pic (lWhoosh) != whoosh) ++moved; whoosh = pic (lWhoosh); }
    std::printf ("  8 rerolls: the locked voice stayed, the whoosh changed %d times\n", moved); CHECK (moved == 8, "reroll");
    r.d->regenerate (999); r.play (Dsp::evPlay, 0.01); CHECK (pic (lVoice) == voice, "a new seed changed a locked layer");
    // a reroll gives new files to a layer with several sounds a take: none shared with the take before
    r.v[pLock + lVoice] = 0; int shared = 0; std::set<const Sample*> before; for (int i = 0; i < 10; ++i) { r.play (Dsp::evReroll, 0.01); std::set<const Sample*> now; for (auto& q : pic (lWhoosh)) now.insert (q.first); for (auto* s : now) shared += before.count (s) ? 1 : 0; before = now; }
    CHECK (shared == 0, "files shared between takes: %d", shared);
}

static void blocks()
{
    std::puts ("blocks: the size of the block changes nothing");
    for (double sr : { 44100.0, 192000.0 }) for (int act : { (int) aHeavy, (int) aProjectile, (int) aCombo })
    {
        std::vector<double> ref;
        for (int bs : { 1, 32, 441, 512, 4096 })
        {
            Rig r; r.v[pAction] = (float) act; r.v[pLevel] = -3; r.v[pDist] = 30; r.start (sr); fill (r.d->library(), 3); r.run (4096 * 3, 4096);
            const auto o = r.play (Dsp::evPlay, 3.0, bs); if (ref.empty()) ref = o; else CHECK (o == ref, "block %d at %.0f, action %d", bs, sr, act);
        }
    }
    std::puts ("  1, 32, 441, 512 and 4096 give identical output at 44.1 and 192 kHz");
    // the level does not depend on the sample rate
    double lo = 99, hi = -99; for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) { Rig r; r.v[pAction] = aHeavy; r.start (sr); fill (r.d->library(), 1); const auto o = r.play(); double e = 0; for (double x : o) e += x * x; const double L = 10 * std::log10 (e / sr); lo = std::min (lo, L); hi = std::max (hi, L); }
    std::printf ("  energy across sample rates: within %.2f dB\n", hi - lo); CHECK (hi - lo < 0.5, "rates");
}

struct Lvl { double peak = 0, loud = 0, len = 0; };
static Lvl measure (const std::vector<double>& o, double sr)
{
    Lvl m; const long w = (long) (0.1 * sr); double e = 0, best = 0; const long n = (long) o.size() / 2;
    for (long i = 0; i < n; ++i) { const double p = o[(size_t) (2 * i)] * o[(size_t) (2 * i)] + o[(size_t) (2 * i + 1)] * o[(size_t) (2 * i + 1)]; e += p; if (i >= w) { const auto j = (size_t) (2 * (i - w)); e -= o[j] * o[j] + o[j + 1] * o[j + 1]; } best = std::max (best, e); m.peak = std::max ({ m.peak, std::abs (o[(size_t) (2 * i)]), std::abs (o[(size_t) (2 * i + 1)]) }); }
    m.peak = 20 * std::log10 (m.peak + 1e-9); m.loud = 10 * std::log10 (best / w / 2 + 1e-12); m.len = n / sr; return m;
}

static void presetsTest()
{
    std::puts ("presets: preset, peak dBFS, loudest 100 ms dBFS, length s, limiter dB, sounds, hit ms");
    double lo = 99, hi = -99;
    for (const auto& p : presets())
    {
        Rig r; r.v = presetV (p); r.start(); fill (r.d->library(), 5); double gr = 1; Lvl m; int n = 0; double hit = 0;
        for (int t = 0; t < 3; ++t)
        {
            r.d->setParams (r.v.data()); r.d->event (Dsp::evPlay, 1, 0, 0); std::vector<double> o; double x[8]; const long len = (long) ((r.d->lastPlan().length + 0.3) * 48000);
            for (long i = 0; i < len; ++i) { if (i % 256 == 0) r.d->setParams (r.v.data()); r.d->process (0, 0, x); o.push_back (x[0]); o.push_back (x[1]); gr = std::min (gr, r.d->engine().gain()); for (double q : x) CHECK (std::isfinite (q), "NaN"); }
            const auto k = measure (o, 48000); if (t == 0 || k.loud > m.loud) m = k; n = r.d->lastPlan().n; hit = r.d->lastPlan().hitTime * 1000; CHECK (r.d->lastPlan().dropped == 0, "dropped sounds");
        }
        std::printf ("  %-26s %6.1f %6.1f %5.2f %5.1f %3d %6.0f\n", p.name, m.peak, m.loud, m.len, 20 * std::log10 (gr), n, hit);
        CHECK (m.peak <= r.v[pCeil] + 0.05 && m.peak > -24, "%s peak", p.name); CHECK (m.loud > -36 && m.loud < -6, "%s loudness", p.name); CHECK (gr > 0.5, "%s: limiter works too hard", p.name);
        lo = std::min (lo, m.loud); hi = std::max (hi, m.loud);
    }
    std::printf ("  %d presets, loudness from %.1f to %.1f dBFS\n", (int) presets().size(), lo, hi);
    // heavy against light: longer, later, lower
    auto prof = [] (int act) { Rig r; r.v[pAction] = (float) act; r.start(); fill (r.d->library(), 1); const auto o = r.play(); sk::Biquad lp; lp.lowpass (48000, 120); double low = 0, all = 0; for (size_t i = 0; i < o.size(); i += 2) { const double y = lp.process (o[i]); low += y * y; all += o[i] * o[i]; } std::printf ("  %s: hit at %.0f ms, %.2f s, share below 120 Hz %.0f%%\n", kActionNames[act], r.d->lastPlan().hitTime * 1000, r.d->lastPlan().length, 100 * low / all); return low / all; };
    const double a = prof (aLight), b = prof (aHeavy); CHECK (b > a, "heavy has no more lows");
    // extremes of every range control with every action
    int runs = 0; double worst = -99; for (int act = 0; act < kActions; ++act) for (int e = 0; e < 4; ++e)
    {
        Rig r; const auto* P = params(); for (int i = 0; i < kNumParams; ++i) if (i != pMute && ! (i >= pMute && i < pMute + kLanes)) r.v[(size_t) i] = e == 0 ? P[i].lo : e == 1 ? P[i].hi : ((i * 7 + e) % 2 ? P[i].lo : P[i].hi);
        r.v[pAction] = (float) act; r.start(); fill (r.d->library(), 2); const auto o = r.play (Dsp::evPlay, 2.5); const auto m = measure (o, 48000); worst = std::max (worst, m.peak - r.v[pCeil]); ++runs; for (double q : o) if (! std::isfinite (q)) { CHECK (false, "NaN at extremes"); break; } CHECK (r.d->lastPlan().dropped == 0, "dropped at extremes, action %d: %d", act, r.d->lastPlan().dropped);
    }
    std::printf ("  %d runs with controls at their ends: at most %.2f dB over the ceiling\n", runs, worst); CHECK (worst < 0.05, "ceiling");
}

// steady tones as files: any jump in the output is ours
static S tone (double hz, double sec, double rate = 48000) { std::vector<float> a ((size_t) (sec * rate)); for (size_t i = 0; i < a.size(); ++i) a[i] = (float) (0.5 * std::sin (2 * sk::pi * hz * i / rate)); return makeSample (a.data(), nullptr, (int) a.size(), rate); }
static double worstJump (const std::vector<double>& o, long from = 0)
{
    // what is left above 6 kHz of low tones: clicks and steps
    sk::Biquad h[3]; for (auto& b : h) b.highpass (48000, 6000); double m = 0; for (long i = from; i < (long) o.size() / 2; ++i) { double x = o[(size_t) (2 * i)]; for (auto& b : h) x = b.process (x); m = std::max (m, std::abs (x)); } return 20 * std::log10 (m + 1e-9);
}
static void edges()
{
    std::puts ("edges: no clicks at cuts, joins, starts and stops (tones as files, what is left above 6 kHz)");
    for (int act = 0; act < kActions; ++act)
    {
        Rig r; r.v[pAction] = (float) act; r.v[pRoom] = 0; r.v[pSub] = 0; r.start(); auto& lib = r.d->library();
        for (int l = 0; l < kLanes; ++l) if (l != lImpact && l != lSpell) put (lib, l, { tone (150 + 20 * l, l == lProj ? 0.6 : 3.0) }); lib.publish();
        const auto o = r.play(); const double j = worstJump (o); if (j > -46) std::printf ("  %s: %.0f dBFS\n", kActionNames[act], j); CHECK (j < -36, "%s clicks: %.0f", kActionNames[act], j); if (getenv ("WHERE") && j > -46) for (int i = 0; i < r.d->lastPlan().n; ++i) { const auto& e = r.d->lastPlan().ev[i]; std::printf ("    %s %.1f..%.1f fade %.4f %.4f gain %.2f ratio %.3f end %.1f of %d duck %.1f shelf %.1f hp %.0f lp %.0f\n", kLane[e.lane].name, e.begin * 1000, e.end * 1000, e.fadeIn, e.fadeOut, e.gain, e.ratio, e.s->end, e.s->len, e.duck, e.shelf, e.hp, e.lp); }
        if (getenv ("WHERE") && j > -46) for (long i = 0; i + 200 < (long) o.size() / 2; i += 100) { std::vector<double> z (o.begin() + 2 * i, o.begin() + 2 * i + 400); (void) z; double d2 = 0; for (long k = i + 2; k < i + 102; ++k) d2 = std::max (d2, std::abs (o[2*k] - 2 * o[2*k-2] + o[2*k-4])); if (d2 > 0.004) std::printf ("    %.1f ms after the hit: %.4f\n", (i - r.d->getLatencySamples()) / 48.0 - r.d->lastPlan().hitTime * 1000, d2); }
    }
    // cut by a new trigger, stopped, muted containers edited in the middle
    Rig r; r.v[pAction] = aChannel; r.v[pRoom] = 0; r.v[pSub] = 0; r.start(); put (r.d->library(), lProj, { tone (200, 5) }); r.d->library().publish();
    double w = -200; r.d->setParams (r.v.data()); r.d->event (Dsp::evPlay, 1, 0, 0); std::vector<double> all;
    for (int i = 0; i < 12; ++i) { auto o = r.run (20000 + 37 * i); all.insert (all.end(), o.begin(), o.end()); if (i % 4 == 3) r.d->event (Dsp::evStop, 0, 0, 0); else if (i % 2) r.d->midiEvent (1, 1, 60, 100); else r.d->event (Dsp::evPlay, 1, 0, 0); }
    w = worstJump (all); std::printf ("  retriggered and stopped 12 times in the middle of a tone: %.0f dBFS\n", w); CHECK (w < -46, "cut clicks");
    // starting right on the trigger (frame 0): the attack must not be softened, the rest must not click
    Rig z; z.v[pHitMode] = 1; z.v[pHitFrame] = 0; z.v[pSub] = 0; z.v[pRoom] = 0; z.start(); put (z.d->library(), lImpact, { click (300, 48000) }); z.d->library().publish(); const auto q = z.play();
    CHECK (std::abs (peakAt (q) - z.d->getLatencySamples()) <= 1, "frame 0");
    // a thump and a drum roll of long actions: the ceiling holds and nothing is lost for good
    Rig d; d.v[pAction] = aBlast; d.v[pCut] = 0; d.v[pLevel] = 12; d.start(); fill (d.d->library(), 3); double pk = 0; for (int i = 0; i < 60; ++i) { d.d->midiEvent (1, 1, 60, 127); for (double x : d.run (2400)) pk = std::max (pk, std::abs (x)); }
    std::printf ("  60 blasts 50 ms apart at +12 dB: peak %.2f dBFS\n", 20 * std::log10 (pk)); CHECK (20 * std::log10 (pk) < d.v[pCeil] + 0.05, "ceiling");
    d.run (48000 * 12); CHECK (d.d->finished(), "never ends");
    // empty containers: silence, no crash; one or two filled: a sound
    Rig e; e.start(); for (double x : e.play()) CHECK (x == 0.0, "sound from nothing");
    for (int act = 0; act < kActions; ++act) for (int l = 0; l < kLanes; ++l)
    {
        Rig f; f.v[pAction] = (float) act; f.start(); put (f.d->library(), l, { standin (l, 0) }); f.d->library().publish(); const auto o = f.play (Dsp::evPlay, 5); const auto m = measure (o, 48000);
        if (f.d->lastPlan().uses[l]) CHECK (m.peak > -40, "%s with only %s: %.0f dB", kActionNames[act], kLane[l].name, m.peak); else CHECK (m.peak < -100, "unused container heard");
    }
    // a bad number inside the engine does not stay
    Rig n; n.v[pRoom] = 40; n.start(); fill (n.d->library(), 2); n.play (Dsp::evPlay, 0.3); n.d->engine().poison(); const auto after = n.run (4800); for (double x : after) CHECK (std::isfinite (x), "NaN out"); const auto m = measure (n.play(), 48000); std::printf ("  after a NaN inside: next play peaks at %.1f dBFS\n", m.peak); CHECK (m.peak > -24, "no recovery");
    // odd files: silent, one sample, NaN, very hot, DC
    std::vector<float> s0 (1000, 0.0f), s1 (1, 0.5f), s2 (4000, std::nanf ("")), s3 (4000, 50.0f); Rig o; o.start(); int k = 0;
    for (auto* s : { &s0, &s1, &s2, &s3 }) { auto x = makeSample (s->data(), nullptr, (int) s->size(), 48000); if (x) put (o.d->library(), k++ % 2 ? lImpact : lWhoosh, { x }); } o.d->library().publish();
    for (int i = 0; i < 6; ++i) for (double x : o.play()) CHECK (std::isfinite (x) && std::abs (x) <= 1.0, "odd file");
}

static void cpu()
{
    std::puts ("cpu: share of real time while the action sounds, one core");
    for (double sr : { 48000.0, 96000.0, 192000.0 }) for (int act : { (int) aLight, (int) aHeavy, (int) aBlast, (int) aRun, (int) aChannel })
    {
        Rig r; r.v[pAction] = (float) act; r.v[pStand] = 1; r.start (sr); fill (r.d->library(), 3); r.play (Dsp::evPlay, 0.1); r.d->setParams (r.v.data()); r.d->event (Dsp::evPlay, 1, 0, 0);
        const long n = (long) (std::min (2.5, r.d->lastPlan().length) * sr); std::vector<double> bl; bl.reserve (9000); double x[8]; const auto t0 = std::chrono::steady_clock::now(); auto t1 = t0; const long before = gAllocs;
        for (long i = 0; i < n; ++i) { if (i % 256 == 0) { r.d->setParams (r.v.data()); const auto t = std::chrono::steady_clock::now(); bl.push_back (std::chrono::duration<double> (t - t1).count()); t1 = t; } r.d->process (0, 0, x); }
        const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); CHECK (gAllocs == before, "allocated on the audio side: %ld", gAllocs - before); std::sort (bl.begin(), bl.end());
        std::printf ("  %6.0f Hz %-16s %5.1f%%, 95th percentile block of 256 %5.1f%%\n", sr, kActionNames[act], 100 * took / (n / sr), 100 * bl[bl.size() * 95 / 100] / (256 / sr)); CHECK (took / (n / sr) < 0.5, "too slow");
    }
    // the trigger itself (it builds the plan)
    Rig r; r.v[pAction] = aBlast; r.start(); fill (r.d->library(), 200); r.play (Dsp::evPlay, 0.05); std::vector<double> tt; tt.reserve (300); const long before = gAllocs; for (int i = 0; i < 200; ++i) { const auto t = std::chrono::steady_clock::now(); r.d->event (Dsp::evPlay, 1, 0, 0); tt.push_back (std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count()); double x[8]; for (int k = 0; k < 100; ++k) r.d->process (0, 0, x); }
    const long made = gAllocs - before; std::sort (tt.begin(), tt.end()); const double w = tt[190];
    std::printf ("  a trigger with 200 files in every container: %.3f ms (95th percentile), %ld allocations\n", w * 1000, made); CHECK (made == 0 && w < 0.002, "trigger");
}

static void edits()
{
    std::puts ("edits: containers change while it plays (3 s of real threads)");
    Rig r; r.v[pAction] = aCombo; r.v[pSub] = 20; r.start(); fill (r.d->library(), 6); std::atomic<bool> stop { false }; long n = 0, plays = 0, allocs = 0; double pk = 0; size_t most = 0;
    std::thread ui ([&] { sk::Rng q; q.seed (5); auto& lib = r.d->library(); int k = 0; while (! stop) { const int l = (int) (q.uni() * kLanes); const auto snap = lib.snapshot(); if (q.uni() < 0.3) lib.clear (l); else if (! snap[(size_t) l].empty()) lib.remove (l, snap[(size_t) l][0].id); lib.publish(); lib.add (l, { "/x/" + std::to_string (++k) + ".wav" }); std::uint32_t id; std::string p; while (lib.nextToLoad (id, p)) lib.finish (id, Status::ready, standin (l, k % 9), ""); lib.publish(); if (q.uni() < 0.3) { lib.restore (snap); lib.publish(); } most = std::max (most, lib.banksAlive()); } });
    const auto t0 = std::chrono::steady_clock::now(); gAllocs = 0;
    while (std::chrono::steady_clock::now() - t0 < std::chrono::seconds (3)) { r.d->setParams (r.v.data()); if (n % (4800 / 48) == 0) { r.d->event (n % 7 ? Dsp::evPlay : Dsp::evReroll, 1, 0, 0); ++plays; } double x[8]; for (int i = 0; i < 48; ++i) { r.d->process (0, 0, x); if (! std::isfinite (x[0])) ++bad; pk = std::max (pk, std::abs (x[0])); } ++n; allocs = gAllocs; }
    stop = true; ui.join(); std::printf ("  %ld plays, %ld allocations on the audio thread, peak %.2f, at most %zu banks alive\n", plays, allocs, pk, most); CHECK (allocs == 0 && pk <= 1.0, "edits");
    // a voice keeps its file alive after the container is cleared
    Rig a, b; for (Rig* x : { &a, &b }) { x->v[pAction] = aHeavy; x->start(); fill (x->d->library(), 2); x->play (Dsp::evPlay, 0.4); } for (int l = 0; l < kLanes; ++l) a.d->library().clear (l); a.d->library().publish(); CHECK (a.run (48000) == b.run (48000), "clearing a container changed what was already playing");
}

static void state()
{
    std::puts ("state: the session's text, takes, undo");
    Library a; a.add (lWhoosh, { "/s/Whoosh Älter 01.wav", "C:\\fx\\whoosh 2.wav" }); a.add (lImpact, { "/s/hit.wav" }); const auto again = a.add (lImpact, { "/s/hit.wav", "/s/hit2.wav" }); CHECK (again.duplicates == 1 && again.added == 1, "duplicates");
    std::vector<std::string> many; for (int i = 0; i < 250; ++i) many.push_back ("/m/" + std::to_string (i)); const auto over = a.add (lFeet, many); CHECK (over.added == 200 && over.overLimit == 50, "limit");
    Library b; CHECK (b.fromText (a.toText()) && b.toText() == a.toText(), "round trip"); CHECK (! b.fromText ("garbage") && b.toText() == a.toText(), "garbage"); CHECK (b.snapshot()[lWhoosh][1].name == "whoosh 2.wav", "Windows name: %s", b.snapshot()[lWhoosh][1].name.c_str());
    std::printf ("  204 files take %zu bytes in the session\n", a.toText().size());
    const auto snap = b.snapshot(); b.clear (lFeet); b.restore (snap); CHECK (b.toText() == a.toText(), "undo");
    // the takes come back, and the next play after a reload is the take on show
    Rig x, y; x.v[pAction] = y.v[pAction] = aHeavy; x.start(); fill (x.d->library(), 5); for (int i = 0; i < 5; ++i) x.play (Dsp::evReroll, 0.05); const auto t = x.d->takes(); x.run (96000 * 2); const auto want = x.play (Dsp::evAgain);
    y.start(); fill (y.d->library(), 5); y.d->restoreTakes (777, t); const auto got = y.play(); double dif = 0; for (size_t i = 0; i < got.size(); ++i) dif = std::max (dif, std::abs (got[i] - want[i])); std::printf ("  a reloaded session's first play against the saved take: difference %.1e\n", dif); CHECK (dif < 1e-4, "reload");
    y.d->regenerate (777); CHECK (y.d->takes().take[lWhoosh] == t.take[lWhoosh], "the kit's own seed call after a reload threw the takes away");
}

static void exportTest()
{
    std::puts ("export");
    Rig r; r.v[pAction] = aHeavy; r.v[pHitMode] = 1; r.v[pHitFrame] = 24; r.v[pFps] = 3; r.v[pLevel] = 3; r.start(); fill (r.d->library(), 10); r.play (Dsp::evPlay, 0.1);
    render::Job j; std::copy (r.v.begin(), r.v.end(), j.v); j.bank = r.d->library().current(); j.takes = r.d->takes(); j.count = 10; j.layers = true;
    std::vector<render::File> f; const auto t0 = std::chrono::steady_clock::now(); CHECK (render::run (j, [&] (const render::File& x) { f.push_back (x); return true; }), "run");
    std::printf ("  10 variations with layers: %zu files in %.1f s; the first: %s, %s\n", f.size(), std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), f[0].name.c_str(), f[1].name.c_str());
    std::set<std::string> names; for (auto& x : f) names.insert (x.name); CHECK (names.size() == f.size(), "names");
    // layers add up to the mix
    double worst = 0; for (size_t i = 0; i < f.size();) { std::vector<double> sum (f[i].audio.size()); size_t k = i + 1; for (; k < f.size() && f[k].name.rfind (f[i].name, 0) == 0; ++k) { CHECK (f[k].audio.size() == f[i].audio.size(), "length"); for (size_t q = 0; q < sum.size(); ++q) sum[q] += f[k].audio[q]; } for (size_t q = 0; q < sum.size(); ++q) worst = std::max (worst, std::abs (sum[q] - f[i].audio[q])); i = k; }
    std::printf ("  the layers minus the mix: %.0f dBFS\n", 20 * std::log10 (worst + 1e-12)); CHECK (worst < 1e-3, "sum");
    // the first is what the plugin plays
    r.run (48000 * 4); const auto live = r.play (Dsp::evAgain); const int lat = r.d->getLatencySamples(); double dif = 0; for (size_t q = 0; q + 4000 < f[0].audio.size() && q + 2 * (size_t) lat < live.size(); ++q) dif = std::max (dif, std::abs (live[q + 2 * (size_t) lat] - f[0].audio[q])); std::printf ("  the first file against the plugin's own sound: %.0f dBFS\n", 20 * std::log10 (dif + 1e-12)); CHECK (dif < 1e-3, "live and export differ");
    // no file twice where the containers allow it: rebuild the plans as run() does
    Plan p; buildPlan (j.v, *j.bank, j.takes, p); const auto fr = render::freshVariations (j.v, *j.bank, p); std::printf ("  10 files each: %d different variations, the shortest container is %s\n", fr.variations, fr.lane >= 0 ? kLane[fr.lane].name : "-");
    for (int l = 0; l < kLanes; ++l) { if (p.asked[l] < 1) continue; const auto o = render::orderFor (mix (j.takes.seed[l], 1000u + (std::uint32_t) l), j.takes.take[l], p.asked[l], 10, 10 * p.asked[l]); std::set<int> first (o.begin(), o.begin() + 10); CHECK (first.size() == 10, "%s repeats early", kLane[l].name); for (size_t k = 1; k < o.size(); ++k) CHECK (o[k] != o[k - 1], "%s back to back", kLane[l].name); int e = 0; for (int i = 0; i < p.n; ++i) if (p.ev[i].lane == l) CHECK (p.ev[i].file == o[(size_t) e++], "%s: the first variation is not the take", kLane[l].name); }
    j.mono = true; j.layers = false; j.count = 2; f.clear(); render::run (j, [&] (const render::File& x) { f.push_back (x); return true; }); CHECK (f.size() == 2 && f[0].channels == 1, "mono"); const auto w = render::wavBytes (f[0], 48000); CHECK (w.size() == 44 + f[0].audio.size() * 3 + (f[0].audio.size() & 1), "wav size");
    std::atomic<bool> c { true }; CHECK (! render::run (j, [] (const render::File&) { return true; }, &c), "cancel");
}

static void audio (const char* dir)
{
    for (const auto& p : presets()) { Rig r; r.v = presetV (p); r.start(); fill (r.d->library(), 5); const auto o = r.play(); render::File f; f.audio.assign (o.begin(), o.end()); const auto w = render::wavBytes (f, 48000); std::string n = p.name; for (auto& c : n) if (c == ' ' || c == '/') c = '_'; std::ofstream (std::string (dir) + "/" + n + ".wav", std::ios::binary).write ((const char*) w.data(), (long) w.size()); }
}

int main (int argc, char** argv)
{
    const std::string w = argc > 1 ? argv[1] : "all"; auto is = [&] (const char* s) { return w == s || w == "all"; };
    if (is ("align")) align(); if (is ("random")) randomTest(); if (is ("blocks")) blocks(); if (is ("presets")) presetsTest(); if (is ("edges")) edges(); if (is ("cpu")) cpu(); if (is ("edits")) edits(); if (is ("state")) state(); if (is ("export")) exportTest();
    if (w == "audio") audio (argc > 2 ? argv[2] : ".");
    std::printf ("%s\n", bad ? "FAILED" : "all passed"); return bad ? 1 : 0;
}
