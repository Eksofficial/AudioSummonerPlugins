#pragma once
// ==============================================================================
// Cabal Event Designer Header
// Part of Audio Summoner Cabal (JUCE Synthesizer)
// Follows Audio Summoner Rite 2 Look & Feel and CabalColours tokens.
// ==============================================================================

#include "CabalEditor.h"
#include "CabalLook.h"
#include "CabalView.h"

namespace cnc::ui {
    std::unique_ptr<Page> makeEvent (Host& h);
}

namespace cnc {

class PageEvent : public juce::Component, public juce::DragAndDropContainer
{
public:
    PageEvent (CabalProcessor& proc, CabalView& view);
    ~PageEvent() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

    // Trigger preview of the event
    void triggerAudition();

    // Export current take as WAV to DAW
    void startWavDrag();

private:
    // 1. Making Category Bar
    struct MakingBar : public juce::Component {
        juce::StringArray categories = { "IMPACT", "WHOOSH", "RISER", "CREATURE", 
                                         "DRONE", "TEXTURE", "INTERFACE", "MAGIC" };
        int activeCategory = 1; // Default to Whoosh
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
    } makingBar;

    // 2. Central Volumetric Event Canopy
    struct EventCanopy : public juce::Component {
        float hitPositionNorm = 0.45f; // Draggable hit point (0.0 to 1.0)
        float eventLengthSeconds = 2.40f;
        bool isDraggingHit = false;

        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;
    } eventCanopy;

    // 3. The 5 Dedicated Role Strips
    struct RoleStrip : public juce::Component {
        int roleIndex = 0;
        int targetVoiceLayer = 0; // Maps to underlying cnc::Voice layer 0..7
        juce::String roleName;    // Transient, Body, Texture, Sub, Tail
        juce::Colour slotColor;
        bool isMuted = false;
        bool isSolo = false;
        float gainDb = 0.0f;

        void paint (juce::Graphics& g) override;
        void resized() override;
    } roleStrips[5];

    // 4. Macro Engraved Dials (Rite 2 Dials)
    struct MacroDial : public juce::Component {
        juce::String name;
        juce::String subtitle;
        float value = 0.5f;
        void paint (juce::Graphics& g) override;
    };
    MacroDial macroWeight;   // Sub saturation & parallel compression
    MacroDial macroImpact;   // Transient snap & soft-clip drive
    MacroDial macroDarkness; // High-shelf filter damp & drive
    MacroDial macroRoom;     // 6 early reflections
    MacroDial macroWidth;    // Side decorrelation (Mono-safe Sub)
    MacroDial macroDecay;    // Master envelope scaler

    // 5. Variations & Delivery Strip
    struct DeliveryStrip : public juce::Component {
        int activeTake = 2; // Take 3 of 8
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
    } deliveryStrip;

    CabalProcessor& processor;
    CabalView& viewSnapshot;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PageEvent)
};

} // namespace cnc
