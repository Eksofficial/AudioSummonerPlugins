// Warband 2.0: Recruits, Enlist, Rally and Charge (offline, no JUCE).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I Common/Source -I plugins/standalones/Warband/Source plugins/standalones/Warband/tests/t_recruits.cpp
#include "WarbandDsp.h"
#include <chrono>
#include <cstdio>
#include <cstring>
using namespace wb;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static const double SR = 48000.0;

// A synthetic "voice": a harmonic tone at f0 with a vowel-ish formant and a syllable envelope, after `lead` s of silence.
static std::vector<float> voice (double f0, double formant, double secs, double lead, double rate, unsigned seed)
{
    std::mt19937 r (seed); std::uniform_real_distribution<double> u (-1, 1);
    std::vector<float> x ((size_t) ((secs + lead) * rate), 0.0f);
    double ph = 0.0;
    for (size_t i = (size_t) (lead * rate); i < x.size(); ++i)
    {
        const double t = (double) i / rate - lead;
        const double syl = 0.5 - 0.5 * std::cos (2 * M_PI * t * 3.0);
        const double f = f0 * (1.0 + 0.03 * std::sin (2 * M_PI * 0.7 * t));
        ph += f / rate;
        double s = 0.0;
        for (int h = 1; h <= 12; ++h)
        {
            const double fh = f * h;
            const double w = 1.0 / (1.0 + std::pow ((fh - formant) / 300.0, 2)) + 0.15 / h;
            s += w * std::sin (2 * M_PI * ph * h);
        }
        x[i] = (float) (0.15 * syl * s + 0.002 * u (r));
    }
    return x;
}

static double goertzel (const std::vector<double>& x, size_t a, size_t b, double f)
{
    const double w = 2 * M_PI * f / SR, c = 2 * std::cos (w);
    double s1 = 0, s2 = 0;
    for (size_t i = a; i < b; ++i) { const double s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
    return std::sqrt (s1 * s1 + s2 * s2 - c * s1 * s2) / (double) (b - a);
}
static double rms (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += x[i] * x[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }
static double db (double x) { return 20 * std::log10 (x + 1e-12); }

struct Setup
{
    const float* preset = kPresets[0].v;
    sk::OutMode mode = sk::OutMode::stereo;
    RecruitBank* bank = nullptr;
    double share = 1.0, rally = 0.0, charge = 0.0;
    bool loop = false;
    unsigned seed = 5;
};

static std::vector<double> run (const Setup& s, const std::vector<double>& in, WarbandDsp* keep = nullptr, double* cpu = nullptr)
{
    WarbandDsp local;
    WarbandDsp& d = keep ? *keep : local;
    d.prepare (SR); d.regenerate (s.seed);
    float pre[3] = {0,0,0}, post[3] = {0,0,0};
    d.setTone (pre, post, 0.6, 6.0);
    d.setOutput (s.mode, 0.3, 0.3);
    float lay[20] = {}; d.setLayers (lay);
    if (s.bank) { s.bank->makeRings (d.ringSize()); d.setRecruits (s.bank); }
    d.setRecruitMix (s.share, s.loop);
    d.setRally (s.rally);
    float v[kNumParams]; std::memcpy (v, s.preset, sizeof v);
    applyCharge (v, (float) s.charge);
    d.setParams (v);
    std::vector<double> out (in.size());
    double o[sk::MaxOut];
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < in.size(); ++i)
    {
        if (i % 256 == 0) d.setParams (v);
        d.process (in[i], in[i], o);
        double sum = 0; for (double q : o) sum += q;
        if (! std::isfinite (sum)) { ++fails; std::printf ("FAIL: NaN at %zu\n", i); return out; }
        out[i] = o[0] + o[1];
    }
    if (cpu) *cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (in.size() / SR);
    return out;
}

int main()
{
    // ---- prepareRecruit: trimmed, faded, levelled, any rate ----
    RecruitBank bank;
    const double f0s[3] = { 130.0, 205.0, 290.0 }, fms[3] = { 700.0, 1100.0, 1700.0 };
    for (int k = 0; k < 3; ++k)
    {
        const double rate = k == 1 ? 44100.0 : 48000.0;
        auto x = voice (f0s[k], fms[k], 1.6, 0.4, rate, 11 + k);
        const float* ch[1] = { x.data() };
        bank.slot[(size_t) k] = prepareRecruit (ch, 1, (int) x.size(), rate, "R" + std::to_string (k));
        const auto& r = bank.slot[(size_t) k];
        double q = 0; for (float y : r.data) q += (double) y * y;
        const double len = r.data.size() / rate;
        std::printf ("recruit %d: %.2f s (was %.2f), rms %.1f dBFS overall\n", k, len, x.size() / rate, db (std::sqrt (q / r.data.size())));
        CHECK (len < 1.7 && len > 1.5, "recruit %d head not trimmed: %.2f s", k, len);
        CHECK (std::abs (r.data.front()) < 1e-6f && std::abs (r.data.back()) < 1e-6f, "recruit %d ends not faded", k);
    }
    {
        std::vector<float> z (48000, 0.0f); const float* ch[1] = { z.data() };
        CHECK (prepareRecruit (ch, 1, 48000, 48000, "silence").empty(), "a silent file became a recruit");
    }
    CHECK (bank.count() == 3, "bank count %d", bank.count());

    // the input: a 500 Hz "voice" speaking 0.9 s phrases with 1.1 s of quiet between (5 phrases), then 2 s of quiet
    std::vector<double> in ((size_t) (SR * 12.0), 0.0);
    {
        auto ph = voice (500.0, 1500.0, 0.9, 0.0, SR, 3);
        for (int p = 0; p < 5; ++p)
            for (size_t i = 0; i < ph.size(); ++i) in[(size_t) (p * 2.0 * SR) + i] = ph[i] * 1.5;
    }

    // ---- empty bank / share 0: the sound is exactly 1.x ----
    {
        Setup s; s.preset = kPresets[2].v;
        auto a = run (s, in);
        Setup s2 = s; RecruitBank empty; s2.bank = &empty;
        auto b = run (s2, in);
        Setup s3 = s; s3.bank = &bank; s3.share = 0.0;
        auto c = run (s3, in);
        CHECK (a == b, "an empty bank changes the sound");
        CHECK (a == c, "recruits at 0 %% change the sound");
    }

    // ---- Follow: the recruits speak in the army, with each phrase ----
    const size_t p0 = (size_t) (SR * 4.2), p1 = (size_t) (SR * 5.0);     // inside the third phrase
    {
        Setup s; s.preset = kPresets[0].v;
        auto noR = run (s, in);
        s.bank = &bank; s.share = 1.0;
        auto withR = run (s, in);
        double rec = 0, recNo = 0;
        for (double f : f0s) { rec += goertzel (withR, p0, p1, f); recNo += goertzel (noR, p0, p1, f); }
        std::printf ("recruit fundamentals: %.1f dB with recruits vs without\n", db (rec / recNo));
        CHECK (rec > recNo * 4.0, "the recruits' voices are not heard in the army (%.1f dB)", db (rec / recNo));
        const double lvR = rms (withR, p0, p1), lvN = rms (noR, p0, p1);
        std::printf ("army level with recruits %.1f dB re your own army\n", db (lvR / lvN));
        CHECK (std::abs (db (lvR / lvN)) < 9.0, "recruits sit far from your level: %.1f dB", db (lvR / lvN));
        // after the last phrase (ends at 8.9 s) the recruits stop: by 11 s only a trace of the tail
        const double tail = rms (withR, (size_t) (SR * 11.0), (size_t) (SR * 12.0));
        CHECK (db (tail / lvR) < -30.0, "recruits keep talking after you stop: %.1f dB", db (tail / lvR));
        // half the army: the input's own clones are back too
        s.share = 0.5;
        auto half = run (s, in);
        {
            // with silent recruits all that is left is your own voice: none of it at 100 %, about half the army at 50 %
            RecruitBank mute;
            for (int k = 0; k < 4; ++k) { mute.slot[(size_t) k].rate = SR; mute.slot[(size_t) k].data.assign ((size_t) SR, 0.0f); }
            mute.makeRings (bank.ringSize);
            Setup m = s; m.bank = &mute;
            m.share = 1.0; const double y0 = rms (run (m, in), p0, p1);
            m.share = 0.5; const double yH = rms (run (m, in), p0, p1);
            std::printf ("your own voice: all recruits %.1f dB, half %.1f dB, no recruits 0 dB\n", db (y0 / lvN), db (yH / lvN));
            CHECK (db (yH / lvN) > -9.0 && db (yH / lvN) < 0.5 && yH > y0 * 1.4, "Recruits 50 %% does not bring your own voice back");
        }
        // repeatable
        s.share = 1.0;
        CHECK (run (s, in) == withR, "two runs with recruits differ");
    }

    // ---- Loop: a crowd with no input ----
    {
        std::vector<double> silent ((size_t) (SR * 4.0), 0.0);
        Setup s; s.bank = &bank; s.loop = true;
        auto o = run (s, silent);
        const double lv = rms (o, (size_t) (SR * 1.0), (size_t) (SR * 4.0));
        std::printf ("Loop on silence: %.1f dBFS\n", db (lv));
        CHECK (lv > 0.01, "Loop gives no crowd on an empty track: %.1f dB", db (lv));
        s.loop = false;
        auto f = run (s, silent);
        CHECK (rms (f, 0, f.size()) < 1e-6, "Follow on an empty track is not silent");
    }

    // ---- every preset and output with recruits: finite, under the ceiling ----
    {
        int n = 0; double worst = 0;
        std::vector<double> shortIn (in.begin(), in.begin() + (size_t) (SR * 3.0));
        for (int pi = 0; pi < kNumPresets; ++pi)
            for (int m = 0; m < 3; ++m)
            {
                Setup s; s.preset = kPresets[pi].v; s.bank = &bank; s.share = (pi % 3) / 2.0; s.loop = pi % 4 == 0;
                s.rally = (pi % 5) / 4.0; s.charge = (pi % 7) / 6.0;
                s.mode = m == 0 ? sk::OutMode::stereo : (m == 1 ? sk::OutMode::surround51 : sk::OutMode::binaural);
                auto o = run (s, shortIn);
                for (double q : o) worst = std::max (worst, std::abs (q) * 0.5);
                ++n;
            }
        std::printf ("%d preset x output runs with recruits, loudest L+R/2 %.2f\n", n, worst);
        CHECK (worst < 1.2, "a run went far over the ceiling: %.2f", worst);
    }

    // ---- CPU: 128 voices, 8 recruits ----
    {
        RecruitBank big;
        for (int k = 0; k < kMaxRecruits; ++k) big.slot[(size_t) k] = bank.slot[(size_t) (k % 3)];
        Setup s; s.preset = kPresets[7].v;   // Thousand Strong
        double c0 = 0, c1 = 0;
        std::vector<double> shortIn (in.begin(), in.begin() + (size_t) (SR * 4.0));
        run (s, shortIn, nullptr, &c0);
        s.bank = &big; run (s, shortIn, nullptr, &c1);
        std::printf ("CPU (one core, real time = 100 %%): %.1f %% without, %.1f %% with 8 recruits\n", c0 * 100, c1 * 100);
        CHECK (c1 < c0 * 1.35 + 0.01, "recruits cost too much: %.1f vs %.1f %%", c1 * 100, c0 * 100);
    }

    // ---- Enlist: the next phrase is captured ----
    {
        WarbandDsp d; Setup s;
        d.prepare (SR);
        d.armEnlist();
        CHECK (d.enlistState() == 1, "Enlist did not arm");
        double o[sk::MaxOut];
        float pre[3] = {}, post[3] = {}; d.setTone (pre, post, 0.6, 6.0); d.setOutput (sk::OutMode::stereo, 0.3, 0.3);
        float lay[20] = {}; d.setLayers (lay); d.setParams (kPresets[0].v);
        std::vector<float> got;
        for (size_t i = 0; i < (size_t) (SR * 3.5); ++i) { d.process (in[i], in[i], o); if (d.enlistState() == 3 && got.empty()) d.takeEnlist (got); }
        const double secs = got.size() / SR;
        std::printf ("Enlist captured %.2f s (phrase 0.90 s + 40 ms before + 0.35 s quiet)\n", secs);
        CHECK (secs > 1.1 && secs < 1.5, "Enlist captured %.2f s", secs);
        CHECK (d.enlistState() == 0, "Enlist not back to idle");
        const float* ch[1] = { got.data() };
        auto r = prepareRecruit (ch, 1, (int) got.size(), SR, "Take 1");
        CHECK (! r.empty() && r.data.size() / SR < 1.05, "the enlisted take does not trim to the phrase: %.2f s", r.data.size() / SR);
    }

    // ---- Rally: a whisper brings a handful, a shout everyone ----
    {
        WarbandDsp d; Setup s; s.rally = 1.0;
        std::vector<double> lv ((size_t) (SR * 6.0), 0.0);
        auto ph = voice (300.0, 1200.0, 6.0, 0.0, SR, 9);
        for (size_t i = 0; i < lv.size(); ++i) lv[i] = ph[i] * (i < SR * 3.0 ? 2.0 : 2.0 * std::pow (10.0, -32.0 / 20.0));
        float v[kNumParams]; std::memcpy (v, kPresets[0].v, sizeof v); v[pSize] = 64;
        d.prepare (SR); d.regenerate (5); float pre[3] = {}, post[3] = {}; d.setTone (pre, post, 0.6, 6.0);
        d.setOutput (sk::OutMode::stereo, 0.3, 0.3); float lay[20] = {}; d.setLayers (lay); d.setRally (1.0); d.setParams (v);
        double o[sk::MaxOut]; int loud = 0, quiet = 0;
        for (size_t i = 0; i < lv.size(); ++i) { d.process (lv[i], lv[i], o); if (i == (size_t) (SR * 2.5)) loud = d.liveVoices(); if (i == (size_t) (SR * 5.5)) quiet = d.liveVoices(); }
        std::printf ("Rally 100 %%, Army 64: shouting %d voices, 32 dB quieter %d voices\n", loud, quiet);
        CHECK (loud >= 58, "a shout does not bring the army: %d", loud);
        CHECK (quiet <= 12, "a whisper still brings %d", quiet);
        d.setRally (0.0); d.process (0, 0, o);
        CHECK (d.liveVoices() == 64, "Rally 0 does not give the whole army back");
    }

    // ---- Charge ----
    {
        float v[kNumParams]; std::memcpy (v, kPresets[3].v, sizeof v);
        float w[kNumParams]; std::memcpy (w, v, sizeof v);
        applyCharge (w, 0.0f);
        CHECK (std::memcmp (v, w, sizeof v) == 0, "Charge 0 changes a value");
        applyCharge (w, 1.0f);
        CHECK (w[pDistance] == 2.0f && w[pForest] == 0.0f, "Charge 100 is not upon you: %.1f m", w[pDistance]);
        bool inRange = true;
        for (int i = 0; i < kNumParams; ++i) inRange = inRange && w[i] >= kParams[i].lo - 1e-4f && w[i] <= kParams[i].hi + 1e-4f;
        CHECK (inRange, "Charge pushes a value out of its range");
        Setup s; s.preset = kPresets[3].v;   // Horizon Battle Line: far
        auto far = run (s, in);
        s.charge = 1.0;
        auto near = run (s, in);
        const double hf = goertzel (near, p0, p1, 4500.0) / std::max (1e-12, goertzel (far, p0, p1, 4500.0));
        std::printf ("Charge 100 vs 0 on Horizon Battle Line: level %+.1f dB, 4.5 kHz %+.1f dB\n", db (rms (near, p0, p1) / rms (far, p0, p1)), db (hf));
        CHECK (hf > 2.0, "Charge does not brighten the army (closer)");
    }


    // ===== 2.0.1 =====
    // ---- Charge glide: a sweep re-seats the soldiers with a crossfade, none drops out ----
    {
        WarbandDsp d; d.prepare (SR); d.regenerate (5);
        float pre[3] = {}, post[3] = {}; d.setTone (pre, post, 0.6, 6.0); d.setOutput (sk::OutMode::stereo, 0.3, 0.3);
        float lay[20] = {}; d.setLayers (lay);
        float base[kNumParams]; std::memcpy (base, kPresets[3].v, sizeof base);
        double o[sk::MaxOut], lo = 1e9; bool fin = true;
        std::vector<double> e;
        double acc = 0; int cnt = 0;
        for (int i = 0; i < (int) (SR * 5); ++i)
        {
            if (i % 256 == 0) { float v[kNumParams]; std::memcpy (v, base, sizeof v); const double c = i < SR ? 0.0 : (i < SR * 3 ? (i - SR) / (SR * 2) : 1.0); applyCharge (v, (float) c); d.setParams (v); }
            const double x = 0.2 * std::sin (2 * M_PI * 220.0 * i / SR);
            d.process (x, x, o); fin = fin && std::isfinite (o[0]);
            acc += o[0] * o[0]; if (++cnt == 480) { e.push_back (acc / cnt); acc = 0; cnt = 0; }
        }
        (void) lo;
        std::printf ("Charge sweep 0 -> 100 %% over 2 s, 64 voices: %ld crossfaded re-seats, %ld drop-outs\n", d.reseats, d.dropouts);
        CHECK (fin, "Charge sweep: NaN");
        CHECK (d.dropouts == 0, "Charge still drops soldiers out: %ld", d.dropouts);
        CHECK (d.reseats > 0, "the sweep re-seated nobody (test not testing)");
    }
    // ---- resampling: a 96 kHz recruit's top end does not fold down into a 48 kHz session ----
    {
        RecruitSound r; r.rate = 96000.0; r.data.resize (96000);
        for (int i = 0; i < 96000; ++i) r.data[(size_t) i] = (float) (0.3 * std::sin (2 * M_PI * 1000.0 * i / 96000.0) + 0.3 * std::sin (2 * M_PI * 30000.0 * i / 96000.0));
        auto c = resampleRecruit (r, 48000.0);
        std::vector<double> x (c.data.begin(), c.data.end());
        const double a1 = goertzel (x, 2000, 46000, 1000.0), al = goertzel (x, 2000, 46000, 18000.0);
        std::printf ("96 -> 48 kHz: 1 kHz at %.2f dB, the 30 kHz tone folded to 18 kHz at %.1f dB\n", db (a1 / 0.15), db (al / 0.15));
        CHECK (std::abs (db (a1 / 0.15)) < 0.2, "resampling changes the level at 1 kHz: %.2f dB", db (a1 / 0.15));
        CHECK (db (al / 0.15) < -60.0, "the top end folds down: %.1f dB", db (al / 0.15));
        auto u = resampleRecruit (bank.slot[1], 48000.0);   // the 44.1 kHz recruit
        CHECK (std::abs ((double) u.data.size() / bank.slot[1].data.size() - 48000.0 / 44100.0) < 0.001, "44.1 -> 48 kHz length wrong");
    }
    // ---- loudness, not strength: a dark and a bright recruit come out at the same K-weighted loudness ----
    {
        std::mt19937 r (4); std::normal_distribution<double> g (0, 1);
        std::vector<float> dark (96000), bright (96000);
        double l1 = 0, l2 = 0, h1 = 0;
        for (int i = 0; i < 96000; ++i)
        {
            const double w = g (r) * 0.1;
            l1 += 0.03 * (w - l1); l2 += 0.03 * (l1 - l2);    // a dark noise
            h1 += 0.6 * (w - h1);
            dark[(size_t) i] = (float) (l2 * 8.0);
            bright[(size_t) i] = (float) (w - h1);            // a bright one
        }
        const float* c1[1] = { dark.data() }; const float* c2[1] = { bright.data() };
        auto a = prepareRecruit (c1, 1, 96000, 48000, "dark"), b = prepareRecruit (c2, 1, 96000, 48000, "bright");
        auto pr = [] (const RecruitSound& q) { double s = 0; for (float y : q.data) s += (double) y * y; return std::sqrt (s / q.data.size()); };
        std::printf ("levelled by loudness: plain level of the bright recruit %.1f dB re the dark one\n", db (pr (b) / pr (a)));
        CHECK (db (pr (b) / pr (a)) < -1.5, "a bright recruit is not set lower than a dark one (plain level, not loudness)");
    }
    // ---- Lock Randomness restart: nothing stale from before is heard, though the rings are not cleared ----
    {
        WarbandDsp d; Setup s; s.bank = &bank; s.loop = true;
        std::vector<double> silent ((size_t) (SR * 2), 0.0);
        run (s, silent, &d);                                  // the rings now hold two seconds of crowd
        d.setRecruitMix (1.0, false);                         // Follow, and a restart
        d.reset();
        double o[sk::MaxOut], pk = 0;
        for (int i = 0; i < (int) SR; ++i) { d.process (0, 0, o); pk = std::max (pk, std::abs (o[0]) + std::abs (o[1])); }
        CHECK (pk < 1e-9, "a restart plays stale recruits: peak %g", pk);
    }
    // ---- Rally on Loop with an empty track hears the recruits ----
    {
        WarbandDsp d; Setup s; s.bank = &bank; s.loop = true; s.rally = 1.0;
        float v[kNumParams]; std::memcpy (v, kPresets[0].v, sizeof v); v[pSize] = 64; s.preset = v;
        std::vector<double> silent ((size_t) (SR * 3), 0.0);
        run (s, silent, &d);
        std::printf ("Rally 100 %%, Loop, empty track: %d of 64 voices\n", d.liveVoices());
        CHECK (d.liveVoices() > 30, "Rally on Loop shrinks the crowd to %d", d.liveVoices());
    }
    // ---- Pre EQ reaches the recruits (a noise recruit, Grit 0, so nothing makes new highs after the EQ) ----
    {
        RecruitBank nb;
        {
            std::mt19937 r (8); std::normal_distribution<double> g (0, 1);
            std::vector<float> nz (96000); for (auto& y : nz) y = (float) (0.1 * g (r));
            const float* ch[1] = { nz.data() };
            nb.slot[0] = prepareRecruit (ch, 1, 96000, 48000, "noise");
        }
        std::vector<double> silent ((size_t) (SR * 3), 0.0);
        auto runEq = [&] (float hi)
        {
            WarbandDsp d; d.prepare (SR); d.regenerate (5);
            float pre[3] = { 0, 0, hi }, post[3] = {};
            d.setTone (pre, post, 0.0, 6.0); d.setOutput (sk::OutMode::stereo, 0.3, 0.3);
            float lay[20] = {}; d.setLayers (lay);
            nb.makeRings (d.ringSize()); d.setRecruits (&nb); d.setRecruitMix (1.0, true);
            float v[kNumParams]; std::memcpy (v, kPresets[0].v, sizeof v); v[pGrit] = 0; v[pDistance] = 0; v[pAir] = 0; v[pForest] = 0;
            d.setParams (v);
            std::vector<double> out (silent.size()); double o[sk::MaxOut];
            for (size_t i = 0; i < silent.size(); ++i) { d.process (0, 0, o); out[i] = o[0] + o[1]; }
            double hf = 0; for (double f : { 6000.0, 7000.0, 8000.0, 9000.0 }) hf += goertzel (out, (size_t) SR, out.size(), f);
            return hf;
        };
        const double flat = runEq (0.0f), cut = runEq (-12.0f);
        std::printf ("Pre EQ High -12 dB on a noise recruit: %.1f dB at 6 to 9 kHz\n", db (cut / flat));
        CHECK (db (cut / flat) < -8.0, "Pre EQ does not reach the recruits (%.1f dB)", db (cut / flat));
    }

    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
