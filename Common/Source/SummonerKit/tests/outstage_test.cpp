// Offline test of SkOutStage.h (the standalone plugins' shared output stage).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit Common/Source/SummonerKit/tests/outstage_test.cpp -o outstage_test
#include "SkOutStage.h"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL %s:%d ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

using sk::sa::OutputStage;
using sk::sa::Ramp;

// The loop as it stood in Masonry / Pan71 / Hollow before the refactor (smoothers: same linear ramp).
struct Reference
{
    std::array<sk::BinObj, 8> bin;
    Ramp wet, dry, out;
    void prepare (double fs, float mix, float trim)
    {
        const double az[8] = { -30.0, 30.0, 0.0, 0.0, -150.0, 150.0, -90.0, 90.0 };
        for (int i = 0; i < 8; ++i) { bin[(size_t) i].prepare (fs); bin[(size_t) i].set (az[i] * 3.14159265358979323846 / 180.0, 0.0, 2.0); }
        const float m = mix * 0.01f;
        for (auto* r : { &wet, &dry, &out }) r->reset (fs, 0.02);
        wet.setNow (std::min (1.0f, 2.0f * m)); dry.setNow (std::min (1.0f, 2.0f * (1.0f - m)));
        out.setNow (std::pow (10.0f, trim * 0.05f));
    }
    void block (float mix, float trim, float* eOut[8], const float* inL, const float* inR, float dryG,
                float** ch, int outCh, bool preview, int s0, int len)
    {
        const float mixV = mix * 0.01f;
        wet.setTarget (std::min (1.0f, 2.0f * mixV)); dry.setTarget (std::min (1.0f, 2.0f * (1.0f - mixV)));
        out.setTarget (std::pow (10.0f, trim * 0.05f));
        for (int n = 0; n < len; ++n)
        {
            const float w = wet.next(), d = dry.next(), og = out.next();
            float y[8] = { eOut[0][n], eOut[1][n], eOut[2][n], eOut[3][n], eOut[6][n], eOut[7][n], eOut[4][n], eOut[5][n] };
            for (int i = 0; i < 8; ++i) y[i] *= w;
            y[0] += d * dryG * inL[n]; y[1] += d * dryG * inR[n];
            for (int i = 0; i < 8; ++i) y[i] *= og;
            const int o = s0 + n;
            if (preview)
            {
                double l = 0.0, r = 0.0;
                for (int i = 0; i < 8; ++i)
                {
                    if (i == 3) { l += y[i] * 0.7071; r += y[i] * 0.7071; continue; }
                    bin[(size_t) i].process ((double) y[i], 1.0, l, r);
                }
                ch[0][o] = (float) (l * 0.5); ch[1][o] = (float) (r * 0.5);
                for (int c = 2; c < outCh; ++c) ch[c][o] = 0.0f;
            }
            else if (outCh == 6)
            {
                ch[0][o] = y[0]; ch[1][o] = y[1]; ch[2][o] = y[2]; ch[3][o] = y[3];
                ch[4][o] = (y[6] + y[4]) * 0.7071f; ch[5][o] = (y[7] + y[5]) * 0.7071f;
            }
            else for (int i = 0; i < 8; ++i) ch[i][o] = y[i];
        }
    }
};

int main()
{
    const int N = 512;
    std::mt19937 rng (7);
    std::uniform_real_distribution<float> u (-1.0f, 1.0f);

    // 1) bit-identical to the old loop: all bus sizes, preview, mono / stereo dry, automated mix and trim
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (int outCh : { 8, 6, 2 })
            for (int pv : { 0, 1 })
                for (float dryG : { 1.0f, 0.7071f })
                {
                    const bool preview = outCh == 2 || pv;
                    OutputStage st; Reference ref;
                    st.prepare (fs, 50.0f, 0.0f); ref.prepare (fs, 50.0f, 0.0f);
                    std::vector<std::vector<float>> a (8, std::vector<float> (N * 8)), b = a;
                    float maxDiff = 0.0f;
                    for (int blk = 0; blk < 8; ++blk)
                    {
                        const float mix = (float) (blk * 13 % 101), trim = (float) (blk * 5 % 36 - 24);
                        std::vector<std::vector<float>> e (8, std::vector<float> (N));
                        std::vector<float> l (N), r (N);
                        for (auto& c : e) for (auto& x : c) x = u (rng);
                        for (int n = 0; n < N; ++n) { l[(size_t) n] = u (rng); r[(size_t) n] = dryG < 1.0f ? l[(size_t) n] : u (rng); }
                        float* ep[8]; const float* epc[8];
                        for (int c = 0; c < 8; ++c) { ep[c] = e[(size_t) c].data(); epc[c] = ep[c]; }
                        float* ca[8]; float* cb[8];
                        for (int c = 0; c < 8; ++c) { ca[c] = a[(size_t) c].data(); cb[c] = b[(size_t) c].data(); }
                        // the stage renders in two pieces, the reference in one: also proves the offset path
                        st.setTargets (mix, trim);
                        st.render (epc, l.data(), r.data(), dryG, ca, outCh, preview, blk * N, 200);
                        const float* epc2[8]; for (int c = 0; c < 8; ++c) epc2[c] = epc[c] + 200;
                        st.render (epc2, l.data() + 200, r.data() + 200, dryG, ca, outCh, preview, blk * N + 200, N - 200);
                        ref.block (mix, trim, ep, l.data(), r.data(), dryG, cb, outCh, preview, blk * N, N);
                    }
                    for (int c = 0; c < outCh; ++c)
                        for (int i = 0; i < N * 8; ++i)
                        {
                            const float x = a[(size_t) c][(size_t) i], y = b[(size_t) c][(size_t) i];
                            CHECK (std::isfinite (x), "NaN");
                            maxDiff = std::max (maxDiff, std::abs (x - y));
                        }
                    CHECK (maxDiff == 0.0f, "fs %.0f out %d preview %d dryG %.4f: differs from the old loop by %g", fs, outCh, (int) preview, dryG, maxDiff);
                }

    // 2) routing: an impulse on each engine channel lands where documented (mix 100 = wet only, trim 0)
    {
        const int procOf[8] = { 0, 1, 2, 3, 6, 7, 4, 5 };   // kit L R C LFE Ls Rs Lsr Rsr -> processor L R C LFE Lb Rb Ls Rs
        for (int src = 0; src < 8; ++src)
        {
            OutputStage st; st.prepare (48000.0, 100.0f, 0.0f);
            float e[8][4] = {}; e[src][0] = 1.0f;
            const float* ep[8]; for (int c = 0; c < 8; ++c) ep[c] = e[c];
            float o[8][4] = {}; float* op[8]; for (int c = 0; c < 8; ++c) op[c] = o[c];
            float z[4] = {};
            st.render (ep, z, z, 1.0f, op, 8, false, 0, 1);
            for (int c = 0; c < 8; ++c)
                CHECK (o[c][0] == (c == procOf[src] ? 1.0f : 0.0f), "7.1 routing src %d ch %d = %g", src, c, o[c][0]);

            OutputStage s6; s6.prepare (48000.0, 100.0f, 0.0f);
            float o6[8][4] = {}; float* op6[8]; for (int c = 0; c < 8; ++c) op6[c] = o6[c];
            s6.render (ep, z, z, 1.0f, op6, 6, false, 0, 1);
            const int exp6 = src < 4 ? src : (src == 4 || src == 6 ? 4 : 5);
            const float g6 = src < 4 ? 1.0f : 0.7071f;
            for (int c = 0; c < 6; ++c)
                CHECK (o6[c][0] == (c == exp6 ? g6 : 0.0f), "5.1 routing src %d ch %d = %g", src, c, o6[c][0]);

            // quad (L R Ls Rs): the centre folds into L and R, the LFE is dropped, sides and rears share the surrounds
            OutputStage s4; s4.prepare (48000.0, 100.0f, 0.0f);
            float o4[8][4] = {}; float* op4[8]; for (int c = 0; c < 8; ++c) op4[c] = o4[c];
            s4.render (ep, z, z, 1.0f, op4, 4, false, 0, 1);
            float want4[4] = {};
            if (src == 0) want4[0] = 1.0f; else if (src == 1) want4[1] = 1.0f;
            else if (src == 2) want4[0] = want4[1] = 0.7071f;
            else if (src == 4 || src == 6) want4[2] = 0.7071f; else if (src == 5 || src == 7) want4[3] = 0.7071f;
            for (int c = 0; c < 4; ++c)
                CHECK (std::abs (o4[c][0] - want4[c]) < 1e-6f, "quad routing src %d ch %d = %g (want %g)", src, c, o4[c][0], want4[c]);
        }
    }

    // 3) the Mix law and the 20 ms glide
    {
        CHECK (sk::sa::mixWet (50.0f) == 1.0f && sk::sa::mixDry (50.0f) == 1.0f, "mix 50");
        CHECK (sk::sa::mixWet (0.0f) == 0.0f && sk::sa::mixDry (0.0f) == 1.0f, "mix 0");
        CHECK (sk::sa::mixWet (100.0f) == 1.0f && sk::sa::mixDry (100.0f) == 0.0f, "mix 100");
        CHECK (std::abs (sk::sa::mixWet (25.0f) - 0.5f) < 1e-6f && std::abs (sk::sa::mixDry (75.0f) - 0.5f) < 1e-6f, "mix 25/75");
        Ramp r; r.reset (48000.0, 0.02); r.setNow (0.0f); r.setTarget (1.0f);
        int k = 0; float v = 0.0f;
        while (v < 1.0f && k < 5000) { v = r.next(); ++k; }
        CHECK (k == 960 && v == 1.0f, "glide reaches the target in %d samples (expected 960)", k);
    }

    // 4) preview: everything on outputs 1-2, the rest silent, finite
    {
        OutputStage st; st.prepare (48000.0, 50.0f, 6.0f);
        std::vector<std::vector<float>> e (8, std::vector<float> (N)), o (8, std::vector<float> (N, 9.0f));
        for (auto& c : e) for (auto& x : c) x = u (rng);
        const float* ep[8]; float* op[8];
        for (int c = 0; c < 8; ++c) { ep[c] = e[(size_t) c].data(); op[c] = o[(size_t) c].data(); }
        st.render (ep, e[0].data(), e[1].data(), 1.0f, op, 8, true, 0, N);
        double el = 0.0;
        for (int i = 0; i < N; ++i)
        {
            el += std::abs (o[0][(size_t) i]) + std::abs (o[1][(size_t) i]);
            for (int c = 2; c < 8; ++c) CHECK (o[(size_t) c][(size_t) i] == 0.0f, "preview leaks to ch %d", c);
        }
        CHECK (el > 1.0 && std::isfinite (el), "preview output %g", el);
    }

    std::printf (fails ? "%d FAILED\n" : "ALL PASSED\n", fails);
    return fails ? 1 : 0;
}
