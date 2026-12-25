// What the five machines share (Deadfall, Caltrop, Springald, Testudo, Palisade), no JUCE: machines_test <part> (random, rows, slide, muster, midi, held)
//   I=plugins/instruments; g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I $I/Deadfall/Source -I $I/Caltrop/Source -I $I/Springald/Source -I $I/Testudo/Source -I $I/Palisade/Source $I/tests/machines_test.cpp -o /tmp/machines
#include "DeadfallDsp.h"
#include "CaltropDsp.h"
#include "SpringaldDsp.h"
#include "TestudoDsp.h"
#include "PalisadeDsp.h"
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
using sk::steps::Pattern;
static int fails = 0;
static void check (bool ok, const std::string& what, double got) { std::printf ("%s  %-78s %g\n", ok ? "pass" : "FAIL", what.c_str(), got); if (! ok) ++fails; }
template <class P> static std::vector<float> values (const P& info, int n) { std::vector<float> v; for (int i = 0; i < n; ++i) v.push_back (info[i].def); return v; }

template <class D> struct Rig
{
    std::unique_ptr<D> d = std::make_unique<D>(); std::vector<float> v; double beat = 0; float peak = 0; bool bad = false;
    Rig (std::vector<float> values) : v (std::move (values)) { d->prepare (48000); d->regenerate (7); d->reset(); }
    Pattern& pat() { return const_cast<Pattern&> (d->pattern()); }
    std::vector<float> play (double secs, bool host = true, int block = 256)
    {
        std::vector<float> o; const int n = (int) (secs * 48000); double y[8];
        for (int i = 0; i < n; ++i) { if (i % block == 0) { d->setTransport (120, beat, host); d->setParams (v.data()); } d->process (0, 0, y); beat += 120.0 / 60 / 48000; for (double x : y) { if (! std::isfinite (x)) bad = true; peak = std::max (peak, (float) std::abs (x)); } o.push_back ((float) (y[0] + y[1])); }
        return o;
    }
};
static double energy (const std::vector<float>& a, size_t from, size_t to) { double e = 0; for (size_t i = from; i < to && i < a.size(); ++i) e += a[i] * a[i]; return e; }
static double apart (const std::vector<float>& a, const std::vector<float>& b) { double d = 0; for (size_t i = 0; i < a.size(); ++i) d = std::max (d, (double) std::abs (a[i] - b[i])); return d; }

// every dial's random amount: it changes the hits, a repeat of the transport with the same seed gives the same ones, and nothing leaves its range
template <class D, class P> static void scatter (const std::string& name, const P& info, int n, int first, const int* which, int dials, int takes, const std::vector<float>& base0, int material, float other)
{
    auto base = base0; int moved = 0, same = 0; float peak = 0; bool bad = false; std::string dead;
    auto go = [&] (const std::vector<float>& v) { Rig<D> r (v); for (int i = 0; i < 16; i += 4) r.pat().on[i] = 1; auto a = r.play (1.0); peak = std::max (peak, r.peak); bad = bad || r.bad; return a; };
    base[(size_t) takes] = 1; (void) n;
    for (int i = 0; i < dials; ++i) {   // (from three quarters of the dial: a floor below that is out of reach, and on a second material where the first has no use for it)
        auto v = base; const int q = which[i]; v[(size_t) q] = 0.25f * info[q].lo + 0.75f * info[q].hi; auto still = go (v); v[(size_t) (first + i)] = 100; auto a = go (v), b = go (v); same += apart (a, b) == 0.0;
        if (apart (a, still) <= 1.0e-4) { v[(size_t) material] = other; a = go (v); v[(size_t) (first + i)] = 0; still = go (v); }
        if (apart (a, still) > 1.0e-4) ++moved; else dead += std::string (" ") + info[first + i].name;
    }
    check (moved == dials, name + ": every random amount moves its hits" + dead, moved); check (same == dials, name + ": and the same seed gives the same hits", same);
    auto v = base; for (int i = 0; i < dials; ++i) v[(size_t) (first + i)] = 100; Rig<D> r (v); for (int i = 0; i < 16; ++i) r.pat().on[i] = 1; r.play (4.0); check (! (bad || r.bad) && std::max (peak, r.peak) <= 1.0f, name + ": all of them at once stay finite and under full scale", std::max (peak, r.peak));
}
static void randomTest()
{
    auto d = values (dfl::kParams, dfl::kNumParams); d[dfl::pGrowl] = 40; d[dfl::pHold] = 30; d[dfl::pEcho] = 40; d[dfl::pYard] = 30; d[dfl::pSpring] = 90; d[dfl::pDecay] = 2; scatter<dfl::Dsp> ("Deadfall", dfl::kParams, dfl::kNumParams, dfl::pRandom, dfl::kDials, dfl::kNumDials, dfl::pTakes, d, dfl::pOver, 1);
    auto c = values (clt::kParams, clt::kNumParams); c[clt::pYard] = 30; c[clt::pBend] = 6; c[clt::pUnder] = 0; scatter<clt::Dsp> ("Caltrop", clt::kParams, clt::kNumParams, clt::pRandom, clt::kDials, clt::kNumDials, clt::pTakes, c, clt::pUnder, 3);
    auto s = values (spr::kParams, spr::kNumParams); s[spr::pYard] = 30; scatter<spr::Dsp> ("Springald", spr::kParams, spr::kNumParams, spr::pRandom, spr::kDials, spr::kNumDials, spr::pTakes, s, spr::pString, 1);
    auto t = values (tst::kParams, tst::kNumParams); t[tst::pYard] = 30; t[tst::pShut] = 40; scatter<tst::Dsp> ("Testudo", tst::kParams, tst::kNumParams, tst::pRandom, tst::kDials, tst::kNumDials, tst::pTakes, t, tst::oWall, 3);
    auto p = values (pal::kParams, pal::kNumParams); p[pal::pYard] = 30; p[pal::pBuzz] = 50; p[pal::pRail] = 80; p[pal::pThrow] = 1; scatter<pal::Dsp> ("Palisade", pal::kParams, pal::kNumParams, pal::pRandom, pal::kDials, pal::kNumDials, pal::pTakes, p, pal::oMat, 1);
}

static void rows()
{   // Caltrop's three rows: each plays its own sound, and the first is the plugin as it was
    auto v = values (clt::kParams, clt::kNumParams); v[clt::pTakes] = 1;
    auto go = [&] (int row, int preset, std::string* text = nullptr) { Rig<clt::Dsp> r (v); if (preset >= 0 && row > 0) r.d->usePreset (row, preset); for (int i = 0; i < 16; i += 4) r.pat().on[Pattern::cell (row, i)] = 1; if (text) *text = r.d->saveExtra(); return r.play (1.0); };
    std::string text; const auto one = go (0, -1), two = go (1, 3), other = go (1, 9, &text), three = go (2, 3); check (energy (one, 0, 48000) > 1 && energy (two, 0, 48000) > .1 && energy (three, 0, 48000) > .1, "Caltrop: every row sounds", energy (two, 0, 48000));
    check (apart (one, two) > .01 && apart (two, other) > .01, "Caltrop: and with the sound it was given", apart (two, other));
    { Rig<clt::Dsp> a (v); a.d->loadExtra (text); check (a.d->rowPreset (1) == 9 && a.d->saveExtra() == text && apart (a.play (1.0), other) == 0, "Caltrop: the rows' sounds are saved with the session", a.d->rowPreset (1)); }
    { Rig<clt::Dsp> a (v), b (v); auto kept = sk::presetValues (clt::presets()[5], clt::kParams, clt::kNumParams); kept[clt::pTune] += 1.5f; a.d->keepSound (2, kept.data(), 0); const auto s = a.d->saveExtra(); b.d->loadExtra (s); check (b.d->saveExtra() == s && b.d->rowPreset (2) == -1, "Caltrop: a kept sound too, dial by dial", (double) s.size()); }
    { auto w = v; w[clt::pRow2] = -24; Rig<clt::Dsp> r (w); r.d->usePreset (1, 3); for (int i = 0; i < 16; i += 4) r.pat().on[Pattern::cell (1, i)] = 1; const auto q = r.play (1.0); const double g = 10 * std::log10 (energy (q, 0, 48000) / energy (two, 0, 48000)); check (std::abs (g + 24) < 1.5, "Caltrop: a row's level is what it says (dB)", g); }
    { auto w = v; w[clt::pRowChannels] = 1; Rig<clt::Dsp> r (w), q (v); r.play (.01); q.play (.01); r.d->midiEvent (1, 2, 42, 100); q.d->midiEvent (1, 2, 42, 100); const auto a = r.play (.5), b = q.play (.5); check (energy (a, 0, 24000) > .01 && apart (a, b) > .01, "Caltrop: MIDI channel 2 plays row 2 when asked, and the window's sound when not", apart (a, b)); }
}

template <class D, class P> static void glide (const std::string& name, const P& info, int n, int takes, std::vector<float> v)
{   // a step that slides carries the sound on to the next note: no new hit, and no click
    v[(size_t) takes] = 1; auto go = [&] (bool slide, bool second) { Rig<D> r (v); auto& p = r.pat(); p.on[0] = 1; p.row[0] = 0; if (second) { p.on[2] = 1; p.row[2] = 4; p.slide[2] = slide ? 1 : 0; } auto a = r.play (.5); check (! r.bad, name + ": finite", r.peak); return a; };
    const auto s = go (true, true), h = go (false, true), one = go (false, false); auto jump = [] (const std::vector<float>& a) { double m = 0; for (size_t i = 11800; i < 13000; ++i) m = std::max (m, (double) std::abs (a[i] - 2 * a[i - 1] + a[i - 2])); return m; };
    check (jump (s) < .7 * jump (h) || jump (s) < 2 * jump (one), name + ": a slide has no new hit", jump (s) / jump (h)); check (apart (s, one) > .01, name + ": but the note does move", apart (s, one)); (void) info; (void) n;
}
static void slide()
{
    auto d = values (dfl::kParams, dfl::kNumParams); d[dfl::pDecay] = 2; d[dfl::pHammer] = 80; glide<dfl::Dsp> ("Deadfall", dfl::kParams, dfl::kNumParams, dfl::pTakes, d);
    auto s = values (spr::kParams, spr::kNumParams); s[spr::pRange] = 80; s[spr::pKnock] = 60; glide<spr::Dsp> ("Springald", spr::kParams, spr::kNumParams, spr::pTakes, s);
    auto go = [&] (int mark) { auto v = s; v[spr::pTakes] = 1; Rig<spr::Dsp> r (v); r.pat().on[0] = 1; r.pat().velocity[0] = 70; r.pat().mark[0] = (std::uint8_t) mark; return energy (r.play (.4), 0, 19200); }; const double g = 10 * std::log10 (go (1) / go (0)); check (g > 1, "Springald: an accent is louder (dB)", g);
}

// what the Muster asks of an engine: the roof silences it, and a hit on that very sample is heard whole; a kick shakes Caltrop's loose things
template <class D, class P> static void stopped (const std::string& name, const P& info, int n, int takes)
{
    auto v = values (info, n); v[(size_t) takes] = 1; auto go = [&] (bool before) { Rig<D> r (v); r.d->midiEvent (1, 1, 48, 110); r.play (.1); r.d->event (D::evPanic, 0, 0, 0); if (before) { r.play (.2); r.d->event (D::evPanic, 0, 0, 0); } r.d->midiEvent (1, 1, 50, 110); const auto a = r.play (.3); check (! r.bad, name + ": finite", r.peak); return energy (a, 0, 14400); };
    const double q = 10 * std::log10 (go (false) / go (true)); check (std::abs (q) < 1.5, name + ": a hit on the sample of the stop is as loud as any (dB)", q);
    Rig<D> r (v); r.d->midiEvent (1, 1, 48, 110); r.play (.1); r.d->event (D::evPanic, 0, 0, 0); const auto a = r.play (.3); check (energy (a, 2000, 14400) < 1.0e-6, name + ": and otherwise it is silent", energy (a, 2000, 14400));
}
static void muster()
{
    stopped<dfl::Dsp> ("Deadfall", dfl::kParams, dfl::kNumParams, dfl::pTakes); stopped<clt::Dsp> ("Caltrop", clt::kParams, clt::kNumParams, clt::pTakes); stopped<spr::Dsp> ("Springald", spr::kParams, spr::kNumParams, spr::pTakes); stopped<pal::Dsp> ("Palisade", pal::kParams, pal::kNumParams, pal::pTakes);
    { auto v = values (pal::kParams, pal::kNumParams); auto level = [&] (double s) { Rig<pal::Dsp> r (v); r.play (.05); if (s <= 0) r.d->midiEvent (1, 1, 38, 110); else r.d->nudge (s); const auto a = r.play (.4); check (! r.bad, "Palisade: finite", r.peak); return 10 * std::log10 (energy (a, 0, 19200)); }; const double h = level (0), full = level (1), some = level (.4); check (full < h - 3 && full > some, "Palisade: shaken is quieter than struck (dB)", full - h); }
    for (int i : { 0, 8, 15, 5 })
    {
        auto v = sk::presetValues (clt::presets()[(size_t) i], clt::kParams, clt::kNumParams); auto level = [&] (double s, bool hit) { Rig<clt::Dsp> r (v); r.play (.05); if (hit) { r.d->midiEvent (1, 1, 38, 110); r.play (.0); } else r.d->nudge (s); const auto a = r.play (.4); if (hit) r.d->midiEvent (2, 1, 38, 0); const auto b = r.play (3); check (! r.bad && energy (b, 96000, 144000) < 1.0e-6, "Caltrop: it comes to rest", energy (b, 96000, 144000)); double m = 0; for (float x : a) m = std::max (m, (double) std::abs (x)); return 20 * std::log10 (m + 1e-9); };
        const double h = level (0, true), full = level (1, false), some = level (.4, false); std::printf ("      %-16s hit %.1f dB, shaken at 100 %% %.1f, at 40 %% %.1f\n", clt::presets()[(size_t) i].name, h, full, some); check (full < h - 3 && full > some, "Caltrop: shaken is quieter than struck", full - h);
    }
}

// ---------- a pattern dragged out as MIDI, played back into the same machine
struct Msg { long tick; int type, channel, d1, d2; };
static std::vector<Msg> parse (const std::string& f)
{
    std::vector<Msg> out; size_t i = 22; long t = 0; auto byte = [&] { return (int) (unsigned char) f[i++]; };
    while (i < f.size())
    {
        long d = 0; int b; do { b = byte(); d = (d << 7) | (b & 127); } while (b & 128); t += d; const int st = byte();
        if (st == 0xff) { const int kind = byte(), n = byte(); i += (size_t) n; if (kind == 0x2f) break; continue; }
        const int a = byte(), c = byte(); out.push_back ({ t, (st & 0xf0) == 0x90 && c > 0 ? 1 : (st & 0xf0) == 0xb0 ? 4 : 2, (st & 15) + 1, a, c });
    }
    return out;
}
// the file looped `loops` times at 120 to the quarter (25 samples a tick); hostOrder: note offs ahead of note ons on one tick, as a host sends them
template <class D> static std::vector<float> playFile (Rig<D>& r, const std::string& file, int quarters, int loops, bool hostOrder = true)
{
    auto msgs = parse (file); const long len = quarters * 960L;
    if (hostOrder) std::stable_sort (msgs.begin(), msgs.end(), [] (const Msg& a, const Msg& b) { auto rank = [] (const Msg& m) { return m.type == 4 ? 0 : m.type == 2 ? 1 : 2; }; return a.tick != b.tick ? a.tick < b.tick : rank (a) < rank (b); });
    std::vector<float> o; double y[8]; size_t at = 0; long loop = 0; const long n = len * 25 * loops;
    for (long i = 0; i < n; ++i)
    {
        if (i % 256 == 0) { r.d->setTransport (120, i / 24000.0, false); r.d->setParams (r.v.data()); }
        while (at < msgs.size() && (loop * len + msgs[at].tick) * 25 <= i) { const auto& m = msgs[at]; r.d->midiEvent (m.type, m.channel, m.d1, m.d2); if (++at == msgs.size()) { at = 0; ++loop; } }
        r.d->process (0, 0, y); for (double x : y) if (! std::isfinite (x)) r.bad = true; o.push_back ((float) (y[0] + y[1]));
    }
    return o;
}
static double differs (const std::vector<float>& a, const std::vector<float>& b, size_t from, size_t to)   // the difference against the signal, dB
{
    double d = 0, e = 1e-30; for (size_t i = from; i < to && i < a.size() && i < b.size(); ++i) { d += (a[i] - b[i]) * (double) (a[i] - b[i]); e += a[i] * (double) a[i]; } return 10 * std::log10 (d / e + 1e-30);
}
// how far b stands from a (ms, within 750 either way): where the loudness of the two lines up best
static double lagMs (const std::vector<float>& a, const std::vector<float>& b, size_t from, size_t to)
{
    auto env = [&] (const std::vector<float>& s) { std::vector<double> e (s.size()); double v = 0; for (size_t i = 0; i < s.size(); ++i) { v += (std::abs ((double) s[i]) - v) * 0.01; e[i] = v; } return e; };
    const auto x = env (a), y = env (b); double best = -1; long at = 0;
    for (long d = -36000; d <= 36000; d += 24) { double p = 0, q = 0, r = 0; for (size_t i = from; i < to; ++i) { const double u = x[i], w = y[(size_t) ((long) i + d)]; p += u * w; q += u * u; r += w * w; } const double c = p / std::sqrt (q * r + 1e-30); if (c > best) { best = c; at = d; } }
    return at / 48.0;
}
static void midiTest()
{
    constexpr size_t bar = 96000;   // 16 steps of a sixteenth at 120
    {   // Palisade: a marked step drops the stones of its own stake
        auto v = values (pal::kParams, pal::kNumParams); v[pal::pTakes] = 1; v[pal::pThrow] = 0; Rig<pal::Dsp> a (v), b (v), old (v);
        auto set = [] (Pattern& p) { p.clear(); p.length = 16; p.rate = 3; p.on[Pattern::cell (0, 0)] = 1; p.on[Pattern::cell (5, 4)] = 1; p.mark[Pattern::cell (5, 4)] = 1; p.mark[Pattern::cell (6, 10)] = 1; };
        set (a.pat()); const auto file = sk::steps::midiFile (a.pat(), 120, false, 46, pal::midiEdit); const auto plain = sk::steps::midiFile (a.pat(), 120, false, 46, [] (sk::steps::Hit& h) { h.note = pal::keyFor (h.lane, h.stroke); });
        const auto x = a.play (2.0), y = playFile (b, file, 4, 1), z = playFile (old, plain, 4, 1);
        check (differs (x, y, 0, bar) < -40, "Palisade: the MIDI file plays as the pattern, stones on their stakes (dB apart)", differs (x, y, 0, bar)); check (differs (x, z, 0, bar) > -20, "Palisade: (with key 46 alone it did not)", differs (x, z, 0, bar));
    }
    {   // Deadfall: a slide without Glide
        auto v = values (dfl::kParams, dfl::kNumParams); v[dfl::pTakes] = 1; v[dfl::pDecay] = 2; v[dfl::pHammer] = 80; Rig<dfl::Dsp> a (v), b (v), old (v);
        auto set = [] (Pattern& p) { p.clear(); p.length = 16; p.rate = 3; p.on[0] = p.on[2] = 1; p.row[2] = 4; p.slide[2] = 1; };
        set (a.pat()); const auto file = sk::steps::midiFile (a.pat(), 120, false, -1, [] (sk::steps::Hit& h) { dfl::midiEdit (h, 0.0); }); const auto plain = sk::steps::midiFile (a.pat(), 120, false);
        const auto x = a.play (1.0), y = playFile (b, file, 4, 1), z = playFile (old, plain, 4, 1);
        check (differs (x, y, 0, 48000) < -40, "Deadfall: a slid step slides from the MIDI file too, with Glide at 0 (dB apart)", differs (x, y, 0, 48000)); check (differs (x, z, 0, 48000) > -20, "Deadfall: (without portamento it struck again)", differs (x, z, 0, 48000));
    }
    for (int sync : { 2, 3 })   // a falling weight: the file's notes start early, so that it lands on the step
    {
        auto v = values (dfl::kParams, dfl::kNumParams); v[dfl::pTakes] = 1; v[dfl::pVary] = 0; v[dfl::pDecay] = 0.4f; v[dfl::pLetGo] = 1; v[dfl::pFallSync] = (float) sync; v[dfl::pYard] = 0; v[dfl::pEcho] = 0;
        Rig<dfl::Dsp> a (v), b (v), old (v); auto set = [] (Pattern& p) { p.clear(); p.length = 16; p.rate = 3; p.on[0] = p.on[8] = 1; };
        set (a.pat()); const double lead = dfl::midiLead (v.data(), 120); const auto file = sk::steps::midiFile (a.pat(), 120, false, -1, [lead] (sk::steps::Hit& h) { dfl::midiEdit (h, lead); }, lead); const auto plain = sk::steps::midiFile (a.pat(), 120, false);
        const auto x = a.play (8.0), y = playFile (b, file, 4, 4), z = playFile (old, plain, 4, 4);
        const double off = lagMs (x, y, 2 * bar, 3 * bar + 48000), late = lagMs (x, z, 2 * bar, 3 * bar + 48000);
        check (lead > 0 && std::abs (off) < 8, "Deadfall: a falling weight lands where the pattern lands it, lead " + std::to_string (lead) + " quarters (ms off)", off);
        if (sync == 2) check (std::abs (late) > 40, "Deadfall: (without the lead it came late, ms)", late);   // (at two quarters late is one whole hit, which sounds the same)
    }
    {   // Springald: a slide without Glide
        auto v = values (spr::kParams, spr::kNumParams); v[spr::pTakes] = 1; v[spr::pGlide] = 0; Rig<spr::Dsp> a (v), b (v), old (v);
        auto set = [] (Pattern& p) { p.clear(); p.length = 16; p.rate = 3; p.on[0] = p.on[2] = 1; p.row[2] = 4; p.slide[2] = 1; };
        set (a.pat()); const auto file = sk::steps::midiFile (a.pat(), 120, false, -1, spr::midiEdit); const auto plain = sk::steps::midiFile (a.pat(), 120, false);
        const auto x = a.play (1.0), y = playFile (b, file, 4, 1), z = playFile (old, plain, 4, 1);
        check (differs (x, y, 0, 48000) < -30, "Springald: a slid step slides from the MIDI file too, with Glide at 0 (dB apart)", differs (x, y, 0, 48000)); check (differs (x, z, 0, 48000) > differs (x, y, 0, 48000) + 10, "Springald: (without portamento it shot again)", differs (x, z, 0, 48000));
    }
    {   // Caltrop: the three rows, with "Channels play rows" on (the window switches it on as the file is dragged)
        auto v = values (clt::kParams, clt::kNumParams); v[clt::pTakes] = 1; v[clt::pRowChannels] = 1; Rig<clt::Dsp> a (v), b (v); for (auto* r : { &a, &b }) { r->d->usePreset (1, 3); r->d->usePreset (2, 9); }
        auto& p = a.pat(); p.clear(); p.length = 16; p.rate = 3; p.note = 42; p.on[Pattern::cell (0, 0)] = 1; p.on[Pattern::cell (1, 4)] = 1; p.on[Pattern::cell (2, 4)] = 1; p.on[Pattern::cell (2, 8)] = 1;
        const auto file = sk::steps::midiFile (p, 120, true); int ons = 0, offs = 0; for (const auto& m : parse (file)) { ons += m.type == 1; offs += m.type == 2; }
        const auto x = a.play (2.0), y = playFile (b, file, 4, 1);
        check (ons == 4 && offs == 4, "Caltrop: every note of every row ends, two rows on one key too", offs); check (differs (x, y, 0, bar) < -30, "Caltrop: the MIDI file plays each row with its own sound (dB apart)", differs (x, y, 0, bar));
    }
}

// a key held by hand is not let go when a step on the same note ends
static void held()
{
    {
        auto v = values (spr::kParams, spr::kNumParams); v[spr::pTakes] = 1; Rig<spr::Dsp> a (v), b (v);
        for (auto* r : { &a, &b }) { auto& p = r->pat(); p.clear(); p.length = 16; p.rate = 3; p.on[4] = 1; p.note = 40; r->play (.01); r->d->midiEvent (1, 1, 40, 100); }
        b.pat().on[4] = 0; const auto x = a.play (1.5), y = b.play (1.5); const double after = 10 * std::log10 ((energy (x, 48000 * 2, 48000 * 3) + 1e-30) / (energy (y, 48000 * 2, 48000 * 3) + 1e-30));
        check (after > -6, "Springald: the key still sounds after the step on its note has ended (dB against no step)", after);
    }
    {
        auto v = values (dfl::kParams, dfl::kNumParams); v[dfl::pTakes] = 1; v[dfl::pHold] = 80; v[dfl::pDecay] = 0.3f; Rig<dfl::Dsp> a (v), b (v);
        for (auto* r : { &a, &b }) { auto& p = r->pat(); p.clear(); p.length = 16; p.rate = 3; p.on[4] = 1; p.note = 36; r->play (.01); }
        b.pat().on[4] = 0; a.play (.55); b.play (.55); a.d->midiEvent (1, 1, 36, 100); b.d->midiEvent (1, 1, 36, 100); a.pat().on[5] = 1;
        const auto x = a.play (1.0), y = b.play (1.0); const double after = 10 * std::log10 ((energy (x, 60000, 96000) + 1e-30) / (energy (y, 60000, 96000) + 1e-30));
        check (after > -6, "Deadfall: a held key keeps its hold past a step's end (dB against no step)", after);
    }
}

int main (int n, char** a)
{
    const std::string p = n > 1 ? a[1] : "all"; const bool all = p == "all";
    if (all || p == "random") randomTest(); if (all || p == "rows") rows(); if (all || p == "slide") slide(); if (all || p == "muster") muster(); if (all || p == "midi") midiTest(); if (all || p == "held") held();
    std::printf ("%s: %d failed\n", p.c_str(), fails); return fails;
}
