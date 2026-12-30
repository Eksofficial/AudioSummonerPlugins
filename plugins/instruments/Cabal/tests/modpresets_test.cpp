// Cabal: every modulation preset loads over several sounds (every name known, nothing dropped), reaches the sound, stays finite and under the
// ceiling, keeps the macro rows, and capture() reads back as the same modulation.
// g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I retired/{Ashes,Gurdy}/Source -I plugins/instruments/{Cabal,Forged}/Source plugins/instruments/Cabal/tests/modpresets_test.cpp
//   -v: a line for each preset and sound.
#include "rig.h"
#include "CabalModPresets.h"
#include "CabalPresets.h"
#include <atomic>
#include <mutex>
#include <thread>
using namespace rig;

struct Base { std::string name; std::vector<float> h; State st; int note = 48; };

static Base plain (const char* name, std::initializer_list<int> engines)
{
    Rig r; int l = 0; for (const int e : engines) r.engine (l++, e, false);
    return { name, r.h, r.st, 48 };
}
static Base factoryOf (const char* kindName, int index)
{
    for (const auto& s : factory::sources()) if (std::string (factory::kKind[s.kind]) == kindName)
    {
        auto p = std::make_unique<factory::Preset>(); factory::Reader (*p, s.kind, s.text[index]);
        Base b; b.name = p->name; b.h.resize (kNumParams); for (int i = 0; i < kNumParams; ++i) b.h[(size_t) i] = p->host[(size_t) i]; b.st = p->st; b.note = p->st.gesture.note; return b;
    }
    std::printf ("no factory kind %s\n", kindName); std::exit (2);
}
static modpresets::Result load (const modpresets::Preset& m, std::vector<float>& h, State& st)
{
    return modpresets::apply (m, st, [&] (int c, float v) { if (c < kNumParams) h[(size_t) c] = v; else st.set (c, v); });
}
struct Out { std::vector<float> x; bool finite; float peak; };
static Out play (const Base& b, const std::vector<float>& h, const State& st, double seconds)
{
    Rig r; r.h = h; r.st = st;
    for (int l = 0; l < kLayers; ++l) { const int e = (int) st.get (layerS (l, sEngine)); if (e < kEngines) r.d->setLayer (l, layerData (e)); }
    r.prepare();
    r.d->midiEvent (4, 1, 1, 100); r.d->midiEvent (4, 1, 74, 110);                    // wheel and slide up
    r.on (b.note + 7, 72); r.d->midiEvent (6, 1, 100, 0);                             // then pressure
    const int n = (int) (seconds * 48000); r.run (n / 4); r.d->midiEvent (6, 1, 120, 0); r.run (n / 2); r.off (b.note + 7); r.run (n / 4);
    Out o { r.L, r.finite, r.peak }; o.x.insert (o.x.end(), r.R.begin(), r.R.end()); return o;
}

int main (int argc, char** argv)
{
    const bool verbose = argc > 1 && std::string (argv[1]) == "-v";
    std::vector<Base> bases { plain ("one Idol", { eIdol }), plain ("Strings, Choir, Legion", { eStrings, eChoir, eLegion }), plain ("Iron, Flame, Noise", { eIron, eFlame, eNoise }),
                              factoryOf ("Pads", 0), factoryOf ("Drones", 0) };
    std::vector<Out> dry; std::vector<std::pair<std::vector<float>, State>> bare;
    for (const auto& b : bases)
    {
        auto h = b.h; State st = b.st; load ({ "", "None", "", "", "", "", "" }, h, st);
        dry.push_back (play (b, h, st, 4)); bare.push_back ({ h, st });
    }
    int bad = 0; std::mutex say; std::atomic<int> next { 0 };
    auto one = [&] (int i)
    {
        const auto& m = modpresets::kFactory[i]; std::string line; double most = -200;
        for (size_t k = 0; k < bases.size(); ++k)
        {
            const auto& b = bases[k]; auto h = b.h; State st = b.st;
            int macroRows = 0; for (const auto& r : st.row) macroRows += modpresets::keeps (r);
            const auto res = load (m, h, st);
            int kept = 0, mine = 0; for (const auto& r : st.row) { kept += modpresets::keeps (r); mine += r.used() && ! modpresets::keeps (r); }
            const auto o = play (b, h, st, 4);
            std::vector<float> d (o.x.size()); for (size_t j = 0; j < d.size(); ++j) d[j] = o.x[j] - dry[k].x[j];
            const double level = db (rms (o.x, 0, o.x.size())) - db (rms (dry[k].x, 0, dry[k].x.size())), change = db (rms (d, 0, d.size())) - db (rms (dry[k].x, 0, dry[k].x.size()));
            most = std::max (most, change);
            bool ok = res.unknown == 0 && res.dropped == 0 && res.rows > 0 && res.rows == mine && kept == macroRows && o.finite && o.peak <= 1.0f && level > -20 && level < 12;

            // the player's own: what is captured loads as the same modulation
            const auto saved = modpresets::capture (st, [&] (int c) { return c < kNumParams ? h[(size_t) c] : st.get (c); });
            auto h2 = bare[k].first; State st2 = bare[k].second; const auto again = load (saved.preset ("copy", ""), h2, st2);
            bool same = again.unknown == 0 && again.dropped == 0 && again.rows == res.rows;
            for (const int c : modpresets::owned()) same = same && (c < kNumParams ? std::fabs (h[(size_t) c] - h2[(size_t) c]) < 1e-4f : std::fabs (st.get (c) - st2.get (c)) < 1e-4f);
            const auto again2 = play (b, h2, st2, 1), first = play (b, h, st, 1);
            std::vector<float> e (first.x.size()); for (size_t j = 0; j < e.size(); ++j) e[j] = first.x[j] - again2.x[j];
            const double apart = db (rms (e, 0, e.size())) - db (rms (first.x, 0, first.x.size()));
            same = same && apart < -60;
            ok = ok && same;
            char buf[256]; std::snprintf (buf, sizeof buf, "    %-26s rows %2d  macro rows %2d  level %+5.1f dB  change %6.1f dB  peak %.2f  copy %s (%.0f dB)%s\n", b.name.c_str(), res.rows, kept, level, change, o.peak, same ? "same" : "DIFFERS", apart, ok ? "" : "  FAIL"); line += buf;
            if (! ok) { std::lock_guard<std::mutex> g (say); ++bad; std::printf ("FAIL %s on %s: unknown %d dropped %d rows %d/%d macro %d/%d level %+.1f peak %.3f copy %.0f dB\n", m.name, b.name.c_str(), res.unknown, res.dropped, res.rows, mine, kept, macroRows, level, o.peak, apart); }
        }
        std::lock_guard<std::mutex> g (say);
        if (most < -30) { ++bad; std::printf ("FAIL %s: barely reaches any sound (%.1f dB)\n", m.name, most); }
        if (verbose) std::printf ("%s / %s\n%s", m.group, m.name, line.c_str());
    };
    std::vector<std::thread> th; for (int j = 0; j < 4; ++j) th.emplace_back ([&] { for (int i; (i = next++) < modpresets::kFactoryCount;) one (i); }); for (auto& t : th) t.join();
    // Modulation amount: at 0 the preset's rows do nothing, the macro knobs' rows still work, and the sound's own host setting is what is saved
    for (size_t k = 0; k < bases.size(); ++k)
        for (const auto& m : modpresets::kFactory) if (std::string (m.name) == "Candle Draught")
        {
            const auto& b = bases[k]; auto h = b.h; State st = b.st; load (m, h, st);
            auto apart = [&] (const Out& a, const Out& c) { std::vector<float> d (a.x.size()); for (size_t j = 0; j < d.size(); ++j) d[j] = a.x[j] - c.x[j]; return db (rms (d, 0, d.size())) - db (rms (c.x, 0, c.x.size())); };
            const auto full = play (b, h, st, 2); auto h0 = h; h0[(size_t) pModAmount] = 0; const auto none = play (b, h0, st, 2); auto h2 = h; h2[(size_t) pModAmount] = 200; const auto twice = play (b, h2, st, 2);
            auto bh = bare[k].first; State bs = bare[k].second; const auto plainly = play (b, bh, bs, 2);
            const double off = apart (none, plainly), one = apart (full, plainly), two = apart (twice, full);
            if (! (off < -60 && one > -40 && two > -40)) { ++bad; std::printf ("FAIL amount on %s: against no modulation, 0 %% %.1f dB, 100 %% %.1f dB, 200 %% against 100 %% %.1f dB\n", b.name.c_str(), off, one, two); }
            const auto saved = modpresets::capture (st, [&] (int c) { return c == pModAmount ? 40.0f : c < kNumParams ? h[(size_t) c] : st.get (c); });
            auto h3 = bare[k].first; State st3 = bare[k].second; load (saved.preset ("copy", ""), h3, st3); if (std::fabs (h3[(size_t) pModAmount] - 40) > 0.01f) { ++bad; std::printf ("FAIL amount is not kept in a saved preset\n"); }
        }
    if (bad) std::printf ("%d FAILED\n", bad); else std::printf ("all %d modulation presets passed on %d sounds\n", modpresets::kFactoryCount, (int) bases.size());
    return bad != 0;
}
