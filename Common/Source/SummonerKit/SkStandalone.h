#pragma once

// SkStandalone.h - shared plumbing for the own-code standalone plugins (opt-in; nothing
// that does not include it changes). JUCE side; the output maths live in SkOutStage.h.
//   layoutOk         the bus check: 8, 6, 4 (quad) or 2 outputs, inputs in [minIn, maxIn]
//   readTransport    tempo, song position and play state from the host
//   saveState / loadState   the APVTS state plus the window state and the factory-preset index
//   applyQuiet       set a batch of parameters without an undo step (an edit that came from another instance)
//   applyAsOneUndo   set a batch of parameters as one host gesture and ONE undo step
//   SK_STANDALONE_ENTRY(Class)   defines createPluginFilter() (put it at the end of the .cpp)

#include <juce_audio_processors/juce_audio_processors.h>
#include <utility>
#include <vector>
#include "SkExtras.h"
#include "SkOutStage.h"

namespace sk::sa
{
    inline bool layoutOk (const juce::AudioProcessor::BusesLayout& layouts, int minIn, int maxIn)
    {
        const int i = layouts.getMainInputChannelSet().size();
        const int o = layouts.getMainOutputChannelSet().size();
        return (o == 8 || o == 6 || o == 4 || o == 2) && i >= minIn && i <= maxIn;
    }

    struct Transport
    {
        double bpm = 120.0;
        double ppq = 0.0;
        bool hasPpq = false;
        bool playing = false;
    };

    // lastBpm is kept when the host gives no tempo
    inline Transport readTransport (juce::AudioPlayHead* ph, double lastBpm)
    {
        Transport t;
        t.bpm = lastBpm;
        if (ph != nullptr)
            if (auto pos = ph->getPosition())
            {
                if (auto b = pos->getBpm()) t.bpm = *b;
                if (auto q = pos->getPpqPosition()) { t.ppq = *q; t.hasPpq = true; }
                t.playing = pos->getIsPlaying();
            }
        return t;
    }

    // presetIndex < 0: no factory-preset index is stored
    inline void saveState (juce::AudioProcessorValueTreeState& apvts, const sk::extra::EditorState& es,
                           int presetIndex, juce::MemoryBlock& dest)
    {
        if (presetIndex >= 0)
            apvts.state.setProperty ("preset", presetIndex, nullptr);
        auto state = apvts.copyState();
        es.save (state);
        if (auto xml = state.createXml())
            juce::AudioProcessor::copyXmlToBinary (*xml, dest);
    }

    // Returns the stored factory-preset index clamped to [0, numPresets - 1], or -1 if the data
    // is not this plugin's state (then nothing is changed).
    inline int loadState (juce::AudioProcessorValueTreeState& apvts, sk::extra::EditorState& es,
                          const void* data, int size, int numPresets)
    {
        std::unique_ptr<juce::XmlElement> xml (juce::AudioProcessor::getXmlFromBinary (data, size));
        if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
            return -1;
        auto tree = juce::ValueTree::fromXml (*xml);
        es.load (tree);
        apvts.replaceState (tree);
        return juce::jlimit (0, juce::jmax (0, numPresets - 1), (int) apvts.state.getProperty ("preset", 0));
    }

    // Does a saved state hold this parameter? (a session from before it existed does not)
    inline bool stateHasParam (const void* data, int size, const juce::String& id)
    {
        std::unique_ptr<juce::XmlElement> xml (juce::AudioProcessor::getXmlFromBinary (data, size));
        if (xml != nullptr)
            for (auto* e : xml->getChildIterator())
                if (e->getStringAttribute ("id") == id) return true;
        return false;
    }

    // Message thread. Somebody else's edit (the room link): sets what differs, records no undo step, and writes the new values into the steps already
    // recorded, so an undo here takes back only what was done here.
    inline void applyQuiet (const sk::extra::ParamSet& undoSet, sk::extra::EditorState& es,
                            const std::vector<std::pair<juce::RangedAudioParameter*, float>>& changes)
    {
        const auto before = undoSet.values();
        for (auto& c : changes)
            if (c.first != nullptr)
            {
                const float v = c.first->convertTo0to1 (c.second);
                if (std::abs (v - c.first->getValue()) < 1.0e-6f) continue;
                c.first->beginChangeGesture();
                c.first->setValueNotifyingHost (v);
                c.first->endChangeGesture();
            }
        const auto after = undoSet.values();
        auto patch = [&] (std::vector<float>& v) { if (v.size() == after.size()) for (size_t i = 0; i < v.size(); ++i) if (after[i] != before[i]) v[i] = after[i]; };
        for (auto& v : es.undoStack) patch (v);
        for (auto& v : es.redoStack) patch (v);
        patch (es.undoSnap);
    }

    // Message thread. Begins a gesture on every parameter, sets them all, ends them all, then
    // records the change as exactly one undo step (even if a file dialog took longer than the
    // undo tracker's touch window).
    inline void applyAsOneUndo (const sk::extra::ParamSet& undoSet, sk::extra::EditorState& es,
                                const std::vector<std::pair<juce::RangedAudioParameter*, float>>& changes)
    {
        const auto before = undoSet.values();
        for (auto& c : changes) if (c.first != nullptr) c.first->beginChangeGesture();
        for (auto& c : changes) if (c.first != nullptr) c.first->setValueNotifyingHost (c.first->convertTo0to1 (c.second));
        for (auto& c : changes) if (c.first != nullptr) c.first->endChangeGesture();

        const auto after = undoSet.values();
        if (after != before)
        {
            es.undoStack.push_back (before);
            if (es.undoStack.size() > 100) es.undoStack.erase (es.undoStack.begin());
            es.redoStack.clear();
            es.undoSnap = after;
        }
    }
}

#define SK_STANDALONE_ENTRY(ProcessorClass) \
    juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ProcessorClass(); }
