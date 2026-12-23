#pragma once

// Colosseum's export: N variations of the action on show, as WAV files. Plain C++ (no JUCE): the window runs it on a background
// thread, the tests run it directly.
//  - The first variation is the take on show. The others go through the containers without repeating a file until all of a
//    container's files have been used (a container needs, for each variation, as many files as the action plays from it).
//    Locked layers keep their take in every variation.
//  - Every file starts at the trigger, so the first hit is at the same place in all of them, to the sample.
//  - One file for each layer, if asked: the same length as the mix, through the same room and the mix's own limiter gain, so the
//    layers add up to the mix.

#include <functional>
#include <string>
#include "ColosseumDsp.h"

namespace col::render
{
    struct Job
    {
        float v[kNumParams] {};
        std::shared_ptr<const Bank> bank;
        Takes takes;
        int count = 10; bool layers = false, mono = false;
        double rate = 48000.0, maxSeconds = 40.0;
    };
    struct File { std::string name; int channels = 2; std::vector<float> audio; };        // interleaved

    // each unlocked container's own order: the take on show first, then the rest, shuffled, round after round
    inline std::vector<int> orderFor (std::uint32_t seed, std::uint32_t take, int per, int files, int needed)
    {
        std::vector<int> o; if (files < 1 || per < 1) return o;
        std::vector<int> bag; std::uint32_t round = 0;
        auto refill = [&] { bag.clear(); for (int i = 0; i < files; ++i) bag.push_back (i); for (int i = files - 1; i > 0; --i) std::swap (bag[(size_t) i], bag[mix (mix (seed ^ 0x51ED270Bu, take + 1000u * round), (std::uint32_t) i) % (std::uint32_t) (i + 1)]); ++round; };
        refill();
        for (int j = 0; j < per; ++j) { const int f = pickFile (seed, take * (std::uint32_t) per + (std::uint32_t) j, files); o.push_back (f); bag.erase (std::remove (bag.begin(), bag.end(), f), bag.end()); if (bag.empty()) refill(); }
        while ((int) o.size() < needed)
        {
            if (bag.empty()) refill();
            if (files > 1 && bag.back() == o.back() && bag.size() > 1) std::swap (bag.back(), bag.front());
            o.push_back (bag.back()); bag.pop_back();
        }
        return o;
    }

    // how many different variations the containers can give before a file must come back (0 = no limit: nothing to repeat)
    struct Fresh { int variations = 0; int lane = -1; };
    inline Fresh freshVariations (const float* v, const Bank& bank, const Plan& p)
    {
        Fresh f;
        for (int l = 0; l < kLanes; ++l)
        {
            const int n = (int) bank.pool (l, v[pStand] > 0.5f).size();
            if (p.asked[l] < 1 || n < 1 || v[pMute + l] > 0.5f || v[pLock + l] > 0.5f) continue;
            const int k = std::max (1, n / p.asked[l]);
            if (f.lane < 0 || k < f.variations) { f.variations = k; f.lane = l; }
        }
        return f;
    }

    inline std::string baseName (const float* v)
    {
        const int a = std::clamp ((int) v[pAction], 0, (int) kActions - 1);
        std::string s = std::string (kCharacterNames[std::clamp ((int) v[pChar], 0, (int) kCharacters - 1)]) + "_" + kActionFile[a];
        if (familyOf (a) == fMelee) s += std::string ("_") + kWeaponNames[std::clamp ((int) v[pWeapon], 0, (int) kWeapons - 1)];
        return s;
    }

    // one pass of one plan: the mix (gains empty: its limiter gain is written there) or one layer (gains: the mix's)
    inline std::vector<double> pass (const Job& j, const Plan& p, unsigned mask, std::vector<double>& gains, bool layer, long frames, const std::atomic<bool>* cancel)
    {
        auto e = std::make_unique<Engine>();
        float v[kNumParams]; std::memcpy (v, j.v, sizeof (v)); if (layer) v[pCeil] = 200.0f;     // no ceiling of its own
        e->prepare (j.rate); e->setMaster (v); e->reset(); e->laneMask (mask); e->play (p, 1.0, 1, true);
        const long lat = e->latency(), most = layer ? frames : (long) (std::min (j.maxSeconds, p.length + 6.0) * j.rate);
        std::vector<double> out; out.reserve ((size_t) std::max (0l, most) * 2);
        for (long t = 0; t < most + lat; ++t)
        {
            if ((t & 4095) == 0 && cancel != nullptr && cancel->load()) return {};
            double o[8]; e->process (o, false, 0.0);
            if (t < lat) continue;
            double g = 1.0;
            if (layer) g = gains[(size_t) (t - lat)]; else gains.push_back (e->gain());
            out.push_back (o[0] * g); out.push_back (o[1] * g);
            if (! layer && (t & 255) == 0 && e->finished() && t > lat + (long) (0.05 * j.rate)) break;
        }
        return out;
    }

    // all the files, one at a time to `sink` (false from it stops the job); progress 0..1
    inline bool run (const Job& j, const std::function<bool (const File&)>& sink, const std::atomic<bool>* cancel = nullptr, const std::function<void (double)>& progress = {})
    {
        if (j.bank == nullptr) return false;
        const int n = std::clamp (j.count, 1, 64);
        auto p = std::make_unique<Plan>();
        buildPlan (j.v, *j.bank, j.takes, *p);
        std::vector<int> lists[kLanes]; Order order;
        for (int l = 0; l < kLanes; ++l)
        {
            if (j.v[pLock + l] > 0.5f || p->asked[l] < 1) continue;
            lists[l] = orderFor (mix (j.takes.seed[l], 1000u + (std::uint32_t) l), j.takes.take[l], p->asked[l], (int) j.bank->pool (l, j.v[pStand] > 0.5f).size(), n * p->asked[l]);
            order.files[l] = &lists[l]; order.base[l] = j.takes.take[l];
        }
        const std::string base = baseName (j.v);
        for (int i = 0; i < n; ++i)
        {
            Takes t = j.takes; for (int l = 0; l < kLanes; ++l) if (j.v[pLock + l] < 0.5f) t.take[l] += (std::uint32_t) i;
            buildPlan (j.v, *j.bank, t, *p, &order);
            char num[8]; std::snprintf (num, sizeof (num), "_%02d", i + 1);
            std::vector<double> gains;
            auto mixd = pass (j, *p, 0xffffffffu, gains, false, 0, cancel);
            if (cancel != nullptr && cancel->load()) return false;
            // the end: after the last sound over -80 dBFS, with a short fade
            long frames = (long) (mixd.size() / 2);
            while (frames > 1 && std::max (std::abs (mixd[(size_t) (2 * frames - 1)]), std::abs (mixd[(size_t) (2 * frames - 2)])) < 1.0e-4) --frames;
            frames = std::min ((long) (mixd.size() / 2), frames + (long) (0.02 * j.rate));
            auto finish = [&] (const std::vector<double>& a, const std::string& name)
            {
                File f; f.name = name; f.channels = j.mono ? 1 : 2; f.audio.resize ((size_t) frames * (size_t) f.channels);
                const long fade = std::min (frames, (long) (0.015 * j.rate));
                for (long k = 0; k < frames; ++k)
                {
                    const double g = k >= frames - fade ? (double) (frames - 1 - k) / (double) fade : 1.0;
                    const double L = a[(size_t) (2 * k)] * g, R = a[(size_t) (2 * k + 1)] * g;
                    if (j.mono) f.audio[(size_t) k] = (float) (0.5 * (L + R)); else { f.audio[(size_t) (2 * k)] = (float) L; f.audio[(size_t) (2 * k + 1)] = (float) R; }
                }
                return sink (f);
            };
            if (! finish (mixd, base + num)) return false;
            int done = 0, all = 0; for (int l = 0; l < kLanes; ++l) all += p->perLane[l] > 0 ? 1 : 0;
            if (j.layers)
                for (int l = 0; l < kLanes; ++l)
                {
                    if (p->perLane[l] < 1) continue;
                    const auto a = pass (j, *p, 1u << l, gains, true, (long) (mixd.size() / 2), cancel);
                    if (cancel != nullptr && cancel->load()) return false;
                    if (! finish (a, base + num + "_" + kLane[l].file)) return false;
                    if (progress) progress ((i + (double) (++done) / (all + 1)) / n);
                }
            if (progress) progress ((i + 1.0) / n);
        }
        return true;
    }

    // 24-bit PCM
    inline std::vector<std::uint8_t> wavBytes (const File& f, double rate)
    {
        std::vector<std::uint8_t> b;
        auto u16 = [&b] (unsigned v) { b.push_back ((std::uint8_t) v); b.push_back ((std::uint8_t) (v >> 8)); };
        auto u32 = [&b] (std::uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back ((std::uint8_t) (v >> (8 * i))); };
        auto tag = [&b] (const char* s) { for (int i = 0; i < 4; ++i) b.push_back ((std::uint8_t) s[i]); };
        const std::uint32_t data = (std::uint32_t) f.audio.size() * 3u, sr = (std::uint32_t) std::lround (rate), nc = (std::uint32_t) f.channels;
        b.reserve (data + 48);
        tag ("RIFF"); u32 (36u + data + (data & 1u)); tag ("WAVE"); tag ("fmt "); u32 (16); u16 (1); u16 (nc); u32 (sr); u32 (sr * nc * 3u); u16 (nc * 3u); u16 (24);
        tag ("data"); u32 (data);
        for (float x : f.audio)
        {
            const std::int32_t v = (std::int32_t) std::lround (std::clamp (std::isfinite (x) ? (double) x : 0.0, -1.0, 1.0) * 8388607.0);
            b.push_back ((std::uint8_t) v); b.push_back ((std::uint8_t) (v >> 8)); b.push_back ((std::uint8_t) (v >> 16));
        }
        if (data & 1u) b.push_back (0);
        return b;
    }
}
