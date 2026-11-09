#pragma once

// Batch and ladder render (plain C++ plus <filesystem>; run on a background thread).
//
//   renderBatch  (job, ...)  N takes of the current sound: seeds from a start seed, each trimmed, faded, normalised and
//                            written as WAV (16 / 24 bit or 32-bit float), named from a template ({name} {n} {nn}),
//                            plus manifest.csv (file, take, seed, seconds, peak dB).
//   renderLadder (job, ...)  the sound with one RTPC lane at 0 / 25 / 50 / 75 / 100 %, same seed, one file each, plus
//                            ladder.json (the routes of that lane and the file for each step): what you crossfade in Wwise / FMOD.
//   renderSwitches (job)     one file for every combination of the switch states in use, plus switches.json.
//   renderLoops (job)        the sound held and cut into a seamless loop (crossfaded, with a loop marker in the WAV).
//
// Every render can be stereo, mono, 5.1 or 7.1 (one multichannel WAV, or one mono WAV per speaker).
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
        // v2
        int layout = 0;                 // 0 stereo (or mono), 1 5.1, 2 7.1 (L R C LFE Ls Rs [Lsr Rsr])
        bool splitSpeakers = false;     // surround: one mono file per speaker instead of one multichannel file
        double lfe = 0.0;               // surround: LFE amount 0..1
        double loopSeconds = 4.0;       // loop render: length of the loop
        double loopFadeMs = 250.0;      // loop render: how much of its end is crossfaded into its start
    };

    struct Job
    {
        std::vector<float> params;      // kNumParams values
        std::string extra;              // Dsp::saveExtra() text ("" = defaults)
        std::vector<float> feed;        // the Feed sample (mono), if a layer plays it
        double feedSr = 48000.0;
        Options opt;
    };

    struct Item { std::string file; int take = 0; uint32_t seed = 0; double seconds = 0, peakDb = 0, lane = -1; int swA = -1, swB = -1; };

    inline int channelsOf (const Options& o) { return o.layout == 2 ? 8 : (o.layout == 1 ? 6 : (o.stereo ? 2 : 1)); }
    inline const char* speakerName (int c)
    {
        static const char* n[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
        return n[c < 0 || c > 7 ? 0 : c];
    }

    //==========================================================================
    inline std::string sanitise (const std::string& s)
    {
        std::string o;
        for (unsigned char c : s) o += (std::isalnum (c) || c == '_' || c == '-' || c == '.' || c == '(' || c == ')') ? (char) c : '_';
        return o.empty() ? "conjure" : o;
    }

    inline std::string fileName (const std::string& tmpl, int take, int count, const std::string& soundName)
    {
        int width = 2; for (int c = count; c >= 100 && width < 9; c /= 10) ++width;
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
    // `loopFrames` > 0 adds a sampler chunk that marks the whole file as one loop (what game engines and samplers read).
    inline bool writeWav (const std::string& path, const std::vector<float>& frames, int channels, double sr, int bits, int loopFrames = 0)
    {
        std::ofstream f (path, std::ios::binary);
        if (! f) return false;
        const bool isFloat = bits == 32;
        const bool ext = channels > 2;                    // more than two channels: the extensible format with a speaker mask
        const int bytes = bits / 8;
        const uint32_t dataBytes = (uint32_t) (frames.size() * (size_t) bytes);
        const uint32_t fmtBytes = ext ? 40u : 16u, smplBytes = loopFrames > 0 ? 60u : 0u;
        auto w32 = [&] (uint32_t x) { for (int i = 0; i < 4; ++i) f.put ((char) ((x >> (8 * i)) & 0xff)); };
        auto w16 = [&] (uint32_t x) { for (int i = 0; i < 2; ++i) f.put ((char) ((x >> (8 * i)) & 0xff)); };
        f.write ("RIFF", 4); w32 (4 + 8 + fmtBytes + 8 + dataBytes + (smplBytes ? 8 + smplBytes : 0)); f.write ("WAVE", 4);
        f.write ("fmt ", 4); w32 (fmtBytes); w16 (ext ? 0xFFFEu : (isFloat ? 3u : 1u)); w16 ((uint32_t) channels); w32 ((uint32_t) sr);
        w32 ((uint32_t) (sr * channels * bytes)); w16 ((uint32_t) (channels * bytes)); w16 ((uint32_t) bits);
        if (ext)
        {
            w16 (22); w16 ((uint32_t) bits); w32 (channels == 8 ? 0x63Fu : 0x3Fu);      // 7.1: FL FR FC LFE BL BR SL SR; 5.1: FL FR FC LFE BL BR
            static const unsigned char tail[14] = { 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71 };
            w16 (isFloat ? 3u : 1u); f.write ((const char*) tail, 14);
        }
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
        if (smplBytes)
        {
            f.write ("smpl", 4); w32 (smplBytes);
            w32 (0); w32 (0); w32 ((uint32_t) (1.0e9 / sr)); w32 (60); w32 (0); w32 (0); w32 (0); w32 (1); w32 (0);
            w32 (0); w32 (0); w32 (0); w32 ((uint32_t) (loopFrames - 1)); w32 (0); w32 (0);
        }
        return (bool) f;
    }

    // In a 7.1 file the kit's order (.. Ls Rs Lsr Rsr = sides, then rears) becomes the WAV order (.. BL BR SL SR).
    inline int wavChannel (int c, int channels) { return channels == 8 && c >= 4 ? (c < 6 ? c + 2 : c - 2) : c; }

    // The engine for one render: the sound, what is saved beside it, and the Feed sample.
    inline void setUp (Dsp& d, const Job& job, const std::vector<float>& v, uint32_t seed)
    {
        const Options& o = job.opt;
        d.prepare (o.sr);
        if (! job.extra.empty()) d.loadExtra (job.extra);
        if (! job.feed.empty())
        {
            // to the engine's rate (linear: this is a source to be mangled, not a master)
            const double ratio = job.feedSr / o.sr;
            const int n = std::min (d.memSlotCap(), (int) ((double) job.feed.size() / ratio));
            std::vector<float> f ((size_t) std::max (0, n));
            for (int i = 0; i < n; ++i)
            {
                const double pos = i * ratio; const size_t k = (size_t) pos; const double fr = pos - (double) k;
                f[(size_t) i] = (float) (job.feed[k] + ((k + 1 < job.feed.size() ? job.feed[k + 1] : 0.0f) - job.feed[k]) * fr);
            }
            d.setFeedAudio (f.data(), n);
        }
        d.setOutput (o.layout == 2 ? sk::OutMode::surround71 : (o.layout == 1 ? sk::OutMode::surround51 : sk::OutMode::stereo), o.lfe);
        d.regenerate (seed);
        d.setParams (v.data());
    }

    // One take as interleaved frames (channelsOf (opt) channels): latency removed, ended where it falls under
    // trimDb, faded, normalised.
    inline std::vector<float> renderTake (const Job& job, uint32_t seed, const float* paramsOverride, double& peakDbOut)
    {
        const Options& o = job.opt;
        std::vector<float> v (job.params);
        if (paramsOverride) v.assign (paramsOverride, paramsOverride + kNumParams);
        v[pMode] = 0; v[pTrigger] = 0; v[pRepeat] = 0; v[pAudioTrig] = 0;
        const bool loop = v[pLoop] > 0.5f;
        Dsp d;
        setUp (d, job, v, seed);
        d.play (o.note, o.velocity, seed);

        const int nch = channelsOf (o), src = o.layout == 0 ? 2 : nch;
        const int skip = d.getLatencySamples();
        const int total = (int) (o.maxSeconds * o.sr) + skip;
        const int stopAt = (int) (std::min (o.maxSeconds * 0.5, 4.0) * o.sr);       // a Loop sound is stopped here, so the take ends
        std::vector<float> a; a.reserve ((size_t) total * (size_t) src);
        int quiet = 0;
        for (int i = 0; i < total; ++i)
        {
            if (loop && i == stopAt) d.midiEvent (sk::inst::allOff, 1, 0, 0);
            if ((i & 63) == 0) d.setParams (v.data());
            double out[sk::MaxOut];
            d.process (0, 0, out);
            double m = 0; for (int c = 0; c < src; ++c) m = std::max (m, std::abs (out[c]));
            if (i >= skip) for (int c = 0; c < src; ++c) a.push_back ((float) out[c]);
            quiet = m < 1.0e-6 ? quiet + 1 : 0;
            if (d.engine().activeVoices() == 0 && quiet > (int) (0.3 * o.sr)) break;
        }
        size_t frames = a.size() / (size_t) src;
        auto peakAt = [&] (size_t i) { float m = 0; for (int c = 0; c < src; ++c) m = std::max (m, std::abs (a[i * (size_t) src + (size_t) c])); return (double) m; };
        double pk = 0; for (size_t i = 0; i < frames; ++i) pk = std::max (pk, peakAt (i));
        peakDbOut = pk > 0 ? 20.0 * std::log10 (pk) : -200.0;
        if (pk <= 0) return {};
        // end where the sound stays under trimDb of its peak
        const double thr = pk * std::pow (10.0, o.trimDb / 20.0);
        size_t end = frames;
        while (end > 1 && peakAt (end - 1) < thr) --end;
        end = std::min (frames, end + (size_t) (0.01 * o.sr));
        const size_t fade = std::min (end, (size_t) (o.fadeMs * 0.001 * o.sr));
        const double gain = o.normalise ? std::pow (10.0, o.peakDb / 20.0) / pk : 1.0;
        std::vector<float> out;
        out.reserve (end * (size_t) nch);
        for (size_t i = 0; i < end; ++i)
        {
            double g = gain;
            if (i >= end - fade) g *= 0.5 + 0.5 * std::cos (sk::pi * (double) (i - (end - fade) + 1) / (double) (fade + 1));
            const float* fr = &a[i * (size_t) src];
            if (o.layout == 0 && ! o.stereo) out.push_back ((float) (0.5 * (fr[0] + fr[1]) * g));
            else for (int c = 0; c < nch; ++c) out.push_back ((float) (fr[c] * g));
        }
        if (o.normalise) peakDbOut = o.peakDb;
        return out;
    }

    // Writes one take: a stereo / mono / multichannel WAV, or one mono WAV per speaker. Returns the file name
    // (for split files: the name with {spk} where the speaker goes), "" if nothing could be written.
    inline std::string writeTake (const Options& o, const std::string& base, const std::vector<float>& audio, int loopFrames = 0)
    {
        const int nch = channelsOf (o);
        const auto dir = std::filesystem::path (o.folder);
        if (nch > 2 && o.splitSpeakers)
        {
            const size_t frames = audio.size() / (size_t) nch;
            std::vector<float> mono (frames);
            for (int c = 0; c < nch; ++c)
            {
                for (size_t i = 0; i < frames; ++i) mono[i] = audio[i * (size_t) nch + (size_t) c];
                if (! writeWav ((dir / (base + "_" + speakerName (c) + ".wav")).string(), mono, 1, o.sr, o.bits, loopFrames)) return {};
            }
            return base + "_{spk}.wav";
        }
        if (nch == 8)
        {
            std::vector<float> re (audio.size());
            const size_t frames = audio.size() / 8;
            for (size_t i = 0; i < frames; ++i) for (int c = 0; c < 8; ++c) re[i * 8 + (size_t) wavChannel (c, 8)] = audio[i * 8 + (size_t) c];
            return writeWav ((dir / (base + ".wav")).string(), re, 8, o.sr, o.bits, loopFrames) ? base + ".wav" : std::string();
        }
        return writeWav ((dir / (base + ".wav")).string(), audio, nch, o.sr, o.bits, loopFrames) ? base + ".wav" : std::string();
    }

    inline std::vector<Item> renderBatch (const Job& job, std::atomic<float>* progress = nullptr, const std::atomic<bool>* cancel = nullptr)
    {
        std::vector<Item> items;
        const Options& o = job.opt;
        std::error_code ec;
        std::filesystem::create_directories (o.folder, ec);
        const int nch = channelsOf (o);
        for (int i = 0; i < o.count; ++i)
        {
            if (cancel && cancel->load()) break;
            const uint32_t seed = Engine::seedForTake (o.seed, i);
            double pkDb = 0;
            const auto audio = renderTake (job, seed, nullptr, pkDb);
            if (audio.empty()) continue;
            Item it; it.take = i + 1; it.seed = seed; it.peakDb = pkDb;
            it.file = writeTake (o, fileName (o.name, i, o.count, sanitise (o.soundName)), audio);
            it.seconds = (double) audio.size() / nch / o.sr;
            if (! it.file.empty()) items.push_back (it);
            if (progress) progress->store ((float) (i + 1) / (float) o.count);
        }
        if (! items.empty())
        {
            std::ofstream m ((std::filesystem::path (o.folder) / "manifest.csv").string());
            m << "file,take,seed,seconds,peak_db\n";
            for (const auto& it : items)
            {
                char b[64]; std::snprintf (b, sizeof b, ",%d,%u,%.3f,%.2f\n", it.take, (unsigned) it.seed, it.seconds, it.peakDb);
                m << it.file << b;
            }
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
        const int nch = channelsOf (o);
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
            it.file = writeTake (o, sanitise (o.soundName) + nm, audio);
            it.seconds = (double) audio.size() / nch / o.sr;
            if (! it.file.empty()) items.push_back (it);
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

    //==========================================================================
    // Switch matrix: the sound once for every combination of the switch states that are in use, same seed,
    // plus <name>_switches.json (which file belongs to which states): a switch container for Wwise / FMOD.
    inline std::vector<Item> renderSwitches (const Job& job, std::atomic<float>* progress = nullptr, const std::atomic<bool>* cancel = nullptr)
    {
        std::vector<Item> items;
        const Options& o = job.opt;
        std::error_code ec;
        std::filesystem::create_directories (o.folder, ec);
        Dsp probe; probe.prepare (8000.0);
        if (! job.extra.empty()) probe.loadExtra (job.extra);
        probe.setParams (job.params.data());
        const SwitchDef sw = probe.switchDef();
        const int na = switchUsed (sw, 0) ? kSwStates : 1, nb = switchUsed (sw, 1) ? kSwStates : 1;
        if (na == 1 && nb == 1) return items;
        const uint32_t seed = Engine::seedForTake (o.seed, 0);
        const int nch = channelsOf (o);
        for (int a = 0; a < na; ++a)
            for (int b = 0; b < nb; ++b)
            {
                if (cancel && cancel->load()) return items;
                std::vector<float> v (job.params);
                if (na > 1) v[pSwitchA] = (float) a;
                if (nb > 1) v[pSwitchB] = (float) b;
                double pkDb = 0;
                const auto audio = renderTake (job, seed, v.data(), pkDb);
                if (progress) progress->store ((float) (a * nb + b + 1) / (float) (na * nb));
                if (audio.empty()) continue;
                Item it; it.take = a * nb + b + 1; it.seed = seed; it.peakDb = pkDb;
                it.swA = na > 1 ? a : -1; it.swB = nb > 1 ? b : -1;
                std::string nm = sanitise (o.soundName);
                if (na > 1) nm += "_" + sanitise (switchStateName (sw.set[0], a));
                if (nb > 1) nm += "_" + sanitise (switchStateName (sw.set[1], b));
                it.file = writeTake (o, nm, audio);
                it.seconds = (double) audio.size() / nch / o.sr;
                if (! it.file.empty()) items.push_back (it);
            }
        if (! items.empty())
        {
            std::ofstream j ((std::filesystem::path (o.folder) / (sanitise (o.soundName) + "_switches.json")).string());
            j << "{\n  \"sound\": \"" << sanitise (o.soundName) << "\",\n  \"switches\": [";
            bool first = true;
            for (int s = 0; s < kSwitches; ++s)
            {
                if ((s == 0 ? na : nb) == 1) continue;
                j << (first ? "\n" : ",\n") << "    { \"name\": \"" << (s == 0 ? "A" : "B") << "\", \"kind\": \"" << kSwitchSets[sw.set[s]] << "\", \"states\": [";
                for (int st = 0; st < kSwStates; ++st) j << (st ? ", " : "") << "\"" << switchStateName (sw.set[s], st) << "\"";
                j << "] }"; first = false;
            }
            j << "\n  ],\n  \"files\": [\n";
            for (size_t k = 0; k < items.size(); ++k)
            {
                j << "    { ";
                if (items[k].swA >= 0) j << "\"A\": \"" << switchStateName (sw.set[0], items[k].swA) << "\", ";
                if (items[k].swB >= 0) j << "\"B\": \"" << switchStateName (sw.set[1], items[k].swB) << "\", ";
                j << "\"file\": \"" << items[k].file << "\" }" << (k + 1 < items.size() ? ",\n" : "\n");
            }
            j << "  ]\n}\n";
        }
        return items;
    }

    //==========================================================================
    // Seamless loop: the sound held (whatever its Gate / Loop setting), a stretch of it cut once it has settled,
    // and the end crossfaded into the start (equal power), so the file repeats without a seam. The WAV carries
    // a loop marker. One file per take (o.count), named <name>_loop_{nn}.
    inline std::vector<float> renderLoopTake (const Job& job, uint32_t seed, double& peakDbOut)
    {
        const Options& o = job.opt;
        std::vector<float> v (job.params);
        v[pMode] = 0; v[pTrigger] = 0; v[pRepeat] = 0; v[pAudioTrig] = 0; v[pLoop] = 1;
        Dsp d;
        setUp (d, job, v, seed);
        d.play (o.note, o.velocity, seed);

        // let every layer finish its delay and attack first (and the room fill up)
        double pre = 0.5;
        for (int l = 0; l < kLayers; ++l)
            if ((int) std::lround (v[pl (l, lGen)]) != gOff) pre = std::max (pre, (v[pl (l, lDelay)] + v[pl (l, lAttack)]) * 0.001 + 0.5);
        pre = std::min (pre, 6.0);
        const int nch = channelsOf (o), src = o.layout == 0 ? 2 : nch;
        const size_t L = (size_t) std::max (0.25 * o.sr, o.loopSeconds * o.sr);
        const size_t X = std::min (L / 2, (size_t) (std::max (5.0, o.loopFadeMs) * 0.001 * o.sr));
        const size_t skip = (size_t) d.getLatencySamples() + (size_t) (pre * o.sr);
        std::vector<float> a ((L + X) * (size_t) src);
        for (size_t i = 0; i < skip + L + X; ++i)
        {
            if ((i & 63) == 0) d.setParams (v.data());
            double out[sk::MaxOut];
            d.process (0, 0, out);
            if (i >= skip) for (int c = 0; c < src; ++c) a[(i - skip) * (size_t) src + (size_t) c] = (float) out[c];
        }
        for (size_t i = 0; i < X; ++i)
        {
            const double t = ((double) i + 0.5) / (double) X;
            const double gi = std::sin (t * 1.5707963), go = std::cos (t * 1.5707963);
            for (int c = 0; c < src; ++c)
                a[i * (size_t) src + (size_t) c] = (float) (a[i * (size_t) src + (size_t) c] * gi + a[(L + i) * (size_t) src + (size_t) c] * go);
        }
        a.resize (L * (size_t) src);
        double pk = 0; for (float x : a) pk = std::max (pk, (double) std::abs (x));
        peakDbOut = pk > 0 ? 20.0 * std::log10 (pk) : -200.0;
        if (pk <= 0) return {};
        const double gain = o.normalise ? std::pow (10.0, o.peakDb / 20.0) / pk : 1.0;
        std::vector<float> out; out.reserve (L * (size_t) nch);
        for (size_t i = 0; i < L; ++i)
        {
            const float* fr = &a[i * (size_t) src];
            if (o.layout == 0 && ! o.stereo) out.push_back ((float) (0.5 * (fr[0] + fr[1]) * gain));
            else for (int c = 0; c < nch; ++c) out.push_back ((float) (fr[c] * gain));
        }
        if (o.normalise) peakDbOut = o.peakDb;
        return out;
    }

    inline std::vector<Item> renderLoops (const Job& job, std::atomic<float>* progress = nullptr, const std::atomic<bool>* cancel = nullptr)
    {
        std::vector<Item> items;
        const Options& o = job.opt;
        std::error_code ec;
        std::filesystem::create_directories (o.folder, ec);
        const int nch = channelsOf (o);
        for (int i = 0; i < o.count; ++i)
        {
            if (cancel && cancel->load()) break;
            const uint32_t seed = Engine::seedForTake (o.seed, i);
            double pkDb = 0;
            const auto audio = renderLoopTake (job, seed, pkDb);
            if (progress) progress->store ((float) (i + 1) / (float) o.count);
            if (audio.empty()) continue;
            Item it; it.take = i + 1; it.seed = seed; it.peakDb = pkDb;
            it.file = writeTake (o, fileName (sanitise (o.soundName) + "_loop_{nn}", i, o.count, sanitise (o.soundName)), audio, (int) (audio.size() / (size_t) nch));
            it.seconds = (double) audio.size() / nch / o.sr;
            if (! it.file.empty()) items.push_back (it);
        }
        return items;
    }
}}
