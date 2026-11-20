#pragma once
// Apothecary - Track mode: the per-track engine and its "listener". Plain C++17, header-only, no JUCE.
// Mono or stereo (the processor hands it the first two channels and passes the rest through).
//
//   in -> rumble HP -> five EQ bands (Weight 100 Hz shelf, Warmth 250, Body 500, Presence 3.5 kHz bells, Air 9 kHz shelf)
//      -> De-ess (a dip at the Ess Frequency that follows how far that band jumps above its own slow average)
//      -> Punch (broadband transient shaper) -> Leveler (soft-knee compressor, linked) -> Hold Loudness (a slow rider on the
//      3 s K-weighted loudness) -> Width (stereo only) -> Output -> look-ahead limiter at the Ceiling -> bypass crossfade -> out.
//   Latency = the limiter's look-ahead. Every stage sits out while at its neutral value.
//
//   Listener (Analyzer): hears the INPUT whatever the dials say and keeps, since the last clear, histograms of the momentary loudness and
//   of how far the sibilance band jumps, and the mean power of nine bands, all over gated 50 ms frames. autoSet() turns that, and a role
//   (what the track is), into a full set of dials: the "Doctor" of track mode. It never touches what you did not ask it to (it writes only the
//   dials in kAutoSet and returns a list of one-line reasons).
// Test: tests/track_test.cpp (synthetic voices, hits and noise only).

#include "ApothecaryTrackParams.h"
#include "SummonerKit/SkMeter.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace apo
{
namespace trk
{
namespace detail
{
inline double dbLin (double db) { return std::pow (10.0, db / 20.0); }

// RBJ shelf / bell
enum Kind { LowShelf, HighShelf, Bell, HighPass };
inline void design (sk::Biquad& q, Kind k, double f, double gainDb, double Q, double sr)
{
    f = std::min (f, sr * 0.45);
    const double A = std::pow (10.0, gainDb / 40.0), w0 = 2.0 * 3.14159265358979323846 * f / sr, cs = std::cos (w0), sn = std::sin (w0);
    double b0, b1, b2, a0, a1, a2;
    if (k == Bell)
    {
        const double al = sn / (2.0 * Q);
        b0 = 1 + al * A; b1 = -2 * cs; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cs; a2 = 1 - al / A;
    }
    else if (k == HighPass)
    {
        const double al = sn / (2.0 * Q);
        b0 = (1 + cs) / 2; b1 = -(1 + cs); b2 = (1 + cs) / 2; a0 = 1 + al; a1 = -2 * cs; a2 = 1 - al;
    }
    else
    {
        const double al = sn * 0.5 * std::sqrt (2.0), tsa = 2.0 * std::sqrt (A) * al;
        if (k == LowShelf)
        {
            b0 = A * ((A + 1) - (A - 1) * cs + tsa); b1 = 2 * A * ((A - 1) - (A + 1) * cs); b2 = A * ((A + 1) - (A - 1) * cs - tsa);
            a0 = (A + 1) + (A - 1) * cs + tsa;       a1 = -2 * ((A - 1) + (A + 1) * cs);     a2 = (A + 1) + (A - 1) * cs - tsa;
        }
        else
        {
            b0 = A * ((A + 1) + (A - 1) * cs + tsa); b1 = -2 * A * ((A - 1) + (A + 1) * cs); b2 = A * ((A + 1) + (A - 1) * cs - tsa);
            a0 = (A + 1) - (A - 1) * cs + tsa;       a1 = 2 * ((A - 1) - (A + 1) * cs);      a2 = (A + 1) - (A - 1) * cs - tsa;
        }
    }
    q.b0 = b0 / a0; q.b1 = b1 / a0; q.b2 = b2 / a0; q.a1 = a1 / a0; q.a2 = a2 / a0;
}
inline void bandpass (sk::Biquad& q, double f, double Q, double sr)
{
    f = std::min (f, sr * 0.45);
    const double w0 = 2.0 * 3.14159265358979323846 * f / sr, al = std::sin (w0) / (2.0 * Q), a0 = 1 + al;
    q.b0 = al / a0; q.b1 = 0; q.b2 = -al / a0; q.a1 = -2 * std::cos (w0) / a0; q.a2 = (1 - al) / a0;
}
inline double onePole (double ms, double sr) { return 1.0 - std::exp (-1.0 / (std::max (0.01, ms) * 0.001 * sr)); }
}

//==============================================================================
// What the listener has heard
struct Snapshot
{
    bool valid = false;
    double seconds = 0.0;                 // gated (loud enough) time heard
    double bandDb[kBands] {};             // mean power per band, dB
    double lufsP10 = -70, lufsP50 = -70, lufsP95 = -70;   // momentary loudness percentiles
    double rumbleDb = -120.0;             // power below 40 Hz minus the 250 Hz band's, dB
    double sibExcessDb = 0.0;             // the loud end of the sibilance band (p95) against the typical level of 500 Hz to 2 kHz (p50), dB
    double peakDb = -120.0;
};

inline constexpr double kSibQ = 2.5;
class Analyzer
{
public:
    static constexpr double kFrameS = 0.05;
    static constexpr int kLufsBins = 140, kSibBins = 100;    // 0.5 dB from -70; 1 dB from -100 dBFS (power per sample)

    void prepare (double sampleRate)
    {
        sr = sampleRate; frameLen = (int) (kFrameS * sr);
        for (int k = 0; k < kBands; ++k) detail::bandpass (bp[(size_t) k], kBandHz[k], 1.2, sr);
        detail::bandpass (sib, 6500.0, kSibQ, sr);
        lowA.lowpass (sr, 40.0, 0.5412); lowB.lowpass (sr, 40.0, 1.3066);
        meter.prepare (sr);
        clear();
    }
    void clear()
    {
        seq.fetch_add (1);
        for (auto& f : bp) f.reset(); sib.reset(); lowA.reset(); lowB.reset(); meter.reset();
        acc.fill (0.0); sibAcc = 0.0; lowAcc = 0.0; lowSum = 0.0; pos = 0; peak = 0.0;
        sum.fill (0.0); frames = 0; lufsHist.fill (0); sibHist.fill (0); refHist.fill (0); peakSeen = 0.0;
        seq.fetch_add (1);
    }
    inline void process (double l, double r)
    {
        const double m = 0.5 * (l + r);
        meter.process (l, r);
        for (int k = 0; k < kBands; ++k) { const double y = bp[(size_t) k].process (m); acc[(size_t) k] += y * y; }
        { const double y = sib.process (m); sibAcc += y * y; }
        { const double y = lowB.process (lowA.process (m)); lowAcc += y * y; }
        peak = std::max (peak, std::max (std::abs (l), std::abs (r)));
        if (++pos >= frameLen) endFrame();
    }
    // message thread: a consistent copy
    Snapshot snapshot() const
    {
        for (int tries = 0; tries < 8; ++tries)
        {
            const uint32_t s0 = seq.load();
            if (s0 & 1u) continue;
            Snapshot sn = build();
            if (seq.load() == s0) return sn;
        }
        return build();
    }
    double momentaryLufs() const { return meter.momentary(); }

private:
    void endFrame()
    {
        const double L = meter.momentary();
        if (L > -55.0)
        {
            seq.fetch_add (1);
            lufsHist[(size_t) std::clamp ((int) std::lround ((L + 70.0) * 2.0), 0, kLufsBins - 1)]++;
            for (int k = 0; k < kBands; ++k) sum[(size_t) k] += acc[(size_t) k];
            lowSum += lowAcc;
            if (L > -45.0)
            {
                const double fl = (double) frameLen;
                sibHist[(size_t) std::clamp ((int) std::lround (10.0 * std::log10 (sibAcc / fl + 1.0e-12) + 100.0), 0, kSibBins - 1)]++;
                refHist[(size_t) std::clamp ((int) std::lround (10.0 * std::log10 ((acc[5] + acc[6]) / fl + 1.0e-12) + 100.0), 0, kSibBins - 1)]++;
            }
            ++frames; peakSeen = std::max (peakSeen, peak);
            seq.fetch_add (1);
        }
        acc.fill (0.0); sibAcc = 0.0; lowAcc = 0.0; pos = 0; peak = 0.0;
    }
    template <size_t N> static double percentile (const std::array<uint32_t, N>& h, double p, double lo, double step)
    {
        uint64_t n = 0; for (auto c : h) n += c;
        if (n == 0) return lo;
        const double want = p * (double) n; uint64_t run = 0;
        for (size_t i = 0; i < N; ++i) { run += h[i]; if ((double) run >= want) return lo + step * (double) i; }
        return lo + step * (double) (N - 1);
    }
    Snapshot build() const
    {
        Snapshot s; s.seconds = (double) frames * kFrameS; s.valid = frames >= 40;   // 2 s of sound
        if (frames == 0) return s;
        for (int k = 0; k < kBands; ++k) s.bandDb[k] = 10.0 * std::log10 (sum[(size_t) k] / (double) frames / (double) frameLen + 1.0e-18);
        s.lufsP10 = percentile (lufsHist, 0.10, -70.0, 0.5); s.lufsP50 = percentile (lufsHist, 0.50, -70.0, 0.5); s.lufsP95 = percentile (lufsHist, 0.95, -70.0, 0.5);
        s.rumbleDb = 10.0 * std::log10 (lowSum / (double) frames / (double) frameLen + 1.0e-18) - s.bandDb[3];
        s.sibExcessDb = percentile (sibHist, 0.95, -100.0, 1.0) - percentile (refHist, 0.50, -100.0, 1.0);
        s.peakDb = 20.0 * std::log10 (peakSeen + 1.0e-9);
        return s;
    }

    double sr = 48000.0; int frameLen = 2400, pos = 0; uint32_t frames = 0;
    std::array<sk::Biquad, kBands> bp; sk::Biquad sib, lowA, lowB; sk::LoudMeter meter;
    std::array<double, kBands> acc {}, sum {}; double sibAcc = 0.0, lowAcc = 0.0, lowSum = 0.0, peak = 0.0, peakSeen = 0.0;
    std::array<uint32_t, kLufsBins> lufsHist {}; std::array<uint32_t, kSibBins> sibHist {}, refHist {};
    mutable std::atomic<uint32_t> seq { 0 };
};

//==============================================================================
// The Doctor for a track: from what the listener heard and the role, a set of dials (and why).
// Writes: Rumble Filter, Weight, Warmth, Body, Presence, Air, De-ess (+ Ess Frequency), Level (+ Threshold), Punch, Hold Loudness, Target.
inline constexpr double kSibNatural = 6.5;   // calibrated on the synthetic voice of tests/track_test.cpp (sibilants as loud as its vowels allow); not on a real voice
inline bool autoSet (const Snapshot& s, int role, float* params, std::vector<std::string>* notes = nullptr)
{
    auto say = [&] (const std::string& t) { if (notes) notes->push_back (t); };
    auto num = [] (double v, int d = 1) { char b[32]; std::snprintf (b, sizeof b, "%.*f", d, v); return std::string (b); };
    role = std::clamp (role, 0, (int) kNumRoles - 1);
    const RoleInfo& R = kRoles[role];
    if (! s.valid) { say ("Play at least 5 seconds of the track (with the sound in it), then press SET."); return false; }

    auto norm = [] (const double* v, double* out)
    {
        double m = 0; for (int k = 3; k <= 6; ++k) m += v[k]; m /= 4.0;
        for (int k = 0; k < kBands; ++k) out[k] = v[k] - m;
    };
    double M[kBands], T[kBands], Tin[kBands];
    for (int k = 0; k < kBands; ++k) Tin[k] = R.curve[k];
    norm (s.bandDb, M); norm (Tin, T);
    double d[kBands]; for (int k = 0; k < kBands; ++k) d[k] = T[k] - M[k];

    auto eq = [&] (int param, double want, const char* what, const char* hz)
    {
        double g = std::clamp (0.8 * want, -6.0, 6.0); if (std::abs (g) < 0.5) g = 0.0;
        params[param] = (float) g;
        if (g != 0.0) say (std::string (what) + (g > 0 ? " +" : " ") + num (g) + " dB (" + hz + " is " + num (std::abs (want)) + " dB " + (want > 0 ? "below" : "above") + " a typical " + kRoleNames[role] + ")");
    };
    eq (tWeight,   d[2], "Weight", "125 Hz");   // (the 63 Hz band is mostly the filter's skirt on a voice, so it is not used)
    eq (tWarmth,   d[3], "Warmth", "250 Hz");
    eq (tBody,     d[4], "Body", "500 Hz");
    eq (tPresence, 0.5 * (d[6] + d[7]), "Presence", "3.5 kHz");
    eq (tAir,      d[8], "Air", "9 kHz");

    // rumble: the power below 40 Hz against the 250 Hz band (a clean voice measures about -50 dB; a first guess: over -30 dB is a rumble)
    double hp = R.hpHz;
    const bool rumbly = s.rumbleDb > -30.0;
    if (rumbly) hp = std::min (150.0, R.hpHz * 1.5 + 20.0);
    params[tHp] = (float) hp;
    say ("Rumble Filter " + num (hp, 0) + " Hz" + (rumbly ? " (below 40 Hz there is " + num (s.rumbleDb, 0) + " dB against 250 Hz)" : ""));

    if (R.deEssHz > 0.0f)
    {
        const double amount = std::clamp (10.0 + (s.sibExcessDb - kSibNatural) * 15.0, 10.0, 100.0);   // first guess: kSibNatural is where a natural voice sits
        params[tDeEss] = (float) amount; params[tDeEssHz] = R.deEssHz;
        say ("De-ess " + num (amount, 0) + " % (the sibilance peaks " + num (s.sibExcessDb) + " dB against the voice, a natural one about " + num (kSibNatural, 0) + ")");
    }
    else params[tDeEss] = 0.0f;

    const double spread = s.lufsP95 - s.lufsP10;
    const double level = std::clamp ((double) R.level + (spread - R.spreadLu) * 4.0, 0.0, 100.0);
    params[tLevel] = (float) level; params[tLevelThresh] = (float) std::clamp (s.lufsP50 - 2.0, -50.0, -6.0);
    say ("Level " + num (level, 0) + " % from " + num (params[tLevelThresh]) + " dB (the loudness varies " + num (spread) + " LU; a " + kRoleNames[role] + " likes about " + num (R.spreadLu, 0) + ")");
    params[tPunch] = R.punch;
    params[tTargetOn] = 1.0f; params[tTarget] = R.targetLufs;
    say ("Hold Loudness at " + num (R.targetLufs, 0) + " LUFS (heard median " + num (s.lufsP50) + ")");
    if (s.peakDb > -0.5) say ("The input peaks at " + num (s.peakDb) + " dB: it may already be clipped.");
    return true;
}

//==============================================================================
class Engine
{
public:
    struct View { float deEssDb = 0, levelDb = 0, riderDb = 0, punchDb = 0, limitDb = 0, inLufs = -120, outLufs = -120, outPeakDb = -120; };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        limiter.prepare (sr);
        latency = limiter.latency();
        dly.assign ((size_t) (2 * std::max (1, latency)), 0.0); dPos = 0;
        analyzer.prepare (sr); mOut.prepare (sr); mPre.prepare (sr);
        for (int c = 0; c < 2; ++c) { detail::design (hp[c], detail::HighPass, 80.0, 0.0, 0.7071, sr); }
        detail::bandpass (detBp, 6500.0, 1.2, sr);
        cRms = detail::onePole (20.0, sr); cAtt = detail::onePole (15.0, sr); cRel = detail::onePole (250.0, sr);
        cDeFast = detail::onePole (0.4, sr); cDeFastRel = detail::onePole (15.0, sr); cDeSlow = detail::onePole (250.0, sr);
        cPf = detail::onePole (0.3, sr); cPfRel = detail::onePole (6.0, sr); cPs = detail::onePole (20.0, sr); cPsRel = detail::onePole (80.0, sr);
        cPg = detail::onePole (0.25, sr); cPgRel = detail::onePole (10.0, sr); cRider = detail::onePole (60.0, sr); cByp = detail::onePole (8.0, sr); cOut = detail::onePole (10.0, sr);
        last.fill (-1.0e9f); dirty = true;
        reset();
    }
    void reset()
    {
        for (auto& f : hp) f.reset();
        for (auto& ch : eqf) for (auto& f : ch) f.reset();
        for (auto& f : dess) f.reset();
        detBp.reset(); limiter.reset(); mOut.reset(); mPre.reset();
        std::fill (dly.begin(), dly.end(), 0.0); dPos = 0;
        rms = 1.0e-12; grDb = 0.0; deFast = deSlow = 1.0e-9; deRed = 0.0; deApplied = -1.0; pF = pS = 1.0e-9; pG = 0.0;
        riderTarget = 0.0; riderG = 0.0; riderTick = 0; byp = bypTarget; outG = tOut; ctl = 0; viewLimit = 0.0;
        for (auto& r : eqApplied) r = 1.0e9;
    }
    int getLatencySamples() const { return latency; }
    Analyzer& listener() { return analyzer; }
    const Analyzer& listener() const { return analyzer; }

    void setParams (const float* v)
    {
        bool changed = false;
        for (int i = 0; i < kNumTrackParams; ++i) if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
        if (! changed && ! dirty) return;
        dirty = false;
        hpHz = v[tHp];
        eqG[0] = v[tWeight]; eqG[1] = v[tWarmth]; eqG[2] = v[tBody]; eqG[3] = v[tPresence]; eqG[4] = v[tAir];
        deAmt = v[tDeEss] * 0.01; deHz = v[tDeEssHz];
        levelAmt = v[tLevel] * 0.01; levelThr = v[tLevelThresh]; punchAmt = v[tPunch] * 0.01;
        width = v[tWidth] * 0.01; riderOn = v[tTargetOn] > 0.5f; target = v[tTarget];
        tOut = detail::dbLin (v[tOutput]); limiter.setCeiling (detail::dbLin (v[tCeiling]));
        bypTarget = v[tBypass] > 0.5f ? 1.0 : 0.0;
        designStatic();
    }

    // out[0], out[1]; stereo = false: only inL is used and out[1] mirrors out[0]
    inline void process (double inL, double inR, double* out, bool stereo = true)
    {
        if (! stereo) inR = inL;
        analyzer.process (inL, inR);

        // bypass path: the input delayed by the latency
        const int len = std::max (1, latency); const size_t dl = (size_t) (2 * dPos);
        const double bl = dly[dl], br = dly[dl + 1]; dly[dl] = inL; dly[dl + 1] = inR; dPos = (dPos + 1 >= len) ? 0 : dPos + 1;

        double l = inL, r = inR;
        if (hpHz > 1.0) { l = hp[0].process (l); r = hp[1].process (r); }
        for (int b = 0; b < 5; ++b) if (eqOn[b]) { l = eqf[0][(size_t) b].process (l); r = eqf[1][(size_t) b].process (r); }

        if (--ctl <= 0) { ctl = 16; control(); }

        // de-ess
        if (deAmt > 0.0)
        {
            const double det = std::abs (detBp.process (0.5 * (l + r)));
            deFast += (det - deFast) * (det > deFast ? cDeFast : cDeFastRel);
            deSlow += (det - deSlow) * cDeSlow;
            if (deRed != 0.0 || deApplied > 0.0) { l = dess[0].process (l); r = dess[1].process (r); }
        }

        // punch
        if (punchAmt != 0.0)
        {
            const double a = std::abs (0.5 * (l + r));
            pF += (a - pF) * (a > pF ? cPf : cPfRel); pS += (a - pS) * (a > pS ? cPs : cPsRel);
            const double dd = std::clamp (20.0 * std::log10 ((pF + 1.0e-6) / (pS + 1.0e-6)), -12.0, 12.0);
            const double tg = punchAmt * (dd > 0 ? 0.5 * dd : 0.3 * dd);
            pG += (tg - pG) * (std::abs (tg) > std::abs (pG) ? cPg : cPgRel); const double g = detail::dbLin (pG); l *= g; r *= g;
        }

        // leveler
        if (levelAmt > 0.0)
        {
            const double x2 = std::max (l * l, r * r);
            rms += (x2 - rms) * cRms;
            const double L = 10.0 * std::log10 (rms + 1.0e-12);
            const double over = L - levelThr, knee = 6.0, slope = 1.0 - 1.0 / ratio;
            double red = 0.0;
            if (over > knee * 0.5) red = over * slope;
            else if (over > -knee * 0.5) { const double t = over + knee * 0.5; red = slope * t * t / (2.0 * knee); }
            grDb += (red - grDb) * (red > grDb ? cAtt : cRel);
            const double g = detail::dbLin (-grDb + makeup); l *= g; r *= g;
        }
        else grDb = 0.0;

        // hold loudness: feed-forward on the loudness before the rider
        mPre.process (l, r);
        if (riderOn)
        {
            if (++riderTick >= 480)
            {
                riderTick = 0;
                const double st = mPre.shortTerm();
                if (st > -55.0) { const double tg = std::clamp (target - st, -12.0, 12.0); riderTarget += std::clamp (tg - riderTarget, -0.06, 0.06); }
            }
        }
        else riderTarget = 0.0;
        riderG += (riderTarget - riderG) * cRider;
        double g = riderG != 0.0 ? detail::dbLin (riderG) : 1.0;

        if (width != 1.0 && stereo) { const double m = 0.5 * (l + r), s = 0.5 * (l - r) * width; l = m + s; r = m - s; }
        outG += (tOut - outG) * cOut; g *= outG;
        double io[2] = { l * g, r * g };
        limiter.process (io, 2);
        mOut.process (io[0], io[1]);
        viewLimit = limiter.gainReduction();

        byp += (bypTarget - byp) * cByp;
        out[0] = io[0] + (bl - io[0]) * byp;
        out[1] = stereo ? io[1] + (br - io[1]) * byp : out[0];
    }

    void fillView (View& v) const
    {
        v.deEssDb = (float) -deRed; v.levelDb = (float) -grDb; v.riderDb = (float) riderG; v.punchDb = (float) pG;
        v.limitDb = (float) (20.0 * std::log10 (viewLimit + 1.0e-9)); v.inLufs = (float) analyzer.momentaryLufs(); v.outLufs = (float) mOut.momentary();
        v.outPeakDb = (float) mOut.peakDb();
    }

private:
    void designStatic()
    {
        if (hpHz > 1.0) for (int c = 0; c < 2; ++c) detail::design (hp[c], detail::HighPass, hpHz, 0.0, 0.7071, sr);
        static const detail::Kind kinds[5] = { detail::LowShelf, detail::Bell, detail::Bell, detail::Bell, detail::HighShelf };
        static const double fr[5] = { 100.0, 250.0, 500.0, 3500.0, 9000.0 }, qs[5] = { 0.7, 0.9, 0.9, 0.9, 0.7 };
        for (int b = 0; b < 5; ++b)
        {
            eqOn[b] = std::abs (eqG[b]) >= 0.05;
            if (eqOn[b] && std::abs (eqG[b] - eqApplied[(size_t) b]) > 1.0e-6) { for (int c = 0; c < 2; ++c) detail::design (eqf[c][(size_t) b], kinds[b], fr[b], eqG[b], qs[b], sr); eqApplied[(size_t) b] = eqG[b]; }
        }
        detail::bandpass (detBp, deHz, 1.2, sr);
        ratio = 1.0 + 3.0 * levelAmt; makeup = 0.25 * std::max (0.0, -levelThr) * (1.0 - 1.0 / ratio) * levelAmt;
        deApplied = -1.0;
    }
    // every 16 samples: the de-esser's dip
    void control()
    {
        if (deAmt <= 0.0) { deRed = 0.0; return; }
        const double ex = 20.0 * std::log10 ((deFast + 1.0e-9) / (deSlow + 1.0e-9)) - 2.5;
        const double tg = std::clamp (ex * 1.2 * deAmt, 0.0, 14.0);
        deRed += (tg - deRed) * 0.35;
        if (deRed < 0.05 && tg == 0.0) deRed = 0.0;
        if (std::abs (deRed - deApplied) > 0.05 && (deRed > 0.0 || deApplied > 0.0))
        {
            for (int c = 0; c < 2; ++c) detail::design (dess[c], detail::Bell, deHz, -deRed, 2.2, sr);
            deApplied = deRed;
        }
    }

    double sr = 48000.0; int latency = 0, dPos = 0, ctl = 0, riderTick = 0;
    sk::Limiter limiter; sk::LoudMeter mOut, mPre; Analyzer analyzer;
    std::vector<double> dly;
    std::array<sk::Biquad, 2> hp, dess; sk::Biquad detBp;
    std::array<std::array<sk::Biquad, 5>, 2> eqf;
    std::array<double, 5> eqApplied {}; bool eqOn[5] = {};
    double hpHz = 0, eqG[5] = {}, deAmt = 0, deHz = 6500, levelAmt = 0, levelThr = -24, punchAmt = 0, width = 1, target = -23, tOut = 1, outG = 1;
    bool riderOn = false; double bypTarget = 0, byp = 0;
    double ratio = 1, makeup = 0, rms = 1e-12, grDb = 0, deFast = 1e-9, deSlow = 1e-9, deRed = 0, deApplied = -1, pF = 1e-9, pS = 1e-9, pG = 0, riderTarget = 0, riderG = 0, viewLimit = 0;
    double cRms = 0, cAtt = 0, cRel = 0, cDeFast = 0, cDeFastRel = 0, cDeSlow = 0, cPf = 0, cPfRel = 0, cPs = 0, cPsRel = 0, cPg = 0, cPgRel = 0, cRider = 0, cByp = 0, cOut = 0;
    std::array<float, kNumTrackParams> last {}; bool dirty = true;
};
} // namespace trk
} // namespace apo
