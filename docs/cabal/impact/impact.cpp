// Cabal "Impact", sound prototype (offline, no window): Crack, Body and Debris are played by Cabal's own engines and effects,
// Boom and the output stage are new. All parts start on the same sample. See README.md here.
//   impact <out folder>
#include "CabalVary.h"
#include "CabalPresets.h"
#include <cstdio>
#include <string>
using namespace cnc;
using Stereo = std::array<std::vector<float>, 2>;
constexpr double kSr = 48000;

static Stereo part (vary::Renderer& r, const std::string& body, double secs)
{
    const std::string text = "Part\nx\nx\nmain 0\n" + body;
    factory::Preset p; factory::Reader (p, 0, text.c_str());
    for (const auto& e : p.errors) if (e.find ("macros") == std::string::npos) std::printf ("  preset error: %s\n", e.c_str());
    vary::Sound s = vary::plain(); for (int i = 0; i < kNumParams; ++i) s.host[(size_t) i] = p.host[(size_t) i]; s.st = p.st;
    s.st.set (glob (uSubFilter), 0); s.st.set (glob (uMonoLow), 0);
    auto sc = vary::Score::notes ({ 60 }, secs, 110, 14); vary::Clip c; vary::Setup u; u.sr = kSr;
    r.render (s, sc, u, c);
    Stereo out { c.ch[0], c.ch[1] };
    float pk = 1e-9f; for (auto& ch : out) for (float v : ch) pk = std::max (pk, std::fabs (v));
    size_t at = 0; while (at < out[0].size() && std::fabs (out[0][at]) < 0.02f * pk && std::fabs (out[1][at]) < 0.02f * pk) ++at;   // lock to the hit
    for (auto& ch : out) { ch.erase (ch.begin(), ch.begin() + (long) std::min (at, ch.size())); for (float& v : ch) v /= pk; }
    return out;
}

struct Boom { double from, to, glide, hold, decay, swell, harm; };      // Hz, Hz, s, s, s (to -60 dB), s, 0..1
static std::vector<float> boom (const Boom& b, size_t n)
{
    std::vector<float> x (n); double ph = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = i / kSr, f = b.to + (b.from - b.to) * std::exp (-t / b.glide);
        ph += f / kSr;
        const double env = std::min (1.0, t / 0.002) * (0.6 + 0.4 * std::min (1.0, t / b.swell)) * (t < b.hold ? 1.0 : std::pow (10.0, -3.0 * (t - b.hold) / b.decay));
        const double s = std::sin (6.283185307 * ph);
        x[i] = (float) (env * std::tanh ((1.0 + 2.5 * b.harm) * s + 0.35 * b.harm * s * s) / std::tanh (1.0 + 2.5 * b.harm));   // harmonics, so a small speaker still hears it
    }
    return x;
}

struct Hit { const char* name; std::string crack, body, debris; Boom b; float crackDb, bodyDb, debrisDb, boomDb, drive, secs; };

struct Biq { double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
    static Biq make (bool high, double f, double q = 0.7071) { const double w = 6.283185307 * f / kSr, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
        if (high) return { (1 + c) / 2 / a0, -(1 + c) / a0, (1 + c) / 2 / a0, -2 * c / a0, (1 - al) / a0 };
        return { (1 - c) / 2 / a0, (1 - c) / a0, (1 - c) / 2 / a0, -2 * c / a0, (1 - al) / a0 }; }
    float run (float x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return (float) y; } };

static Stereo make (vary::Renderer& r, const Hit& h)
{
    const size_t n = (size_t) (h.secs * kSr);
    auto crack = part (r, h.crack, h.secs), body = part (r, h.body, h.secs), deb = part (r, h.debris, h.secs);
    const auto low = boom (h.b, n);
    auto g = [] (float db) { return std::pow (10.0f, db / 20); };
    Stereo out; for (auto& c : out) c.assign (n, 0);
    for (int c = 0; c < 2; ++c)
    {
        auto hpC = Biq::make (true, 500), hpB = Biq::make (true, 55), hpD = Biq::make (true, 250), dc = Biq::make (true, 16);
        for (size_t i = 0; i < n; ++i)
        {
            auto at = [&] (const Stereo& s) { return i < s[(size_t) c].size() ? s[(size_t) c][i] : 0.0f; };
            const float t = (float) (i / kSr);
            float mid = 1.4f * g (h.crackDb) * hpC.run (at (crack)) + g (h.bodyDb) * hpB.run (at (body)) + g (h.debrisDb) * hpD.run (at (deb));
            const float snap = 1.0f + 1.2f * std::exp (-t / 0.012f);                              // the first 12 ms lifted
            mid = std::tanh (mid * snap * h.drive) / std::tanh (h.drive);                          // the parts are glued by one stage
            out[(size_t) c][i] = dc.run (mid + g (h.boomDb) * low[i]);
        }
    }
    // upward density: a slow follower lifts what dies away, so the weight stays
    std::vector<float> mag (n); for (size_t i = 0; i < n; ++i) mag[i] = std::max (std::fabs (out[0][i]), std::fabs (out[1][i]));
    float pk = 1e-9f; for (float v : mag) pk = std::max (pk, v);
    const size_t ahead = (size_t) (0.02 * kSr);
    double env = 0; for (size_t i = 0; i < ahead && i < n; ++i) env = std::max (env, (double) mag[i] / pk);                // it looks ahead: the hit is not lifted before it is there
    std::vector<float> gain (n);
    for (size_t i = 0; i < n; ++i) { const double v = mag[std::min (n - 1, i + ahead / 2)] / pk; env += (v - env) * (v > env ? 0.008 : 0.00006); gain[i] = (float) std::min (3.5, std::pow (std::max (env, 0.05) / 0.5, -0.5)); }
    pk = 1e-9f; for (int c = 0; c < 2; ++c) for (size_t i = 0; i < n; ++i) { out[(size_t) c][i] *= gain[i]; pk = std::max (pk, std::fabs (out[(size_t) c][i])); }

    // a look-ahead limiter, driven until the loudest 0.4 s reads -7 dB, ceiling -1 dB
    const size_t la = (size_t) (0.004 * kSr); const float ceil = 0.891f; Stereo done; float drive = 1.0f;
    for (int go = 0; go < 6; ++go)
    {
        done = out; std::vector<float> need (n, 1.0f);
        for (size_t i = 0; i < n; ++i) { const float a = drive / pk * std::max (std::fabs (out[0][i]), std::fabs (out[1][i])); if (a > ceil) need[i] = ceil / a; }
        std::vector<float> held (n, 1.0f); for (size_t i = 0; i < n; ++i) if (need[i] < 1.0f) for (size_t k = i >= la ? i - la : 0; k <= i; ++k) held[k] = std::min (held[k], need[i]);
        float now = 1.0f; for (size_t i = 0; i < n; ++i) { now = held[i] < now ? now + (held[i] - now) * 0.03f : now + (held[i] - now) * 0.00025f; for (auto c : { 0, 1 }) done[(size_t) c][i] = std::max (-ceil, std::min (ceil, out[(size_t) c][i] * drive / pk * now)); }
        double loud = 0; const size_t w = (size_t) (0.4 * kSr); for (size_t i = 0; i + w <= n; i += w / 8) { double e = 0; for (size_t k = i; k < i + w; ++k) { const double m = 0.5 * (done[0][k] + done[1][k]); e += m * m; } loud = std::max (loud, e / (double) w); }
        const double db = 10 * std::log10 (loud + 1e-12); if (std::fabs (db + 7.0) < 0.3) break; drive *= (float) std::pow (10.0, std::min (6.0, -7.0 - db) / 20);
    }
    for (auto& c : done) for (size_t i = 0; i < n; ++i) if (n - i < (size_t) (0.15 * kSr)) c[i] *= (float) (n - i) / (float) (0.15 * kSr);
    std::printf ("  driven %.1f dB into the limiter\n", 20 * std::log10 (drive));
    return done;
}

static void wav (const std::string& path, const Stereo& s)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return; const std::uint32_t n = (std::uint32_t) s[0].size(), b = n * 6;
    auto u4 = [&] (std::uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto u2 = [&] (std::uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u4 (36 + b); std::fwrite ("WAVEfmt ", 1, 8, f); u4 (16); u2 (1); u2 (2); u4 (48000); u4 (48000 * 6); u2 (6); u2 (24); std::fwrite ("data", 1, 4, f); u4 (b);
    for (std::uint32_t i = 0; i < n; ++i) for (int c = 0; c < 2; ++c) { const int v = (int) std::lrint (std::max (-1.0f, std::min (1.0f, s[(size_t) c][i])) * 8388607); std::fwrite (&v, 3, 1, f); }
    std::fclose (f);
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    auto L = [] (const char* engine, const char* fx = "") { return std::string ("layer P: ") + engine + ", level 0, amp 0.001 4 0 0.6, to effects\n" + fx + "set Voices 1\n"; };
    const std::vector<Hit> hits {
        { "1_Stone_Slam", L ("Iron / Plate / Stone / Hammer, Hardness 75, Contact 0.6, Decay 0.6, Damping 60, Noise 70"),
          L ("Legion / Scrap metal, Object 10, Hardness 40, Damping 85, Strike 85, Spread 70, octave -2", "fx Reverb: Cave, size 45, decay 2.2, mix 28\n"),
          L ("Legion / Shakers, Object 75, Shake 60, Decay 80, octave -1", "fx Reverb: Room, size 30, decay 1.0, mix 20\n"),
          { 110, 31, 0.07, 0.56, 2.85, 0.12, 0.45 }, -5, -3, -14, -5, 2.2f, 3.4f },
        { "2_Metal_Crush", L ("Iron / Plate / Steel / Hammer, Hardness 90, Contact 0.3, Decay 1.4, Noise 55, octave -1", "fx Drive: Hard clip, amount 6, mix 70\n"),
          L ("Iron / Plate / Armour / Hammer, Hardness 55, Contact 1.5, Decay 3, octave -2", "fx Drive: Tube, amount 7, mix 80\nfx Reverb: Plate, size 30, decay 1.8, mix 24\n"),
          L ("Legion / Sparks, Scatter 40, Density 26, Filter 70, octave 1"),
          { 95, 38, 0.06, 0.40, 2.40, 0.1, 0.6 }, -3, -2, -17, -6, 2.6f, 3.2f },
        { "3_Timber_Break", L ("Iron / Bar / Wood / Stick, Hardness 95, Contact 0.3, Decay 0.5, Noise 60"),
          L ("Iron / Plate / Wood / Hammer, Hardness 60, Contact 1.6, Decay 2.5, Noise 40, octave -1", "fx Drive: Tape, amount 6, mix 70\nfx Reverb: Room, size 30, decay 1.1, mix 18\n"),
          L ("Legion / Shakers, Object 30, Shake 75, Decay 55"),
          { 130, 42, 0.05, 0.29, 1.65, 0.08, 0.55 }, -2, -1, -13, -8, 2.4f, 2.7f },
        { "4_Deep_Drop", L ("Legion / Sparks, Scatter 20, Density 60, Filter 45"),
          L ("Legion / Bass drum, Attack 45, Brightness 30, Decay 70, Strike 90, octave -2", "fx Drive: Transformer, amount 6, mix 80\nfx Reverb: Hall, size 60, decay 3, mix 30\n"),
          L ("Legion / Tuned noise, Filter 30, Clock 40, Resonance 40, octave -2", "fx Reverb: Cave, size 60, decay 4, mix 45\n"),
          { 70, 22, 0.35, 1.12, 3.90, 0.25, 0.3 }, -16, -5, -14, -3, 1.8f, 4.2f },
        { "5_Giant_Stomp", L ("Iron / Drum / Skin / Mallet, Hardness 60, Contact 1.0, Decay 0.6, Noise 40"),
          L ("Iron / Drum / Skin / Hammer, Hardness 50, Contact 2.0, Decay 1.8, octave -2", "fx Drive: Tube, amount 5, mix 70\nfx Reverb: Hall, size 35, decay 1.6, mix 22\n"),
          L ("Legion / Shakers, Object 70, Shake 50, Decay 70, octave -2"),
          { 90, 36, 0.09, 0.48, 2.25, 0.15, 0.7 }, -7, 0, -16, -5, 2.8f, 3.1f },
        { "6_War_Blast", L ("Legion / Snare drum, Decay 35", "fx Drive: Hard clip, amount 9, mix 90\n"),
          std::string ("layer P: Noise / Colours, level 0, amp 0.001 1.6 0 0.5, to effects\nset Voices 1\n") + ("fx Drive: Fuzz, amount 9, mix 80\nfx Reverb: Cave, size 55, decay 2.2, mix 28\n"),
          L ("Legion / Falling grains, Scatter 90, Grains 90, Direction 40, High cut 3500, octave -1", "fx Reverb: Cave, size 50, decay 2.5, mix 30\n"),
          { 80, 27, 0.18, 0.88, 3.30, 0.18, 0.8 }, -4, -4, -11, -5, 3.0f, 3.8f },
    };
    auto r = std::make_unique<vary::Renderer>(); Stereo all;
    for (const auto& h : hits)
    {
        std::printf ("%s\n", h.name); const auto x = make (*r, h); wav (dir + "/" + h.name + ".wav", x);
        for (int c = 0; c < 2; ++c) { all[(size_t) c].insert (all[(size_t) c].end(), x[(size_t) c].begin(), x[(size_t) c].end()); all[(size_t) c].insert (all[(size_t) c].end(), 24000, 0.0f); }
    }
    wav (dir + "/Impact_all.wav", all);
}
