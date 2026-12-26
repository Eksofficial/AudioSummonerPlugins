// Cabal: OTT, Room and Width against none of them, over the factory presets (Source/CabalOtt.h, CabalWeight.h).
//   weight_test [every k-th preset, default 1] [-clips folder]     Prints, for each: loudness, width (sides against middle), lows (under 200 Hz against all)
//   and body (whole loudness against the loudest 0.4 s), first without the stage, then with its defaults. -clips writes both as WAV files.
#include "../Source/CabalVary.h"
#include "../Source/CabalPresets.h"
#include <atomic>
#include <fstream>
#include <thread>
using namespace cnc; using vary::Sound; using vary::Clip;
struct M { float lufs, width, lows, crest; };
static M measureIt (const Clip& c)
{
    const auto v = vary::measure (c); double m = 0, s = 0, all = 0, low = 0, z = 0; const double k = 1 - std::exp (-6.2831853 * 200 / c.sr);
    for (size_t i = 0; i < c.size(); ++i) { const double l = c.ch[0][i], r = c.ch[1][i]; m += (l + r) * (l + r); s += (l - r) * (l - r); z += (0.5 * (l + r) - z) * k; low += z * z; all += 0.25 * (l + r) * (l + r); }
    return { v.lufs, (float) (10 * std::log10 ((s + 1e-12) / (m + 1e-12))), (float) (10 * std::log10 ((low + 1e-12) / (all + 1e-12))), v.lufs - v.moment };
}
static void wav (const std::string& name, const Clip& c)
{
    std::ofstream f (name, std::ios::binary); const std::uint32_t n = (std::uint32_t) c.size(), b = n * 4; auto u4 = [&] (std::uint32_t v) { f.write ((const char*) &v, 4); }; auto u2 = [&] (std::uint16_t v) { f.write ((const char*) &v, 2); };
    f.write ("RIFF", 4); u4 (36 + b); f.write ("WAVEfmt ", 8); u4 (16); u2 (1); u2 (2); u4 ((std::uint32_t) c.sr); u4 ((std::uint32_t) c.sr * 4); u2 (4); u2 (16); f.write ("data", 4); u4 (b);
    for (std::uint32_t i = 0; i < n; ++i) for (int ch = 0; ch < 2; ++ch) u2 ((std::uint16_t) (std::int16_t) std::lrint (std::clamp (c.ch[(size_t) ch][i], -1.0f, 1.0f) * 32767));
}
int main (int argc, char** argv)
{
    int every = 1; std::string clips; for (int i = 1; i < argc; ++i) { std::string a (argv[i]); if (a == "-clips" && i + 1 < argc) clips = argv[++i]; else every = std::max (1, std::atoi (a.c_str())); }
    std::vector<std::unique_ptr<factory::Preset>> list; int k = 0;
    for (const auto& q : factory::sources()) for (int i = 0; i < q.count; ++i) if (k++ % every == 0) { auto p = std::make_unique<factory::Preset>(); factory::Reader (*p, q.kind, q.text[i]); list.push_back (std::move (p)); }
    std::vector<std::string> out (list.size()); std::atomic<int> at { 0 }; std::vector<std::thread> th; std::vector<M> a (list.size()), b (list.size()); std::atomic<int> bad { 0 };
    for (int j = 0; j < 2; ++j) th.emplace_back ([&] {
        auto r = std::make_unique<vary::Renderer>(); for (int i; (i = at++) < (int) list.size();)
        {
            const auto& p = *list[(size_t) i]; Sound s = vary::plain(); for (int c = 0; c < kNumParams; ++c) s.host[(size_t) c] = p.host[(size_t) c]; s.st = p.st;
            const auto& g = p.st.gesture; const bool once = g.on && g.ends == 0; auto sc = vary::Score::notes ({ g.note }, once ? 0.08 : g.on ? std::max (p.hold, g.seconds) : p.hold, 100, 6);
            Sound off = s; for (int u : { uWeight, uRoom, uWidth }) off.st.set (glob (u), 0); Clip c0, c1; const vary::Setup su;
            if (! r->render (off, sc, su, c0) || ! r->render (s, sc, su, c1)) { ++bad; continue; }
            a[(size_t) i] = measureIt (c0); b[(size_t) i] = measureIt (c1);
            char t[200]; std::snprintf (t, sizeof t, "%-20s LUFS %6.1f %+5.1f   width %6.1f %+5.1f   lows %6.1f %+5.1f   body %5.1f %+5.1f", p.name.c_str(), a[i].lufs, b[i].lufs - a[i].lufs, a[i].width, b[i].width - a[i].width, a[i].lows, b[i].lows - a[i].lows, a[i].crest, b[i].crest - a[i].crest); out[(size_t) i] = t;
            if (! clips.empty()) { std::string n = p.name; std::replace (n.begin(), n.end(), ' ', '_'); wav (clips + "/" + n + "_before.wav", c0); wav (clips + "/" + n + "_after.wav", c1); }
        } });
    for (auto& t : th) t.join();
    double dl = 0, dw = 0, dlo = 0, dc = 0; int n = 0; for (size_t i = 0; i < list.size(); ++i) if (! out[i].empty()) { std::printf ("%s\n", out[i].c_str()); dl += b[i].lufs - a[i].lufs; dw += b[i].width - a[i].width; dlo += b[i].lows - a[i].lows; dc += b[i].crest - a[i].crest; ++n; }
    std::printf ("mean of %d: LUFS %+.2f  width %+.2f dB  lows %+.2f dB  body %+.2f dB   failed %d\n", n, dl / n, dw / n, dlo / n, dc / n, bad.load());
    return bad;
}
