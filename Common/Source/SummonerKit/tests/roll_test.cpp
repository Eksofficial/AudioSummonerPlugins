// The dice and the songs of the five machines, offline. Build with -I for the kit and all five Source folders, then run one machine at a time:
//   roll_test deadfall | caltrop | springald | testudo | palisade
// Checks, for 200 seeds and each strength: patterns are valid and neither empty nor wall to wall, a seed repeats, the key and scale are the agreed
// ones, and (every eighth seed) the sound has no NaN, is heard, and is no louder or quieter than the presets allow.

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include "DeadfallDsp.h"
#include "DeadfallRender.h"
#include "DeadfallRoll.h"
#include "CaltropDsp.h"
#include "CaltropRender.h"
#include "CaltropRoll.h"
#include "SpringaldDsp.h"
#include "SpringaldRender.h"
#include "SpringaldRoll.h"
#include "TestudoDsp.h"
#include "TestudoRender.h"
#include "TestudoRoll.h"
#include "PalisadeDsp.h"
#include "PalisadeRender.h"
#include "PalisadeRoll.h"

using sk::roll::Choice;
static int failures = 0;
static void check (bool ok, const std::string& what) { if (! ok && ++failures <= 12) std::printf ("FAIL %s\n", what.c_str()); }

struct Level { bool finite = true; double peak = 0.0, db = -200.0; };
static Level measure (const std::vector<float>& a)   // the loudest 50 ms of a take
{
    Level l; const int n = (int) a.size() / 2, win = 1200; double sum = 0.0, best = 0.0;
    for (int i = 0; i < n; ++i)
    {
        for (int c = 0; c < 2; ++c) { const float x = a[(std::size_t) (2 * i + c)]; if (! std::isfinite (x)) l.finite = false; l.peak = std::max (l.peak, (double) std::abs (x)); sum += 0.5 * (double) x * x; }
        if (i % win == win - 1) { best = std::max (best, sum / win); sum = 0.0; }
    }
    l.db = 10.0 * std::log10 (best + 1.0e-20); return l;
}

template <class Dsp, class Render, class Roll, class Show>
static void machine (const char* name, const sk::ParamInfo* info, int count, const std::vector<sk::Preset>& presets, Show show, Roll roll, Render render, bool tuned)
{
    auto dsp = std::make_unique<Dsp>(); auto& p = dsp->pattern();
    double low = 0.0, high = -200.0, top = 0.0; std::vector<std::vector<float>> values; std::vector<double> loud;
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        values.push_back (sk::presetValues (presets[(std::size_t) i], info, count)); const auto l = measure (render (values.back(), i));
        if (l.db > -100.0) low = std::min (low, l.db); high = std::max (high, l.db); top = std::max (top, l.peak); loud.push_back (l.db);
    }
    double rolledLow = 0.0, rolledHigh = -200.0; int quiet = 0, hot = 0, renders = 0;
    for (int seed = 1; seed <= 200; ++seed) for (int strength = 0; strength < 3; ++strength)
    {
        const int from = seed % (int) presets.size(); const Choice c { sk::roll::kAll, strength, (std::uint32_t) seed * 2654435761u };
        const std::string at = std::string (name) + " seed " + std::to_string (seed) + " strength " + std::to_string (strength);
        show (p, from); auto v = values[(std::size_t) from]; roll (c, v.data(), p);
        const std::string once = p.save(); const auto first = v;
        show (p, from); v = values[(std::size_t) from]; roll (c, v.data(), p);
        check (once == p.save() && first == v, at + ": the same seed gives something else");
        const int len = p.length.load(); int hits = 0, most = 0; bool valid = len >= 1 && len <= 32;
        for (int l = 0; l < p.lanes(); ++l)
        {
            int n = 0; for (int i = 0; i < len; ++i) { const int k = sk::steps::Pattern::cell (l, i); if (p.plays (k)) { ++n; const int vel = p.velocity[k].load(); valid = valid && vel >= 1 && vel <= 127 && p.repeats[k].load() >= 1; } }
            hits += n; most = std::max (most, n);
        }
        check (valid, at + ": a step out of range");
        check (hits > 0, at + ": empty");
        if (strength == sk::roll::kNew) check (most <= (len * 3) / 4, at + ": wall to wall (" + std::to_string (most) + " of " + std::to_string (len) + ")");
        for (int i = 0; i < count; ++i) check (std::isfinite (v[(std::size_t) i]) && v[(std::size_t) i] >= info[i].lo && v[(std::size_t) i] <= info[i].hi, at + ": control " + info[i].id);
        const auto band = sk::roll::band (c.seed);
        if (tuned) check (p.note.load() % 12 == band.key && p.scale.load() == band.scale(), at + ": not in the key");
        if (tuned) for (int i = 0; i < len; ++i) if (p.on[i].load()) check (band.allows (p.row[i].load()), at + ": a note out of the scale");
        if (seed % 8 == 0)
        {
            const auto l = measure (render (v, seed % 7)); ++renders; check (l.finite, at + ": NaN"); rolledLow = std::min (rolledLow, l.db); rolledHigh = std::max (rolledHigh, l.db);
            if (l.db < std::max (-60.0, low - 12.0)) { ++quiet; check (false, at + ": quiet, " + std::to_string (l.db) + " dB"); }
            if (l.db > high + 3.0 || l.peak > std::max (1.0, top) + 0.01) { ++hot; check (false, at + ": loud, " + std::to_string (l.db) + " dB, peak " + std::to_string (l.peak)); }
        }
    }
    std::printf ("%-9s presets %.1f..%.1f dB, %d rolls rendered %.1f..%.1f dB, quiet %d, loud %d\n", name, low, high, renders, rolledLow, rolledHigh, quiet, hot);
}

// every song for one machine: its preset is there, the four patterns are written, none empty or wall to wall, all different
template <class Dsp, class Play>
static void songsOf (const char* name, int part, const sk::ParamInfo* info, int count, const std::vector<sk::Preset>& presets, Play play)
{
    auto dsp = std::make_unique<Dsp>(); auto& p = dsp->pattern();
    for (int i = 0; i < sk::songs::kSongs; ++i)
    {
        const auto& s = sk::songs::song (i); const std::string at = std::string (name) + " in " + s.name; int found = -1;
        for (int k = 0; k < (int) presets.size(); ++k) if (std::string (presets[(std::size_t) k].name) == s.part[part].preset) found = k;
        check (found >= 0, at + ": no preset called " + s.part[part].preset); if (found < 0) continue;
        for (const char* bar : s.part[part].bar)
        {   // no row or note string runs past the bar (twelve or twenty-four letters first: triplets; else sixteen, or thirty-two)
            const int first = (int) std::strcspn (bar, "/"), len = first == 12 || first == 24 ? first : first > 16 ? 32 : 16; bool fits = true; for (const char* c = bar; *c != 0; c += *c == '/') { const int n = (int) std::strcspn (c, "/"); fits = fits && n <= len; c += n; } check (fits, at + ": a row is longer than its bar, " + bar);
        }
        const int order = (int) std::strlen (s.order); bool letters = order >= 1 && order <= 16; for (int k = 0; k < order; ++k) letters = letters && s.order[k] >= 'A' && s.order[k] <= 'D'; check (letters, at + ": order");
        auto v = sk::presetValues (presets[(std::size_t) found], info, count); p.load (""); play (s, v.data(), p);
        for (int k = 0; k < count; ++k) check (v[(std::size_t) k] >= info[k].lo && v[(std::size_t) k] <= info[k].hi, at + ": control out of range");
        std::array<std::string, 4> seen;
        for (int q = 0; q < 4; ++q)
        {
            const auto& page = q == p.slot.load() ? static_cast<const sk::steps::Page&> (p) : p.kept[q]; const int len = page.length.load(); int hits = 0; std::string text;
            for (int l = 0; l < p.lanes(); ++l) { int n = 0; for (int x = 0; x < len; ++x) { const int c = sk::steps::Pattern::cell (l, x); const bool on = page.on[c].load() || (p.markAlone && page.mark[c].load()); n += on; text += on ? std::to_string (page.velocity[c].load()) + ":" + std::to_string (page.row[c].load()) + ":" + std::to_string (page.repeats[c].load()) + ":" + std::to_string (page.chance[c].load()) + "," : "."; } hits += n; }
            const int letters = (int) std::strcspn (s.part[part].bar[q], "/"); const bool lilt = letters == 12 || letters == 24;
            check (page.rate.load() == (lilt ? 2 : 3) && len == (lilt ? letters : 16), at + ": twelve letters are a bar of triplets, others sixteenths");
            check (hits > 0, at + ": pattern " + std::string (1, (char) ('A' + q)) + " is empty"); seen[(std::size_t) q] = text;
            for (int o = 0; o < q; ++o) check (seen[(std::size_t) o] != text, at + ": patterns " + std::string (1, (char) ('A' + o)) + " and " + std::string (1, (char) ('A' + q)) + " are the same");
        }
    }
}

// a song and the dice move an untuned machine into the key the short way: its own tuning, and the steps between Testudo's shields, stay
static void keys()
{
    for (int i = 0; i < sk::songs::kSongs; ++i)
    {
        const auto& s = sk::songs::song (i); const auto b = sk::songs::bandOf (s); const auto near = [&] (float was, float is) { const float cls = std::fmod (is - (float) b.offset() + 120.0f, 12.0f); return std::abs (is - was) <= 6.5f && (cls < 0.01f || cls > 11.99f); };
        for (const auto& q : clt::presets()) if (std::string (q.name) == s.part[1].preset) { auto v = sk::presetValues (q, clt::kParams, clt::kNumParams); const float was = v[clt::pTune]; auto d = std::make_unique<clt::Dsp>(); clt::playSong (s, v.data(), d->pattern()); check (near (was, v[clt::pTune]), std::string (s.name) + ": Caltrop keeps its sound's tuning"); }
        for (const auto& q : tst::presets()) if (std::string (q.name) == s.part[3].preset)
        {
            auto v = sk::presetValues (q, tst::kParams, tst::kNumParams); const auto was = v; auto d = std::make_unique<tst::Dsp>(); tst::playSong (s, v.data(), d->pattern()); const int one = tst::at (0, tst::oTune); check (near (was[(std::size_t) one], v[(std::size_t) one]), std::string (s.name) + ": Testudo keeps its sound's tuning");
            for (int k = 1; k < tst::kShields; ++k) { const auto id = (std::size_t) tst::at (k, tst::oTune); check (std::abs ((v[id] - v[(std::size_t) one]) - (was[id] - was[(std::size_t) one])) < 0.01f, std::string (s.name) + ": Testudo keeps the steps between its shields"); }
        }
    }
    for (const float start : { -9.0f, 0.0f, 7.0f, 19.0f })
    {   // rolled again and again it does not wander off
        float t = start; for (std::uint32_t k = 1; k <= 500; ++k) { sk::roll::Choice c; c.seed = k * 7919u; c.strength = sk::roll::kNew; t += sk::roll::keyStep (t, c, sk::roll::band (c.seed)); check (std::abs (t) <= std::max (12.0f, std::abs (start) + 0.01f), "a roll's tuning stays near"); }
    }
}

int main (int argc, char** argv)
{
    const std::string which = argc > 1 ? argv[1] : "";
    if (which == "deadfall") machine<dfl::Dsp> ("Deadfall", dfl::kParams, dfl::kNumParams, dfl::presets(), dfl::showOff, dfl::roll,
        [] (const std::vector<float>& v, int) { dfl::render::Job j; j.params = v; j.maxSec = 1.5; return dfl::render::take (j, 0); }, true);
    if (which == "caltrop") machine<clt::Dsp> ("Caltrop", clt::kParams, clt::kNumParams, clt::presets(), clt::showOff, clt::roll,
        [] (const std::vector<float>& v, int i) { clt::render::Job j; j.params = v; j.maxSec = 1.0; (void) i; j.pad = 2; auto a = clt::render::take (j, 0); if (measure (a).db < -60.0) { j.pad = 0; a = clt::render::take (j, 0); } return a; }, false);
    if (which == "springald") machine<spr::Dsp> ("Springald", spr::kParams, spr::kNumParams, spr::presets(), spr::showOff, spr::roll,
        [] (const std::vector<float>& v, int) { spr::render::Job j; j.params = v; j.maxSec = 1.5; return spr::render::take (j, 0); }, true);
    if (which == "testudo") machine<tst::Dsp> ("Testudo", tst::kParams, tst::kNumParams, tst::presets(), tst::showOff, tst::roll,
        [] (const std::vector<float>& v, int i) { tst::render::Job j; j.params = v; j.maxSec = 1.5; j.shield = i % tst::kShields; return tst::render::take (j, 0); }, false);
    if (which == "palisade") machine<pal::Dsp> ("Palisade", pal::kParams, pal::kNumParams, pal::presets(), pal::showOff, pal::roll,
        [] (const std::vector<float>& v, int i) { pal::render::Job j; j.params = v; j.maxSec = 1.5; j.stake = i % pal::kStakes; return pal::render::take (j, 0); }, false);
    if (which == "songs")
    {
        keys();
        songsOf<dfl::Dsp> ("Deadfall", 0, dfl::kParams, dfl::kNumParams, dfl::presets(), dfl::playSong);
        songsOf<clt::Dsp> ("Caltrop", 1, clt::kParams, clt::kNumParams, clt::presets(), clt::playSong);
        songsOf<spr::Dsp> ("Springald", 2, spr::kParams, spr::kNumParams, spr::presets(), spr::playSong);
        songsOf<tst::Dsp> ("Testudo", 3, tst::kParams, tst::kNumParams, tst::presets(), tst::playSong);
        songsOf<pal::Dsp> ("Palisade", 4, pal::kParams, pal::kNumParams, pal::presets(), pal::playSong);
        for (int i = 0; i < sk::songs::kSongs; ++i)
        {   // the song sets what a part plays on, whatever was there before
            const auto& s = sk::songs::song (i); float v[64] {}; int pad = -1, low[2] {};
            for (int k = 0; k < (int) clt::presets().size(); ++k) if (std::string (clt::presets()[(std::size_t) k].name) == s.part[1].preset) pad = k;
            auto c = std::make_unique<clt::Dsp>(); auto cv = sk::presetValues (clt::presets()[(std::size_t) pad], clt::kParams, clt::kNumParams); auto& cp = const_cast<sk::steps::Pattern&> (c->pattern()); cp.note = 36; clt::playSong (s, cv.data(), cp);
            check (cp.note.load() == clt::keyOf (clt::presetExtra (pad).pad) && cp.keyChosen.load(), std::string ("Caltrop in ") + s.name + ": row 1 strikes the preset's pad");
            for (int k = 0; k < 2; ++k) { auto d = std::make_unique<spr::Dsp>(); auto& q = const_cast<sk::steps::Pattern&> (d->pattern()); q.note = k ? 86 : 26; spr::playSong (s, v, q); low[k] = q.note.load(); }
            check (low[0] == low[1], std::string ("Springald in ") + s.name + ": the same octave from any start");
        }
        std::printf ("songs: %d songs\n", sk::songs::kSongs);
    }
    std::printf ("%d failed\n", failures); return failures > 0 ? 1 : 0;
}
