#pragma once
// Cabal Impact: one hit made of four parts, Crack, Body, Boom and Debris, each played by one of the suite's own instrument engines
// (Testudo, Caltrop, Palisade, Springald, Deadfall) and mixed here. Plain C++ (no JUCE). A hit is rendered whole, then played back.
// The chain is that of docs/cabal/impact/borrowed.py, which the sounds were first tried with.
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>
#include "TestudoRender.h"
#include "CaltropRender.h"
#include "PalisadeRender.h"
#include "SpringaldRender.h"
#include "DeadfallRender.h"

namespace cnc::impact
{
    enum Part { pCrack, pBody, pBoom, pDebris, kParts };
    inline const char* const kPartName[kParts] = { "Crack", "Body", "Boom", "Debris" };
    inline const char* const kPartJob[kParts] = { "The first instant", "What was struck", "The weight under it", "What falls after" };
    inline const char* const kKnobName[kParts] = { "Edge", "Ring", "Depth", "Amount" };

    // ---------- the sources: one instrument preset each
    enum Engine { eTestudo, eCaltrop, ePalisade, eStones, eSpringald, eDeadfall };
    struct Source { const char* name; int engine; const char* preset; };
    inline const std::vector<Source>& sources (int part)
    {
        static const std::vector<Source> s[kParts] = {
            { { "Testudo \xc2\xb7 roof clap", eTestudo, "Roof clap" }, { "Testudo \xc2\xb7 shield clap", eTestudo, "Shield clap" }, { "Testudo \xc2\xb7 tight clap", eTestudo, "Tight clap" },
              { "Testudo \xc2\xb7 whole legion", eTestudo, "Whole legion" }, { "Testudo \xc2\xb7 finger bones", eTestudo, "Finger bones" }, { "Caltrop \xc2\xb7 six irons", eCaltrop, "Six irons" },
              { "Palisade \xc2\xb7 dry sticks", ePalisade, "Dry sticks" } },
            { { "Springald \xc2\xb7 saw pit", eSpringald, "Saw pit" }, { "Springald \xc2\xb7 broken stairs", eSpringald, "Broken stairs" }, { "Springald \xc2\xb7 ripping chain", eSpringald, "Ripping chain" },
              { "Springald \xc2\xb7 torn sail", eSpringald, "Torn sail" }, { "Palisade \xc2\xb7 forge row", ePalisade, "Forge row" }, { "Deadfall \xc2\xb7 drowned bell", eDeadfall, "Drowned bell" },
              { "Testudo \xc2\xb7 whole legion", eTestudo, "Whole legion" } },
            { { "Deadfall \xc2\xb7 let it fall", eDeadfall, "Let it fall" }, { "Deadfall \xc2\xb7 switchyard", eDeadfall, "Switchyard" }, { "Deadfall \xc2\xb7 torn in two", eDeadfall, "Torn in two" },
              { "Deadfall \xc2\xb7 the gate falls", eDeadfall, "The gate falls" }, { "Deadfall \xc2\xb7 fault line", eDeadfall, "Fault line" }, { "Deadfall \xc2\xb7 drowned bell", eDeadfall, "Drowned bell" } },
            { { "Palisade \xc2\xb7 marble stairs", eStones, "Marble stairs" }, { "Palisade \xc2\xb7 rust chimes", eStones, "Rust chimes" }, { "Palisade \xc2\xb7 forge stones", eStones, "Forge row" },
              { "Palisade \xc2\xb7 dry sticks", eStones, "Dry sticks" }, { "Palisade \xc2\xb7 zap yard", eStones, "Zap yard" }, { "Caltrop \xc2\xb7 six irons", eCaltrop, "Six irons" } } };
        return s[std::clamp (part, 0, kParts - 1)];
    }
    inline int sourceNamed (int part, const char* name) { const auto& s = sources (part); for (size_t i = 0; i < s.size(); ++i) if (std::string (s[i].name) == name) return (int) i; return 0; }

    // ---------- the hits: what each part plays, how far it is pitched, how loud; the length and the room
    struct PresetPart { const char* source; float semi, db; };
    struct Preset { const char* name; std::uint32_t seed; float secs; PresetPart part[kParts]; float roomSecs, roomDb; };
    inline const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p = {
            { "Stone Slam",   1, 3.4f, { { "Testudo \xc2\xb7 roof clap", -2, -4 },   { "Springald \xc2\xb7 saw pit", -5, -2 },       { "Deadfall \xc2\xb7 let it fall", 0, 0 },    { "Palisade \xc2\xb7 marble stairs", -3, -12 } },  1.6f, -20 },
            { "Metal Crush",  2, 3.2f, { { "Caltrop \xc2\xb7 six irons", -7, -5 },   { "Palisade \xc2\xb7 forge row", -12, -1 },     { "Deadfall \xc2\xb7 switchyard", 0, -1 },    { "Palisade \xc2\xb7 rust chimes", -5, -13 } },    1.9f, -19 },
            { "Timber Break", 3, 2.6f, { { "Palisade \xc2\xb7 dry sticks", -3, -1 }, { "Springald \xc2\xb7 broken stairs", -4, -1 }, { "Deadfall \xc2\xb7 torn in two", 0, -4 },   { "Palisade \xc2\xb7 dry sticks", -5, -9 } },      0.9f, -21 },
            { "Deep Drop",    4, 4.6f, { { "Testudo \xc2\xb7 shield clap", -7, -8 }, { "Deadfall \xc2\xb7 drowned bell", -5, -5 },   { "Deadfall \xc2\xb7 the gate falls", -3, 0 }, { "Palisade \xc2\xb7 marble stairs", -10, -17 } }, 3.4f, -15 },
            { "Giant Stomp",  5, 3.2f, { { "Testudo \xc2\xb7 whole legion", -9, -5 }, { "Springald \xc2\xb7 ripping chain", -7, -3 }, { "Deadfall \xc2\xb7 fault line", -2, 0 },    { "Palisade \xc2\xb7 forge stones", -9, -14 } },   1.5f, -20 },
            { "War Blast",    6, 4.0f, { { "Testudo \xc2\xb7 tight clap", -4, -3 },  { "Springald \xc2\xb7 torn sail", -12, 0 },     { "Deadfall \xc2\xb7 let it fall", -5, -1 },  { "Palisade \xc2\xb7 dry sticks", -12, -10 } },    2.8f, -13 } };
        return p;
    }

    // ---------- what the window sets. Every amount is 0..1 with 0.5 as the preset made it
    struct PartSet { int source = 0; float knob = 0.5f, level = 0.5f; bool mute = false, solo = false; };
    enum Big { bSize, bHardness, bWeight, bBrutality, bScatter, bTail, kBig };
    inline const char* const kBigName[kBig] = { "Size", "Hardness", "Weight", "Brutality", "Scatter", "Tail" };
    struct Settings
    {
        int preset = 0; std::array<PartSet, kParts> part; std::array<float, kBig> big { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f }; float distance = 1.0f;      // metres, 1..50
        void load (int i)
        {
            preset = std::clamp (i, 0, (int) presets().size() - 1); const auto& p = presets()[(size_t) preset];
            for (int q = 0; q < kParts; ++q) part[(size_t) q] = { sourceNamed (q, p.part[q].source) };
            big.fill (0.5f); distance = 1.0f;
        }
        Settings() { load (0); }
    };

    constexpr int kBins = 600;
    struct Hit
    {
        std::vector<float> audio;                        // interleaved stereo
        double sr = 48000.0; float peakDb = -120.0f, loudDb = -120.0f;
        std::array<std::array<float, kBins>, kParts> shape {};     // each part's peaks over the length, to draw
        int frames() const { return (int) audio.size() / 2; }
        double seconds() const { return frames() / sr; }
    };

    namespace dsp
    {
        using Wave = std::vector<float>;                 // interleaved stereo
        inline void filter (Wave& x, double sr, double f, bool high)      // second order Butterworth
        {
            const double w = 2.0 * 3.14159265358979 * std::min (f, sr * 0.45) / sr, c = std::cos (w), a = std::sin (w) / std::sqrt (2.0), a0 = 1 + a;
            const double b1 = (high ? -(1 + c) : (1 - c)) / a0, b0 = std::abs (b1) * 0.5, a1 = -2 * c / a0, a2 = (1 - a) / a0;
            for (int ch = 0; ch < 2; ++ch) { double z1 = 0, z2 = 0; for (size_t i = (size_t) ch; i < x.size(); i += 2) { const double in = x[i], y = b0 * in + z1; z1 = b1 * in - a1 * y + z2; z2 = b0 * in - a2 * y; x[i] = (float) y; } }
        }
        inline float peak (const Wave& x) { float p = 0; for (float v : x) p = std::max (p, std::abs (v)); return p; }
        inline Wave pitched (const Wave& x, double semi)      // tape style: down is longer and bigger
        {
            const double r = std::pow (2.0, semi / 12.0); const int n = (int) x.size() / 2, m = (int) (n / r);
            if (std::abs (semi) < 0.001 || n < 4) return x;
            Wave y ((size_t) m * 2);
            for (int i = 0; i < m; ++i)
            {
                const double at = i * r; const int k = (int) at; const float t = (float) (at - k);
                for (int c = 0; c < 2; ++c)
                {
                    const auto s = [&] (int j) { return x[(size_t) (std::clamp (j, 0, n - 1) * 2 + c)]; };
                    const float a = s (k - 1), b = s (k), d = s (k + 1), e = s (k + 2);
                    y[(size_t) (i * 2 + c)] = b + 0.5f * t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a)));
                }
            }
            return y;
        }
        inline void die (Wave& x, double sr, double t60, double hold)      // a hit dies away; some presets drone on
        {
            const size_t h = (size_t) (hold * sr); const float k = (float) std::exp (-6.9 / (t60 * sr)); float g = 1;
            for (size_t i = h; i < x.size() / 2; ++i) { x[i * 2] *= g; x[i * 2 + 1] *= g; g *= k; }
        }
        inline void land (Wave& x)      // a falling weight starts where it lands, not where it is let go
        {
            const int n = (int) x.size() / 2, w = 960; std::vector<double> e;
            for (int i = 0; i + w < n; i += 240) { double s = 0; for (int k = i * 2; k < (i + w) * 2; ++k) s += (double) x[(size_t) k] * x[(size_t) k]; e.push_back (s); }
            if (e.empty()) return;
            const double top = *std::max_element (e.begin(), e.end()) * 0.36;      // 0.6 of the loudest, as a power
            size_t i = 0; while (i < e.size() && e[i] <= top) ++i;
            const int from = std::max (0, (int) i * 240 - 240);
            x.erase (x.begin(), x.begin() + from * 2);
        }
        inline void add (Wave& bus, const Wave& x, float db, int at = 0, float pan = 0)
        {
            const float g = std::pow (10.0f, db / 20.0f), l = g * (1 - std::max (0.0f, pan)), r = g * (1 + std::min (0.0f, pan));
            for (size_t i = 0; i + 1 < x.size() && (size_t) at * 2 + i + 1 < bus.size(); i += 2) { bus[(size_t) at * 2 + i] += x[i] * l; bus[(size_t) at * 2 + i + 1] += x[i + 1] * r; }
        }
        inline void fft (std::vector<std::complex<float>>& a, bool back)
        {
            const size_t n = a.size();
            for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
            for (size_t len = 2; len <= n; len <<= 1)
            {
                const double ang = (back ? 2 : -2) * 3.14159265358979 / (double) len; std::vector<std::complex<float>> w (len / 2);
                for (size_t k = 0; k < len / 2; ++k) w[k] = { (float) std::cos (ang * (double) k), (float) std::sin (ang * (double) k) };
                for (size_t i = 0; i < n; i += len) for (size_t k = 0; k < len / 2; ++k) { const auto u = a[i + k], v = a[i + k + len / 2] * w[k]; a[i + k] = u + v; a[i + k + len / 2] = u - v; }
            }
        }
        inline void convolve (Wave& x, const Wave& ir)      // each side by its own side of ir; x keeps its length
        {
            const size_t n = x.size() / 2, m = ir.size() / 2; size_t size = 1; while (size < n + m) size <<= 1;
            for (size_t c = 0; c < 2; ++c)
            {
                std::vector<std::complex<float>> a (size), b (size);
                for (size_t i = 0; i < n; ++i) a[i] = x[i * 2 + c];
                for (size_t i = 0; i < m; ++i) b[i] = ir[i * 2 + c];
                fft (a, false); fft (b, false); for (size_t i = 0; i < size; ++i) a[i] *= b[i]; fft (a, true);
                for (size_t i = 0; i < n; ++i) x[i * 2 + c] = a[i].real() / (float) size;
            }
        }
        struct Rand { std::uint32_t s; float operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s / 4294967296.0); } };
    }

    // ---------- the instruments' hits, rendered once and kept. One thread at a time
    class Maker
    {
    public:
        std::shared_ptr<const Hit> make (const Settings& s, double sr, int take = 0)
        {
            using namespace dsp;
            const auto& p = presets()[(size_t) std::clamp (s.preset, 0, (int) presets().size() - 1)];
            const float size = s.big[bSize] - 0.5f, hard = s.big[bHardness] - 0.5f, weight = s.big[bWeight] - 0.5f, brute = s.big[bBrutality] - 0.5f, scat = s.big[bScatter], tail = s.big[bTail] - 0.5f;
            const double longer = std::pow (2.0, tail * 2.0), secs = p.secs * longer * std::pow (2.0, size), far = std::log (std::max (1.0f, s.distance)) / std::log (50.0);
            const int n = (int) (secs * sr); const size_t len = (size_t) n * 2;
            bool anySolo = false; for (const auto& q : s.part) anySolo = anySolo || q.solo;

            std::array<Wave, kParts> bus; for (auto& b : bus) b.assign (len, 0.0f);
            Rand rnd { p.seed * 2654435761u + (std::uint32_t) take * 40503u + 1u };
            for (int q = 0; q < kParts; ++q)
            {
                const auto& set = s.part[(size_t) q]; const auto& pp = p.part[q];
                if (set.mute || (anySolo && ! set.solo)) continue;
                const auto& src = sources (q)[(size_t) std::clamp (set.source, 0, (int) sources (q).size() - 1)];
                const float knob = set.knob - 0.5f;
                float db = pp.db + (set.level - 0.5f) * 24.0f, semi = pp.semi - size * 12.0f;
                if (q == pCrack) db += hard * 16.0f;
                if (q == pBoom) { db += weight * 20.0f; semi -= knob * 14.0f; }
                Wave x = pitched (*raw (src, sr, take), semi);
                if (q == pCrack) { die (x, sr, 0.5, 0.04); filter (x, sr, 300.0 * std::pow (2.0, knob * 4.0), true); add (bus[pCrack], x, db); }
                if (q == pBody)
                {
                    die (x, sr, 0.75 * secs * std::pow (2.0, knob * 3.0), 0.04);
                    Wave wide = x; filter (x, sr, 50, true); add (bus[pBody], x, db);
                    filter (wide, sr, 90, true); add (bus[pBody], wide, db - 9, (int) (0.011 * sr), 0.5f); add (bus[pBody], wide, db - 10, (int) (0.017 * sr), -0.5f);
                }
                if (q == pBoom) { land (x); die (x, sr, 0.85 * secs, 0.12); filter (x, sr, 2500, false); add (bus[pBoom], x, db); }
                if (q == pDebris)
                {
                    die (x, sr, 0.9 * secs, 0.2); filter (x, sr, 200, true);
                    const int falls = (int) std::lround (set.knob * 10.0f);
                    for (int k = 0; k < falls; ++k)
                    {
                        const double at = 0.05 + (0.052 + 0.156 * scat) * k + rnd() * 0.16 * scat;
                        add (bus[pDebris], x, db - 2.0f * (float) k, (int) (at * sr), (rnd() * 2 - 1) * 1.6f * scat);
                    }
                }
            }

            auto hit = std::make_shared<Hit>(); hit->sr = sr;
            Wave mix (len, 0.0f), send (len, 0.0f);
            for (int q = 0; q < kParts; ++q) for (size_t i = 0; i < len; ++i) mix[i] += bus[(size_t) q][i];
            for (size_t i = 0; i < len; ++i) send[i] = mix[i] - bus[pBoom][i];
            filter (send, sr, 150, true); for (size_t i = 0; i < len; ++i) send[i] += 0.25f * bus[pBoom][i];
            const float dryPeak = peak (mix);
            if (dryPeak > 1.0e-6f)
            {
                const double rs = p.roomSecs * longer; const int m = (int) (rs * sr);
                Rand nr { p.seed * 7919u + 3u }; Wave ir ((size_t) m * 2);
                for (int i = 0; i < m; ++i) { const float e = (float) std::exp (-6.9 * i / (double) m); for (int c = 0; c < 2; ++c) ir[(size_t) (i * 2 + c)] = (nr() * 2 - 1) * 1.7f * e; }
                filter (ir, sr, 5000, false); filter (ir, sr, 120, true);
                std::fill (ir.begin(), ir.begin() + std::min (ir.size(), (size_t) (0.012 * sr) * 2), 0.0f);
                for (const auto& tap : { std::pair<double, float> { 0.013, 0.5f }, { 0.021, 0.4f }, { 0.034, 0.32f } }) { const size_t at = (size_t) (tap.first * sr) * 2; if (at + 1 < ir.size()) { ir[at] += tap.second * 6; ir[at + 1] += tap.second * 6; } }
                convolve (send, ir);
                const float wet = std::pow (10.0f, (p.roomDb + tail * 12.0f + (float) far * 14.0f) / 20.0f) * dryPeak / (peak (send) + 1.0e-9f);
                if (far > 0) filter (mix, sr, 18000.0 / (1.0 + (s.distance - 1.0) * 0.25), false);
                for (size_t i = 0; i < len; ++i) mix[i] = mix[i] * (1.0f - 0.6f * (float) far) + send[i] * wet;
                filter (mix, sr, 18, true);
                master (mix, sr, brute);
            }
            const int fade = std::min (n, (int) (0.25 * sr));
            for (int i = 0; i < fade; ++i) { const float g = (float) (fade - 1 - i) / (float) fade; mix[(size_t) ((n - fade + i) * 2)] *= g; mix[(size_t) ((n - fade + i) * 2 + 1)] *= g; }
            for (int q = 0; q < kParts; ++q)
                for (int b = 0; b < kBins; ++b)
                {
                    float top = 0; for (size_t i = len * (size_t) b / kBins; i < len * (size_t) (b + 1) / kBins; ++i) top = std::max (top, std::abs (bus[(size_t) q][i]));
                    hit->shape[(size_t) q][(size_t) b] = dryPeak > 1.0e-6f ? std::min (1.0f, top / dryPeak) : 0.0f;
                }
            hit->peakDb = 20.0f * std::log10 (peak (mix) + 1.0e-6f); hit->loudDb = loudness (mix, sr); hit->audio = std::move (mix);
            return hit;
        }

    private:
        static float loudness (const dsp::Wave& x, double sr)      // the loudest 0.4 s, as RMS of the two sides together
        {
            const int n = (int) x.size() / 2, w = (int) (0.4 * sr), hop = (int) (0.05 * sr); double best = 0;
            for (int i = 0; i == 0 || i + w < n; i += hop) { double s = 0; const int e = std::min (n, i + w); for (int k = i; k < e; ++k) { const double m = 0.5 * (x[(size_t) (k * 2)] + x[(size_t) (k * 2 + 1)]); s += m * m; } best = std::max (best, s / std::max (1, w)); }
            return (float) (10.0 * std::log10 (best + 1.0e-12));
        }
        static void master (dsp::Wave& x, double sr, float brute)      // saturation, then a look-ahead limiter to -1 dB
        {
            const float pk = dsp::peak (x); if (pk <= 1.0e-6f) return;
            const float k = 1.3f * std::pow (2.0f, brute * 4.0f), norm = std::tanh (k);
            for (auto& v : x) v = std::tanh (k * v / pk) / norm;
            const int n = (int) x.size() / 2, hold = (int) (0.02 * sr), smooth = (int) (0.01 * sr); const float ceil = 0.891f;
            dsp::Wave y; const float want = -10.0f + brute * 6.0f;
            std::vector<float> need ((size_t) n), low ((size_t) n), stack; std::vector<int> q ((size_t) n);
            for (float drive = 1.0f; drive <= 2.01f; drive += 0.1f)
            {
                y = x;
                for (int i = 0; i < n; ++i) need[(size_t) i] = std::min (1.0f, ceil / (std::max (std::abs (x[(size_t) (i * 2)]), std::abs (x[(size_t) (i * 2 + 1)])) * drive + 1.0e-9f));
                int head = 0, back = 0;      // the least of need over `hold` samples around each one
                for (int i = 0, j = 0; i < n; ++i)
                {
                    for (; j < n && j <= i + hold / 2; ++j) { while (back > head && need[(size_t) q[(size_t) (back - 1)]] >= need[(size_t) j]) --back; q[(size_t) back++] = j; }
                    while (q[(size_t) head] < i - hold / 2) ++head;
                    low[(size_t) i] = need[(size_t) q[(size_t) head]];
                }
                double sum = 0; int from = 0, to = 0;
                for (int i = 0; i < n; ++i)
                {
                    for (; to < n && to <= i + smooth / 2; ++to) sum += low[(size_t) to];
                    for (; from < i - smooth / 2; ++from) sum -= low[(size_t) from];
                    const float g = (float) (sum / (to - from)) * drive;
                    for (int c = 0; c < 2; ++c) y[(size_t) (i * 2 + c)] = std::clamp (x[(size_t) (i * 2 + c)] * g, -ceil, ceil);
                }
                if (loudness (y, sr) > want) break;
            }
            x = std::move (y);
        }

        std::shared_ptr<const dsp::Wave> raw (const Source& src, double sr, int take)      // trimmed to its onset, peak 1
        {
            const auto key = std::make_tuple (src.engine, std::string (src.preset), (int) sr, take);
            if (auto it = kept.find (key); it != kept.end()) return it->second;
            auto x = std::make_shared<dsp::Wave> (render (src, sr, take));
            const float pk = dsp::peak (*x);
            if (pk > 1.0e-6f)
            {
                size_t on = 0; while (on + 1 < x->size() && std::abs ((*x)[on]) <= 0.03f * pk && std::abs ((*x)[on + 1]) <= 0.03f * pk) on += 2;
                x->erase (x->begin(), x->begin() + (long) on); for (auto& v : *x) v /= pk;
            }
            if (kept.size() > 20) kept.clear();
            kept[key] = x; return x;
        }
        template <class List> static int presetNamed (const List& l, const char* name) { for (size_t i = 0; i < l.size(); ++i) if (std::string (l[i].name) == name) return (int) i; return 0; }
        static dsp::Wave render (const Source& src, double sr, int take)
        {
            constexpr double kMax = 6.0;
#define CNC_JOB(ns) const auto& list = ns::presets(); ns::render::Job j; j.params = sk::presetValues (list[(size_t) presetNamed (list, src.preset)], ns::kParams, (int) std::size (ns::kParams)); j.sr = sr; j.maxSec = kMax
            switch (src.engine)
            {
                case eTestudo: { CNC_JOB (tst); j.shield = 2; return tst::render::take (j, take); }
                case eCaltrop: { CNC_JOB (clt); j.pad = 2; return clt::render::take (j, take); }
                case ePalisade: { CNC_JOB (pal); j.stake = 2; return pal::render::take (j, take); }
                case eStones: { CNC_JOB (pal); j.stake = 2; j.stones = true; return pal::render::take (j, take); }
                case eSpringald: { CNC_JOB (spr); j.note = 33; return spr::render::take (j, take); }
                default: { CNC_JOB (dfl); j.note = 28; return dfl::render::take (j, take); }
            }
#undef CNC_JOB
        }
        std::map<std::tuple<int, std::string, int, int>, std::shared_ptr<const dsp::Wave>> kept;
    };
}
