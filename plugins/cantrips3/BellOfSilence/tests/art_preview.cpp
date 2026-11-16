// Writes the stipple art as a PPM (for a quick look; convert with PIL).
//   g++ -std=c++17 -O2 -I plugins/cantrips3/BellOfSilence/Source plugins/cantrips3/BellOfSilence/tests/art_preview.cpp -o art && ./art out.ppm
#include "BellOfSilenceArt.h"
#include <cstdio>
int main (int argc, char** argv)
{
    const int S = 3, w = (int) bos::art::W * S, h = (int) bos::art::H * S;
    std::vector<float> img ((size_t) w * h * 3, 0.0f);
    const auto dots = bos::art::makeDots();
    std::printf ("%zu dots\n", dots.size());
    for (const auto& d : dots)
    {
        const float r = d.r * S;
        const float cr = 0.20f + 0.58f * d.tone, cg = 0.30f + 0.62f * d.tone, cb = 0.24f + 0.55f * d.tone;
        for (int yy = (int) (d.y * S - r - 1); yy <= (int) (d.y * S + r + 1); ++yy)
            for (int xx = (int) (d.x * S - r - 1); xx <= (int) (d.x * S + r + 1); ++xx)
            {
                if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                const float dd = std::hypot (xx + 0.5f - d.x * S, yy + 0.5f - d.y * S);
                const float a = std::min (1.0f, std::max (0.0f, r + 0.5f - dd));
                float* p = &img[((size_t) yy * w + xx) * 3];
                p[0] = std::max (p[0], cr * a); p[1] = std::max (p[1], cg * a); p[2] = std::max (p[2], cb * a);
            }
    }
    FILE* f = std::fopen (argc > 1 ? argv[1] : "out.ppm", "wb");
    std::fprintf (f, "P6\n%d %d\n255\n", w, h);
    for (float v : img) std::fputc ((int) (std::min (1.0f, v) * 255.0f), f);
    std::fclose (f);
}
