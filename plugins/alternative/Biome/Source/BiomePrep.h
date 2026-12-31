#pragma once

// What Biome knows about your sounds (plain C++, no JUCE). Worked out once, off the audio thread, when sounds are loaded (or a session opens),
// and handed to the engine together with the audio, so a render starts with it done and two renders are the same.
//
//   One-shots are one of three kinds:
//     whole    one event (a bell, a hit), or anything too short to divide: always played whole, from its attack
//     phrases  the sound has clear pauses (26 dB under its loudest for 0.22 s): birds, speech, footsteps. It is cut only in the pauses
//     flowing  no clear pauses (rain, fire, gusts, a stream): cut anywhere, at the quietest spots near by, with long fades
//   Loudness: each sound's K-weighted loudest 0.35 s (a bed: its mean) is brought to one target; the peak stays under a limit.
//   Beds: a tile holds up to kBedParts parts of 8 s that overlap by kPartLap: 16 s of a stereo file (2 + 2) or 32 s of a mono one (4).
//   A one-shot tile holds up to kMaxFiles files, one after the other in its 8 s. Each is a sound of its own: its kind, cuts and loudness.
//   choose...(): what to keep of a long file: its phrases, or its steadiest stretch.

#include "SkDsp.h"
#include "BiomeParams.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace bio
{
    // ---- how sounds lie in memory: four slots a sound. One-shots: four tiles. A loop: the parts of its one long sound
    constexpr int kTiles = kSounds * kSpotSlots;                         // 64
    constexpr int kSpotTiles = kTiles, kBedTiles = kSounds;
    constexpr int kBedParts = kSpotSlots;                                // 16 s of a stereo file, 32 s of a mono one
    constexpr int kSlots = kTiles;
    constexpr double kPartLap = 0.04;                                    // seconds two parts share (a whole number of samples at every usual rate)
    constexpr int bedPart (int bedTile, int part) { return bedFirst (bedTile) + part; }
    // the third number of a slot's meta (saved with the session): 1 = a sound as 1.5 stored it. One-shots: 1 + 100 * (category from the file's
    // name + 1). A bed's first part: 10000 + 10 * parts a channel + channels
    inline float hintFlag (int cat) { return cat < 0 ? 1.0f : 1.0f + 100.0f * (float) (cat + 1); }
    inline int hintOf (float flag) { const int h = (int) (flag / 100.0f) - 1; return h >= 0 && h < kCategories ? h : -1; }
    constexpr int kLoopFlag = 10000;   // (a one-shot's flag goes up to 1601)
    inline float bedFlag (int partsPerChannel, int channels) { return (float) (kLoopFlag + 10 * partsPerChannel + channels); }

    // ---- the files in a one-shot tile: kTail further numbers a slot (SkProcessor.h, kMemTail), three a file: where it starts and ends (seconds in
    // the tile) and what its name says it is (category + 1, 0 = nothing). All zero = one sound, as 1.6 and before stored it
    constexpr int kMaxFiles = 12, kTail = kMaxFiles * 3;
    constexpr double kFileGap = 0.02;                                    // silence between two files (s)
    constexpr int pieceOf (int tile, int file = 0) { return tile * kMaxFiles + file; }
    constexpr int kPieces = kSpotTiles * kMaxFiles;

    constexpr int kEnvHop = 200;     // envelope steps a second (5 ms)
    constexpr int kMaxEv = 48;

    struct SpotInfo
    {
        enum Kind { whole = 0, phrases = 1, flowing = 2 };
        int kind = whole, start = 0, len = 0, cat = -1, nEv = 0;   // start: where it lies in its tile (samples); everything else counts from there
        int evA[kMaxEv] = {}, evB[kMaxEv] = {};      // samples: a phrase from just before its onset to where it has died away
        double gain = 1.0, headFade = 0.001, tailFade = 0.02;   // the file's own ends (seconds): soft where it begins or stops in the middle of the sound
        unsigned int key = 0;                        // changes with the sound
        bool noisy = false;                          // phrases found over background noise: cuts start and stop with soft fades
        int cuts() const { return kind == phrases ? nEv : 1; }
    };
    struct BedInfo { int parts = 0, chans = 0, len = 0; double gain = 1.0; unsigned int key = 0; };   // len: samples a channel

    struct Prep
    {
        std::vector<SpotInfo> spot;     // kPieces: tile * kMaxFiles + file
        std::vector<BedInfo> bed;       // kBedTiles
        std::vector<float> env;         // kSpotTiles rows of envLen
        int envLen = 0;
    };

    namespace prep
    {
        inline double rms (const float* x, int n, int a, int b)
        {
            const int i0 = std::max (0, a), i1 = std::min (n, b); double s = 0.0;
            for (int i = i0; i < i1; ++i) s += (double) x[i] * x[i];
            return std::sqrt (s / std::max (1, b - a));
        }
        inline void envelope (const float* x, int n, double sr, std::vector<float>& e)
        {
            const double h = sr / kEnvHop; const int m = (int) (n / h);
            e.assign ((size_t) std::max (0, m), 0.0f);
            for (int i = 0; i < m; ++i) e[(size_t) i] = (float) rms (x, n, (int) (i * h - 0.5 * h), (int) (i * h + 1.5 * h));
        }
        // the loudest 50 ms
        inline double loudest (const std::vector<float>& e)
        {
            const int m = (int) e.size(), w = std::min (10, std::max (1, m)); double s = 0.0, best = 0.0;
            for (int i = 0; i < m; ++i) { s += (double) e[(size_t) i] * e[(size_t) i]; if (i >= w) s -= (double) e[(size_t) (i - w)] * e[(size_t) (i - w)]; best = std::max (best, s / w); }
            return std::sqrt (std::max (0.0, best));
        }

        struct Shape { int kind = SpotInfo::whole; double loud = 0.0; std::vector<std::pair<int, int>> ev; bool noisy = false; };   // ev in envelope steps
        inline Shape shapeOf (const std::vector<float>& e, int cat = -1)   // cat: what the file's name says it is
        {
            Shape s; const int n = (int) e.size(); s.loud = loudest (e); const double L = s.loud;
            if (n < (int) (0.8 * kEnvHop) || L <= 0.0) return s;
            const int gap = (int) (0.22 * kEnvHop);
            auto split = [&] (double on)
            {
                std::vector<std::pair<int, int>> v; int st = -1, last = -1;
                for (int i = 0; i < n; ++i)
                    if (e[(size_t) i] > on) { if (st < 0) st = i; else if (i - last > gap) { v.push_back ({ st, last }); st = i; } last = i; }
                if (st >= 0) v.push_back ({ st, last });
                return v;
            };
            auto ev = split (0.05 * L);
            double low = 0.006 * L;                        // where a phrase's tail has died away
            // a recording with background noise never falls 26 dB: if nothing divides it but a STEADY floor lies well under its
            // sounds (birds over a stream, voices in a street), the pauses are where the level is back near that floor (2.0 did not)
            // only where the file's name says birds, frogs, animals, voices or footsteps: rain, fire and streams run on by nature
            const bool hasPauses = cat == cBirds || cat == cFrogs || cat == cAnimals || cat == cVoices || cat == cSteps;
            if (ev.size() < 2 && hasPauses)
            {
                std::vector<float> o (e); std::sort (o.begin(), o.end());
                const double fl = o[(size_t) (n / 10)], deep = o[(size_t) (n / 40)];
                const double on = 2.2 * fl;                // 7 dB over the floor
                if (deep > 0.6 * fl && on > 0.05 * L && on < 0.4 * L)
                {
                    auto v = split (on);
                    std::vector<int> len; for (auto& q : v) len.push_back (q.second - q.first + 1);
                    std::sort (len.begin(), len.end());
                    if (v.size() >= 2 && len[len.size() / 2] >= (int) (0.18 * kEnvHop)) { ev = std::move (v); low = std::max (low, 1.3 * fl); s.noisy = true; }   // (not crackles or drips)
                }
            }
            if (ev.size() >= 2)
            {
                s.kind = SpotInfo::phrases;
                for (size_t k = 0; k < ev.size(); ++k)
                {
                    const int a = std::max (0, ev[k].first - 1), lim = k + 1 < ev.size() ? ev[k + 1].first - 1 : n;
                    int b = ev[k].second; const int most = k + 1 < ev.size() ? b + (lim - b) / 2 : n;
                    while (b < most && b < n && e[(size_t) b] > low) ++b;
                    int from = a, to = k + 1 < ev.size() ? std::max (a + 1, b) : n;
                    if (s.noisy)                          // room for the noise to fade in and out round the phrase, within the pauses
                    {
                        const int room = (int) (0.13 * kEnvHop);
                        from = std::max ({ 0, a - room, k > 0 ? (ev[k - 1].second + ev[k].first) / 2 : 0 });
                        to = std::min ({ n, to + room, k + 1 < ev.size() ? (ev[k].second + ev[k + 1].first) / 2 : n });
                    }
                    s.ev.push_back ({ from, std::max (from + 1, to) });
                }
                return s;
            }
            // one piece: an event that dies away is played whole, anything else flows
            const int pk = (int) (std::max_element (e.begin(), e.end()) - e.begin());
            double tail = 0.0; for (int i = n * 3 / 4; i < n; ++i) tail = std::max (tail, (double) e[(size_t) i]);
            const bool dies = pk < n / 4 && tail < 0.35 * L;
            s.kind = dies || n < 2 * kEnvHop ? SpotInfo::whole : SpotInfo::flowing;
            return s;
        }

        // K-weighted (80 Hz high-pass, +4 dB shelf at 2 kHz). steady: the mean of the whole; else the loudest 0.35 s. Linear.
        inline double loudness (const float* x, int n, double sr, bool steady)
        {
            sk::Biquad hp, sh; hp.highpass (sr, 80.0, 0.7071); sh.highShelf (sr, 2000.0, 4.0);
            const int hop = std::max (16, (int) (0.05 * sr)), w = 7; std::vector<double> b; double s = 0.0, all = 0.0; int c = 0;
            for (int i = 0; i < n; ++i) { const double y = sh.process (hp.process (x[i])); s += y * y; if (++c == hop) { b.push_back (s / hop); all += s; s = 0.0; c = 0; } }
            if (b.empty()) return std::sqrt (s / std::max (1, n));
            if (steady) return std::sqrt (all / ((double) b.size() * hop));
            double best = 0.0;
            for (size_t i = 0; i < b.size(); ++i) { double m = 0.0; int k = 0; for (size_t j = i; j < b.size() && j < i + (size_t) w; ++j) { m += b[j]; ++k; } if (k == w || b.size() < (size_t) w) best = std::max (best, m / w); }
            return std::sqrt (best);
        }
        // the gain that brings a sound to the target, its peak kept under a limit (1.5 set every peak to 0.5)
        inline double gainFor (double loud, double peak, double targetDb, double most)
        {
            if (loud < 1.0e-7 || peak < 1.0e-6) return 1.0;
            return std::min (sk::dbToLin (targetDb) / loud, most / peak);
        }
        inline float peakOf (const float* x, int n) { float p = 0.0f; for (int i = 0; i < n; ++i) p = std::max (p, std::abs (x[i])); return p; }
        inline unsigned int keyOf (const float* x, int n)
        {
            unsigned int h = 2166136261u ^ (unsigned int) n;
            for (int k = 0; k < 64 && n > 0; ++k) { const float v = x[(size_t) ((long long) (n - 1) * k / 63)]; h = (h ^ (unsigned int) (int) std::lround (v * 32767.0f)) * 16777619u; }
            return h | 1u;
        }
// dB, K-weighted. One-shots sit higher than beds because their cuts are shorter than the whole files 1.5 played: with these the presets come
        // out about as loud as in 1.5 (the output of both engines, four sets of sounds). The nearest a sound comes takes a third off its peak
        constexpr double kSpotTarget = -14.5, kBedTarget = -20.0, kSpotPeak = 1.2, kBedPeak = 0.8;

        inline SpotInfo spotInfo (const float* x, int n, double sr, int cat, std::vector<float>& e)
        {
            SpotInfo o; o.len = n; o.cat = cat; e.clear();
            if (n < 256) { o.len = 0; return o; }
            envelope (x, n, sr, e);
            const auto sh = shapeOf (e, cat); const double h = sr / kEnvHop; const int m = (int) e.size();
            o.kind = sh.kind;
            for (auto& v : sh.ev) if (o.nEv < kMaxEv) { o.evA[o.nEv] = (int) (v.first * h); o.evB[o.nEv] = v.second >= m ? n : std::min (n, (int) (v.second * h)); ++o.nEv; }
            if (o.kind == SpotInfo::phrases) o.evB[o.nEv - 1] = std::max (o.evB[o.nEv - 1], o.evA[o.nEv - 1] + 1);
            // does the file itself begin or stop in the middle of the sound?
            const double L = std::max (1.0e-9, sh.loud), head = rms (x, n, 0, std::max (8, (int) (0.0008 * sr)));
            double after = 0.0, tail = 0.0;
            for (int i = 1; i < std::min (m, 5); ++i) after = std::max (after, (double) e[(size_t) i]);
            for (int i = std::max (0, m - 6); i < m; ++i) tail = std::max (tail, (double) e[(size_t) i]);
            const bool dies = o.kind == SpotInfo::whole && m > 0 && (int) (std::max_element (e.begin(), e.end()) - e.begin()) < std::max (6, m / 8);
            if (head > 0.1 * L && head > 0.4 * after && ! dies) o.headFade = std::min (0.12, 0.25 * n / sr);
            if (tail > 0.01 * L) o.tailFade = std::min (0.4, 0.25 * n / sr);
            o.noisy = sh.noisy;
            if (o.noisy) { o.headFade = std::max (o.headFade, 0.13); o.tailFade = std::max (o.tailFade, 0.13); }
            o.gain = gainFor (loudness (x, n, sr, o.kind == SpotInfo::flowing), peakOf (x, n), kSpotTarget, kSpotPeak);
            o.key = keyOf (x, n);
            return o;
        }

        // everything about the memory as the engine will play it (slot s at s * cap; meta: length, peak, flag)
        inline void run (std::vector<float>& audio, const std::vector<float>& meta, int cap, double sr, Prep& p)
        {
            p.spot.assign ((size_t) kPieces, SpotInfo()); p.bed.assign ((size_t) kBedTiles, BedInfo());
            p.envLen = (int) (kSlotSeconds * kEnvHop) + 2; p.env.assign ((size_t) kSpotTiles * (size_t) p.envLen, 0.0f);
            if ((int) meta.size() < kSlots * 3) return;
            // the memory reaches only as far as the last sound held (Dsp::kMemSparse): a slot past its end is empty
            auto len = [&] (int s) { const int n = std::clamp ((int) meta[(size_t) s * 3], 0, cap); return (size_t) s * (size_t) cap + (size_t) n <= audio.size() ? n : 0; };
            // rounded to what the session saves (16 bits), so a project opened again makes the same choices to the last cut
            auto at = [&] (int s) { return audio.data() + std::min (audio.size(), (size_t) s * (size_t) cap); };
            for (int s = 0; s < kSlots; ++s) { float* a = at (s); for (int i = 0; i < len (s); ++i) a[i] = (float) std::lround (std::clamp (a[i], -1.0f, 1.0f) * 32767.0f) / 32767.0f; }
            std::vector<float> e;
            for (int s = 0; s < kSpotTiles; ++s)
            {
                if ((int) std::lround (meta[(size_t) bedPart (s / kSpotSlots, 0) * 3 + 2]) >= kLoopFlag) continue;   // a loop's parts
                const float* tail = (int) meta.size() >= kSlots * (3 + kTail) ? meta.data() + kSlots * 3 + s * kTail : nullptr;
                const bool many = tail != nullptr && tail[1] > tail[0];
                for (int f = 0; f < (many ? kMaxFiles : 1); ++f)
                {
                    int a = 0, n = len (s), cat = hintOf (meta[(size_t) s * 3 + 2]);
                    if (many)
                    {
                        const float* t = tail + f * 3; if (! (t[1] > t[0])) break;
                        a = std::clamp ((int) std::lround (t[0] * sr), 0, n); n = std::clamp ((int) std::lround (t[1] * sr), a, n) - a;
                        cat = (int) std::lround (t[2]) - 1; if (cat >= kCategories) cat = -1;
                    }
                    auto& o = p.spot[(size_t) pieceOf (s, f)];
                    o = spotInfo (at (s) + a, n, sr, cat, e); o.start = a;
                    const int off = (int) (a * (double) kEnvHop / sr);
                    for (int i = 0; i < (int) e.size() && off + i < p.envLen; ++i) p.env[(size_t) s * (size_t) p.envLen + (size_t) (off + i)] = e[(size_t) i];
                }
            }
            const int hop = cap - (int) std::lround (kPartLap * sr);
            for (int b = 0; b < kBedTiles; ++b)
            {
                auto& o = p.bed[(size_t) b]; const int s0 = bedPart (b, 0), flag = (int) std::lround (meta[(size_t) s0 * 3 + 2]);
                if (len (s0) < 256 || flag < kLoopFlag) continue;
                o.parts = 1; o.chans = 1; o.len = len (s0);
                { const int c = flag % 10, n = (flag - kLoopFlag) / 10; if (c >= 1 && c <= 2 && n >= 1 && n * c <= kBedParts) { o.chans = c; o.parts = n; } }
                for (int k = 1; k < o.parts; ++k) { if (len (bedPart (b, k)) < 1) { o.parts = k; break; } o.len = k * hop + len (bedPart (b, k)); }
                double sq = 0.0; float pk = 0.0f; unsigned int key = 0; int total = 0;
                for (int c = 0; c < o.chans; ++c)
                    for (int k = 0; k < o.parts; ++k)
                    {
                        const int s = bedPart (b, c * o.parts + k), n = len (s); if (n < 1) continue;
                        const double l = loudness (at (s), n, sr, true); sq += l * l * n; total += n; pk = std::max (pk, peakOf (at (s), n)); key = key * 31u + keyOf (at (s), n);
                    }
                o.gain = gainFor (std::sqrt (sq / std::max (1, total)), pk, kBedTarget, kBedPeak); o.key = key | 1u;
            }
        }

        //======================================================================
        // Loading: what to keep of a file longer than a tile.

        // the steadiest stretch of `want` samples: the level near the file's usual level, with little swing (looked at twice a second)
        inline int steadiest (const float* x, int n, int want, double sr)
        {
            if (n <= want) return 0;
            std::vector<float> e; envelope (x, n, sr, e); if (e.empty()) return 0;
            const int half = kEnvHop / 2, m = (int) e.size() / half, w = std::max (1, (int) ((double) want / sr * 2.0));
            std::vector<double> d ((size_t) m), o;
            for (int i = 0; i < m; ++i) { double s = 0.0; for (int k = 0; k < half; ++k) { const double v = e[(size_t) (i * half + k)]; s += v * v; } d[(size_t) i] = 10.0 * std::log10 (s / half + 1.0e-12); }
            o = d; std::sort (o.begin(), o.end()); const double med = o[(size_t) (m / 2)];
            int best = 0; double bs = 1.0e18;
            for (int a = 0; a + w <= m; ++a) { double s = 0.0; for (int k = 0; k < w; ++k) { const double v = d[(size_t) (a + k)] - med; s += v * v; } if (s < bs - 1.0e-9) { bs = s; best = a; } }
            return std::min (n - want, (int) (best * 0.5 * sr));
        }
        // a one-shot tile from a long file: its phrases (spread over the whole recording, each with the pause that follows it), or its steadiest
        // stretch; an event that dies away, and speech or steps without clear pauses, keep their start
        inline std::vector<float> chooseSpot (const std::vector<float>& x, double sr, double seconds, int cat)
        {
            const int n = (int) x.size(), want = (int) (seconds * sr);
            if (n <= want) return x;
            std::vector<float> e; envelope (x.data(), n, sr, e);
            const auto sh = shapeOf (e, cat); const double h = sr / kEnvHop;
            if (sh.kind == SpotInfo::whole || (sh.kind == SpotInfo::flowing && (cat == cVoices || cat == cSteps)))
            {
                int end = want, b = (int) (want / h); double q = 1.0e9;                         // stop at the quietest spot of the last 1.5 s
                for (int i = std::max (1, b - (int) (1.5 * kEnvHop)); i < std::min (b, (int) e.size()); ++i) if (e[(size_t) i] < q) { q = e[(size_t) i]; end = (int) (i * h); }
                return { x.begin(), x.begin() + std::min (want, end) };
            }
            if (sh.kind == SpotInfo::flowing) { const int a = steadiest (x.data(), n, want, sr); return { x.begin() + a, x.begin() + a + want }; }
            const int ne = (int) sh.ev.size(), pad = (int) (0.32 * sr), xf = (int) (0.02 * sr);
            struct P { int a, b; double lev; }; std::vector<P> ph;
            for (int k = 0; k < ne; ++k)
            {
                const int a = (int) (sh.ev[(size_t) k].first * h), next = k + 1 < ne ? (int) (sh.ev[(size_t) (k + 1)].first * h) : n;
                const int b = std::min (next, (int) (sh.ev[(size_t) k].second * h) + pad);
                double lv = 0.0; for (int i = sh.ev[(size_t) k].first; i < sh.ev[(size_t) k].second && i < (int) e.size(); ++i) lv = std::max (lv, (double) e[(size_t) i]);
                if (b - a <= want) ph.push_back ({ a, b, lv });
            }
            if (ph.empty()) return { x.begin(), x.begin() + want };
            // steps keep their rhythm: a run of neighbours. Everything else: evenly spread, leaving out what is far under the loudest
            std::vector<char> take (ph.size(), 0); int used = 0;
            if (cat == cSteps) { size_t k = ph.size() / 3; for (; k < ph.size() && used + ph[k].b - ph[k].a <= want; ++k) { take[k] = 1; used += ph[k].b - ph[k].a; } }
            else
                for (int pass = 0; pass < 2; ++pass)
                    for (size_t i = 0, k = 0; i < ph.size(); ++i, k = (size_t) std::fmod ((double) i * 0.6180339887 * (double) ph.size(), (double) ph.size()))
                    {
                        const size_t j = pass == 0 ? k : i; const int l = ph[j].b - ph[j].a;
                        if (take[j] || used + l > want || (pass == 0 && ph[j].lev < 0.2 * sh.loud) || ph[j].lev < 0.08 * sh.loud) continue;
                        take[j] = 1; used += l;
                    }
            std::vector<float> out; out.reserve ((size_t) want);
            for (size_t k = 0; k < ph.size(); ++k)
            {
                if (! take[k]) continue;
                const int a = ph[k].a, l = ph[k].b - a; const bool joins = ! out.empty() && (int) out.size() > xf && l > 2 * xf && a >= xf;
                const size_t o0 = out.size();
                if (joins) for (int i = 0; i < xf; ++i) { const float w = (float) i / (float) xf; out[o0 - (size_t) xf + (size_t) i] = out[o0 - (size_t) xf + (size_t) i] * std::sqrt (1.0f - w) + x[(size_t) (a - xf + i)] * std::sqrt (w); }   // in the pause, before the onset
                out.insert (out.end(), x.begin() + a, x.begin() + a + l);
            }
            if (out.empty()) return { x.begin(), x.begin() + want };
            return out;
        }

        // ---- several files in one tile
        struct FileIn { std::vector<float> x; double rate = 48000.0; int cat = -1; };
        // how long each of the files (seconds each) may be in `room` seconds: files up to a tile long stay whole, longer recordings share what is
        // left (3 s each at least). Takes them in order; 0 = there is no room for it
        inline std::vector<double> shareOut (const std::vector<double>& secs, double room, int most)
        {
            std::vector<double> o (secs.size(), 0.0); int n = 0, longs = 0;
            for (size_t i = 0; i < secs.size() && n < most; ++i)
            {
                const bool isLong = secs[i] > kSlotSeconds; const double need = (isLong ? 3.0 : secs[i]) + kFileGap;
                if (need > room + 1.0e-6 && ! (n == 0 && room >= kSlotSeconds - 1.0e-6)) continue;
                o[i] = std::min (room, need) - (room >= need ? kFileGap : 0.0); room -= std::min (room, need); ++n; longs += isLong;
            }
            for (size_t i = 0; i < secs.size() && longs > 0; ++i)
                if (o[i] > 0.0 && secs[i] > kSlotSeconds) { const double more = std::min (room / longs, kSlotSeconds - o[i]); o[i] += more; room -= more; --longs; }
            return o;
        }
        // where a tile's content ends and how many files it has (seconds). audio: at rate
        inline int filesIn (const std::vector<float>& tail) { int n = 0; while (n < kMaxFiles && (int) tail.size() >= (n + 1) * 3 && tail[(size_t) n * 3 + 1] > tail[(size_t) n * 3]) ++n; return n; }
        // a tile of one sound (from 1.6 or before) gets its list
        inline void listOne (const std::vector<float>& audio, double rate, float flag, std::vector<float>& tail)
        {
            if (filesIn (tail) > 0) return;
            tail.assign ((size_t) kTail, 0.0f); tail[1] = (float) ((double) audio.size() / rate); tail[2] = (float) (hintOf (flag) + 1);
        }
        // adds a sound to a tile (false: no room). audio is at `rate`
        inline bool append (std::vector<float>& audio, double rate, std::vector<float>& tail, const FileIn& f)
        {
            const int n = filesIn (tail); if (n >= kMaxFiles || f.x.empty()) return false;
            tail.resize ((size_t) kTail, 0.0f);
            std::vector<float> y;
            if (std::abs (f.rate - rate) < 0.5) y = f.x;
            else { const double ratio = f.rate / rate; y.resize ((size_t) ((double) f.x.size() / ratio)); sk::resampleSinc (f.x.data(), (int) f.x.size(), ratio, y.data(), (int) y.size()); }
            // the silence after it goes
            const float quiet = 0.001f * peakOf (y.data(), (int) y.size()); size_t end = y.size(); while (end > 1 && std::abs (y[end - 1]) <= quiet) --end;
            y.resize (std::min (y.size(), end + (size_t) (0.01 * rate)));
            const size_t cap = (size_t) (kSlotSeconds * rate); if (audio.size() > 0) audio.resize (audio.size() + (size_t) (kFileGap * rate), 0.0f);
            if (audio.size() + 256 > cap) return false;
            if (audio.size() + y.size() > cap) y.resize (cap - audio.size());
            tail[(size_t) n * 3] = (float) ((double) audio.size() / rate); audio.insert (audio.end(), y.begin(), y.end());
            tail[(size_t) n * 3 + 1] = (float) ((double) audio.size() / rate); tail[(size_t) n * 3 + 2] = (float) (f.cat + 1);
            return true;
        }
        // takes a sound out of a tile; the ones after it move up
        inline bool takeOut (std::vector<float>& audio, double rate, std::vector<float>& tail, int index)
        {
            const int n = filesIn (tail); if (index < 0 || index >= n) return false;
            std::vector<float> a, t ((size_t) kTail, 0.0f);
            for (int f = 0, k = 0; f < n; ++f)
            {
                if (f == index) continue;
                const size_t i0 = std::min (audio.size(), (size_t) std::lround ((double) tail[(size_t) f * 3] * rate)), i1 = std::min (audio.size(), (size_t) std::lround ((double) tail[(size_t) f * 3 + 1] * rate));
                if (! a.empty()) a.resize (a.size() + (size_t) (kFileGap * rate), 0.0f);
                t[(size_t) k * 3] = (float) ((double) a.size() / rate); a.insert (a.end(), audio.begin() + (long) i0, audio.begin() + (long) std::max (i0, i1));
                t[(size_t) k * 3 + 1] = (float) ((double) a.size() / rate); t[(size_t) k * 3 + 2] = tail[(size_t) f * 3 + 2]; ++k;
            }
            audio = std::move (a); tail = std::move (t); return true;
        }

        // a bed tile: the parts of its stretch, in slot order (kBedParts of them, the unused ones empty). R empty = mono. Returns the first part's flag
        inline float chooseBed (const std::vector<float>& L, const std::vector<float>& R, double sr, std::vector<std::vector<float>>& parts)
        {
            parts.assign ((size_t) kBedParts, {});
            const int n = (int) L.size(), chans = R.empty() ? 1 : 2, per = kBedParts / chans;
            const int cap = (int) (kSlotSeconds * sr), hop = cap - (int) std::lround (kPartLap * sr), want = std::min (n, (per - 1) * hop + cap);
            const int a = steadiest (L.data(), n, want, sr); int used = 1;
            for (int c = 0; c < chans; ++c)
                for (int k = 0; k < per; ++k)
                    if (k * hop < want && (k == 0 || want - k * hop > (int) (0.1 * sr))) used = std::max (used, k + 1);
            for (int c = 0; c < chans; ++c)
                for (int k = 0; k < used; ++k) { const auto& s = c == 0 ? L : R; const int o = a + k * hop; parts[(size_t) (c * used + k)].assign (s.begin() + o, s.begin() + std::min (a + want, o + cap)); }
            return bedFlag (used, chans);
        }
    }

    // the category a file's own name says (UCS CatID first, then its words), or -1: how a sound behaves goes by this before the layer's setting
    inline int categoryOfName (const std::string& stem)
    {
        sk::folder::Candidate c; std::string rest;
        c.ucs = sk::folder::parseUcs (stem, c.catId, rest);
        c.name = sk::folder::normalizeName (c.ucs ? rest : stem);
        if (c.ucs) for (int k = 0; k < kCategories; ++k) if (sk::folder::ucsHit (c, categoryTarget (k, 0, 1, false).cat)) return k;
        // clear words for steps, speech and bells first: they are the ones that must not be cut or moved like the rest
        if (sk::folder::anyWord (c.name, "footstep,step,walking")) return cSteps;
        if (sk::folder::anyWord (c.name, "voice,speech,walla,crowd,talking,murmur,chant,shout,dialog")) return cVoices;
        if (sk::folder::anyWord (c.name, "bell,chime,gong")) return cBells;
        for (int k = 0; k < kCategories; ++k) if (sk::folder::anyWord (c.name, categoryTarget (k, 0, 1, false).cat.keywords)) return k;
        return -1;
    }
}
