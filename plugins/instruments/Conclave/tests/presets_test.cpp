// Conclave: every factory preset is read, played and measured (Source/ConclavePresets.h).
//   presets_test [words of a name, or a type] [-v] [-jobs 3] [-from Source [-balance | -calibrate]] [-layers [-shift 12]] [-clips folder] [-sheet file.png] [-quick]
// Without words all of them. One line each, only those with a flag unless -v.   -from <Source> reads the headers themselves instead of what was compiled in: no compiling between two tries.
// -from <Source> -calibrate writes the main line of each preset, for -18 LUFS.
// -from <Source> -balance, before -calibrate: writes the level of every layer that has a mix number: so loud against the others are its loudest 0.1 s, heard alone.
// -layers shows how loud each layer is alone, its middle frequency, and how much is missed without it.
// -quick leaves out macros and the check of the ties. Exit code: how many presets have a flag.
//
//   LUFS   the loudest 0.4 s at velocity 100; for held sounds of 3 s or more (Machines, Ambiences, Textures, Drones, Pads) the loudest 3 s. Wanted: -18, 1.5 either way
//   peak   at velocity 127, dBFS. lim: how many dB the limiter takes off there
//   ties   how much is missed when they are muted: the mean difference of the picture in time and frequency, dB. Under 2.5 a tie does not matter
//   low, high   loudness an octave down and up, against the sound itself.   soft: at velocity 40
//   macros the difference each makes at 100 %
// Then a second line, for sounds that are held (Ambiences, Textures, Drones, Pads), played from keys (Basses, Keys, and Drones and Pads too) and risers:
//   steady  the quietest and the loudest 3 s of 32 s held, against the preset's own loudness; drift: the last ten seconds against the first
//   again   how alike the most alike two passages of 6 s are, 1 to 24 s apart: their difference over the usual one. Under 0.45 it repeats.  moves: the usual one, dB
//   end     seconds from letting go until it is 40 dB down
//   cents   the largest error of tuning over the keys (24 to 60 for basses, 36 to 72 else)    second: the same for a second note played over the first
//   chord   peak, how much louder than one note, and CPU, of four notes (two in basses)       wheel: the difference it makes at the top
//   arrives when the loudest 0.1 s of a riser comes, in parts of its gesture, and how far it stands above the 0.3 s before it
// Then a line about how alive it is:
//   repeat  the difference between the first and the second time the same note is played, dB: 0 is a machine. Under 1.0 is counted at the end
//   top     energy above 10 kHz against the whole, dB
//   even    even harmonics (2 to 10) against odd ones (3 to 11), dB, for sounds with a pitch: a saw -2.6 or so, symmetrical bends push it down
#include "../Source/ConclaveVary.h"
#include "../Source/ConclavePresets.h"
#include <ctime>
#include <fstream>
#include <mutex>
#include <set>
#include <thread>

using namespace cnc; using vary::Sound; using vary::Clip;

static double cpuNow() { timespec t; clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t); return (double) t.tv_sec + 1e-9 * (double) t.tv_nsec; }
static std::string str (const char* f, double a) { char b[48]; std::snprintf (b, sizeof b, f, a); return b; }

// ---- a sound as a picture: 32 bands, 46 ms columns, dB under its own loudest cell
struct Picture { int columns = 0; std::vector<float> db; double centre = 0; };
static void fft (std::vector<double>& re, std::vector<double>& im)
{
    const int N = (int) re.size(); for (int i = 1, j = 0; i < N; ++i) { int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { std::swap (re[(size_t) i], re[(size_t) j]); std::swap (im[(size_t) i], im[(size_t) j]); } }
    for (int len = 2; len <= N; len <<= 1) { const double an = -6.283185307179586 / len, wr = std::cos (an), wi = std::sin (an); for (int i = 0; i < N; i += len) { double cr = 1, ci = 0; for (int k = 0; k < len / 2; ++k) { const auto p = (size_t) (i + k), q = (size_t) (i + k + len / 2); const double x = re[q] * cr - im[q] * ci, y = re[q] * ci + im[q] * cr; re[q] = re[p] - x; im[q] = im[p] - y; re[p] += x; im[p] += y; const double t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } } }
}
static Picture picture (const Clip& c, int bands = 32, int hop = 2205, double most = 8)
{
    const int N = 4096, n = (int) std::min ((double) c.size(), most * c.sr); Picture p; p.columns = std::max (1, n / hop); p.db.assign ((size_t) (p.columns * bands), -120.0f); std::vector<double> re ((size_t) N), im ((size_t) N); double w = 0, tot = 1e-12;
    for (int t = 0; t < p.columns; ++t)
    {
        for (int i = 0; i < N; ++i) { const int k = t * hop + i - N / 2 + hop / 2; const double x = k >= 0 && k < n ? 0.5 * (c.ch[0][(size_t) k] + c.ch[1][(size_t) k]) : 0; const double y = k >= 0 && k < n ? 0.5 * (c.ch[0][(size_t) k] - c.ch[1][(size_t) k]) : 0; const double h = 0.5 - 0.5 * std::cos (6.283185307 * i / N); re[(size_t) i] = x * h; im[(size_t) i] = y * h; }      // both sides count: the sum of the two powers
        fft (re, im); std::vector<double> e ((size_t) bands, 1e-12); for (int k = 2; k < N / 2; ++k) { const double hz = k * c.sr / N, q = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k] + re[(size_t) (N - k)] * re[(size_t) (N - k)] + im[(size_t) (N - k)] * im[(size_t) (N - k)]; if (hz < 25 || hz > 18000) continue; e[(size_t) std::min (bands - 1, (int) (bands * std::log (hz / 25) / std::log (720.0)))] += q; w += q * std::log2 (hz); tot += q; }
        for (int b = 0; b < bands; ++b) p.db[(size_t) (t * bands + b)] = (float) (10 * std::log10 (e[(size_t) b]));
    }
    p.centre = std::exp2 (w / tot); return p;
}
static float differ (const Picture& a, const Picture& b)      // mean difference in dB where at least one of them is heard; 0 = the same
{
    const int bands = 32; float top = -120; for (const auto* q : { &a, &b }) for (float x : q->db) top = std::max (top, x); const float floor = top - 45; double s = 0, w = 0;
    for (int t = 0; t < std::max (a.columns, b.columns); ++t) for (int k = 0; k < bands; ++k) { const auto i = (size_t) (t * bands + k); const float x = std::max (floor, t < a.columns ? a.db[i] : -120.0f), y = std::max (floor, t < b.columns ? b.db[i] : -120.0f), h = std::max (x, y) - floor; if (h <= 0) continue; s += h * std::min (24.0f, std::fabs (x - y)); w += h; }
    return (float) (s / std::max (1e-9, w));
}

// ---- a picture on disk, with names: PNG without compression
static std::uint16_t glyph (char c)      // 3 x 5
{
    static const char* const s = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"; static const std::uint16_t g[] = { 0x2BED,0x6BAE,0x3923,0x6B6E,0x79A7,0x79A4,0x396B,0x5BED,0x7497,0x126A,0x5BAD,0x4927,0x5FED,0x6B6D,0x2B6A,0x6BA4,0x2B73,0x6BAD,0x388E,0x7492,0x5B6F,0x5B6A,0x5BFD,0x5AAD,0x5A92,0x72A7,0x7B6F,0x2C97,0x73E7,0x72CF,0x5BC9,0x79CF,0x79EF,0x7252,0x7BEF,0x7BCF };
    const auto* p = std::strchr (s, std::toupper ((unsigned char) c)); return p != nullptr && *p != 0 ? g[p - s] : 0;
}
static void png (const std::string& path, int W, int H, const std::vector<std::uint8_t>& grey)
{
    std::vector<std::uint32_t> t (256); for (std::uint32_t n = 0; n < 256; ++n) { std::uint32_t c = n; for (int k = 0; k < 8; ++k) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; t[n] = c; }
    std::ofstream f (path, std::ios::binary); auto be = [] (std::uint32_t v) { return std::string { (char) (v >> 24), (char) (v >> 16), (char) (v >> 8), (char) v }; }; auto chunk = [&] (const std::string& id, const std::string& d) { const auto x = id + d; std::uint32_t c = ~0u; for (char ch : x) c = t[(c ^ (std::uint8_t) ch) & 255] ^ (c >> 8); f << be ((std::uint32_t) d.size()) << x << be (~c); };
    f << "\x89PNG\r\n\x1a\n"; chunk ("IHDR", be ((std::uint32_t) W) + be ((std::uint32_t) H) + std::string ("\x08\x00\x00\x00\x00", 5)); std::string raw; for (int y = 0; y < H; ++y) { raw += '\0'; raw.append ((const char*) grey.data() + y * W, (size_t) W); }
    std::string z ("\x78\x01"); std::uint32_t a = 1, b = 0; for (char c : raw) { a = (a + (std::uint8_t) c) % 65521; b = (b + a) % 65521; } for (size_t i = 0; i < raw.size(); i += 65535) { const auto n = std::min<size_t> (65535, raw.size() - i); z += (char) (i + n >= raw.size()); z += (char) (n & 255); z += (char) (n >> 8); z += (char) (~n & 255); z += (char) ((~n >> 8) & 255); z.append (raw, i, n); } z += be (b << 16 | a); chunk ("IDAT", z); chunk ("IEND", "");
}

struct Result
{
    std::string name, flags, macros, more; float repeat = 0, top = 0, even = 99; int kind = 0, index = 0; float lufs = 0, peak = 0, limited = 0, length = 0, centre = 0, cpu = 0, ties = 0, low = 0, high = 0, soft = 0, main = 0; vary::Features f; Picture small; std::set<std::string> engines, kinds, filters, effects, models; int numTies = 0, layers = 0;
    void flag (const std::string& s) { flags += (flags.empty() ? "" : "; ") + s; }
};
static Sound soundOf (const factory::Preset& p) { Sound s = vary::plain(); for (int i = 0; i < kNumParams; ++i) s.host[(size_t) i] = p.host[(size_t) i]; s.st = p.st; return s; }
static bool heldKind (int k) { return k == 3 || k == 6 || k == 9 || k == 10 || k == 11; }
static float loud (const vary::Level& v, int kind, double seconds) { return heldKind (kind) && seconds >= 3 ? v.lufs : v.moment; }
static vary::Score play (const factory::Preset& p, int shift, int vel) { const auto& g = p.st.gesture; const bool once = g.on && g.ends == 0; auto s = vary::Score::notes ({ std::max (0, std::min (127, g.note + shift)) }, once ? 0.08 : g.on ? std::max (p.hold, g.seconds) : p.hold, vel, 14); s.length = std::max (s.length, once ? (double) g.seconds : 0.0); return s; }

static float burst (const Clip& c) { float m = -120; const auto w = (size_t) (0.1 * c.sr); for (size_t i = 0; i == 0 || i + w <= std::min (c.size(), (size_t) (8 * c.sr)); i += w / 2) m = std::max (m, vary::measure (c, i, i + w).moment); return m; }

// ---- what sustained, played and rising sounds need
static double centsOff (const Clip& c, double from, double hz)      // weighted by loudness over the harmonics (and the octaves below); 999: nothing in tune is heard there
{
    const int N = 65536; std::vector<double> re ((size_t) N), im ((size_t) N); const auto a = (size_t) (from * c.sr); for (int i = 0; i < N; ++i) { const auto k = a + (size_t) i; const double w = 0.5 - 0.5 * std::cos (6.283185307 * i / N); re[(size_t) i] = k < c.size() ? w * (c.ch[0][k] + c.ch[1][k]) : 0; im[(size_t) i] = k < c.size() ? w * (c.ch[0][k] - c.ch[1][k]) : 0; } fft (re, im);
    auto mag = [&] (int k) { return std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k] + re[(size_t) (N - k)] * re[(size_t) (N - k)] + im[(size_t) (N - k)] * im[(size_t) (N - k)]); }; double top = 0; for (int k = 20; k < N / 6; ++k) top = std::max (top, mag (k)); double sum = 0, w = 0;
    for (double h : { 0.25, 0.5, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 8.0 })
    {
        const double at = hz * h * N / c.sr, reach = std::max (2.5, at * 0.03); if (at < 20 || at > N / 6) continue; int best = 0; double m = 0, near = 0; int cnt = 0; for (int k = (int) (at - reach); k <= (int) (at + reach); ++k) { const double x = mag (k); if (x > m) { m = x; best = k; } } for (int k = (int) (at - 4 * reach); k <= (int) (at + 4 * reach); ++k) if (std::abs (k - best) > 4) { near += mag (k); ++cnt; } near /= std::max (1, cnt);
        if (m < 0.03 * top || m < 6 * near) continue; double x = 0, y = 0; for (int k = best - 3; k <= best + 3; ++k) { const double q = mag (k); x += q * q * k; y += q * q; } sum += m * 1200 * std::log2 (x / y / at); w += m;
    }
    return w > 0 ? sum / w : 999;
}
static void further (vary::Renderer& r, const factory::Preset& p, const Sound& s, Result& o)
{
    const vary::Setup u; Clip c, d; const int k = p.kind; auto say = [&] (const char* f, double a, double b = 0) { char q[96]; std::snprintf (q, sizeof q, f, a, b); o.more += q; };
    if (k == 6 || k == 9 || k == 10 || k == 11)
    {
        const double held = 32; r.render (s, vary::Score::notes ({ p.st.gesture.note }, held, 100, 20), u, c); const auto sr = (size_t) c.sr; float lo = 99, hi = -99, first = 0, last = 0; for (size_t t = 3; t + 3 <= (size_t) held; ++t) { const float v = vary::measure (c, t * sr, (t + 3) * sr).lufs; lo = std::min (lo, v); hi = std::max (hi, v); } first = vary::measure (c, 3 * sr, 13 * sr).lufs; { double a = 0, b = 0; for (int t = 0; t < 7; ++t) { a += std::pow (10, vary::measure (c, (size_t) (3 + t) * sr, (size_t) (6 + t) * sr).lufs / 10); b += std::pow (10, vary::measure (c, (size_t) (22 + t) * sr, (size_t) (25 + t) * sr).lufs / 10); } first = (float) (10 * std::log10 (a)); last = (float) (10 * std::log10 (b)); }
        say ("  steady %+.1f %+.1f", lo - o.lufs, hi - o.lufs); say (" drift %+.1f", last - first); if (hi - o.lufs > 4) o.flag ("louder later " + str ("%+.1f", hi - o.lufs)); if (lo - o.lufs < -10) o.flag ("falls away while held " + str ("%.1f", lo - o.lufs)); if (std::fabs (last - first) > 4) o.flag ("drifts " + str ("%+.1f", last - first));
        const auto pic = picture (c, 32, 4800, held); const int from = 30, len = 60; std::vector<float> all; float least = 99; double at = 0; float top = -120; for (float x : pic.db) top = std::max (top, x);
        for (int a = from; a + len < pic.columns; a += 20) for (int lag = 10; lag <= 240 && a + lag + len <= pic.columns; ++lag) { double q = 0, w = 0; for (int t = 0; t < len; t += 1) for (int b = 0; b < 32; ++b) { const float x = std::max (top - 45, pic.db[(size_t) ((a + t) * 32 + b)]), y = std::max (top - 45, pic.db[(size_t) ((a + lag + t) * 32 + b)]), h = std::max (x, y) - top + 45; q += h * std::fabs (x - y); w += h; } const float v = (float) (q / std::max (1e-9, w)); all.push_back (v); if (v < least) { least = v; at = lag * 0.1; } }
        std::nth_element (all.begin(), all.begin() + (long) all.size() / 2, all.end()); const float usual = all[all.size() / 2]; say (" again %.2f moves %.1f", least / std::max (0.01f, usual), usual); if (least < 0.45f * usual) o.flag ("repeats after " + str ("%.1f s", at)); if (usual < 1.2f) o.flag ("hardly moves");
        const float before = vary::measure (c, (size_t) (31.6 * (double) sr), (size_t) held * sr).moment; double gone = 20; float after = -99; for (double t = held; t + 0.2 < c.seconds(); t += 0.05) { const float v = burst (c.size() ? [&] { Clip e; e.sr = c.sr; for (const auto& h : c.ch) e.ch.emplace_back (h.begin() + (long) (t * c.sr), h.begin() + (long) ((t + 0.2) * c.sr)); return e; }() : c); if (t < held + 0.06 && t > held + 0.04) after = v; if (v < before - 40) { gone = t - held; break; } } if (gone == 20 && c.seconds() < held + 19.5) gone = c.seconds() - held; say (" end %.1f", gone); if (gone < 0.25) o.flag ("breaks off"); if (gone > 14) o.flag ("rings on for too long"); (void) after;
    }
    if (k >= 10)
    {
        const bool bass = k == 12; double worst = 0; int none = 0; const double when = k == 13 ? 0.12 : k == 12 ? 0.4 : 2; const double len = when + 1.5; for (int n = bass ? 24 : 36; n <= (bass ? 60 : 72); n += 12) for (int up : { 0, 7 }) { r.render (s, vary::Score::notes ({ n + up }, len, 100, 0.2), u, d); const double q = centsOff (d, when, 440 * std::exp2 ((n + up - 69) / 12.0)); if (q > 900) ++none; else if (std::fabs (q) > std::fabs (worst)) worst = q; } say (" cents %+.1f", worst); if (none > 0) o.flag (str ("no pitch at %.0f of 8 keys", none)); if (std::fabs (worst) > 10) o.flag ("out of tune " + str ("%+.0f ct", worst));
        const int n0 = p.st.gesture.note - (bass ? 12 : 0); { vary::Score q; q.ev = { { 0, 1, 1, n0, 100 }, { 0.8, 1, 1, n0 + 5, 100 }, { 0.9, 2, 1, n0, 0 }, { 3.0, 2, 1, n0 + 5, 0 } }; q.length = 3; q.tail = 0.2; q.sort(); r.render (s, q, u, d); const double x = centsOff (d, 1.5, 440 * std::exp2 ((n0 + 5 - 69) / 12.0)); say (" second %+.1f", x); if (std::fabs (x) > 12) o.flag ("second note " + str ("%+.0f ct", x)); }
        const auto chord = bass ? std::vector<int> { n0, n0 + 7 } : std::vector<int> { n0, n0 + 7, n0 + 12, n0 + 16 }; const double hold = std::max (3.0, (double) p.hold); r.render (s, vary::Score::notes (chord, hold, 100, 6), u, d); const double t0 = cpuNow(); r.render (s, vary::Score::notes (chord, hold, 100, 6), u, d); const double cpu = 100 * (cpuNow() - t0) / std::max (0.1, d.seconds()); const auto v = vary::measure (d); const float by = loud (v, k, d.seconds()) - o.lufs; say (" chord %.1f %+.1f", v.peak, by); say (" CPU %.0f", cpu); if (v.peak > -1) o.flag ("chord peaks at " + str ("%.1f", v.peak)); if (cpu > 60) o.flag ("chord CPU " + str ("%.0f %%", cpu)); if (by > 9 || by < -2) o.flag ("chord " + str ("%+.1f dB", by));
        { auto q = play (p, 0, 100); r.render (s, q, u, c); q.ev.push_back ({ 0, 4, 1, 1, 127 }); q.sort(); r.render (s, q, u, d); const float x = differ (picture (c), picture (d)); say (" wheel %.1f", x); if (x < 1.5f) o.flag ("the wheel does nothing"); }
    }
    if (k == 8)
    {
        r.render (s, play (p, 0, 100), u, c); const auto w = (size_t) (0.1 * c.sr); size_t at = 0; float top = -99; for (size_t i = 0; i + w <= c.size(); i += w / 4) { const float v = vary::measure (c, i, i + w).moment; if (v > top) { top = v; at = i; } } const auto b = (size_t) (0.4 * c.sr); const float under = at > b ? vary::measure (c, at - b, at - w).moment : -60; const double part = (double) at / c.sr / p.st.gesture.seconds; say ("  arrives %.2f %+.1f dB", part, top - under); if (top - under < 3) o.flag ("the arrival does not hit " + str ("%+.1f", top - under)); if (part < 0.5) o.flag ("arrives early " + str ("%.2f", part));
    }
}

static void alive (vary::Renderer& r, const factory::Preset& p, const Sound& s, const Clip& c, Result& o)
{
    auto q = play (p, 0, 100); const double again = std::ceil ((c.seconds() + 0.1) * 48000 / 2205) * 2205 / 48000; const auto first = q.ev; for (auto e : first) { e.at += again; q.ev.push_back (e); } q.sort(); q.length += again; Clip d, a, b; r.render (s, q, {}, d); const auto n = (size_t) (again * d.sr); a.sr = b.sr = d.sr;
    for (const auto& h : d.ch) { a.ch.emplace_back (h.begin(), h.begin() + (long) std::min (n, h.size())); b.ch.emplace_back (h.begin() + (long) std::min (n, h.size()), h.end()); } o.repeat = b.size() > 0 ? differ (picture (a), picture (b)) : 0;
    const int N = 16384; std::vector<double> pw ((size_t) N / 2, 0.0); for (int at = 0; at == 0 || at + N / 2 < (int) std::min (c.size(), (size_t) (8 * c.sr)); at += N / 2) { std::vector<double> re ((size_t) N), im ((size_t) N); for (int i = 0; i < N; ++i) if ((size_t) (at + i) < c.size()) { const double w = 0.5 - 0.5 * std::cos (6.283185307 * i / N); re[(size_t) i] = w * c.ch[0][(size_t) (at + i)]; im[(size_t) i] = w * c.ch[1][(size_t) (at + i)]; } fft (re, im); for (int k = 1; k < N / 2; ++k) pw[(size_t) k] += re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k] + re[(size_t) (N - k)] * re[(size_t) (N - k)] + im[(size_t) (N - k)] * im[(size_t) (N - k)]; }
    double hi = 1e-20, all = 1e-20; for (int k = 7; k < N / 2; ++k) { all += pw[(size_t) k]; if (k * c.sr / N > 10000) hi += pw[(size_t) k]; } o.top = (float) (10 * std::log10 (hi / all));
    int best = 7; for (int k = 7; k < N / 8; ++k) if (pw[(size_t) k] > pw[(size_t) best]) best = k; double f = best * c.sr / N; const double key = 440 * std::exp2 ((p.st.gesture.note - 69) / 12.0), oct = std::round (std::log2 (f / key)); if (std::fabs (1200 * std::log2 (f / key) - 1200 * oct) < 60 && oct < 2) { f = key * std::exp2 (oct); double e = 1e-20, d2 = 1e-20; for (int h = 2; h <= 11; ++h) { const int m = (int) std::lrint (f * h * N / c.sr), w = std::max (2, m / 80); for (int k = m - w; k <= m + w && k < N / 2; ++k) (h % 2 ? d2 : e) += pw[(size_t) k]; } o.even = (float) (10 * std::log10 (e / d2)); }
}

static void check (vary::Renderer& r, const factory::Preset& p, Result& o, bool quick, const std::string& clips)
{
    const Sound s = soundOf (p); const vary::Setup u; Clip c, d; o.name = p.name; o.kind = p.kind; o.main = p.host[(size_t) pMain];
    for (int l = 0; l < kLayers; ++l) if (s.used (l)) { ++o.layers; o.engines.insert (kEngineName[s.engine (l)]); if (s.engine (l) == eLegion) o.models.insert (kModel[s.geti (layerS (l, sOpt))].name); }
    static const char* const tk[] = { "Strike", "Excite", "Vocode", "FM", "Ring", "Duck" }; for (const auto& t : p.st.tie) if (t.used()) { ++o.numTies; o.kinds.insert (tk[(int) t.kind]); }
    for (int f = 0; f < 2; ++f) if (s.geti (filterS (f, gOn))) { bool fed = f == 1 && s.geti (glob (uRouting)) == 0 && s.geti (filterS (0, gOn)); for (int l = 0; l < kLayers; ++l) fed = fed || (s.used (l) && s.geti (layerS (l, f == 0 ? sToF1 : sToF2))); if (fed) o.filters.insert (names::filter[s.geti (filterS (f, gType))]); else o.flag ("filter " + std::to_string (f + 1) + " is fed by nothing"); }
    static const char* const fx[] = { "Drive", "Chorus", "Transient", "EQ", "Compressor", "Tape stop", "Delay", "Grain", "Afterimage", "Reverb" }; for (int f = 0; f < kFx; ++f) if (s.geti (fxOn (f))) o.effects.insert (fx[f]);

    r.render (s, play (p, 0, 100), u, d); const double t0 = cpuNow(); if (! r.render (s, play (p, 0, 100), u, c)) { o.flag ("NOT FINITE"); return; } o.cpu = (float) (100 * (cpuNow() - t0) / std::max (0.1, c.seconds()));      // the second time: tables are built by then
    const auto lv = vary::measure (c); o.lufs = loud (lv, p.kind, c.seconds()); o.length = (float) c.seconds(); const auto pic = picture (c); o.centre = (float) pic.centre; o.f = vary::features (c, s); o.small = picture (c, 48, (int) std::max<size_t> (240, c.size() / 150), 1e9);
    if (lv.moment < -45) { o.flag ("SILENT"); return; } if (std::fabs (o.lufs + 18) > 1.5f) o.flag ("loudness " + str ("%.1f", o.lufs)); if (o.cpu > 25) o.flag ("CPU " + str ("%.0f %%", o.cpu));
    if (c.seconds() > 13.9 + play (p, 0, 100).length) o.flag ("stuck tail");
    { const int n = (int) c.size(), w = std::min (n, (int) (0.5 * c.sr)); double worst = 0; for (const auto& k : c.ch) for (int a = 0; a + w <= n; a += w / 2 + 1) { double m = 0; for (int i = 0; i < w; ++i) m += k[(size_t) (a + i)]; worst = std::max (worst, std::fabs (m / w)); } if (worst > 0.012) o.flag ("DC " + str ("%.3f", worst)); }
    { const float pk = std::pow (10.0f, lv.peak / 20); float first = 0, last = 0, jump = 0; const size_t n = c.size(); for (const auto& k : c.ch) { first = std::max (first, std::fabs (k[0])); last = std::max (last, std::fabs (k[n - 1])); size_t e = n; while (e > 2 && std::fabs (k[e - 1]) < 1e-5f * pk) --e; for (size_t i = e > 480 ? e - 480 : 1; i < e; ++i) jump = std::max (jump, std::fabs (k[i] - k[i - 1])); } if (first > 0.1f * pk) o.flag ("click at the start"); if (last > 0.003f || jump > 0.02f) o.flag ("click at the end"); }
    if (! clips.empty()) { auto name = clips + "/" + factory::kKind[p.kind] + " " + p.name + ".wav"; std::replace (name.begin() + (long) clips.size(), name.end(), ' ', '_'); std::ofstream f (name, std::ios::binary); auto u4 = [&] (std::uint32_t v) { f.write ((const char*) &v, 4); }; auto u2 = [&] (int v) { const auto x = (std::int16_t) v; f.write ((const char*) &x, 2); }; const auto b = (std::uint32_t) c.size() * 4; f << "RIFF"; u4 (36 + b); f << "WAVEfmt "; u4 (16); u2 (1); u2 (2); u4 (48000); u4 (192000); u2 (4); u2 (16); f << "data"; u4 (b); for (size_t i = 0; i < c.size(); ++i) for (int k = 0; k < 2; ++k) u2 ((int) std::lrint (std::max (-1.0f, std::min (1.0f, c.ch[(size_t) k][i])) * 32767)); }

    { Sound q = s; q.host[(size_t) pMain] = std::max (-60.0f, s.host[(size_t) pMain] - 24); r.render (q, play (p, 0, 127), u, d); const float open = vary::measure (d).peak + s.host[(size_t) pMain] - q.host[(size_t) pMain]; r.render (s, play (p, 0, 127), u, d); const auto v = vary::measure (d); o.peak = v.peak; o.limited = std::max (0.0f, open - v.peak); if (v.peak > -1) o.flag ("peak " + str ("%.1f", v.peak)); if (o.limited > 9) o.flag ("limiter takes " + str ("%.0f dB", o.limited)); }
    { r.render (s, play (p, 0, 40), u, d); o.soft = loud (vary::measure (d), p.kind, d.seconds()) - o.lufs; if (o.soft > -2.5f && differ (pic, picture (d)) < 3) o.flag ("velocity hardly matters"); }
    for (int up : { -12, 12 }) { const bool ok = r.render (s, play (p, up, 100), u, d); const float v = ok ? vary::measure (d).moment - lv.moment : -99; (up < 0 ? o.low : o.high) = v; if (v < -10 || v > 6) o.flag ((up < 0 ? "octave down " : "octave up ") + str ("%+.0f dB", v)); if (d.seconds() > 13.9 + play (p, up, 100).length) o.flag ("stuck tail at another key"); }
    if (quick) return;
    alive (r, p, s, c, o); o.more += str ("  repeat %.1f", o.repeat) + str (" top %.0f", o.top) + (o.even < 90 ? str (" even %+.0f", o.even) : std::string (" even -"));
    if (o.numTies > 0) { Sound q = s; for (int k = 0; k < kTies; ++k) q.st.set (tieS (k, zMute), 1); r.render (q, play (p, 0, 100), u, d); o.ties = differ (pic, picture (d)); }
    for (int m = 0; m < 8; ++m)
    {
        Sound q = s; q.host[(size_t) (pMacros + m)] = 100; const std::string n (p.st.macroName[(size_t) m].data()); if (! r.render (q, play (p, 0, 100), u, d)) { o.flag (n + " NOT FINITE"); continue; } const auto v = vary::measure (d); const float by = loud (v, p.kind, d.seconds()) - o.lufs, x = differ (pic, picture (d)); o.macros += " " + str ("%.0f", x);
        if (by > 6) o.flag (n + str (" %+.0f dB", by)); if (by < -12) o.flag (n + str (" %.0f dB", by)); if (x < 1.5f) o.flag (n + " does little" + str (" (%.1f)", x)); if (d.seconds() > 13.9 + play (p, 0, 100).length) o.flag (n + ": stuck tail");
    }
    further (r, p, s, o);
}

static std::string calibrate (vary::Renderer& r, const factory::Preset& p, float& gain)      // the Main (up to 8 dB) and Effects output (the rest) that bring it to -18
{
    Sound s = soundOf (p); Clip c; gain = s.host[(size_t) pMain] + s.host[(size_t) pFxOut];
    for (int k = 0; k < 5; ++k) { gain = std::max (-60.0f, std::min (20.0f, std::round (10 * gain) / 10)); s.host[(size_t) pMain] = std::min (8.0f, gain); s.host[(size_t) pFxOut] = std::max (0.0f, gain - 8); if (! r.render (s, play (p, 0, 100), {}, c)) break; const float by = -18 - loud (vary::measure (c), p.kind, c.seconds()); if (std::fabs (by) < 0.25f || k == 4) break; gain += by; }
    return str ("%.1f", s.host[(size_t) pMain]) + (gain > 8 ? str (" %.1f", s.host[(size_t) pFxOut]) : std::string());
}

static std::vector<std::string> layerNames (const std::string& block) { std::vector<std::string> o; for (size_t i = 0; (i = block.find ("\nlayer ", i)) != std::string::npos; ++i) o.push_back (block.substr (i + 7, block.find (':', i) - i - 7)); return o; }
static Sound alone (const Sound& s, int l) { Sound q = s; for (int k = 0; k < kLayers; ++k) q.host[(size_t) layerP (k, lMute)] = k != l; return q; }
static std::vector<std::pair<int, std::string>> gText;      // kind and text of every preset
static std::string textOf (const factory::Preset& p) { for (const auto& t : gText) if (t.second.rfind (p.name + "\n", 0) == 0) return t.second; return {}; }
static const char* const kFile[] = { "Impacts", "Whooshes", "Creatures", "Machines", "Weapons", "Magic", "Ambiences", "Interface", "Risers", "Textures", "Drones", "Pads", "Basses", "Keys" };      // ConclavePresets<this>.h
static void readFiles (const std::string& folder) { for (int k = 0; k < factory::kKinds; ++k) { std::ifstream f (folder + "/ConclavePresets" + kFile[k] + ".h"); const std::string t ((std::istreambuf_iterator<char> (f)), {}); for (size_t a = 0; (a = t.find ("R\"(", a)) != std::string::npos;) { const auto e = t.find (")\"", a); gText.push_back ({ k, t.substr (a + 3, e - a - 3) }); a = e; } } }
static constexpr float kTestCeiling = -1.2f;     // the kit never lets a preset set the Ceiling: in the plugin, the presets that reach the limiter peak at the user's Ceiling (default -0.3)
static int gShift = 0;      // -shift: -layers at another key
static std::string showLayers (vary::Renderer& r, const factory::Preset& p)
{
    const Sound s = soundOf (p); Clip c; std::string o = p.name + ":"; r.render (s, play (p, gShift, 100), {}, c); const auto whole = picture (c); const float base = burst (c); const auto names_ = layerNames (textOf (p)); for (int l = 0; l < (int) names_.size(); ++l) { if (s.get (layerP (l, lMute)) > 0.5f) continue; r.render (alone (s, l), play (p, gShift, 100), {}, c); o += "  " + names_[(size_t) l] + str (" %+.0f", burst (c) - base) + str (" %.0fHz", picture (c).centre); Sound q = s; q.host[(size_t) layerP (l, lMute)] = 1; r.render (q, play (p, gShift, 100), {}, c); o += str (" (%.1f)", differ (whole, picture (c))); } return o;
}
static std::string balanced (vary::Renderer& r, const factory::Preset& p, std::string block)      // the text of one preset with the levels that make its mix numbers true
{
    Sound s = soundOf (p); s.host[(size_t) pMain] = 0; s.host[(size_t) pFxOut] = 0; const auto names_ = layerNames (block); std::vector<float> want, need; float top = -99, any = -99; Clip c;
    for (int l = 0; l < (int) names_.size(); ++l)
    {
        const auto a = block.find ("\nlayer " + names_[(size_t) l] + ":"), e = block.find ('\n', a + 1), q = block.find (", mix ", a); if (q == std::string::npos || q > e) { need.push_back (-99); continue; } const float x = (float) std::atof (block.c_str() + q + 6);
        Sound one = alone (s, l); one.host[(size_t) layerP (l, lLevel)] = -3; const bool sounds = r.render (one, play (p, 0, 100), {}, c); const float b = sounds ? burst (c) : -99; if (b < -60) std::printf ("%s: %s is silent, its level is left alone\n", p.name.c_str(), names_[(size_t) l].c_str());
        need.push_back (b < -60 ? -99.0f : x - 3 - b); any = std::max (any, need.back()); if (x >= -7) top = std::max (top, need.back());      // the main layers get room above them for macros; a small one that is too quiet stays a little too quiet
    }
    if (top < -98) top = any;
    for (size_t l = 0; l < names_.size(); ++l)
    {
        if (need[l] < -98) continue; const auto now = str (", level %.1f", std::max (-50.0f, std::min (6.0f, need[l] - top + 2))); const auto a = block.find ("\nlayer " + names_[l] + ":"), e = block.find ('\n', a + 1), q = block.find (", level ", a);
        if (q == std::string::npos || q > e) block.insert (block.find_first_of (",\n", block.find (", mix ", a) + 6), now); else block.replace (q, block.find_first_of (",\n", q + 2) - q, now);
    }
    return block;
}

int main (int n, char** a)
{
    std::string want, clips, sheet, from, write; bool verbose = false, quick = false, balance = false, layers = false, calib = false; int jobs = 3; for (int i = 1; i < n; ++i) { const std::string x (a[i]); auto next = [&] { return i + 1 < n ? std::string (a[++i]) : std::string(); }; if (x == "-v") verbose = true; else if (x == "-quick") quick = true; else if (x == "-jobs") jobs = std::max (1, std::atoi (next().c_str())); else if (x == "-clips") clips = next(); else if (x == "-sheet") sheet = next(); else if (x == "-from") from = next(); else if (x == "-calibrate") calib = true; else if (x == "-balance") balance = true; else if (x == "-layers") layers = true; else if (x == "-shift") gShift = std::atoi (next().c_str()); else want += (want.empty() ? "" : " ") + x; }
    if (! from.empty()) readFiles (from); else for (const auto& q : factory::sources()) for (int i = 0; i < q.count; ++i) gText.push_back ({ q.kind, q.text[i] }); if (calib || balance) { write = from; if (from.empty()) { std::printf ("-balance and -calibrate need -from <Source>\n"); return 1; } }
    std::vector<std::unique_ptr<factory::Preset>> list; int bad = 0, badText = 0; std::set<std::string> seen; std::array<int, factory::kKinds> per {};
    for (const auto& [kind, text_] : gText)
    {
        auto p = std::make_unique<factory::Preset>(); factory::Reader (*p, kind, text_.c_str()); p->host[(size_t) pCeiling] = kTestCeiling; for (const auto& e : p->errors) { std::printf ("READ  %s\n", e.c_str()); ++badText; } if (! seen.insert (p->name).second) { std::printf ("READ  two presets are called %s\n", p->name.c_str()); ++badText; } ++per[(size_t) p->kind];
        { const auto t = text::write (p->st, false, p->host.data()); State b; std::vector<float> h ((size_t) kNumParams); if (! text::read (t, b, h.data()) || text::write (b, false, h.data()) != t) { std::printf ("READ  %s does not survive being saved\n", p->name.c_str()); ++badText; } }
        std::string sorted; for (auto w : { p->name, std::string (factory::kKind[p->kind]) }) sorted += w + "|"; if (want.empty() || sorted.find (want) != std::string::npos) list.push_back (std::move (p));
    }
    if (badText > 0) { std::printf ("%d mistakes in the text\n", badText); return badText; }
    std::vector<Result> res (list.size()); std::vector<float> mains (list.size()); std::vector<std::string> texts (list.size()); std::atomic<int> at { 0 }; std::vector<std::thread> th;
    for (int j = 0; j < jobs; ++j) th.emplace_back ([&] { auto r = std::make_unique<vary::Renderer>(); for (int i; (i = at++) < (int) list.size();) { if (layers) texts[(size_t) i] = showLayers (*r, *list[(size_t) i]); else if (balance) texts[(size_t) i] = balanced (*r, *list[(size_t) i], textOf (*list[(size_t) i])); else if (! write.empty()) { texts[(size_t) i] = calibrate (*r, *list[(size_t) i], mains[(size_t) i]); } else { check (*r, *list[(size_t) i], res[(size_t) i], quick, clips); } } }); for (auto& t : th) t.join();

    if (layers) { for (const auto& t : texts) std::printf ("%s\n", t.c_str()); return 0; }
    if (! write.empty())
    {
        int moved = 0;
        for (size_t i = 0; i < list.size(); ++i) { const auto path = write + "/ConclavePresets" + kFile[list[i]->kind] + ".h"; std::ifstream f (path); std::string t ((std::istreambuf_iterator<char> (f)), {}); f.close(); if (balance) { const std::string was = textOf (*list[i]); const auto w = t.find (was); if (w == std::string::npos) ++bad; else if (texts[i] != was) { t.replace (w, was.size(), texts[i]); std::ofstream (path) << t; ++moved; } continue; } const auto q = t.find ("(" + list[i]->name + "\n"), m = q == std::string::npos ? q : t.find ("\nmain ", q); if (m == std::string::npos) { std::printf ("no main line found for %s\n", list[i]->name.c_str()); ++bad; continue; } const auto e = t.find ('\n', m + 1); const auto now = "\nmain " + texts[i]; if (t.substr (m, e - m) != now) { t.replace (m, e - m, now); std::ofstream (path) << t; ++moved; } if (mains[i] >= 19.5f || mains[i] < -40) std::printf ("%s: main %.1f, its layers need another level\n", list[i]->name.c_str(), mains[i]); }
        std::printf ("%d of %d presets rewritten\n", moved, (int) list.size()); return bad;
    }

    for (size_t i = 0; i < res.size(); ++i) for (size_t j = 0; j < i; ++j) { const float x = vary::alike (res[i].f, res[j].f); if (x > 0.72f) res[i].flag ("a near twin of " + res[j].name + str (" (%.2f)", x)); }
    if (verbose) std::printf ("%-18s %6s %6s %4s %5s %6s %4s %5s %5s %5s %5s  macros\n", "", "LUFS", "peak", "lim", "s", "Hz", "CPU", "ties", "low", "high", "soft");
    Result all; auto range = [&] (const char* what, auto get) { float lo = 1e9f, hi = -1e9f; for (const auto& r : res) { lo = std::min (lo, get (r)); hi = std::max (hi, get (r)); } std::printf ("  %s %.1f to %.1f", what, lo, hi); }; int missed = 0, used = 0;
    for (const auto& r : res)
    {
        if (verbose || ! r.flags.empty()) std::printf ("%-18s %6.1f %6.1f %4.1f %5.1f %6.0f %4.0f %5.1f %+5.0f %+5.0f %+5.0f %s%s%s\n", r.name.c_str(), r.lufs, r.peak, r.limited, r.length, r.centre, r.cpu, r.ties, r.low, r.high, r.soft, r.macros.c_str(), r.flags.empty() ? "" : "   << ", r.flags.c_str()); if ((verbose || ! r.flags.empty()) && ! r.more.empty()) std::printf ("      %s\n", r.more.c_str());
        bad += ! r.flags.empty(); used += r.numTies > 0; missed += r.ties >= 2.5f; for (auto [to, from] : { std::pair { &all.engines, &r.engines }, { &all.kinds, &r.kinds }, { &all.filters, &r.filters }, { &all.effects, &r.effects }, { &all.models, &r.models } }) to->insert (from->begin(), from->end());
    }
    if (! res.empty()) { range ("LUFS", [] (const Result& r) { return r.lufs; }); range ("peak", [] (const Result& r) { return r.peak; }); range ("limited", [] (const Result& r) { return r.limited; }); range ("seconds", [] (const Result& r) { return r.length; }); range ("Hz", [] (const Result& r) { return r.centre; }); range ("CPU", [] (const Result& r) { return r.cpu; }); std::printf ("\n"); }
    auto names_ = [] (const char* what, const std::set<std::string>& s) { std::printf ("  %s %d:", what, (int) s.size()); for (const auto& x : s) std::printf (" %s,", x.c_str()); std::printf ("\n"); }; if (verbose) { names_ ("engines", all.engines); names_ ("ties", all.kinds); names_ ("filters", all.filters); names_ ("effects", all.effects); names_ ("models", all.models); } else std::printf ("  engines %d, kinds of tie %d, filters %d, effects %d, models %d\n", (int) all.engines.size(), (int) all.kinds.size(), (int) all.filters.size(), (int) all.effects.size(), (int) all.models.size());
    { int hot = 0; for (const auto& r : res) hot += r.limited > 0.05f; if (hot > 0) std::printf ("  %d reach the limiter: measured with a Ceiling of %.1f dB, in the plugin they peak at the user's Ceiling\n", hot, (double) kTestCeiling); }
    std::printf ("  ties in %d, missed without them in %d;  %d presets played, %d with a flag;  in the list:", used, missed, (int) res.size(), bad); for (int k = 0; k < factory::kKinds; ++k) if (per[(size_t) k] > 0) std::printf (" %s %d", factory::kKind[k], per[(size_t) k]); std::printf ("\n");
    if (! quick && ! res.empty()) { std::string same; int k = 0; for (const auto& r : res) if (r.repeat < 1) { ++k; same += " " + r.name + ","; } std::printf (" "); range ("repeat", [] (const Result& r) { return r.repeat; }); range ("above 10 kHz", [] (const Result& r) { return r.top; }); std::printf ("  the same twice: %d%s\n", k, k < 12 ? same.c_str() : ""); }
    if (! sheet.empty() && ! res.empty())
    {
        const int cw = 160, ch = 122, across = 6, down = ((int) res.size() + across - 1) / across, W = across * cw, H = down * ch; std::vector<std::uint8_t> im ((size_t) (W * H), 20);
        for (size_t i = 0; i < res.size(); ++i) { const auto& p = res[i].small; const int x0 = (int) (i % across) * cw + 4, y0 = (int) (i / across) * ch + 14; float top = -120; for (float x : p.db) top = std::max (top, x); for (int t = 0; t < std::min (150, p.columns); ++t) for (int y = 0; y < 96; ++y) im[(size_t) ((y0 + 95 - y) * W + x0 + t)] = (std::uint8_t) (255 * std::max (0.0f, std::min (1.0f, 1 + (p.db[(size_t) (t * 48 + y / 2)] - top) / 60))); const auto label = res[i].name + " " + str ("%.1f", res[i].length); int x = x0; for (char c : label) { const auto g = glyph (c); if (c == '.') im[(size_t) ((y0 - 4) * W + x)] = 255; for (int b = 0; b < 15; ++b) if (g >> (14 - b) & 1) for (int k = 0; k < 4; ++k) { const int px = x + 2 * (b % 3) + (k & 1), py = y0 - 12 + 2 * (b / 3) + (k >> 1); if (px < W) im[(size_t) (py * W + px)] = 230; } x += 7; } }
        png (sheet, W, H, im);
    }
    return bad;
}
