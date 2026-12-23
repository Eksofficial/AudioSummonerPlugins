#pragma once

#include "MimicProcessor.h"
#include "SkCantrip.h"
#include "SkAffixItems.h"

class MimicEditor;

//==============================================================================
// The vault: the chest on the floor between two braziers. It trembles, bursts
// open in its rarity's colour and the item rises; or it's a mimic, and you
// click it until it gives up.
class Vault : public sk::cantrip::Scene
{
public:
    Vault (MimicProcessor& p, MimicEditor& e);

    enum class State { idle, shaking, open, mimic };
    void startShake (int rarity, float seconds, bool isMimic);
    void showItem (const sk::affix::Item& it);
    void startMimic();
    void mimicDefeated();
    void mimicLeaves();
    State state() const { return st; }
    int mimicHp = 0;

private:
    void update (float dt) override;
    void render (sk::cantrip::Pix& px) override;
    void sceneDown (juce::Point<float> p, const juce::MouseEvent& e) override;
    void sceneMove (juce::Point<float> p) override;
    void buildRoom();
    bool onChest (juce::Point<float> p) const { return p.x > 92 && p.x < 132 && p.y > 74 && p.y < 112; }
    const sk::cantrip::Sprite& iconFor (int chest, int seed) const;

    MimicProcessor& typed;
    MimicEditor& owner;
    mmc::Dsp::View view {};
    std::vector<uint32_t> room;
    State st = State::idle;
    float age = 0.0f, shakeLen = 1.0f, hitFlash = 0.0f, settleFlicker = 0.0f;
    int targetRarity = 0;
    bool pendingMimic = false;
    sk::affix::Item shown;
    std::vector<sk::cantrip::Sprite> icons;
    struct Coin { float x, y, vy; };
    std::vector<Coin> coins;
    juce::Random rnd;
};

//==============================================================================
// Your stash: kept items. Click one to stack it (its effect adds to what you
// wear), right-click for Wear / Solo / Throw away. "+" keeps what you wear.
class StashRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StashRow (MimicEditor& e) : owner (e) {}
    void mouseMove (const juce::MouseEvent& e) override;
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    static constexpr int kVisible = 6;
private:
    MimicEditor& owner;
    int dragFrom = -1, dragTo = -1;   // drag a stash item to reorder
    bool dragged = false;
    int slotAt (int x) const;
};

//==============================================================================
class MimicEditor : public sk::cantrip::Editor
{
public:
    explicit MimicEditor (MimicProcessor& p);
    ~MimicEditor() override;

    sk::affix::Item current() const;
    void wear (const sk::affix::Item& it);
    std::vector<sk::affix::Item> stash;
    std::vector<bool> stacked;   // per stash item: its effect adds to what you wear
    int solo = -2;               // -2 none, -1 the worn item alone, 0.. one stash item alone
    void saveStash();
    void readStash();
    juce::String stashText() const { return proc.state->state.getProperty ("stash", "").toString() + "|" + proc.state->state.getProperty ("stashOn", "").toString(); }
    juce::String lastStash;      // what this window last wrote or read
    void applyStack();           // the stack (and solo) into the parameters
    void toggleStack (int i);
    void setSolo (int i);
    void removeFromStash (int i);
    void moveStash (int from, int to);
    void keepCurrent();
    void revealNow();
    void hitMimic();
    void resetAll();
    MimicProcessor& typed;

private:
    void open();
    void tick() override;
    void footer (juce::String& left, juce::String& right) override;
    int pity() const;
    void setPity (int v);
    int found() const;
    void markFound (const sk::affix::Item& it);

    Vault vault;
    StashRow stashRow { *this };
    struct Pity : public juce::Component
    {
        MimicEditor* ed = nullptr;
        void paint (juce::Graphics& g) override;
    } pityLabel;
    juce::Random rnd;
    sk::affix::Item pending;
    bool havePending = false, pendingMimic = false;
    float mimicTimer = 0.0f;
};
