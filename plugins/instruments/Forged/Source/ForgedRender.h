#pragma once

// Forged's offline render: one pad, or up to 16 takes of it, to WAV in stereo, 5.1 or 7.1, with an optional stem for
// each layer. Plain C++ (no JUCE): the window runs it on a background thread (sk::render::Renderer) and writes the bytes
// with juce::File; tests run it directly.
//  - Each take is rendered by its own engine, with the master settings and the pads the window shows, from silence to
//    the end of the tail (until the last half second stays under -84 dBFS, or the length limit with a 20 ms fade).
//  - The limiter's look-ahead is taken off the start, so the hit is at the very start of the file.
//  - Takes: a pad with takes set (seed lock or round robin) renders its own takes in order; any other pad renders new
//    takes from the render's seed.
//  - A stem plays one layer through the same Hall, Texture and finishing chain, with the same take's randomness, so the
//    stems line up with the full take. The chain then works on that layer alone (the limiter, Smash and Punch react to
//    what they hear), so the stems summed come close to the full take but are not equal to it.

#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "ForgedEngine.h"

namespace fgd::render
{
    struct Job
    {
        Bank bank;
        Master master;
        int pad = 0;
        int takes = 1;              // 1..16
        int fmt = 0;                // 0 stereo, 1 5.1, 2 7.1
        bool stems = false;
        double sr = 48000.0, bpm = 120.0, vel = 0.9, padLevel = 1.0, maxSec = 30.0;
        std::uint32_t seed = 1;
    };

    struct Take
    {
        std::string name;           // without the extension
        int nc = 2;
        std::vector<float> audio;   // interleaved, nc channels in WAV order
    };

    inline int channelsOf (int fmt) { return fmt == 2 ? 8 : fmt == 1 ? 6 : 2; }

    // the file name of a take: letters, digits, spaces and - _ ( ) kept, anything else becomes a space
    inline std::string cleanName (const std::string& s)
    {
        std::string o;
        for (unsigned char ch : s)
        {
            const bool ok = std::isalnum (ch) || ch == ' ' || ch == '-' || ch == '_' || ch == '(' || ch == ')' || ch >= 0x80;
            o += ok ? (char) ch : ' ';
        }
        while (! o.empty() && o.back() == ' ') o.pop_back();
        while (! o.empty() && o.front() == ' ') o.erase (o.begin());
        return o.empty() ? std::string ("Pad") : o;
    }

    // which layers sound on a hit of this pad (on, and soloed when any layer is soloed)
    inline unsigned playingLayers (const Pad& P)
    {
        bool anySolo = false; for (int l = 0; l < P.n; ++l) anySolo = anySolo || P.L[l].solo;
        unsigned m = 0; for (int l = 0; l < P.n; ++l) if (P.L[l].on && (! anySolo || P.L[l].solo)) m |= 1u << l;
        return m;
    }

    // the seed of take k of a render whose pad has no takes of its own
    inline std::uint32_t takeSeed (std::uint32_t base, int k)
    {
        std::uint32_t s = base * 0x9E3779B1u + (std::uint32_t) (k + 1) * 0x85EBCA77u;
        s ^= s >> 15; s *= 0x2C1B3C6Du; s ^= s >> 12;
        return s | 1u;
    }

    // one take (k) of the job, with the layers in mask; empty if cancelled
    inline std::vector<float> renderTake (const Job& j, int k, unsigned mask, const std::atomic<bool>* cancel = nullptr)
    {
        auto e = std::make_unique<Engine>();
        e->setFormat (j.fmt);
        e->prepare (j.sr);
        e->bank = j.bank; e->p = j.master; e->bpm = j.bpm;
        for (int q = 0; q < kPads; ++q) e->setPadLevel (q, q == j.pad ? j.padLevel : 1.0);
        e->update();
        const Pad& P = j.bank.pads[clampv (j.pad, 0, kPads - 1)];
        if (P.takes > 0) e->rr[j.pad] = k % P.takes;
        e->trigger (j.pad, j.vel, takeSeed (j.seed, k), 0, mask);

        const Layout& Lay = layout (j.fmt);
        const int nc = Lay.n, lat = e->latency();
        // the kit's slots (L R C LFE Ls Rs Lsr Rsr) in WAV order: 7.1 files put the rear pair (Lsr Rsr) before the sides
        int map[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
        if (j.fmt == 2) { map[4] = 6; map[5] = 7; map[6] = 4; map[7] = 5; }
        const long maxN = (long) (j.maxSec * j.sr) + lat, quietN = (long) (0.5 * j.sr), minN = (long) (0.3 * j.sr) + lat;
        const float quiet = 6.3e-5f;   // -84 dBFS
        std::vector<float> out; out.reserve ((size_t) (j.sr * 4.0) * (size_t) nc);
        long t = 0, lastLoud = 0;
        while (t < maxN)
        {
            if (cancel != nullptr && cancel->load()) return {};
            e->block (kBlk);
            for (int i = 0; i < kBlk; ++i, ++t)
            {
                bool loud = false;
                for (int c = 0; c < nc; ++c) loud = loud || std::abs (e->outBlk[i][map[c]]) > quiet;
                if (loud) lastLoud = t;
                if (t < lat) continue;
                for (int c = 0; c < nc; ++c) out.push_back ((float) e->outBlk[i][map[c]]);
            }
            bool sounding = false; for (const auto& v : e->voices) sounding = sounding || v.live;
            if (! sounding && t > minN && t - lastLoud > quietN) break;
        }
        // end on the last loud sample plus a little; a render cut at the limit fades over 20 ms
        long frames = (long) (out.size() / (size_t) nc);
        const long keep = std::min (frames, std::max ((long) (0.1 * j.sr), lastLoud - lat + (long) (0.05 * j.sr)));
        out.resize ((size_t) keep * (size_t) nc); frames = keep;
        if (t >= maxN)
        {
            const long f = std::min (frames, (long) (0.02 * j.sr));
            for (long i = 0; i < f; ++i) for (int c = 0; c < nc; ++c) out[(size_t) (frames - f + i) * (size_t) nc + (size_t) c] *= (float) (1.0 - (double) (i + 1) / f);
        }
        return out;
    }

    // every file of the job: the takes, and after each take its stems
    inline std::vector<Take> renderJob (const Job& j, const std::atomic<bool>* cancel = nullptr)
    {
        std::vector<Take> files;
        const Pad& P = j.bank.pads[clampv (j.pad, 0, kPads - 1)];
        const unsigned mask = playingLayers (P);
        const int n = clampv (j.takes, 1, kMaxTakes), nc = channelsOf (j.fmt);
        const std::string base = cleanName (P.name);
        for (int k = 0; k < n; ++k)
        {
            const std::string tn = n > 1 ? base + " " + std::to_string (k + 1) : base;
            Take full; full.name = tn; full.nc = nc; full.audio = renderTake (j, k, mask, cancel);
            if (cancel != nullptr && cancel->load()) return {};
            files.push_back (std::move (full));
            if (! j.stems) continue;
            for (int l = 0; l < P.n; ++l)
            {
                if (! ((mask >> l) & 1u)) continue;
                const auto& T = typeInfo (P.L[l].type);
                Take s; s.nc = nc;
                s.name = tn + " layer " + std::to_string (l + 1) + " " + T.name + " " + T.modes[clampv (P.L[l].mode, 0, T.nModes - 1)];
                s.audio = renderTake (j, k, 1u << l, cancel);
                if (cancel != nullptr && cancel->load()) return {};
                files.push_back (std::move (s));
            }
        }
        return files;
    }

    // a 24-bit PCM WAV file: plain for stereo, WAVE_FORMAT_EXTENSIBLE with the speaker mask for 5.1 (L R C LFE Ls Rs)
    // and 7.1 (L R C LFE Lrear Rrear Lside Rside)
    inline std::vector<std::uint8_t> wavBytes (const std::vector<float>& audio, int nc, double sr)
    {
        std::vector<std::uint8_t> b;
        auto u16 = [&b] (unsigned v) { b.push_back ((std::uint8_t) (v & 0xFF)); b.push_back ((std::uint8_t) ((v >> 8) & 0xFF)); };
        auto u32 = [&b] (std::uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back ((std::uint8_t) ((v >> (8 * i)) & 0xFF)); };
        auto tag = [&b] (const char* s) { for (int i = 0; i < 4; ++i) b.push_back ((std::uint8_t) s[i]); };
        const bool ext = nc > 2;
        const std::uint32_t frames = (std::uint32_t) (audio.size() / (size_t) std::max (1, nc));
        const std::uint32_t dataBytes = frames * (std::uint32_t) nc * 3u, fmtBytes = ext ? 40u : 16u;
        const std::uint32_t rate = (std::uint32_t) std::lround (sr);
        b.reserve (dataBytes + 80);
        tag ("RIFF"); u32 (4u + (8u + fmtBytes) + (8u + dataBytes) + (dataBytes & 1u)); tag ("WAVE");
        tag ("fmt "); u32 (fmtBytes);
        u16 (ext ? 0xFFFEu : 1u); u16 ((unsigned) nc); u32 (rate); u32 (rate * (std::uint32_t) nc * 3u); u16 ((unsigned) nc * 3u); u16 (24u);
        if (ext)
        {
            u16 (22u); u16 (24u);
            u32 (nc == 8 ? 0x63Fu : 0x60Fu);   // 7.1: FL FR FC LFE BL BR SL SR; 5.1: FL FR FC LFE SL SR
            // KSDATAFORMAT_SUBTYPE_PCM
            const std::uint8_t g[16] = { 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71 };
            for (auto x : g) b.push_back (x);
        }
        tag ("data"); u32 (dataBytes);
        for (float x : audio)
        {
            const double c = std::isfinite (x) ? std::max (-1.0, std::min (1.0, (double) x)) : 0.0;
            const std::int32_t v = (std::int32_t) std::lround (c * 8388607.0);
            b.push_back ((std::uint8_t) (v & 0xFF)); b.push_back ((std::uint8_t) ((v >> 8) & 0xFF)); b.push_back ((std::uint8_t) ((v >> 16) & 0xFF));
        }
        if (dataBytes & 1u) b.push_back (0);
        return b;
    }
}
