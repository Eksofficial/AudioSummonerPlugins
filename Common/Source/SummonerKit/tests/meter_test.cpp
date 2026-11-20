// Test for sk::LoudMeter (plain C++).  g++ -std=c++17 -O2 -I Common/Source/SummonerKit Common/Source/SummonerKit/tests/meter_test.cpp -o meter_test && ./meter_test
#include "SkMeter.h"
#include <cstdio>

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        sk::LoudMeter m; m.prepare (sr);
        // a 1 kHz sine in both channels at -20 dBFS peak: about -20.7 + 0.7 (the K-weight is +0.7 dB at 1 kHz) LUFS, crest 3.0 dB, peak -20
        const double amp = 0.1;
        for (size_t i = 0; i < (size_t) (14 * sr); ++i) { const double x = amp * std::sin (6.2831853 * 1000.0 * (double) i / sr); m.process (x, x); }
        std::printf ("%.0f Hz: sine -20 dBFS: momentary %.2f, short-term %.2f LUFS, peak %.2f dB, crest %.2f dB\n", sr, m.momentary(), m.shortTerm(), m.peakDb(), m.crestDb());
        CHECK (std::abs (m.shortTerm() - (-20.0 - 0.691 + 0.69)) < 0.4, "LUFS of a -20 dB sine is %.2f", m.shortTerm());
        CHECK (std::abs (m.peakDb() + 20.0) < 0.1, "peak %.2f", m.peakDb());
        CHECK (std::abs (m.crestDb() - 3.01) < 0.3, "crest of a sine %.2f", m.crestDb());
        // twice the amplitude is 6 dB louder
        sk::LoudMeter m2; m2.prepare (sr);
        for (size_t i = 0; i < (size_t) (14 * sr); ++i) { const double x = 2.0 * amp * std::sin (6.2831853 * 1000.0 * (double) i / sr); m2.process (x, x); }
        CHECK (std::abs (m2.shortTerm() - m.shortTerm() - 6.02) < 0.1, "6 dB steps are %.2f", m2.shortTerm() - m.shortTerm());
        // a low note (50 Hz) is weighted down by the high-pass; a hit with a long quiet tail has a high crest, a squashed one a low crest
        sk::LoudMeter lo; lo.prepare (sr);
        for (size_t i = 0; i < (size_t) (14 * sr); ++i) { const double x = amp * std::sin (6.2831853 * 40.0 * (double) i / sr); lo.process (x, x); }
        CHECK (lo.shortTerm() < m.shortTerm() - 0.3, "a 40 Hz tone is not weighted down (%.2f against %.2f)", lo.shortTerm(), m.shortTerm());
        sk::LoudMeter hit, sq; hit.prepare (sr); sq.prepare (sr);
        for (size_t i = 0; i < (size_t) (3 * sr); ++i)
        {
            const double t = (double) i / sr, e = std::exp (-t / 0.05);
            const double x = 0.8 * std::sin (6.2831853 * 300.0 * t) * e;
            hit.process (x, x);
            sq.process (0.2 * std::tanh (8.0 * std::sin (6.2831853 * 300.0 * t)), 0.2 * std::tanh (8.0 * std::sin (6.2831853 * 300.0 * t)));
        }
        std::printf ("  a decaying hit: crest %.1f dB, a squashed tone %.1f dB\n", hit.crestDb(), sq.crestDb());
        CHECK (hit.crestDb() > sq.crestDb() + 6.0, "crest does not tell a hit from a squashed sound");
        // silence reads very low and the crest is 0
        sk::LoudMeter s; s.prepare (sr); for (size_t i = 0; i < (size_t) sr; ++i) s.process (0.0, 0.0);
        CHECK (s.shortTerm() < -100.0 && s.crestDb() == 0.0, "silence reads %.1f / %.1f", s.shortTerm(), s.crestDb());
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
