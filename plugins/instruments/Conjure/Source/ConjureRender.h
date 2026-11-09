#pragma once

// Batch and ladder render (plain C++ plus <filesystem>; run on a background thread).
//
//   renderBatch  (job, ...)  N takes of the current sound: seeds from a start seed, each trimmed, faded, normalised and
//                            written as WAV (16 / 24 bit or 32-bit float), named from a template ({name} {n} {nn}),
//                            plus manifest.csv (file, take, seed, seconds, peak dB).
//   renderLadder (job, ...)  the sound with one RTPC lane at 0 / 25 / 50 / 75 / 100 %, same seed, one file each, plus
//                            ladder.json (the routes of that lane and the file for each step): what you crossfade in Wwise / FMOD.
//
// The sound is described by a parameter vector and the Dsp "extra" text (kit keys, chain, routes), exactly what the plugin
// has; always rendered as the current sound (Chromatic), chain and routes included.

#include "ConjureDsp.h"
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

namespace conjure { namespace render
{
    struct Options
    {
        int count = 8;                  // takes in a batch
        uint32_t seed = 1;              // first seed: take i uses Engine::seedForTake (seed, i)
        double sr = 48000.0;
        int bits = 24;                  // 16, 24 or 32 (float)
        bool stereo = true;
        double maxSeconds = 10.0;
        double trimDb = -60.0;          // the file ends where the sound falls below this (relative to its peak)
        double fadeMs = 15.0;
        bool normalise = true;
        double peakDb = -1.0;
        int note = 60;
        double velocity = 0.8;
        std::string folder;
        std::string name = "conjure_{nn}";   // {name} the sound's name, {n} the take number, {nn} the take number padded
        std::string soundName = "conjure";
    };

    struct Job
    {
        std::vector<float> params;      // kNumParams values
        std::string extra;              // Dsp::saveExtra() text ("" = defaults)
        Options opt;
    };

    struct Item { std::string file; int take = 0; uint32_t seed = 0; double seconds = 0, peakDb = 0, lane = -1; };

    //==========================================================================
    inline std::string sanitise (const std::string& s)
    {
        std::string o;
        for (unsigned char c : s) o += (std::isalnum (c) || c == '_' || c == '-' || c == '.' || c == '(' || c == ')') ? (char) c : '_';
        return o.empty() ? "conjure" : o;
    }

    inline std::string fileName (const std::string& tmpl, int take, int count, const std::string& soundName)
    {
        int width = 2; for (int c = count; c >= 100; c /= 10) ++width;
        char num[16], pad[64];
        std::snprintf (num, sizeof num, "%d", take + 1);
        std::snprintf (pad, sizeof pad, "%0*d", width, take + 1);
        std::string out;
        for (size_t i = 0; i < tmpl.size();)
        {
            if (tmpl.compare (i, 4, "{nn}") == 0) { out += pad; i += 4; }
            else if (tmpl.compare (i, 3, "{n}") == 0) { out += num; i += 3; }
            else if (tmpl.compare (i, 6, "{name}") == 0) { out += soundName; i += 6; }
            else out += tmpl[i++];
        }
        return sanitise (out);
    }

    //==========================================================================
    inline bool writeWav (const std::string& path, const std::vector<float>& frames, int channels, double sr, int bits)
    {
        std::ofstream f (path, std::ios::binary);
        if (! f) return false;
        const bool isFloat = bits == 32;
        const int bytes = bits / 8;
        const uint32_t dataBytes = (uint32_t) (frames.size() * (size_t) bytes);
        auto w32 = [&] (uint32_t x) { for (int i = 0; i < 4; ++i) f.put ((char) ((x >> (8 * i)) & 0xff)); };
        auto w16 = [&] (uint32_t x) { for (int i = 0; i < 2; ++i) f.put ((char) ((x >> (8 * i)) & 0xff)); };
        f.write ("RIFF", 4); w32 (36 + dataBytes); f.write ("WAVE", 4);
        f.write ("fmt ", 4); w32 (16); w16 (isFloat ? 3 : 1); w16 ((uint32_t) channels); w32 ((uint32_t) sr);
        w32 ((uint32_t) (sr * channels * bytes)); w16 ((uint32_t) (channels * bytes)); w16 ((uint32_t) bits);
        f.write ("data", 4); w32 (dataBytes);
        uint32_t rng = 0x1234567u;
        auto rnd = [&] { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (rng >> 8) * (1.0 / 16777216.0); };
        for (float x : frames)
        {
            if (isFloat) { uint32_t u; std::memcpy (&u, &x, 4); w32 (u); continue; }
            const double full = bits == 16 ? 32767.0 : 8388607.0;
            double y = (double) x * full;
            if (bits == 16) y += rnd() - rnd();                 // triangular dither
            const long q = std::max (-(long) full - 1, std::min ((long) full, (long) std::lround (y)));
            const uint32_t u = (uint32_t) q;
            for (int i = 0; i < bytes; ++i) f.put ((char) ((u >> (8 * i)) & 0xff));
        }
        return (bool) f;
    }

    // One take as interleaved frames: latency removed, ended where it falls under trimDb, faded, normalised.
    inline std::vector<float> renderTake (const Job& job, uint32_t seed, const float* paramsOverride, double& peakDbOut)
    {
        const Options& o = job.opt;
        Dsp d; d.prepare (o.sr);
        if (! job.extra.empty()) d.loadExtra (job.extra);
        std::vector<float> v (job.params);
        if (paramsOverride) v.assign (paramsOverride, paramsOverride + kNumParams);
        v[pMode] = 0; v[pTrigger] = 0;
        d.regenerate (seed);
        d.setParams (v.data());
        d.engine().play (0, o.note, o.velocity, seed);

        const int skip = d.getLatencySamples();
        const int total = (int) (o.maxSeconds * o.sr) + skip;
        std::vector<float> l, r; l.reserve ((size_t) total); r.reserve ((size_t) total);
        int quiet = 0;
        for (int i = 0; i < total; ++i)
        {
            double out[sk::MaxOut];
            d.process (0, 0, out);
            if (i >= skip) { l.push_back ((float) out[0]); r.push_back ((float) out[1]); }
            quiet = (std::abs (out[0]) + std::abs (out[1]) < 1.0e-6) ? quiet + 1 : 0;
            if (d.engine().activeVoices() == 0 && quiet > (int) (0.3 * o.sr)) break;
        }
        double pk = 0; for (size_t i = 0; i < l.size(); ++i) pk = std::max (pk, (double) std::max (std::abs (l[i]), std::abs (r[i])));
        peakDbOut = pk > 0 ? 20.0 * std::log10 (pk) : -200.0;
        if (pk <= 0) return {};
        // end where the sound stays under trimDb of its peak
        const double thr = pk * std::pow (10.0, o.trimDb / 20.0);
        size_t end = l.size();
        while (end > 1 && std::max (std::abs (l[end - 1]), std::abs (r[end - 1])) < thr) --end;
        end = std::min (l.size(), end + (size_t) (0.01 * o.sr));
        l.resize (end); r.resize (end);
        const size_t fade = std::min (end, (size_t) (o.fadeMs * 0.001 * o.sr));
        for (size_t i = 0; i < fade; ++i)
        {
            const double g = 0.5 + 0.5 * std::cos (sk::pi * (double) (i + 1) / (double) (fade + 1));
            l[end - fade + i] *= (float) g; r[end - fade + i] *= (float) g;
        }
        const double gain = o.normalise ? std::pow (10.0, o.peakDb / 20.0) / pk : 1.0;
        std::vector<float> out;
        out.reserve (end * (o.stereo ? 2 : 1));
        for (size_t i = 0; i < end; ++i)
        {
            if (o.stereo) { out.push_back ((float) (l[i] * gain)); out.push_back ((float) (r[i] * gain)); }
            else out.push_back ((float) (0.5 * (l[i] + r[i]) * gain));
        }
        if (o.normalise) peakDbOut = o.peakDb;
        return out;
    }

    inline std::vector<Item> renderBatch (const Job& job, std::atomic<float>* progress = nullptr, const std::atomic<bool>* cancel = nullptr)
    {
        std::vector<Item> items;
        const Options& o = job.opt;
        std::error_code ec;
        std::filesystem::create_directories (o.folder, ec);
        for (int i = 0; i < o.count; ++i)
        {
            if (cancel && cancel->load()) break;
            const uint32_t seed = Engine::seedForTake (o.seed, i);
            double pkDb = 0;
            const auto audio = renderTake (job, seed, nullptr, pkDb);
            if (audio.empty()) continue;
            Item it; it.take = i + 1; it.seed = seed; it.peakDb = pkDb;
            it.file = fileName (o.name, i, o.count, sanitise (o.soundName)) + ".wav";
            it.seconds = (double) audio.size() / (o.stereo ? 2 : 1) / o.sr;
            if (writeWav ((std::filesystem::path (o.folder) / it.file).string(), audio, o.stereo ? 2 : 1, o.sr, o.bits)) items.push_back (it);
            if (progress) progress->store ((float) (i + 1) / (float) o.count);
        }
        if (! items.empty())
        {
            std::ofstream m ((std::filesystem::path (o.folder) / "manifest.csv").string());
            m << "file,take,seed,seconds,peak_db\n";
            for (const auto& it : items) { char b[160]; std::snprintf (b, sizeof b, "%s,%d,%u,%.3f,%.2f\n", it.file.c_str(), it.take, (unsigned) it.seed, it.seconds, it.peakDb); m << b; }
        }
        return items;
    }

    inline std::vector<Item> renderLadder (const Job& job, int lane, std::atomic<float>* progress = nullptr, const std::atomic<bool>* cancel = nullptr)
    {
        static const int steps[5] = { 0, 25, 50, 75, 100 };
        std::vector<Item> items;
        const Options& o = job.opt;
        std::error_code ec;
        std::filesystem::create_directories (o.folder, ec);
        lane = std::max (0, std::min (kLanes - 1, lane));
        Dsp probe; probe.prepare (8000.0);
        if (! job.extra.empty()) probe.loadExtra (job.extra);
        probe.setParams (job.params.data());
        const uint32_t seed = Engine::seedForTake (o.seed, 0);
        for (int s = 0; s < 5; ++s)
        {
            if (cancel && cancel->load()) break;
            std::vector<float> v (job.params);
            v[laneParam (lane)] = (float) steps[s];
            double pkDb = 0;
            const auto audio = renderTake (job, seed, v.data(), pkDb);
            if (audio.empty()) continue;
            Item it; it.take = s + 1; it.seed = seed; it.peakDb = pkDb; it.lane = steps[s];
            char nm[96]; std::snprintf (nm, sizeof nm, "_lane%d_%03d", lane + 1, steps[s]);
            it.file = sanitise (o.soundName) + nm + ".wav";
            it.seconds = (double) audio.size() / (o.stereo ? 2 : 1) / o.sr;
            if (writeWav ((std::filesystem::path (o.folder) / it.file).string(), audio, o.stereo ? 2 : 1, o.sr, o.bits)) items.push_back (it);
            if (progress) progress->store ((float) (s + 1) / 5.0f);
        }
        if (! items.empty())
        {
            std::ofstream j ((std::filesystem::path (o.folder) / (sanitise (o.soundName) + "_ladder.json")).string());
            j << "{\n  \"sound\": \"" << sanitise (o.soundName) << "\",\n  \"lane\": " << lane + 1 << ",\n  \"routes\": [\n";
            const RtpcDef& rt = probe.rtpcDef();
            bool first = true;
            for (int k = 0; k < rt.n; ++k)
            {
                const Route& r = rt.r[k];
                if (r.lane != lane || ! isRouteTarget (r.target)) continue;
                char b[256];
                std::snprintf (b, sizeof b, "%s    { \"parameter\": \"%s\", \"from\": %.4f, \"to\": %.4f, \"curve\": \"%s\" }", first ? "" : ",\n",
                               params()[r.target].id, (double) routeValue ({ r.lane, r.target, r.lo, r.hi, cLinear }, 0.0), (double) routeValue ({ r.lane, r.target, r.lo, r.hi, cLinear }, 1.0), kCurveNames[r.curve]);
                j << b; first = false;
            }
            j << "\n  ],\n  \"files\": [\n";
            for (size_t k = 0; k < items.size(); ++k)
                j << "    { \"value\": " << items[k].lane << ", \"file\": \"" << items[k].file << "\" }" << (k + 1 < items.size() ? ",\n" : "\n");
            j << "  ]\n}\n";
        }
        return items;
    }
}}
