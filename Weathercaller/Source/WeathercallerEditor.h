#pragma once

#include "WeathercallerProcessor.h"
#include "SkUI.h"

//==============================================================================
// The sky map: you in your shelter, wind streaming in from the gust
// direction (drag to turn it), rain splashing, and the storm cloud where its
// distance and bearing put it (drag it). A strike flashes, and the thunder's
// wave travels toward you with a countdown.
class WeatherMap : public sk::ui::MapBase
{
public:
    explicit WeatherMap (WeathercallerProcessor& p);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    struct Streak { float x = 0, y = 0, life = 0, len = 0; };

    void tick() override;
    juce::Point<float> centre() const;
    float maxR() const;
    juce::Point<float> stormPos (float bearing, float km) const;
    void drawShelter (juce::Graphics& g, int shelter);
    void drawCloud (juce::Graphics& g, juce::Point<float> p, float scale);
    void handleDrag (juce::Point<float> p);

    WeathercallerProcessor& typed;
    wth::Dsp::View view {};
    bool haveView = false, draggingStorm = false;
    std::array<Streak, 140> streaks {};
    juce::Random rng { 1234 };
};

//==============================================================================
class WeathercallerEditor : public sk::ui::Editor
{
public:
    explicit WeathercallerEditor (WeathercallerProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    WeatherMap map;
};
