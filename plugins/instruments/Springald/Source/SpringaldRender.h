#pragma once

// Springald's offline render: a set of takes of one shot, or the pattern as a loop, to stereo, 5.1 or 7.1. Plain C++ (no JUCE): the
// window runs it on a background thread (sk::render::Renderer) and writes the files; tests run it directly.
//  - each take is played by its own engine, from silence to the end of the tail (until the last half second stays under -84 dBFS,
//    or the length limit with a 20 ms fade). The note is the first sample of the file.
//  - the loop is exactly the pattern's length and joins up with itself: it is played for at least four seconds first and the last round is kept, tails and all

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "SpringaldDsp.h"

namespace spr::render
{
    struct Job
    {
        std::vector<float> params;   // kNumParams values
        int note = 33, takes = 8, format = 0;   // 0 stereo, 1 5.1, 2 7.1
        double sr = 48000.0, bpm = 120.0, vel = 1.0, hold = 0.0, lfe = 0.3, maxSec = 20.0;
        std::uint32_t seed = 1;
        std::string pattern;         // Pattern::save(), for loop()
        OwnWaves::Cycles own;        // the player's own wavetable, or empty
    };
    inline int channelsOf (int format) { return format == 2 ? 8 : format == 1 ? 6 : 2; }

    // take k, interleaved, in WAV order (7.1 files put the rear pair before the sides); empty if cancelled
    inline std::vector<float> take (const Job& j, int k, const std::atomic<bool>* cancel = nullptr)
    {
        auto d = std::make_unique<Dsp>();
        d->prepare (j.sr); d->regenerate (j.seed); d->skipTakes (k); if (! j.own.empty()) d->setOwn (j.own); d->setTransport (j.bpm, 0.0, false);
        d->setOutput (j.format == 2 ? sk::OutMode::surround71 : j.format == 1 ? sk::OutMode::surround51 : sk::OutMode::stereo, j.lfe);
        d->setParams (j.params.data()); d->event (Dsp::evShoot, (float) j.note, (float) j.vel, -1.0f);
        const int nc = channelsOf (j.format); int map[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
        if (j.format == 2) { map[4] = 6; map[5] = 7; map[6] = 4; map[7] = 5; }
        const long maxN = (long) (j.maxSec * j.sr), quietN = (long) (0.5 * j.sr), minN = (long) (0.3 * j.sr), offN = (long) (j.hold * j.sr);
        std::vector<float> out; out.reserve ((size_t) (j.sr * 3.0) * (size_t) nc);
        long t = 0, loud = 0; double o[8];
        for (; t < maxN; ++t)
        {
            if ((t & 1023) == 0) { if (cancel != nullptr && cancel->load()) return {}; if (t > minN && t - loud > quietN && ! d->pending()) break; }
            if (t == offN) d->event (Dsp::evOff, (float) j.note, 0.0f, 0.0f);
            d->process (0.0, 0.0, o);
            for (int c = 0; c < nc; ++c) { const float x = (float) o[map[c]]; if (std::abs (x) > 6.3e-5f) loud = t; out.push_back (x); }
        }
        const long keep = std::min (t, std::max ((long) (0.1 * j.sr), loud + (long) (0.05 * j.sr)));
        out.resize ((size_t) keep * (size_t) nc);
        const long fade = std::min (keep, (long) ((t >= maxN ? 0.02 : 0.005) * j.sr));
        for (long i = 0; i < fade; ++i) for (int c = 0; c < nc; ++c) out[(size_t) ((keep - fade + i) * nc + c)] *= (float) (1.0 - (double) (i + 1) / (double) fade);
        return out;
    }

    // the pattern once round, interleaved, in WAV order; empty if cancelled or if there is no pattern
    inline std::vector<float> loop (const Job& j, const std::atomic<bool>* cancel = nullptr)
    {
        auto d = std::make_unique<Dsp>(); d->prepare (j.sr); d->regenerate (j.seed); d->loadExtra (j.pattern); if (! j.own.empty()) d->setOwn (j.own); auto& p = d->pattern(); p.withHost.store (true); if (p.empty()) return {};
        d->setOutput (j.format == 2 ? sk::OutMode::surround71 : j.format == 1 ? sk::OutMode::surround51 : sk::OutMode::stereo, j.lfe);
        const int nc = channelsOf (j.format); int map[8] = { 0, 1, 2, 3, 4, 5, 6, 7 }; if (j.format == 2) { map[4] = 6; map[5] = 7; map[6] = 4; map[7] = 5; }
        const double quarters = p.length.load() * sk::steps::rateQuarters (p.rate.load()) * (p.length.load() & 1 ? 2.0 : 1.0);   // (an odd pattern with swing repeats every other round)
        const long n = std::lround (quarters * 60.0 / j.bpm * j.sr); const double bpm = quarters * 60.0 * j.sr / (double) n;     // (a whole number of samples)
        const int rounds = 1 + (int) std::ceil (4.0 * j.sr / (double) n); std::vector<float> out; out.reserve ((size_t) n * (size_t) nc); double o[8];
        d->setParams (j.params.data());
        for (long t = 0; t < n * rounds; ++t)
        {
            if (t % 256 == 0) { if (cancel != nullptr && cancel->load()) return {}; d->setTransport (bpm, (double) t * bpm / 60.0 / j.sr, true); }
            d->process (0.0, 0.0, o); if (t >= n * (rounds - 1)) for (int c = 0; c < nc; ++c) out.push_back ((float) o[map[c]]);
        }
        return out;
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
