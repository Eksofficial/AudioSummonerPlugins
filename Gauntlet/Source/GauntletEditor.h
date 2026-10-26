#pragma once

#include "GauntletProcessor.h"
#include "SkUI.h"
#include "GauntletGames.h"

//==============================================================================
// Is the secret rite unlocked on this computer?
namespace gnt
{
    inline juce::PropertiesFile& gauntletSettings()
    {
        static juce::PropertiesFile f (grimoire::settingsOptions());
        return f;
    }
    inline bool runeUnlocked() { return gauntletSettings().getIntValue ("gauntletRune", 0) == 1; }
    inline void unlockRune() { gauntletSettings().setValue ("gauntletRune", 1); gauntletSettings().saveIfNeeded(); }
    inline juce::String gameName (int gm) { return gm == gameRune ? juce::String (runeUnlocked() ? "Hungering Rune" : "???") : juce::String (kGames[gm]); }
}

//==============================================================================
// The ritual in the focused slot, big and playable.
class GauntletMap : public sk::ui::MapBase
{
public:
    explicit GauntletMap (GauntletProcessor& p);
    ~GauntletMap() override;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    bool keyPressed (const juce::KeyPress& k) override;

    int focusedSlot() const { return focus; }
    int focusedGame() const;
    void setFocus (int slot);
    juce::String scoreLine() const;
    void runeWakes() { if (auto* g = game()) g->whisper ("It wakes."); }
    gk::Game* currentGame() const { return game(); }
    std::function<void (int game)> onGameShown;   // the editor shows that game's settings

    static constexpr float fieldX = 10.0f, fieldY = 40.0f;

private:
    void tick() override;
    gk::Game* game() const;
    gk::P toField (juce::Point<float> p) const { return { p.x - fieldX, p.y - fieldY }; }

    GauntletProcessor& typed;
    gnt::Dsp::View view {};
    bool haveView = false;
    gk::Host host;
    std::unique_ptr<gk::WispCircle> wisp;
    std::unique_ptr<gk::DrownedWell> well;
    std::unique_ptr<gk::Brazier> brazier;
    std::unique_ptr<gk::BoneCasting> bones;
    std::unique_ptr<gk::HungeringRune> rune;
    int focus = 0, lastGame = -1;
    double lastMs = 0.0;
    float hintAlpha = 1.0f;
    juce::String hintShown;
};

//==============================================================================
// The chain: four cartridges, in to out. Click one to play it; click its
// arrow to put a different game in that slot.
class GauntletTray : public juce::Component, private juce::Timer
{
public:
    GauntletTray (GauntletProcessor& p, GauntletMap& m);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

private:
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> slotBox (int s) const;
    juce::Rectangle<float> arrowBox (int s) const;
    void pickGame (int slot);

    GauntletProcessor& proc;
    GauntletMap& map;
    int hover = -1;
    float time = 0.0f;
};

//==============================================================================
class GauntletEditor : public sk::ui::Editor
{
public:
    explicit GauntletEditor (GauntletProcessor& p);

private:
    // click the seal six times quickly...
    struct Seal : public juce::Component
    {
        std::function<void()> onClick;
        void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
    };
    void tick() override;
    void showRuneSettings (bool show);
    Seal seal;
    std::vector<double> sealClicks;
    std::vector<juce::Component*> runeRows;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    GauntletProcessor& typed;
    GauntletMap map;
    GauntletTray tray;
};
