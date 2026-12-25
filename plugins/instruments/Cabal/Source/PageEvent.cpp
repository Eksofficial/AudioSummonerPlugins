// ==============================================================================
// Cabal Event Designer Implementation
// Part of Audio Summoner Cabal (JUCE Synthesizer)
// Follows Audio Summoner Rite 2 Look & Feel and CabalColours tokens.
// ==============================================================================

#include "PageEvent.h"
#include "CabalColours.h"

namespace cnc::ui {
    std::unique_ptr<Page> makeEvent (Host& h)
    {
        auto u = std::make_unique<Page> (h);
        u->addAndMakeVisible (std::make_unique<PageEvent> (h.p, h.v).release());
        return u;
    }
}

namespace cnc {

PageEvent::PageEvent (CabalProcessor& proc, CabalView& view)
    : processor (proc), viewSnapshot (view)
{
    addAndMakeVisible (makingBar);
    addAndMakeVisible (eventCanopy);

    // Initialise 5 role strips
    const juce::String names[5] = { "TRANSIENT", "BODY", "TEXTURE", "SUB", "TAIL" };
    const juce::Colour cols[5] = {
        juce::Colour (kDark.slot[0]), // #f0a9c4
        juce::Colour (kDark.slot[1]), // #5e8ab8
        juce::Colour (kDark.slot[2]), // #b7ac6c
        juce::Colour (kDark.slot[3]), // #b98be0
        juce::Colour (kDark.slot[4])  // #8ad6bc
    };

    for (int i = 0; i < 5; ++i)
    {
        roleStrips[i].roleIndex = i;
        roleStrips[i].targetVoiceLayer = i;
        roleStrips[i].roleName = names[i];
        roleStrips[i].slotColor = cols[i];
        addAndMakeVisible (roleStrips[i]);
    }

    // Initialise Macro Dials
    macroWeight.name = "WEIGHT";   macroWeight.subtitle = "Sub Sat & Comp";
    macroImpact.name = "IMPACT";   macroImpact.subtitle = "Snap & Clip";
    macroDarkness.name = "DARKNESS"; macroDarkness.subtitle = "Damping & Tilt";
    macroRoom.name = "ROOM";       macroRoom.subtitle = "6 Reflections";
    macroWidth.name = "WIDTH";     macroWidth.subtitle = "Side Spread";
    macroDecay.name = "DECAY";     macroDecay.subtitle = "Time Scaler";

    addAndMakeVisible (macroWeight);
    addAndMakeVisible (macroImpact);
    addAndMakeVisible (macroDarkness);
    addAndMakeVisible (macroRoom);
    addAndMakeVisible (macroWidth);
    addAndMakeVisible (macroDecay);

    addAndMakeVisible (deliveryStrip);
}

PageEvent::~PageEvent() = default;

void PageEvent::paint (juce::Graphics& g)
{
    // Background: dark obsidian slate
    g.fillAll (juce::Colour (kDark.bg));

    // Subtle header separator hairline
    g.setColour (juce::Colour (kDark.panelLine));
    g.drawHorizontalLine (48, 0.0f, (float) getWidth());
}

void PageEvent::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (48); // Header height

    // 1. Making Bar: height 32px
    makingBar.setBounds (area.removeFromTop (34).reduced (16, 2));

    // 2. Volumetric Event Canopy: height 260px
    eventCanopy.setBounds (area.removeFromTop (260).reduced (16, 4));

    // 3. Five Role Strips: height 210px
    auto stripArea = area.removeFromTop (210).reduced (16, 4);
    int stripWidth = (stripArea.getWidth() - 32) / 5;
    for (int i = 0; i < 5; ++i)
    {
        roleStrips[i].setBounds (stripArea.removeFromLeft (stripWidth));
        stripArea.removeFromLeft (8); // gap
    }

    // 4. Macro Strip: height 110px
    auto macroArea = area.removeFromTop (110).reduced (16, 4);
    int dialWidth = macroArea.getWidth() / 6;
    macroWeight.setBounds (macroArea.removeFromLeft (dialWidth));
    macroImpact.setBounds (macroArea.removeFromLeft (dialWidth));
    macroDarkness.setBounds (macroArea.removeFromLeft (dialWidth));
    macroRoom.setBounds (macroArea.removeFromLeft (dialWidth));
    macroWidth.setBounds (macroArea.removeFromLeft (dialWidth));
    macroDecay.setBounds (macroArea);

    // 5. Delivery Strip: remaining bottom height
    deliveryStrip.setBounds (area.reduced (16, 4));
}

void PageEvent::triggerAudition()
{
    // Trigger gesture / audition note
}

void PageEvent::startWavDrag()
{
    // Initiate JUCE drag-and-drop export
}

// -----------------------------------------------------------------------------
// Component Implementations
// -----------------------------------------------------------------------------

void PageEvent::MakingBar::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (kDark.inset));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);

    int btnW = getWidth() / categories.size();
    for (int i = 0; i < categories.size(); ++i)
    {
        auto r = juce::Rectangle<int> (i * btnW, 0, btnW, getHeight()).toFloat();
        bool active = (i == activeCategory);

        if (active)
        {
            g.setColour (juce::Colour (kDark.accent).withAlpha (0.25f));
            g.fillRoundedRectangle (r.reduced (2.0f), 2.0f);
            g.setColour (juce::Colour (kDark.accent));
            g.drawRoundedRectangle (r.reduced (2.0f), 2.0f, 1.0f);
        }

        g.setColour (active ? juce::Colour (kDark.accentText) : juce::Colour (kDark.muted));
        g.setFont (10.0f);
        g.drawText (categories[i], r, juce::Justification::centred, false);
    }
}

void PageEvent::MakingBar::mouseDown (const juce::MouseEvent& e)
{
    int btnW = getWidth() / categories.size();
    activeCategory = juce::jlimit (0, categories.size() - 1, e.x / btnW);
    repaint();
}

void PageEvent::EventCanopy::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colour (kDark.inset));
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (juce::Colour (kDark.line));
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    // Draw time grid
    g.setColour (juce::Colour (kDark.line).withAlpha (0.5f));
    for (int i = 1; i <= 4; ++i)
    {
        float gx = bounds.getX() + (bounds.getWidth() * (i / 5.0f));
        g.drawVerticalLine ((int) gx, bounds.getY() + 10.0f, bounds.getBottom() - 10.0f);
    }

    // Draggable Hit Marker
    float hitX = bounds.getX() + (bounds.getWidth() * hitPositionNorm);
    g.setColour (juce::Colour (kDark.accent));
    g.drawVerticalLine ((int) hitX, bounds.getY() + 4.0f, bounds.getBottom() - 4.0f);

    // Diamond handle at top
    juce::Path diamond;
    diamond.addTriangle (hitX - 5.0f, bounds.getY() + 4.0f,
                         hitX + 5.0f, bounds.getY() + 4.0f,
                         hitX, bounds.getY() + 12.0f);
    g.fillPath (diamond);

    // Hit readout
    g.setFont (9.0f);
    g.setColour (juce::Colour (kDark.text));
    g.drawText (juce::String::formatted ("HIT %.2fs", hitPositionNorm * eventLengthSeconds),
                (int) hitX - 30, (int) bounds.getY() + 14, 60, 12,
                juce::Justification::centred);
}

void PageEvent::EventCanopy::mouseDown (const juce::MouseEvent& e)
{
    if (std::abs (e.x - (getX() + getWidth() * hitPositionNorm)) < 20)
        isDraggingHit = true;
}

void PageEvent::EventCanopy::mouseDrag (const juce::MouseEvent& e)
{
    if (isDraggingHit)
    {
        hitPositionNorm = juce::jlimit (0.05f, 0.95f, (float) e.x / (float) getWidth());
        repaint();
    }
}

void PageEvent::EventCanopy::mouseUp (const juce::MouseEvent&)
{
    isDraggingHit = false;
}

void PageEvent::RoleStrip::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colour (kDark.panel));
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (juce::Colour (kDark.panelLine));
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    // Top role color accent
    g.setColour (slotColor);
    g.fillRect (bounds.getX(), bounds.getY(), bounds.getWidth(), 3.0f);

    // Role Name
    g.setFont (10.0f);
    g.setColour (slotColor);
    g.drawText (roleName, bounds.reduced (6.0f, 8.0f), juce::Justification::topLeft);
}

void PageEvent::RoleStrip::resized() {}

void PageEvent::MacroDial::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    auto center = bounds.getCentre();

    // Recessed Dial Well
    float radius = 24.0f;
    g.setColour (juce::Colour (kDark.inset));
    g.fillEllipse (center.x - radius, center.y - radius - 10.0f, radius * 2.0f, radius * 2.0f);

    // Active Arc
    g.setColour (juce::Colour (kDark.gold));
    g.drawEllipse (center.x - radius, center.y - radius - 10.0f, radius * 2.0f, radius * 2.0f, 1.5f);

    // Macro Label
    g.setFont (10.0f);
    g.setColour (juce::Colour (kDark.text));
    g.drawText (name, bounds.removeFromBottom (26), juce::Justification::centredTop);
}

void PageEvent::DeliveryStrip::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colour (kDark.panel));
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (juce::Colour (kDark.panelLine));
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    // Delivery Instructions
    g.setFont (10.0f);
    g.setColour (juce::Colour (kDark.accent));
    g.drawText ("DRAG SOUND OUT -> DAW [24-BIT / HIT MARKED]", bounds.reduced (12.0f), juce::Justification::centredRight);
}

void PageEvent::DeliveryStrip::mouseDown (const juce::MouseEvent&) {}
void PageEvent::DeliveryStrip::mouseDrag (const juce::MouseEvent&) {}

} // namespace cnc
