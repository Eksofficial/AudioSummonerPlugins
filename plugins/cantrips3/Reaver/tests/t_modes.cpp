// Reaver's two modes: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Reaver/Source -I retired/Castbound/Source plugins/cantrips3/Reaver/tests/t_modes.cpp
// Part 1 to 5 as the only argument runs one part (they do not depend on each other). Needs the retired Castbound's source beside it, to compare with.
#include "ReaverModes.h"
#include "CastboundDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <random>
#include <set>
#include <string>
using Vals = std::vector<float>;
static int fails = 0;
static void check (bool ok, const std::string& w) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; }
static Vals defs() { Vals v ((size_t) rvm::kNumParams); for (int i = 0; i < rvm::kNumParams; ++i) v[(size_t) i] = rvm::params()[i].def; return v; }
static std::vector<float> input (double sr, double secs, unsigned seed = 5)
{
    std::mt19937 g (seed); std::uniform_real_distribution<double> u (-1, 1); std::vector<float> x ((size_t) (sr * secs)); double lp = 0;
    const int half = (int) (sr / 2);
    for (size_t i = 0; i < x.size(); ++i) { lp += 0.15 * (u (g) - lp); const int k = (int) (i % (size_t) half); x[i] = (float) (lp * 0.6 + (k < half / 8 ? u (g) * std::exp (-k / (0.016 * sr)) * 0.6 : 0.0)); }
    return x;
}
template <class D> static void load (D& d, double sr, bool on)
{
    if (! on) return;
    const int n = (int) (1.3 * sr); double ph = 0;
    for (int i = 0; i < n; ++i) { const double t = i / sr; ph += (180.0 + 90.0 * std::sin (t * 9.0)) / sr; d.memAudio()[(size_t) i] = (float) (0.6 * std::exp (-t * 2.0) * (std::sin (6.283185307 * ph) + 0.4 * std::sin (6.283185307 * 3 * ph))); }
    d.memMeta()[0] = (float) n; d.memMeta()[1] = 0.8f; d.memMeta()[2] = 1.0f; d.memorySwapped();
}
static const sk::OutMode kOut[4] = { sk::OutMode::stereo, sk::OutMode::binaural, sk::OutMode::surround51, sk::OutMode::surround71 };

// 1. every preset is bit for bit the plugin it came from
static void part1()
{
    int bad = 0, n = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int om = 0; om < 4; ++om)
        {
            if (sr != 48000.0 && om != 0 && om != 3) continue;
            const auto x = input (sr, 1.6);
            for (size_t p = 0; p < rvm::presets().size(); ++p)
            {
                const bool spell = rvm::presetSide ((int) p) == rvm::mSpell, own = (p & 1) != 0;
                auto v = defs(); for (auto& kv : rvm::presets()[p].values) v[(size_t) kv.first] = kv.second;
                if (spell) { v[rvm::sp::pChargeTime] = std::min (v[rvm::sp::pChargeTime], 0.3f); v[rvm::sp::pFlightTime] = std::min (v[rvm::sp::pFlightTime], 0.3f); if (p % 3 == 0) v[rvm::sp::pTrigger] = 1; }
                auto d = std::make_unique<rvm::Dsp>(); d->prepare (sr); d->regenerate (77u);
                auto r = std::make_unique<rvr::Dsp>(); r->prepare (sr); r->regenerate (77u);
                auto c = std::make_unique<cbd::Dsp>(); c->prepare (sr); c->regenerate (77u);
                load (*d, sr, own); load (*c, sr, own);
                bool same = true; double a[8], b[8];
                for (size_t i = 0; i < x.size(); ++i)
                {
                    if (i % 256 == 0)
                    {
                        const double ppq = (double) i / sr * 2.2;
                        d->setTransport (132.0, ppq, i > 4096); r->setTransport (132.0, ppq, i > 4096);
                        if (i == 512) { if (spell) { d->command (rvm::cmdCast); c->command (cbd::cmdCast); } else { d->command (rvm::cmdFire); r->command (rvr::cmdFire); } }
                        d->setParams (v.data()); if (spell) c->setParams (v.data() + rvm::kFirstSpell); else r->setParams (v.data());
                        d->setOutput (kOut[om], 0.3); r->setOutput (kOut[om], 0.3); c->setOutput (kOut[om], 0.3);
                    }
                    d->process (x[i], x[i] * 0.8, a); if (spell) c->process (x[i], x[i] * 0.8, b); else r->process (x[i], x[i] * 0.8, b);
                    for (int k = 0; k < 8; ++k) if (a[k] != b[k]) same = false;
                }
                ++n; if (! same) { ++bad; std::printf ("  differs: %s sr %.0f out %d\n", rvm::presets()[p].name, sr, om); }
            }
        }
    check (bad == 0, std::to_string (n) + " renders identical to Reaver's and Castbound's engines (stereo, headphones, 5.1, 7.1; tempo; own sound)");
}

// 2. changing the mode: no click, no false trigger, and the one that comes in is as fresh as a new one
static void part2()
{
    const double sr = 48000; double normal = 0, worst = 0; bool finite = true; double top = 0;
    for (int to = 0; to < 2; ++to) for (int t = 0; t < 12; ++t)
    {
        auto d = std::make_unique<rvm::Dsp>(); d->prepare (sr); auto v = defs(); v[rvm::pMode] = (float) (1 - to); v[rvr::pMix] = 0; double o[8], p1 = 0, p2 = 0;
        const int at = 24000 + t * 777;
        for (int i = 0; i < at + 9600; ++i)
        {
            if (i == at) v[rvm::pMode] = (float) to;
            if (i % 64 == 0 || i == at) d->setParams (v.data());
            const double s = 0.2 * std::sin (6.283185307 * 220 * i / sr); d->process (s, s, o);
            const double dd = std::abs (o[0] - 2 * p1 + p2); if (i > 4800) { if (i < at) normal = std::max (normal, dd); else worst = std::max (worst, dd); } p2 = p1; p1 = o[0];
        }
    }
    std::printf ("  steady tone through both: sharpest corner %.5f before, %.5f at the change\n", normal, worst);
    check (worst < normal * 1.2, "a steady tone passes a change of mode without a click");

    // in the middle of a swing, a spell, a tail: bounded, finite
    std::mt19937 g (3);
    { auto d = std::make_unique<rvm::Dsp>(); d->prepare (sr); d->regenerate (5); load (*d, sr, true); auto v = defs(); v[rvm::sp::pChargeTime] = 0.1f; v[rvm::sp::pFlightTime] = 0.2f; const auto x = input (sr, 12); double o[8];
      for (size_t i = 0; i < x.size(); ++i) { if (i % 256 == 0) { if (g() % 9 == 0) v[rvm::pMode] = 1 - v[rvm::pMode]; if (g() % 11 == 0) d->command ((int) (g() % 4)); if (g() % 40 == 0) v[rvr::pTrigger] = (float) (g() % 3); d->setParams (v.data()); }
        d->process (x[i], x[i], o); for (double y : o) { finite = finite && std::isfinite (y); top = std::max (top, std::abs (y)); } } }
    std::printf ("  12 s of random changes: top %.3f\n", top);
    check (finite && top <= 1.0, "random changes of mode, casts and triggers: finite and under the ceiling");

    // false triggers: a steady noise, On Hit and Input Hits
    int swings = 0, casts = 0, hitS = 0, hitC = 0;
    for (int t = 0; t < 20; ++t) for (int to = 0; to < 2; ++to)
    {
        auto d = std::make_unique<rvm::Dsp>(); d->prepare (sr); auto v = defs(); v[rvm::pMode] = (float) (1 - to); v[rvr::pTrigger] = rvr::tFire; v[rvm::sp::pTrigger] = 1; v[rvr::pSens] = 55; double o[8];
        rvm::Dsp::View b, c; const int at = 48000 + 331 * t; const int n = at + 72000;
        for (int i = 0; i < n; ++i)
        {
            if (i == at) { v[rvm::pMode] = (float) to; }
            if (i % 128 == 0 || i == at) d->setParams (v.data());
            if (i == n - 24000) d->fillView (b);
            const double tone = 0.2 * std::sin (6.283185307 * 330 * i / sr), hit = i >= n - 24000 && i < n - 23000 ? 0.7 * std::sin (6.283185307 * 900 * i / sr) : 0.0;
            d->process (tone + hit, tone + hit, o);
        }
        d->fillView (c);
        if (to == 0) { swings += b.swing.seq; hitS += c.swing.seq > b.swing.seq; } else { casts += b.spell.castCount; hitC += c.spell.castCount > b.spell.castCount; }
    }
    std::printf ("  false swings %d, false casts %d of 20 each; a real hit afterwards: %d and %d\n", swings, casts, hitS, hitC);
    check (swings == 0 && casts == 0 && hitS == 20 && hitC == 20, "a sound that is already playing starts nothing; the next hit does");

    // as fresh as new: used for a while, left, come back, seeded again = a new one
    {
        const auto x = input (sr, 1.0); auto run = [&] (bool used)
        {
            auto d = std::make_unique<rvm::Dsp>(); d->prepare (sr); load (*d, sr, true); auto v = defs(); v[rvm::sp::pChargeTime] = 0.15f; double o[8]; v[rvm::pMode] = 1; v[rvm::sp::pElement] = 4;
            if (used) { d->regenerate (9); d->setParams (v.data()); d->command (rvm::cmdCast); for (float s : x) d->process (s, s, o); }
            v[rvm::pMode] = 0; d->setParams (v.data()); for (int i = 0; i < 4800; ++i) d->process (0, 0, o);
            v[rvm::pMode] = 1; d->setParams (v.data()); for (int i = 0; i < 4800; ++i) d->process (0, 0, o);
            d->regenerate (9); d->command (rvm::cmdCast); std::vector<double> r; for (int i = 0; i < 96000; ++i) { if (i % 256 == 0) d->setParams (v.data()); d->process (0, 0, o); r.push_back (o[0]); } return r;
        };
        check (run (true) == run (false), "a spell after a round of use and two changes equals the first one of a new copy");
    }
    // the button in the same block as the change
    { auto d = std::make_unique<rvm::Dsp>(); d->prepare (sr); auto v = defs(); double o[8]; d->setParams (v.data()); d->process (0, 0, o); v[rvm::pMode] = 1; d->command (rvm::cmdCast); d->setParams (v.data()); for (int i = 0; i < 2400; ++i) d->process (0, 0, o); rvm::Dsp::View w; d->fillView (w); const bool c = w.spell.castCount == 1;
      v[rvm::pMode] = 0; v[rvr::pTrigger] = rvr::tFire; d->command (rvm::cmdFire); d->setParams (v.data()); for (int i = 0; i < 9600; ++i) { if (i % 128 == 0) d->setParams (v.data()); d->process (0, 0, o); } d->fillView (w); check (c && w.swing.active == 1, "CAST and SWING NOW work in the same block as a change of mode"); }
}

// 3. recording: a take that is cut short leaves the loaded sound alone; a finished one replaces it, as Castbound 1.21 did
static void part3()
{
    const double sr = 48000; std::mt19937 g (4); std::uniform_real_distribution<double> u (-1, 1);
    for (int how = 0; how < 3; ++how)
    {
        auto d = std::make_unique<rvm::Dsp>(); d->prepare (sr); load (*d, sr, true); const auto was = d->memAudio(); const auto meta = d->memMeta(); auto v = defs(); v[rvm::pMode] = 1; double o[8]; d->setParams (v.data());
        for (int i = 0; i < 24000; ++i) d->process (0, 0, o);
        d->command (rvm::cmdArm); rvm::Dsp::View w;
        for (int i = 0; i < 24000; ++i) { const double s = i > 2400 ? 0.5 * u (g) : 0; if (i % 128 == 0) d->setParams (v.data()); d->process (s, s, o); }
        d->fillView (w); const bool rec = w.spell.recording;
        if (how == 0) d->command (rvm::cmdArm); else if (how == 1) v[rvm::pMode] = 0;
        for (int i = 0; i < 48000; ++i) { if (i % 128 == 0) d->setParams (v.data()); d->process (0, 0, o); }
        const bool kept = d->memAudio() == was && d->memMeta() == meta;
        if (how == 2) check (rec && ! kept && d->memMeta()[0] > 20000 && d->memMeta()[0] < 26000, "a finished take is the new sound");
        else check (rec && kept, how == 0 ? "DISARM in the middle of a take keeps the loaded sound" : "a change of mode in the middle of a take keeps the loaded sound");
    }
    // the same take with and without the buffer of its own is the same sound
    { std::vector<float> a (480000), b (480000); float ma[3] = {}, mb[3] = {}; sk::Capture p, q; p.prepare (sr, 6); p.setTidy (true); q.prepare (sr, 6); q.setTidy (true); q.setScratch (true); p.toggle(); q.toggle(); int da = 0, db = 0;
      for (int i = 0; i < 400000; ++i)
      { const double e = i > 9000 && i < 330000 ? 0.4 : 1e-5, s = e * u (g); da += p.process (s, true, a.data(), ma, 480000); db += q.process (s, true, b.data(), mb, 480000); }
      bool same = da == 1 && db == 1 && ma[0] == mb[0] && ma[1] == mb[1]; for (int i = 0; i < (int) ma[0]; ++i) same = same && a[(size_t) i] == b[(size_t) i]; check (same, "a full 6 s take is the same as before"); }
}

// 4. the tables
static void part4()
{
    std::set<std::string> ids, names, pn; for (int i = 0; i < rvm::kNumParams; ++i) { ids.insert (rvm::params()[i].id); names.insert (rvm::params()[i].name); }
    check ((int) ids.size() == rvm::kNumParams && (int) names.size() == rvm::kNumParams && ids.count ("bypass") + ids.count ("lock") + ids.count ("lfe") + ids.count ("headphones") == 0, "55 ids and names, all different, none of the kit's");
    bool old = rvm::kNumParams == 55; for (int i = 0; i < rvr::kNumParams; ++i) old = old && std::string (rvm::params()[i].id) == rvr::kParams[i].id && rvm::params()[i].def == rvr::kParams[i].def; check (old, "Swing's 34 parameters stand where they stood");
    for (auto& p : rvm::presets()) pn.insert (p.name); check (rvm::presets().size() == 70 && pn.size() == 70 && std::string (rvm::presets()[0].name) == "Heavy Cleaver" && rvm::presetSide (41) == 0 && rvm::presetSide (42) == 1, "70 presets, all named differently, Swing's first");
    bool own = true, range = true; for (size_t i = 0; i < rvm::presets().size(); ++i) for (auto& kv : rvm::presets()[i].values) { const int s = rvm::paramSide (kv.first); own = own && (s < 0 || s == rvm::presetSide ((int) i)); const auto& q = rvm::params()[kv.first]; range = range && kv.second >= q.lo && kv.second <= q.hi; } check (own && range, "every preset sets its own mode's controls only, in range");
    bool map = true; for (auto& p : cbd::kParams) map = map && rvm::castboundId (p.id) != nullptr && ids.count (rvm::castboundId (p.id)) == 1; check (map && rvm::castboundId ("nope") == nullptr, "every Castbound parameter has a place here");
    bool h = true; for (int i = 0; i < rvm::kNumParams; ++i) h = h && std::strlen (rvm::help (i)) > 5; check (h, "a help line for each");
}

// 5. a clean restart (Lock Randomness) and what it costs
static void part5()
{
    const double sr = 48000; for (int m = 0; m < 2; ++m)
    {
        rvm::Dsp clean; clean.prepare (sr); clean.regenerate (3); auto v = defs(); v[rvm::pMode] = (float) m; auto d = std::make_unique<rvm::Dsp> (clean); const auto x = input (sr, 1.0); double o[8]; std::vector<double> r[2];
        for (int k = 0; k < 2; ++k)
        { *d = clean; d->regenerate (3); if (m) d->command (rvm::cmdCast); for (size_t i = 0; i < x.size(); ++i) { if (i % 256 == 0) d->setParams (v.data()); d->process (x[i], x[i], o); r[k].push_back (o[0]); } }
        check (r[0] == r[1], m ? "Lock Randomness repeats a spell" : "Lock Randomness repeats the swings");
        const auto t = std::chrono::steady_clock::now(); for (int i = 0; i < 480000; ++i) { if (i % 256 == 0) d->setParams (v.data()); if (m && i % 144000 == 0) d->command (rvm::cmdCast); d->process (x[(size_t) i % x.size()], x[(size_t) i % x.size()], o); }
        std::printf ("  CPU %s %.2f %%\n", rvm::kModes[m], std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() * 10.0);
    }
    for (double q : { 44100.0, 48000.0, 96000.0, 192000.0 }) { rvr::Dsp a; a.prepare (q); cbd::Dsp b; b.prepare (q); check (a.getLatencySamples() == b.getLatencySamples(), "the same delay at " + std::to_string ((int) q)); }
}
int main (int argc, char** argv)
{
    const int only = argc > 1 ? std::atoi (argv[1]) : 0; void (*const parts[]) () = { part1, part2, part3, part4, part5 };
    for (int i = 0; i < 5; ++i) if (only == 0 || only == i + 1) parts[i]();
    std::printf (fails ? "%d FAILED\n" : "ALL OK\n", fails); return fails != 0;
}
