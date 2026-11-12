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

    // The look of the Pit (2.0): a marbled ink ground (SkInk.h); on it, windows
    // of dark amber glass in a thin gold frame, thin monospace readouts, and
    // text with a shadow so it reads over the ink.
    const juce::Colour kInk (0xfff6e6c8), kInkDim (0xffc0a27a), kGilt (0xffe2b25a), kHot (0xffff7a32), kBloodCol (0xffd23a30);

    void window (juce::Graphics& g, juce::Rectangle<float> r, float alpha = 0.94f, bool hot = false, juce::Colour edge = kGilt, bool gems = true)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2614).withAlpha (alpha), r.getX(), r.getY(),
                                                 juce::Colour (0xff120b06).withAlpha (alpha), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (juce::Colour (0xffffd9a0).withAlpha (0.04f * alpha));                   // a sheen on the glass
        g.fillRoundedRectangle (r.reduced (3.0f).withHeight (juce::jmax (0.0f, r.getHeight() * 0.38f - 3.0f)), 1.5f);
        if (hot) { g.setColour (edge.withAlpha (0.12f)); g.fillRoundedRectangle (r.reduced (2.0f), 1.5f); }
        g.setColour (juce::Colours::black.withAlpha (0.55f * alpha));
        g.drawRoundedRectangle (r.expanded (0.5f), 2.5f, 1.0f);
        g.setColour (edge.withAlpha ((hot ? 1.0f : 0.7f) * alpha));
        g.drawRoundedRectangle (r.reduced (1.0f), 2.0f, hot ? 1.4f : 0.8f);
        if (! gems || r.getWidth() < 24.0f || r.getHeight() < 16.0f) return;
        for (auto p : { r.getTopLeft(), r.getTopRight(), r.getBottomLeft(), r.getBottomRight() })
        {
            const juce::Point<float> c (p.x + (p.x < r.getCentreX() ? 2.0f : -2.0f), p.y + (p.y < r.getCentreY() ? 2.0f : -2.0f));
            juce::Path d;
            d.addQuadrilateral (c.x, c.y - 2.4f, c.x + 2.4f, c.y, c.x, c.y + 2.4f, c.x - 2.4f, c.y);
            g.setColour (edge.brighter (0.35f).withAlpha (alpha));
            g.fillPath (d);
        }
    }

    // a soft dark strip behind text that sits on the ground
    void plate (juce::Graphics& g, juce::Rectangle<float> r, float alpha = 0.72f)
    {
        g.setColour (juce::Colour (0xff1a0f07).withAlpha (alpha));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (kGilt.withAlpha (0.35f * alpha));
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 0.7f);
    }

    juce::Font hud (float h) { return ink::hudFont (h); }

    void say (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Justification j, juce::Colour c, int lines = 1)
    {
        g.setColour (juce::Colours::black.withAlpha (0.75f * c.getFloatAlpha()));
        if (lines > 1) g.drawFittedText (s, r.translated (1.0f, 1.0f).toNearestInt(), j, lines, 0.85f);
        else g.drawText (s, r.translated (1.0f, 1.0f), j, false);
        g.setColour (c);
        if (lines > 1) g.drawFittedText (s, r.toNearestInt(), j, lines, 0.85f);
        else g.drawText (s, r, j, false);
    }

    // big numbers in battle: an outline all round
    void outlined (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (juce::Colour (0xff1a0a04).withAlpha (c.getFloatAlpha()));
        using P = juce::Point<float>;
        for (auto d : { P (-1.5f, 0.0f), P (1.5f, 0.0f), P (0.0f, -1.5f), P (0.0f, 1.5f), P (1.2f, 1.2f), P (-1.2f, 1.2f), P (1.2f, -1.2f), P (-1.2f, -1.2f) })
            g.drawText (s, r + d, juce::Justification::centred, false);
        g.setColour (c);
        g.drawText (s, r, juce::Justification::centred, false);
    }

    // a gauge in a thin gold frame
    void gauge (juce::Graphics& g, juce::Rectangle<float> r, float frac, juce::Colour a, juce::Colour b)
    {
        g.setColour (juce::Colour (0xff0a0603).withAlpha (0.9f));
        g.fillRoundedRectangle (r, 1.5f);
        const auto fill = r.reduced (1.5f).withWidth ((r.getWidth() - 3.0f) * juce::jlimit (0.0f, 1.0f, frac));
        if (fill.getWidth() > 0.0f)
        {
            g.setGradientFill (juce::ColourGradient (a, fill.getX(), fill.getY(), b, fill.getX(), fill.getBottom(), false));
            g.fillRoundedRectangle (fill, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.fillRect (fill.withHeight (1.0f).translated (0.0f, 1.0f));
        }
        g.setColour (kGilt.withAlpha (0.7f));
        g.drawRoundedRectangle (r, 1.5f, 0.8f);
    }

    // the HUD palette on amber glass (drawHudText)
    const ink::Palette& glassPal()
    {
        static const ink::Palette p = []
        {
            auto e = ink::Palette::ember();
            e.hud = juce::Colour (0xffeed2a0);
            e.hudDim = juce::Colour (0xffa4825a);
            return e;
        }();
        return p;
    }

    // a sprite as a picture, cached
    const juce::Image& spriteImage (int id)
    {
        static std::array<juce::Image, px::kNumSprites> cache;
        auto& img = cache[(size_t) juce::jlimit (0, px::kNumSprites - 1, id)];
        if (img.isNull())
        {
            const auto& s = px::sprite (id);
            img = juce::Image (juce::Image::ARGB, s.w, s.h, true, juce::SoftwareImageType());
            juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < s.h; ++y)
                for (int x = 0; x < s.w; ++x)
                    if (const auto c = s.px[(size_t) (y * s.w + x)]; c != 0)
                        bd.setPixelColour (x, y, juce::Colour (c));
        }
        return img;
    }

    // tint: a flat colour laid over the sprite's shape (a hit flash, a wound)
    void drawSprite (juce::Graphics& g, int id, juce::Point<float> centre, int scale, float alpha = 1.0f,
                     juce::Colour tint = juce::Colours::white, float tintAmt = 0.0f)
    {
        const auto& img = spriteImage (id);
        const int w = img.getWidth() * scale, h = img.getHeight() * scale;
        const int x = juce::roundToInt (centre.x - (float) w * 0.5f), y = juce::roundToInt (centre.y - (float) h * 0.5f);
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        g.setOpacity (alpha);
        g.drawImage (img, x, y, w, h, 0, 0, img.getWidth(), img.getHeight());
        if (tintAmt > 0.01f)
        {
            g.setColour (tint.withAlpha (juce::jlimit (0.0f, 1.0f, alpha * tintAmt)));
            g.drawImage (img, x, y, w, h, 0, 0, img.getWidth(), img.getHeight(), true);
        }
        g.setOpacity (1.0f);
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

    // where the fight stands in the Pit
    const juce::Point<float> kEnemyAt (330.0f, 170.0f), kYouAt (96.0f, 196.0f);

    // the Ear's octave bands a curse lives in (false: not a spectral curse)
    bool curseBands (int c, int& b0, int& b1)
    {
        switch (c)
        {
            case cBoom:  b0 = 0; b1 = 1; return true;
            case cMud:   b0 = 2; b1 = 3; return true;
            case cHarsh: b0 = 6; b1 = 7; return true;
            case cDull:  b0 = 8; b1 = 9; return true;
            default:     return false;
        }
    }

    int firstCurse (int mask) { for (int c = 0; c < kNumCurses; ++c) if (mask & (1 << c)) return c; return -1; }

    juce::String signedDb (float x) { return (x >= 0.0f ? "+" : "") + juce::String (x, 1) + " dB"; }

    // the measurement behind a curse, clean against your output, for the TELL
    void tellAxis (const Dsp::View& v, int c, juce::String& label, juce::String& clean, juce::String& out)
    {
        auto share = [] (float s) { return 10.0f * std::log10 (juce::jmax (1.0e-6f, s)); };
        switch (c)
        {
            case cBoom:  label = "LOW";     clean = signedDb (share (v.shareClean[0])); out = signedDb (share (v.shareOut[0])); break;
            case cMud:   label = "LOW-MID"; clean = signedDb (share (v.shareClean[1])); out = signedDb (share (v.shareOut[1])); break;
            case cHarsh: label = "PRES";    clean = signedDb (share (v.shareClean[3])); out = signedDb (share (v.shareOut[3])); break;
            case cDull:  label = "AIR";     clean = signedDb (share (v.shareClean[4])); out = signedDb (share (v.shareOut[4])); break;
            case cFlat: case cSpiky: label = "CREST"; clean = signedDb (v.crestClean); out = signedDb (v.crestOut); break;
            case cNarrow: label = "WIDTH";  clean = signedDb (v.widthClean); out = signedDb (v.widthOut); break;
            case cGated: label = "HOLES";   clean = juce::String (juce::roundToInt (v.holesClean * 100.0f)) + "%"; out = juce::String (juce::roundToInt (v.holesOut * 100.0f)) + "%"; break;
            default:     label = "LEVEL";   clean = signedDb (v.loudClean); out = signedDb (v.loudOut); break;
        }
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
        // (levels are not checked: a 1.x project has none yet, and the run writes them now)
        for (int i = 0; i < kNumParams; ++i)
            if (isRunParam (i) && ! (i >= pSlot0L && i <= pSlot5L) && std::abs (proc.getParam (i) - want[(size_t) i]) > tolerance (i))
            {
                run.sandbox = true;
                outsideNote = "The chain was changed while the window was closed (a preset or automation), so you are in Sandbox. RESUME RUN brings your run's chain back.";
                break;
            }
        if (! run.sandbox) syncParams();
    }
    // tell the engine where the fight stands (or that there is none)
    run.resync();
    forwardDsp();
}

DescentGame::~DescentGame()
{
    audition (nullptr);
    proc.state->state.setProperty ("run", juce::String (run.save()), nullptr);
}

juce::File DescentGame::progressFile() const { return userFolder().getChildFile ("progress.txt"); }

// slot types, levels and relics are whole numbers; amounts may round
float DescentGame::tolerance (int param)
{
    for (int s = 0; s < kSlots; ++s) if (param == slotAmount (s)) return 1.01f;
    return 0.5f;
}

void DescentGame::forwardDsp()
{
    size_t sent = 0;
    for (; sent < run.dsp.size(); ++sent)
    {
        const auto& c = run.dsp[sent];
        if (! proc.postEvent (c.type, c.a, c.b, c.c)) break;   // the queue is full: the rest go next tick
    }
    if (sent > 0) run.dsp.erase (run.dsp.begin(), run.dsp.begin() + (std::ptrdiff_t) sent);
}

void DescentGame::changed()
{
    syncParams();
    if (run.screen == scDead) claimInsight();   // a victory is claimed when you leave it (you may go deeper)
    forwardDsp();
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
        if (! isRunParam (i)) continue;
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
        if (! isRunParam (i)) continue;
        if (std::abs (proc.getParam (i) - written[(size_t) i]) > tolerance (i))
        {
            outsideNote = "The chain was changed from outside the run (a preset, automation or undo), so you are in Sandbox. RESUME RUN brings your run's chain back.";
            run.sandbox = true;
            run.resync();          // the curses leave
            forwardDsp();
            proc.state->state.setProperty ("run", juce::String (run.save()), nullptr);
            return;
        }
    }
}

void DescentGame::tick()
{
    proc.copyView (view);
    const int screenBefore = run.screen;
    bool any = false;

    if (inFight())
    {
        run.keepAlive();
        const int c = view.ear.count;
        if (lastEarCount >= 0 && c < lastEarCount) run.resync();   // the engine restarted: it forgot the fight
        // one fight beat per new reading of the Ear
        if (lastEarCount >= 0 && c != lastEarCount) { run.fightBeat (meta, view.ear); any = true; }
        lastEarCount = c;
    }
    else lastEarCount = view.ear.count;

    // Floor Clock: playing the song walks the map
    if (run.started && ! run.sandbox && run.floorClock && view.playing && run.screen == scMap)
    {
        const long bar = (long) std::floor (view.beats / 4.0f);
        if (lastBar >= 0 && bar != lastBar) { run.clockBar (meta); any = true; }
        lastBar = bar;
    }
    else lastBar = -1;

    if (any || run.screen != screenBefore) changed();
    else forwardDsp();
    watchOutside();
}

int DescentGame::invoke (int slot)
{
    if (! inFight()) return 0;
    proc.copyView (view);   // the freshest song position: Perfect is a tight window
    const int r = run.invoke (slot, (double) view.beats);
    changed();
    return r;
}

void DescentGame::sacrifice()
{
    run.sacrifice();
    changed();
}

void DescentGame::descendDeeper()
{
    run.descendDeeper (meta);
    changed();
}

void DescentGame::setFloorClock (bool on)
{
    run.floorClock = on;
    lastBar = -1;
    changed();
}

void DescentGame::newRun (bool daily, int startAct)
{
    claimInsight();   // the run that ended (a victory included) counts first, so a deeper start can open
    uint32_t seed = (uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) | 1u;
    if (daily)
    {
        const auto now = juce::Time::getCurrentTime();
        seed = (uint32_t) (now.getYear() * 10000 + (now.getMonth() + 1) * 100 + now.getDayOfMonth()) * 2654435761u;
    }
    const bool clock = run.floorClock;
    run.begin (seed, difficulty, daily, meta, startAct);
    run.floorClock = clock;   // a habit, not part of a run
    run.resync();             // no fight: the engine drops any curse left over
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
    run.resync();   // into Sandbox: the curses leave; back: the fight comes back
    changed();
}

void DescentGame::audition (const Rite* r)
{
    const int want = r != nullptr ? r->module : mEmpty;
    if (want == auditioning || (r == nullptr && auditioning < 0)) return;
    if (r == nullptr || run.sandbox)
    {
        if (proc.getParam (pPreviewT) > 0.5f) { proc.setParamFromUi (pPreviewT, 0.0f); proc.setParamFromUi (pPreviewA, 0.0f); proc.setParamFromUi (pPreviewL, 0.0f); }
        auditioning = -1;
        return;
    }
    proc.setParamFromUi (pPreviewT, (float) r->module);
    proc.setParamFromUi (pPreviewA, riteAmount (*r) * 100.0f);
    proc.setParamFromUi (pPreviewL, r->module >= kFirstCurse ? 0.0f : (float) (juce::jlimit (1, 3, r->level) - 1));
    auditioning = r->module;
}

void DescentGame::claimInsight()
{
    if (! run.started || run.insightClaimed || (run.screen != scDead && run.screen != scVictory)) return;
    run.insightClaimed = true;
    run.insightGained = run.insightEarned();
    meta.insight += run.insightGained;
    run.recordIn (meta);   // wins, the deepest floor, and the deeper descents this run opened
    progressFile().getParentDirectory().createDirectory();
    progressFile().replaceWithText (meta.save());
}

//==============================================================================
DescentPit::DescentPit (DescentProcessor& p, DescentGame& g) : MapBase (p), typed (p), game (g)
{
    inkSprites.build (64, 256);
    ink::Marble::Params mp;
    mp.scale = 2.2f; mp.speed = 0.03f; mp.swirl = 1.9f; mp.contrast = 1.35f; mp.level = 0.32f; mp.seed = 23u;
    marble.set (mp);
    ink::Lorenz::Params lp;
    lp.heads = 4; lp.trail = 260; lp.speed = 0.7f; lp.chaos = 0.12f;
    lorenz.set (lp);
    lorenz.reset (5u);
    lastEnemy = game.run.enemy;
}

bool DescentPit::Keys::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    const auto m = key.getModifiers();
    if (m.isCommandDown() || m.isAltDown() || m.isCtrlDown()) return false;
    int slot = -1;
    const auto ch = key.getTextCharacter();
    if (ch >= '1' && ch <= '6') slot = (int) (ch - '1');
    else if (key.getKeyCode() >= '1' && key.getKeyCode() <= '6') slot = key.getKeyCode() - '1';
    if (slot < 0 || ! pit.game.inFight()) return false;   // the host keeps its keys outside a fight
    pit.game.invoke (slot);
    return true;
}

juce::Rectangle<float> DescentPit::slotChip (int s)
{
    const float w = (540.0f - 16.0f - 112.0f - 5.0f * 4.0f) / 6.0f;
    return { 8.0f + (float) s * (w + 4.0f), 324.0f, w, 32.0f };
}

void DescentPit::bloomAt (juce::Point<float> at, float radius, float energy, float hue, float life, int tendrils)
{
    int slot = 0;
    float oldest = -1.0f;
    for (int i = 0; i < (int) blooms.size(); ++i)
    {
        if (! blooms[(size_t) i].b.alive()) { slot = i; break; }
        if (blooms[(size_t) i].b.age > oldest) { oldest = blooms[(size_t) i].b.age; slot = i; }
    }
    ink::Bloom::Params bp;
    bp.energy = energy; bp.hue = hue; bp.life = life; bp.tendrils = tendrils; bp.curl = 1.1f;
    bloomSeed = bloomSeed * 1664525u + 1013904223u;
    auto& b = blooms[(size_t) slot];
    b.b.start (bp, bloomSeed);
    b.at = at;
    b.radius = radius;
}

void DescentPit::sparkBurst (juce::Point<float> at, float radius, int n, float speed)
{
    for (int i = 0; i < n; ++i)
    {
        const float a = rnd.nextFloat() * ink::kTwoPi, r0 = radius * (0.6f + 0.4f * rnd.nextFloat());
        const float sp = speed * (0.4f + rnd.nextFloat());
        sparks.emit (at.x + std::cos (a) * r0, at.y + std::sin (a) * r0, std::cos (a) * sp, std::sin (a) * sp - 6.0f,
                     0.6f + rnd.nextFloat() * 0.9f, 1.0f + rnd.nextFloat() * 1.8f, rnd.nextFloat());
    }
}

void DescentPit::tick()
{
    game.tick();
    auto& run = game.run;
    const auto& v = game.view;
    const float beatSec = 60.0f / juce::jmax (30.0f, v.bpm);
    // what happened since the last frame becomes floating numbers, flashes and ink
    const float ex = kEnemyAt.x, ey = kEnemyAt.y - 50.0f, yx = kYouAt.x, yy = kYouAt.y - 36.0f;
    for (auto& f : run.fx)
    {
        switch (f.kind)
        {
            case fxHit:   floaters.push_back ({ juce::String (f.value), kInk, ex + rnd.nextFloat() * 30.0f - 15.0f, ey, 0.0f }); hitFlash = 1.0f; break;
            case fxCrit:  floaters.push_back ({ juce::String (f.value) + "!", juce::Colour (0xffffd040), ex, ey - 10.0f, 0.0f }); hitFlash = 1.0f; break;
            case fxHurt:  floaters.push_back ({ f.value > 0 ? "-" + juce::String (f.value) : juce::String ("WARDED"), juce::Colour (0xffff5a4a), yx, yy, 0.0f }); hurtFlash = 1.0f; break;
            case fxSurge:
                floaters.push_back ({ f.value > 0 ? "SURGE -" + juce::String (f.value) : juce::String ("SURGE!"), juce::Colour (0xffff3a2a), f.value > 0 ? yx : ex, (f.value > 0 ? yy : ey) - 14.0f, 0.0f });
                if (f.value > 0) hurtFlash = 1.0f;
                else bloomAt (kEnemyAt, 150.0f, 1.3f, -0.9f, 2.2f, 90);
                break;
            case fxWard:  floaters.push_back ({ "+" + juce::String (f.value) + " ward", juce::Colour (0xff9ac0ff), yx - 20.0f, yy + 56.0f, 0.0f }); break;
            case fxEnemyHeal: floaters.push_back ({ "+" + juce::String (f.value), juce::Colour (0xff7ad070), ex + 30.0f, ey + 10.0f, 0.0f }); break;
            case fxBless: floaters.push_back ({ juce::String ("BLESSED: ") + juce::String (kModuleNames[juce::jlimit (0, kNumModules - 1, f.value)]).fromFirstOccurrenceOf (": ", false, false),
                                                juce::Colour (0xfffff0b0), 270.0f, 110.0f, 0.0f }); blessFlash = 1.0f; break;
            case fxSacrifice: floaters.push_back ({ "SACRIFICE -" + juce::String (f.value), juce::Colour (0xffe0443a), yx, yy - 30.0f, 0.0f }); sacrificeFlash = 1.0f; break;
            case fxInvoke:
                if (juce::isPositiveAndBelow (f.value, kSlots)) game.invokeFlash[(size_t) f.value] = 1.0f;
                break;
            case fxPerfect:
                if (juce::isPositiveAndBelow (f.value, kSlots))
                {
                    game.invokeFlash[(size_t) f.value] = 1.0f;
                    game.perfectFlash[(size_t) f.value] = 1.0f;
                    const auto c = slotChip (f.value).getCentre();
                    floaters.push_back ({ "PERFECT", juce::Colour (0xffffe08a), c.x, c.y - 26.0f, 0.0f });
                    bloomAt (c, 46.0f, 0.9f, 0.8f, 0.9f, 40);   // a pop at the slot
                }
                break;
            case fxParry:   floaters.push_back ({ "PARRY!", juce::Colour (0xffffe08a), yx, yy - 18.0f, 0.0f }); parryFlash = 1.0f; break;
            case fxParried: floaters.push_back ({ "PARRIED", juce::Colour (0xffffe08a), ex, ey - 22.0f, 0.0f });
                            bloomAt (kEnemyAt, 95.0f, 0.5f, 0.7f, 1.6f, 48); break;
            case fxCurse:
            {
                // the curse lands: the ink blooms, its tendrils reach out (energy: depth and what leaks)
                const float energy = juce::jlimit (0.25f, 1.4f, (float) run.f.depth * (0.6f + 0.6f * juce::jmin (1.5f, v.leakage)));
                bloomAt (kEnemyAt, 130.0f, energy, -0.35f, juce::jlimit (1.2f, 5.0f, beatSec * 4.0f * 1.15f), 84);
                curseFlash = 1.0f;
                break;
            }
            case fxPhase:
                phaseFlash = 1.0f; phaseShown = f.value;
                bloomAt (kEnemyAt, 160.0f, 1.4f, -0.8f, 2.6f, 96);
                break;
            case fxEscape:
                banner = "THE " + juce::String (lastEnemy >= 0 ? kEnemies[lastEnemy].name : "ENEMY").toUpperCase() + " GOT AWAY   -" + juce::String (f.value) + " BLOOD";
                bannerCol = juce::Colour (0xffff7a5a); bannerAge = 0.0f;
                bloomAt (kEnemyAt, 80.0f, 0.45f, -1.0f, 1.4f, 30);
                hurtFlash = 1.0f;
                break;
            case fxUnravel:
                if (juce::isPositiveAndBelow (f.value, (int) run.chain.size()))
                {
                    const auto c = slotChip (f.value).getCentre();
                    floaters.push_back ({ "UNRAVELLED", juce::Colour (0xffc890ff), c.x, c.y - 26.0f, 0.0f });
                }
                break;
            case fxEnrage:  floaters.push_back ({ "ENRAGED x" + juce::String (f.value), juce::Colour (0xffff5030), ex, ey - 34.0f, 0.0f }); break;
            case fxNoResolve: noResolveFlash = 1.0f; floaters.push_back ({ "NO RESOLVE", juce::Colour (0xffff8a6a), 270.0f, 86.0f, 0.0f }); break;
            case fxCured:
                floaters.push_back ({ "CURED", juce::Colour (0xffffe08a), ex + 40.0f, ey + 16.0f, 0.0f });
                cureFlash = 1.0f;
                sparkBurst (kEnemyAt, 46.0f + 70.0f * curseHeat, 26, 60.0f);   // the curse breaks into sparks
                break;
            case fxWin:
                // the cleanse flourish: a gold bloom, the curse's ink scatters
                bloomAt (kEnemyAt, 170.0f, 1.45f, 1.0f, 3.2f, 96);
                sparkBurst (kEnemyAt, 40.0f + 80.0f * curseHeat, 70, 110.0f);
                curseHeat *= 0.3f;
                break;
            default: break;
        }
    }
    run.fx.clear();
    if (run.enemy >= 0) lastEnemy = run.enemy;

    const float dt = 1.0f / 30.0f;
    for (auto& f : floaters) { f.age += dt; f.y -= 22.0f * dt; }
    floaters.erase (std::remove_if (floaters.begin(), floaters.end(), [] (const Floater& f) { return f.age > 1.4f; }), floaters.end());
    auto fade = [dt] (float& x, float rate) { x = juce::jmax (0.0f, x - dt * rate); };
    fade (hurtFlash, 3.0f); fade (hitFlash, 4.0f); fade (sacrificeFlash, 1.5f); fade (blessFlash, 1.2f);
    fade (parryFlash, 1.6f); fade (curseFlash, 2.5f); fade (phaseFlash, 0.6f); fade (noResolveFlash, 2.5f); fade (cureFlash, 2.0f);
    for (auto& x : game.invokeFlash) fade (x, 2.0f);
    for (auto& x : game.perfectFlash) fade (x, 1.5f);
    bannerAge += dt;
    pulse = (float) (v.beats - std::floor (v.beats));

    // the curse's body follows its depth and what leaks through; as your chain cures it, it recedes in sparks
    float target = 0.0f;
    if (game.inFight() && v.fight)
    {
        float d = 0.0f;
        for (auto x : v.curseDepth) d = juce::jmax (d, x);
        target = juce::jlimit (0.0f, 1.0f, d * (0.3f + 0.7f * juce::jmin (1.0f, v.leakage)));
    }
    const float prev = curseHeat;
    curseHeat += (target - curseHeat) * (target > curseHeat ? 0.12f : 0.05f);
    if (prev - curseHeat > 0.002f)
        sparkBurst (kEnemyAt, 46.0f + 70.0f * curseHeat, juce::jmin (4, 1 + (int) ((prev - curseHeat) * 300.0f)), 40.0f);

    // the ink moves
    inkClock += dt;
    for (auto& b : blooms) b.b.step (dt);
    sparks.step (dt, 1.3f, -10.0f);
    if (! groundLight() && isShowing()) lorenz.step (dt);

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
    window (g, r, enabled ? 0.95f : 0.6f, over, primary ? kGilt.brighter (0.25f) : kGilt.withMultipliedSaturation (0.5f), r.getHeight() > 26.0f);
    if (primary && enabled)
    {
        g.setColour (kGilt.withAlpha (over ? 0.16f : 0.08f));
        g.fillRoundedRectangle (r.reduced (2.0f), 2.0f);
    }
    g.setFont (skc::sans (11.5f, true));
    say (g, text, r.reduced (6.0f, 2.0f), juce::Justification::centred, enabled ? kInk : kInkDim.withAlpha (0.55f), 2);
    if (enabled) hots.push_back ({ r, std::move (act), {} });
}

void DescentPit::riteCard (juce::Graphics& g, juce::Rectangle<float> r, const Rite& rite, const juce::String& footer, std::function<void()> act, bool enabled)
{
    const bool over = enabled && r.contains (mouse);
    const int fam = familyOf (rite.module);
    window (g, over ? r.translated (0.0f, -3.0f) : r, enabled ? 0.95f : 0.62f, over, over ? kGilt.brighter (0.3f) : rarityColour (rite.rarity).interpolatedWith (kGilt, 0.45f));
    if (over) r = r.translated (0.0f, -3.0f);
    auto in = r.reduced (9.0f, 9.0f);
    // the family's gem
    {
        const auto c = juce::Point<float> (r.getRight() - 13.0f, r.getY() + 13.0f);
        juce::Path d; d.addQuadrilateral (c.x, c.y - 5.0f, c.x + 5.0f, c.y, c.x, c.y + 5.0f, c.x - 5.0f, c.y);
        g.setColour (familyColour (fam)); g.fillPath (d);
        g.setColour (juce::Colours::white.withAlpha (0.5f)); g.fillEllipse (c.x - 2.0f, c.y - 3.0f, 2.0f, 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.strokePath (d, juce::PathStrokeType (1.0f));
    }
    const float a = enabled ? 1.0f : 0.55f;
    g.setFont (skc::sans (13.0f, true));
    say (g, kModuleNames[rite.module], in.removeFromTop (34.0f).withTrimmedRight (12.0f), juce::Justification::topLeft, kInk.withAlpha (a), 2);
    g.setFont (skc::sans (10.5f, true));
    say (g, juce::String (rite.module >= kFirstCurse ? "Blessing" : kRarityNames[rite.rarity]) + "  ·  " + kFamilyNames[fam], in.removeFromTop (16.0f),
         juce::Justification::left, rarityColour (rite.rarity).brighter (0.2f).withAlpha (a));
    g.setColour (kGilt.withAlpha (0.3f * a));
    g.fillRect (in.removeFromTop (5.0f).withHeight (1.0f).translated (0.0f, 2.0f));
    g.setFont (skc::sans (10.5f));
    say (g, moduleBlurb (rite.module), in.removeFromTop (30.0f), juce::Justification::topLeft, kInkDim.withAlpha (a), 2);
    say (g, statLine (rite.module), in.removeFromTop (16.0f), juce::Justification::left, familyColour (fam).brighter (0.25f).withAlpha (a));
    if (footer.isNotEmpty())
    {
        g.setFont (skc::sans (10.5f, true));
        say (g, footer, in.removeFromBottom (28.0f), juce::Justification::bottomLeft, kGilt.withAlpha (a), 2);
    }
    if (enabled) hots.push_back ({ r, std::move (act), [this, rite] { game.audition (&rite); } });
}

void DescentPit::relicCard (juce::Graphics& g, juce::Rectangle<float> r, int relic, const juce::String& footer, std::function<void()> act, bool enabled)
{
    const bool over = enabled && relic >= 0 && r.contains (mouse);
    if (over) r = r.translated (0.0f, -3.0f);
    window (g, r, enabled ? 0.95f : 0.62f, over, kGilt.brighter (over ? 0.3f : 0.0f));
    const float a = enabled ? 1.0f : 0.55f;
    auto in = r.reduced (9.0f, 9.0f);
    g.setFont (skc::title (12.5f));
    say (g, relic >= 0 ? kRelics[relic].name : "Sold out", in.removeFromTop (20.0f), juce::Justification::topLeft, kGilt.withAlpha (a));
    g.setColour (kGilt.withAlpha (0.3f * a));
    g.fillRect (in.removeFromTop (5.0f).withHeight (1.0f).translated (0.0f, 1.0f));
    g.setFont (skc::sans (10.5f));
    if (relic >= 0) say (g, kRelics[relic].text, in.removeFromTop (58.0f), juce::Justification::topLeft, kInkDim.withAlpha (a), 4);
    if (relic >= 0 && relic <= rCandle) say (g, "changes the sound", in.removeFromTop (14.0f), juce::Justification::left, juce::Colour (0xffffc070).withAlpha (a));
    if (footer.isNotEmpty()) { g.setFont (skc::sans (10.5f, true)); say (g, footer, in.removeFromBottom (16.0f), juce::Justification::bottomLeft, kInk.withAlpha (a)); }
    if (enabled && relic >= 0) hots.push_back ({ r, std::move (act), {} });
}

void DescentPit::message (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& m = game.run.message;
    if (m.empty()) return;
    g.setFont (skc::sans (11.0f));
    const juce::String s (m);
    const float tw = juce::jmin (r.getWidth(), (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), s) + 16.0f);
    plate (g, r.withWidth (tw).expanded (0.0f, 1.0f), 0.6f);
    say (g, s, r.reduced (8.0f, 0.0f), juce::Justification::centredLeft, kInkDim);
}

void DescentPit::title (juce::Graphics& g, const juce::String& text, float y, float size, juce::Colour c)
{
    g.setFont (skc::title (size));
    const auto row = juce::Rectangle<float> (0.0f, y, (float) getWidth(), size * 1.4f);
    const float tw = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text) + size * 2.0f;
    plate (g, row.withSizeKeepingCentre (juce::jmin ((float) getWidth() - 8.0f, tw), size * 1.5f), 0.62f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    using P = juce::Point<float>;
    for (auto d : { P (0.0f, 2.0f), P (2.0f, 0.0f), P (-2.0f, 0.0f), P (0.0f, -1.0f) })
        g.drawText (text, row + d, juce::Justification::centred, false);
    g.setColour (c);
    g.drawText (text, row, juce::Justification::centred, false);
}

void DescentPit::subtitle (juce::Graphics& g, const juce::String& text, float y)
{
    g.setFont (skc::sans (11.0f));
    const float tw = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text) + 20.0f;
    const auto row = juce::Rectangle<float> (0.0f, y, (float) getWidth(), 16.0f);
    plate (g, row.withSizeKeepingCentre (juce::jmin ((float) getWidth() - 8.0f, tw), 17.0f), 0.55f);
    say (g, text, row, juce::Justification::centred, kInkDim);
}

//------------------------------------------------------------------------------
// The ground behind every screen: marbled ink, warm gold light in the rooms
// and the fights, ember dark with the Lorenz attractor on the map and idle.
bool DescentPit::groundLight() const
{
    const auto& run = game.run;
    if (run.sandbox || ! run.started) return false;
    return run.screen != scMap && run.screen != scDead;
}

void DescentPit::adapt (float ms)
{
    // as ink::Backdrop does: step quality down fast when painting runs over, back up slowly
    avgMs = avgMs * 0.85f + ms * 0.15f;
    if (avgMs > budgetMs) { underCount = 0; if (++overCount >= 6 && q.level < 3) { ++q.level; overCount = 0; marbleDirty = true; } }
    else if (avgMs < budgetMs * 0.45f) { overCount = 0; if (++underCount >= 90 && q.level > 0) { --q.level; underCount = 0; marbleDirty = true; } }
    else { overCount = 0; underCount = 0; }
}

void DescentPit::drawCurseBody (juce::Graphics& g, const ink::Palette& pal)
{
    const float h = curseHeat;
    const float cx = kEnemyAt.x, cy = kEnemyAt.y;
    // a faint hot core even when no curse is on: the figure stands in it
    ink::glow (g, inkSprites.glow, cx, cy, 70.0f, pal.hot.withAlpha (0.45f));
    if (h < 0.01f) return;
    const float R = 46.0f + 74.0f * h, t = (float) time;
    ink::glowRotated (g, inkSprites.fur, cx, cy, R * 1.2f, t * 0.07f, pal.deep.withAlpha (juce::jlimit (0.0f, 1.0f, 0.8f * h)));
    if (q.furLayers() > 1)
        ink::glowRotated (g, inkSprites.fur, cx, cy, R * 0.92f, -t * 0.05f + 1.3f, pal.amber.withAlpha (juce::jlimit (0.0f, 1.0f, 0.6f * h)));
    ink::glow (g, inkSprites.glow, cx, cy, R * 0.62f, pal.gold.withAlpha (juce::jlimit (0.0f, 1.0f, 0.5f * h)));
    ink::glow (g, inkSprites.glow, cx, cy, R * 0.3f, pal.hot.withAlpha (juce::jlimit (0.0f, 1.0f, 0.45f + 0.5f * h)));
}

void DescentPit::drawFigures (juce::Graphics& g, const ink::Palette& pal)
{
    auto& run = game.run;
    const int screen = run.sandbox ? -1 : (run.started ? run.screen : -2);
    const float t = (float) time;
    switch (screen)
    {
        case scFight:
        {
            if (run.enemy < 0) break;
            const float lungeYou = std::sin (hitFlash * juce::MathConstants<float>::pi) * 16.0f;
            const float lungeThem = std::sin (hurtFlash * juce::MathConstants<float>::pi) * 16.0f;
            // you: a soft glow under you, a gold ring when you parry
            ink::glow (g, inkSprites.glow, kYouAt.x, kYouAt.y + 4.0f, 46.0f, pal.hot.withAlpha (0.35f));
            if (parryFlash > 0.0f)
            {
                const float rr = 30.0f + 22.0f * (1.0f - parryFlash);
                g.setColour (juce::Colour (0xffffe08a).withAlpha (parryFlash));
                g.drawEllipse (kYouAt.x - rr, kYouAt.y - rr, rr * 2.0f, rr * 2.0f, 2.0f);
            }
            if (run.frenzy > 0) ink::glow (g, inkSprites.glow, kYouAt.x, kYouAt.y, 52.0f, juce::Colour (0xffff3020).withAlpha (0.25f * (float) run.frenzy));
            drawSprite (g, px::sprCultist, { kYouAt.x + lungeYou, kYouAt.y }, 2, 1.0f, juce::Colour (0xffff2a1a), hurtFlash * 0.7f);
            // the enemy at the bloom's white-hot core
            const auto& e = kEnemies[run.enemy];
            const float bob = std::sin (t * 2.2f) * 2.0f;
            const float shake = std::sin (t * 60.0f) * 3.0f * hitFlash;
            if (e.tier > 0)
                ink::glow (g, inkSprites.glow, kEnemyAt.x, kEnemyAt.y, e.tier == 2 ? 96.0f : 74.0f,
                           (e.kind == kHero ? juce::Colour (0xfffff0b0) : juce::Colour (0xffff4020)).withAlpha (e.tier == 2 ? 0.5f : 0.3f));
            drawSprite (g, px::sprEnemy0 + run.enemy, { kEnemyAt.x - lungeThem + shake, kEnemyAt.y + bob }, 3, 1.0f, juce::Colours::white, hitFlash * 0.75f);
            break;
        }
        case scAltar:
            ink::glow (g, inkSprites.glow, 270.0f, 176.0f, 90.0f, pal.hot.withAlpha (0.6f));
            drawSprite (g, px::sprAltar, { 270.0f, 176.0f }, 3);
            break;
        case scMarket:
            ink::glow (g, inkSprites.glow, 62.0f, 316.0f, 60.0f, pal.hot.withAlpha (0.4f));
            drawSprite (g, px::sprMerchant, { 62.0f, 316.0f }, 3);
            break;
        case scVictory:
            ink::glow (g, inkSprites.glow, 270.0f, 290.0f, 70.0f, pal.hot.withAlpha (0.6f));
            drawSprite (g, px::sprCultist, { 270.0f, 290.0f }, 2);
            break;
        case -2:   // the start: the cultist over the pit
            ink::glow (g, inkSprites.glow, 270.0f, 200.0f, 80.0f, pal.gold.withAlpha (0.35f));
            drawSprite (g, px::sprCultist, { 270.0f, 200.0f }, 2);
            break;
        default: break;
    }
}

void DescentPit::drawGround (juce::Graphics& g)
{
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    const auto b = getLocalBounds().toFloat();
    const bool light = groundLight();
    if (light != lastLight) { lastLight = light; marbleDirty = true; }
    const ink::Palette& pal = light ? warm : ember;
    const auto& run = game.run;
    g.fillAll (pal.bg);
    if (b.getWidth() < 8.0f || b.getHeight() < 8.0f) return;

    // marble, low-res and upscaled; it drifts slowly, so it is refreshed every few frames
    {
        const int cell = q.marbleCell();
        const int w = juce::jlimit (4, 96, (int) (b.getWidth() / (float) cell));
        const int h = juce::jlimit (3, 64, (int) (b.getHeight() / (float) cell));
        if (marbleDirty || ++marbleFrame >= 2 + q.level || marbleImg.getWidth() != w || marbleImg.getHeight() != h)
        {
            marbleFrame = 0; marbleDirty = false;
            ink::renderMarbleImage (marbleImg, marbleBuf.data(), w, h, marble, inkClock, b.getWidth() / b.getHeight(), pal);
        }
        ink::drawMarble (g, marbleImg, b, light ? 1.0f : 0.6f);
    }

    // the attractor on the dark screens
    if (! light)
    {
        const bool start = ! run.sandbox && ! run.started;
        const float level = start ? 0.75f : (run.sandbox ? 0.5f : (run.screen == scDead ? 0.25f : 0.28f));
        const auto area = start ? b.withTrimmedTop (30.0f) : b.reduced (30.0f, 20.0f);
        ink::drawLorenz (g, lorenz, area, pal, inkSprites, q, level, &scratch);
    }

    if (light && run.screen == scFight && ! run.sandbox) drawCurseBody (g, pal);
    for (auto& s : blooms)
        if (s.b.alive()) ink::drawBloom (g, s.b, s.at, s.radius, pal, inkSprites, q, &scratch);

    // sparks: dark embers on the light ground, bright on the dark
    const bool sg = q.sparkGlow();
    for (int i = 0; i < sparks.count(); ++i)
    {
        const auto& s = sparks[i];
        const float a = ink::ParticlePool<192>::fade (s);
        const juce::Colour c = light ? pal.deep.interpolatedWith (pal.amber, s.heat) : pal.gold.interpolatedWith (pal.hot, s.heat);
        if (sg && s.size > 1.5f) ink::glow (g, inkSprites.glow, s.x, s.y, s.size * 3.0f, pal.gold.withAlpha (a * 0.35f));
        g.setColour (c.withAlpha (a));
        g.fillRect (s.x - s.size * 0.5f, s.y - s.size * 0.5f, s.size, s.size);
    }

    drawFigures (g, pal);

    // grades
    if (run.started && ! run.sandbox && run.screen == scDead) { g.setColour (juce::Colour (0xff5a0a06).withAlpha (0.35f)); g.fillAll(); }
    if (run.started && ! run.sandbox && run.screen == scVictory) { g.setColour (juce::Colour (0xfffff0c0).withAlpha (0.12f)); g.fillAll(); }

    adapt ((float) (juce::Time::getMillisecondCounterHiRes() - t0));
}

//------------------------------------------------------------------------------
void DescentPit::drawHeader (juce::Graphics& g)
{
    const auto& run = game.run;
    window (g, { 4.0f, 3.0f, (float) getWidth() - 8.0f, 25.0f }, 0.9f, false, kGilt, false);
    g.setFont (skc::title (12.0f));
    say (g, juce::String ("ACT ") + roman (run.act + 1) + "  ·  " + juce::String (kActNames[run.act]).toUpperCase()
            + (run.screen == scFight || run.screen == scMap ? "  ·  FLOOR " + juce::String (juce::jmax (1, run.floor + 1)) : juce::String()),
         { 14.0f, 6.0f, 280.0f, 18.0f }, juce::Justification::centredLeft, kGilt);
    const juce::Rectangle<float> bar (300.0f, 10.0f, 120.0f, 11.0f);
    gauge (g, bar, (float) run.hp / (float) juce::jmax (1, run.maxHp), juce::Colour (0xffe8503c), juce::Colour (0xff8a1418));
    g.setFont (skc::sans (10.0f, true));
    say (g, juce::String (run.hp) + " / " + juce::String (run.maxHp) + " BLOOD", bar.withY (bar.getY() - 0.5f), juce::Justification::centred, kInk);
    g.setFont (skc::sans (10.5f, true));
    say (g, juce::String (run.souls) + " SOULS", { 430.0f, 6.0f, (float) getWidth() - 444.0f, 18.0f }, juce::Justification::centredRight, juce::Colour (0xffffd08a));
}

void DescentPit::drawMap (juce::Graphics& g)
{
    const auto& run = game.run;
    auto nodePos = [this] (int f, const Node& n) { return juce::Point<float> (40.0f + n.x * ((float) getWidth() - 80.0f), 52.0f + (float) f * 37.0f); };
    // the paths
    for (int f = 0; f + 1 < (int) run.map.size(); ++f)
        for (int k = 0; k < (int) run.map[(size_t) f].size(); ++k)
            for (int l : run.map[(size_t) f][(size_t) k].links)
            {
                const auto a = nodePos (f, run.map[(size_t) f][(size_t) k]), b = nodePos (f + 1, run.map[(size_t) f + 1][(size_t) l]);
                const bool taken = f + 1 < (int) run.path.size() && run.path[(size_t) f] == k && run.path[(size_t) f + 1] == l;
                juce::Path p; p.startNewSubPath (a); p.lineTo (b);
                if (taken)
                {
                    g.setColour (kGilt.withAlpha (0.25f)); g.strokePath (p, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    g.setColour (kGilt); g.strokePath (p, juce::PathStrokeType (2.0f));
                }
                else
                {
                    juce::Path d; const float dash[] = { 2.0f, 5.0f };
                    juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createDashedStroke (d, p, dash, 2);
                    g.setColour (kInkDim.withAlpha (0.45f)); g.fillPath (d);
                }
            }
    // the rooms
    juce::String hoverName; juce::Point<float> hoverAt;
    for (int f = 0; f < (int) run.map.size(); ++f)
        for (int k = 0; k < (int) run.map[(size_t) f].size(); ++k)
        {
            const auto& n = run.map[(size_t) f][(size_t) k];
            const auto c = nodePos (f, n);
            const bool can = run.canGo (f, k);
            const bool here = f == run.floor && k == run.at;
            const bool visited = f < (int) run.path.size() && run.path[(size_t) f] == k;
            const float r = n.type == roomBoss ? 17.0f : 14.0f;
            const auto box = juce::Rectangle<float> (c.x - r, c.y - r, 2.0f * r, 2.0f * r);
            if (can)
            {
                const float p = 0.5f + 0.5f * std::sin ((float) time * 4.0f);
                g.setColour (kGilt.withAlpha (0.10f + 0.14f * p));
                g.fillEllipse (box.expanded (5.0f + 2.0f * p));
            }
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2614), c.x, box.getY(), juce::Colour (0xff120b06), c.x, box.getBottom(), false));
            g.fillEllipse (box);
            g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawEllipse (box.expanded (0.5f), 1.0f);
            g.setColour (here ? juce::Colour (0xffff7a5a) : (can ? kGilt.brighter (0.3f) : (visited ? kGilt : kGilt.withAlpha (0.35f))));
            g.drawEllipse (box.reduced (1.0f), here || can ? 1.8f : 1.0f);
            drawSprite (g, px::sprIconFight + n.type, c, 2, can || here ? 1.0f : (visited ? 0.75f : 0.4f));
            if (can)
            {
                const auto rr = box.expanded (4.0f);
                hots.push_back ({ rr, [this, f, k] { game.run.go (f, k, game.meta); game.changed(); }, {} });
                if (rr.contains (mouse)) { hoverName = juce::String (kRoomNames[n.type]).toUpperCase(); hoverAt = c + juce::Point<float> (r + 6.0f, -10.0f); }
            }
        }
    if (hoverName.isNotEmpty())
    {
        g.setFont (skc::sans (11.0f, true));
        const float tw = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), hoverName) + 18.0f;
        auto r = juce::Rectangle<float> (hoverAt.x, hoverAt.y, tw, 20.0f);
        if (r.getRight() > (float) getWidth() - 4.0f) r.setX (hoverAt.x - tw - 2.0f * 20.0f);
        window (g, r, 0.95f, false, kGilt, false);
        say (g, hoverName, r, juce::Justification::centred, kInk);
    }
    g.setFont (skc::sans (10.0f));
    say (g, run.floorClock ? "floor clock: the song walks you down" : "you go down: pick a lit room", { (float) getWidth() - 220.0f, 34.0f, 210.0f, 14.0f },
         juce::Justification::centredRight, kInkDim);
    message (g, { 12.0f, (float) getHeight() - 22.0f, (float) getWidth() - 24.0f, 18.0f });
}

//------------------------------------------------------------------------------
// The fight: the intent card, Resolve, the enemy, the Ear, the curses, the
// tell, and your chain's slots (click or keys 1-6 to invoke).
void DescentPit::drawIntent (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& run = game.run;
    const auto& d = run.curseDef();
    const auto& nx = run.f.next;
    const bool boss = d.phases > 1;
    window (g, r, 0.9f, run.f.parryNext, run.f.parryNext ? juce::Colour (0xffffe08a) : (boss ? juce::Colour (0xffe0604a) : kGilt), false);
    auto in = r.reduced (9.0f, 6.0f);
    auto top = in.removeFromTop (11.0f);
    g.setFont (hud (8.0f).withExtraKerningFactor (0.25f));
    g.setColour (kInkDim);
    const int wait = run.beatsToAttack();
    g.drawText (juce::String ("NEXT BAR") + (wait > 0 ? "  ·  IN " + juce::String (wait) + (wait == 1 ? " BEAT" : " BEATS") : juce::String()),
                top, juce::Justification::centredLeft, false);
    if (boss)
    {
        g.setColour (juce::Colour (0xffff8a6a));
        g.drawText ("PHASE " + juce::String (run.f.phase + 1) + "/" + juce::String (d.phases), top, juce::Justification::centredRight, false);
    }
    // the intent: curse name and multiplier
    const auto text = juce::String (Run::intentText (nx));
    const juce::Colour hotC = nx.mul >= 2.9f ? juce::Colour (0xffff4a2a) : (nx.mul >= 1.9f ? kHot : juce::Colour (0xffffa25a));
    g.setFont (hud (text.length() > 16 ? 11.0f : 15.0f));
    g.setColour (nx.move == mvApproach ? kInkDim : hotC);
    g.drawText (text, in.removeFromTop (22.0f), juce::Justification::centredLeft, true);
    // what it sounds like
    juce::String blurb;
    const int c0 = firstCurse (nx.mask);
    if (nx.move == mvApproach) blurb = juce::String (kEnemies[run.enemy].line);
    else if (nx.move != mvCurse && nx.move != mvHeavy) blurb = juce::String (kMoveNames[nx.move]) + (c0 >= 0 ? juce::String ("  ·  ") + kCurseBlurbs[c0] : juce::String());
    else if (c0 >= 0) blurb = kCurseBlurbs[c0];
    if (d.neverMisses) blurb += "  ·  never misses";
    g.setFont (hud (7.5f));
    g.setColour (kInkDim);
    auto last = in.removeFromTop (12.0f);
    if (run.f.parryNext)
    {
        g.setColour (juce::Colour (0xffffe08a));
        g.setFont (hud (8.5f).withExtraKerningFactor (0.2f));
        g.drawText ("PARRIED", last, juce::Justification::centredRight, false);
        last = last.withTrimmedRight (54.0f);
        g.setFont (hud (7.5f));
        g.setColour (kInkDim);
    }
    g.drawText (blurb, last, juce::Justification::centredLeft, true);
}

void DescentPit::drawResolve (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& run = game.run;
    window (g, r, 0.85f, false, kGilt, false);
    g.setFont (hud (7.5f).withExtraKerningFactor (0.45f));
    g.setColour (kInkDim);
    g.drawText ("RESOLVE", r.withHeight (16.0f).translated (0.0f, 3.0f), juce::Justification::centred, false);
    const float shake = std::sin ((float) time * 60.0f) * 3.0f * noResolveFlash;
    const float d = 13.0f, gap = 20.0f, x0 = r.getCentreX() - gap - d * 0.5f + shake, y = r.getY() + 20.0f;
    for (int k = 0; k < Run::kMaxResolve; ++k)
    {
        const auto pr = juce::Rectangle<float> (x0 + (float) k * gap, y, d, d);
        if (k < run.f.resolve)
        {
            ink::glow (g, inkSprites.glow, pr.getCentreX(), pr.getCentreY(), d * 1.1f, kHot.withAlpha (0.35f));
            g.setColour (juce::Colour (0xffe8762a)); g.fillEllipse (pr);
            g.setColour (juce::Colour (0xffffd0a0).withAlpha (0.6f)); g.fillEllipse (pr.reduced (4.0f).translated (-1.0f, -1.5f));
        }
        g.setColour (noResolveFlash > 0.0f ? juce::Colour (0xffff4a3a).interpolatedWith (kGilt, 1.0f - noResolveFlash) : kGilt.withAlpha (0.85f));
        g.drawEllipse (pr, 1.2f);
    }
    // the beat: invoke while the marker is in a gold zone for a Perfect
    const auto track = juce::Rectangle<float> (r.getX() + 10.0f, r.getY() + 42.0f, r.getWidth() - 20.0f, 4.0f);
    g.setColour (juce::Colour (0xff0a0603)); g.fillRect (track);
    const float zw = (float) Run::kPerfectWindow * track.getWidth();
    g.setColour (kGilt.withAlpha (0.55f));
    g.fillRect (track.withWidth (zw));
    g.fillRect (track.withLeft (track.getRight() - zw));
    const bool inWin = juce::jmin (pulse, 1.0f - pulse) <= (float) Run::kPerfectWindow;
    const float mx = track.getX() + pulse * track.getWidth();
    g.setColour (inWin ? juce::Colour (0xfffff4dc) : kHot);
    g.fillRect (mx - 1.0f, track.getY() - 3.0f, 2.0f, track.getHeight() + 6.0f);
    g.setFont (hud (6.5f));
    g.setColour (kInkDim.withAlpha (0.8f));
    g.drawText ("KEYS 1-6 INVOKE", track.translated (0.0f, 6.0f).withHeight (10.0f), juce::Justification::centred, false);
}

void DescentPit::drawEnemyCard (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& run = game.run;
    const auto& e = kEnemies[run.enemy];
    window (g, r, 0.9f, false, e.tier == 2 ? juce::Colour (0xffe0604a) : kGilt, false);
    auto in = r.reduced (9.0f, 6.0f);
    g.setFont (hud (10.0f).withExtraKerningFactor (0.15f));
    g.setColour (e.tier == 2 ? juce::Colour (0xffff8a6a) : (e.tier == 1 ? kGilt : kInk));
    g.drawText (juce::String (e.name).toUpperCase(), in.removeFromTop (13.0f), juce::Justification::centredLeft, true);
    const auto hb = in.removeFromTop (10.0f).withTrimmedTop (1.0f);
    gauge (g, hb, (float) run.enemyHp / (float) juce::jmax (1, run.enemyMaxHp), juce::Colour (0xffe8823a), juce::Colour (0xff9a3a10));
    g.setFont (hud (7.5f));
    g.setColour (kInk);
    g.drawText (juce::String (juce::jmax (0, run.enemyHp)) + " / " + juce::String (run.enemyMaxHp), hb, juce::Justification::centred, false);
    in.removeFromTop (3.0f);
    auto lab = in.removeFromTop (10.0f);
    g.setFont (hud (7.0f).withExtraKerningFactor (0.35f));
    g.setColour (kInkDim);
    g.drawText ("YOUR BLOOD", lab, juce::Justification::centredLeft, false);
    g.setColour (juce::Colour (0xffa8c8ff));
    g.drawText ("WARD " + juce::String (run.ward), lab, juce::Justification::centredRight, false);
    const auto bb = in.removeFromTop (9.0f);
    gauge (g, bb, (float) run.hp / (float) juce::jmax (1, run.maxHp), juce::Colour (0xffe8403c), juce::Colour (0xff7a1014));
    g.setFont (hud (7.0f));
    g.setColour (kInk);
    g.drawText (juce::String (run.hp) + " / " + juce::String (run.maxHp), bb, juce::Justification::centred, false);
}

void DescentPit::drawEar (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& v = game.view;
    const auto& run = game.run;
    window (g, r, 0.9f, false, kGilt, false);
    const auto head = r.reduced (9.0f, 5.0f).withHeight (12.0f);
    g.setFont (hud (8.5f).withExtraKerningFactor (0.35f));
    g.setColour (kGilt);
    g.drawText ("THE EAR", head, juce::Justification::centredLeft, false);
    g.setFont (hud (7.0f));
    g.setColour (kInkDim);
    g.drawText (v.quiet ? "clean / hidden copy" : "clean / output", head, juce::Justification::centredRight, false);

    const auto plot = juce::Rectangle<float> (r.getX() + 10.0f, r.getY() + 20.0f, r.getWidth() - 20.0f, r.getHeight() - 33.0f);
    const float cellW = plot.getWidth() / (float) kEarBands;
    auto X = [&] (int b) { return plot.getX() + ((float) b + 0.5f) * cellW; };
    float ref = -200.0f;
    for (int b = 0; b < kEarBands; ++b) ref = juce::jmax (ref, v.specClean[(size_t) b], v.specOut[(size_t) b]);
    const bool silent = ref < -80.0f;
    const float lo = ref - 45.0f, span = 51.0f;
    auto Y = [&] (float db) { return plot.getBottom() - juce::jlimit (0.0f, 1.0f, (db - lo) / span) * plot.getHeight(); };

    // faint grid
    g.setColour (kGilt.withAlpha (0.07f));
    for (int b = 1; b < kEarBands; ++b) g.fillRect (plot.getX() + (float) b * cellW, plot.getY(), 1.0f, plot.getHeight());

    // the afflicted band glows (the curse on now, and what the Ear's copy carries)
    const int mask = run.f.now.move != mvApproach ? run.f.now.mask : 0;
    const float glowT = 0.75f + 0.25f * std::sin ((float) time * 5.0f);
    juce::String other;
    for (int c = 0; c < kNumCurses; ++c)
    {
        const float depth = juce::jmax (v.curseDepth[(size_t) c], (mask & (1 << c)) != 0 ? 0.2f : 0.0f);
        if (depth < 0.05f) continue;
        int b0 = 0, b1 = 0;
        if (curseBands (c, b0, b1))
        {
            const auto band = juce::Rectangle<float> (X (b0) - cellW * 0.5f, plot.getY(), cellW * (float) (b1 - b0 + 1), plot.getHeight());
            const float a = (0.12f + 0.35f * depth) * glowT;
            g.setGradientFill (juce::ColourGradient (kHot.withAlpha (a), band.getCentreX(), band.getY(), kHot.withAlpha (a * 0.25f), band.getCentreX(), band.getBottom(), false));
            g.fillRect (band);
            g.setColour (kHot.withAlpha (juce::jmin (1.0f, a * 2.0f)));
            g.fillRect (band.withHeight (1.0f));
        }
        else other << (other.isEmpty() ? "" : " + ") << juce::String (kCurseNames[c]).toUpperCase();
    }

    if (silent)
    {
        g.setFont (hud (7.5f));
        g.setColour (kInkDim);
        g.drawText ("silence: the Ear waits for sound", plot, juce::Justification::centred, false);
    }
    else
    {
        // ghost trace of the clean input, dashed
        juce::Path ghost;
        for (int b = 0; b < kEarBands; ++b)
        {
            const juce::Point<float> p (X (b), Y (v.specClean[(size_t) b]));
            if (b == 0) ghost.startNewSubPath (p); else ghost.lineTo (p);
        }
        juce::Path dashed; const float dash[] = { 3.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, ghost, dash, 2);
        g.setColour (juce::Colour (0xffe8d8b8).withAlpha (0.55f));
        g.fillPath (dashed);
        // your output, live, glowing
        juce::Path live;
        juce::Point<float> prev (X (0), Y (v.specOut[0]));
        live.startNewSubPath (prev);
        for (int b = 1; b < kEarBands; ++b)
        {
            const juce::Point<float> p (X (b), Y (v.specOut[(size_t) b]));
            const juce::Point<float> mid ((prev.x + p.x) * 0.5f, (prev.y + p.y) * 0.5f);
            live.quadraticTo (prev, mid);
            prev = p;
        }
        live.lineTo (prev);
        g.setColour (kHot.withAlpha (0.22f));
        g.strokePath (live, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (0xffffb35a));
        g.strokePath (live, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    if (other.isNotEmpty())
    {
        g.setFont (hud (7.0f));
        g.setColour (kHot.withAlpha (0.9f));
        g.drawText (other + " (see the tell)", plot.withHeight (10.0f), juce::Justification::centredLeft, false);
    }
    // band names
    static const char* const names[5] = { "LOW", "MUD", "MID", "PRES", "AIR" };
    g.setFont (hud (6.5f).withExtraKerningFactor (0.2f));
    g.setColour (kInkDim.withAlpha (0.8f));
    for (int k = 0; k < 5; ++k)
        g.drawText (names[k], juce::Rectangle<float> (plot.getX() + (float) k * 2.0f * cellW, plot.getBottom() + 1.0f, 2.0f * cellW, 10.0f), juce::Justification::centred, false);
}

void DescentPit::drawCurses (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& v = game.view;
    const auto& run = game.run;
    window (g, r, 0.9f, false, kGilt, false);
    g.setFont (hud (8.5f).withExtraKerningFactor (0.35f));
    g.setColour (kGilt);
    g.drawText ("CURSES", r.reduced (9.0f, 5.0f).withHeight (12.0f), juce::Justification::centredLeft, false);
    const int now = run.f.now.move != mvApproach ? run.f.now.mask : 0, next = run.f.next.move != mvApproach ? run.f.next.mask : 0;
    const float y0 = r.getY() + 20.0f, rowH = (r.getHeight() - 24.0f) / (float) kNumCurses;
    for (int c = 0; c < kNumCurses; ++c)
    {
        const auto row = juce::Rectangle<float> (r.getX() + 9.0f, y0 + (float) c * rowH, r.getWidth() - 18.0f, rowH);
        const bool on = (now & (1 << c)) != 0, coming = (next & (1 << c)) != 0;
        g.setFont (hud (7.0f));
        g.setColour (on ? kHot : (coming ? kInk : kInkDim));
        g.drawText (juce::String (kCurseNames[c]).toUpperCase(), row.withWidth (44.0f), juce::Justification::centredLeft, false);
        const auto bar = juce::Rectangle<float> (row.getX() + 46.0f, row.getCentreY() - 1.75f, row.getWidth() - 54.0f, 3.5f);
        g.setColour (juce::Colour (0xff0a0603)); g.fillRect (bar);
        const float d = juce::jlimit (0.0f, 1.0f, v.curseDepth[(size_t) c]);
        if (d > 0.002f)
        {
            if (on) { g.setColour (kHot.withAlpha (0.3f)); g.fillRect (bar.withWidth (bar.getWidth() * d).expanded (0.0f, 1.5f)); }
            g.setColour (on ? kHot : kGilt.withAlpha (0.7f));
            g.fillRect (bar.withWidth (bar.getWidth() * d));
        }
        if (coming)   // next bar's curse: a marker at the end of its row
        {
            g.setColour (on ? kHot : kGilt);
            g.fillEllipse (row.getRight() - 5.0f, row.getCentreY() - 2.0f, 4.0f, 4.0f);
        }
    }
}

void DescentPit::drawTell (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& v = game.view;
    const auto& run = game.run;
    window (g, r, 0.9f, false, kGilt, false);
    juce::StringArray lines;
    lines.add ("# LEAK / TELL");
    const float leak = v.fight ? v.leakage : run.f.leak;
    lines.add ("LEAK|" + juce::String (leak, 2) + "  CURE " + juce::String (juce::roundToInt (run.f.quality * 100.0f)) + "%");
    int c = firstCurse (run.f.now.move != mvApproach ? run.f.now.mask : 0);
    if (c < 0) c = firstCurse (run.f.next.mask);
    juce::String label, clean, out;
    tellAxis (v, c, label, clean, out);
    lines.add ("CLEAN " + label + "|" + clean);
    lines.add ("OUT " + label + "|" + out);
    lines.add ("HIT / BLOOD|+" + juce::String (run.f.lastDamage) + " / -" + juce::String (run.f.lastDrain));
    lines.add (juce::String ("PARRY|") + (run.curseDef().neverMisses ? "NEVER" : (run.f.parryNext ? "READY" : (run.f.parriedNow ? "SOFTENED" : "-"))));
    ink::drawHudText (g, r.reduced (9.0f, 5.0f), lines, glassPal(), 7.5f, 1.0f);
}

void DescentPit::drawSlots (juce::Graphics& g)
{
    auto& run = game.run;
    const auto& v = game.view;
    const int oracle = run.difficulty == 0 ? run.oracleSlot() : -1;   // Initiate: the Oracle points at the best invoke
    const bool canParry = ! run.curseDef().neverMisses && run.f.next.move != mvApproach;
    for (int s = 0; s < kSlots; ++s)
    {
        const auto r = slotChip (s);
        const bool has = s < (int) run.chain.size();
        const int m = has ? run.chain[(size_t) s].module : mEmpty;
        const bool rite = m != mEmpty && m < kFirstCurse;
        const int fam = familyOf (m);
        const float boost = juce::jlimit (0.0f, 2.0f, v.invoke[(size_t) s]);
        const bool unr = (v.unravelMask & (1 << s)) != 0;
        const bool over = rite && r.contains (mouse);
        const float pf = game.perfectFlash[(size_t) s], inf = game.invokeFlash[(size_t) s];
        window (g, r, has ? 0.9f : 0.55f, over || boost > 0.05f || pf > 0.0f,
                pf > 0.0f ? juce::Colour (0xffffe08a) : (rite ? familyColour (fam).interpolatedWith (kGilt, 0.4f) : kGilt.withAlpha (0.6f)), false);
        if (boost > 0.02f) { g.setColour (familyColour (fam).withAlpha (0.16f * boost)); g.fillRoundedRectangle (r.reduced (1.5f), 1.5f); }
        if (inf > 0.0f) { g.setColour (juce::Colours::white.withAlpha (0.22f * inf)); g.fillRoundedRectangle (r.reduced (1.5f), 1.5f); }
        if (pf > 0.0f) { g.setColour (juce::Colour (0xffffe08a).withAlpha (0.35f * pf)); g.fillRoundedRectangle (r.reduced (1.5f), 1.5f); }
        auto in = r.reduced (5.0f, 3.0f);
        auto top = in.removeFromTop (11.0f);
        g.setFont (hud (8.0f));
        g.setColour (kGilt);
        g.drawText (juce::String (s + 1), top, juce::Justification::centredLeft, false);
        // this family parries the coming curse / the Oracle's pick
        g.setFont (hud (6.5f).withExtraKerningFactor (0.2f));
        if (rite && canParry && Run::familyParries (fam, run.f.next.mask) && ! run.f.parryNext)
        {
            g.setColour (juce::Colour (0xffffe08a));
            g.drawText (s == oracle ? "ORACLE" : "PARRY", top, juce::Justification::centredRight, false);
        }
        else if (s == oracle)
        {
            g.setColour (juce::Colour (0xffffe08a));
            g.drawText ("ORACLE", top, juce::Justification::centredRight, false);
        }
        g.setFont (hud (7.5f));
        g.setColour (has ? (rite ? kInk : juce::Colour (0xffc8a0ff)) : kInkDim.withAlpha (0.5f));
        const juce::String name = ! has ? juce::String ("-")
                                : (m >= kFirstCurse ? juce::String (kModuleNames[m]).fromFirstOccurrenceOf (": ", false, false) : juce::String (kModuleNames[m]));
        g.drawText (name, in.removeFromTop (10.0f), juce::Justification::centredLeft, true);
        // level pips
        if (rite)
        {
            const int lv = run.chain[(size_t) s].level;
            for (int k = 0; k < 3; ++k)
            {
                const auto pr = juce::Rectangle<float> (r.getRight() - 26.0f + (float) k * 7.0f, r.getBottom() - 8.0f, 5.0f, 5.0f);
                g.setColour (k < lv ? juce::Colour (0xffe8762a) : juce::Colour (0xff0a0603));
                g.fillEllipse (pr);
                g.setColour (kGilt.withAlpha (0.6f)); g.drawEllipse (pr, 0.6f);
            }
        }
        if (unr)
        {
            g.setColour (juce::Colour (0xff100818).withAlpha (0.6f)); g.fillRoundedRectangle (r.reduced (1.5f), 1.5f);
            g.setFont (hud (6.5f)); g.setColour (juce::Colour (0xffc890ff));
            g.drawText ("UNRAVELLED", r, juce::Justification::centred, false);
        }
        if (rite) hots.push_back ({ r, [this, s] { game.invoke (s); }, {} });
    }

    // SACRIFICE, with its charge
    const auto sr = juce::Rectangle<float> (424.0f, 324.0f, 108.0f, 32.0f);
    const int cost = juce::jmax (4, run.maxHp / 10);
    button (g, sr, run.frenzy > 0 ? "FRENZY (" + juce::String (run.frenzy) + ")" : "SACRIFICE " + juce::String (cost),
            [this] { game.sacrifice(); }, run.sacrificeReady() && run.hp > cost, true);
    for (int k = 0; k < 8; ++k)
    {
        const auto pr = juce::Rectangle<float> (sr.getCentreX() - 38.0f + (float) k * 10.0f, sr.getY() + 3.0f, 5.0f, 5.0f);
        juce::Path d; d.addQuadrilateral (pr.getCentreX(), pr.getY(), pr.getRight(), pr.getCentreY(), pr.getCentreX(), pr.getBottom(), pr.getX(), pr.getCentreY());
        g.setColour (k < run.charge ? juce::Colour (0xffe8403a) : juce::Colour (0xff2a1a10));
        g.fillPath (d);
    }
}

void DescentPit::drawFight (juce::Graphics& g)
{
    auto& run = game.run;
    if (run.enemy < 0) return;
    const auto& v = game.view;
    if (blessFlash > 0.0f) { g.setColour (juce::Colour (0xfffff4c0).withAlpha (0.25f * blessFlash)); g.fillAll(); }
    if (sacrificeFlash > 0.0f) { g.setColour (juce::Colour (0xffb02020).withAlpha (0.25f * sacrificeFlash)); g.fillAll(); }
    if (curseFlash > 0.0f) { g.setColour (juce::Colour (0xff8a1a06).withAlpha (0.08f * curseFlash)); g.fillAll(); }

    drawIntent (g, { 8.0f, 34.0f, 206.0f, 62.0f });
    drawResolve (g, { 220.0f, 34.0f, 100.0f, 62.0f });
    drawEnemyCard (g, { 326.0f, 34.0f, 206.0f, 62.0f });

    // your numbers, and why the fight may be waiting
    {
        const auto& e = kEnemies[run.enemy];
        const auto st = run.statsFor (e.kind, e.weak, e.resist);
        juce::String note;
        if (v.offline) note = "offline render: the fight pauses";
        else if (v.fight && ! v.ear.valid) note = "the Ear hears nothing: the fight waits";
        else if (! v.playing) note = "song stopped: keeping time at " + juce::String (juce::roundToInt (v.bpm)) + " BPM";
        else if (v.quiet) note = v.curseLevel <= 0.001f ? "quiet fight: you hear your track clean" : "curse level " + juce::String (juce::roundToInt (v.curseLevel * 100.0f)) + "%";
        const auto pr = juce::Rectangle<float> (8.0f, 100.0f, 206.0f, note.isEmpty() ? 15.0f : 27.0f);
        plate (g, pr, 0.62f);
        g.setFont (hud (7.5f));
        g.setColour (kInk);
        g.drawText ("POWER " + juce::String (juce::roundToInt (st.power)) + "  TEMPO " + juce::String (juce::roundToInt (st.tempo))
                        + "  CLARITY " + juce::String (juce::roundToInt (st.clarity)),
                    pr.reduced (7.0f, 2.0f).withHeight (11.0f), juce::Justification::centredLeft, true);
        if (note.isNotEmpty())
        {
            g.setColour (kInkDim);
            g.drawText (note, pr.reduced (7.0f, 2.0f).withTrimmedTop (12.0f), juce::Justification::centredLeft, true);
        }
    }

    // a boss changes phase
    if (phaseFlash > 0.0f)
    {
        g.setFont (skc::title (22.0f));
        outlined (g, "PHASE " + juce::String (phaseShown + 1), { 0.0f, 196.0f, (float) getWidth(), 30.0f }, juce::Colour (0xffff8a5a).withAlpha (juce::jmin (1.0f, phaseFlash * 1.5f)));
    }

    // floating numbers
    for (const auto& f : floaters)
    {
        g.setFont (skc::sans (f.text.length() > 4 ? 13.0f : 19.0f, true));
        const float a = juce::jlimit (0.0f, 1.0f, 1.4f - f.age);
        const float pop = 1.0f + 0.25f * juce::jmax (0.0f, 1.0f - f.age * 6.0f);
        outlined (g, f.text, juce::Rectangle<float> (f.x - 80.0f * pop, f.y - 11.0f, 160.0f * pop, 24.0f), f.c.withAlpha (a));
    }

    drawEar (g, { 8.0f, 232.0f, 238.0f, 86.0f });
    drawCurses (g, { 250.0f, 232.0f, 136.0f, 86.0f });
    drawTell (g, { 390.0f, 232.0f, 142.0f, 86.0f });
    drawSlots (g);
}

void DescentPit::drawReward (juce::Graphics& g)
{
    auto& run = game.run;
    title (g, "THE FALLEN LEAVE RITES BEHIND", 38.0f, 13.0f, kGilt);
    subtitle (g, "hover a rite to hear it on your track, click to take it", 58.0f);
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
    title (g, pick ? "EMPOWER WHICH RITE?" : "YOUR CHAIN IS FULL", 38.0f, 13.0f, kGilt);
    subtitle (g, pick ? juce::String ("it grows one level (III at most): II widens it, III adds a second voice")
                      : juce::String ("give one up for ") + kModuleNames[run.pending.module] + " (blessings can only be purged)", 58.0f);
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
    title (g, "THE BLACK MARKET", 36.0f, 13.0f, kGilt);
    subtitle (g, "a demon spreads its wares on a slab: hover a rite to hear it", 56.0f);
    const float w = 118.0f;
    for (int i = 0; i < (int) run.offers.size(); ++i)
    {
        const auto& o = run.offers[(size_t) i];
        const juce::Rectangle<float> r (20.0f + (float) i * (w + 8.0f), 80.0f, w, 170.0f);
        if (o.module == mEmpty)
        {
            window (g, r, 0.45f, false, kGilt.withAlpha (0.5f));
            g.setFont (skc::sans (11.0f)); say (g, "sold", r, juce::Justification::centred, kInkDim);
            continue;
        }
        riteCard (g, r, o, juce::String (run.prices[(size_t) i]) + " souls", [this, i] { game.run.buyRite (i); game.changed(); }, run.souls >= run.prices[(size_t) i]);
    }
    relicCard (g, { 398.0f, 80.0f, 122.0f, 124.0f }, run.marketRelic, juce::String (run.relicPrice()) + " souls", [this] { game.run.buyRelic(); game.changed(); },
               run.marketRelic >= 0 && run.souls >= run.relicPrice());
    button (g, { 398.0f, 210.0f, 122.0f, 26.0f }, "PURGE A BLESSING (" + juce::String (run.purgePrice()) + ")", [this] { game.run.buyPurge(); game.changed(); },
            run.hasCurse() && ! run.marketPurgeUsed && run.souls >= run.purgePrice());
    button (g, { 398.0f, 240.0f, 122.0f, 26.0f }, "EMPOWER A RITE (" + juce::String (run.empowerPrice()) + ")", [this] { game.run.buyEmpower(); game.changed(); },
            ! run.marketEmpowerUsed && run.souls >= run.empowerPrice());
    button (g, { (float) getWidth() / 2.0f - 70.0f, 272.0f, 140.0f, 28.0f }, "LEAVE", [this] { game.run.leaveMarket(); game.changed(); });
    message (g, { 110.0f, (float) getHeight() - 22.0f, (float) getWidth() - 122.0f, 18.0f });
}

void DescentPit::drawEvent (juce::Graphics& g)
{
    auto& run = game.run;
    const auto& ev = Run::eventText (run.eventId);
    const auto box = juce::Rectangle<float> (40.0f, 44.0f, (float) getWidth() - 80.0f, 92.0f);
    window (g, box, 0.92f);
    g.setFont (skc::title (15.0f));
    say (g, juce::String (ev.title).toUpperCase(), { 0.0f, 52.0f, (float) getWidth(), 21.0f }, juce::Justification::centred, kGilt);
    g.setFont (skc::sans (13.0f));
    say (g, ev.text, { 60.0f, 80.0f, (float) getWidth() - 120.0f, 50.0f }, juce::Justification::centred, kInk, 3);
    float y = 150.0f;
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
    title (g, "A BLACK ALTAR", 50.0f, 15.0f, kGilt);
    subtitle (g, "candles that never go out. Choose one gift.", 76.0f);
    button (g, { 120.0f, 230.0f, 145.0f, 44.0f }, "BLOOD OFFERING\n+" + juce::String (juce::jmax (1, run.maxHp * 3 / 10)) + " blood", [this] { game.run.altarHeal(); game.changed(); }, true, true);
    button (g, { 275.0f, 230.0f, 145.0f, 44.0f }, "EMPOWER A RITE\none level stronger", [this] { game.run.altarEmpower(); game.changed(); }, true, true);
}

void DescentPit::drawRelicChoice (juce::Graphics& g)
{
    auto& run = game.run;
    title (g, "THE BOSS FALLS. CLAIM A RELIC", 44.0f, 14.0f, kGilt);
    const int n = (int) run.relicOffers.size();
    const float w = 150.0f, gap = 12.0f, x0 = ((float) getWidth() - (float) n * w - (float) (n - 1) * gap) / 2.0f;
    for (int i = 0; i < n; ++i)
        relicCard (g, { x0 + (float) i * (w + gap), 86.0f, w, 140.0f }, run.relicOffers[(size_t) i], "take it", [this, i] { game.run.chooseRelic (i, game.meta); game.changed(); });
    if (n == 0) button (g, { (float) getWidth() / 2.0f - 70.0f, 140.0f, 140.0f, 30.0f }, "GO ON", [this] { game.run.chooseRelic (-1, game.meta); game.changed(); });
    message (g, { 12.0f, (float) getHeight() - 22.0f, (float) getWidth() - 24.0f, 18.0f });
}

void DescentPit::drawEnd (juce::Graphics& g, bool won)
{
    auto& run = game.run;
    static const char* const wonTitle[3] = { "THE CATACOMBS ARE YOURS", "THE TEMPLE IS YOURS", "THE SURFACE IS YOURS" };
    title (g, won ? wonTitle[juce::jlimit (0, 2, run.act)] : "YOUR BLOOD RUNS OUT", 54.0f, 22.0f, won ? kGilt.brighter (0.2f) : juce::Colour (0xffff6a5a));
    const auto box = juce::Rectangle<float> (50.0f, 94.0f, (float) getWidth() - 100.0f, 98.0f);
    window (g, box, 0.92f);
    g.setFont (skc::sans (12.0f));
    say (g, juce::String (run.message), { 60.0f, 100.0f, (float) getWidth() - 120.0f, 30.0f }, juce::Justification::centred, kInk, 2);
    say (g, "floors cleared " + juce::String (run.floorsCleared) + "  ·  elites " + juce::String (run.elitesKilled) + "  ·  bosses " + juce::String (run.bossesKilled),
         { 0.0f, 130.0f, (float) getWidth(), 18.0f }, juce::Justification::centred, kInk);
    const juce::String ins = run.insightClaimed ? "+" + juce::String (run.insightGained) + " insight  (" + juce::String (game.meta.insight) + " in all)"
                                                : "+" + juce::String (run.insightEarned()) + " insight when you start again";
    say (g, ins, { 0.0f, 150.0f, (float) getWidth(), 18.0f }, juce::Justification::centred, juce::Colour (0xffffd08a));
    g.setFont (skc::sans (10.5f));
    say (g, won && run.canDescendDeeper() ? "DESCEND DEEPER keeps this chain and goes on; a deeper descent can also be started fresh"
                                          : "the chain stays on your track: BIND THE BUILD (Run page) keeps it as a preset",
         { 0.0f, 170.0f, (float) getWidth(), 16.0f }, juce::Justification::centred, kInkDim);
    if (won && run.canDescendDeeper())
    {
        button (g, { 95.0f, 202.0f, 115.0f, 30.0f }, "DESCEND DEEPER", [this] { game.descendDeeper(); }, true, true);
        button (g, { 215.0f, 202.0f, 110.0f, 30.0f }, "NEW RUN", [this] { game.newRun (false); });
        button (g, { 330.0f, 202.0f, 115.0f, 30.0f }, "DAILY DESCENT", [this] { game.newRun (true); });
    }
    else
    {
        button (g, { 150.0f, 202.0f, 115.0f, 30.0f }, "NEW RUN", [this] { game.newRun (false); }, true, true);
        button (g, { 275.0f, 202.0f, 115.0f, 30.0f }, "DAILY DESCENT", [this] { game.newRun (true); });
    }
}

void DescentPit::drawStart (juce::Graphics& g)
{
    title (g, "DESCENT", 50.0f, 34.0f, kGilt.brighter (0.15f));
    window (g, { 50.0f, 98.0f, (float) getWidth() - 100.0f, 64.0f }, 0.7f);   // backing, so the torch glow does not wash out the text
    g.setFont (skc::sans (13.0f));
    say (g, "You are a cultist going down. Each enemy curses your sound: you hear it. Your chain of rites is the cure, "
            "and how well it undoes the curse is the damage you deal.", { 60.0f, 104.0f, (float) getWidth() - 120.0f, 52.0f }, juce::Justification::centred, kInk, 3);
    // deeper descents, once the act above has fallen
    const bool a1 = game.meta.actOpen (1), a2 = game.meta.actOpen (2);
    if (a1) button (g, { a2 ? 140.0f : 207.0f, 240.0f, 125.0f, 28.0f }, "THE DROWNED TEMPLE", [this] { game.newRun (false, 1); });
    if (a2) button (g, { 275.0f, 240.0f, 125.0f, 28.0f }, "THE HALL OF HEROES", [this] { game.newRun (false, 2); });
    button (g, { 140.0f, 282.0f, 125.0f, 30.0f }, "BEGIN THE DESCENT", [this] { game.newRun (false); }, true, true);
    button (g, { 275.0f, 282.0f, 125.0f, 30.0f }, "DAILY DESCENT", [this] { game.newRun (true); });
    g.setFont (skc::sans (10.5f));
    say (g, juce::String ("difficulty: ") + kDifficulties[game.difficulty] + "  ·  or build freely in Sandbox (Run page)", { 0.0f, 320.0f, (float) getWidth(), 16.0f },
         juce::Justification::centred, kInkDim);
}

void DescentPit::drawSandbox (juce::Graphics& g)
{
    title (g, "SANDBOX", 66.0f, 16.0f, kGilt);
    const auto note = game.outsideNote.isNotEmpty() ? game.outsideNote
                    : juce::String ("Build freely on the CHAIN page: click a slot to choose a rite, drag its bar for the amount, click the pips for its level. Your run waits.");
    window (g, { 50.0f, 96.0f, (float) getWidth() - 100.0f, 76.0f }, 0.92f);
    g.setFont (skc::sans (12.5f));
    say (g, note, { 66.0f, 104.0f, (float) getWidth() - 132.0f, 60.0f }, juce::Justification::centred, kInk, 4);
    if (game.run.started && game.run.screen != scDead && game.run.screen != scVictory)
        button (g, { (float) getWidth() / 2.0f - 70.0f, 190.0f, 140.0f, 30.0f }, "RESUME RUN", [this] { game.setSandbox (false); }, true, true);
    else
        button (g, { (float) getWidth() / 2.0f - 70.0f, 190.0f, 140.0f, 30.0f }, "BEGIN A RUN", [this] { game.setSandbox (false); game.newRun (false); }, true, true);
}

// an escape (and anything else worth a line) outlives the screen it happened on
void DescentPit::drawBanner (juce::Graphics& g)
{
    if (banner.isEmpty() || bannerAge > 3.5f) return;
    const float a = juce::jlimit (0.0f, 1.0f, (3.5f - bannerAge) * 1.5f) * juce::jlimit (0.0f, 1.0f, bannerAge * 8.0f);
    g.setFont (hud (11.0f).withExtraKerningFactor (0.2f));
    const float tw = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), banner) + 30.0f;
    const auto r = juce::Rectangle<float> (0.0f, 50.0f, (float) getWidth(), 24.0f).withSizeKeepingCentre (tw, 24.0f);
    window (g, r, 0.95f * a, true, bannerCol, false);
    g.setColour (bannerCol.withAlpha (a));
    g.drawText (banner, r, juce::Justification::centred, false);
}

//------------------------------------------------------------------------------
void DescentPit::paint (juce::Graphics& g)
{
    hots.clear();
    beginClip (g);
    drawGround (g);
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
    drawBanner (g);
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
ChainPanel::ChainPanel (DescentProcessor& p, DescentGame& g) : proc (p), game (g) { startTimerHz (20); }

void ChainPanel::paint (juce::Graphics& g)
{
    const auto& run = game.run;
    const bool sandbox = run.sandbox || ! run.started;
    const bool fight = game.inFight();
    g.setColour (skc::brass); g.setFont (skc::title (12.0f));
    g.drawText ("THE CHAIN", 0, 4, getWidth(), 16, juce::Justification::centredLeft, false);
    g.setColour (skc::dim); g.setFont (skc::sans (10.0f));
    g.drawText (sandbox ? "sandbox: click to choose, drag the bar" : (fight ? "invoke: click or keys 1-6, on the beat" : "your track goes in at the top"),
                0, 4, getWidth(), 16, juce::Justification::centredRight, false);
    for (int s = 0; s < kSlots; ++s)
    {
        const auto r = slotRect (s);
        const int m = juce::jlimit (0, kNumModules - 1, juce::roundToInt (proc.getParam (slotType (s))));
        const float amt = proc.getParam (slotAmount (s)) / 100.0f;
        const int lvl = juce::jlimit (0, 2, juce::roundToInt (proc.getParam (slotLevel (s))));
        const int fam = familyOf (m);
        g.setColour (skc::panel.brighter (0.05f));
        g.fillRoundedRectangle (r, 3.0f);
        const float glow = game.view.slotLevel[(size_t) s];
        if (m != mEmpty && glow > 0.02f) { g.setColour (familyColour (fam).withAlpha (0.12f * glow)); g.fillRoundedRectangle (r, 3.0f); }
        const float boost = juce::jlimit (0.0f, 2.0f, game.view.invoke[(size_t) s]);
        if (boost > 0.02f) { g.setColour (familyColour (fam).withAlpha (0.14f * boost)); g.fillRoundedRectangle (r, 3.0f); }
        if (game.perfectFlash[(size_t) s] > 0.0f) { g.setColour (skc::brass.withAlpha (0.3f * game.perfectFlash[(size_t) s])); g.fillRoundedRectangle (r, 3.0f); }
        g.setColour (m == mEmpty ? skc::line : familyColour (fam));
        g.fillRect (r.withWidth (5.0f));
        g.setColour (skc::line);
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (m == mEmpty ? skc::dim : skc::text);
        g.setFont (skc::sans (13.0f, true));
        juce::String name = juce::String (s + 1) + "  " + (m == mEmpty ? juce::String ("empty") : juce::String (kModuleNames[m]));
        g.drawText (name, r.withTrimmedLeft (12.0f).withTrimmedRight (fight ? 74.0f : 4.0f).withHeight (20.0f).translated (0.0f, 4.0f), juce::Justification::centredLeft, true);
        g.setFont (skc::sans (10.0f));
        g.setColour (skc::dim);
        juce::String sub = moduleBlurb (m);
        if (! sandbox && s < (int) run.chain.size() && m < kFirstCurse && m != mEmpty) sub = juce::String (kRarityNames[run.chain[(size_t) s].rarity]) + "  ·  " + sub;
        g.drawText (sub, r.withTrimmedLeft (12.0f).withTrimmedRight (70.0f).withY (r.getY() + 24.0f).withHeight (14.0f), juce::Justification::centredLeft, true);
        // the amount
        const auto bar = juce::Rectangle<float> (r.getX() + 12.0f, r.getBottom() - 12.0f, r.getWidth() - 116.0f, 5.0f);
        g.setColour (skc::bg); g.fillRect (bar);
        g.setColour (m == mEmpty ? skc::line : familyColour (fam).withAlpha (0.85f));
        g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, amt)));
        // the level (I, II, III): pips, clickable in Sandbox
        if (m != mEmpty && m < kFirstCurse)
            for (int k = 0; k < 3; ++k)
            {
                const auto pr = pipRect (s, k);
                g.setColour (k <= lvl ? skc::brass : skc::bg);
                g.fillEllipse (pr.reduced (1.0f));
                g.setColour (skc::line.brighter (0.3f));
                g.drawEllipse (pr.reduced (1.0f), 0.8f);
            }
        // up, down, cast out
        g.setColour (skc::dim); g.setFont (skc::sans (12.0f, true));
        g.drawText (juce::CharPointer_UTF8 ("\xe2\x96\xb2"), juce::Rectangle<float> (r.getRight() - 66.0f, r.getY() + 30.0f, 18.0f, 18.0f), juce::Justification::centred, false);
        g.drawText (juce::CharPointer_UTF8 ("\xe2\x96\xbc"), juce::Rectangle<float> (r.getRight() - 44.0f, r.getY() + 30.0f, 18.0f, 18.0f), juce::Justification::centred, false);
        g.drawText ("x", juce::Rectangle<float> (r.getRight() - 22.0f, r.getY() + 30.0f, 18.0f, 18.0f), juce::Justification::centred, false);
        // INVOKE (in a fight)
        if (fight && s < (int) run.chain.size() && m != mEmpty && m < kFirstCurse)
        {
            const auto ir = invokeRect (s);
            const bool unr = (game.view.unravelMask & (1 << s)) != 0;
            const bool none = run.f.resolve <= 0;
            g.setColour ((unr || none ? skc::line : skc::brass).withAlpha (0.18f + 0.3f * game.invokeFlash[(size_t) s]));
            g.fillRoundedRectangle (ir, 3.0f);
            g.setColour (unr ? skc::alert : (none ? skc::dim : skc::brass));
            g.drawRoundedRectangle (ir.reduced (0.5f), 3.0f, 1.0f);
            g.setFont (skc::sans (10.0f, true));
            g.drawText (unr ? juce::String ("UNRAVELLED") : "INVOKE " + juce::String (s + 1), ir, juce::Justification::centred, false);
        }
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
        // invoke
        if (game.inFight() && invokeRect (s).contains (e.position)) { game.invoke (s); repaint(); return; }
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
                    const float ta = proc.getParam (slotType (a)), aa = proc.getParam (slotAmount (a)), la = proc.getParam (slotLevel (a));
                    proc.setParamFromUi (slotType (a), proc.getParam (slotType (b))); proc.setParamFromUi (slotAmount (a), proc.getParam (slotAmount (b)));
                    proc.setParamFromUi (slotLevel (a), proc.getParam (slotLevel (b)));
                    proc.setParamFromUi (slotType (b), ta); proc.setParamFromUi (slotAmount (b), aa); proc.setParamFromUi (slotLevel (b), la);
                };
                if (which == 0) swapSlots (s, s - 1);
                else if (which == 1) swapSlots (s, s + 1);
                else { proc.setParamFromUi (slotType (s), 0.0f); proc.setParamFromUi (slotAmount (s), 0.0f); proc.setParamFromUi (slotLevel (s), 0.0f); }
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
        // the level pips
        for (int k = 0; k < 3; ++k)
            if (pipRect (s, k).expanded (2.0f).contains (e.position))
            {
                proc.setParamFromUi (slotLevel (s), (float) k);
                repaint();
                return;
            }
        // the amount bar
        if (e.position.y > r.getBottom() - 18.0f && bx > 8.0f && bx < r.getWidth() - 106.0f) { dragSlot = s; mouseDrag (e); return; }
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
    const float w = r.getWidth() - 116.0f;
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
    for (auto* b : { &newRunB, &dailyB, &sandboxB, &bindB, &diffB, &clockB }) addAndMakeVisible (*b);
    newRunB.onClick = [this] { game.newRun (false); };
    dailyB.onClick = [this] { game.newRun (true); };
    sandboxB.onClick = [this] { game.setSandbox (! game.run.sandbox); };
    diffB.onClick = [this] { game.difficulty = (game.difficulty + 1) % 3; repaint(); };
    clockB.onClick = [this] { game.setFloorClock (! game.run.floorClock); };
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
    newRunB.setTooltip ("Start a new run in the Catacombs (the one in progress is given up; its insight still counts). Deeper descents start from the Pit once opened.");
    dailyB.setTooltip ("Today's descent: everyone gets the same map and rewards.");
    sandboxB.setTooltip ("Build the chain freely, without the game. Your run waits.");
    bindB.setTooltip ("Save the chain you hear now as a preset of your own.");
    diffB.setTooltip ("How hard the next run is.");
    clockB.setTooltip ("Floor Clock: while the song plays, every second bar on the map walks you down, so the run follows your arrangement.");
    startTimerHz (4);
}

void RunPanel::resized()
{
    newRunB.setBounds (0, 196, 146, 28);
    dailyB.setBounds (152, 196, 146, 28);
    diffB.setBounds (0, 230, 146, 28);
    sandboxB.setBounds (152, 230, 146, 28);
    bindB.setBounds (0, 266, 298, 30);
    clockB.setBounds (0, 302, 298, 26);
}

void RunPanel::timerCallback()
{
    sandboxB.setButtonText (game.run.sandbox ? "RESUME RUN" : "SANDBOX");
    diffB.setButtonText (juce::String (kDifficulties[game.difficulty]).toUpperCase());
    clockB.setButtonText (game.run.floorClock ? "FLOOR CLOCK: ON" : "FLOOR CLOCK: OFF");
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
    lines.add ("Runs " + juce::String (game.meta.runs) + "  ·  cleared " + juce::String (game.meta.wins) + "  ·  deepest: act " + roman (game.meta.bestAct + 1)
               + ", floor " + juce::String (game.meta.bestFloor + 1));
    lines.add (juce::String ("Deeper descents: ") + (game.meta.actOpen (2) ? "Temple and Hall open" : (game.meta.actOpen (1) ? "the Drowned Temple is open" : "clear the Catacombs")));
    float y = 26.0f;
    for (auto& l : lines) { g.setColour (skc::text); g.drawText (l, 0, (int) y, getWidth(), 18, juce::Justification::centredLeft, false); y += 20.0f; }
    g.setColour (skc::dim); g.setFont (skc::sans (10.5f));
    g.drawFittedText ("Difficulty applies to the next run. Curse Level and Quiet Fights are on the OUTPUT page.", juce::Rectangle<int> (0, 334, getWidth(), 26),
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
    : Editor (p, { "Des", "cent", "a roguelite: the enemies curse your sound, the chain you build is the cure",
                   "DESCENT", "ROGUELITE EFFECT CHAIN", { "CHAIN", "RELICS", "RUN", "UNLOCKS", "OUTPUT" }, sk::ui::Emblem::stairs, 2, "BOOK III", 3 }),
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
    heading (4, "FIGHTS");
    row (4, pCurseLevel);
    toggle (4, pQuietFights);
    outputSection (4);
    finish();

    addKeyListener (&pit.keys());   // 1-6 invoke, wherever the focus is in the window
}

DescentEditor::~DescentEditor()
{
    removeKeyListener (&pit.keys());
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
        if (game.inFight()) { labels.add ("LEAK"); values.add (juce::String (game.view.leakage, 2)); }
    }
    rightLabel = "BPM";
    rightValue = juce::String (juce::roundToInt (game.view.bpm));
}
