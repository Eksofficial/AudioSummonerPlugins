#pragma once

// A small two-spring tank (plain C++). Each spring is a loop: a long chain of stretched all-passes, which makes the high
// and low parts of a hit arrive at different times (the chirp of a spring), then a delay and a low-pass. The two springs
// differ in length and feed left and right.

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace crone
{
    class SpringTank
    {
    public:
        void prepare (double sampleRate)
        {
            rate = sampleRate > 0.0 ? sampleRate : 48000.0;
            stretch = std::max (1, (int) std::lround (rate / 12000.0));   // the chirp sweeps up to about 6 kHz
            for (size_t s = 0; s < 2; ++s)
            {
                auto& line = lines[s];
                line.delay.assign ((size_t) std::max (1, (int) (rate * (s == 0 ? 0.0313 : 0.0407))), 0.0f);
                line.stages.assign ((size_t) (kStages * stretch * 2), 0.0f);
            }
            lowCo = 1.0 - std::exp (-2.0 * 3.14159265358979323846 * 4200.0 / rate);
            highCo = 1.0 - std::exp (-2.0 * 3.14159265358979323846 * 120.0 / rate);
            reset();
            setLength (length);
        }

        void reset()
        {
            for (auto& line : lines)
            {
                std::fill (line.delay.begin(), line.delay.end(), 0.0f);
                std::fill (line.stages.begin(), line.stages.end(), 0.0f);
                line.at = line.stageAt = 0; line.low1 = line.low2 = line.high = 0.0;
            }
        }

        // 0..1: about 0.8 to 4.5 seconds to die away
        void setLength (float amount)
        {
            length = amount;
            const double t60 = 0.8 + 3.7 * (double) amount * amount;
            for (auto& line : lines)
            {
                // once round the loop: the delay and the chain's delay at low frequencies
                const double round = (double) line.delay.size() / rate + kStages * stretch * (1.0 - kA) / (1.0 + kA) / rate;
                line.gain = std::pow (10.0, -3.0 * round / t60);
            }
        }

        // the springs alone, one to each side
        std::array<double, 2> process (double in)
        {
            std::array<double, 2> out {};
            for (size_t s = 0; s < 2; ++s)
            {
                auto& line = lines[s];
                if (line.delay.empty()) continue;
                double x = (double) line.delay[line.at];
                line.low1 += (x - line.low1) * lowCo;
                line.low2 += (line.low1 - line.low2) * lowCo;
                line.high += (line.low2 - line.high) * highCo;
                x = line.low2 - line.high;
                out[s] = x * 2.2;

                double y = in * 0.35 + x * line.gain + 1.0e-18;
                const size_t span = (size_t) stretch * 2;
                for (int i = 0; i < kStages; ++i)
                {
                    // a first-order all-pass with its delay stretched; each stage keeps its own past input and output
                    float* z = line.stages.data() + (size_t) i * span + line.stageAt;
                    const double was = (double) z[0], made = (double) z[stretch];
                    const double v = kA * y + was - kA * made;
                    z[0] = (float) y; z[stretch] = (float) v;
                    y = v;
                }
                line.stageAt = (line.stageAt + 1) % (size_t) stretch;
                line.delay[line.at] = (float) y;
                line.at = (line.at + 1) % line.delay.size();
            }
            return out;
        }

    private:
        static constexpr int kStages = 90;
        static constexpr double kA = 0.62;
        struct Line
        {
            std::vector<float> delay, stages;
            size_t at = 0, stageAt = 0;
            double gain = 0.5, low1 = 0.0, low2 = 0.0, high = 0.0;
        };
        std::array<Line, 2> lines;
        double rate = 48000.0, lowCo = 0.4, highCo = 0.01;
        int stretch = 4;
        float length = 0.5f;
    };
}
