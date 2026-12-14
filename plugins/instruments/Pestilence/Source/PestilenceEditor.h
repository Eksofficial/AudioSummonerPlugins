#pragma once

// Pestilence's window, on the house editor (sk::ui::Editor, the wide Hand: EditorSpec::frame 3) in the soft skin with its own
// bile-green accent, laid out like Beastiary, its closest relative.
//  - The plate: the swarm seen from above in the middle (every creature a dot, a full voice ringed, the mass a faint cloud),
//    the two kinds of creature on the left, the Behaviour list and the four actions on the right, Run, Hold and Silence under
//    the map. Drag the map: up and down for Distance, sideways for Spread.
//  - Page SWARM, the cards in the order the sound is made and flows: I the swarm (Count, Blend, Size, Seed), II the mood
//    (Agitation, Speed), III where they are (Distance, Spread, Height, Surface), IV the room (Room), V what leaves (Volume,
//    LFE Send, Headphones, the limiter; the speaker meters in its picture).
//  - Page EXPORT, the game export: the seamless loop, the Agitation ladder and the one-shot actions, each rendered in the
//    background and dragged out as a set of WAV files, and what the files are.

#include "PestilenceProcessor.h"
#include "PestilenceRender.h"
#include "SkRender.h"
#include "SkUI.h"
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

namespace pst::ui
{
    // The swarm from above: you in the middle facing up, every agent a dot (a full voice ringed), the mass a cloud.
    class SwarmMap : public sk::ui::MapBase, public juce::SettableTooltipClient
    {
    public:
        explicit SwarmMap (PestilenceProcessor& p);
        const Dsp::View& current() const { return view; }

        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;
        void mouseDoubleClick (const juce::MouseEvent& e) override;

        static constexpr float kCx = 432.0f, kCy = 98.0f, kRad = 80.0f;   // the circle, in plate coordinates

    private:
        void tick() override;

        PestilenceProcessor& typed;
        Dsp::View view {};
        float range = 6.0f;   // metres from the middle to the circle's edge, eased
    };

    //==========================================================================
    class PestilenceEditor : public sk::ui::Editor
    {
    public:
        explicit PestilenceEditor (PestilenceProcessor& p);
        ~PestilenceEditor() override;

        enum Group { gLoop = 0, gLadder, gActions, kGroups };

    private:
        void tick() override;
        void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
        void openSettings();
        void startRender (int group);
        std::vector<float> settingsNow() const;
        bool stale (int group) const;

        PestilenceProcessor& typed;
        SwarmMap map;
        juce::Component* gear = nullptr;
        sk::ui::TextButton* holdButton = nullptr;
        sk::ui::Row* lfeRow = nullptr;
        juce::Component* phonesRow = nullptr;
        juce::Component* outCard = nullptr;              // a control of card V: its page repaints the meters in the card's picture
        std::array<sk::ui::TextButton*, kGroups> renderButtons {};
        std::vector<juce::Component*> live;              // repainted every tick (the action pads, the chips, the limiter, the captions)

        // the exports: each group renders on its own thread; the progress and the settings it was made from
        struct Export
        {
            std::atomic<float> progress { 0.0f };
            std::vector<float> madeFrom;     // the settings of the newest finished or running render
            juce::StringArray written, kept; // folders of this window's renders; the kept ones stay on disk
        };
        std::array<Export, kGroups> ex;
        std::array<sk::render::Renderer, kGroups> renderers;   // declared after ex: stopped before it goes
    };
}
