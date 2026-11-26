// Renders three synthetic signals (a sweep, a bright saw chord, a drum loop) dry and through Heat (Ember, Brand, Chalice at 100) and
// Storm 100, to 16-bit stereo 48 kHz WAVs, for listening to two builds side by side. Compile it against each build's Source folder:
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I <Vessel Source of the build> tools/vessel-verify/render_ab.cpp -o render_ab && render_ab OUTDIR TAG
// TAG is part of the file names (before / after). The dry files are written too (same for both builds).
#include "VesselDsp.h"
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>
using namespace vsl;
static void wav (const std::string& f, const std::vector<double>& x, int sr)
{
    FILE* fp = fopen (f.c_str(), "wb"); if (! fp) { fprintf (stderr, "cannot write %s\n", f.c_str()); exit (2); }
    const uint32_t n = (uint32_t) x.size(), dataBytes = n * 4, riff = 36 + dataBytes, fmtLen = 16, rate = (uint32_t) sr, byteRate = rate * 4; const uint16_t pcm = 1, ch = 2, align = 4, bits = 16;
    fwrite ("RIFF", 1, 4, fp); fwrite (&riff, 4, 1, fp); fwrite ("WAVEfmt ", 1, 8, fp); fwrite (&fmtLen, 4, 1, fp); fwrite (&pcm, 2, 1, fp); fwrite (&ch, 2, 1, fp);
    fwrite (&rate, 4, 1, fp); fwrite (&byteRate, 4, 1, fp); fwrite (&align, 2, 1, fp); fwrite (&bits, 2, 1, fp); fwrite ("data", 1, 4, fp); fwrite (&dataBytes, 4, 1, fp);
    for (double v : x) { const int16_t s = (int16_t) std::lround (std::max (-1.0, std::min (1.0, v)) * 32767.0); fwrite (&s, 2, 1, fp); fwrite (&s, 2, 1, fp); }
    fclose (fp);
}
int main (int argc, char** argv)
{
    if (argc < 3) { fprintf (stderr, "usage: render_ab OUTDIR TAG\n"); return 1; }
    const std::string dir = argv[1], tag = argv[2]; const int sr = 48000, n = 4 * sr;
    sk::Rng rng; rng.seed (11);
    auto peakTo = [] (std::vector<double>& v, double db) { double m = 0; for (double x : v) m = std::max (m, std::abs (x)); const double g = std::pow (10.0, db / 20.0) / std::max (m, 1e-9); for (double& x : v) x *= g; };
    std::vector<double> sweep ((size_t) n), chord ((size_t) n, 0.0), drums ((size_t) n, 0.0);
    { const double T = n / (double) sr, k = std::log (20000.0 / 200.0); for (int i = 0; i < n; ++i) { const double t = i / (double) sr; sweep[(size_t) i] = std::sin (2 * M_PI * 200.0 * T / k * (std::exp (t / T * k) - 1.0)); } }
    for (double f0 : { 220.0, 277.18, 329.63 }) for (int h = 1; h * f0 < 20000.0; ++h) for (int i = 0; i < n; ++i) chord[(size_t) i] += std::sin (2 * M_PI * f0 * h * i / sr) / h * 0.3;
    {   // kick on every beat, snare on 2 and 4, hats on eighths (0.5 s beats)
        double hp = 0; const int beat = sr / 2;
        for (int i = 0; i < n; ++i)
        {
            const double t = (i % beat) / (double) sr, tb = (i % (beat / 2)) / (double) sr; const int b = (i / beat) % 4; double y = 0;
            y += std::sin (2 * M_PI * (50.0 * t + 100.0 * (1 - std::exp (-t * 30.0)) / 30.0)) * std::exp (-t / 0.12);
            if (b == 1 || b == 3) y += (0.7 * rng.bip() + 0.3 * std::sin (2 * M_PI * 190.0 * t)) * std::exp (-t / 0.09) * 0.8;
            const double nz = rng.bip(); y += (nz - hp) * std::exp (-tb / 0.02) * 0.35; hp = nz * 0.3 + hp * 0.7;
            drums[(size_t) i] = y;
        }
    }
    peakTo (sweep, -8.0); peakTo (chord, -8.0); peakTo (drums, -6.0);
    struct Sig { const char* name; std::vector<double>* x; } sigs[] = { { "1_sweep", &sweep }, { "2_saw_chord", &chord }, { "3_drums", &drums } };
    struct Set { const char* name; float heat, style, storm; } sets[] = { { "heat100_ember", 100, 0, 0 }, { "heat100_brand", 100, 1, 0 }, { "heat100_chalice", 100, 2, 0 }, { "storm100", 0, 0, 100 } };
    for (auto& s : sigs)
    {
        wav (dir + "/" + s.name + "__dry.wav", *s.x, sr);
        for (auto& st : sets)
        {
            float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
            p[pAmount] = st.storm > 0 ? 10.0f : 0.0f; p[pHeat] = st.heat; p[pHeatStyle] = st.style; p[pStorm] = st.storm; if (st.storm > 0) p[pLiquid] = 3;
            Dsp d; d.prepare (sr); d.setParams (p); std::vector<double> y ((size_t) n); double o[sk::MaxOut];
            for (int i = 0; i < n; ++i) { d.process ((*s.x)[(size_t) i], (*s.x)[(size_t) i], o); y[(size_t) i] = o[0]; }
            wav (dir + "/" + s.name + "__" + st.name + "__" + tag + ".wav", y, sr);
        }
    }
    return 0;
}
