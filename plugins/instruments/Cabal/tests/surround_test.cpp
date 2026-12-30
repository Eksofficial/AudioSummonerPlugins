// Cabal, the room: where a layer's angle puts it, power round the circle, what a fold-down keeps, silence on channels nobody asked for, distance, the mix pad and a gesture that circles.
// g++ -std=c++17 -O2 -I ../../../Common/Source/SummonerKit -I Source -I ../../../retired/Ashes/Source -I ../../../retired/Gurdy/Source -I ../Forged/Source tests/surround_test.cpp
#include "rig.h"
using namespace rig;
namespace
{
    struct Room : Rig
    {
        std::array<std::vector<float>, 8> ch; double p[8] {};
        sk::OutMode mode; double lfe = 0.3;
        explicit Room (sk::OutMode m) : mode (m) { d->factory = &sines; engine (0, eIron); st.set (filterS (0, gOn), 0); }
        void begin (double sr = 48000) { d->setOutput (mode, lfe); prepare (sr); d->setOutput (mode, lfe); d->service(); }
        void go (int n) { double o[8]; for (int i = 0; i < n; ++i) { d->process (0, 0, o); for (int c = 0; c < 8; ++c) { finite = finite && std::isfinite (o[c]); ch[(size_t) c].push_back ((float) o[c]); } } }
        double power (size_t a) { double t = 0; for (int c = 0; c < 8; ++c) { p[c] = std::pow (rms (ch[(size_t) c], a, ch[(size_t) c].size()), 2); t += p[c]; } return t; }
        std::vector<float> fold (int side) const { std::vector<float> y (ch[0].size()); for (size_t i = 0; i < y.size(); ++i) y[i] = ch[(size_t) side][i] + 0.70710678f * (ch[2][i] + ch[(size_t) (4 + side)][i] + ch[(size_t) (6 + side)][i]); return y; }
    };
}
int main()
{
    std::printf ("positions, power, fold-down\n");
    // the panner is measured against stereo with the stages that treat the two differently switched off (OTT: CabalOtt.h; Room and Width: CabalWeight.h)
    auto bare = [] (Rig& r) { r.st.set (glob (uWeight), 0); r.st.set (glob (uRoom), 0); r.st.set (glob (uWidth), 0); };
    double plain = 0; { Room r (sk::OutMode::stereo); bare (r); r.begin(); r.on (60); r.go (24000); plain = r.power (12000); }
    for (auto m : { sk::OutMode::surround51, sk::OutMode::surround71 })
    {
        const bool big = m == sk::OutMode::surround71; double lo = 1e9, hi = 0, flo = 1e9, fhi = 0;
        struct At { float deg; int ch; }; const At five[] = { {0,2},{30,1},{-30,0},{110,5},{-110,4} }, seven[] = { {0,2},{30,1},{-30,0},{90,5},{-90,4},{145,7},{-145,6} };
        for (int i = 0; i < (big ? 7 : 5); ++i)
        {
            const At a = big ? seven[i] : five[i]; Room r (m); r.st.set (layerS (0, sAzimuth), a.deg); r.st.set (layerS (0, sWidth), 0); r.begin(); r.on (60); r.go (16000); const double t = r.power (10000);
            CHECK (r.p[a.ch] > 0.9999 * t, "%s at %.0f: channel %d has %.4f", big ? "7.1" : "5.1", a.deg, a.ch, r.p[a.ch] / t);
        }
        for (float w : { 0.0f, 30.0f, 90.0f }) for (int deg = -180; deg < 180; deg += 15)
        {
            Room r (m); bare (r); r.st.set (layerS (0, sAzimuth), (float) deg); r.st.set (layerS (0, sWidth), w); r.begin(); r.on (60); r.go (16000); const double t = r.power (10000), f = (std::pow (rms (r.fold (0), 10000, 16000), 2) + std::pow (rms (r.fold (1), 10000, 16000), 2));
            lo = std::min (lo, t); hi = std::max (hi, t); flo = std::min (flo, f); fhi = std::max (fhi, f); CHECK (r.p[3] == 0, "LFE without being asked: %g", r.p[3]); if (! big) CHECK (r.p[6] + r.p[7] == 0, "rears in 5.1");
        }
        std::printf ("  %s: round the circle, widths 0 30 90: %.2f to %.2f dB against stereo; folded down %.2f to %.2f dB\n", big ? "7.1" : "5.1", db (std::sqrt (lo / plain)), db (std::sqrt (hi / plain)), db (std::sqrt (flo / plain)), db (std::sqrt (fhi / plain)));
        CHECK (db (std::sqrt (lo / plain)) > -0.1 && db (std::sqrt (hi / plain)) < 0.1, "power is not constant"); CHECK (db (std::sqrt (flo / plain)) > -3.1 && db (std::sqrt (fhi / plain)) < 3.9, "fold-down level");       // the standard fold-down takes 3 dB off a sound behind, and adds up what two speakers of one side share
        double wlo = 1e9, whi = 0; for (int deg = -180; deg < 180; deg += 15) { Room r (m); r.st.set (layerS (0, sAzimuth), (float) deg); r.st.set (layerS (0, sWidth), 0); r.begin(); r.on (60); r.go (16000); const double t = r.power (10000); wlo = std::min (wlo, t); whi = std::max (whi, t); }
        std::printf ("  with OTT as it loads: %.2f dB from the quietest angle to the loudest\n", db (std::sqrt (whi / wlo))); CHECK (db (std::sqrt (whi / wlo)) < 0.1, "OTT changes the level with the angle");
    }
    { double worst = 0; for (int deg : { 20, 60, 130, 180 }) { double q[2]; for (int n = 0; n < 2; ++n) { Room r (sk::OutMode::surround71); r.st.set (layerS (0, sAzimuth), (float) deg); r.begin(); r.on (n ? 115 : 48); r.go (16000); q[n] = rms (r.fold (1), 10000, 16000) / std::sqrt (r.power (10000)); } worst = std::max (worst, std::fabs (db (q[1] / q[0]))); } std::printf ("  tone after the fold-down: %.2f dB between 131 Hz and 6.3 kHz\n", worst); CHECK (worst < 0.1, "fold-down tone"); }
    std::printf ("distance, LFE, effects\n");
    {
        double near = 0, far = 0; for (float di : { 2.0f, 8.0f }) { Room r (sk::OutMode::surround71); r.st.set (layerS (0, sDistance), di); r.begin(); r.on (60); r.go (16000); (di < 3 ? near : far) = r.power (10000); }
        std::printf ("  2 m to 8 m: %.1f dB\n", db (std::sqrt (far / near))); CHECK (far < 0.3 * near, "distance");
        // far is duller: the tone falls, the low notes stay
        double tone[2][2]; for (int k = 0; k < 2; ++k) for (int n = 0; n < 2; ++n) { Room r (sk::OutMode::surround71); r.st.set (layerS (0, sDistance), 8); r.st.set (glob (uFarDull), (float) k); r.begin(); r.on (n ? 115 : 48); r.go (16000); tone[k][n] = r.power (10000); }
        std::printf ("  duller at 8 m: %.1f dB at 131 Hz, %.1f dB at 6.3 kHz\n", db (std::sqrt (tone[1][0] / tone[0][0])), db (std::sqrt (tone[1][1] / tone[0][1]))); CHECK (tone[1][1] < 0.6 * tone[0][1] && tone[1][0] > 0.97 * tone[0][0], "duller");
        for (int dir = 0; dir < 2; ++dir) { Room r (sk::OutMode::surround71); r.st.set (layerS (0, sLfe), 0); r.st.set (layerS (0, sToDir), (float) dir); r.st.set (layerS (0, sToF1), (float) ! dir); r.begin(); r.on (36); r.go (24000); r.power (12000); CHECK (r.p[3] > 1e-4, "asked for LFE (direct %d): %g", dir, r.p[3]); }
        for (auto m : { sk::OutMode::surround51, sk::OutMode::surround71 }) { Room r (m); r.h[(size_t) fxOn (xReverb)] = 1; r.h[(size_t) fxOn (xDelay)] = 1; r.h[(size_t) fxOn (xChorus)] = 1; r.h[(size_t) fxOn (xGrain)] = 1; r.h[(size_t) fxOn (xDrive)] = 1; r.h[(size_t) fxOn (xComp)] = 1; r.begin(); r.on (40); r.go (48000); r.power (12000); std::printf ("  with six effects: LFE %.2g, rears %.2g %.2g\n", r.p[3], r.p[6], r.p[7]); CHECK (r.p[3] == 0, "effects put sound on the LFE"); if (m == sk::OutMode::surround51) CHECK (r.p[6] + r.p[7] == 0, "effects on 7, 8 in 5.1"); }
    }
    std::printf ("moving: a gesture round the listener, an LFO, the mix pad\n");
    {
        Room r (sk::OutMode::surround71); auto& g = r.st.gesture; g.on = true; g.seconds = 1.4f; g.exact = false; g.lane[0].n = 2; g.lane[0].p[0] = { 0, 0, 0 }; g.lane[0].p[1] = { 1, 1, 0 };
        auto& w = r.st.row[0]; w.source = mGest1; w.dest = (std::int16_t) layerS (0, sAzimuth); w.on = true; r.h[(size_t) pRows] = 100; r.st.set (layerS (0, sWidth), 0); r.begin(); r.on (60); r.go (67200);
        // 7 speakers in the order they are passed: front, right, side, rear right, rear left, left side, left
        const int order[7] = { 2, 1, 5, 7, 6, 4, 0 }; double at[7]; for (int i = 0; i < 7; ++i) { double best = 0; for (size_t t = 480; t + 480 < 66000; t += 480) { const double v = rms (r.ch[(size_t) order[i]], t, t + 480); if (v > best && (i > 0 || t < 20000)) { best = v; at[i] = (double) t / 48000; } } }
        std::printf ("  passes the speakers at"); for (double a : at) std::printf (" %.2f", a); std::printf (" s\n"); for (int i = 1; i < 7; ++i) CHECK (at[i] > at[i - 1], "speaker %d out of turn", i);
        double c = 0; for (auto& x : r.ch) c = std::max (c, click (x, 9600, 60000)); std::printf ("  above 8 kHz while it turns: %.1f dB\n", db (c)); CHECK (c < 0.001, "it clicks");
        Room q (sk::OutMode::surround71); q.st.set (glob (uFollowPad), 1); q.h[(size_t) pPadY] = -1; q.h[(size_t) pPadSmooth] = 0; q.begin(); q.on (60); q.go (24000); q.power (18000); CHECK (q.p[2] > q.p[5] + q.p[4], "the pad behind a layer has it in front");
        Room z (sk::OutMode::surround71); auto& l = z.st.row[0]; l.source = mLfo1; l.dest = (std::int16_t) layerS (0, sDistance); l.on = true; z.h[(size_t) pRows] = 100; z.h[(size_t) lfoP (0, oRate)] = 2; z.begin(); z.on (60); z.go (48000);
        double a = 1e9, b = 0; for (size_t t = 9600; t + 2400 < 48000; t += 2400) { const double v = rms (z.ch[2], t, t + 2400); a = std::min (a, v); b = std::max (b, v); } std::printf ("  an LFO on the distance: %.1f dB of movement\n", db (b / a)); CHECK (b > 2 * a, "distance does not move");
    }
    std::printf ("block sizes: the engine works sample by sample here; binaural\n");
    { Room r (sk::OutMode::binaural); r.st.set (layerS (0, sAzimuth), 90); r.begin(); r.on (72); r.go (24000); r.power (12000); std::printf ("  headphones, at the right: %.1f dB louder on the right\n", db (std::sqrt (r.p[1] / r.p[0]))); CHECK (r.p[1] > r.p[0] && r.p[2] + r.p[3] == 0, "binaural"); }
    std::printf (fails ? "%d FAILED\n" : "all right\n", fails); return fails != 0;
}
