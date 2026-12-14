#pragma once

// Carrion's offline renders for the export card (no JUCE, so the tests run them too). The window runs them on a
// background thread (SkRender.h Renderer) on a private engine and writes the files; nothing here touches the
// playing engine.
//  - renderShot: one play of a pad, start to finish, in stereo. A pad with a loop is held for a while, then let go,
//    so its release action (a hover that lands) is part of the file.
//  - renderLoop: the pad's loop layers only, held, cut into a seamless loop. A loop with a stroke (a hovering wing)
//    is cut to a whole number of strokes and closed with a short equal-gain crossfade; a loop with no fixed period
//    (a scramble, a slither, a skitter, a rattle) is cut where its level runs on evenly and closed with an equal-power
//    crossfade. Either way the last sample
//    leads into the first as any sample leads into the next.
//  - ladderPad: the pad with every layer's Size or Effort moved by one of five steps (-0.3 to +0.3 around its own value).
//  - fileStem / fileName: "Dragon takeoff" -> "Carrion_DragonTakeoff_03.wav".

#include <atomic>
#include <string>
#include <vector>
#include "CarrionEngine.h"

namespace crn::render
{
    // the latency of the engine's own output against a trigger at the start of a block (the limiter's look-ahead)
    inline int latencyOf (const Engine& e) { return e.latency() - kBlk; }

    inline void startPad (Engine& e, const Pad& pad, const Master& m, std::uint32_t seed, double vel)
    {
        e.bank.pads[0] = pad;
        e.p = m;
        e.setFormat (fmtStereo);
        e.reset();
        e.trigger (0, vel, seed | 1u, 0, 36);
    }

    // one play of the pad: the loops held for holdSec, then released; ends when the sound has died away (or at maxSec)
    inline bool renderShot (Engine& e, const Pad& pad, const Master& m, std::uint32_t seed, double vel, double holdSec, double maxSec,
                            std::vector<float>& L, std::vector<float>& R, const std::atomic<bool>* cancel = nullptr)
    {
        const double sr = e.rate();
        startPad (e, pad, m, seed, vel);
        const int lat = latencyOf (e);
        const long relBlock = pad.hasLoop() ? (long) (holdSec * sr) / kBlk : -1;
        const long maxBlocks = (long) (maxSec * sr) / kBlk + 1;
        L.clear(); R.clear();
        long skip = lat, quiet = 0, quietNeed = (long) (0.25 * sr);
        for (long b = 0; b < maxBlocks; ++b)
        {
            if (cancel != nullptr && (b & 255) == 0 && cancel->load()) return false;
            if (b == relBlock) e.release (36, 0);
            e.block();
            for (int i = 0; i < kBlk; ++i)
            {
                if (skip > 0) { --skip; continue; }
                const double l = e.outBlk[i][0], r = e.outBlk[i][1];
                L.push_back ((float) l); R.push_back ((float) r);
                quiet = (std::abs (l) < 1.0e-4 && std::abs (r) < 1.0e-4) ? quiet + 1 : 0;
            }
            if (b > relBlock && e.activeCount() == 0 && quiet > quietNeed) break;
        }
        // trim the silent end, then a 10 ms fade
        size_t end = L.size();
        while (end > 1 && std::abs (L[end - 1]) < 1.0e-4f && std::abs (R[end - 1]) < 1.0e-4f) --end;
        end = std::min (L.size(), end + (size_t) (0.02 * sr));
        L.resize (end); R.resize (end);
        const size_t fade = std::min (end, (size_t) (0.01 * sr));
        for (size_t i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; L[end - 1 - i] *= g; R[end - 1 - i] *= g; }
        return ! L.empty();
    }

    // the pad's loop layers only (false if it has none)
    inline bool loopPart (const Pad& in, Pad& out)
    {
        out = in; out.n = 0;
        for (int l = 0; l < in.n && l < kLayers; ++l) if (in.L[l].on && in.L[l].loop()) out.L[out.n++] = in.L[l];
        return out.n > 0;
    }

    struct LoopInfo { double period = 0.0; long length = 0, fade = 0; };

    // a seamless loop of about targetSec seconds
    inline bool renderLoop (Engine& e, const Pad& pad, const Master& m, std::uint32_t seed, double vel, double targetSec,
                            std::vector<float>& L, std::vector<float>& R, LoopInfo* info = nullptr, const std::atomic<bool>* cancel = nullptr)
    {
        Pad lp;
        if (! loopPart (pad, lp)) return false;
        const double sr = e.rate();
        startPad (e, lp, m, seed, vel);
        e.block();
        double P = 0.0;
        for (int k = 0; k < 8 && P <= 0.0; ++k) { P = e.heldLoopPeriod(); if (P <= 0.0) e.block(); }
        // the warm-up: the loop settles and the Hall fills (every layer's own Delay too)
        double maxDelay = 0.0; for (int l = 0; l < lp.n; ++l) maxDelay = std::max (maxDelay, (double) lp.L[l].dly * 0.001 * 1.15);
        const long warm = (long) ((2.0 + maxDelay) * sr);
        long len = (long) (targetSec * sr);
        if (P > 0.0) { const double k = std::max (1.0, std::round (targetSec / P)); len = (long) std::llround (k * P * sr); }
        const long X = std::min ((long) (0.3 * sr), len / 3);
        const long need = warm + len + X;
        std::vector<float> a, b; a.reserve ((size_t) need); b.reserve ((size_t) need);
        // render from the start again so the timing is exact: the engine is restarted with the same seed
        startPad (e, lp, m, seed, vel);
        long sk = latencyOf (e);
        for (long bk = 0; (long) a.size() < need; ++bk)
        {
            if (cancel != nullptr && (bk & 255) == 0 && cancel->load()) return false;
            e.block();
            for (int i = 0; i < kBlk; ++i)
            {
                if (sk > 0) { --sk; continue; }
                a.push_back ((float) e.outBlk[i][0]); b.push_back ((float) e.outBlk[i][1]);
            }
        }
        const bool periodic = P > 0.0;
        if (! periodic)
        {
            // a loop with no stroke is cut where its level runs on most evenly (within the last quarter second of the
            // length asked for), so the seam does not fall between a burst and a lull
            const long w = (long) (0.05 * sr), step = std::max (1L, (long) (0.005 * sr));
            auto en = [&] (long from) { double s = 1e-12; for (long i = from; i < from + w; ++i) s += (double) a[(size_t) i] * a[(size_t) i] + (double) b[(size_t) i] * b[(size_t) i]; return s; };
            long best = len; double bestD = 1e30;
            for (long c = len; c >= std::max (X + 2 * w, len - (long) (0.25 * sr)); c -= step)
            {
                const double e0 = en (warm + c - w), e1 = en (warm + c);
                // and never right on an onset: the step from the last sample into the first stays within the local level
                const double rms = std::sqrt ((e0 + e1) / (4.0 * (double) w));
                const size_t k = (size_t) (warm + c);
                if (std::abs (a[k] - a[k - 1]) > rms || std::abs (b[k] - b[k - 1]) > rms) continue;
                const double d = std::abs (10.0 * std::log10 (e0 / e1));
                if (d < bestD - 1e-9) { bestD = d; best = c; }
            }
            len = best;
        }
        L.assign ((size_t) len, 0.0f); R.assign ((size_t) len, 0.0f);
        for (long i = 0; i < len; ++i)
        {
            const size_t s = (size_t) (warm + i);
            if (i < X)
            {
                const double t = (double) i / (double) X;
                double gi, go;
                if (periodic) { gi = 0.5 - 0.5 * std::cos (kPi * t); go = 1.0 - gi; }        // equal gain: the two sides are in step
                else { gi = std::sin (0.5 * kPi * t); go = std::cos (0.5 * kPi * t); }     // equal power: the two sides are unrelated
                const size_t o = (size_t) (warm + len + i);
                L[(size_t) i] = (float) (a[s] * gi + a[o] * go); R[(size_t) i] = (float) (b[s] * gi + b[o] * go);
            }
            else { L[(size_t) i] = a[s]; R[(size_t) i] = b[s]; }
        }
        if (info != nullptr) { info->period = P; info->length = len; info->fade = X; }
        return true;
    }

    // a step of the ladder (0..4): every layer's Size (or Effort) moved by -0.3, -0.15, 0, +0.15, +0.3
    inline Pad ladderPad (const Pad& in, bool effort, int step)
    {
        Pad p = in;
        const float d = 0.15f * (float) (clampv (step, 0, 4) - 2);
        for (int l = 0; l < p.n && l < kLayers; ++l)
        {
            float& v = effort ? p.L[l].effort : p.L[l].size;
            v = clampv (v + d, 0.0f, 1.0f);
        }
        return p;
    }

    // "Dragon takeoff" -> "DragonTakeoff": letters and digits, each word capitalised (anything else dropped)
    inline std::string fileStem (const char* name)
    {
        std::string o; bool up = true;
        for (const char* c = name; c != nullptr && *c != 0; ++c)
        {
            const char ch = *c;
            const bool alnum = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
            if (! alnum) { up = true; continue; }
            o += (up && ch >= 'a' && ch <= 'z') ? (char) (ch - 'a' + 'A') : ch;
            up = false;
        }
        if (o.empty()) o = "Pad";
        return o.substr (0, 40);
    }
    inline std::string twoDigits (int n) { std::string s; if (n < 10) s += '0'; s += std::to_string (n); return s; }
    // "Carrion_DragonTakeoff_03.wav", "Carrion_DragonHover_Loop.wav", "Carrion_DragonTakeoff_Size2.wav"
    inline std::string fileName (const char* padName, const std::string& tag) { return "Carrion_" + fileStem (padName) + "_" + tag + ".wav"; }
}
