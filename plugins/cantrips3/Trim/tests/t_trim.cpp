// Trim engine test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Trim/Source plugins/cantrips3/Trim/tests/t_trim.cpp -o /tmp/t_trim && /tmp/t_trim
// Synthetic signals only (noise, sines, impulses): it checks the arithmetic, not how it sounds.
#include "TrimDsp.h"
#include <chrono>
#include <cstdio>
#include <random>

using namespace trm;
static int fails = 0, checks = 0;
static void check (bool ok, const char* what, double a = 0, double b = 0)
{
    ++checks;
    if (! ok) { ++fails; std::printf ("FAIL %s (%g, %g)\n", what, a, b); }
}

struct Rig
{
    Dsp d; float v[kNumParams];
    explicit Rig (double sr = 48000.0, int mask = 3) { for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setLayoutMask (mask); d.prepare (sr); d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
    void run (const double* in, double* out) { d.processMulti (in, 8, out); }
};

static double db (double x) { return 20.0 * std::log10 (std::max (1.0e-12, x)); }

int main()
{
    const double sr = 48000.0;
    std::mt19937 rng (7); std::normal_distribution<double> nd (0.0, 0.2);

    // 1. defaults pass the sound exactly, no latency
    {
        Rig r; double maxErr = 0.0;
        for (int i = 0; i < 48000; ++i) { double in[8] = { nd (rng), nd (rng) }, o[8]; r.run (in, o); maxErr = std::max ({ maxErr, std::abs (o[0] - in[0]), std::abs (o[1] - in[1]) }); }
        check (maxErr < 1.0e-12, "defaults pass exactly", maxErr);
        check (r.d.getLatencySamples() == 0, "no latency");
    }
    // 2. gain +6 dB, the floor is silence, the trim is +/- 1 dB
    {
        Rig r; r.set (pGain, 6.0f); double o[8]; double in[8] = { 0.1, -0.1 };
        for (int i = 0; i < 48000; ++i) r.run (in, o);
        check (std::abs (o[0] / 0.1 - std::pow (10.0, 0.3)) < 1.0e-6, "gain +6", o[0] / 0.1);
        r.set (pTrim, 1.0f); for (int i = 0; i < 48000; ++i) r.run (in, o);
        check (std::abs (db (o[0] / 0.1) - 7.0) < 1.0e-6, "gain + trim = 7 dB", db (o[0] / 0.1));
        r.set (pGain, kGainFloor); for (int i = 0; i < 9600; ++i) r.run (in, o);
        check (std::abs (o[0]) < 1.0e-9, "gain floor is silence", o[0]);
        Rig f; f.set (pFader, kGainFloor); for (int i = 0; i < 9600; ++i) f.run (in, o);
        check (std::abs (o[0]) < 1.0e-9, "fader floor is silence", o[0]);
    }
    // 3. fader glide: no step bigger than the glide allows
    {
        Rig r; r.set (pGlide, 100.0f); double in[8] = { 0.5, 0.5 }, o[8], prev = 0.5, maxStep = 0.0;
        for (int i = 0; i < 100; ++i) r.run (in, o);
        r.set (pFader, -20.0f);
        for (int i = 0; i < 48000; ++i) { r.run (in, o); maxStep = std::max (maxStep, std::abs (o[0] - prev)); prev = o[0]; }
        check (maxStep < 0.002, "fader glides", maxStep);
        check (std::abs (db (o[0] / 0.5) + 20.0) < 0.01, "fader reaches -20", db (o[0] / 0.5));
    }
    // 4. polarity per channel, stereo and 7.1
    {
        Rig r; r.set (pFlip0, 1.0f); double in[8] = { 0.3, 0.3 }, o[8];
        for (int i = 0; i < 48000; ++i) r.run (in, o);
        check (std::abs (o[0] + 0.3) < 1.0e-9 && std::abs (o[1] - 0.3) < 1.0e-9, "flip left", o[0], o[1]);
        Rig s (sr, 0xFF); s.set (pFlip5, 1.0f); s.set (pFlip3, 1.0f);
        double i8[8] = { 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8 };
        for (int i = 0; i < 48000; ++i) s.run (i8, o);
        bool ok = true;
        for (int c = 0; c < 8; ++c) ok = ok && std::abs (o[c] - ((c == 5 || c == 3) ? -i8[c] : i8[c])) < 1.0e-9;
        check (ok, "7.1: flips on LFE and Surround R only");
    }
    // 5. width: 0 is mono, 200 doubles the side, the mid is untouched
    {
        Rig r; r.set (pWidth, 0.0f); double o[8]; double in[8] = { 0.4, 0.1 };
        for (int i = 0; i < 48000; ++i) r.run (in, o);
        check (std::abs (o[0] - 0.25) < 1.0e-9 && std::abs (o[1] - 0.25) < 1.0e-9, "width 0 = mono", o[0], o[1]);
        r.set (pWidth, 200.0f); for (int i = 0; i < 48000; ++i) r.run (in, o);
        check (std::abs (o[0] - 0.55) < 1.0e-9 && std::abs (o[1] + 0.05) < 1.0e-9, "width 200", o[0], o[1]);
    }
    // 6. encode then decode gives the sound back; encode puts M left and S right
    {
        Rig e, d; e.set (pMsMode, 1.0f); d.set (pMsMode, 2.0f);
        double maxErr = 0.0, o1[8], o2[8];
        for (int i = 0; i < 48000; ++i)
        {
            double in[8] = { nd (rng), nd (rng) }; e.run (in, o1); d.run (o1, o2);
            if (i > 2000) maxErr = std::max ({ maxErr, std::abs (o2[0] - in[0]), std::abs (o2[1] - in[1]) });
            if (i == 47999) check (std::abs (o1[0] - 0.5 * (in[0] + in[1])) < 1.0e-9 && std::abs (o1[1] - 0.5 * (in[0] - in[1])) < 1.0e-9, "encode = M left, S right");
        }
        check (maxErr < 1.0e-9, "encode + decode round trip", maxErr);
    }
    // 7. Mono Below: a 50 Hz side tone is cut, a 50 Hz mid tone is not, a 2 kHz side tone stays
    {
        auto sideLevel = [&] (double f, bool side)
        {
            Rig r; r.set (pMonoBelow, 120.0f); double o[8], acc = 0.0, accIn = 0.0;
            for (int i = 0; i < 96000; ++i)
            {
                const double s = 0.3 * std::sin (6.283185307179586 * f * i / sr);
                double in[8] = { s, side ? -s : s }; r.run (in, o);
                if (i > 48000) { acc += o[0] * o[0]; accIn += s * s; }
            }
            return db (std::sqrt (acc / accIn));
        };
        check (sideLevel (50.0, true) < -25.0, "mono below: 50 Hz side cut", sideLevel (50.0, true));
        check (std::abs (sideLevel (50.0, false)) < 0.01, "mono below: 50 Hz mid kept", sideLevel (50.0, false));
        check (std::abs (sideLevel (2000.0, true)) < 0.1, "mono below: 2 kHz side kept", sideLevel (2000.0, true));
    }
    // 8. nudge: the right side 1 ms later, the left untouched; then the left
    {
        Rig r; r.set (pNudge, 1.0f); double o[8]; int peakL = -1, peakR = -1; double bl = 0.0, br = 0.0;
        for (int i = 0; i < 48000; ++i) { double s = i == 24000 ? 1.0 : 0.0; double in[8] = { s, s }; r.run (in, o); if (std::abs (o[0]) > bl) { bl = std::abs (o[0]); peakL = i; } if (std::abs (o[1]) > br) { br = std::abs (o[1]); peakR = i; } }
        check (peakL == 24000, "nudge: left untouched", peakL);
        check (peakR == 24048, "nudge: right 48 samples later", peakR);
        Rig l; l.set (pNudge, -0.5f); peakL = peakR = -1; bl = br = 0.0;
        for (int i = 0; i < 48000; ++i) { double s = i == 24000 ? 1.0 : 0.0; double in[8] = { s, s }; l.run (in, o); if (std::abs (o[0]) > bl) { bl = std::abs (o[0]); peakL = i; } if (std::abs (o[1]) > br) { br = std::abs (o[1]); peakR = i; } }
        check (peakL == 24024 && peakR == 24000, "nudge: left 24 samples later", peakL, peakR);
        // a fractional nudge keeps the level of a 1 kHz tone (Hermite)
        Rig f; f.set (pNudge, 0.0104f); double acc = 0.0, accIn = 0.0;
        for (int i = 0; i < 48000; ++i) { const double s = 0.3 * std::sin (6.283185307179586 * 1000.0 * i / sr); double in[8] = { s, s }; f.run (in, o); if (i > 24000) { acc += o[1] * o[1]; accIn += s * s; } }
        check (std::abs (db (std::sqrt (acc / accIn))) < 0.05, "fractional nudge keeps level", db (std::sqrt (acc / accIn)));
    }
    // 9. swaps
    {
        Rig r; r.set (pSwapLR, 1.0f); double o[8], in[8] = { 0.2, -0.4 };
        for (int i = 0; i < 9600; ++i) r.run (in, o);
        check (std::abs (o[0] + 0.4) < 1.0e-6 && std::abs (o[1] - 0.2) < 1.0e-6, "swap L/R", o[0], o[1]);
        Rig m; m.set (pSwapMS, 1.0f); double in2[8] = { 0.3, 0.3 };
        for (int i = 0; i < 9600; ++i) m.run (in2, o);
        check (std::abs (o[0] - 0.3) < 1.0e-6 && std::abs (o[1] + 0.3) < 1.0e-6, "swap M/S: mono becomes side", o[0], o[1]);
        Rig s (sr, 0xFF); s.set (pSwapLR, 1.0f); double i8[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
        for (int i = 0; i < 9600; ++i) s.run (i8, o);
        check (std::abs (o[4] - 6) < 1.0e-6 && std::abs (o[7] - 7) < 1.0e-6 && std::abs (o[2] - 3) < 1.0e-6, "7.1 swap: every pair, centre stays");
    }
    // 10. mute and solo
    {
        Rig r; r.set (pMidSolo, 1.0f); double o[8], in[8] = { 0.4, 0.0 };
        for (int i = 0; i < 48000; ++i) r.run (in, o);
        check (std::abs (o[0] - 0.2) < 1.0e-9 && std::abs (o[1] - 0.2) < 1.0e-9, "solo mid", o[0], o[1]);
        r.set (pMidSolo, 0.0f); r.set (pSideSolo, 1.0f); for (int i = 0; i < 48000; ++i) r.run (in, o);
        check (std::abs (o[0] - 0.2) < 1.0e-9 && std::abs (o[1] + 0.2) < 1.0e-9, "solo side", o[0], o[1]);
        r.set (pSideMute, 1.0f); for (int i = 0; i < 48000; ++i) r.run (in, o);
        check (std::abs (o[0]) < 1.0e-9, "mute wins over solo", o[0]);
    }
    // 11. Auto Gain: width 200 on wide noise is louder; Auto Gain brings it back
    {
        auto loudDiff = [&] (bool autoOn)
        {
            Rig r; r.set (pWidth, 200.0f); r.set (pAuto, autoOn ? 1.0f : 0.0f);
            sk::LoudMeter a, b; a.prepare (sr); b.prepare (sr); double o[8];
            std::mt19937 g (3);
            for (int i = 0; i < 5 * 48000; ++i) { double in[8] = { nd (g), nd (g) }; r.run (in, o); a.process (in[0], in[1]); b.process (o[0], o[1]); }
            return b.momentary() - a.momentary();
        };
        const double off = loudDiff (false), on = loudDiff (true);
        check (off > 2.0, "width 200 is louder without auto gain", off);
        check (std::abs (on) < 0.5, "auto gain holds the loudness", on);
    }
    // 12. Check: Mono folds to (L + R) / 2 on both, the meters still read the real output
    {
        Rig r; r.set (pCheck, 1.0f); double o[8], in[8] = { 0.4, -0.2 };
        for (int i = 0; i < 9600; ++i) r.run (in, o);
        check (std::abs (o[0] - 0.1) < 1.0e-6 && std::abs (o[1] - 0.1) < 1.0e-6, "check mono", o[0], o[1]);
        Dsp::View vw; r.d.fillView (vw);
        check (std::abs (vw.outPk[0] - 0.4) < 1.0e-3, "meters read the real output", vw.outPk[0]);
        Rig s (sr, 0x3F); s.set (pCheck, 3.0f); double i6[8] = { 0, 0, 0.5, 0, 0, 0 };
        for (int i = 0; i < 9600; ++i) s.run (i6, o);
        check (std::abs (o[0] - 0.5 * 0.70710678) < 1.0e-6 && std::abs (o[2]) < 1.0e-9, "check Lo/Ro: the centre at -3 dB in L, centre slot silent", o[0], o[2]);
        Rig t (sr, 0x3F); t.set (pCheck, 2.0f); double fin = 0.0;
        for (int i = 0; i < 48000; ++i) { const double s4 = 0.3 * std::sin (6.283185307179586 * 1000.0 * i / sr); double in6[8] = { 0, 0, 0, 0, s4, s4 }; t.run (in6, o); if (i > 24000) fin = std::max (fin, std::abs (o[0] + o[1])); }
        check (fin < 1.0e-6, "check Lt/Rt: a surround sum is out of phase in Lt and Rt", fin);
    }
    // 13. DC remove
    {
        Rig r; r.set (pDc, 1.0f); double o[8], in[8] = { 0.5, 0.5 };
        for (int i = 0; i < 96000; ++i) r.run (in, o);
        check (std::abs (o[0]) < 1.0e-3, "dc removed", o[0]);
    }
    // 14. meters: correlation, mono loss, balance
    {
        Rig r; double o[8];
        for (int i = 0; i < 48000; ++i) { const double s = nd (rng); double in[8] = { s, s }; r.run (in, o); }
        Dsp::View vw; r.d.fillView (vw);
        check (vw.corr > 0.999f && std::abs (vw.monoDb) < 0.01f && vw.balDb <= -59.0f, "meters: mono", vw.corr, vw.monoDb);
        Rig a; for (int i = 0; i < 48000; ++i) { const double s = nd (rng); double in[8] = { s, -s }; a.run (in, o); }
        a.d.fillView (vw);
        check (vw.corr < -0.999f && vw.monoDb <= -59.0f, "meters: anti-phase", vw.corr, vw.monoDb);
        Rig u; for (int i = 0; i < 96000; ++i) { double in[8] = { nd (rng), nd (rng) }; u.run (in, o); }
        u.d.fillView (vw);
        check (std::abs (vw.corr) < 0.1f && std::abs (vw.monoDb + 3.0f) < 0.5f && std::abs (vw.balDb) < 0.5f, "meters: uncorrelated", vw.corr, vw.monoDb);
    }
    // 14b. Auto Balance (0.3.0): left and right of a lopsided pair brought to the same level, half each way; holds on pauses and on a silent side
    {
        // run seconds of a pair: l and r give each sample; returns the output RMS of each side over the last second
        auto runPair = [&] (Rig& r, double secs, auto&& gen, double& rmsL, double& rmsR)
        {
            const int n = (int) (secs * sr), tail = (int) sr; double eL = 0.0, eR = 0.0, o[8];
            for (int i = 0; i < n; ++i)
            {
                double in[8] = {}; gen (i, in[0], in[1]); r.run (in, o);
                if (i >= n - tail) { eL += o[0] * o[0]; eR += o[1] * o[1]; }
            }
            rmsL = std::sqrt (eL / tail); rmsR = std::sqrt (eR / tail);
        };
        double l, rr;
        // a correlated pair, right 4 dB low
        {
            Rig r; r.set (pAutoBal, 1.0f);
            const double k = std::pow (10.0, -4.0 / 20.0);
            runPair (r, 12.0, [&] (int, double& a, double& b) { const double s = nd (rng); a = s; b = s * k; }, l, rr);
            check (std::abs (db (l / rr)) < 0.5, "auto balance: 4 dB evened out", db (l / rr));
            check (std::abs (db (l / 0.2) + 2.0) < 0.6 && std::abs (db (rr / 0.2) + 2.0) < 0.6, "auto balance: half each way", db (l / 0.2), db (rr / 0.2));
            Dsp::View vw; r.d.fillView (vw);
            check (std::abs (vw.balFixDb - 4.0f) < 0.6f, "auto balance: view shows right raised 4 dB", vw.balFixDb);
        }
        // uncorrelated sides, left 3 dB low
        {
            Rig r; r.set (pAutoBal, 1.0f);
            const double k = std::pow (10.0, -3.0 / 20.0);
            runPair (r, 12.0, [&] (int, double& a, double& b) { a = nd (rng) * k; b = nd (rng); }, l, rr);
            check (std::abs (db (l / rr)) < 0.5, "auto balance: uncorrelated 3 dB evened out", db (l / rr));
        }
        // the range: 10 dB apart with Balance Range 6 comes 6 dB closer
        {
            Rig r; r.set (pAutoBal, 1.0f); r.set (pBalRange, 6.0f);
            const double k = std::pow (10.0, -10.0 / 20.0);
            runPair (r, 12.0, [&] (int, double& a, double& b) { const double s = nd (rng); a = s; b = s * k; }, l, rr);
            check (std::abs (db (l / rr) - 4.0) < 0.5, "auto balance: range 6 leaves 4 of 10 dB", db (l / rr));
        }
        // a silent right side: the left is left alone
        {
            Rig r; r.set (pAutoBal, 1.0f);
            runPair (r, 6.0, [&] (int, double& a, double& b) { a = nd (rng); b = 0.0; }, l, rr);
            check (std::abs (db (l / 0.2)) < 0.2 && rr < 1.0e-9, "auto balance: a silent side does not pull", db (l / 0.2), rr);
        }
        // a pause holds what it learned
        {
            Rig r; r.set (pAutoBal, 1.0f);
            const double k = std::pow (10.0, -4.0 / 20.0);
            runPair (r, 10.0, [&] (int, double& a, double& b) { const double s = nd (rng); a = s; b = s * k; }, l, rr);
            Dsp::View v0; r.d.fillView (v0);
            runPair (r, 3.0, [&] (int, double& a, double& b) { a = b = 0.0; }, l, rr);
            Dsp::View v1; r.d.fillView (v1);
            check (std::abs (v1.balFixDb - v0.balFixDb) < 0.1f, "auto balance: holds through a pause", v0.balFixDb, v1.balFixDb);
            // off: back to unity, the sound untouched
            r.set (pAutoBal, 0.0f);
            double o[8], mx = 0.0;
            for (int i = 0; i < 96000; ++i) { double in[8] = { nd (rng), nd (rng) }; r.run (in, o); if (i > 48000) mx = std::max ({ mx, std::abs (o[0] - in[0]), std::abs (o[1] - in[1]) }); }
            check (mx < 1.0e-9, "auto balance off: exact again", mx);
        }
        // a balanced pair is left alone (within 0.3 dB)
        {
            Rig r; r.set (pAutoBal, 1.0f);
            runPair (r, 8.0, [&] (int, double& a, double& b) { a = nd (rng); b = nd (rng); }, l, rr);
            check (std::abs (db (l / 0.2)) < 0.3 && std::abs (db (rr / 0.2)) < 0.3, "auto balance: an even pair stays", db (l / 0.2), db (rr / 0.2));
        }
    }
    // 14c. 0.4.0: Auto Balance on real-world shapes, Hold, the limiter, per-channel level and delay, M/S on surrounds, loudness and true peak
    {
        auto rmsOf = [&] (Rig& r, int secs, auto&& gen, double& eL, double& eR)
        {
            const int n = secs * (int) sr; double a = 0, b = 0, o[8];
            for (int i = 0; i < n; ++i) { double in[8] = {}; gen (i, in[0], in[1]); r.run (in, o); if (i >= n - (int) sr) { a += o[0] * o[0]; b += o[1] * o[1]; } }
            eL = std::sqrt (a / sr); eR = std::sqrt (b / sr);
        };
        double l, rr;
        // a bright left and a dark right, the right 6 dB lower in plain level: K-weighting would have judged the bright side louder
        {
            Rig r; r.set (pAutoBal, 1.0f);
            double lp = 0.0;
            rmsOf (r, 8, [&] (int, double& a, double& b) { const double s = nd (rng); lp += (s - lp) * 0.1; a = lp * 3.0; b = s * 0.3; }, l, rr);
            Dsp::View vw; r.d.fillView (vw);
            check (std::abs (db (l / rr)) < 1.0, "balance 0.4: a bright and a dark side evened by plain level", db (l / rr));
        }
        // a 2 s clip: learns inside it (a running mean, no 3 s wait)
        {
            Rig r; r.set (pAutoBal, 1.0f);
            const double k = std::pow (10.0, -8.0 / 20.0);
            rmsOf (r, 2, [&] (int, double& a, double& b) { const double s = nd (rng); a = s; b = s * k; }, l, rr);
            check (std::abs (db (l / rr)) < 2.0, "balance 0.4: a 2 s clip is mostly evened (within 2 dB of 8)", db (l / rr));
        }
        // Hold: what was learned stays when the sound changes
        {
            Rig r; r.set (pAutoBal, 1.0f);
            const double k = std::pow (10.0, -6.0 / 20.0);
            rmsOf (r, 6, [&] (int, double& a, double& b) { const double s = nd (rng); a = s; b = s * k; }, l, rr);
            r.set (pBalHold, 1.0f);
            rmsOf (r, 6, [&] (int, double& a, double& b) { const double s = nd (rng); a = s; b = s; }, l, rr);
            check (std::abs (db (l / rr) + 6.0) < 1.0, "balance 0.4: Hold keeps the learned 6 dB on an even pair", db (l / rr));
            Dsp::View vw; r.d.fillView (vw);
            check (vw.balHeard && std::abs (vw.balEstDb - 6.0f) < 1.0f, "balance 0.4: the view shows the measured 6 dB", vw.balEstDb);
        }
        // the limiter
        {
            Rig r; r.set (pGain, 12.0f); r.set (pLimit, 1.0f); r.set (pCeil, -3.0f);
            double mx = 0.0, o[8]; const double ceil = std::pow (10.0, -3.0 / 20.0);
            for (int i = 0; i < 96000; ++i) { double in[8] = { 0.9 * nd (rng), 0.9 * nd (rng) }; r.run (in, o); mx = std::max ({ mx, std::abs (o[0]), std::abs (o[1]) }); }
            check (mx <= ceil + 1.0e-9, "limiter: never past the ceiling", mx);
            Dsp::View vw; r.d.fillView (vw); check (vw.limDb < -1.0f, "limiter: the view shows the reduction", vw.limDb);
            Rig q; q.set (pGain, 12.0f); double m2 = 0.0; for (int i = 0; i < 96000; ++i) { double in[8] = { 0.9 * nd (rng), 0.9 * nd (rng) }; q.run (in, o); m2 = std::max (m2, std::abs (o[0])); }
            check (m2 > 1.5, "limiter off: the old sound (no limiting)", m2);
        }
        // a level per channel, a delay per channel
        {
            Rig r (sr, 0x3F); r.set (pLvl2, -6.0f); r.set (pDly4, 5.0f);
            double o[8], c = 0.0; int first = -1;
            for (int i = 0; i < 48000; ++i)
            {
                double in[8] = { 0, 0, 0.5, 0, i == 20000 ? 1.0 : 0.0, 0 }; r.run (in, o);
                if (i > 40000) c = std::max (c, std::abs (o[2]));
                if (first < 0 && i > 19000 && std::abs (o[4]) > 0.5) first = i;
            }
            check (std::abs (db (c / 0.5) + 6.0) < 0.1, "level per channel: the centre -6 dB", db (c / 0.5));
            check (first == 20000 + (int) std::lround (0.005 * sr), "delay per channel: the surround 5 ms later", first);
        }
        // M/S on surrounds: Width 0 makes the surround pair mono, only when asked
        {
            Rig r (sr, 0x3F); r.set (pWidth, 0.0f); double o[8], d0 = 0.0, d1 = 0.0;
            for (int i = 0; i < 24000; ++i) { double in[8] = { 0, 0, 0, 0, nd (rng), nd (rng) }; r.run (in, o); if (i > 12000) d0 = std::max (d0, std::abs (o[4] - o[5])); }
            r.set (pSurrMs, 1.0f);
            for (int i = 0; i < 24000; ++i) { double in[8] = { 0, 0, 0, 0, nd (rng), nd (rng) }; r.run (in, o); if (i > 12000) d1 = std::max (d1, std::abs (o[4] - o[5])); }
            check (d0 > 0.1 && d1 < 1.0e-6, "M/S on surrounds: off leaves the pair, on narrows it", d0, d1);
        }
        // loudness and true peak: a full-scale 1 kHz sine reads about -3 LUFS, its true peak 0 dB
        {
            Rig r; double o[8];
            for (int i = 0; i < 4 * 48000; ++i) { const double s = std::sin (6.283185307 * 1000.0 * i / sr); double in[8] = { s, s }; r.run (in, o); }
            Dsp::View vw; r.d.fillView (vw);
            check (std::abs (vw.lufsM + 0.7) < 1.5 && std::abs (vw.lufsS + 0.7) < 1.5 || std::abs (vw.lufsM + 3.7) < 1.5, "loudness: a full-scale sine reads sensibly", vw.lufsM, vw.lufsS);
            check (std::abs (vw.tpDb) < 0.3, "true peak: a full-scale sine reads 0 dB", vw.tpDb);
        }
    }
    // 15. a mono track (the centre slot alone) passes; NaN in is silence
    {
        Rig r (sr, 0x04); r.set (pWidth, 0.0f); r.set (pSwapMS, 1.0f); double o[8], in[8] = { 0, 0, 0.25 };
        for (int i = 0; i < 48000; ++i) r.run (in, o);
        check (std::abs (o[2] - 0.25) < 1.0e-9 && o[0] == 0.0, "mono track passes", o[2]);
        Rig n; double bad[8] = { std::nan (""), 0.1 };
        bool fin = true; for (int i = 0; i < 48000; ++i) { n.run (bad, o); fin = fin && std::isfinite (o[0]) && std::isfinite (o[1]); }
        check (fin, "NaN in stays finite");
    }
    // 16. every preset at 44.1, 48 and 96 kHz: finite, bounded
    {
        for (double rate : { 44100.0, 48000.0, 96000.0 })
            for (size_t k = 0; k < presets().size(); ++k)
            {
                Dsp d; d.setLayoutMask (3); d.prepare (rate); auto pv = sk::presetValues (presets()[k], kParams, kNumParams); d.setParams (pv.data());
                double o[8], mx = 0.0; bool fin = true;
                for (int i = 0; i < (int) rate; ++i) { double in[8] = { nd (rng), nd (rng) }; d.processMulti (in, 2, o); fin = fin && std::isfinite (o[0]) && std::isfinite (o[1]); mx = std::max ({ mx, std::abs (o[0]), std::abs (o[1]) }); }
                char buf[96]; std::snprintf (buf, sizeof buf, "preset %s at %g", presets()[k].name, rate);
                check (fin && mx < 8.0, buf, mx);
            }
    }
    // 17. CPU: 7.1 at 96 kHz, everything on
    {
        Rig r (96000.0, 0xFF); r.set (pAuto, 1.0f); r.set (pMonoBelow, 100.0f); r.set (pNudge, 0.37f); r.set (pDc, 1.0f); r.set (pCheck, 2.0f); r.set (pWidth, 150.0f); r.set (pAutoBal, 1.0f);
        double o[8];
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 96000 * 4; ++i) { double in[8] = { nd (rng), nd (rng), nd (rng), nd (rng), nd (rng), nd (rng), nd (rng), nd (rng) }; r.run (in, o); }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU 7.1 at 96 kHz, all on: %.3f x real time\n", secs / 4.0);
        check (secs / 4.0 < 0.2, "cpu", secs / 4.0);
    }
    // 0.4.1: Mono Below switched off, and M/S on Surrounds switched on, make no step; a session's first Level / Delay are taken at once
    {
        auto step = [&] (int pa, float va, int pb, float vb, int pc, float vc)
        {
            Rig r (48000.0, 0xFF); r.set (pa, va); double prev[8] = {}, o[8], steady = 0.0, after = 0.0;
            for (int i = 0; i < 96000; ++i)
            {
                if (i == 48000) { r.set (pb, vb); r.set (pc, vc); }
                double in[8]; for (int c = 0; c < 8; ++c) in[c] = 0.4 * std::sin (6.2831853 * (500.0 + 100.0 * c) * i / 48000.0 + c);
                r.run (in, o);
                if (i > 2000) for (int c = 0; c < 8; ++c) { const double d = std::abs (o[c] - prev[c]); (i < 48000 ? steady : after) = std::max (i < 48000 ? steady : after, i < 52800 || i < 48000 ? d : 0.0); }
                for (int c = 0; c < 8; ++c) prev[c] = o[c];
            }
            return after / steady;
        };
        const double a = step (pMonoBelow, 300.0f, pMonoBelow, 0.0f, pCeil, -1.0f);
        check (a < 1.3, "Mono Below 300 -> off: no step", a);
        const double b = step (pMidGain, 0.0f, pSurrMs, 1.0f, pCeil, -1.0f);
        check (b < 1.2, "M/S on Surrounds on (unity settings): no step", b);
        Rig r2 (48000.0, 0x03); r2.v[pLvl0] = -24.0f; r2.d.reset(); r2.d.setParams (r2.v); double o[8], in[8] = { 0.5, 0.5 }; r2.run (in, o);
        check (std::abs (o[0] / 0.5 - std::pow (10.0, -24.0 / 20.0)) < 1.0e-6, "Level of a first setting is taken at once", o[0]);
    }
    // 0.4.3: true peak near a quarter of the sample rate; an offline bounce leaves Check out
    {
        for (double f : { 12000.0, 11025.0, 7000.0 })
        {
            Rig r; double o[8]; Dsp::View vw;
            for (int i = 0; i < 48000; ++i) { const double s = std::sin (6.283185307179586 * f * i / sr + 0.7853981633974483); double in[8] = { s, s }; r.run (in, o); }
            r.d.fillView (vw); check (std::abs (vw.tpDb) < 0.1, "true peak reads a full-scale sine between samples", vw.tpDb, f);
        }
        Rig b; b.d.setOffline (true); b.set (pCheck, 1.0f); double o[8], in[8] = { 0.4, -0.2 };
        for (int i = 0; i < 4800; ++i) b.run (in, o);
        check (std::abs (o[0] - 0.4) < 1.0e-9 && std::abs (o[1] + 0.2) < 1.0e-9, "an offline bounce is not folded by Check", o[0], o[1]);
        b.d.setOffline (false); for (int i = 0; i < 4800; ++i) b.run (in, o);
        check (std::abs (o[0] - 0.1) < 1.0e-9 && std::abs (o[1] - 0.1) < 1.0e-9, "and listening folds it again", o[0], o[1]);
    }
    // 0.6.0: Auto Balance locks (TrimBalance.h)
    {
        unsigned rs = 77; auto rnd = [&rs] { rs = rs * 1664525u + 1013904223u; return (double) (int) rs / 2147483648.0; };
        auto lop = [] (double d) { return std::pow (10.0, d / 20.0); };
        struct Look { double locked = -1.0, fix = 0.0; int state = 0; };
        // seconds of noise, the left lDb louder; hitAt: a hit on the left alone at that time, 0.4 s, 10 dB over the noise; common: how much the sides share
        auto play = [&] (Rig& r, double rate, double secs, double lDb, double hitAt, double common, double rightGain = 1.0)
        {
            Look k; double o[8]; Dsp::View vw;
            for (int i = 0; i < (int) (secs * rate); ++i)
            {
                const double c = common * rnd(), t = i / rate - hitAt;
                double in[8] = { 0.1 * lop (lDb) * (c + (1.0 - common) * rnd()), 0.1 * rightGain * (c + (1.0 - common) * rnd()) };
                if (hitAt >= 0.0 && t >= 0.0 && t < 0.4) in[0] += 0.32 * lop (lDb) * rnd() * std::exp (-6.0 * t);
                r.run (in, o);
                if (i % 480 == 0) { r.d.fillView (vw); if (k.locked < 0.0 && vw.balState == Balance::locked) k.locked = i / rate; }
            }
            r.d.fillView (vw); k.fix = vw.balFixDb; k.state = vw.balState; return k;
        };
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            Rig r (rate); r.set (pAutoBal, 1.0f); const auto k = play (r, rate, 3.0, 5.0, -1.0, 0.5);
            check (k.locked > 0.5 && k.locked < 1.5 && std::abs (k.fix - 5.0) < 0.3, "balance 0.6: steady sound locks within 1.5 s at the right amount", k.locked, k.fix);
        }
        {
            Rig r; r.set (pAutoBal, 1.0f); const auto a = play (r, 48000.0, 0.7, 6.0, -1.0, 0.5);
            check (a.state == Balance::listening && std::abs (a.fix - 6.0) < 0.7, "balance 0.6: nearly there after 0.7 s, still listening", a.fix, a.state);
        }
        for (double at : { 0.0, 0.3, 0.7 })
        {
            Rig r; r.set (pAutoBal, 1.0f); const auto k = play (r, 48000.0, 8.0, 4.0, at, 0.5);
            check (k.state == Balance::locked && std::abs (k.fix - 4.0) < 0.5, "balance 0.6: a hit on one side does not fool the lock", k.fix, at);
        }
        {
            Rig r; r.set (pAutoBal, 1.0f); const auto k = play (r, 48000.0, 3.0, 0.0, -1.0, 0.5, 0.0);
            check (k.state == Balance::oneSide && std::abs (k.fix) < 1.0e-6, "balance 0.6: one side alone never locks and moves nothing", k.fix, k.state);
            Rig q; q.set (pAutoBal, 1.0f); const auto z = play (q, 48000.0, 2.0, -200.0, -1.0, 0.5, 0.0);
            check (z.state == Balance::waiting, "balance 0.6: silence is waiting for sound", z.state);
        }
        {   // the sides change places every 0.7 s: at most it locks near the middle
            Rig r; r.set (pAutoBal, 1.0f); Look k; for (int j = 0; j < 20; ++j) k = play (r, 48000.0, 0.7, j % 2 ? 9.0 : -9.0, -1.0, 0.5);
            check (std::abs (k.fix) < 1.5, "balance 0.6: a ping-pong is left near the middle", k.fix, k.state);
        }
        {   // a slow swing, 12 dB each way every 6 s: no lock in 12 s, and Hold stops it where it is
            Rig r; r.set (pAutoBal, 1.0f); Look k; double first = -1.0;
            for (int j = 0; j < 120; ++j) { k = play (r, 48000.0, 0.1, 12.0 * std::sin (6.283185307 * j / 60.0), -1.0, 0.5); if (first < 0.0 && k.state == Balance::locked) first = j * 0.1; }
            check (k.state == Balance::moving && first < 0.0, "balance 0.6: sides that keep moving never lock", k.state, first);
            r.set (pBalHold, 1.0f); const auto h = play (r, 48000.0, 0.3, 9.0, -1.0, 0.5);
            check (h.state == Balance::locked, "balance 0.6: Hold locks it where it is", h.state);
        }
        {   // locked: it stays, whatever comes; listen again and off and on start afresh
            Rig r; r.set (pAutoBal, 1.0f); const auto a = play (r, 48000.0, 3.0, 6.0, -1.0, 0.5); const auto b = play (r, 48000.0, 6.0, -3.0, -1.0, 0.5);
            check (a.state == Balance::locked && b.fix == a.fix, "balance 0.6: locked stays put on another sound", a.fix, b.fix);
            const std::string saved = r.d.saveExtra();
            r.d.command (Dsp::cmdListenAgain); check (r.d.saveExtra().empty(), "balance 0.6: listening again saves nothing");
            const auto c = play (r, 48000.0, 3.0, -3.0, -1.0, 0.5);
            check (c.state == Balance::locked && std::abs (c.fix + 3.0) < 0.3, "balance 0.6: listen again finds the new amount", c.fix);
            r.set (pAutoBal, 0.0f); play (r, 48000.0, 0.02, 2.0, -1.0, 0.5); r.set (pAutoBal, 1.0f); const auto e = play (r, 48000.0, 3.0, 2.0, -1.0, 0.5);
            check (e.state == Balance::locked && std::abs (e.fix - 2.0) < 0.3, "balance 0.6: off and on starts afresh", e.fix);
            // stop and play, another sample rate: kept, and right from the first sample
            r.d.prepare (96000.0); r.d.setParams (r.v); double in[8] = { 0.1, 0.1 }, o[8]; r.run (in, o);
            check (std::abs (20.0 * std::log10 (o[1] / o[0]) - e.fix) < 0.01, "balance 0.6: the lock outlives a restart, from the first sample", 20.0 * std::log10 (o[1] / o[0]), e.fix);
            // a saved session
            Rig q; q.v[pAutoBal] = 1.0f; q.d.reset(); check (q.d.loadExtra (saved), "balance 0.6: a session's amount is taken"); q.d.setParams (q.v); q.run (in, o);
            check (std::abs (20.0 * std::log10 (o[1] / o[0]) - a.fix) < 0.01 && q.d.saveExtra() == saved, "balance 0.6: a saved session opens locked", 20.0 * std::log10 (o[1] / o[0]), a.fix);
            // the clean copy Lock Randomness starts from
            Dsp clean; clean.prepare (48000.0); Dsp::Kept kept; q.d.keepSwap (kept); q.d = clean; q.d.keepSwap (kept); q.d.setParams (q.v); q.run (in, o);
            check (std::abs (20.0 * std::log10 (o[1] / o[0]) - a.fix) < 0.01, "balance 0.6: the lock outlives Lock Randomness", 20.0 * std::log10 (o[1] / o[0]));
            // a session from before 0.6.0 (no saved amount), Hold on: it listens, then locks
            Rig s; s.v[pAutoBal] = 1.0f; s.v[pBalHold] = 1.0f; s.d.reset(); s.d.loadExtra (""); s.d.setParams (s.v); const auto f = play (s, 48000.0, 3.0, 5.0, -1.0, 0.5);
            check (f.state == Balance::locked && std::abs (f.fix - 5.0) < 0.3, "balance 0.6: an old session with Hold on listens and locks", f.fix);
            for (const char* bad : { "trimbal1 x", "trimbal1 99999999999", "nonsense" }) { Rig w; w.v[pAutoBal] = 1.0f; w.d.reset(); w.d.loadExtra (bad); w.d.setParams (w.v); check (w.d.saveExtra().empty(), "balance 0.6: damaged text is no lock"); }
        }
        {   // a short sound over and over (0.25 s in every 1.5 s) locks after a few
            Rig r; r.set (pAutoBal, 1.0f); Look k; int hits = 0;
            for (; hits < 12 && k.state != Balance::locked; ++hits) { k = play (r, 48000.0, 0.25, 5.0, -1.0, 0.7); play (r, 48000.0, 1.25, -200.0, -1.0, 0.5, 0.0); }
            check (hits <= 6 && std::abs (k.fix - 5.0) < 0.4, "balance 0.6: a repeated one-shot locks", hits, k.fix);
        }
        {   // no step: the gain moves at most this much in a sample
            Rig r; r.set (pAutoBal, 1.0f); double o[8], last = 0.0, mx = 0.0;
            for (int i = 0; i < 96000; ++i) { double in[8] = { 0.8, 0.2 }; const double s = std::sin (0.05 * i); in[0] *= s; in[1] *= s; r.run (in, o); if (std::abs (s) > 0.5) { const double gg = o[1] / in[1]; if (last > 0.0) mx = std::max (mx, std::abs (gg - last)); last = gg; } else last = 0.0; }
            check (mx < 0.001, "balance 0.6: the correction glides", mx);
        }
    }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails == 0 ? 0 : 1;
}
