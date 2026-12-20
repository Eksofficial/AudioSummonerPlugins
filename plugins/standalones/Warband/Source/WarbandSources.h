#pragma once
// Warband Sources (plain C++, no JUCE): a sidechain "second voice" for the army.
// Additive: with splitPct == 0 and no sidechain, nothing here changes the sound.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace wb
{
    enum class ResponseMode { Together = 0, Answer = 1, EchoBack = 2 };

    class WarbandSources
    {
    public:
        static constexpr int NV = 176;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            len = 1; while (len < (int) (sr * 6.5)) len <<= 1;
            side.assign ((size_t) len, 0.0);
            wp = 0; sideEnv = 0.0; quiet = 0;
            setParams (0.0, 0.0, ResponseMode::Together, 0.0, 0.0);
        }

        // splitPct 0..100: share of army voices that listen to the sidechain.
        // gainDb: sidechain level. delayMs: response delay (Answer / EchoBack).
        void setParams (double splitPct, double gainDb, ResponseMode m, double delayMs, double duckPct)
        {
            split = std::min (std::max (splitPct, 0.0), 100.0) / 100.0;
            gain = std::pow (10.0, gainDb / 20.0);
            mode = m;
            delaySamp = std::max (0.0, delayMs * 0.001 * sr);
            duckAmt = std::min (std::max (duckPct, 0.0), 100.0) / 100.0;
            atk = std::exp (-1.0 / (0.004 * sr));
            rel = std::exp (-1.0 / (0.25 * sr));
        }

        bool active() const { return split > 0.0; }

        // Fixed, seed-stable assignment. Voices are dealt with the golden ratio so
        // any army size gets a fair mix, and Reroll with a new seed re-deals them.
        void assign (unsigned seed)
        {
            const double off = (seed % 9973u) / 9973.0;
            for (int i = 0; i < NV; ++i)
            {
                const double u = off + (i + 1) * 0.6180339887498949;
                rank[(size_t) i] = u - std::floor (u);
            }
        }
        bool voiceOnSide (int i) const { return rank[(size_t) i] < split; }

        // Call once per sample with the sidechain input (mono sum).
        void push (double sc)
        {
            const double x = sc * gain;
            side[(size_t) wp] = x;
            wp = (wp + 1) & (len - 1);
            const double a = std::abs (x);
            sideEnv = a > sideEnv ? atk * sideEnv + (1.0 - atk) * a : rel * sideEnv + (1.0 - rel) * a;
            quiet = sideEnv < 0.003 ? quiet + 1 : 0;
        }

        // True once the leader has been quiet for 120 ms (Answer mode: the army may reply).
        bool leaderPaused() const { return quiet > (int) (0.12 * sr); }

        // Read the sidechain `ago` samples back (what a side voice hears).
        double read (double ago) const
        {
            const double pos = (double) (wp - 1) - ago;
            const double fl = std::floor (pos);
            const double fr = pos - fl;
            const int i0 = ((int) fl) & (len - 1), i1 = (i0 + 1) & (len - 1);
            return side[(size_t) i0] * (1.0 - fr) + side[(size_t) i1] * fr;
        }

        // Extra delay (samples) added to side voices for the chosen mode.
        double responseDelay() const
        {
            switch (mode)
            {
                case ResponseMode::Together: return 0.0;
                case ResponseMode::Answer:   return delaySamp;
                case ResponseMode::EchoBack: return delaySamp * 2.0;
            }
            return 0.0;
        }

        // Duck factor for the army while the leader (the sidechain) plays; 1 = no duck.
        double duckGain() const { return 1.0 - duckAmt * std::min (1.0, sideEnv * 6.0); }
        double envelope() const { return sideEnv; }

    private:
        double sr = 48000.0, split = 0.0, gain = 1.0, delaySamp = 0.0, duckAmt = 0.0, atk = 0.0, rel = 0.0;
        double sideEnv = 0.0;
        ResponseMode mode = ResponseMode::Together;
        std::vector<double> side;
        std::array<double, NV> rank {};
        int len = 1, wp = 0, quiet = 0;
    };
}
