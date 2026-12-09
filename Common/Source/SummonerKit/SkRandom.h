#pragma once

// Randomise a page (JUCE): the RND key of the consoles (SkConsole.h, and Prism's and Temper's own copies). It moves the dials
// and choice keys of the page you are on to random values in a safe range, and leaves alone:
//   - anything locked (right-click a dial or a choice key; a small padlock shows it; the locks are saved with the session),
//   - toggles, and the controls that are about level or listening rather than the sound: Output, Ceiling, Input, Make-up, Trim,
//     Solo, Mute, Listen, Delta, Learn, Export, Bypass.
// Safe range: a continuous control lands between 10 % and 90 % of its travel (on the knob's own curve), a dB control within
// 6 dB of its default; a choice key takes any of its choices. One step of undo (the RND menu).

#include "SkProcessor.h"
#include <vector>
#include <utility>

namespace sk::rnd
{
    inline bool excluded (const ParamInfo& p)
    {
        if (p.kind == 1) return true;
        const juce::String id = juce::String (p.id).toLowerCase();
        for (auto* w : { "output", "ceiling", "input", "makeup", "trim", "solo", "mute", "listen", "delta", "learn", "export", "bypass", "outgain" })
            if (id.contains (w)) return true;
        return false;
    }

    // a random value for one parameter (plain units)
    inline float pick (const ParamInfo& p, const juce::RangedAudioParameter* prm, juce::Random& r)
    {
        if (p.kind == 2) return (float) r.nextInt (juce::jmax (1, p.numChoices));
        if (juce::String (p.unit) == "dB")
            return juce::jlimit (p.lo, p.hi, p.def + (r.nextFloat() * 12.0f - 6.0f));
        const float n = 0.1f + 0.8f * r.nextFloat();
        float v = prm != nullptr ? prm->convertFrom0to1 (n) : p.lo + (p.hi - p.lo) * n;
        if (p.step > 0.0f) v = p.lo + std::round ((v - p.lo) / p.step) * p.step;
        return juce::jlimit (p.lo, p.hi, v);
    }

    // the locks, kept in the state as a list of parameter ids
    inline bool isLocked (const SkProcessorBase& proc, int index)
    {
        const auto s = proc.state->state.getProperty ("randLocks").toString();
        return s.isNotEmpty() && juce::StringArray::fromTokens (s, " ", "").contains (proc.info (index).id);
    }
    inline void toggleLock (SkProcessorBase& proc, int index)
    {
        auto a = juce::StringArray::fromTokens (proc.state->state.getProperty ("randLocks").toString(), " ", "");
        a.removeEmptyStrings();
        const juce::String id (proc.info (index).id);
        if (a.contains (id)) a.removeString (id); else a.add (id);
        proc.state->state.setProperty ("randLocks", a.joinIntoString (" "), nullptr);
    }
    inline void unlockAll (SkProcessorBase& proc, const std::vector<int>& indices)
    {
        auto a = juce::StringArray::fromTokens (proc.state->state.getProperty ("randLocks").toString(), " ", "");
        for (int i : indices) a.removeString (proc.info (i).id);
        a.removeEmptyStrings();
        proc.state->state.setProperty ("randLocks", a.joinIntoString (" "), nullptr);
    }

    // one console's state: the last values before a random (for undo)
    struct Session
    {
        std::vector<std::pair<int, float>> undo;

        // indices: the controls on the page (duplicates are fine)
        void randomise (SkProcessorBase& proc, std::vector<int> indices)
        {
            std::sort (indices.begin(), indices.end());
            indices.erase (std::unique (indices.begin(), indices.end()), indices.end());
            juce::Random r;
            undo.clear();
            for (int i : indices)
            {
                if (i < 0 || i >= proc.numParams()) continue;
                const auto& p = proc.info (i);
                if (excluded (p) || isLocked (proc, i)) continue;
                const auto* prm = proc.state->getParameter (p.id);
                undo.push_back ({ i, proc.getParam (i) });
                proc.setParamFromUi (i, pick (p, prm, r));
            }
        }
        bool canUndo() const { return ! undo.empty(); }
        void undoLast (SkProcessorBase& proc)
        {
            for (auto& u : undo) proc.setParamFromUi (u.first, u.second);
            undo.clear();
        }
    };

    // a small padlock in the top right corner of a control
    inline void drawLock (juce::Graphics& g, juce::Rectangle<float> b, juce::Colour c)
    {
        const float s = 9.0f, x = b.getRight() - s - 2.0f, y = b.getY() + 2.0f;
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (x - 2.0f, y - 1.0f, s + 4.0f, s + 4.0f, 3.0f);
        g.setColour (c);
        g.fillRoundedRectangle (x, y + s * 0.45f, s, s * 0.55f, 1.5f);
        juce::Path shackle; shackle.addCentredArc (x + s * 0.5f, y + s * 0.45f, s * 0.28f, s * 0.38f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.strokePath (shackle, juce::PathStrokeType (1.4f));
    }
}
