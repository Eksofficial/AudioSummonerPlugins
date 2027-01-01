#pragma once

// Opt-in, JUCE: A/B snapshots of every parameter of a plugin. Two slots, saved with the session (the state tree's `abA`, `abB`
// and `abActive`). select (slot) stores the settings you have into the slot you are leaving and loads the other; the first time
// you go to an empty slot it starts as a copy of what you have, so you tweak a variant and flip back and forth. Each parameter
// change is one host gesture (so it can be undone and automated like a hand move).
//   Temper, Aeolus (a pair of A / B pills on the card).

#include "SkProcessor.h"

namespace sk
{
    class ABSlots
    {
    public:
        explicit ABSlots (SkProcessorBase& p) : proc (p) {}
        std::function<bool (int)> leaves;   // opt-in: parameters a switch leaves as they are (Bypass, Solo)

        int active() const { return juce::jlimit (0, 1, (int) proc.state->state.getProperty ("abActive", 0)); }
        bool filled (int slot) const { return proc.state->state.getProperty (key (slot)).toString().isNotEmpty(); }

        void select (int slot)
        {
            slot = juce::jlimit (0, 1, slot);
            const int now = active();
            if (slot == now) return;
            proc.state->state.setProperty (key (now), capture(), nullptr);
            const auto other = proc.state->state.getProperty (key (slot)).toString();
            if (other.isNotEmpty()) apply (other);
            else proc.state->state.setProperty (key (slot), capture(), nullptr);   // an empty slot starts as a copy
            proc.state->state.setProperty ("abActive", slot, nullptr);
        }

        // the other slot becomes a copy of what you have now
        void copyToOther() { proc.state->state.setProperty (key (1 - active()), capture(), nullptr); }

    private:
        static const char* key (int slot) { return slot == 0 ? "abA" : "abB"; }

        juce::String capture() const
        {
            juce::StringArray v;
            for (int i = 0; i < proc.numParams(); ++i)
                v.add (juce::String (proc.state->getParameter (proc.info (i).id) != nullptr ? proc.state->getParameter (proc.info (i).id)->getValue() : 0.0f, 6));
            return v.joinIntoString (",");
        }

        void apply (const juce::String& s)
        {
            const auto v = juce::StringArray::fromTokens (s, ",", "");
            for (int i = 0; i < proc.numParams() && i < v.size(); ++i)
                if (leaves && leaves (i)) continue;
                else if (auto* p = proc.state->getParameter (proc.info (i).id))
                {
                    const float nv = v[i].getFloatValue();
                    if (std::abs (p->getValue() - nv) < 1.0e-6f) continue;
                    p->beginChangeGesture(); p->setValueNotifyingHost (nv); p->endChangeGesture();
                }
        }

        SkProcessorBase& proc;
    };
}
