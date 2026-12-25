// Cabal: the composer (Source/CabalCompose.h). Every action, material and size is read, played and measured.
//   compose_test [-jobs 2] [-v] [-wav file.wav]      -v: one line a sound. -wav: only writes a few varied examples, a second apart, and ends
// Checked: no mistakes in the text for six seeds; the same seed gives the same text and another seed another; loudness (the loudest
// 0.4 s) -18 LUFS +-4; finite, not silent, no peak above -0.2 dBFS; another seed, another material and another size sound different;
// and on every ninth sound each of the eight macros is heard.
#include "CabalVary.h"
#include "CabalCompose.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <thread>

using namespace cnc;

static vary::Sound soundOf (const factory::Preset& p) { vary::Sound s = vary::plain(); for (int i = 0; i < kNumParams; ++i) s.host[(size_t) i] = p.host[(size_t) i]; s.st = p.st; s.host[(size_t) pCeiling] = -1.2f; return s; }
static vary::Score play (const factory::Preset& p) { const auto& g = p.st.gesture; auto s = vary::Score::notes ({ g.note }, 0.08, 100, 14); s.length = std::max (s.length, (double) g.seconds); return s; }

// a sound as a picture: 32 bands, 46 ms columns; differ: the mean difference in dB where one of the two is heard
struct Picture { int columns = 0; std::vector<float> db; double centre = 0; };
static void fft (std::vector<double>& re, std::vector<double>& im)
{
    const int N = (int) re.size(); for (int i = 1, j = 0; i < N; ++i) { int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { std::swap (re[(size_t) i], re[(size_t) j]); std::swap (im[(size_t) i], im[(size_t) j]); } }
    for (int len = 2; len <= N; len <<= 1) { const double an = -6.283185307179586 / len, wr = std::cos (an), wi = std::sin (an); for (int i = 0; i < N; i += len) { double cr = 1, ci = 0; for (int k = 0; k < len / 2; ++k) { const auto p = (size_t) (i + k), q = (size_t) (i + k + len / 2); const double x = re[q] * cr - im[q] * ci, y = re[q] * ci + im[q] * cr; re[q] = re[p] - x; im[q] = im[p] - y; re[p] += x; im[p] += y; const double t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } } }
}
static Picture picture (const vary::Clip& c)
{
    const int N = 4096, hop = 2205, n = (int) std::min ((double) c.size(), 8 * c.sr); Picture p; p.columns = std::max (1, n / hop); p.db.assign ((size_t) (p.columns * 32), -120.0f); std::vector<double> re ((size_t) N), im ((size_t) N); double w = 0, tot = 1e-12;
    for (int t = 0; t < p.columns; ++t)
    {
        for (int i = 0; i < N; ++i) { const int k = t * hop + i - N / 2 + hop / 2; re[(size_t) i] = k >= 0 && k < n ? (0.5 - 0.5 * std::cos (6.283185307 * i / N)) * 0.5 * (c.ch[0][(size_t) k] + c.ch[1][(size_t) k]) : 0; im[(size_t) i] = 0; }
        fft (re, im); double e[32]; for (auto& x : e) x = 1e-12; for (int k = 2; k < N / 2; ++k) { const double hz = k * c.sr / N, q = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]; if (hz < 25 || hz > 18000) continue; e[std::min (31, (int) (32 * std::log (hz / 25) / std::log (720.0)))] += q; w += q * std::log2 (hz); tot += q; }
        for (int b = 0; b < 32; ++b) p.db[(size_t) (t * 32 + b)] = (float) (10 * std::log10 (e[b]));
    }
    p.centre = std::exp2 (w / tot); return p;
}
static float differ (const Picture& a, const Picture& b)
{
    float top = -120; for (const auto* q : { &a, &b }) for (float x : q->db) top = std::max (top, x); const float floor = top - 45; double s = 0, w = 0;
    for (int t = 0; t < std::max (a.columns, b.columns); ++t) for (int k = 0; k < 32; ++k) { const auto i = (size_t) (t * 32 + k); const float x = std::max (floor, t < a.columns ? a.db[i] : -120.0f), y = std::max (floor, t < b.columns ? b.db[i] : -120.0f), h = std::max (x, y) - floor; if (h <= 0) continue; s += h * std::min (24.0f, std::fabs (x - y)); w += h; }
    return (float) (s / std::max (1e-9, w));
}

static std::string layersOf (const std::string& t) { std::string o; for (size_t a = 0; a < t.size();) { auto e = t.find ('\n', a); if (e == std::string::npos) e = t.size(); if (t.compare (a, 6, "layer ") == 0) o += t.substr (a, e - a) + "\n"; a = e + 1; } return o; }
static std::string nameOf (const compose::Spec& s) { return std::string (compose::kSize[s.size]) + " " + compose::kMaterial[s.material] + " " + compose::kAction[s.action] + " #" + std::to_string (s.seed); }

static int examples (const std::string& path)
{
    static const compose::Spec list[] = { { 0, 0, 3, 1 }, { 1, 5, 1, 2 }, { 2, 1, 2, 3 }, { 3, 6, 2, 1 }, { 4, 4, 3, 2 }, { 5, 5, 1, 4 }, { 6, 0, 2, 3 }, { 7, 1, 3, 2 } };
    auto r = std::make_unique<vary::Renderer>(); std::vector<float> all;
    for (const auto& spec : list)
    {
        const auto p = compose::make (spec); vary::Clip c; r->render (soundOf (*p), play (*p), {}, c); const double at = (double) all.size() / 2 / 48000; const auto v = vary::measure (c);
        for (size_t i = 0; i < c.size(); ++i) for (int k = 0; k < 2; ++k) all.push_back (c.ch[(size_t) k][i]);
        all.insert (all.end(), 2 * 48000, 0.0f); std::printf ("at %6.1f s  %-28s %5.1f s  %5.1f LUFS  peak %5.1f\n", at, nameOf (spec).c_str(), c.seconds(), v.moment, v.peak);
    }
    std::ofstream f (path, std::ios::binary); auto u4 = [&] (std::uint32_t v) { f.write ((const char*) &v, 4); }; auto u2 = [&] (int v) { const auto x = (std::int16_t) v; f.write ((const char*) &x, 2); }; const auto b = (std::uint32_t) all.size() * 2;
    f << "RIFF"; u4 (36 + b); f << "WAVEfmt "; u4 (16); u2 (1); u2 (2); u4 (48000); u4 (192000); u2 (4); u2 (16); f << "data"; u4 (b); for (float x : all) u2 ((int) std::lrint (std::max (-1.0f, std::min (1.0f, x)) * 32767));
    return f.good() ? 0 : 1;
}

struct Result { std::string bad, line; float lufs = -120, length = 0; Picture pic; };

int main (int n, char** a)
{
    int jobs = 2; bool verbose = false; for (int i = 1; i < n; ++i) { const std::string x (a[i]); if ((x == "-jobs" || x == "-j") && i + 1 < n) jobs = std::max (1, std::atoi (a[++i])); else if (x == "-v") verbose = true; else if (x == "-wav" && i + 1 < n) return examples (a[++i]); }
    int failed = 0; auto fail = [&] (const std::string& s) { std::printf ("FAIL  %s\n", s.c_str()); ++failed; };

    // ---- the text
    std::vector<compose::Spec> specs; for (int ac = 0; ac < compose::kActions; ++ac) for (int m = 0; m < compose::kMaterials; ++m) for (int z = 0; z < compose::kSizes; ++z) specs.push_back ({ ac, m, z, 1 });
    int reads = 0, shown = 0;
    for (auto s : specs)
    {
        std::string before;
        for (std::uint32_t seed = 1; seed <= 6; ++seed)
        {
            s.seed = seed; const auto t = compose::text (s); const auto p = compose::make (s); ++reads;
            if (! p->errors.empty()) { if (++shown <= 20) fail (p->errors.front()); else ++failed; }
            if (t != compose::text (s)) fail (nameOf (s) + ": the same seed gives another text");
            if (seed > 1 && layersOf (t) == before) fail (nameOf (s) + ": the next seed gives the same layers");
            before = layersOf (t);
        }
    }
    std::printf ("%d texts read\n", reads);

    // ---- the sound
    std::vector<Result> res (specs.size()); std::atomic<int> at { 0 }; std::vector<std::thread> th;
    for (int j = 0; j < jobs; ++j) th.emplace_back ([&]
    {
        auto r = std::make_unique<vary::Renderer>();
        for (int i; (i = at++) < (int) specs.size();)
        {
            auto& o = res[(size_t) i]; const auto spec = specs[(size_t) i]; const auto p = compose::make (spec); auto s = soundOf (*p); vary::Clip c, d;
            auto wrong = [&] (const std::string& w) { o.bad += (o.bad.empty() ? "" : "; ") + w; };
            if (! r->render (s, play (*p), {}, c)) { wrong ("not finite"); continue; }
            const auto v = vary::measure (c); o.lufs = v.moment; o.length = (float) c.seconds(); o.pic = picture (c);
            char b[96]; std::snprintf (b, sizeof b, "%6.1f LUFS  peak %5.1f  %5.1f s  %5.0f Hz", v.moment, v.peak, c.seconds(), o.pic.centre); o.line = b;
            if (v.moment < -45) wrong ("silent"); else if (std::fabs (v.moment + 18) > 4) { std::snprintf (b, sizeof b, "loudness %.1f", v.moment); wrong (b); }
            if (v.peak > -0.2f) wrong ("peak " + std::to_string (v.peak));
            if (c.seconds() > play (*p).length + 13.9) wrong ("stuck tail");
            if (i % 3 == 0)      // another take sounds different
            {
                auto q = spec; q.seed = 2; const auto other = compose::make (q);
                if (! r->render (soundOf (*other), play (*other), {}, d)) wrong ("seed 2 not finite");
                else { const float x = differ (o.pic, picture (d)), w = vary::measure (d).moment; if (x < 2) { std::snprintf (b, sizeof b, "seed 2 sounds the same (%.1f dB)", x); wrong (b); } if (std::fabs (w + 18) > 4) { std::snprintf (b, sizeof b, "seed 2 loudness %.1f", w); wrong (b); } }
            }
            if (i % 9 == 4)
                for (int m = 0; m < 8; ++m)
                {
                    auto q = s; q.host[(size_t) (pMacros + m)] = 100; const std::string name (p->st.macroName[(size_t) m].data());
                    if (! r->render (q, play (*p), {}, d)) { wrong (name + " not finite"); continue; }
                    const float x = differ (o.pic, picture (d)), by = vary::measure (d).moment - v.moment; if (x < 0.8f) { std::snprintf (b, sizeof b, " does little (%.1f dB)", x); wrong (name + b); } if (by > 9 || by < -14) { std::snprintf (b, sizeof b, " moves the loudness by %+.0f dB", by); wrong (name + b); }
                }
        }
    });
    for (auto& t : th) t.join();

    float lo = 0, hi = -120; for (size_t i = 0; i < res.size(); ++i) { const auto& o = res[i]; lo = std::min (lo, o.lufs); hi = std::max (hi, o.lufs); if (verbose) std::printf ("%-28s %s\n", nameOf (specs[i]).c_str(), o.line.c_str()); if (! o.bad.empty()) fail (nameOf (specs[i]) + ": " + o.bad); }
    std::printf ("%d sounds, %.1f to %.1f LUFS\n", (int) res.size(), lo, hi);

    // ---- material and size are heard
    auto get = [&] (int ac, int m, int z) -> const Result& { return res[(size_t) ((ac * compose::kMaterials + m) * compose::kSizes + z)]; };
    float least = 99; std::string which;
    for (int ac = 0; ac < compose::kActions; ++ac) for (int z = 0; z < compose::kSizes; ++z) for (int m = 0; m < compose::kMaterials; ++m) for (int k = 0; k < m; ++k) { const float x = differ (get (ac, m, z).pic, get (ac, k, z).pic); if (x < least) { least = x; which = std::string (compose::kSize[z]) + " " + compose::kAction[ac] + ", " + compose::kMaterial[k] + " and " + compose::kMaterial[m]; } }
    std::printf ("the two closest materials are %.1f dB apart (%s)\n", least, which.c_str()); if (least < 1.5f) fail ("two materials sound the same: " + which);
    for (int ac = 0; ac < compose::kActions; ++ac)
    {
        double small = 0, big = 0, shortS = 0, longS = 0; for (int m = 0; m < compose::kMaterials; ++m) { small += std::log2 (get (ac, m, 0).pic.centre); big += std::log2 (get (ac, m, 3).pic.centre); shortS += get (ac, m, 0).length; longS += get (ac, m, 3).length; }
        std::printf ("%-9s Small %5.0f Hz %4.1f s   Colossal %5.0f Hz %4.1f s\n", compose::kAction[ac], std::exp2 (small / 7), shortS / 7, std::exp2 (big / 7), longS / 7);
        if (big >= small) fail (std::string (compose::kAction[ac]) + ": Colossal is not lower than Small"); if (longS <= 1.5 * shortS) fail (std::string (compose::kAction[ac]) + ": Colossal is not longer than Small");
    }
    std::printf ("%d failures\n", failed);
    return failed;
}
