// Biome: cuts, fades, repeats, beds, live changes, sessions. Part 1 to 5 as the first argument (all without one), so they can run side by side.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Biome/Source plugins/alternative/Biome/tests/t_biome_cuts.cpp
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <vector>
#include <xmmintrin.h>
#include "SkDsp.h"
#include "SkSpatial.h"
#include "BiomeParams.h"
#include "BiomePrep.h"
#define private public
#include "BiomeDsp.h"
#undef private
#include "biome_sounds.h"
using namespace bio;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
static std::vector<float> defs() { std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static std::vector<float> only (int layer, float den) { auto p = defs(); for (int l = 0; l < kSpots; ++l) p[(size_t) (pDen0 + l)] = l == layer ? den : 0; p[pBLvl0] = -48; return p; }
static void ready (Dsp& d, double sr = SR) { Dsp::prepareMemory (d.memAudio(), d.memMeta(), sr, d.memPrep()); d.memorySwapped(); }
static void spotIn (Dsp& d, int slot, const V& x, int cat) { put (d, slot, prep::chooseSpot (x, SR, 8.0, cat)); d.memMeta()[(size_t) slot * 3 + 2] = hintFlag (cat); }
static void bedIn (Dsp& d, int tile, const V& L, const V& R) { std::vector<V> parts; const float f = prep::chooseBed (L, R, SR, parts); for (int k = 0; k < kBedParts; ++k) { put (d, bedPart (tile, k), parts[(size_t) k]); d.memMeta()[(size_t) bedPart (tile, k) * 3 + 2] = k == 0 ? f : 1; } }
static std::unique_ptr<Dsp> make (double sr = SR) { auto d = std::make_unique<Dsp>(); d->prepare (sr); return d; }
static double db (double x) { return 20 * std::log10 (std::max (1e-9, x)); }

static void cuts()
{
    struct K { const char* n; V (*f) (double, unsigned); double secs, noise; int cat; };
    auto hf = [] (double, unsigned s) { return hit (s); };
    const K ks[] = { { "birds", birds, 40, 0, cBirds }, { "birds, noisy", birds, 40, .1, cBirds }, { "speech", speech, 40, 0, cVoices }, { "speech, noisy", speech, 40, .1, cVoices }, { "speech 6 s", speech, 6, 0, cVoices },
        { "footsteps", steps, 40, 0, cSteps }, { "steps, noisy", steps, 40, .1, cSteps }, { "bell", bell, 5, 0, cBells }, { "hit", hf, .4, 0, cImpacts }, { "rain", rain, 40, 0, cRain }, { "fire", fire, 40, 0, cFire }, { "gusts", gust, 40, 0, cWind }, { "stream", stream, 40, 0, cWater } };
    for (auto& k : ks) for (float var : { 0.f, 30.f, 60.f, 100.f })
    {
        auto d = make(); for (int i = 0; i < 4; ++i) { V x = k.f (k.secs, 11u + 7u * (unsigned) i); if (k.noise > 0) hiss (x, k.noise, 77); spotIn (*d, i, x, k.cat); } ready (*d);
        auto p = only (0, 14); p[pVariation] = var; d->setParams (p.data()); d->regenerate (5); d->roll();
        int sharpA = 0, sharpB = 0, n = 0, row = 0, prev = -1; double mn = 1e9, mean = 0, ret = 0; int nret = 0; std::map<int, int> last;
        for (int i = 0; i < 300; ++i)
        {
            d->fire (0); Dsp::Voice* v = nullptr; for (auto& x : d->voices) if (x.on) v = &x; if (v == nullptr) continue;
            const float* a = d->mAudio.data() + (size_t) (v->slot / kMaxFiles) * (size_t) d->cap + d->spot (v->slot).start; const int len = v->len; const double L = loudest (a, len);
            auto lv = [&] (double at) { return lev (a, len, at, 16) / L; };
            const double fi = v->fin * v->inc, fo = v->fout * v->inc, A = v->from, B = v->endAt;
            const bool cutA = lv (A + .012 * SR) > .1 && (A < .02 * SR ? lev (a, len, .0004 * SR, .8) > .1 * L && k.cat != cBells && k.cat != cImpacts : lv (A - .012 * SR) > .1);
            const bool cutB = lv (B - .03 * SR) > .1 && (B > len - .02 * SR || lv (B + .012 * SR) > .1);
            sharpA += cutA && fi < .09 * SR; sharpB += cutB && fo < .09 * SR;
            mn = std::min (mn, (B - A) / SR); mean += (B - A) / SR; row += v->slot == prev; prev = v->slot; ++n;
            const int c = v->slot * 1000 + (int) (A / 4800); if (last.count (c)) { ret += i - last[c]; ++nret; } last[c] = i;
            if (var <= 0) CHECK (A == 0 && B == len, "%s: Variation 0 plays all of it", k.n);
            v->on = false;
        }
        std::printf ("%-14s var %3.0f: kinds %d%d%d%d, %3d plays, sharp cuts %d / %d, play %.1f s (shortest %.1f), same start back after %.0f plays, same file in a row %d\n", k.n, var, d->spot (pieceOf (0)).kind, d->spot (pieceOf (1)).kind, d->spot (pieceOf (2)).kind, d->spot (pieceOf (3)).kind, n, sharpA, sharpB, mean / n, mn, nret ? ret / nret : 999, row);
        CHECK (sharpA + sharpB == 0, "%s var %.0f: sharp cuts %d %d", k.n, var, sharpA, sharpB); CHECK (row == 0, "%s: the same file in a row", k.n); CHECK (mn > (k.secs < 1 ? .3 : .49), "%s: a scrap of %.2f s", k.n, mn);
    }
    // one short sound: it still plays, never the same way twice
    auto d = make(); spotIn (*d, 0, hit (3), cImpacts); ready (*d); auto p = only (0, 14); d->setParams (p.data()); d->roll(); double inc = 0; int same = 0, n = 0;
    for (int i = 0; i < 200; ++i) { d->fire (0); for (auto& v : d->voices) if (v.on) { same += std::abs (v.inc - inc) < 0.003; inc = v.inc; ++n; v.on = false; } } CHECK (n == 200 && same < 10, "one hit: %d plays, %d like the last", n, same);
    // loudness: very different sounds come out close
    auto e = make(); const V xs[] = { birds (6, 1), speech (6, 2), rain (6, 4), bell (5, 5), hit (6), steps (6, 3) }; double lo = 99, hi = -99; for (int i = 0; i < 6; ++i) { put (*e, i, xs[i]); } ready (*e);
    for (int i = 0; i < 6; ++i) { const auto& s = e->spot (pieceOf (i)); const double l = db (s.gain * prep::loudness (xs[i].data(), (int) xs[i].size(), SR, s.kind == SpotInfo::flowing)); lo = std::min (lo, l); hi = std::max (hi, l); std::printf ("loudness of sound %d: %.1f dB, gain %.1f dB\n", i, l, db (s.gain)); }
    std::printf ("loudness spread %.1f dB\n", hi - lo); CHECK (hi - lo < 13, "spread %.1f", hi - lo);
    // names
    CHECK (categoryOfName ("Footsteps Gravel 01") == cSteps && categoryOfName ("crow_distant_call") == cBirds && categoryOfName ("CRWDWalla_Tavern_AB_Lib") == cVoices && categoryOfName ("Wind Chime") == cBells && categoryOfName ("Untitled 7") == -1, "names");
}

// several files on one tile
static void tiles()
{
    auto fileOf = [] (V x, int cat, double r = SR) { prep::FileIn f; f.x = std::move (x); f.rate = r; f.cat = cat; return f; };
    // sharing out 8 s
    auto sh = prep::shareOut ({ .4, .4, 5, 60, 1 }, 8, kMaxFiles); CHECK (sh[0] == .4 && std::abs (sh[2] - 5) < 1e-6 && sh[3] == 0 && sh[4] > .99, "share %.2f %.2f %.2f %.2f %.2f", sh[0], sh[1], sh[2], sh[3], sh[4]);
    sh = prep::shareOut ({ 60, 60 }, 8, kMaxFiles); CHECK (std::abs (sh[0] - sh[1]) < .03 && sh[0] > 3.9 && sh[0] + sh[1] < 8, "two long ones %.2f %.2f", sh[0], sh[1]); sh = prep::shareOut ({ 90 }, 8, kMaxFiles); CHECK (sh[0] > 7.97, "one long one %.2f", sh[0]); sh = prep::shareOut ({ 7.999 }, 8, kMaxFiles); CHECK (sh[0] > 7.9, "one of 8 s %.2f", sh[0]);
    sh = prep::shareOut (std::vector<double> (20, .3), 8, kMaxFiles); CHECK (std::count_if (sh.begin(), sh.end(), [] (double v) { return v > 0; }) == kMaxFiles, "twelve at most");
    // ten hits on a tile, one of them 24 dB down, against one tile with one hit
    auto fill = [&] (Dsp& d, int tile, int n, double quiet) { std::vector<float> a, t; for (int i = 0; i < n; ++i) { V x = hit (200u + 13u * (unsigned) (tile * 20 + i)); if (i == 3) for (auto& v : x) v *= (float) quiet; CHECK (prep::append (a, SR, t, fileOf (x, cImpacts)), "append %d", i); } put (d, tile, a); std::copy (t.begin(), t.end(), d.mMeta.begin() + kSlots * 3 + tile * kTail); };
    auto d = make(); for (int t = 0; t < 4; ++t) fill (*d, t, 10, .06); ready (*d);
    double lo = 99, hi = -99; for (int i = 0; i < 10; ++i) { const auto& s = d->spot (pieceOf (0, i)); CHECK (s.len > 0 && s.cat == cImpacts && s.kind == SpotInfo::whole, "piece %d", i); const double l = db (s.gain * prep::loudness (d->mAudio.data() + s.start, s.len, SR, false)); lo = std::min (lo, l); hi = std::max (hi, l); } CHECK (hi - lo < 4, "files in a tile are %.1f dB apart", hi - lo); CHECK (d->spot (pieceOf (0, 10)).len == 0, "no eleventh");
    auto p = only (0, 14); d->setParams (p.data()); d->roll(); std::map<int, int> last; int least = 999; double sum = 0; int c = 0;
    for (int i = 0; i < 600; ++i) { d->fire (0); for (auto& v : d->voices) if (v.on) { CHECK (v.from == 0 && v.endAt == d->spot (v.slot).len, "a hit is whole"); if (last.count (v.slot)) { least = std::min (least, i - last[v.slot]); sum += i - last[v.slot]; ++c; } last[v.slot] = i; v.on = false; } }
    std::printf ("40 hits on four tiles: %d heard, one comes back after %d plays at the soonest, %.0f on average (%.0f s at 14 a minute); loudness %.1f dB apart\n", (int) last.size(), least, sum / c, sum / c * 60 / 14, hi - lo); CHECK (last.size() == 40 && least >= 20, "pool %d %d", (int) last.size(), least);
    // nothing of the neighbour is heard: a loud tone beside a soft one
    { std::vector<float> a, t; V x ((size_t) 9600), y ((size_t) 9600); for (size_t i = 0; i < x.size(); ++i) { const double w = hann (i / 9600.0); x[i] = (float) (.9 * w * std::sin (.3 * (double) i)); y[i] = (float) (.01 * w * std::sin (.05 * (double) i)); } prep::append (a, SR, t, fileOf (x, -1)); prep::append (a, SR, t, fileOf (y, -1)); prep::append (a, SR, t, fileOf (x, -1)); auto q = make(); put (*q, 0, a); std::copy (t.begin(), t.end(), q->mMeta.begin() + kSlots * 3); ready (*q); double m = 0; const auto& s = q->spot (pieceOf (0, 1)); for (double at = 0; at < s.len; at += .37) m = std::max (m, std::abs (q->readPiece (pieceOf (0, 1), at))); CHECK (m < .0101, "a neighbour bleeds in %.3f", m);
      // take the middle one out, and a file at another rate
      CHECK (prep::takeOut (a, SR, t, 1) && prep::filesIn (t) == 2 && ! prep::takeOut (a, SR, t, 2), "take out"); CHECK (std::abs (a.size() / SR - t[4]) < 1e-3, "ends"); const size_t was = a.size(); prep::append (a, SR, t, fileOf (V (44100, .1f), cSteps, 44100)); CHECK (std::abs ((double) (a.size() - was) / SR - 1.02) < .02 && t[8] == cSteps + 1, "another rate %.3f", (double) (a.size() - was) / SR); }
    // mixed kinds on one tile: birds in phrases, a hit whole, rain flowing; cuts stay inside their own file
    { std::vector<float> a, t; prep::append (a, SR, t, fileOf (birds (3, 4), cBirds)); prep::append (a, SR, t, fileOf (hit (5), cImpacts)); prep::append (a, SR, t, fileOf (rain (4, 6), cRain)); auto q = make(); put (*q, 0, a); std::copy (t.begin(), t.end(), q->mMeta.begin() + kSlots * 3); ready (*q); CHECK (q->spot (0).kind == SpotInfo::phrases && q->spot (1).kind == SpotInfo::whole && q->spot (2).kind == SpotInfo::flowing, "kinds %d %d %d", q->spot (0).kind, q->spot (1).kind, q->spot (2).kind); q->setParams (p.data()); q->roll(); for (int i = 0; i < 300; ++i) { q->fire (0); for (auto& v : q->voices) if (v.on) { CHECK (v.from >= 0 && v.endAt <= q->spot (v.slot).len + 1 && v.endAt > v.from, "cut %f %f", v.from, v.endAt); v.on = false; } } }
}

// scheduling and live changes
static void live()
{
    double o[8];
    { auto d = make(); for (int s = 0; s < 4; ++s) spotIn (*d, s, hit ((unsigned) s), cImpacts); ready (*d); double worst = 0, tot = 0; for (unsigned t = 1; t <= 40; ++t) { auto p = only (0, 1); d->setParams (p.data()); d->regenerate (t); d->process (0, 0, o); const double w0 = d->due[0]; p[pDen0] = 60; d->setParams (p.data()); const int f = d->fired; long i = 0; while (d->fired == f && i < 20 * 48000) { d->process (0, 0, o); ++i; } worst = std::max (worst, i / SR); tot += i / SR; (void) w0; } std::printf ("Density 1 to 60/min: next sound after %.2f s on average, %.2f s at most\n", tot / 40, worst); CHECK (worst < 4, "Density acts late: %.1f s", worst); }
    { // the first sounds follow the roll
      std::set<long> first; for (unsigned s : { 1u, 2u, 99u, 7u }) { auto d = make(); for (int i = 0; i < 4; ++i) spotIn (*d, i, hit ((unsigned) i), cImpacts); ready (*d); d->regenerate (s); auto p = only (0, 20); d->setParams (p.data()); long i = 0; while (d->fired == 0 && i < 30 * 48000) { d->process (0, 0, o); ++i; } first.insert (i); } CHECK (first.size() == 4, "first sounds the same for other rolls"); }
    { // average density kept
      auto d = make(); for (int i = 0; i < 4; ++i) spotIn (*d, i, hit ((unsigned) i), cImpacts); ready (*d); auto p = only (0, 60); d->setParams (p.data()); for (long i = 0; i < 180 * 48000; ++i) d->process (0, 0, o); std::printf ("60/min for 3 minutes: %d sounds\n", d->fired); CHECK (d->fired > 150 && d->fired < 210, "density %d", d->fired); }
    { // speech takes turns
      auto d = make(); for (int i = 0; i < 4; ++i) spotIn (*d, i, speech (6, 5u + (unsigned) i), cVoices); ready (*d); auto p = only (0, 40); d->setParams (p.data()); int most = 0; for (long i = 0; i < 60 * 48000; ++i) { d->process (0, 0, o); int c = 0; for (auto& v : d->voices) c += v.on; most = std::max (most, c); } CHECK (most == 1, "%d voices at once", most); CHECK (d->fired > 8, "speech went quiet: %d", d->fired); }
    { // levels glide, new sounds fade: the largest step between samples against the steady one
      auto d = make(); bedIn (*d, 0, rain (30, 5), {}); for (int i = 0; i < 4; ++i) spotIn (*d, i, rain (20, 40u + (unsigned) i), cRain); ready (*d); auto p = only (0, 30); p[pBLvl0] = -6; p[pRoom] = 40; d->setParams (p.data()); double prev = 0; auto runFor = [&] (double secs) { double m = 0; for (long i = 0; i < (long) (secs * SR); ++i) { d->process (0, 0, o); m = std::max (m, std::abs (o[0] - prev)); prev = o[0]; } return m; };
      runFor (2); const double base = runFor (3); double worst = 0; for (auto ch : std::vector<std::pair<int, float>> { { pLevel, -20 }, { pLevel, 0 }, { pBLvl0, -48 }, { pBLvl0, -6 }, { pBWide0, 0 }, { pBWide0, 100 }, { pRoom, 100 }, { pLvl0, -30 }, { pLvl0, 0 } }) { p[(size_t) ch.first] = ch.second; d->setParams (p.data()); worst = std::max (worst, runFor (.4)); }
      std::printf ("largest step: steady %.3f, while turning controls %.3f\n", base, worst); CHECK (worst < base * 1.5, "a control clicks: %.3f against %.3f", worst, base);
      auto a = d->mAudio, m = d->mMeta; Prep pr; { auto e = make(); bedIn (*e, 0, rain (30, 99), {}); spotIn (*e, 0, birds (20, 3), cBirds); std::copy (a.begin() + d->cap, a.begin() + 24 * d->cap, e->mAudio.begin() + d->cap); std::copy (m.begin() + 3, m.begin() + 72, e->mMeta.begin() + 3); a = e->mAudio; m = e->mMeta; } Dsp::prepareMemory (a, m, SR, pr);
      double sw = 0; int waited = 0; while (! d->readyForSwap()) { for (int i = 0; i < 128; ++i) { d->process (0, 0, o); sw = std::max (sw, std::abs (o[0] - prev)); prev = o[0]; } ++waited; } std::swap (d->mAudio, a); std::swap (d->mMeta, m); std::swap (d->mPrep, pr); d->memorySwapped(); sw = std::max (sw, runFor (2)); std::printf ("loading sounds while it plays: waits %d blocks, largest step %.3f\n", waited, sw); CHECK (sw < base * 1.5 && waited > 2 && waited < 12, "loading clicks %.3f, %d", sw, waited); }
    { // 32 voices: the quietest makes room
      auto d = make(); for (int s = 0; s < 24; ++s) spotIn (*d, s, rain (20, (unsigned) s), cRain); ready (*d); auto p = defs(); for (int l = 0; l < kSpots; ++l) { p[(size_t) (pDen0 + l)] = 120; } p[pActivity] = 200; d->setParams (p.data()); int most = 0; double pk = 0; for (long i = 0; i < 20 * 48000; ++i) { d->process (0, 0, o); int c = 0; if (i % 480 == 0) { for (auto& v : d->voices) c += v.on; most = std::max (most, c); } pk = std::max (pk, std::abs (o[0])); } std::printf ("24 x 240/min: %d voices at most, %d fired in 20 s, peak %.2f\n", most, d->fired, pk); CHECK (most <= Dsp::kVoices && pk <= .9 && std::isfinite (pk), "voices"); Dsp::View w; d->fillView (w); CHECK (w.n == Dsp::kShown, "view %d", w.n); }
    { auto d = make(); spotIn (*d, 0, hit (1), cImpacts); ready (*d); auto p = only (0, 30); d->setParams (p.data()); while (d->fired == 0) d->process (0, 0, o); p[pDen0] = 0; d->setParams (p.data()); for (int i = 0; i < 96000; ++i) d->process (0, 0, o); CHECK (d->flash[0] < .01, "the marker stays lit"); }
}

static void bedsAndSessions()
{
    double o[8];
    for (int stereo : { 0, 1 }) for (int two : { 0, 1 })
    {
        auto d = make(); bedIn (*d, 0, rain (100, 5), stereo ? rain (100, 6) : V {}); if (two) bedIn (*d, 1, rain (100, 15), stereo ? rain (100, 16) : V {}); ready (*d);
        const auto& i = d->bedInfo (0); std::printf ("bed kept: %.1f s, %d side(s), %d parts\n", i.len / SR, i.chans, i.parts); CHECK (i.len / SR > (stereo ? 23.8 : 47.7), "bed length");
        // where each side reads from, for an hour, without the sound
        std::map<int, double> heardAt; std::vector<double> back; Dsp::Section cur, next; d->roll(); d->clock = 0; d->chooseSection (0, cur, nullptr); double t = 0;
        while (t < 3600) { for (int side = 0; side < (stereo ? 1 : 2); ++side) for (double x = 0; x < cur.len / SR - 1.5; x += .5) { const int key = cur.tile * 1000 + (int) (((side ? cur.fromR : cur.fromL) / SR + x) * 2); if (heardAt.count (key)) back.push_back (std::abs (t + x - heardAt[key])); heardAt[key] = t + x; } t += (cur.len - d->bedCross (cur.tile)) / SR; d->clock = (long long) (t * SR); cur.at = cur.len - d->bedCross (cur.tile); d->chooseSection (0, next, &cur); cur = next; }
        std::sort (back.begin(), back.end()); std::printf ("  %s, %s: the same moment back after %.0f s (median), one time in ten sooner than %.0f s\n", stereo ? "stereo" : "mono", two ? "two files" : "one file", back[back.size() / 2], back[back.size() / 10]); CHECK (back[back.size() / 2] > 12, "bed repeats too soon");
    }
    { // joins between parts: a sine across them, also after the kit has resampled every part by itself
      const int n = (int) (47 * SR); V s ((size_t) n); for (int i = 0; i < n; ++i) s[(size_t) i] = .5f * (float) std::sin (6.2831853 * 1000.0 * i / SR);
      auto d = make(); bedIn (*d, 0, s, {}); ready (*d); double e = 0; const auto& in = d->bedInfo (0); double off = 0; { double best = 1e9; for (int k = 0; k < 48; ++k) { double c = 0; for (int i = 5000; i < 5200; ++i) c += std::abs (d->bedSample (0, 0, i) - .5 * std::sin (6.2831853 * 1000.0 * (i + k) / SR)); if (c < best) { best = c; off = k; } } }
      for (int i = 100; i < in.len - 100; ++i) e = std::max (e, std::abs (d->bedSample (0, 0, i) - .5 * std::sin (6.2831853 * 1000.0 * (i + off) / SR))); std::printf ("joins at one rate: worst error %.1f dB\n", db (e)); CHECK (e < 1e-3, "joins %.4f", e);
      for (double r2 : { 44100.0, 96000.0 }) { auto q = make (r2); const double ratio = SR / r2; for (int k = 0; k < kBedParts; ++k) { const int sl = bedPart (0, k), len = (int) d->mMeta[(size_t) sl * 3], ol = std::min (q->cap, (int) (len / ratio)); sk::resampleSinc (d->mAudio.data() + (size_t) sl * d->cap, len, ratio, q->mAudio.data() + (size_t) sl * q->cap, ol); q->mMeta[(size_t) sl * 3] = (float) ol; q->mMeta[(size_t) sl * 3 + 1] = .5f; q->mMeta[(size_t) sl * 3 + 2] = d->mMeta[(size_t) sl * 3 + 2]; } ready (*q, r2);
          double w = 0; const auto& qi = q->bedInfo (0); for (int i = 2000; i < qi.len - 2000; ++i) w = std::max (w, std::abs (q->bedSample (0, 0, i) - .5 * std::sin (6.2831853 * 1000.0 * (i / r2 + off / SR)))); std::printf ("joins after 48 kHz to %.0f: worst error %.1f dB, %.1f s\n", r2, db (w / .5), qi.len / r2); CHECK (w / .5 < .02, "joins at %.0f: %.4f", r2, w / .5); } }
    { // the level through the crossfades: noise and a steady hum
      for (int hum : { 0, 1 }) { V x = hum ? blank (60) : rain (60, 8); if (hum) for (size_t i = 0; i < x.size(); ++i) { const double t = i / SR; x[i] = (float) (.3 * std::sin (6.2831853 * 100 * t) + .15 * std::sin (6.2831853 * 200 * t + 1) + .08 * std::sin (6.2831853 * 300 * t + 2)); } auto d = make(); bedIn (*d, 0, x, {}); ready (*d); auto p = only (0, 0); p[pBLvl0] = -6; p[pRoom] = 0; d->setParams (p.data()); std::vector<float> y; for (long i = 0; i < 90 * 48000; ++i) { d->process (0, 0, o); y.push_back ((float) o[0]); } double lo = 1e9, hi = 0; for (size_t c = 48000; c + 12000 < y.size(); c += 6000) { const double l = lev (y.data(), (int) y.size(), (double) c, hum ? 100 : 1000); lo = std::min (lo, l); hi = std::max (hi, l); } std::printf ("%s bed: level moves %.1f dB in 90 s\n", hum ? "hum" : "rain", db (hi / lo)); CHECK (db (hi / lo) < 4, "bed level %.1f", db (hi / lo)); } }
    { // a session of 1.5: 28 slots of up to 8 s, flags 1. Everything sounds from its own tile; short beds loop
      auto d = make(); for (int s = 0; s < 28; ++s) put (*d, s, s < 24 ? birds (4, (unsigned) s + 1) : load8 (rain (20, (unsigned) s))); ready (*d); for (int s = 0; s < 24; ++s) CHECK (d->spot (pieceOf (s)).len > 0 && d->spot (pieceOf (s)).cat == -1, "old one-shot %d", s); for (int b = 0; b < 4; ++b) CHECK (d->bedInfo (b).parts == 1 && Dsp::isShort (d->bedInfo (b), SR), "old bed %d", b); auto p = defs(); d->setParams (p.data()); Dsp::View w; double pk = 0; for (int i = 0; i < 20 * 48000; ++i) { d->process (0, 0, o); pk = std::max (pk, std::abs (o[0])); } d->fillView (w); CHECK (pk > .02 && w.bedLevel[0] > 0 && d->fired > 5, "old session plays"); CHECK (std::abs (w.slotLen[24] - 8) < .1, "old bed %.1f s", w.slotLen[24]); }
    { // Lock Randomness: the kit puts a clean copy back, with the sounds and what is known of them; two passes are the same to the sample, also after a pass that ended anywhere
      auto d = make(); for (int s = 0; s < 24; ++s) spotIn (*d, s, s % 2 ? birds (20, (unsigned) s) : rain (20, (unsigned) s), s % 2 ? cBirds : cRain); bedIn (*d, 0, rain (60, 5), rain (60, 6)); ready (*d); Dsp clean; clean.prepare (SR); std::vector<float>().swap (clean.mAudio); std::vector<float>().swap (clean.mMeta); clean.mPrep = Prep(); auto p = defs(); p[pActivity] = 170; std::vector<double> A, B;
      for (int pass = 0; pass < 3; ++pass) { std::vector<float> a, m; Prep k; std::swap (a, d->mAudio); std::swap (m, d->mMeta); std::swap (k, d->mPrep); *d = clean; std::swap (a, d->mAudio); std::swap (m, d->mMeta); std::swap (k, d->mPrep); d->memorySwapped(); d->regenerate (77); auto& out = pass == 1 ? A : B; out.clear(); const long n = (pass == 0 ? 7 : 40) * 48000; for (long i = 0; i < n; ++i) { if (i % 512 == 0) d->setParams (p.data()); d->process (0, 0, o); out.push_back (o[0]); } }
      CHECK (A == B, "two locked renders differ"); CHECK (std::abs (A[0]) < .01, "a locked start clicks %.3f", A[0]); }
}

// every preset, layout and rate; the cost
static void presetsAll()
{
    const V b1 = birds (30, 1), sp = speech (30, 2), st = steps (30, 3), ra = rain (30, 4), fi = fire (30, 5), be = bell (5, 6), hi = hit (7);
    const V* xs[] = { &b1, &sp, &st, &ra, &fi, &be, &hi }; const int cs[] = { cBirds, cVoices, cSteps, cRain, cFire, cBells, cImpacts };
    auto src = make(); for (int s = 0; s < 24; ++s) spotIn (*src, s, *xs[s % 7], cs[s % 7]); bedIn (*src, 0, rain (60, 8), rain (60, 9)); bedIn (*src, 2, rain (60, 18), {}); ready (*src);
    int k = 0; for (auto& pr : presets())
    {
        auto p = defs(); for (auto& kv : pr.values) p[(size_t) kv.first] = kv.second; const auto mode = (sk::OutMode) (k++ % 4);
        auto d = make(); d->mAudio = src->mAudio; d->mMeta = src->mMeta; ready (*d); d->setOutput (mode, 0.3); d->setParams (p.data()); double o[8], pk = 0, e = 0; bool fin = true; const long n = 15 * 48000; const auto t0 = std::chrono::steady_clock::now();
        for (long i = 0; i < n; ++i) { d->process (0, 0, o); for (double x : o) { fin = fin && std::isfinite (x); pk = std::max (pk, std::abs (x)); } e += o[0] * o[0]; }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); std::printf ("%-26s layout %d: peak %.2f, level %.1f dB, %.0f x real time\n", pr.name, (int) mode, pk, db (std::sqrt (e / n)), 15 / sec); CHECK (fin && pk < .93 && pk > .005, "%s", pr.name); CHECK (15 / sec > 12, "%s too slow", pr.name);
    }
    for (double r2 : { 44100.0, 96000.0, 192000.0 }) { auto d = make (r2); const V t = birds (8, 4); put (*d, 0, t); put (*d, 24, load8 (rain (20, 3))); ready (*d, r2); auto p = defs(); p[pActivity] = 200; d->setParams (p.data()); double o[8]; bool fin = true; double pk = 0; for (long i = 0; i < (long) (8 * r2); ++i) { d->process (0, 0, o); fin = fin && std::isfinite (o[0]); pk = std::max (pk, std::abs (o[0])); } CHECK (fin && pk > .005, "%.0f Hz", r2); }
}

int main (int argc, char** argv)
{
    _mm_setcsr (_mm_getcsr() | 0x8040);   // no denormals, as in the plugin (SkProcessor.h)
    const int part = argc > 1 ? std::atoi (argv[1]) : 0;
    if (part == 0 || part == 1) cuts();
    if (part == 0 || part == 5) tiles();
    if (part == 0 || part == 2) live();
    if (part == 0 || part == 3) bedsAndSessions();
    if (part == 0 || part == 4) presetsAll();
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
