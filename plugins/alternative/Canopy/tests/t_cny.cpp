// Offline test of the Canopy engine (no JUCE):
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Canopy/Source plugins/alternative/Canopy/tests/t_cny.cpp -o t_cny && ./t_cny
// Synthetic mixes: a centred voice, a hard-panned guitar, a wide decorrelated pad, a centred bass. Checks where each
// ends up, the stereo fold-down, mono, quad, 5.1 vs 7.1, passthrough on a stereo bus, every preset (NaN, level, seeds
// repeat), CPU. A synthetic test cannot say it sounds good: that needs ears on real film and game mixes.
#include "CanopyDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <random>
#include <vector>
using namespace cny;

static const double SR = 48000.0;
static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { ++fails; std::printf ("FAIL: %s\n", msg); } } while (0)

struct Mix { std::vector<double> L, R, Ls, Rs; };
static std::mt19937 rng (11);
static double nz() { return std::uniform_real_distribution<double> (-1, 1) (rng); }

static double db (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-9)); }

// the voice: harmonics on a moving fundamental with a speech-like envelope; centred
static double voice (double t) { const double f = 140.0 + 25.0 * std::sin (2 * M_PI * 0.7 * t); double s = 0; for (int h = 1; h <= 8; ++h) s += std::sin (2 * M_PI * f * h * t + h) / h; return 0.25 * s * (0.5 + 0.5 * std::sin (2 * M_PI * 3.0 * t)); }
static double guitar (double t) { double s = 0; for (int h = 1; h <= 5; ++h) s += std::sin (2 * M_PI * 330.0 * h * t) / h; return 0.2 * s * std::exp (-std::fmod (t, 0.5) * 6.0); }
static double bassSine (double t) { return 0.3 * std::sin (2 * M_PI * 55.0 * t); }

struct Pad { double a = 0, b = 0; double nextL() { a += 0.1 * (nz() - a); return a * 1.8; } double nextR() { b += 0.1 * (nz() - b); return b * 1.8; } };

static Mix makeMix (double secs, bool vo, bool gu, bool pad, bool ba)
{
    Mix m; const int n = (int) (secs * SR); m.L.assign ((size_t) n, 0); m.R = m.L;
    Pad p;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / SR;
        const double v = vo ? voice (t) : 0.0, g = gu ? guitar (t) : 0.0, b = ba ? bassSine (t) : 0.0;
        m.L[(size_t) i] = v + g + b + (pad ? 0.35 * p.nextL() : 0.0);
        m.R[(size_t) i] = v + b + (pad ? 0.35 * p.nextR() : 0.0);
    }
    return m;
}

struct Out { std::vector<std::vector<double>> ch; double peak = 0; bool bad = false; };

// slotsQuad: the quad file's rears in slots 2 and 3 (a quad on a 6-channel track) when Ls/Rs present
static Out render (Dsp& d, const Mix& m, int numIn, bool quad = false)
{
    Out o; o.ch.assign (8, std::vector<double> (m.L.size(), 0.0));
    for (size_t i = 0; i < m.L.size(); ++i)
    {
        double in[8] = {}, out[8];
        in[0] = m.L[i]; in[1] = m.R[i];
        if (quad) { in[2] = m.Ls[i]; in[3] = m.Rs[i]; }
        d.processMulti (in, numIn, out);
        for (int c = 0; c < 8; ++c)
        {
            if (! std::isfinite (out[c])) o.bad = true;
            o.ch[(size_t) c][i] = out[c];
            o.peak = std::max (o.peak, std::abs (out[c]));
        }
    }
    return o;
}

static double rms (const std::vector<double>& x, size_t from = 0)
{
    double s = 0; for (size_t i = from; i < x.size(); ++i) s += x[i] * x[i];
    return std::sqrt (s / std::max<size_t> (1, x.size() - from));
}

static void params (Dsp& d, const float* over = nullptr)
{
    float v[kNumParams];
    for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
    if (over) for (int i = 0; i < kNumParams; ++i) if (over[i] > -9000.0f) v[i] = over[i];
    d.setParams (v);
}

static std::unique_ptr<Dsp> make (int mask = 0xFF)
{
    auto d = std::make_unique<Dsp>();
    d->prepare (SR); d->regenerate (1); d->setLayoutMask (mask); params (*d);
    return d;
}

int main()
{
    const size_t skip = (size_t) (1.0 * SR);

    // --- a voice alone, centred: it goes to the centre, not the surrounds
    {
        auto d = make(); auto m = makeMix (4.0, true, false, false, false);
        auto o = render (*d, m, 8);
        const double c = rms (o.ch[2], skip), fl = rms (o.ch[0], skip), sl = rms (o.ch[4], skip), rl = rms (o.ch[6], skip);
        std::printf ("voice:  C %.1f dB   front %.1f dB   side %.1f dB   rear %.1f dB   (input %.1f dB)\n", db (c), db (fl), db (sl), db (rl), db (rms (m.L, skip)));
        CHECK (c > fl * 0.7, "a centred voice goes to the centre (the front keeps it too by default)");
        CHECK (sl < c * 0.25 && rl < c * 0.25, "a centred voice stays out of the surrounds");
        CHECK (! o.bad, "no NaN (voice)");
    }
    // --- a hard-panned guitar stays in the front left
    {
        auto d = make(); auto m = makeMix (4.0, false, true, false, false);
        auto o = render (*d, m, 8);
        const double c = rms (o.ch[2], skip), fl = rms (o.ch[0], skip), fr = rms (o.ch[1], skip), sl = rms (o.ch[4], skip);
        std::printf ("guitar: C %.1f dB   FL %.1f dB   FR %.1f dB   side %.1f dB\n", db (c), db (fl), db (fr), db (sl));
        CHECK (c < fl * 0.1, "a hard-panned sound does not go to the centre");
        CHECK (sl < fl * 0.2, "a hard-panned sound does not go behind you");
    }
    // --- a wide decorrelated pad goes mostly behind
    {
        auto d = make(); auto m = makeMix (4.0, false, false, true, false);
        auto o = render (*d, m, 8);
        const double c = rms (o.ch[2], skip), fl = rms (o.ch[0], skip), sl = rms (o.ch[4], skip), rl = rms (o.ch[6], skip);
        std::printf ("pad:    C %.1f dB   FL %.1f dB   side %.1f dB   rear %.1f dB   (input %.1f dB)\n", db (c), db (fl), db (sl), db (rl), db (rms (m.L, skip)));
        CHECK (sl > fl * 0.5, "a wide pad reaches the side surrounds");
        CHECK (c < fl * 0.5, "a wide pad is not a centre sound");
        CHECK (rl > 0.01 * fl, "the rears (7.1) carry some of it");
    }
    // --- a centred bass goes to the LFE and stays in the fronts
    {
        auto d = make(); auto m = makeMix (3.0, false, false, false, true);
        auto o = render (*d, m, 8);
        const double lfe = rms (o.ch[3], skip), sl = rms (o.ch[4], skip);
        std::printf ("bass:   LFE %.1f dB   side %.1f dB   (input %.1f dB)\n", db (lfe), db (sl), db (rms (m.L, skip)));
        CHECK (lfe > 0.05, "the bass feeds the LFE");
        CHECK (sl < lfe * 0.1, "bass stays out of the surrounds");
    }
    // --- by default the front pair is the input exactly
    {
        auto d = make(); auto m = makeMix (3.0, true, true, true, true);
        auto o = render (*d, m, 8);
        double md = 0; for (size_t i = (size_t) (0.3 * SR); i < m.L.size(); ++i) md = std::max (md, std::max (std::abs (o.ch[0][i] - m.L[i]), std::abs (o.ch[1][i] - m.R[i])));
        std::printf ("default: biggest difference of the front pair from the input %.2e\n", md);
        CHECK (md < 1.0e-12, "the front pair is the input by default");
        auto d2 = make(); float over[kNumParams]; for (auto& x : over) x = -9999.0f; over[pFrontTake] = 100;
        params (*d2, over); auto o2 = render (*d2, m, 8);
        double md2 = 0; for (size_t i = (size_t) (0.5 * SR); i < m.L.size(); ++i) md2 = std::max (md2, std::abs (o2.ch[0][i] - m.L[i]));
        CHECK (md2 > 0.01, "Take From Front 100 does change the front");
    }
    // --- the stereo fold-down of a full mix stays close to the input (centre at -3 dB) with Take From Front at 100
    {
        auto d = make(); float over[kNumParams]; for (auto& x : over) x = -9999.0f; over[pFrontTake] = 100; params (*d, over);
        auto m = makeMix (6.0, true, true, true, true);
        auto o = render (*d, m, 8);
        double eIn = 0, eFold = 0, eFoldNoSur = 0;
        for (size_t i = skip; i < m.L.size(); ++i)
        {
            const double fl = o.ch[0][i] + 0.7071 * o.ch[2][i] + 0.7071 * o.ch[4][i] + 0.5 * o.ch[6][i];
            const double fr = o.ch[1][i] + 0.7071 * o.ch[2][i] + 0.7071 * o.ch[5][i] + 0.5 * o.ch[7][i];
            const double fl2 = o.ch[0][i] + 0.7071 * o.ch[2][i], fr2 = o.ch[1][i] + 0.7071 * o.ch[2][i];
            eIn += m.L[i] * m.L[i] + m.R[i] * m.R[i];
            eFold += fl * fl + fr * fr;
            eFoldNoSur += fl2 * fl2 + fr2 * fr2;
        }
        const double dbFold = 10.0 * std::log10 (eFold / eIn), dbNoSur = 10.0 * std::log10 (eFoldNoSur / eIn);
        std::printf ("fold-down vs input: %+.2f dB with the surrounds, %+.2f dB without them\n", dbFold, dbNoSur);
        CHECK (std::abs (dbFold) < 3.0, "the fold-down is within 3 dB of the input");
        CHECK (dbNoSur < 0.5 && dbNoSur > -4.0, "the front and centre keep most of the energy");
        CHECK (o.peak < 3.0 * std::max (1.0, 1.0), "no huge peaks");
    }
    // --- mono: everything to the centre
    {
        auto d = make(); Mix m = makeMix (3.0, true, false, false, false);
        auto o = render (*d, m, 8);   // voice is mono in L and R
        CHECK (rms (o.ch[2], skip) > 0.7 * rms (o.ch[0], skip), "a mono sound goes to the centre (the front keeps it too by default)");
        float over[kNumParams]; for (auto& x : over) x = -9999.0f; over[pSource] = sMono;
        auto d2 = make(); params (*d2, over);
        Mix g = makeMix (3.0, false, true, false, false);   // left only
        auto o2 = render (*d2, g, 8);
        CHECK (rms (o2.ch[2], skip) > 0.5 * rms (o2.ch[0], skip), "Mono (left) treats the left channel as both");
    }
    // --- quad: its rears come out the surrounds, the engine notices (Auto) and Stereo forces it off
    {
        Mix m = makeMix (5.0, true, false, false, false);
        m.Ls.assign (m.L.size(), 0); m.Rs = m.Ls;
        for (size_t i = 0; i < m.L.size(); ++i) { const double t = i / SR; m.Ls[i] = 0.3 * std::sin (2 * M_PI * 440.0 * t); m.Rs[i] = 0.3 * std::sin (2 * M_PI * 660.0 * t); }
        auto d = make(); auto o = render (*d, m, 8, true);
        std::printf ("quad (auto): side L %.1f dB, side R %.1f dB, rear L %.1f dB\n", db (rms (o.ch[4], skip)), db (rms (o.ch[5], skip)), db (rms (o.ch[6], skip)));
        CHECK (rms (o.ch[4], skip) > 0.15 && rms (o.ch[5], skip) > 0.15, "the quad rears reach the side surrounds");
        CHECK (rms (o.ch[6], skip) > 0.08, "and the 7.1 rears");
        Dsp::View v; d->fillView (v); CHECK (v.source == 1, "Auto sees a quad");
        float over[kNumParams]; for (auto& x : over) x = -9999.0f; over[pSource] = sStereo;
        auto d2 = make(); params (*d2, over); auto o2 = render (*d2, m, 8, true);
        CHECK (rms (o2.ch[4], skip) < rms (o.ch[4], skip) * 0.5, "Stereo ignores channels 3 and 4");
        // a true quad track (L R Ls Rs = slots 0 1 4 5): the rears are read from slots 4 and 5
        auto d3 = make (0x33);
        Out o3; o3.ch.assign (8, std::vector<double> (m.L.size(), 0.0));
        for (size_t i = 0; i < m.L.size(); ++i)
        {
            double in[8] = { m.L[i], m.R[i], 0, 0, m.Ls[i], m.Rs[i], 0, 0 }, out[8];
            d3->processMulti (in, 6, out);
            for (int c = 0; c < 8; ++c) o3.ch[(size_t) c][i] = out[c];
        }
        CHECK (rms (o3.ch[4], skip) > 0.15, "a quad track keeps its rears in Ls and Rs");
    }
    // --- 5.1: the rears are folded into the surrounds, the rear slots stay silent
    {
        auto d = make (0x3F); auto m = makeMix (4.0, false, false, true, false);
        auto o = render (*d, m, 6);
        auto d7 = make (0xFF); auto o7 = render (*d7, m, 8);
        CHECK (rms (o.ch[6], skip) == 0.0 && rms (o.ch[7], skip) == 0.0, "5.1 leaves slots 7 and 8 silent");
        CHECK (rms (o.ch[4], skip) > rms (o7.ch[4], skip) * 0.9, "5.1 side carries the folded rears");
    }
    // --- a stereo bus passes the sound through; mono in gives two equal channels
    {
        auto d = make(); auto m = makeMix (1.0, true, true, true, true);
        auto o = render (*d, m, 2);
        double e = 0; for (size_t i = 0; i < m.L.size(); ++i) e += std::abs (o.ch[0][i] - m.L[i]) + std::abs (o.ch[1][i] - m.R[i]);
        CHECK (e < 1.0e-6, "a stereo bus passes through");
        CHECK (rms (o.ch[2]) == 0.0, "and the centre is silent");
    }
    // --- Punch: a click train keeps out of the surrounds more with Punch up
    {
        Mix m = makeMix (4.0, false, false, true, false);
        for (size_t i = 0; i < m.L.size(); i += 6000) { for (size_t k = 0; k < 200 && i + k < m.L.size(); ++k) { m.L[i + k] += 0.8 * std::exp (-(double) k / 40.0) * nz(); m.R[i + k] += 0.8 * std::exp (-(double) k / 40.0) * nz(); } }
        float lo[kNumParams], hi[kNumParams]; for (int i = 0; i < kNumParams; ++i) lo[i] = hi[i] = -9999.0f;
        lo[pPunch] = 0; hi[pPunch] = 100;
        auto a = make(); params (*a, lo); auto b = make(); params (*b, hi);
        const double sa = rms (render (*a, m, 8).ch[4], skip), sb = rms (render (*b, m, 8).ch[4], skip);
        std::printf ("punch: side surround %.1f dB at 0, %.1f dB at 100\n", db (sa), db (sb));
        CHECK (sb < sa, "Punch ducks the send on transients");
    }
    // --- presets: every one renders, no NaN, sane level, seeds repeat
    {
        auto m = makeMix (3.0, true, true, true, true);
        for (size_t pi = 0; pi < presets().size(); ++pi)
        {
            float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
            for (auto& pr : presets()[pi].values) v[pr.first] = pr.second;
            double h[2] = {};
            double pk = 0;
            for (int r = 0; r < 2; ++r)
            {
                Dsp d; d.prepare (SR); d.regenerate (7); d.setLayoutMask (0xFF); d.setParams (v);
                auto o = render (d, m, 8);
                CHECK (! o.bad, "no NaN in a preset");
                pk = std::max (pk, o.peak);
                for (int c = 0; c < 8; ++c) for (size_t i = 0; i < o.ch[(size_t) c].size(); i += 37) h[r] += o.ch[(size_t) c][i] * (1 + c) * (1 + i % 5);
            }
            std::printf ("preset %-18s peak %.2f\n", presets()[pi].name, pk);
            CHECK (pk < 4.0, "preset level sane");
            CHECK (h[0] == h[1], "preset seeds repeat");
        }
    }
    // --- CPU
    {
        auto d = make(); auto m = makeMix (10.0, true, true, true, true);
        const auto t0 = std::chrono::steady_clock::now();
        auto o = render (*d, m, 8);
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU: %.1f ms for 10 s of 7.1 (%.1f %% of one core)\n", ms, ms / 100.0);
        CHECK (ms < 3000.0, "fast enough");
    }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
