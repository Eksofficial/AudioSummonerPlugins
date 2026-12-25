#pragma once

// What stands under Caltrop's sticks, for the window: its picture, a line about it, and what the source's own dials are called on it.
// (the engine's side of the same numbers: CaltropMachine.h for the machines, CaltropVolts.h for the circuits)

#include "SkRiteSource.h"
#include "CaltropParams.h"

namespace clt
{
    inline std::vector<sk::rite::Source> sources()
    {
        return { { skin, "Skin", "A drum with a skin. It bends under a hard hit.", "Struck" }, { bone, "Bone", "Dry and short, like knuckles on a skull.", "" }, { glass, "Glass", "Thin panes that ring high and break up.", "" },
                 { bronze, "Bronze", "A cymbal. A hard hit spreads up into a wash.", "Metal" }, { iron, "Iron", "A heavy plate, darker than bronze.", "" }, { sixIrons, "Six irons", "Six tuned bars struck together.", "" },
                 { voltFirst + vAnalog, "Analog", "Two tuned bodies and a band of hiss, like the old drum boxes.", "Electronic" }, { voltFirst + vSlap, "Slap", "Four hands, one just after another.", "" },
                 { voltFirst + vFm, "FM", "Two pairs of waves bending each other: bells, tin and zaps.", "" }, { voltFirst + vNoise, "Noise", "Hiss through a filter that can whistle.", "" },
                 { voltFirst + vNine, "Nine", "A coarse, bright old hat in few bits.", "" }, { voltFirst + vXor, "XOR", "Square waves through a logic gate: broken and digital.", "" }, { voltFirst + vGrains, "Grains", "A crowd of very short tones, thinning out.", "" } };
    }

    // a source in lines, in a square
    inline void drawSource (juce::Graphics& g, int un, juce::Rectangle<float> r, juce::Colour ink, juce::Colour accent)
    {
        const float s = juce::jmin (r.getWidth(), r.getHeight()) / 40.0f; const auto c = r.getCentre(); const float w = juce::jmax (1.1f, 1.7f * s);
        auto P = [c, s] (float x, float y) { return juce::Point<float> (c.x + x * s, c.y + y * s); };
        auto poly = [&g, &P, w] (std::initializer_list<std::array<float, 2>> pts, bool close, juce::Colour col) { juce::Path p; bool first = true; for (const auto& q : pts) { const auto a = P (q[0], q[1]); if (first) p.startNewSubPath (a); else p.lineTo (a); first = false; } if (close) p.closeSubPath(); g.setColour (col); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); };
        auto ring = [&g, &P, s, w] (float x, float y, float rx, float ry, juce::Colour col) { const auto a = P (x, y); g.setColour (col); g.drawEllipse (a.x - rx * s, a.y - ry * s, 2.0f * rx * s, 2.0f * ry * s, w); };
        auto dot = [&g, &P, s] (float x, float y, float q, juce::Colour col) { const auto a = P (x, y); g.setColour (col); g.fillEllipse (a.x - q * s, a.y - q * s, 2.0f * q * s, 2.0f * q * s); };
        auto wave = [&g, &P, w] (float from, float to, float y, juce::Colour col, auto f) { juce::Path p; for (int i = 0; i <= 48; ++i) { const float u = (float) i / 48.0f; const auto a = P (from + (to - from) * u, y - f (u)); if (i == 0) p.startNewSubPath (a); else p.lineTo (a); } g.setColour (col); g.strokePath (p, juce::PathStrokeType (w)); };
        static constexpr float tau = juce::MathConstants<float>::twoPi;
        switch (un)
        {
            case skin:     ring (0, -8, 16, 6, accent); poly ({ { -16, -8 }, { -15, 11 } }, false, ink); poly ({ { 16, -8 }, { 15, 11 } }, false, ink); wave (-15, 15, 11, ink, [] (float u) { return -5.0f * std::sin (3.14159f * u); }); poly ({ { -15, -4 }, { -8, 14 }, { 0, -2 }, { 8, 14 }, { 15, -4 } }, false, ink); break;
            case bronze:   ring (0, -5, 18, 5, ink); wave (-6, 6, -6, accent, [] (float u) { return 5.0f * std::sin (3.14159f * u); }); poly ({ { 0, 0 }, { 0, 16 } }, false, ink); poly ({ { -8, 17 }, { 0, 10 }, { 8, 17 } }, false, ink); break;
            case iron:     poly ({ { -17, -9 }, { 13, -13 }, { 17, 7 }, { -13, 12 } }, true, ink); for (const auto& q : { std::array<float, 2> { -12, -5 }, { 10, -8 }, { 12, 4 }, { -9, 7 } }) dot (q[0], q[1], 1.7f, accent); break;
            case glass:    poly ({ { 0, -18 }, { 11, -5 }, { 4, 18 }, { -9, 6 } }, true, ink); poly ({ { 0, -18 }, { -1, 0 }, { 4, 18 } }, false, accent); poly ({ { -9, 6 }, { -1, 0 }, { 11, -5 } }, false, accent); break;
            case bone:     poly ({ { -9, 5 }, { 5, -9 } }, false, ink); poly ({ { -5, 9 }, { 9, -5 } }, false, ink); ring (-12, 7, 4, 4, accent); ring (-7, 12, 4, 4, accent); ring (7, -12, 4, 4, accent); ring (12, -7, 4, 4, accent); break;
            case sixIrons: for (int i = 0; i < 6; ++i) { const float x = -15.0f + 6.0f * (float) i, h = 16.0f - 2.1f * (float) i; poly ({ { x, -h }, { x, h } }, false, i % 2 ? ink : accent); } poly ({ { -18, -4 }, { 18, -1 } }, false, ink.withMultipliedAlpha (0.55f)); break;
            case voltFirst + vAnalog: wave (-18, 18, 0, accent, [] (float u) { return 15.0f * std::exp (-2.6f * u) * std::sin (tau * 3.0f * u); }); poly ({ { -18, 14 }, { 18, 14 } }, false, ink.withMultipliedAlpha (0.6f)); break;
            case voltFirst + vSlap:   // an open hand and the air of the slap
                poly ({ { -8, 15 }, { -9, 3 }, { -14, -3 }, { -11, -6 }, { -7, -2 }, { -7, -14 }, { -3.5f, -14 }, { -3, -4 }, { -2, -17 }, { 1.5f, -17 }, { 2, -4 }, { 3.5f, -15 }, { 7, -14 }, { 6.5f, -2 }, { 9, -9 }, { 12, -8 }, { 9, 6 }, { 7, 15 } }, false, ink);
                poly ({ { 14, 2 }, { 18, 0 } }, false, accent); poly ({ { 13, 8 }, { 18, 9 } }, false, accent); poly ({ { 15, -5 }, { 18, -9 } }, false, accent); break;
            case voltFirst + vFm:     ring (-6, 0, 10, 10, ink); ring (7, 0, 10, 10, accent); wave (-12, 13, 0, ink, [] (float u) { return 4.0f * std::sin (tau * 2.0f * u + 2.5f * std::sin (tau * 3.0f * u)); }); break;
            case voltFirst + vNoise:  { static constexpr float n[19] = { 3, -9, 12, -5, 8, -15, 4, -7, 16, -11, 6, -3, 13, -14, 7, -8, 10, -6, 2 }; juce::Path p; for (int i = 0; i < 19; ++i) { const auto a = P (-18.0f + 2.0f * (float) i, n[i]); if (i == 0) p.startNewSubPath (a); else p.lineTo (a); } g.setColour (ink); g.strokePath (p, juce::PathStrokeType (w * 0.8f)); wave (-18, 18, -17, accent, [] (float u) { const float q = (u - 0.6f) * 7.0f; return 1.0f - 3.0f + 5.0f / (1.0f + q * q); }); break; }
            case voltFirst + vNine:   { static const char* const m[7] = { "..#..#.", "#.##.#.", "##.####", ".#####.", "####.##", ".#.##.#", ".#..#.." }; for (int y = 0; y < 7; ++y) for (int x = 0; x < 7; ++x) if (m[y][x] == '#') { const auto a = P (-17.5f + 5.0f * (float) x, -17.5f + 5.0f * (float) y); g.setColour ((x + 2 * y) % 5 == 0 ? accent : ink); g.fillRect (a.x, a.y, 4.2f * s, 4.2f * s); } break; }
            case voltFirst + vXor:    { juce::Path p; p.setUsingNonZeroWinding (false); const auto a = P (-16, -14), b = P (-6, -6); p.addRectangle (a.x, a.y, 22.0f * s, 20.0f * s); p.addRectangle (b.x, b.y, 22.0f * s, 20.0f * s); g.setColour (accent.withMultipliedAlpha (0.45f)); g.fillPath (p); g.setColour (ink); g.strokePath (p, juce::PathStrokeType (w)); break; }
            default:       { static constexpr float d[15][3] = { { -15, 4, 2.6f }, { -13, -8, 2.0f }, { -10, 11, 1.6f }, { -8, -1, 2.8f }, { -5, -13, 1.6f }, { -4, 8, 2.2f }, { -1, -5, 1.8f }, { 1, 13, 1.3f }, { 3, 2, 2.1f }, { 5, -10, 1.6f }, { 8, 7, 1.5f }, { 10, -3, 1.5f }, { 13, -12, 1.1f }, { 14, 4, 1.1f }, { 17, -5, 0.9f } }; for (int i = 0; i < 15; ++i) dot (d[i][0], d[i][1], d[i][2], i % 3 == 0 ? accent : ink); break; }
        }
    }

    // what a dial of the source is called on this source (null: its own name), what it does there, and its value in the source's own terms
    struct Meaning { const char* name = nullptr; const char* help = nullptr; };
    inline Meaning meaning (int param, int under)
    {
        const int v = under - voltFirst; if (v < 0) return {};
        if (param == pBend) return { "Fall", "How far the pitch starts above its note and falls, in semitones." };
        if (param == pRing) return { "Length", "How long it sounds when the lid is open." };
        static const Meaning tip[kNumVolts] = { { "Tone", "How bright the hiss is." }, { "Tone", "How bright the hands are." }, { "Bright", "How hard the waves bend each other: a dull tone at 0, a bright clang at 100." }, { "Cutoff", "The pitch of the filter the hiss goes through. Tune moves it too." },
                                               { "Tone", "How much of the low part is cut away." }, { "Tone", "How far the filter opens." }, { "Spray", "How far apart the grains lie in pitch, and how short they are." } };
        static const Meaning spot[kNumVolts] = { { "Snap", "From the tuned bodies at 0 to the hiss at 100." }, { "Spread", "How long after each other the four hands land." }, { "Ratio", "How far apart the two waves of a pair are tuned: low is wood and tin, high is glass and bells." }, { "Whistle", "How sharp the filter is: at 100 it whistles." },
                                                { "Hiss", "From the metal at 0 to the hiss at 100." }, { "Clash", "How far apart the squares are tuned." }, { "Density", "How many grains there are." } };
        return param == pTip ? tip[v] : param == pSpot ? spot[v] : Meaning {};
    }
    // (the same sums as in CaltropVolts.h)
    inline juce::String meaningText (int param, int under, double value, double tune)
    {
        const double u = value / 100.0; const int v = under - voltFirst;
        if (param == pSpot && v == vSlap) return juce::String (juce::roundToInt (5.5 + 16.0 * u)) + " ms";
        if (param == pSpot && v == vFm)   return "x " + juce::String (1.41 + 5.9 * u * u, 2);
        if (param == pSpot && v == vXor)  return "x " + juce::String (1.19 + 3.4 * u, 2);
        if (param == pSpot && v == vGrains) return juce::String (juce::roundToInt (55.0 + 900.0 * u * u)) + " /s";
        if (param == pTip && v == vNoise) { const double hz = 260.0 * std::pow (2.0, tune / 12.0) * std::pow (46.0, u); return hz < 1000.0 ? juce::String (juce::roundToInt (hz)) + " Hz" : juce::String (hz / 1000.0, 1) + " kHz"; }
        return juce::String (juce::roundToInt (value)) + " %";
    }
    inline bool hasText (int param, int under) { const int v = under - voltFirst; return (param == pSpot && (v == vSlap || v == vFm || v == vXor || v == vGrains)) || (param == pTip && v == vNoise); }
}
