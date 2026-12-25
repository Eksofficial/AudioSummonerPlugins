#pragma once

// What Springald's bow can be strung with, for the window: its picture, a line about it, and what Spot is called on it.
// (the engine's side of the same numbers: SpringaldMachine.h)

#include "SkRiteSource.h"
#include "SpringaldParams.h"
#include "SpringaldWaves.h"

namespace spr
{
    inline std::vector<sk::rite::Source> sources()
    {
        return { { 0, "Gut", "A plucked string, soft and woody.", "Strings" }, { 1, "Wire", "A plucked wire: stiff and ringing.", "" }, { 2, "Sinew", "A saw, up to a thin pulse.", "" },
                 { 3, "Skein", "Two waves bending each other (FM).", "" }, { 4, "Throat", "A saw through a mouth: it sings vowels.", "" }, { 5, "Glass", "Chimes, up to struck bars.", "" },
                 { 6, "Supersaw", "Seven saws at once. Draw brings the outer six up.", "Electronic" }, { 7, "Sync", "A saw restarted by another.", "" }, { 8, "FM, self", "A wave that bends itself.", "" },
                 { 9, "FM, row", "Three waves, each bending the next.", "" }, { 10, "FM, bell", "Two pairs of waves: bells and tin.", "" },
                 { 11, "Horn", "A wavetable. Spot goes along it, and Draw throws the shot further.", "Wavetables" }, { 12, "Choir", "A wavetable of voices.", "" }, { 13, "Reed", "A wavetable, reedy.", "" },
                 { 14, "Beast", "A wavetable that snarls.", "" }, { 15, "Grille", "A wavetable with a hollow, barred sound.", "" }, { 16, "Stairs", "A wavetable in steps.", "" },
                 { sOwn, "Your own", "A wavetable or a single cycle of your own, from a sound file.", "" } };
    }

    // what Spot does on this string
    struct Meaning { const char* name; const char* help; };
    inline Meaning spotMeaning (int s)
    {
        static const Meaning m[sCircuits] = { { "Pluck", "Where the string is let go." }, { "Pluck", "Where the wire is let go." }, { "Pulse", "From a saw at 0 to a thin pulse." },
                                              { "Ratio", "The pitch of the wave that bends the note, against the note." }, { "Vowel", "Which vowel the throat sings." }, { "Shape", "From chimes to struck bars." } };
        if (s < sCircuits) return m[std::max (0, s)];
        if (s == 6)  return { "Spread", "How far the seven saws are tuned apart." };
        if (s == 7)  return { "Sync", "How much faster the second saw runs than the note." };
        if (s == 8)  return { "Feedback", "How hard the wave bends itself." };
        if (s == 9)  return { "Ratio", "The pitch of the middle wave against the note." };
        if (s == 10) return { "Ratio", "The pitch of the bending wave against the note." };
        return { "Along", "Where in the wavetable the shot comes to rest." };
    }

    // a string in lines, in a square
    inline void drawString (juce::Graphics& g, int i, juce::Rectangle<float> r, juce::Colour ink, juce::Colour accent)
    {
        const float s = juce::jmin (r.getWidth(), r.getHeight()) / 40.0f; const auto c = r.getCentre(); const juce::PathStrokeType pen (juce::jmax (1.1f, 1.7f * s), juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        auto line = [&] (juce::Colour col, float from, float to, auto f)
        {   // y = f(u), u from 0 to 1 across from..to
            juce::Path p; for (int k = 0; k <= 64; ++k) { const float u = (float) k / 64.0f, x = c.x + (from + (to - from) * u) * s, y = c.y + f (u) * s; if (k == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); }
            g.setColour (col); g.strokePath (p, pen);
        };
        constexpr float tau = juce::MathConstants<float>::twoPi;
        auto saw = [] (float u) { return u - std::floor (u); };
        auto posts = [&] { for (float x : { -17.0f, 17.0f }) line (ink, x, x + 0.01f, [] (float u) { return -9.0f + 18.0f * u; }); };
        switch (i)
        {
            case 0:  posts(); line (accent, -17, 17, [] (float u) { return 12.0f * (u < 0.3f ? u / 0.3f : (1.0f - u) / 0.7f); }); break;
            case 1:  posts(); line (accent, -17, 17, [tau] (float u) { return 7.0f * std::sin (tau * 1.5f * u) * std::sin (3.14159f * u); }); line (ink, -17, 17, [] (float) { return 0.0f; }); break;
            case 2:  line (accent, -18, 18, [saw] (float u) { return 11.0f - 22.0f * saw (u * 2.999f); }); break;
            case 3:  line (accent, -18, 18, [tau] (float u) { return 12.0f * std::sin (tau * 2.0f * u + 2.2f * std::sin (tau * 3.0f * u)); }); break;
            case 4:  { juce::Path p; p.addEllipse (c.x - 16.0f * s, c.y - 11.0f * s, 32.0f * s, 22.0f * s); g.setColour (ink); g.strokePath (p, pen); line (accent, -10, 10, [tau] (float u) { return 4.0f * std::sin (tau * 2.0f * u); }); break; }
            case 5:  for (int k = 0; k < 4; ++k) { const float x = -13.0f + 9.0f * (float) k, h = 17.0f - 3.0f * (float) k; line (k % 2 ? ink : accent, x, x + 0.01f, [h] (float u) { return -h + 2.0f * h * u; }); } break;
            case 6:  for (int k = 0; k < 3; ++k) line (k == 1 ? accent : ink.withMultipliedAlpha (0.7f), -18, 18, [saw, k] (float u) { return (float) (k - 1) * 5.0f + 8.0f - 16.0f * saw (u * (1.8f + 0.25f * (float) k)); }); break;
            case 7:  line (ink, -18, 18, [saw] (float u) { return 11.0f - 22.0f * saw (saw (u * 2.0f) * 2.6f); }); for (float x : { -18.0f, 0.0f, 18.0f }) line (accent, x, x + 0.01f, [] (float u) { return 13.0f + 5.0f * u; }); break;
            case 8:  { juce::Path p; p.addCentredArc (c.x, c.y - 4.0f * s, 11.0f * s, 11.0f * s, 0.0f, -2.4f, 2.4f, true); g.setColour (accent); g.strokePath (p, pen); line (ink, -16, 16, [tau] (float u) { return 10.0f + 5.0f * std::sin (tau * 2.0f * u); }); break; }
            case 9:  for (int k = 0; k < 3; ++k) line (k == 2 ? accent : ink, -17, 17, [tau, k] (float u) { return (float) (k - 1) * 12.0f + 4.0f * std::sin (tau * (float) (k + 1) * u); }); break;
            case 10: line (ink, -18, 18, [tau] (float u) { return 14.0f * std::exp (-2.0f * u) * std::sin (tau * 3.0f * u); }); line (accent, -18, 18, [tau] (float u) { return 8.0f * std::exp (-1.2f * u) * std::sin (tau * 8.3f * u); }); break;
            default:
                if (i < sOwn)
                {   // the table's own wave, a little way along it
                    const auto& w = builtInWaves (i - sTables); float top = 0.001f; float y[65]; for (int k = 0; k <= 64; ++k) { y[k] = (float) w.read (0.6, (double) (k % 64) / 64.0, 2); top = juce::jmax (top, std::abs (y[k])); }
                    line (accent, -18, 18, [&y, top] (float u) { return -14.0f * y[juce::roundToInt (u * 64.0f)] / top; });
                }
                else
                {   // a sheet with a wave on it
                    juce::Path p; p.startNewSubPath (c.x - 12 * s, c.y - 17 * s); p.lineTo (c.x + 5 * s, c.y - 17 * s); p.lineTo (c.x + 12 * s, c.y - 10 * s); p.lineTo (c.x + 12 * s, c.y + 17 * s); p.lineTo (c.x - 12 * s, c.y + 17 * s); p.closeSubPath();
                    g.setColour (ink); g.strokePath (p, pen); line (accent, -8, 8, [tau] (float u) { return 3.0f + 6.0f * std::sin (tau * u); });
                }
                break;
        }
    }
}
