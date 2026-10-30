#include "SubBurrowProcessor.h"
#include "SubBurrowEditor.h"

SubBurrowAudioProcessorEditor::SubBurrowAudioProcessorEditor (SubBurrowAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    juce::setLookAndFeel (&lookAndFeel);

    addAndMakeVisible (header);

    auto setupKnob = [this] (juce::Slider& slider, const juce::String& name)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
        slider.setName (name);
        addAndMakeVisible (slider);
    };

    setupKnob (subWeightSlider, "Sub Weight");
    setupKnob (rumbleFreqSlider, "Rumble Freq");
    setupKnob (scratchDensitySlider, "Dirt Density");
    setupKnob (scratchMixSlider, "Scratch Mix");
    setupKnob (barkFormantSlider, "Chest Formant");
    setupKnob (barkSensSlider, "Bark Sens");
    setupKnob (grittinessSlider, "Grittiness");
    setupKnob (outputGainSlider, "Output Gain");

    auto& apvts = audioProcessor.getValueTreeState();

    subWeightAttach      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "subWeight", subWeightSlider);
    rumbleFreqAttach     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "rumbleFreq", rumbleFreqSlider);
    scratchDensityAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "scratchDensity", scratchDensitySlider);
    scratchMixAttach     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "scratchMix", scratchMixSlider);
    barkFormantAttach    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "barkFormant", barkFormantSlider);
    barkSensAttach       = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "barkSens", barkSensSlider);
    grittinessAttach     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "grittiness", grittinessSlider);
    outputGainAttach     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "outputGain", outputGainSlider);

    setSize (620, 360);
}

SubBurrowAudioProcessorEditor::~SubBurrowAudioProcessorEditor()
{
    juce::setLookAndFeel (nullptr);
}

void SubBurrowAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour::fromRGB (20, 18, 16));

    auto bounds = getLocalBounds().reduced (10);
    g.setColour (juce::Colour::fromRGB (35, 30, 26));
    g.fillRoundedRectangle (bounds.toFloat(), 8.0f);
    
    g.setColour (juce::Colour::fromRGB (160, 120, 60));
    g.drawRoundedRectangle (bounds.toFloat(), 8.0f, 1.5f);
}

void SubBurrowAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (15);

    header.setBounds (area.removeFromTop (50));
    area.removeFromTop (10);

    juce::Grid grid;
    grid.rowGap = juce::Grid::Px (12);
    grid.columnGap = juce::Grid::Px (12);

    using Track = juce::Grid::Track;
    using Fr = juce::Grid::Fr;

    grid.templateRows    = { Track (Fr (1)), Track (Fr (1)) };
    grid.templateColumns = { Track (Fr (1)), Track (Fr (1)), Track (Fr (1)), Track (Fr (1)) };

    grid.items = {
        juce::GridItem (subWeightSlider),
        juce::GridItem (rumbleFreqSlider),
        juce::GridItem (scratchDensitySlider),
        juce::GridItem (scratchMixSlider),
        juce::GridItem (barkFormantSlider),
        juce::GridItem (barkSensSlider),
        juce::GridItem (grittinessSlider),
        juce::GridItem (outputGainSlider)
    };

    grid.performLayout (area);
}
