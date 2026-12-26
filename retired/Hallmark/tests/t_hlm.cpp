// Hallmark offline test: synthetic assets only (noise bursts, tones); cannot show how it
// behaves on real sounds in a real host.
#include "HallmarkDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>
using namespace hlm;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL %s:%d  ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Asset { int ch; std::vector<std::vector<double>> d; int mask = 0;   // mask: kit slots the channels sit in (0 = the first ch slots)
    int len() const { return (int) d[0].size(); } };

// a decaying noise burst of 'seconds', with 'tailDb' of steady noise under it (a bed)
static Asset burst (int ch, double sr, double seconds, double decayS, double amp, double bedDb = -200, unsigned seed = 1)
{
    std::mt19937 g (seed); std::normal_distribution<double> nd (0.0, 1.0);
    Asset a; a.ch = ch; a.d.assign ((size_t) ch, std::vector<double> ((size_t) (seconds * sr)));
    const double bed = std::pow (10.0, bedDb / 20.0);
    for (size_t i = 0; i < a.d[0].size(); ++i)
    {
        const double t = (double) i / sr, e = std::exp (-t / decayS);
        for (int c = 0; c < ch; ++c) a.d[(size_t) c][i] = (amp * e + bed) * nd (g) * 0.35;
    }
    return a;
}

struct Rig
{
    Dsp d; double sr; float v[kNumParams];
    explicit Rig (double s, float mix = -12, float push = 0, float ceil = -1, float psr = 6) : sr (s)
    {
        for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        v[pMix] = mix; v[pPush] = push; v[pCeiling] = ceil; v[pMinPsr] = psr; v[pAuto] = 0;   // (these tests are the manual passes)
        d.prepare (sr); d.setParams (v);
    }
    // one pass: arm, play the asset with the transport running, stop (the pass ends by itself)
    Asset pass (const Asset& a, bool arm = true, int tailBlocks = 20)
    {
        int slots[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
        if (a.mask) { d.setLayoutMask (a.mask); int k2 = 0; for (int k = 0; k < 8; ++k) if (a.mask >> k & 1) slots[k2++] = k; }
        Asset o; o.mask = a.mask; o.ch = a.ch; o.d.assign ((size_t) a.ch, std::vector<double> (a.d[0].size()));
        if (arm) d.command (0);
        const int n = a.len(), blk = 256;
        for (int s = 0; s < n + (int) (sr * 0.5); s += blk)
        {
            d.setParams (v);
            d.setTransport (120, 0, true);
            for (int i = s; i < std::min (n + (int) (sr * 0.5), s + blk); ++i)
            {
                double in[8] = {}, out[8] = {};
                if (i < n) for (int c = 0; c < a.ch; ++c) in[slots[c]] = a.d[(size_t) c][(size_t) i];
                d.processMulti (in, a.ch, out);
                // the engine's output shifted by the latency lands back in the file
                const int j = i - d.getLatencySamples();
                if (j >= 0 && j < n) for (int c = 0; c < a.ch; ++c) o.d[(size_t) c][(size_t) j] = out[slots[c]];
            }
        }
        (void) tailBlocks;
        d.setTransport (120, 0, false);
        return o;
    }
    Dsp::View view() { Dsp::View w; d.fillView (w); return w; }
};

// pass after pass until the verdict is final; returns the last pass's output (rendered at the gain its stats describe)
static Asset settle (Rig& r, const Asset& a, int maxPasses = 8)
{
    Asset o = r.pass (a);
    for (int k = 0; k < maxPasses; ++k) { o = r.pass (a); if (r.view().verdict != vAgain) break; }
    return o;
}

static double peakDb (const Asset& a) { double p = 0; for (auto& c : a.d) for (double x : c) p = std::max (p, std::abs (x)); return toDb (p); }
static bool finite (const Asset& a) { for (auto& c : a.d) for (double x : c) if (! std::isfinite (x) || std::abs (x) > 1.0001) return false; return true; }

// Momentary max of a rendered asset, measured by a fresh meter (an independent check of the plugin's own number)
static double mmOf (const Asset& a, double sr)
{
    Meter m; m.prepare (sr);
    double ww[8]; int k2 = 0; const int mask = a.mask ? a.mask : (a.ch == 1 ? 1 : a.ch == 2 ? 3 : a.ch == 6 ? 0x3F : 0xFF);
    for (int k = 0; k < 8; ++k) if (mask >> k & 1) ww[k2++] = k == 3 ? (mask == 8 ? 1.0 : 0.0) : (k >= 4 ? 1.41 : 1.0);
    m.setWeights (ww, k2);
    for (int i = 0; i < a.len(); ++i) { double x[8] = {}; for (int c = 0; c < a.ch; ++c) x[c] = a.d[(size_t) c][(size_t) i]; m.push (x, a.ch); }
    return m.maxMM;
}

int main()
{
    // 1. meter: a 1 kHz sine at -23 dBFS peak, stereo, reads about -23 - 3 + 3 (stereo sum) ... check mono vs stereo is +3
    {
        const double sr = 48000;
        Asset m1, m2; m1.ch = 1; m2.ch = 2; m1.d.assign (1, std::vector<double> (48000)); m2.d.assign (2, std::vector<double> (48000));
        for (int i = 0; i < 48000; ++i) { const double s = 0.0707 * std::sin (2 * sk::pi * 1000 * i / sr); m1.d[0][i] = s; m2.d[0][i] = s; m2.d[1][i] = s; }
        const double a = mmOf (m1, sr), b = mmOf (m2, sr);
        std::printf ("meter: mono sine -23 dBFS peak = %.2f LUFS, stereo = %.2f (expect about -26 and -23)\n", a, b);
        CHECK (std::abs (b - a - 3.01) < 0.05, "stereo is +3 over mono");
        CHECK (std::abs (b - (-23.0 - 3.01 + 3.01 + 0.0 - 0.0 + -0.0 - 0.0 + 0.0 + 0.0 - 0.0 - 0.0)) < 3.0, "sane level");
        // LFE is left out; surrounds count 1.41
        Asset f; f.ch = 6; f.d.assign (6, std::vector<double> (48000, 0.0));
        for (int i = 0; i < 48000; ++i) f.d[3][i] = 0.5 * std::sin (2 * sk::pi * 60 * i / sr);
        CHECK (mmOf (f, sr) < -100, "LFE only reads silence");
    }

    // 2. the standard: peaky, dense, quiet assets at 96 kHz, 2 channels
    struct Case { const char* name; double decay, amp, bed; float mix; float push; };
    const Case cases[] = {
        { "explosion (peaky)", 0.18, 1.0, -200, -12, 0 },
        { "explosion, mix -9", 0.18, 1.0, -200, -9, 0 },
        { "dense roar",        3.0,  1.0, -200, -12, 0 },
        { "quiet foley",       0.05, 0.02, -200, -21, 0 },
        { "ambience bed",      9.0,  0.01, -200, -21, 0 },
        { "peaky + push 3",    0.18, 1.0, -200, -12, 3 },
        { "peaky, mix -21",    0.12, 1.0, -200, -21, 0 },
    };
    for (const auto& c : cases)
    {
        const double sr = 96000;
        const Asset a = burst (2, sr, 3.0, c.decay, c.amp, c.bed);
        Rig r (sr, c.mix, c.push);
        const Asset o = settle (r, a);
        const auto v = r.view();
        const double pk = peakDb (o), mm = mmOf (o, sr), floorMM = std::max (c.mix + 3.0, -16.0);
        std::printf ("%-20s mix %+3.0f push %.0f | dry pk %6.2f MM %6.2f | out pk %6.2f MM %6.2f PSR %5.2f | floor %5.1f target %6.2f gain %+6.2f | passes %d verdict %d\n",
                     c.name, (double) c.mix, (double) c.push, (double) v.dryPk, (double) v.dryMM, pk, mm, pk - mm, floorMM, (double) v.targetMM, (double) v.gainDb, v.passes, v.verdict);
        CHECK (finite (o), "%s finite", c.name);
        CHECK (pk <= -1.0 + 1e-6, "%s peak under the ceiling (%.3f)", c.name, pk);
        CHECK (mm >= floorMM - 0.6 || v.verdict == vQuiet, "%s reaches the floor (mm %.2f floor %.1f)", c.name, mm, floorMM);
        CHECK (std::abs (v.outMM - mm) < 0.15, "own measure agrees with an independent meter (%.2f vs %.2f)", (double) v.outMM, mm);
        CHECK (v.verdict == vOk || v.verdict == vSquashed || v.verdict == vQuiet, "%s ended on a verdict, not 'play again' (%d)", c.name, v.verdict);
    }

    // 3. the peaky explosion lands where the standard says (peak -1, MM -9, PSR 8) at 44.1, 48 and 96 kHz
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        const Asset a = burst (2, sr, 3.0, 0.18, 1.0);
        Rig r (sr);
        settle (r, a);
        const auto v = r.view();
        std::printf ("sr %6.0f: out pk %.2f MM %.2f verdict %d passes %d srInfo %d\n", sr, (double) v.outPk, (double) v.outMM, v.verdict, v.passes, v.sr);
        CHECK (std::abs (v.outMM - (-9.0)) < 0.6, "MM %.2f near -9", (double) v.outMM);
        CHECK (v.outPk <= -0.99, "peak");
    }

    // 4. 1, 2, 6 and 8 channels
    for (int ch : { 1, 2, 6, 8 })
    {
        const double sr = 96000;
        const Asset a = burst (ch, sr, 2.0, 0.15, 1.0);
        Rig r (sr);
        const Asset o = settle (r, a);
        const auto v = r.view();
        std::printf ("%d ch: out pk %.2f MM %.2f verdict %d\n", ch, peakDb (o), mmOf (o, sr), v.verdict);
        CHECK (finite (o) && peakDb (o) <= -0.99, "%d ch peak", ch);
        CHECK (mmOf (o, sr) >= -9.0 - 0.6 || v.verdict == vQuiet, "%d ch loudness %.2f reaches the floor or says so", ch, mmOf (o, sr));
    }

    // 4b. the host's layouts, placed by type: quad is L R Ls Rs (never L R C LFE), 5.0 has no LFE, an LFE-only track is measured
    {
        const double sr = 96000;
        struct L { const char* name; int mask; };
        const L layouts[] = { { "LFE only", 0x08 }, { "mono", 0x04 }, { "stereo", 0x03 }, { "quad", 0x33 }, { "5.0", 0x37 }, { "5.1", 0x3F }, { "7.1", 0xFF } };
        double dryOf[7]; int li = 0;
        for (const auto& l : layouts)
        {
            int ch = 0; for (int k = 0; k < 8; ++k) ch += l.mask >> k & 1;
            Asset a = burst (ch, sr, 2.0, 3.0, 0.5);   // steady-ish noise, the same level in every channel
            a.mask = l.mask;
            Rig r (sr);
            const Asset o = settle (r, a);
            const auto v = r.view();
            std::printf ("%-8s mask %02X: %d ch, dry MM %.2f, out pk %.2f MM %.2f verdict %d\n", l.name, l.mask, v.channels, (double) v.dryMM, peakDb (o), mmOf (o, sr), v.verdict);
            dryOf[li++] = v.dryMM;
            CHECK (v.channels == ch, "%s channel count", l.name);
            CHECK (finite (o) && peakDb (o) <= -0.99, "%s peak held", l.name);
            CHECK (v.verdict != vNone && v.verdict != vAgain, "%s measured (a lone LFE is not silent)", l.name);
            CHECK (std::abs (mmOf (o, sr) - (double) v.outMM) < 0.15, "%s own meter agrees", l.name);
        }
        // the same noise on four channels reads 10 log ((2 + 2 x 1.41) / 2) = 3.8 dB over stereo in quad; it would be 0 if the 4th channel were read as an LFE and dropped
        CHECK (std::abs ((dryOf[3] - dryOf[2]) - 10.0 * std::log10 ((2.0 + 2.0 * 1.41) / 2.0)) < 0.7, "quad's Ls Rs count at x1.41 (not dropped as an LFE): %.2f", dryOf[3] - dryOf[2]);
        // output lands only on the slots the layout has
        Asset q = burst (4, sr, 1.0, 0.3, 0.5); q.mask = 0x33;
        Dsp d; d.prepare (sr); float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pAuto] = 0; d.setParams (v); d.setLayoutMask (0x33);
        double in[8] = {}, out[8];
        for (int i = 0; i < 4000; ++i) { for (int c = 0; c < 8; ++c) in[c] = (c == 0 || c == 1 || c == 4 || c == 5) ? 0.3 * std::sin (i * 0.05 + c) : 0.0; d.processMulti (in, 4, out); }
        CHECK (out[2] == 0.0 && out[3] == 0.0 && out[6] == 0.0 && out[7] == 0.0 && std::abs (out[4]) > 0.0, "quad writes L R Ls Rs only");
    }

    // 5. nothing measured: the guard only holds the peak; Hear Original is the input delayed bit for bit
    {
        const double sr = 48000;
        Asset a = burst (2, sr, 1.0, 0.3, 4.0);   // far over full scale
        for (auto& c : a.d) for (double& x : c) x = std::max (-3.0, std::min (3.0, x));
        Rig r (sr);
        const Asset o = r.pass (a, false);
        CHECK (peakDb (o) <= -0.99, "unmeasured sound is still held at the peak (%.2f)", peakDb (o));
        CHECK (r.view().verdict == vNone, "verdict says not measured");
        Rig q (sr); q.v[pOriginal] = 1; q.d.setParams (q.v);
        const Asset b = burst (2, sr, 1.0, 0.3, 0.5);
        const Asset ob = q.pass (b, false);
        double worst = 0; for (int c = 0; c < 2; ++c) for (size_t i = 0; i < b.d[0].size(); ++i) worst = std::max (worst, std::abs (ob.d[(size_t) c][i] - b.d[(size_t) c][i]));
        CHECK (worst < 1e-12, "Hear Original = input delayed (worst diff %.3g)", worst);
    }

    // 6. saving and restoring the measurement; changing a setting asks for a fresh pass; clear
    {
        const double sr = 96000;
        const Asset a = burst (2, sr, 2.0, 0.2, 1.0);
        Rig r (sr);
        settle (r, a);
        const std::string s = r.d.saveExtra();
        const auto v0 = r.view();
        Rig q (sr);
        CHECK (q.d.loadExtra (s), "stage");
        q.d.setParams (q.v);
        const auto v1 = q.view();
        CHECK (std::abs (v1.gainDb - v0.gainDb) < 1e-4 && v1.verdict == v0.verdict && v1.verdict == vOk, "restored: gain %.3f vs %.3f, verdict %d", (double) v1.gainDb, (double) v0.gainDb, v1.verdict);
        q.v[pMix] = -15; q.d.setParams (q.v);
        CHECK (q.view().verdict == vAgain, "a new Mix target asks for another pass");
        settle (q, a);
        std::printf ("after mix -15: floor %.1f, out MM %.2f, verdict %d\n", (double) q.view().floorMM, (double) q.view().outMM, q.view().verdict);
        q.d.command (1);
        CHECK (q.view().verdict == vNone && q.d.saveExtra().empty(), "cleared");
        // a different sound replaces the measurement
        Rig w (sr);
        settle (w, a);
        const Asset b = burst (2, sr, 2.0, 1.5, 0.3, -200, 9);
        w.pass (b);
        CHECK (w.view().verdict == vAgain, "a different sound needs a second pass");
        settle (w, b);
        CHECK (std::abs (w.view().dryMM - mmOf (b, sr)) < 0.1, "new dry stats");
    }

    // 7. every preset and extreme settings at 3 sample rates: finite and under the ceiling
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int pi = 0; pi < (int) presets().size() + 2; ++pi)
        {
            Rig r (sr);
            if (pi < (int) presets().size()) for (auto& pv : presets()[(size_t) pi].values) r.v[pv.first] = (float) pv.second;
            else { r.v[pMix] = pi == (int) presets().size() ? -30 : -6; r.v[pPush] = 9; r.v[pCeiling] = pi == (int) presets().size() ? -6 : -0.1f; }
            const Asset a = burst (2, sr, 1.5, 0.3, 1.0);
            const Asset o = settle (r, a);
            CHECK (finite (o), "preset %d at %.0f finite", pi, sr);
            CHECK (peakDb (o) <= (double) r.v[pCeiling] + 1e-6, "preset %d peak %.3f over %.2f", pi, peakDb (o), (double) r.v[pCeiling]);
        }

    // 8. silence, DC, full-scale square wave
    {
        const double sr = 48000;
        Asset z; z.ch = 2; z.d.assign (2, std::vector<double> (48000, 0.0));
        Rig r (sr); r.pass (z); r.pass (z);
        CHECK (r.view().verdict == vNone && finite (r.pass (z, false)), "silence leaves it unmeasured");
        Asset dc; dc.ch = 2; dc.d.assign (2, std::vector<double> (48000, 0.9));
        Rig q (sr); for (int k = 0; k < 3; ++k) q.pass (dc);
        CHECK (finite (q.pass (dc, false)), "DC finite");
        Asset sq; sq.ch = 2; sq.d.assign (2, std::vector<double> (48000));
        for (int i = 0; i < 48000; ++i) sq.d[0][i] = sq.d[1][i] = (i / 24 % 2) ? 1.0 : -1.0;
        Rig p (sr);
        const Asset o = settle (p, sq);
        CHECK (finite (o) && peakDb (o) <= -0.99, "square wave held (%.2f)", peakDb (o));
        std::printf ("square: verdict %d, out MM %.2f\n", p.view().verdict, (double) p.view().outMM);
    }

    // 9. repeatable, and CPU
    {
        const double sr = 96000;
        const Asset a = burst (2, sr, 2.0, 0.2, 1.0);
        Rig r1 (sr), r2 (sr);
        const Asset o1 = settle (r1, a), o2 = settle (r2, a);
        CHECK (o1.d == o2.d, "repeat is identical");
        const Asset big = burst (8, sr, 10.0, 1.0, 1.0);
        Rig r (sr);
        const auto t0 = std::chrono::steady_clock::now();
        r.pass (big);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU, 8 channels at 96 kHz: %.2f %% of a core\n", 100.0 * s / 10.5);
    }

    //---------------------------------------------------------------- Auto Export: no MEASURE, the gain follows from what it has heard
    {
        std::printf ("\n[Auto Export]\n");
        const double sr = 48000.0;
        struct Case { const char* name; Asset a; float mix; float push; };
        std::vector<Case> cases;
        cases.push_back ({ "short decaying hit, mix -12", burst (2, sr, 1.2, 0.12, 0.2), -12, 0 });
        cases.push_back ({ "3 s burst, mix -18", burst (2, sr, 3.0, 0.6, 0.05), -18, 0 });
        cases.push_back ({ "quiet pad with a late hit, mix -12", burst (2, sr, 4.0, 5.0, 0.01, -200, 3), -12, 0 });
        cases.push_back ({ "loud burst, mix -12, push 3", burst (2, sr, 2.0, 0.3, 0.9), -12, 3 });
        for (auto& cs : cases)
        {
            Dsp d; d.prepare (sr); float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
            v[pMix] = cs.mix; v[pPush] = cs.push; v[pAuto] = 2;   // 6 s
            d.setParams (v); d.setTransport (0, 0, false); d.setTransport (0, 0, true);
            const int n = cs.a.len(), L = d.getLatencySamples(), total = n + L + 4800;   // (the verdict is read before the long silence restarts it)
            Meter om; om.prepare (sr); double ww[2] = { 1, 1 }; om.setWeights (ww, 2);
            std::vector<double> oL ((size_t) n, 0.0);
            double pkOut = 0; bool nan = false;
            for (int i = 0; i < total; ++i)
            {
                double in[8] = {}, out[8] = {};
                if (i < n) { in[0] = cs.a.d[0][(size_t) i]; in[1] = cs.a.d[1][(size_t) i]; }
                d.processMulti (in, 2, out);
                if (! std::isfinite (out[0])) nan = true;
                const int j = i - L;
                if (j >= 0 && j < n) { double o2[2] = { out[0], out[1] }; om.push (o2, 2); pkOut = std::max (pkOut, std::max (std::abs (out[0]), std::abs (out[1]))); }
            }
            Dsp::View vw; d.fillView (vw);
            const double floorMM = std::max (cs.mix + kMinOverMix, kAbsFloor);
            std::printf ("%-36s latency %d (%.2f s) | floor %.1f MM, push %.0f | out MM %.2f, peak %.2f dBFS | verdict %d, gain %.1f dB, corr %.1f\n",
                         cs.name, L, L / sr, floorMM, (double) cs.push, om.maxMM, toDb (pkOut), vw.verdict, (double) vw.gainDb, (double) vw.corrDb);
            CHECK (! nan, "auto: finite");
            CHECK (toDb (pkOut) <= -1.0 + 0.1, "auto: peak under the ceiling (%.2f)", toDb (pkOut));
            // at least the aim; a sound that reaches the Peak before the floor is only turned up to the Peak (louder than the aim is right then)
            CHECK (om.maxMM > floorMM + cs.push - 1.5, "auto: loudness reaches the aim (%.2f vs %.2f)", om.maxMM, floorMM + cs.push);
            CHECK (om.maxMM < floorMM + cs.push + 1.0 || toDb (pkOut) > -1.15, "auto: not louder than needed unless peak-limited (%.2f vs %.2f)", om.maxMM, floorMM + cs.push);
        }
    }
    std::printf (fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
