#pragma once

// The text file that goes with an exported ladder: what is needed to rebuild the blend in Wwise or FMOD. Plain C++.

#include "GradientDsp.h"
#include <cstdarg>
#include <cstdio>
#include <string>

namespace grd
{
    inline void line (std::string& s, const char* fmt, ...)
    {
        char b[600]; va_list a; va_start (a, fmt); std::vsnprintf (b, sizeof b, fmt, a); va_end (a);
        s += b; s += "\r\n";
    }

    // The number in a loop's name: its place on the ladder, 000 to 100.
    inline int intensityOf (const Loop& l) { return (int) std::lround (l.x * 100.0); }
    inline std::string loopName (const Loop& l) { char b[40]; std::snprintf (b, sizeof b, l.between > 0 ? "Int%03d_step" : "Int%03d", intensityOf (l)); return b; }

    inline std::string notes (const Set& s, const Ladder& ld, const std::string& base, const std::vector<std::string>& files, const std::string& sweepName)
    {
        std::string t;
        const int n = (int) s.loops.size();
        line (t, "%s: %d loops made with Gradient (Audio Summoner)", base.c_str(), n);
        line (t, "%.0f Hz, 24 bit, stereo. Every loop is exactly %d samples (%.3f s) and loops from its last sample to its first.", s.sr, s.length, s.length / s.sr);
        line (t, "The ladder runs from 0 (lowest) to 100 (highest): the game parameter, called Intensity here.");
        line (t, "Levels are already in the files: leave every loop at 0 dB.");
        line (t, "");
        line (t, "LOOPS");
        line (t, "  %-44s %9s   %-17s %-17s %-17s %s", "file", "Intensity", "fades in", "alone", "fades out", "heard pitch");
        const double half = 0.5 * std::min (1.0, ld.overlap);
        for (int i = 0; i < n; ++i)
        {
            const auto& l = s.loops[(size_t) i];
            char a[40] = "-", b[40], c[40] = "-", p[40] = "none";
            double from = 0, to = 100;
            if (i > 0)
            {
                const double x0 = s.loops[(size_t) i - 1].x, d = l.x - x0;
                from = 100 * (x0 + (0.5 + half) * d); std::snprintf (a, sizeof a, "%.1f to %.1f", 100 * (x0 + (0.5 - half) * d), from);
            }
            if (i + 1 < n)
            {
                const double d = s.loops[(size_t) i + 1].x - l.x;
                to = 100 * (l.x + (0.5 - half) * d); std::snprintf (c, sizeof c, "%.1f to %.1f", to, 100 * (l.x + (0.5 + half) * d));
            }
            if (to - from > 0.05) std::snprintf (b, sizeof b, "%.1f to %.1f", from, to); else std::snprintf (b, sizeof b, "at %.1f", 100 * l.x);
            if (l.hz > 0) std::snprintf (p, sizeof p, "%.1f Hz", l.hz * std::pow (2.0, ld.rise * l.x / 12));
            line (t, "  %-44s %9.1f   %-17s %-17s %-17s %s", files[(size_t) i].c_str(), 100 * l.x, a, b, c, p);
        }
        line (t, "");
        line (t, "CROSSFADES");
        line (t, "  How alike two neighbours are decides the curve: 1 = the same (use a linear fade), 0 = unrelated (use constant power).");
        for (int i = 0; i + 1 < n; ++i)
        {
            const double r = s.rho[(size_t) i]; double g[3][2];
            // (the shape itself: at a quarter, a half and three quarters of the fade)
            for (int k = 0; k < 3; ++k) { const double f = 0.25 * (k + 1); if (ld.law == lawLinear) { g[k][0] = 1 - f; g[k][1] = f; } else fadeGains (f, ld.law == lawAuto ? r : 0.0, g[k][0], g[k][1]); }
            const char* use = ld.law == lawLinear ? "linear" : ld.law == lawPower ? "constant power (sine)" : r > 0.6 ? "linear" : r < 0.25 ? "constant power (sine)" : "between linear and constant power";
            line (t, "  %03d to %03d: alike %.2f, %s. Fading in at 25 / 50 / 75 %% of the fade: %.1f / %.1f / %.1f dB (the one fading out is the mirror image)",
                  intensityOf (s.loops[(size_t) i]), intensityOf (s.loops[(size_t) i + 1]), r, use, 20 * std::log10 (g[0][1]), 20 * std::log10 (g[1][1]), 20 * std::log10 (g[2][1]));
        }
        line (t, "");
        line (t, "PITCH CURVE (one curve on the container that holds all the loops, never on single loops; straight lines between the points)");
        double top = 0; bool flat = true;
        for (auto& l : s.loops) { const double c = 1200 * std::log2 (l.rate) + 100 * ld.rise * l.x; top = std::max (top, std::abs (c)); flat = flat && std::abs (c) < 0.5; }
        if (flat) line (t, "  none: leave the pitch at 0.");
        else
            for (auto& l : s.loops) { const double c = 1200 * std::log2 (l.rate) + 100 * ld.rise * l.x; line (t, "  Intensity %5.1f : %+7.0f cents  (%+.2f semitones)", 100 * l.x, c, c / 100); }
        if (top > 2400) line (t, "  NOTE: this goes past 2400 cents, the most Wwise allows. Lower Pitch Rise and export again.");
        if (s.mode == modeGlide && s.anyPitch)
            line (t, "  The loops are stored at one pitch (%.2f Hz), so a high one sounds slow and low when you play its file by itself. The curve puts it right.", s.refHz);
        line (t, "");
        line (t, "WWISE");
        line (t, "  1. Import the loops, set each to loop without end, and put them in one Blend Container.");
        line (t, "  2. Make a blend track with all of them, crossfaded by your Intensity parameter (0 to 100), and set the edges and shapes from the tables above.");
        if (! flat) line (t, "  3. On the Blend Container itself, add a Pitch curve for the same parameter with the points above, linear between them.");
        line (t, "  Start all loops together: no random start, no delay, no random pitch on single loops. If a silent loop may go virtual, have it play from elapsed time.");
        line (t, "FMOD");
        line (t, "  1. In one event, make a parameter Intensity (0 to 100). Put every loop on its own track, starting together, looping, and automate the track volumes with the tables above.");
        if (! flat) line (t, "  2. Automate the event's own pitch with the points above.");
        line (t, "  Keep the loops in step: they were lined up to the sample, and a shifted loop will cancel against its neighbours.");
        if (! sweepName.empty()) { line (t, ""); line (t, "%s goes from 0 to 100 and back, as it should sound in the game.", sweepName.c_str()); }
        return t;
    }
}
