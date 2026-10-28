#include "DescentEditor.h"

using namespace dsc;
using namespace dsc::game;

namespace
{
    void descentPalette()
    {
        // Classic: soot, old blood, tarnished gilt
        skc::classic() = { juce::Colour (0xff0e0b0b), juce::Colour (0xff171213), juce::Colour (0xff120d0e), juce::Colour (0xff3a2a2a),
                           juce::Colour (0xff4e3434), juce::Colour (0xffeadcd0), juce::Colour (0xff9a8580), juce::Colour (0xffc8a15a),
                           juce::Colour (0xffd8c8a8), juce::Colour (0xffc0503f), juce::Colour (0xff2e1a1c), juce::Colour (0xfffff1d8),
                           juce::Colour (0xffe0443a), juce::Colour (0xff171213), juce::Colour (0xff4a2224) };
        // Grimoire: blood
        skc::grimoireAccent() = { juce::Colour (0xffc0392b), juce::Colour (0xffe86a5a), juce::Colour (0xffd8c8a8), juce::Colour (0xff2a0c0c) };
    }

    juce::Colour familyColour (int fam)
    {
        const juce::uint32 c[kNumFamilies] = { 0xff6a5a5a, 0xffe0663a, 0xffa070e0, 0xff3fbfb0, 0xff5a8ae0, 0xffe05aa0, 0xff6ac060, 0xffd8b040, 0xfff2ecc8 };
        return juce::Colour (c[juce::jlimit (0, kNumFamilies - 1, fam)]);
    }
    juce::Colour rarityColour (int r)
    {
        const juce::uint32 c[4] = { 0xffb8b0a0, 0xff4a8cff, 0xffb45aff, 0xffff9a2a };
        return juce::Colour (c[juce::jlimit (0, 3, r)]);
    }
    juce::String roman (int n) { static const char* r[4] = { "", "I", "II", "III" }; return r[juce::jlimit (0, 3, n)]; }

    juce::String statLine (int module)
    {
        switch (familyOf (module))
        {
            case famDrive: return "+4 power";
            case famTime: return "+2 power, +3 tempo";
            case famMotion: return "+1 power, +2 tempo, +1 ward";
            case famSpace: return "+4 ward";
            case famPitch: return "+3 power, +1 clarity";
            case famFilter: return "+3 clarity, +1 ward";
            case famDynamics: return "+1 power, +2 ward, +1 clarity";
            case famCurse: return "a curse in your chain";
            default: return {};
        }
    }

    //==========================================================================
    // The figures
    void drawCultist (juce::Graphics& g, juce::Point<float> c, float s, float t, float frenzy)
    {
        const float bob = std::sin (t * 2.2f) * 2.0f * s;
        // candle glow
        g.setColour (juce::Colour (0xffffa040).withAlpha (0.10f + 0.04f * std::sin (t * 7.0f)));
        g.fillEllipse (c.x + 18.0f * s - 40.0f * s, c.y - 30.0f * s - 40.0f * s, 80.0f * s, 80.0f * s);
        if (frenzy > 0.0f)
        {
            g.setColour (juce::Colour (0xffe0443a).withAlpha (0.25f * frenzy));
            g.fillEllipse (c.x - 50.0f * s, c.y - 90.0f * s, 100.0f * s, 120.0f * s);
        }
        // shadow
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (c.x - 26.0f * s, c.y + 26.0f * s, 52.0f * s, 8.0f * s);
        // the robe
        juce::Path robe;
        robe.startNewSubPath (c.x - 24.0f * s, c.y + 30.0f * s);
        robe.quadraticTo (c.x - 20.0f * s, c.y - 20.0f * s + bob, c.x - 12.0f * s, c.y - 44.0f * s + bob);
        robe.lineTo (c.x + 12.0f * s, c.y - 44.0f * s + bob);
        robe.quadraticTo (c.x + 20.0f * s, c.y - 20.0f * s + bob, c.x + 24.0f * s, c.y + 30.0f * s);
        robe.closeSubPath();
        g.setColour (juce::Colour (0xff5a1418));
        g.fillPath (robe);
        g.setColour (juce::Colour (0xff3a0a0e));
        g.strokePath (robe, juce::PathStrokeType (1.5f * s));
        // a sigil on the chest
        g.setColour (skc::brass.withAlpha (0.8f));
        juce::Path sig;
        sig.addStar ({ c.x, c.y - 8.0f * s + bob }, 5, 3.0f * s, 7.0f * s, 0.0f);
        g.strokePath (sig, juce::PathStrokeType (1.0f * s));
        // the hood
        juce::Path hood;
        hood.startNewSubPath (c.x - 15.0f * s, c.y - 40.0f * s + bob);
        hood.quadraticTo (c.x - 16.0f * s, c.y - 66.0f * s + bob, c.x, c.y - 74.0f * s + bob);
        hood.quadraticTo (c.x + 16.0f * s, c.y - 66.0f * s + bob, c.x + 15.0f * s, c.y - 40.0f * s + bob);
        hood.closeSubPath();
        g.setColour (juce::Colour (0xff6e1a20));
        g.fillPath (hood);
        g.setColour (juce::Colour (0xff120606));
        g.fillEllipse (c.x - 9.0f * s, c.y - 62.0f * s + bob, 18.0f * s, 18.0f * s);
        // eyes
        g.setColour (juce::Colour (0xffff5a3a).withAlpha (0.8f + 0.2f * std::sin (t * 3.0f)));
        g.fillEllipse (c.x - 6.0f * s, c.y - 56.0f * s + bob, 4.0f * s, 3.0f * s);
        g.fillEllipse (c.x + 2.0f * s, c.y - 56.0f * s + bob, 4.0f * s, 3.0f * s);
        // the ritual dagger in one hand, a candle in the other
        g.setColour (juce::Colour (0xffd8d0c0));
        g.drawLine (c.x - 26.0f * s, c.y - 10.0f * s + bob, c.x - 34.0f * s, c.y - 30.0f * s + bob, 2.0f * s);
        g.setColour (juce::Colour (0xffe8dcc0));
        g.fillRect (c.x + 20.0f * s, c.y - 26.0f * s + bob, 4.0f * s, 12.0f * s);
        g.setColour (juce::Colour (0xffffb040).withAlpha (0.9f));
        g.fillEllipse (c.x + 19.5f * s, c.y - 33.0f * s + bob + std::sin (t * 9.0f) * 0.6f * s, 5.0f * s, 7.0f * s);
    }

    void drawEnemy (juce::Graphics& g, int id, juce::Point<float> c, float s, float t, float hurt)
    {
        const auto& e = kEnemies[juce::jlimit (0, kNumEnemies - 1, id)];
        const float shake = hurt > 0.0f ? std::sin (t * 60.0f) * 3.0f * hurt : 0.0f;
        c.x += shake;
        const float bob = std::sin (t * 1.7f + 1.0f) * 2.0f * s;
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (c.x - 30.0f * s, c.y + 28.0f * s, 60.0f * s, 9.0f * s);
        auto tint = [hurt] (juce::Colour col) { return hurt > 0.0f ? col.interpolatedWith (juce::Colours::white, 0.6f * hurt) : col; };

        if (e.tier == 2)   // a boss: a dark aura
        {
            g.setColour (juce::Colour (0xffe0443a).withAlpha (0.12f + 0.05f * std::sin (t * 2.0f)));
            g.fillEllipse (c.x - 60.0f * s, c.y - 100.0f * s, 120.0f * s, 140.0f * s);
        }
        switch (e.kind)
        {
            case kGoblin:
            {
                const auto skin = tint (juce::Colour (0xff5aa040));
                g.setColour (tint (juce::Colour (0xff6a4a2a)));
                g.fillRoundedRectangle (c.x - 16.0f * s, c.y - 20.0f * s + bob, 32.0f * s, 48.0f * s, 6.0f * s);
                juce::Path ears;
                ears.addTriangle (c.x - 16.0f * s, c.y - 46.0f * s + bob, c.x - 40.0f * s, c.y - 58.0f * s + bob, c.x - 14.0f * s, c.y - 36.0f * s + bob);
                ears.addTriangle (c.x + 16.0f * s, c.y - 46.0f * s + bob, c.x + 40.0f * s, c.y - 58.0f * s + bob, c.x + 14.0f * s, c.y - 36.0f * s + bob);
                g.setColour (skin); g.fillPath (ears);
                g.fillEllipse (c.x - 18.0f * s, c.y - 60.0f * s + bob, 36.0f * s, 38.0f * s);
                g.setColour (juce::Colour (0xffffe040));
                g.fillEllipse (c.x - 10.0f * s, c.y - 48.0f * s + bob, 7.0f * s, 6.0f * s);
                g.fillEllipse (c.x + 3.0f * s, c.y - 48.0f * s + bob, 7.0f * s, 6.0f * s);
                g.setColour (juce::Colour (0xff2a1408));
                g.drawLine (c.x - 8.0f * s, c.y - 32.0f * s + bob, c.x + 8.0f * s, c.y - 32.0f * s + bob, 2.0f * s);
                g.setColour (juce::Colour (0xffd8d0c0));
                g.drawLine (c.x + 18.0f * s, c.y - 6.0f * s + bob, c.x + 30.0f * s, c.y - 24.0f * s + bob, 2.5f * s);
                if (e.tier == 2)   // the Goblin King's crown
                {
                    juce::Path cr;
                    cr.startNewSubPath (c.x - 14.0f * s, c.y - 58.0f * s + bob);
                    cr.lineTo (c.x - 14.0f * s, c.y - 72.0f * s + bob); cr.lineTo (c.x - 7.0f * s, c.y - 64.0f * s + bob);
                    cr.lineTo (c.x, c.y - 76.0f * s + bob); cr.lineTo (c.x + 7.0f * s, c.y - 64.0f * s + bob);
                    cr.lineTo (c.x + 14.0f * s, c.y - 72.0f * s + bob); cr.lineTo (c.x + 14.0f * s, c.y - 58.0f * s + bob); cr.closeSubPath();
                    g.setColour (juce::Colour (0xffe8c040)); g.fillPath (cr);
                }
                break;
            }
            case kSkeleton:
            {
                const auto bone = tint (juce::Colour (0xffe8e0cc));
                g.setColour (bone);
                for (int k = 0; k < 4; ++k) g.fillRoundedRectangle (c.x - 14.0f * s, c.y - 14.0f * s + (float) k * 9.0f * s + bob, 28.0f * s, 3.5f * s, 1.5f * s);
                g.fillRect (c.x - 1.5f * s, c.y - 20.0f * s + bob, 3.0f * s, 44.0f * s);
                g.drawLine (c.x - 6.0f * s, c.y + 24.0f * s, c.x - 10.0f * s, c.y + 30.0f * s, 3.0f * s);
                g.drawLine (c.x + 6.0f * s, c.y + 24.0f * s, c.x + 10.0f * s, c.y + 30.0f * s, 3.0f * s);
                g.fillEllipse (c.x - 16.0f * s, c.y - 56.0f * s + bob, 32.0f * s, 30.0f * s);
                g.fillRoundedRectangle (c.x - 10.0f * s, c.y - 30.0f * s + bob, 20.0f * s, 9.0f * s, 2.0f * s);
                g.setColour (juce::Colour (0xff120a0a));
                g.fillEllipse (c.x - 10.0f * s, c.y - 46.0f * s + bob, 8.0f * s, 9.0f * s);
                g.fillEllipse (c.x + 2.0f * s, c.y - 46.0f * s + bob, 8.0f * s, 9.0f * s);
                g.setColour (juce::Colour (0xff6ad0ff).withAlpha (0.8f));
                g.fillEllipse (c.x - 8.0f * s, c.y - 43.0f * s + bob, 3.0f * s, 3.0f * s);
                g.fillEllipse (c.x + 4.0f * s, c.y - 43.0f * s + bob, 3.0f * s, 3.0f * s);
                g.setColour (bone.darker (0.3f));
                if (e.special == spArmored) { g.fillRoundedRectangle (c.x - 18.0f * s, c.y - 18.0f * s + bob, 36.0f * s, 30.0f * s, 4.0f * s); }
                g.setColour (tint (juce::Colour (0xff9a8a6a)));
                g.drawLine (c.x + 18.0f * s, c.y + 10.0f * s + bob, c.x + 30.0f * s, c.y - 30.0f * s + bob, 2.5f * s);
                break;
            }
            case kBeast:
            {
                const auto fur = tint (juce::Colour (0xff6a5a4a));
                g.setColour (fur);
                g.fillEllipse (c.x - 30.0f * s, c.y - 30.0f * s + bob, 60.0f * s, 58.0f * s);
                g.fillEllipse (c.x - 20.0f * s, c.y - 52.0f * s + bob, 40.0f * s, 32.0f * s);
                g.setColour (juce::Colour (0xffff4a3a));
                g.fillEllipse (c.x - 12.0f * s, c.y - 42.0f * s + bob, 7.0f * s, 6.0f * s);
                g.fillEllipse (c.x + 5.0f * s, c.y - 42.0f * s + bob, 7.0f * s, 6.0f * s);
                g.setColour (juce::Colour (0xfff0e8d0));
                for (int k = 0; k < 4; ++k)
                {
                    juce::Path tooth;
                    const float x = c.x - 10.0f * s + (float) k * 6.0f * s;
                    tooth.addTriangle (x, c.y - 30.0f * s + bob, x + 5.0f * s, c.y - 30.0f * s + bob, x + 2.5f * s, c.y - 22.0f * s + bob);
                    g.fillPath (tooth);
                }
                break;
            }
            default:   // a hero: armour, a shield with the sun, a raised sword, a halo
            {
                const auto steel = tint (juce::Colour (0xffb8c0c8));
                g.setColour (juce::Colour (0xfff0d878).withAlpha (0.85f));
                g.drawEllipse (c.x - 14.0f * s, c.y - 80.0f * s + bob, 28.0f * s, 8.0f * s, 2.0f * s);
                g.setColour (tint (juce::Colour (0xff3a5a9a)));
                juce::Path cape;
                cape.addTriangle (c.x - 20.0f * s, c.y - 30.0f * s + bob, c.x + 20.0f * s, c.y - 30.0f * s + bob, c.x, c.y + 30.0f * s);
                g.fillPath (cape);
                g.setColour (steel);
                g.fillRoundedRectangle (c.x - 16.0f * s, c.y - 32.0f * s + bob, 32.0f * s, 46.0f * s, 5.0f * s);
                g.fillRect (c.x - 12.0f * s, c.y + 14.0f * s, 8.0f * s, 16.0f * s);
                g.fillRect (c.x + 4.0f * s, c.y + 14.0f * s, 8.0f * s, 16.0f * s);
                g.fillRoundedRectangle (c.x - 13.0f * s, c.y - 64.0f * s + bob, 26.0f * s, 30.0f * s, 8.0f * s);
                g.setColour (juce::Colour (0xff1a1a24));
                g.fillRect (c.x - 9.0f * s, c.y - 52.0f * s + bob, 18.0f * s, 3.5f * s);
                // shield
                g.setColour (tint (juce::Colour (0xffe8e0d0)));
                juce::Path sh;
                sh.startNewSubPath (c.x - 34.0f * s, c.y - 26.0f * s + bob);
                sh.lineTo (c.x - 14.0f * s, c.y - 26.0f * s + bob);
                sh.quadraticTo (c.x - 14.0f * s, c.y + 4.0f * s + bob, c.x - 24.0f * s, c.y + 12.0f * s + bob);
                sh.quadraticTo (c.x - 34.0f * s, c.y + 4.0f * s + bob, c.x - 34.0f * s, c.y - 26.0f * s + bob);
                g.fillPath (sh);
                g.setColour (juce::Colour (0xffe0b030));
                g.fillEllipse (c.x - 28.0f * s, c.y - 16.0f * s + bob, 8.0f * s, 8.0f * s);
                // sword raised
                g.setColour (juce::Colour (0xffe8f0ff));
                g.drawLine (c.x + 20.0f * s, c.y - 10.0f * s + bob, c.x + 30.0f * s, c.y - 62.0f * s + bob, 3.0f * s);
                g.setColour (juce::Colour (0xffc8a040));
                g.drawLine (c.x + 14.0f * s, c.y - 16.0f * s + bob, c.x + 27.0f * s, c.y - 13.0f * s + bob, 3.0f * s);
                if (e.tier == 2)   // the Chosen One / the Inquisitor glow with holy light
                {
                    g.setColour (juce::Colour (0xfffff0b0).withAlpha (0.15f + 0.08f * std::sin (t * 3.0f)));
                    g.fillEllipse (c.x - 46.0f * s, c.y - 96.0f * s + bob, 92.0f * s, 60.0f * s);
                }
                break;
            }
        }
    }

    // Map icons
    void roomIcon (juce::Graphics& g, int type, juce::Point<float> c, float r, juce::Colour col)
    {
        g.setColour (col);
        switch (type)
        {
            case roomFight:
                g.drawLine (c.x - r * 0.5f, c.y - r * 0.5f, c.x + r * 0.5f, c.y + r * 0.5f, 1.8f);
                g.drawLine (c.x + r * 0.5f, c.y - r * 0.5f, c.x - r * 0.5f, c.y + r * 0.5f, 1.8f);
                break;
            case roomElite:
                g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.55f, r * 0.9f, r * 0.8f);
                g.fillRect (c.x - r * 0.25f, c.y + r * 0.15f, r * 0.5f, r * 0.3f);
                g.setColour (skc::mapBg);
                g.fillEllipse (c.x - r * 0.3f, c.y - r * 0.3f, r * 0.22f, r * 0.22f);
                g.fillEllipse (c.x + r * 0.08f, c.y - r * 0.3f, r * 0.22f, r * 0.22f);
                break;
            case roomEvent:
                g.setFont (skc::sans (r * 1.3f, true));
                g.drawText ("?", juce::Rectangle<float> (c.x - r, c.y - r, 2.0f * r, 2.0f * r), juce::Justification::centred, false);
                break;
            case roomMarket:
                g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.3f, r * 0.9f, r * 0.8f);
                g.fillRect (c.x - r * 0.15f, c.y - r * 0.55f, r * 0.3f, r * 0.3f);
                break;
            case roomAltar:
            {
                g.fillRect (c.x - r * 0.5f, c.y + r * 0.1f, r, r * 0.35f);
                juce::Path f;
                f.startNewSubPath (c.x, c.y - r * 0.6f);
                f.quadraticTo (c.x + r * 0.35f, c.y - r * 0.1f, c.x, c.y + r * 0.05f);
                f.quadraticTo (c.x - r * 0.35f, c.y - r * 0.1f, c.x, c.y - r * 0.6f);
                g.fillPath (f);
                break;
            }
            default:   // the boss
            {
                juce::Path cr;
                cr.startNewSubPath (c.x - r * 0.6f, c.y + r * 0.35f);
                cr.lineTo (c.x - r * 0.6f, c.y - r * 0.35f); cr.lineTo (c.x - r * 0.3f, c.y); cr.lineTo (c.x, c.y - r * 0.55f);
                cr.lineTo (c.x + r * 0.3f, c.y); cr.lineTo (c.x + r * 0.6f, c.y - r * 0.35f); cr.lineTo (c.x + r * 0.6f, c.y + r * 0.35f);
                cr.closeSubPath();
                g.fillPath (cr);
                break;
            }
        }
    }
    const char* const kRoomNames[] = { "fight", "elite", "event", "Black Market", "altar", "boss" };

    juce::File userFolder()
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("Audio Summoner").getChildFile ("Descent");
    }
}

juce::AudioProcessorEditor* DescentTraits::createEditor (sk::SkProcessorBase& p)
{
    descentPalette();
    return sk::ui::makeEditor<DescentEditor> (static_cast<DescentProcessor&> (p));
}

//==============================================================================
DescentGame::DescentGame (DescentProcessor& p) : proc (p)
{
    meta.load (progressFile().loadFileAsString().toStdString());
    const auto saved = proc.state->state.getProperty ("run", "").toString().toStdString();
    if (! saved.empty() && ! run.load (saved)) run = Run();
    difficulty = run.started ? run.difficulty : 1;
    written.fill (-1.0f);
    // the chain may have changed while the window was closed (a preset, automation): don't overwrite it
    if (run.started && ! run.sandbox)
    {
        std::array<float, kNumParams> want {};
        for (int i = 0; i < kNumParams; ++i) want[(size_t) i] = proc.getParam (i);
        run.toParams (want.data());
        for (int i = 0; i < kNumParams; ++i)
            if ((i < pPreviewT || (i >= pFifthBell && i <= pBlackCandle)) && std::abs (proc.getParam (i) - want[(size_t) i]) > 1.01f)
            {
                run.sandbox = true;
                outsideNote = "The chain was changed while the window was closed (a preset or automation), so you are in Sandbox. RESUME RUN brings your run's chain back.";
                break;
            }
        if (! run.sandbox) { for (int i = 0; i < kNumParams; ++i) written[(size_t) i] = proc.getParam (i); haveWritten = true; }
    }
}

DescentGame::~DescentGame()
{
    audition (nullptr);
    proc.state->state.setProperty ("run", juce::String (run.save()), nullptr);
}

juce::File DescentGame::progressFile() const { return userFolder().getChildFile ("progress.txt"); }

void DescentGame::changed()
{
    syncParams();
    if (run.screen == scDead || run.screen == scVictory) claimInsight();
    proc.state->state.setProperty ("run", juce::String (run.save()), nullptr);
}

void DescentGame::syncParams()
{
    if (run.sandbox || ! run.started) return;
    std::array<float, kNumParams> want {};
    for (int i = 0; i < kNumParams; ++i) want[(size_t) i] = proc.getParam (i);
    run.toParams (want.data());
    for (int i = 0; i < kNumParams; ++i)
    {
        if (i == pPreviewT || i == pPreviewA) continue;
        const bool isSlotOrRelic = i < pPreviewT || (i >= pFifthBell && i <= pBlackCandle);
        if (! isSlotOrRelic) continue;
        if (std::abs (proc.getParam (i) - want[(size_t) i]) > 0.5f) proc.setParamFromUi (i, want[(size_t) i]);
        written[(size_t) i] = proc.getParam (i);
    }
    haveWritten = true;
}

// A preset, automation or undo changed the chain behind the run's back: the
// run steps aside (Sandbox) instead of fighting the host for the parameters.
void DescentGame::watchOutside()
{
    if (run.sandbox || ! run.started || ! haveWritten) return;
    for (int i = 0; i < kNumParams; ++i)
    {
        const bool isSlotOrRelic = i < pPreviewT || (i >= pFifthBell && i <= pBlackCandle);
        if (! isSlotOrRelic) continue;
        if (std::abs (proc.getParam (i) - written[(size_t) i]) > 1.01f)
        {
            outsideNote = "The chain was changed from outside the run (a preset, automation or undo), so you are in Sandbox. RESUME RUN brings your run's chain back.";
            run.sandbox = true;
            proc.state->state.setProperty ("run", juce::String (run.save()), nullptr);
            return;
        }
    }
}

void DescentGame::tick()
{
    proc.copyView (view);
    const long b = (long) std::floor (view.beats);
    if (run.screen == scFight && ! run.sandbox)
    {
        if (lastBeat < 0 || b < lastBeat) lastBeat = b;
        int steps = 0;
        bool any = false;
        while (lastBeat < b && steps < 2 && run.screen == scFight) { ++lastBeat; ++steps; run.fightBeat (meta); any = true; }
        lastBeat = b;
        if (any) changed();
    }
    else lastBeat = b;
    watchOutside();
}

void DescentGame::newRun (bool daily)
{
    claimInsight();
    uint32_t seed = (uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) | 1u;
    if (daily)
    {
        const auto now = juce::Time::getCurrentTime();
        seed = (uint32_t) (now.getYear() * 10000 + (now.getMonth() + 1) * 100 + now.getDayOfMonth()) * 2654435761u;
    }
    run.begin (seed, difficulty, daily, meta);
    ++meta.runs;
    progressFile().getParentDirectory().createDirectory();
    progressFile().replaceWithText (meta.save());
    outsideNote.clear();
    haveWritten = false;
    changed();
}

void DescentGame::setSandbox (bool on)
{
    run.sandbox = on;
    if (! on) { outsideNote.clear(); haveWritten = false; }
    changed();
}

void DescentGame::audition (const Rite* r)
{
    const int want = r != nullptr ? r->module : mEmpty;
    if (want == auditioning || (r == nullptr && auditioning < 0)) return;
    if (r == nullptr || run.sandbox)
    {
        if (proc.getParam (pPreviewT) > 0.5f) { proc.setParamFromUi (pPreviewT, 0.0f); proc.setParamFromUi (pPreviewA, 0.0f); }
        auditioning = -1;
        return;
    }
    proc.setParamFromUi (pPreviewT, (float) r->module);
    proc.setParamFromUi (pPreviewA, riteAmount (*r) * 100.0f);
    auditioning = r->module;
}

void DescentGame::claimInsight()
{
    if (! run.started || run.insightClaimed || (run.screen != scDead && run.screen != scVictory)) return;
    run.insightClaimed = true;
    run.insightGained = run.insightEarned();
    meta.insight += run.insightGained;
    if (run.screen == scVictory) ++meta.wins;
    if (run.act > meta.bestAct || (run.act == meta.bestAct && run.floor > meta.bestFloor)) { meta.bestAct = run.act; meta.bestFloor = run.floor; }
    progressFile().getParentDirectory().createDirectory();
    progressFile().replaceWithText (meta.save());
}

//==============================================================================
DescentPit::DescentPit (DescentProcessor& p, DescentGame& g) : MapBase (p), typed (p), game (g) {}

void DescentPit::tick()
{
    game.tick();
    auto& run = game.run;
    // what happened since the last frame becomes floating numbers and flashes
    const float ex = 400.0f, ey = 150.0f, yx = 120.0f, yy = 160.0f;
    for (auto& f : run.fx)
    {
        switch (f.kind)
        {
            case fxHit:   floaters.push_back ({ juce::String (f.value), skc::text, ex + rnd.nextFloat() * 30.0f - 15.0f, ey, 0.0f }); hitFlash = 1.0f; break;
            case fxCrit:  floaters.push_back ({ juce::String (f.value) + "!", juce::Colour (0xffffd040), ex, ey - 10.0f, 0.0f }); hitFlash = 1.0f; break;
            case fxHurt:  floaters.push_back ({ f.value > 0 ? "-" + juce::String (f.value) : juce::String ("WARDED"), juce::Colour (0xffff5a4a), yx, yy, 0.0f }); hurtFlash = 1.0f; break;
            case fxSurge: floaters.push_back ({ "SURGE -" + juce::String (f.value), juce::Colour (0xffff3a2a), yx, yy - 14.0f, 0.0f }); hurtFlash = 1.0f; break;
            case fxWard:  floaters.push_back ({ "+" + juce::String (f.value) + " ward", juce::Colour (0xff7ab0ff), yx - 30.0f, yy + 30.0f, 0.0f }); break;
            case fxEnemyHeal: floaters.push_back ({ "+" + juce::String (f.value), juce::Colour (0xff7ad070), ex, ey + 10.0f, 0.0f }); break;
            case fxBless: floaters.push_back ({ juce::String ("BLESSED: ") + juce::String (kModuleNames[f.value]).fromFirstOccurrenceOf (": ", false, false), juce::Colour (0xfffff0b0), 270.0f, 110.0f, 0.0f }); blessFlash = 1.0f; break;
            case fxSacrifice: floaters.push_back ({ "SACRIFICE -" + juce::String (f.value), juce::Colour (0xffe0443a), yx, yy - 30.0f, 0.0f }); sacrificeFlash = 1.0f; break;
            default: break;
        }
    }
    run.fx.clear();
    const float dt = 1.0f / 30.0f;
    for (auto& f : floaters) { f.age += dt; f.y -= 22.0f * dt; }
    floaters.erase (std::remove_if (floaters.begin(), floaters.end(), [] (const Floater& f) { return f.age > 1.4f; }), floaters.end());
    hurtFlash = juce::jmax (0.0f, hurtFlash - dt * 3.0f);
    hitFlash = juce::jmax (0.0f, hitFlash - dt * 4.0f);
    sacrificeFlash = juce::jmax (0.0f, sacrificeFlash - dt * 1.5f);
    blessFlash = juce::jmax (0.0f, blessFlash - dt * 1.2f);
    pulse = (float) (game.view.beats - std::floor (game.view.beats));
    if (run.screen != lastScreen)
    {
        if (run.screen != scReward && run.screen != scMarket) game.audition (nullptr);
        lastScreen = run.screen;
        floaters.clear();
    }
}

//------------------------------------------------------------------------------
void DescentPit::button (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, std::function<void()> act, bool enabled, bool primary)
{
    const bool over = enabled && r.contains (mouse);
    g.setColour (primary ? skc::brass.withAlpha (over ? 0.35f : 0.22f) : skc::panel.withAlpha (0.92f));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (enabled ? (over ? skc::alert : skc::brass) : skc::line);
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
    g.setColour (enabled ? skc::text : skc::dim.withAlpha (0.6f));
    g.setFont (skc::sans (11.5f, true));
    g.drawFittedText (text, r.reduced (6.0f, 2.0f).toNearestInt(), juce::Justification::centred, 2, 0.8f);
    if (enabled) hots.push_back ({ r, std::move (act), {} });
}

void DescentPit::riteCard (juce::Graphics& g, juce::Rectangle<float> r, const Rite& rite, const juce::String& footer, std::function<void()> act, bool enabled)
{
    const bool over = enabled && r.contains (mouse);
    const int fam = familyOf (rite.module);
    g.setColour (skc::panel.withAlpha (0.96f));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (familyColour (fam).withAlpha (0.85f));
    g.fillRoundedRectangle (r.withHeight (5.0f), 2.0f);
    g.setColour (over ? skc::alert : rarityColour (rite.rarity).withAlpha (enabled ? 0.9f : 0.4f));
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, over ? 2.0f : 1.2f);
    auto in = r.reduced (8.0f, 9.0f);
    g.setColour (skc::text);
    g.setFont (skc::sans (13.0f, true));
    g.drawFittedText (kModuleNames[rite.module], in.removeFromTop (34.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.85f);
    g.setFont (skc::sans (10.5f, true));
    g.setColour (rarityColour (rite.rarity));
    g.drawText (juce::String (rite.module >= kFirstCurse ? "Blessing" : kRarityNames[rite.rarity]) + "  ·  " + kFamilyNames[fam], in.removeFromTop (16.0f), juce::Justification::left, false);
    g.setColour (skc::dim);
    g.setFont (skc::sans (10.5f));
    g.drawFittedText (moduleBlurb (rite.module), in.removeFromTop (30.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.85f);
    g.setColour (familyColour (fam));
    g.drawText (statLine (rite.module), in.removeFromTop (16.0f), juce::Justification::left, false);
    if (footer.isNotEmpty())
    {
        g.setColour (skc::brass);
        g.setFont (skc::sans (10.5f, true));
        g.drawFittedText (footer, in.removeFromBottom (28.0f).toNearestInt(), juce::Justification::bottomLeft, 2, 0.85f);
    }
    if (enabled) hots.push_back ({ r, std::move (act), [this, rite] { game.audition (&rite); } });
}

void DescentPit::relicCard (juce::Graphics& g, juce::Rectangle<float> r, int relic, const juce::String& footer, std::function<void()> act, bool enabled)
{
    const bool over = enabled && r.contains (mouse);
    g.setColour (skc::panel.withAlpha (0.96f));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (over ? skc::alert : skc::brass.withAlpha (enabled ? 0.9f : 0.4f));
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, over ? 2.0f : 1.2f);
    auto in = r.reduced (8.0f, 8.0f);
    g.setColour (skc::brass);
    g.setFont (skc::sans (13.0f, true));
    g.drawFittedText (relic >= 0 ? kRelics[relic].name : "Sold out", in.removeFromTop (20.0f).toNearestInt(), juce::Justification::topLeft, 1, 0.85f);
    g.setColour (skc::dim);
    g.setFont (skc::sans (10.5f));
    if (relic >= 0) g.drawFittedText (kRelics[relic].text, in.removeFromTop (60.0f).toNearestInt(), juce::Justification::topLeft, 4, 0.85f);
    if (relic >= 0 && relic <= rCandle) { g.setColour (skc::steel); g.drawText ("changes the sound", in.removeFromTop (14.0f), juce::Justification::left, false); }
    if (footer.isNotEmpty()) { g.setColour (skc::text); g.setFont (skc::sans (10.5f, true)); g.drawText (footer, in.removeFromBottom (16.0f), juce::Justification::bottomLeft, false); }
    if (enabled && relic >= 0) hots.push_back ({ r, std::move (act), {} });
}

void DescentPit::message (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& m = game.run.message;
    if (m.empty()) return;
    g.setColour (skc::dim);
    g.setFont (skc::sans (11.0f));
    g.drawFittedText (juce::String (m), r.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

//------------------------------------------------------------------------------
void DescentPit::drawHeader (juce::Graphics& g)
{
    const auto& run = game.run;
    g.setColour (skc::bg.withAlpha (0.7f));
    g.fillRect (0, 0, getWidth(), 30);
    g.setColour (skc::line);
    g.fillRect (0, 30, getWidth(), 1);
    g.setFont (skc::title (12.0f));
    g.setColour (skc::brass);
    g.drawText (juce::String ("ACT ") + roman (run.act + 1) + "  ·  " + juce::String (kActNames[run.act]).toUpperCase(), 12, 6, 260, 18, juce::Justification::centredLeft, false);
    // blood
    const juce::Rectangle<float> bar (300.0f, 10.0f, 120.0f, 10.0f);
    g.setColour (skc::bg); g.fillRect (bar);
    g.setColour (juce::Colour (0xffb02a2a));
    g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, (float) run.hp / (float) juce::jmax (1, run.maxHp))));
    g.setColour (skc::line); g.drawRect (bar, 1.0f);
    g.setColour (skc::text); g.setFont (skc::sans (10.5f, true));
    g.drawText (juce::String (run.hp) + " / " + juce::String (run.maxHp) + " BLOOD", bar.withY (bar.getY() - 1.0f), juce::Justification::centred, false);
    g.setColour (skc::spark);
    g.drawText (juce::String (run.souls) + " SOULS", 430, 6, 100, 18, juce::Justification::centredRight, false);
}

void DescentPit::drawMap (juce::Graphics& g)
{
    const auto& run = game.run;
    auto nodePos = [this] (int f, const Node& n) { return juce::Point<float> (40.0f + n.x * ((float) getWidth() - 80.0f), 52.0f + (float) f * 37.0f); };
    // going down: it gets darker
    for (int f = 0; f < 8; ++f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.04f * (float) f));
        g.fillRect (0.0f, 34.0f + (float) f * 37.0f, (float) getWidth(), 37.0f);
    }
    // the paths
    for (int f = 0; f + 1 < (int) run.map.size(); ++f)
        for (int k = 0; k < (int) run.map[(size_t) f].size(); ++k)
            for (int l : run.map[(size_t) f][(size_t) k].links)
            {
                const auto a = nodePos (f, run.map[(size_t) f][(size_t) k]), b = nodePos (f + 1, run.map[(size_t) f + 1][(size_t) l]);
                const bool taken = f + 1 < (int) run.path.size() && run.path[(size_t) f] == k && run.path[(size_t) f + 1] == l;
                juce::Path p; p.startNewSubPath (a); p.lineTo (b);
                if (taken) { g.setColour (skc::brass); g.strokePath (p, juce::PathStrokeType (2.2f)); }
                else
                {
                    juce::Path d; const float dash[] = { 3.0f, 4.0f };
                    juce::PathStrokeType (1.0f).createDashedStroke (d, p, dash, 2);
                    g.setColour (skc::line); g.fillPath (d);
                }
            }
    // the rooms
    for (int f = 0; f < (int) run.map.size(); ++f)
        for (int k = 0; k < (int) run.map[(size_t) f].size(); ++k)
        {
            const auto& n = run.map[(size_t) f][(size_t) k];
            const auto c = nodePos (f, n);
            const bool can = run.canGo (f, k);
            const bool here = f == run.floor && k == run.at;
            const bool visited = f < (int) run.path.size() && run.path[(size_t) f] == k;
            const float r = n.type == roomBoss ? 15.0f : 11.0f;
            if (can)
            {
                g.setColour (skc::alert.withAlpha (0.18f + 0.12f * std::sin ((float) time * 5.0f)));
                g.fillEllipse (c.x - r - 5.0f, c.y - r - 5.0f, 2.0f * (r + 5.0f), 2.0f * (r + 5.0f));
            }
            g.setColour (visited ? skc::brass.withAlpha (0.35f) : skc::bg);
            g.fillEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r);
            g.setColour (here ? skc::alert : (can ? skc::text : (visited ? skc::brass : skc::line)));
            g.drawEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r, here || can ? 2.0f : 1.2f);
            const auto ic = n.type == roomElite || n.type == roomBoss ? juce::Colour (0xffe0443a) : (n.type == roomMarket ? skc::brass : (can ? skc::text : skc::dim));
            roomIcon (g, n.type, c, r * 0.95f, ic);
            if (can)
            {
                const auto rr = juce::Rectangle<float> (c.x - r - 4.0f, c.y - r - 4.0f, 2.0f * r + 8.0f, 2.0f * r + 8.0f);
                hots.push_back ({ rr, [this, f, k] { game.run.go (f, k, game.meta); game.changed(); }, {} });
                if (rr.contains (mouse))
                {
                    g.setColour (skc::text); g.setFont (skc::sans (11.0f, true));
                    g.drawText (juce::String (kRoomNames[n.type]).toUpperCase(), juce::Rectangle<float> (c.x + r + 6.0f, c.y - 8.0f, 120.0f, 16.0f), juce::Justification::centredLeft, false);
                }
            }
        }
    g.setColour (skc::dim);
    g.setFont (skc::sans (10.0f));
    g.drawText ("you go down: pick a lit room", juce::Rectangle<float> ((float) getWidth() - 180.0f, 36.0f, 170.0f, 14.0f), juce::Justification::centredRight, false);
    message (g, { 12.0f, (float) getHeight() - 22.0f, (float) getWidth() - 24.0f, 18.0f });
}

void DescentPit::drawFight (juce::Graphics& g)
{
    auto& run = game.run;
    if (run.enemy < 0) return;
    const auto& e = kEnemies[run.enemy];
    const float t = (float) time;
    // the floor of the room
    g.setColour (skc::tree.withAlpha (0.6f));
    g.fillRect (0.0f, 250.0f, (float) getWidth(), 40.0f);
    g.setColour (skc::line);
    g.fillRect (0.0f, 250.0f, (float) getWidth(), 1.0f);
    if (blessFlash > 0.0f) { g.setColour (juce::Colour (0xfffff4c0).withAlpha (0.25f * blessFlash)); g.fillAll(); }
    if (sacrificeFlash > 0.0f) { g.setColour (juce::Colour (0xffb02020).withAlpha (0.25f * sacrificeFlash)); g.fillAll(); }

    // the beat
    const float pr = 10.0f + 18.0f * (1.0f - pulse);
    g.setColour (skc::brass.withAlpha (0.10f + 0.25f * (1.0f - pulse)));
    g.drawEllipse (270.0f - pr, 170.0f - pr, 2.0f * pr, 2.0f * pr, 1.5f);

    drawCultist (g, { 120.0f, 220.0f }, 1.0f, t, (float) run.frenzy / 4.0f);
    const float es = e.tier == 2 ? 1.35f : (e.tier == 1 ? 1.15f : 1.0f);
    drawEnemy (g, run.enemy, { 400.0f, 218.0f }, es, t, hitFlash);
    if (hurtFlash > 0.0f) { g.setColour (juce::Colour (0xffff2020).withAlpha (0.18f * hurtFlash)); g.fillRect (60.0f, 120.0f, 120.0f, 130.0f); }

    // the enemy: name, health, what it will do
    const juce::Rectangle<float> eb (320.0f, 40.0f, 200.0f, 10.0f);
    g.setColour (e.tier == 2 ? juce::Colour (0xffe0443a) : (e.tier == 1 ? skc::brass : skc::text));
    g.setFont (skc::title (12.0f));
    g.drawText (juce::String (e.name).toUpperCase(), eb.translated (0.0f, -15.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
    g.setColour (skc::bg); g.fillRect (eb);
    g.setColour (juce::Colour (0xffc04030));
    g.fillRect (eb.withWidth (eb.getWidth() * juce::jlimit (0.0f, 1.0f, (float) run.enemyHp / (float) juce::jmax (1, run.enemyMaxHp))));
    g.setColour (skc::line); g.drawRect (eb, 1.0f);
    g.setColour (skc::text); g.setFont (skc::sans (10.0f, true));
    g.drawText (juce::String (juce::jmax (0, run.enemyHp)) + " / " + juce::String (run.enemyMaxHp), eb.withY (eb.getY() - 1.0f), juce::Justification::centred, false);
    g.setFont (skc::sans (10.5f));
    const int wait = run.beatsToAttack();
    const bool surge = e.special == spSurge && run.attacks % 4 == 3;
    g.setColour (surge ? juce::Colour (0xffff5a3a) : skc::dim);
    g.drawText ((surge ? juce::String ("SURGE for ") : juce::String ("strikes for ")) + juce::String (run.enemyDamageNext())
                + (wait == 0 ? juce::String (" this beat") : " in " + juce::String (wait + 1) + " beats"), eb.translated (0.0f, 13.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
    g.setColour (skc::dim);
    g.drawText (juce::String ("weak to ") + kFamilyNames[e.weak] + "  ·  resists " + kFamilyNames[e.resist], eb.translated (0.0f, 27.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
    g.drawText (e.line, eb.translated (0.0f, 41.0f).withHeight (14.0f), juce::Justification::centredLeft, false);

    // you
    const auto st = run.statsFor (e.kind, e.weak, e.resist);
    g.setColour (skc::text); g.setFont (skc::title (12.0f));
    g.drawText ("THE CULTIST", 20, 24, 200, 14, juce::Justification::centredLeft, false);
    g.setFont (skc::sans (10.5f, true));
    g.setColour (juce::Colour (0xff7ab0ff));
    g.drawText ("WARD " + juce::String (run.ward), 20, 40, 120, 14, juce::Justification::centredLeft, false);
    if (! game.view.playing)
    {
        g.setColour (skc::dim); g.setFont (skc::sans (10.0f));
        g.drawText ("the song is stopped: keeping time at " + juce::String (juce::roundToInt (game.view.bpm)) + " BPM", 20, 56, 260, 14, juce::Justification::centredLeft, false);
    }

    // floating numbers
    for (const auto& f : floaters)
    {
        g.setColour (f.c.withAlpha (juce::jlimit (0.0f, 1.0f, 1.4f - f.age)));
        g.setFont (skc::sans (f.text.length() > 4 ? 13.0f : 18.0f, true));
        g.drawText (f.text, juce::Rectangle<float> (f.x - 80.0f, f.y - 10.0f, 160.0f, 22.0f), juce::Justification::centred, false);
    }

    // the bar: your strength and SACRIFICE
    g.setColour (skc::bg.withAlpha (0.8f));
    g.fillRect (0.0f, 292.0f, (float) getWidth(), (float) getHeight() - 292.0f);
    g.setColour (skc::text); g.setFont (skc::sans (11.0f, true));
    g.drawText ("POWER " + juce::String (juce::roundToInt (st.power)) + "   WARD +" + juce::String (juce::roundToInt (st.guard * 0.5)) + "/beat   TEMPO "
                + juce::String (juce::roundToInt (st.tempo)) + "   CLARITY " + juce::String (juce::roundToInt (st.clarity)), 12, 298, 340, 16, juce::Justification::centredLeft, false);
    g.setColour (skc::dim); g.setFont (skc::sans (10.0f));
    g.drawText ("your chain fights on the beat of your song", 12, 316, 340, 14, juce::Justification::centredLeft, false);
    for (int k = 0; k < 8; ++k)
    {
        g.setColour (k < run.charge ? juce::Colour (0xffc02a2a) : skc::line);
        g.fillEllipse (370.0f + (float) k * 10.0f, 300.0f, 7.0f, 7.0f);
    }
    button (g, { 362.0f, 312.0f, 166.0f, 30.0f }, run.frenzy > 0 ? "FRENZY (" + juce::String (run.frenzy) + ")" : "SACRIFICE (" + juce::String (juce::jmax (4, run.maxHp / 10)) + " BLOOD)",
            [this] { game.run.sacrifice(); game.changed(); }, run.sacrificeReady() && run.hp > juce::jmax (4, run.maxHp / 10), true);
}

void DescentPit::drawReward (juce::Graphics& g)
{
    auto& run = game.run;
    g.setColour (skc::brass); g.setFont (skc::title (13.0f));
    g.drawText ("THE FALLEN LEAVE RITES BEHIND", 0, 40, getWidth(), 18, juce::Justification::centred, false);
    g.setColour (skc::dim); g.setFont (skc::sans (11.0f));
    g.drawText ("hover a rite to hear it on your track, click to take it", 0, 58, getWidth(), 16, juce::Justification::centred, false);
    const int n = (int) run.offers.size();
    const float gap = 10.0f, w = ((float) getWidth() - 40.0f - gap * (float) (n - 1)) / (float) juce::jmax (1, n);
    for (int i = 0; i < n; ++i)
    {
        const auto& o = run.offers[(size_t) i];
        juce::String foot;
        for (auto& c : run.chain) if (c.module == o.module) foot = "you have it: empowers it to " + roman (juce::jmin (3, c.level + 1));
        if (foot.isEmpty() && (int) run.chain.size() >= kSlots) foot = "your chain is full: give one up";
        riteCard (g, { 20.0f + (float) i * (w + gap), 84.0f, w, 176.0f }, o, foot, [this, i] { game.run.chooseOffer (i); game.changed(); });
    }
    button (g, { (float) getWidth() / 2.0f - 80.0f, 272.0f, 160.0f, 28.0f }, "LEAVE THEM (+8 SOULS)", [this] { game.run.skipReward(); game.changed(); });
    message (g, { 12.0f, (float) getHeight() - 22.0f, (float) getWidth() - 24.0f, 18.0f });
}

void DescentPit::drawReplace (juce::Graphics& g, bool pick)
{
    auto& run = game.run;
    g.setColour (skc::brass); g.setFont (skc::title (13.0f));
    g.drawText (pick ? "EMPOWER WHICH RITE?" : "YOUR CHAIN IS FULL", 0, 40, getWidth(), 18, juce::Justification::centred, false);
    g.setColour (skc::dim); g.setFont (skc::sans (11.0f));
    g.drawText (pick ? "it grows one level (III at most)" : juce::String ("give one up for ") + kModuleNames[run.pending.module] + " (blessings can only be purged)",
                0, 58, getWidth(), 16, juce::Justification::centred, false);
    const float w = ((float) getWidth() - 40.0f - 5.0f * 6.0f) / 6.0f;
    for (int i = 0; i < (int) run.chain.size(); ++i)
    {
        const auto& c = run.chain[(size_t) i];
        const bool ok = c.module < kFirstCurse && (! pick || c.level < 3);
        riteCard (g, { 20.0f + (float) i * (w + 6.0f), 84.0f, w, 176.0f }, c, "level " + roman (c.level), [this, i, pick]
        {
            if (pick) game.run.pickRite (i); else game.run.replaceSlot (i);
            game.changed();
        }, ok);
    }
    button (g, { (float) getWidth() / 2.0f - 80.0f, 272.0f, 160.0f, 28.0f }, pick ? "BACK" : "KEEP MY CHAIN", [this, pick]
    {
        if (pick) game.run.pickRite (-1); else game.run.replaceSlot (-1);
        game.changed();
    });
    message (g, { 12.0f, (float) getHeight() - 22.0f, (float) getWidth() - 24.0f, 18.0f });
}

void DescentPit::drawMarket (juce::Graphics& g)
{
    auto& run = game.run;
    g.setColour (skc::brass); g.setFont (skc::title (13.0f));
    g.drawText ("THE BLACK MARKET", 0, 38, getWidth(), 18, juce::Justification::centred, false);
    g.setColour (skc::dim); g.setFont (skc::sans (11.0f));
    g.drawText ("a demon spreads its wares on a slab: hover a rite to hear it", 0, 56, getWidth(), 16, juce::Justification::centred, false);
    const float w = 118.0f;
    for (int i = 0; i < (int) run.offers.size(); ++i)
    {
        const auto& o = run.offers[(size_t) i];
        const bool sold = o.module == mEmpty;
        const juce::Rectangle<float> r (20.0f + (float) i * (w + 8.0f), 80.0f, w, 170.0f);
        if (sold) { g.setColour (skc::line); g.drawRoundedRectangle (r, 4.0f, 1.0f); g.setColour (skc::dim); g.drawText ("sold", r, juce::Justification::centred, false); continue; }
        riteCard (g, r, o, juce::String (run.prices[(size_t) i]) + " souls", [this, i] { game.run.buyRite (i); game.changed(); }, run.souls >= run.prices[(size_t) i]);
    }
    relicCard (g, { 398.0f, 80.0f, 122.0f, 124.0f }, run.marketRelic, juce::String (run.relicPrice()) + " souls", [this] { game.run.buyRelic(); game.changed(); },
               run.marketRelic >= 0 && run.souls >= run.relicPrice());
    button (g, { 398.0f, 210.0f, 122.0f, 26.0f }, "PURGE A BLESSING (" + juce::String (run.purgePrice()) + ")", [this] { game.run.buyPurge(); game.changed(); },
            run.hasCurse() && ! run.marketPurgeUsed && run.souls >= run.purgePrice());
    button (g, { 398.0f, 240.0f, 122.0f, 26.0f }, "EMPOWER A RITE (" + juce::String (run.empowerPrice()) + ")", [this] { game.run.buyEmpower(); game.changed(); },
            ! run.marketEmpowerUsed && run.souls >= run.empowerPrice());
    button (g, { (float) getWidth() / 2.0f - 70.0f, 272.0f, 140.0f, 28.0f }, "LEAVE", [this] { game.run.leaveMarket(); game.changed(); });
    message (g, { 12.0f, (float) getHeight() - 22.0f, (float) getWidth() - 24.0f, 18.0f });
}

void DescentPit::drawEvent (juce::Graphics& g)
{
    auto& run = game.run;
    const auto& ev = Run::eventText (run.eventId);
    g.setColour (skc::brass); g.setFont (skc::title (15.0f));
    g.drawText (juce::String (ev.title).toUpperCase(), 0, 54, getWidth(), 22, juce::Justification::centred, false);
    g.setColour (skc::text); g.setFont (skc::sans (13.0f));
    g.drawFittedText (ev.text, juce::Rectangle<int> (60, 86, getWidth() - 120, 44), juce::Justification::centred, 3);
    float y = 146.0f;
    for (int c = 0; c < 3; ++c)
    {
        if (ev.choice[c][0] == 0) continue;
        button (g, { 110.0f, y, (float) getWidth() - 220.0f, 32.0f }, ev.choice[c], [this, c] { game.run.eventChoice (c, game.meta); game.changed(); }, true, c == 0);
        y += 40.0f;
    }
}

void DescentPit::drawAltar (juce::Graphics& g)
{
    auto& run = game.run;
    g.setColour (skc::brass); g.setFont (skc::title (15.0f));
    g.drawText ("A BLACK ALTAR", 0, 54, getWidth(), 22, juce::Justification::centred, false);
    g.setColour (skc::dim); g.setFont (skc::sans (12.0f));
    g.drawText ("candles that never go out. Choose one gift.", 0, 80, getWidth(), 18, juce::Justification::centred, false);
    // the altar
    g.setColour (skc::tree); g.fillRect (230.0f, 120.0f, 80.0f, 30.0f);
    g.setColour (skc::line); g.drawRect (230.0f, 120.0f, 80.0f, 30.0f, 1.0f);
    for (int k = 0; k < 3; ++k)
    {
        const float x = 242.0f + (float) k * 24.0f;
        g.setColour (juce::Colour (0xffe8dcc0)); g.fillRect (x, 104.0f, 5.0f, 16.0f);
        g.setColour (juce::Colour (0xffffb040).withAlpha (0.9f)); g.fillEllipse (x - 0.5f, 96.0f + std::sin ((float) time * 8.0f + (float) k) * 0.8f, 6.0f, 8.0f);
    }
    button (g, { 120.0f, 176.0f, 145.0f, 44.0f }, "BLOOD OFFERING\n+" + juce::String (juce::jmax (1, run.maxHp * 3 / 10)) + " blood", [this] { game.run.altarHeal(); game.changed(); }, true, true);
    button (g, { 275.0f, 176.0f, 145.0f, 44.0f }, "EMPOWER A RITE\none level stronger", [this] { game.run.altarEmpower(); game.changed(); }, true, true);
}

void DescentPit::drawRelicChoice (juce::Graphics& g)
{
    auto& run = game.run;
    g.setColour (skc::brass); g.setFont (skc::title (14.0f));
    g.drawText ("THE BOSS FALLS. CLAIM A RELIC", 0, 46, getWidth(), 20, juce::Justification::centred, false);
    const int n = (int) run.relicOffers.size();
    const float w = 150.0f, gap = 12.0f, x0 = ((float) getWidth() - (float) n * w - (float) (n - 1) * gap) / 2.0f;
    for (int i = 0; i < n; ++i)
        relicCard (g, { x0 + (float) i * (w + gap), 86.0f, w, 140.0f }, run.relicOffers[(size_t) i], "take it", [this, i] { game.run.chooseRelic (i, game.meta); game.changed(); });
    if (n == 0) button (g, { (float) getWidth() / 2.0f - 70.0f, 140.0f, 140.0f, 30.0f }, "GO DEEPER", [this] { game.run.chooseRelic (-1, game.meta); game.changed(); });
    message (g, { 12.0f, (float) getHeight() - 22.0f, (float) getWidth() - 24.0f, 18.0f });
}

void DescentPit::drawEnd (juce::Graphics& g, bool won)
{
    auto& run = game.run;
    g.setColour (won ? skc::brass : juce::Colour (0xffe0443a));
    g.setFont (skc::title (22.0f));
    g.drawText (won ? "THE SURFACE IS YOURS" : "YOUR BLOOD RUNS OUT", 0, 60, getWidth(), 30, juce::Justification::centred, false);
    g.setColour (skc::text); g.setFont (skc::sans (12.5f));
    g.drawText (juce::String (run.message), 0, 98, getWidth(), 18, juce::Justification::centred, false);
    g.drawText ("floors cleared " + juce::String (run.floorsCleared) + "  ·  elites " + juce::String (run.elitesKilled) + "  ·  bosses " + juce::String (run.bossesKilled),
                0, 124, getWidth(), 18, juce::Justification::centred, false);
    g.setColour (skc::spark);
    g.drawText ("+" + juce::String (run.insightGained) + " insight  (" + juce::String (game.meta.insight) + " in all)", 0, 146, getWidth(), 18, juce::Justification::centred, false);
    g.setColour (skc::dim); g.setFont (skc::sans (11.0f));
    g.drawText ("the chain stays on your track: BIND THE BUILD (Run page) keeps it as a preset", 0, 168, getWidth(), 16, juce::Justification::centred, false);
    button (g, { 150.0f, 200.0f, 115.0f, 30.0f }, "NEW RUN", [this] { game.newRun (false); }, true, true);
    button (g, { 275.0f, 200.0f, 115.0f, 30.0f }, "DAILY DESCENT", [this] { game.newRun (true); });
}

void DescentPit::drawStart (juce::Graphics& g)
{
    g.setColour (skc::brass); g.setFont (skc::title (28.0f));
    g.drawText ("DESCENT", 0, 64, getWidth(), 36, juce::Justification::centred, false);
    g.setColour (skc::text); g.setFont (skc::sans (13.0f));
    g.drawFittedText ("You are a cultist going down. Every rite you take is an effect on your track, and the way you fight. "
                      "Goblins and skeletons first; then the heroes come for you.", juce::Rectangle<int> (60, 108, getWidth() - 120, 48), juce::Justification::centred, 3);
    drawCultist (g, { 270.0f, 250.0f }, 0.8f, (float) time, 0.0f);
    button (g, { 140.0f, 280.0f, 125.0f, 30.0f }, "BEGIN THE DESCENT", [this] { game.newRun (false); }, true, true);
    button (g, { 275.0f, 280.0f, 125.0f, 30.0f }, "DAILY DESCENT", [this] { game.newRun (true); });
    g.setColour (skc::dim); g.setFont (skc::sans (10.5f));
    g.drawText (juce::String ("difficulty: ") + kDifficulties[game.difficulty] + "  ·  or build freely in Sandbox (Run page)", 0, 318, getWidth(), 16, juce::Justification::centred, false);
}

void DescentPit::drawSandbox (juce::Graphics& g)
{
    g.setColour (skc::brass); g.setFont (skc::title (16.0f));
    g.drawText ("SANDBOX", 0, 70, getWidth(), 24, juce::Justification::centred, false);
    g.setColour (skc::text); g.setFont (skc::sans (12.5f));
    const auto note = game.outsideNote.isNotEmpty() ? game.outsideNote
                    : juce::String ("Build freely on the CHAIN page: click a slot to choose a rite, drag its bar for the amount. Your run waits.");
    g.drawFittedText (note, juce::Rectangle<int> (60, 104, getWidth() - 120, 60), juce::Justification::centred, 4);
    if (game.run.started && game.run.screen != scDead && game.run.screen != scVictory)
        button (g, { (float) getWidth() / 2.0f - 70.0f, 190.0f, 140.0f, 30.0f }, "RESUME RUN", [this] { game.setSandbox (false); }, true, true);
    else
        button (g, { (float) getWidth() / 2.0f - 70.0f, 190.0f, 140.0f, 30.0f }, "BEGIN A RUN", [this] { game.setSandbox (false); game.newRun (false); }, true, true);
}

//------------------------------------------------------------------------------
void DescentPit::paint (juce::Graphics& g)
{
    hots.clear();
    beginClip (g);
    auto& run = game.run;
    if (run.sandbox) drawSandbox (g);
    else if (! run.started) drawStart (g);
    else
    {
        drawHeader (g);
        switch (run.screen)
        {
            case scMap: drawMap (g); break;
            case scFight: drawFight (g); break;
            case scReward: drawReward (g); break;
            case scReplace: drawReplace (g, false); break;
            case scPickRite: drawReplace (g, true); break;
            case scMarket: drawMarket (g); break;
            case scEvent: drawEvent (g); break;
            case scAltar: drawAltar (g); break;
            case scRelic: drawRelicChoice (g); break;
            case scDead: drawEnd (g, false); break;
            case scVictory: drawEnd (g, true); break;
            default: drawMap (g); break;
        }
    }
    endClip (g);
}

void DescentPit::mouseDown (const juce::MouseEvent& e)
{
    mouse = e.position;
    for (auto it = hots.rbegin(); it != hots.rend(); ++it)
        if (it->r.contains (e.position) && it->act) { auto act = it->act; act(); repaint(); return; }
}

void DescentPit::mouseMove (const juce::MouseEvent& e)
{
    mouse = e.position;
    bool any = false;
    for (auto& h : hots)
        if (h.r.contains (e.position))
        {
            any = true;
            if (h.hover) h.hover();
        }
    if (! any) game.audition (nullptr);
    setMouseCursor (any ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void DescentPit::mouseExit (const juce::MouseEvent&)
{
    mouse = { -100.0f, -100.0f };
    game.audition (nullptr);
}

//==============================================================================
ChainPanel::ChainPanel (DescentProcessor& p, DescentGame& g) : proc (p), game (g) { startTimerHz (10); }

void ChainPanel::paint (juce::Graphics& g)
{
    const auto& run = game.run;
    const bool sandbox = run.sandbox || ! run.started;
    g.setColour (skc::brass); g.setFont (skc::title (12.0f));
    g.drawText ("THE CHAIN", 0, 4, getWidth(), 16, juce::Justification::centredLeft, false);
    g.setColour (skc::dim); g.setFont (skc::sans (10.0f));
    g.drawText (sandbox ? "sandbox: click to choose, drag the bar" : "your track goes in at the top", 0, 4, getWidth(), 16, juce::Justification::centredRight, false);
    for (int s = 0; s < kSlots; ++s)
    {
        const auto r = slotRect (s);
        const int m = juce::jlimit (0, kNumModules - 1, juce::roundToInt (proc.getParam (slotType (s))));
        const float amt = proc.getParam (slotAmount (s)) / 100.0f;
        const int fam = familyOf (m);
        g.setColour (skc::panel.brighter (0.05f));
        g.fillRoundedRectangle (r, 3.0f);
        const float glow = game.view.slotLevel[(size_t) s];
        if (m != mEmpty && glow > 0.02f) { g.setColour (familyColour (fam).withAlpha (0.12f * glow)); g.fillRoundedRectangle (r, 3.0f); }
        g.setColour (m == mEmpty ? skc::line : familyColour (fam));
        g.fillRect (r.withWidth (5.0f));
        g.setColour (skc::line);
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (m == mEmpty ? skc::dim : skc::text);
        g.setFont (skc::sans (13.0f, true));
        juce::String name = juce::String (s + 1) + "  " + (m == mEmpty ? juce::String ("empty") : juce::String (kModuleNames[m]));
        if (! sandbox && s < (int) run.chain.size() && run.chain[(size_t) s].module < kFirstCurse) name << "  " << roman (run.chain[(size_t) s].level);
        g.drawText (name, r.withTrimmedLeft (12.0f).withHeight (20.0f).translated (0.0f, 4.0f), juce::Justification::centredLeft, false);
        g.setFont (skc::sans (10.0f));
        g.setColour (skc::dim);
        juce::String sub = moduleBlurb (m);
        if (! sandbox && s < (int) run.chain.size() && m < kFirstCurse && m != mEmpty) sub = juce::String (kRarityNames[run.chain[(size_t) s].rarity]) + "  ·  " + sub;
        g.drawText (sub, r.withTrimmedLeft (12.0f).withTrimmedRight (70.0f).withY (r.getY() + 24.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
        // the amount
        const auto bar = juce::Rectangle<float> (r.getX() + 12.0f, r.getBottom() - 12.0f, r.getWidth() - 90.0f, 5.0f);
        g.setColour (skc::bg); g.fillRect (bar);
        g.setColour (m == mEmpty ? skc::line : familyColour (fam).withAlpha (0.85f));
        g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, amt)));
        // up, down, cast out
        g.setColour (skc::dim); g.setFont (skc::sans (12.0f, true));
        g.drawText (juce::CharPointer_UTF8 ("\xe2\x96\xb2"), juce::Rectangle<float> (r.getRight() - 66.0f, r.getY() + 30.0f, 18.0f, 18.0f), juce::Justification::centred, false);
        g.drawText (juce::CharPointer_UTF8 ("\xe2\x96\xbc"), juce::Rectangle<float> (r.getRight() - 44.0f, r.getY() + 30.0f, 18.0f, 18.0f), juce::Justification::centred, false);
        g.drawText ("x", juce::Rectangle<float> (r.getRight() - 22.0f, r.getY() + 30.0f, 18.0f, 18.0f), juce::Justification::centred, false);
    }
    const int pm = juce::roundToInt (proc.getParam (pPreviewT));
    g.setFont (skc::sans (10.5f));
    g.setColour (pm > 0 ? skc::alert : skc::dim);
    g.drawText (pm > 0 ? juce::String ("auditioning: ") + kModuleNames[juce::jlimit (0, kNumModules - 1, pm)] : juce::String ("out to your track"),
                0, getHeight() - 22, getWidth(), 16, juce::Justification::centredLeft, false);
}

void ChainPanel::mouseDown (const juce::MouseEvent& e)
{
    auto& run = game.run;
    const bool sandbox = run.sandbox || ! run.started;
    for (int s = 0; s < kSlots; ++s)
    {
        const auto r = slotRect (s);
        if (! r.contains (e.position)) continue;
        const float bx = e.position.x - r.getX();
        const bool buttons = e.position.y > r.getY() + 28.0f && bx > r.getWidth() - 68.0f;
        if (buttons)
        {
            const int which = bx < r.getWidth() - 46.0f ? 0 : (bx < r.getWidth() - 24.0f ? 1 : 2);
            if (sandbox)
            {
                auto swapSlots = [this] (int a, int b)
                {
                    if (a < 0 || b < 0 || a >= kSlots || b >= kSlots) return;
                    const float ta = proc.getParam (slotType (a)), aa = proc.getParam (slotAmount (a));
                    proc.setParamFromUi (slotType (a), proc.getParam (slotType (b))); proc.setParamFromUi (slotAmount (a), proc.getParam (slotAmount (b)));
                    proc.setParamFromUi (slotType (b), ta); proc.setParamFromUi (slotAmount (b), aa);
                };
                if (which == 0) swapSlots (s, s - 1);
                else if (which == 1) swapSlots (s, s + 1);
                else { proc.setParamFromUi (slotType (s), 0.0f); proc.setParamFromUi (slotAmount (s), 0.0f); }
            }
            else if (s < (int) run.chain.size())
            {
                if (which == 0) run.moveRite (s, -1);
                else if (which == 1) run.moveRite (s, 1);
                else
                {
                    if (run.chain[(size_t) s].module >= kFirstCurse) { run.message = "A blessing can only be purged at the Black Market (or by a mirror)."; game.changed(); return; }
                    juce::PopupMenu m;
                    m.addItem (1, juce::String ("Cast out ") + kModuleNames[run.chain[(size_t) s].module] + " for good");
                    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this, s] (int res)
                    {
                        if (res == 1 && game.run.removeRite (s)) game.changed();
                    });
                    return;
                }
                game.changed();
            }
            repaint();
            return;
        }
        if (! sandbox) return;
        // the amount bar
        if (e.position.y > r.getBottom() - 18.0f && bx > 8.0f && bx < r.getWidth() - 74.0f) { dragSlot = s; mouseDrag (e); return; }
        // choose a rite
        juce::PopupMenu menu, blessings;
        menu.addItem (1000, "Empty");
        for (int f = famDrive; f <= famDynamics; ++f)
        {
            juce::PopupMenu sub;
            for (int m = 1; m < kFirstCurse; ++m)
                if (familyOf (m) == f) sub.addItem (1000 + m, juce::String (kModuleNames[m]) + "  (" + moduleBlurb (m) + ")", game.meta.riteOpen (m),
                                                    juce::roundToInt (proc.getParam (slotType (s))) == m);
            menu.addSubMenu (kFamilyNames[f], sub);
        }
        for (int m = kFirstCurse; m < kNumModules; ++m) blessings.addItem (1000 + m, kModuleNames[m]);
        menu.addSubMenu ("Blessings (curses)", blessings);
        menu.addSeparator();
        menu.addItem (999, "(locked rites open with insight from runs)", false);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this, s] (int res)
        {
            if (res < 1000) return;
            proc.setParamFromUi (slotType (s), (float) (res - 1000));
            if (res > 1000 && proc.getParam (slotAmount (s)) < 1.0f) proc.setParamFromUi (slotAmount (s), 40.0f);
            repaint();
        });
        return;
    }
}

void ChainPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (dragSlot < 0) return;
    const auto r = slotRect (dragSlot);
    const float w = r.getWidth() - 90.0f;
    const float v = juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX() - 12.0f) / w);
    if (auto* prm = proc.state->getParameter (proc.info (slotAmount (dragSlot)).id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (v * 100.0f));
    repaint();
}

void ChainPanel::mouseUp (const juce::MouseEvent&) { dragSlot = -1; }

//==============================================================================
RelicPanel::RelicPanel (DescentProcessor& p, DescentGame& g) : proc (p), game (g) { startTimerHz (4); }

void RelicPanel::paint (juce::Graphics& g)
{
    const auto& run = game.run;
    const bool sandbox = run.sandbox || ! run.started;
    g.setColour (skc::brass); g.setFont (skc::title (12.0f));
    g.drawText (sandbox ? "RELICS THAT CHANGE THE SOUND" : "YOUR RELICS", 0, 4, getWidth(), 16, juce::Justification::centredLeft, false);
    float y = 28.0f;
    if (sandbox)
    {
        for (int i = 0; i <= rCandle; ++i)
        {
            const bool on = proc.getParam (pFifthBell + i) > 0.5f;
            const bool open = game.meta.relicOpen (i);
            const juce::Rectangle<float> r (0.0f, y, (float) getWidth(), 50.0f);
            g.setColour (on ? skc::brass.withAlpha (0.15f) : skc::panel);
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (on ? skc::brass : skc::line);
            g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
            g.setColour (open ? skc::text : skc::dim);
            g.setFont (skc::sans (12.5f, true));
            g.drawText (juce::String (kRelics[i].name) + (open ? "" : "  (locked)"), r.reduced (8.0f, 4.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
            g.setColour (skc::dim); g.setFont (skc::sans (10.0f));
            g.drawFittedText (kRelics[i].text, r.reduced (8.0f, 4.0f).withTrimmedTop (18.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.85f);
            y += 55.0f;
        }
        return;
    }
    if (run.relics.empty())
    {
        g.setColour (skc::dim); g.setFont (skc::sans (12.0f));
        g.drawFittedText ("None yet. Elites carry them, bosses guard them, the Black Market sells them.", juce::Rectangle<int> (0, 30, getWidth(), 40), juce::Justification::topLeft, 3);
    }
    for (int rel : run.relics)
    {
        if (y > (float) getHeight() - 40.0f) break;
        g.setColour (skc::brass); g.setFont (skc::sans (12.5f, true));
        g.drawText (kRelics[rel].name, 0, (int) y, getWidth(), 16, juce::Justification::centredLeft, false);
        g.setColour (rel <= rCandle ? skc::steel : skc::dim); g.setFont (skc::sans (10.0f));
        g.drawFittedText (kRelics[rel].text, juce::Rectangle<int> (0, (int) y + 16, getWidth(), 26), juce::Justification::topLeft, 2, 0.85f);
        y += 44.0f;
    }
}

void RelicPanel::mouseDown (const juce::MouseEvent& e)
{
    const auto& run = game.run;
    if (! (run.sandbox || ! run.started)) return;
    const int i = (int) ((e.position.y - 28.0f) / 55.0f);
    if (i < 0 || i > rCandle || ! game.meta.relicOpen (i)) return;
    proc.setParamFromUi (pFifthBell + i, proc.getParam (pFifthBell + i) > 0.5f ? 0.0f : 1.0f);
    repaint();
}

//==============================================================================
RunPanel::RunPanel (DescentProcessor& p, DescentGame& g) : proc (p), game (g)
{
    for (auto* b : { &newRunB, &dailyB, &sandboxB, &bindB, &diffB }) addAndMakeVisible (*b);
    newRunB.onClick = [this] { game.newRun (false); };
    dailyB.onClick = [this] { game.newRun (true); };
    sandboxB.onClick = [this] { game.setSandbox (! game.run.sandbox); };
    diffB.onClick = [this] { game.difficulty = (game.difficulty + 1) % 3; repaint(); };
    bindB.onClick = [this]
    {
        auto* w = new juce::AlertWindow ("Bind the build", "Keep this chain as a preset of your own.", juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", game.run.started ? juce::String ("Act ") + roman (game.run.act + 1) + " build" : juce::String ("My build"));
        w->addButton ("Bind", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        // made outside the callback: MSVC can't use `this` in a nested lambda's init-capture inside a constructor
        juce::Component::SafePointer<RunPanel> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int res)
        {
            if (safe == nullptr || res != 1) return;
            const auto name = w->getTextEditorContents ("name").trim();
            if (name.isNotEmpty()) safe->proc.saveUserPreset (name);
        }), true);
    };
    newRunB.setTooltip ("Start a new run (the one in progress is given up; its insight still counts).");
    dailyB.setTooltip ("Today's descent: everyone gets the same map and rewards.");
    sandboxB.setTooltip ("Build the chain freely, without the game. Your run waits.");
    bindB.setTooltip ("Save the chain you hear now as a preset of your own.");
    diffB.setTooltip ("How hard the next run is.");
    startTimerHz (4);
}

void RunPanel::resized()
{
    newRunB.setBounds (0, 196, 146, 28);
    dailyB.setBounds (152, 196, 146, 28);
    diffB.setBounds (0, 230, 146, 28);
    sandboxB.setBounds (152, 230, 146, 28);
    bindB.setBounds (0, 270, 298, 32);
}

void RunPanel::timerCallback()
{
    sandboxB.setButtonText (game.run.sandbox ? "RESUME RUN" : "SANDBOX");
    diffB.setButtonText (juce::String (kDifficulties[game.difficulty]).toUpperCase());
    repaint();
}

void RunPanel::paint (juce::Graphics& g)
{
    const auto& run = game.run;
    g.setColour (skc::brass); g.setFont (skc::title (12.0f));
    g.drawText ("THIS RUN", 0, 4, getWidth(), 16, juce::Justification::centredLeft, false);
    g.setFont (skc::sans (12.0f));
    juce::StringArray lines;
    if (! run.started) lines.add ("No run yet: begin one on the right.");
    else
    {
        lines.add (juce::String ("Act ") + roman (run.act + 1) + ", floor " + juce::String (run.floor + 1) + " of 8  ·  " + kActNames[run.act]);
        lines.add ("Blood " + juce::String (run.hp) + " / " + juce::String (run.maxHp) + "  ·  souls " + juce::String (run.souls));
        lines.add (juce::String (kDifficulties[run.difficulty]) + (run.daily ? "  ·  the daily descent" : "") + (run.sandbox ? "  ·  waiting (Sandbox)" : ""));
        lines.add ("Rites " + juce::String ((int) run.chain.size()) + " / 6  ·  relics " + juce::String ((int) run.relics.size()));
    }
    lines.add ({});
    lines.add ("Runs " + juce::String (game.meta.runs) + "  ·  escaped " + juce::String (game.meta.wins) + "  ·  deepest: act " + roman (game.meta.bestAct + 1)
               + ", floor " + juce::String (game.meta.bestFloor + 1));
    float y = 26.0f;
    for (auto& l : lines) { g.setColour (skc::text); g.drawText (l, 0, (int) y, getWidth(), 18, juce::Justification::centredLeft, false); y += 20.0f; }
    g.setColour (skc::dim); g.setFont (skc::sans (10.5f));
    g.drawFittedText ("Difficulty applies to the next run. Bind the build to keep the chain you hear as a preset.", juce::Rectangle<int> (0, 312, getWidth(), 32),
                      juce::Justification::topLeft, 2);
}

//==============================================================================
UnlockPanel::UnlockPanel (DescentGame& g) : game (g) { startTimerHz (2); }

void UnlockPanel::paint (juce::Graphics& g)
{
    const auto& meta = game.meta;
    g.setColour (skc::brass); g.setFont (skc::title (12.0f));
    g.drawText ("INSIGHT  " + juce::String (meta.insight), 0, 4, getWidth(), 16, juce::Justification::centredLeft, false);
    g.setColour (skc::dim); g.setFont (skc::sans (10.0f));
    g.drawText ("earned by every run, kept forever", 0, 4, getWidth(), 16, juce::Justification::centredRight, false);
    struct Item { juce::String name; int cost; bool rite; };
    std::vector<Item> items;
    for (auto& u : kRiteUnlocks) items.push_back ({ kModuleNames[u.module], u.cost, true });
    for (int i = 0; i < kNumRelics; ++i) if (kRelics[i].unlock > 0) items.push_back ({ kRelics[i].name, kRelics[i].unlock, false });
    std::sort (items.begin(), items.end(), [] (const Item& a, const Item& b) { return a.cost < b.cost; });
    float y = 26.0f;
    for (auto& it : items)
    {
        if (y > (float) getHeight() - 16.0f) break;
        const bool open = meta.insight >= it.cost;
        g.setColour (open ? skc::text : skc::dim);
        g.setFont (skc::sans (11.5f, open));
        g.drawText ((open ? juce::String ("+ ") : juce::String ("   ")) + it.name + (it.rite ? "" : "  (relic)"), 0, (int) y, getWidth() - 50, 15, juce::Justification::centredLeft, false);
        g.setColour (open ? skc::brass : skc::dim);
        g.drawText (open ? juce::String ("open") : juce::String (it.cost), getWidth() - 50, (int) y, 50, 15, juce::Justification::centredRight, false);
        y += 15.5f;
    }
}

//==============================================================================
DescentEditor::DescentEditor (DescentProcessor& p)
    : Editor (p, { "Des", "cent", "a roguelite: the chain you build on the way down is your effect",
                   "DESCENT", "ROGUELITE EFFECT CHAIN", { "CHAIN", "RELICS", "RUN", "UNLOCKS", "OUTPUT" }, sk::ui::Emblem::stairs, 1, "BOOK III" }),
      typed (p), game (p), pit (p, game)
{
    setMap (pit);
    knob (pMix);
    knob (pIntensity);
    knob (pTone);
    knob (pWidth);
    knob (pOutput);

    custom (0, std::make_unique<ChainPanel> (p, game), 436);
    custom (1, std::make_unique<RelicPanel> (p, game), 436);
    custom (2, std::make_unique<RunPanel> (p, game), 360);
    custom (3, std::make_unique<UnlockPanel> (game), 436);

    heading (4, "OUTPUT");
    row (4, pOutput);
    row (4, pCeiling);
    row (4, pMix);
    outputSection (4);
    finish();
}

void DescentEditor::tick() {}

void DescentEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const auto& run = game.run;
    if (! run.started || run.sandbox)
    {
        labels.add ("MODE"); values.add (run.sandbox ? "Sandbox" : "No run");
        labels.add ("INSIGHT"); values.add (juce::String (game.meta.insight));
    }
    else
    {
        labels.add ("ACT"); values.add (roman (run.act + 1));
        labels.add ("FLOOR"); values.add (juce::String (run.floor + 1) + " / 8");
        labels.add ("BLOOD"); values.add (juce::String (run.hp));
        labels.add ("SOULS"); values.add (juce::String (run.souls));
    }
    rightLabel = "BPM";
    rightValue = juce::String (juce::roundToInt (game.view.bpm));
}
