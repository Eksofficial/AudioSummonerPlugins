#include "PrismEditor.h"
#include "PrismAssets.h"
#include "PrismSimple.h"
#include <algorithm>
#include <cmath>

using namespace prm;
using namespace sk::con;

//==============================================================================
juce::AudioProcessorEditor* PrismTraits::createEditor (sk::SkProcessorBase& p)
{
    sk::con::crt = true;                                                            // the CRT look on the screens in the dark skin
    setColours (juce::Colour (0xffb9d8ff), juce::Colour (0xff5aa9ee), juce::Colour (0xff141a1f), juce::Colour (0xffe6eef5), juce::Colour (0xff7f93a3));
    skc::grimoireAccent() = { juce::Colour (0xffb9d8ff), juce::Colour (0xffeef6ff), juce::Colour (0xffd8d2c4), juce::Colour (0xff8fc0ff) };
    auto content = std::make_unique<PrismConsole> (static_cast<PrismProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), PrismConsole::kW, PrismConsole::kH, 0.7f);
}

namespace
{
    const juce::Colour kWarm (0xffffc46b);
    // one colour for each echo, round the spectrum
    juce::Colour echoCol (int i) { return juce::Colour::fromHSV (std::fmod (0.97f + 0.052f * (float) i, 1.0f), 0.46f, 1.0f, 1.0f); }
    juce::Colour surfaceColour (int s)
    {
        static const juce::uint32 c[6] = { 0xff5b6670, 0xff7c756c, 0xff7f93a6, 0xff8d6844, 0xff8fbfd4, 0xff5a4632 };
        return juce::Colour (c[juce::jlimit (0, 5, s)]);
    }
    void stroke (juce::Graphics& g, const juce::Path& p, juce::Colour c, float w) { g.setColour (c); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
    // a word on its own dark ground, so that it reads over a tall column too
    void tag (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t) { g.setColour (juce::Colour (0xff0a0e12).withAlpha (0.82f)); g.fillRoundedRectangle (r, 2.0f); g.setColour (juce::Colour (0xffd5e0e4)); g.setFont (mono (8.0f)); g.drawText (t, r, juce::Justification::centred, false); }
    // a small key drawn on the glass
    void glassKey (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, bool over)
    {
        g.setColour (juce::Colour (0xff0a0e12).withAlpha (over ? 0.98f : 0.93f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (over ? kText : kTextDim); g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (kText); g.setFont (mono (9.0f)); g.drawText (t, r, juce::Justification::centred, false);
    }
}

//==============================================================================
bool PrismSound::load (const juce::File& f, juce::String& error)
{
    if (! sk::render::loadFileToSlot (proc, f, 0, Dsp::kSoundSeconds, error)) return false;
    proc.state->state.setProperty ("soundName", f.getFileNameWithoutExtension(), nullptr);
    refresh(); return true;
}
void PrismSound::forget()
{
    proc.loadMemory ({}, { (float) proc.engineSampleRate(), 1.0f, 0.0f, 0.0f, 0.0f });
    proc.state->state.setProperty ("soundName", "", nullptr); refresh();
}
void PrismSound::refresh()
{
    std::vector<float> a, m; sk::render::detail::readLatest (proc, a, m, 0);
    has = m.size() >= 5 && m[4] > 0.0f && m[2] > 0.0f;
    wave = has ? sk::render::waveformPeaks (a, m, 160) : std::vector<float>();
    const auto n = proc.state->state.getProperty ("soundName", "").toString(); name = has ? (n.isNotEmpty() ? n : juce::String ("Your sound")) : juce::String();
    if (has) a.resize ((size_t) juce::jmin ((int) a.size(), (int) m[2])); else a.clear();
    const juce::ScopedLock sl (held->lock); held->audio = std::make_shared<const std::vector<float>> (std::move (a));
}

//==============================================================================
// the mouse on a glass (or on a part of the window drawn by a screen under it): every event goes to the console
class PrismConsole::Pad : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (const juce::MouseEvent&)> down, drag, up, move, twice;
    std::function<void()> leave;
    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && down) down (e); }
    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && drag) drag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (up) up (e); }
    void mouseMove (const juce::MouseEvent& e) override { if (move) move (e); }
    void mouseExit (const juce::MouseEvent&) override { if (leave) leave(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (twice) twice (e); }
};

//==============================================================================
PrismConsole::PrismConsole (PrismProcessor& p)
    : Console (p, "Prism", "Sixteen echoes", kW, kH), typed (p), sound (p),
      renders (p, "Prism", [held = sound.held, &p] (const sk::rite::ExportSet<PrismProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::ExportSet<PrismProcessor>::Out& out)
      {
          std::shared_ptr<const std::vector<float>> a; { const juce::ScopedLock sl (held->lock); a = held->audio; }
          if (a == nullptr || a->empty()) return false;
          const int base = (int) (p.currentSeed() % 9999u) + 1; const double bpm = p.hostBpm.load();
          for (int k = 0; k < 8; ++k)
          {
              const int seed = sk::rite::variationSeed (base, k); std::vector<float> L, R;
              if (! renderVariation (s.params, (unsigned) seed, s.rate, bpm, *a, L, R, &cancel)) return false;
              out.L.push_back (std::move (L)); out.R.push_back (std::move (R)); out.labels.push_back (juce::String (k + 1).paddedLeft ('0', 2) + " seed " + juce::String (seed));
          }
          return true;
      })
{
    lane = juce::jlimit (0, (int) kLanes - 1, (int) typed.state->state.getProperty ("prismLane", (int) lLevel));
    castName = typed.state->state.getProperty ("castName", "").toString();
    sound.refresh();
    refreshPattern();
    double longest = 0.05; for (auto& e : pat.e) if (e.on) longest = juce::jmax (longest, e.t);
    secs = longest * 1.06;

    footFaders (pMix, pOutput, 548, 80);
    undoKeys ({ 366, 556, 52, 24 }, { 422, 556, 52, 24 });
    abKeys ({ 480, 556, 26, 24 }, { 508, 556, 26, 24 });
    buildSimple();                                                       // MAIN: the glass and five dials (PrismSimple.h)
    beginPage (1); buildExtras();
    beginPage (2); buildGame();
    beginPage (3); buildMain();                                          // ALL CONTROLS: the full main page; which of the two was open is kept with the project
    beginPage (0);
    pageKey1.isOn = [this] { return getPage() == 0 || getPage() == 3; };
    pageKey1.onClick = [this] { setPage (wantsAll() ? 3 : 0); };
    pageKey1.setTooltip ("The main page: the few controls, or all of them, whichever you last chose.");
    pageKey2.text = "STONE";                                             // not EXTRAS: the stone, its ground and the borrowed rhythm are there
    pageKey2.setTooltip ("Everything about the stone and its ground. While you draw: borrow the rhythm of a recording. For both: shatter, surface and space.");
    thirdPageKey ("GAME", "The GAME page: the game dial and Distance, your sound and its variations, hits and no-two-the-same.");
    enable3D (PrismAssets::getNamedResource, "Prism");                  // the 3D look: the plates in Assets/ (tools/console3d)
    if (wantsAll()) setPage (3);
}

bool PrismConsole::wantsAll() const { return (bool) typed.state->state.getProperty ("prismAll", false); }
void PrismConsole::showAll (bool all) { typed.state->state.setProperty ("prismAll", all, nullptr); hoverText = {}; setPage (all ? 3 : 0); }

//==============================================================================
// the mouse on a main glass (the simple page's and the full one's)
void PrismConsole::mainPad (juce::Rectangle<int> at)
{
    auto h = std::make_unique<Pad>(); auto* pd = h.get();
    pd->setMouseCursor (juce::MouseCursor::CrosshairCursor);
    pd->setTooltip ("Top: the echoes in time; drag one for its time and level. Below: the lane chosen by the keys underneath; drag across to draw all sixteen, double-click puts one back. Alt: pitch between semitones. With Drop a Stone: draw the ground, drag the stone, drag the arrow to throw it.");
    pd->down = [this, pd] (const juce::MouseEvent& e) { mainDown (e.position, pd->getLocalBounds().toFloat()); };
    pd->drag = [this, pd] (const juce::MouseEvent& e) { mainDrag (e.position, pd->getLocalBounds().toFloat(), e.mods.isAltDown(), (float) e.getDistanceFromDragStartY()); mainMove (e.position, pd->getLocalBounds().toFloat()); };
    pd->up = [this] (const juce::MouseEvent&) { release(); };
    pd->move = [this, pd] (const juce::MouseEvent& e) { mainMove (e.position, pd->getLocalBounds().toFloat()); };
    pd->leave = [this] { hover = groundHover = { -1.0f, -1.0f }; hoverText = {}; };
    pd->twice = [this, pd] (const juce::MouseEvent& e) { mainDouble (e.position, pd->getLocalBounds().toFloat()); };
    pd->setBounds (at); addAndMakeVisible (*pd); reg (*pd); pads.push_back (std::move (h));
}

// TIME (or GROUND), LEVEL, PITCH, FILTER, PLACE: what the glass shows to draw
void PrismConsole::laneRow (int x, int y, int w, int step, float font)
{
    static const char* const names[kLanes] = { "TIME", "LEVEL", "PITCH", "FILTER", "PLACE" };
    for (int i = 0; i < kLanes; ++i)
    {
        auto* k = key (names[i], { x + i * step, y, w, 24 }, font,
             [this, i] { return i == lTime && terrain() ? groundOnMain() : lane == i && ! (terrain() && (i == lLevel || i == lPlace)); },
             [this, i] { lane = i; typed.state->state.setProperty ("prismLane", i, nullptr); hoverText = {}; },
             i == lTime ? juce::String ("Show when every echo comes, to draw. With Drop a Stone: the ground and the stone.")
                        : "Show the " + juce::String (names[i]).toLowerCase() + " of every echo, to draw." + (i == lLevel || i == lPlace ? " With Drop a Stone the stone sets it." : ""));
        if (i == lLevel || i == lPlace) k->enabledIf = [this] { return ! terrain(); };
        if (i == lTime) timeKeys.push_back (k);
    }
}

// the ready-made shapes of what the glass shows, as a menu (the full page has a key for each)
void PrismConsole::shapeMenu (juce::Component& at)
{
    juce::PopupMenu m; const int n = groundOnMain() ? 7 : 6;
    for (int i = 0; i < n; ++i) m.addItem (i + 1, sk::slate::titled (shapeName (i)));
    m.setLookAndFeel (&getLookAndFeel());
    juce::Component::SafePointer<PrismConsole> me (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&at), [me] (int r) { if (me != nullptr && r > 0) me->shape (r - 1); });
}
juce::String PrismConsole::shapeName (int i) const
{
    static const char* const times[6] = { "EVEN", "BOUNCE", "ACCEL", "SCATTER", "SWARM", "RICOCHET" };
    static const char* const curves[6] = { "FLAT", "RISE", "FALL", "ARCH", "DICE", "RESET" };
    static const char* const places[6] = { "FAN", "CIRCLE", "PING PONG", "FLY AWAY", "DICE", "RESET" };
    return groundOnMain() ? groundName (i) : juce::String (i == 6 ? "RHYTHM" : lane == lTime ? times[i] : lane == lPlace ? places[i] : curves[i]);
}
juce::String PrismConsole::groundName (int i) { static const char* const g[7] = { "FLAT", "SLOPE", "STEPS", "PIT", "HILLS", "CANYON", "RUBBLE" }; return g[i]; }

//==============================================================================
// MAIN, the simple page: the same glass without its cells, what makes the echoes, and five dials with a plain line under each
void PrismConsole::buildSimple()
{
    const juce::Rectangle<int> G (30, 72, 840, 232);
    panel ({ 20, 64, 860, 248 });
    glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { paintMain (g, pad); }, false, false);
    mainPad (padRect (G, false, false));

    panel ({ 20, 318, 860, 36 }, true);
    sourceSwitch (28, 324, 110, 138, 11.0f);
    laneRow (300, 324, 74, 78, 10.0f);
    {
        auto* k = key ("READY-MADE SHAPES ...", { 706, 324, 166, 24 }, 9.5f, [] { return false; }, {}, "A shape to start from: for the lane on the glass, or with Drop a Stone a ground. Choose the same one again for another of its kind.");
        k->onClick = [this, k] { shapeMenu (*k); };
    }

    card ({ 20, 360, 860, 180 }, "THE ECHOES");
    for (int i = 0; i < kSimpleDials; ++i)
    {
        const auto d0 = simpleDial (i, now.data());
        auto* d = dial (d0.param, d0.name, { 32 + i * 134, 380, 124, 134 });
        const auto at = [this, i, d]
        {
            int stay = -1;
            if (i == 3)   // Feedback or Repeat (PrismSimple.h)
            {
                const int room = typed.getPresetIndex() * 2 + (echoCount (now.data()) <= 4 ? 1 : 0);
                stay = staysOn (now.data(), fourth, d->isMouseButtonDown(), room != fourthRoom); fourthRoom = room;
            }
            const auto s = simpleDial (i, now.data(), stay);
            if (i == 3) fourth = s.param;
            return s;
        };
        d->pick = [at] { return at().param; };
        d->pickLabel = [at] { return juce::String (at().name); };
        d->greyOn = [at] { return at().held; };
        auto c = std::make_unique<Caption>();
        c->say = [this, at, i]
        {
            if (i == 0 && terrain()) if (const int n = seen.landings(); n < echoCount (now.data())) return n == 0 ? juce::String ("IT NEVER LANDS") : "IT LANDS ONLY " + juce::String (n) + (n == 1 ? " TIME" : " TIMES");
            return juce::String (at().says);
        };
        c->setBounds (26 + i * 134, 518, 136, 16); addAndMakeVisible (*c); reg (*c); captions.push_back (std::move (c));
    }
    toggleKey (pHold, "FREEZE", { 710, 378, 156, 46 }, 13.0f);
    toggleKey (pSync, "TEMPO SYNC", { 710, 430, 156, 30 }, 10.5f);
    key ("CLEAR ECHOES", { 710, 464, 156, 30 }, 10.5f, [this] { return purgeTicks > 0; }, [this] { clearEchoes(); }, typed.paramHelp (pPurge));
    key ("ALL CONTROLS >", { 710, 498, 156, 34 }, 10.0f, [] { return false; }, [this] { showAll (true); }, "Every dial of the main page: grid, pitch range and scale, backwards, wobble and ducking.");
}

//==============================================================================
// ALL CONTROLS, the full main page
void PrismConsole::buildMain()
{
    const juce::Rectangle<int> G (30, 72, 840, 282);
    panel ({ 20, 64, 860, 298 });
    glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { paintMain (g, pad); });

    valueCell (cellRect (G, false, 0, 4), "ECHOES", pCount);
    {
        auto length = [this] { return par (pSync) > 0.5f ? (int) pDiv : (int) pLength; };
        valueCell (cellRect (G, false, 1, 4), "LENGTH", length, [this] { return terrain() && par (pSync) < 0.5f; });
        glassCells.back().big = [this, length]                                     // the fall is as long as it is: it says how long
        {
            if (terrain() && par (pSync) < 0.5f) { double l = 0.0; for (auto& e : pat.e) if (e.on) l = juce::jmax (l, e.t); return juce::String (juce::roundToInt (l * 1000.0)) + " MS"; }
            const int i = length(); return skc::formatValue (typed.info (i), typed.getParam (i)).toUpperCase();
        };
    }
    toggleCell (cellRect (G, false, 2, 4), "TEMPO SYNC", pSync);
    toggleCell (cellRect (G, false, 3, 4), "FREEZE", pHold);
    auto noLoop = [this] { return par (pFeedback) <= 0.0f; };
    valueCell (cellRect (G, true, 0, 4), "FEEDBACK", pFeedback);
    choiceCell (cellRect (G, true, 1, 4), "FEEDS BACK", pFeed, [this] { return idle (pFeed, now.data()); });
    valueCell (cellRect (G, true, 2, 4), "FEEDBACK TONE", pFbTone, noLoop);
    valueCell (cellRect (G, true, 3, 4), "REPEAT ALL", pRepeat);

    mainPad (padRect (G));
    key ("< SIMPLE", { 444, 76, 84, 16 }, 8.5f, [] { return false; }, [this] { showAll (false); },
         "Back to the simple page: the glass and five dials.")->screenStyle = true;

    panel ({ 20, 368, 860, 36 }, true);
    sourceSwitch (28, 374, 52, 104, 9.5f);
    laneRow (196, 374, 53, 56, 9.0f);
    for (int i = 0; i < 7; ++i)
        shapeKeys[(size_t) i] = key ({}, { 486 + i * 55, 374, 52, 24 }, 8.5f, [] { return false; }, [this, i] { shape (i); },
                                     i < 6 ? "A shape to start the lane from, or a ground. Click again for another of the same kind. On the lanes other than TIME the last of the six puts the lane back."
                                           : "Draw: borrow the rhythm of a recording (on the STONE page); its hits fill the drawing in. Drop a Stone: rubble.");
    shapeKeys[6]->enabledIf = [this] { return ! terrain() || groundOnMain(); };

    card ({ 20, 410, 252, 130 }, "GRID AND TIGHTEN");
    auto greyed = [this] (int q) { return [this, q] { return idle (q, now.data()); }; };
    dial (pGrid, "Grid", { 26, 428, 80, 106 })->greyOn = greyed (pGrid); dial (pTighten, "Tighten", { 106, 428, 80, 106 }); dial (pTone, "Tone", { 186, 428, 80, 106 })->greyOn = greyed (pTone);
    card ({ 280, 410, 300, 130 }, "PITCH AND FILTER");
    dial (pPitch, "Pitch", { 284, 428, 72, 106 }); dial (pPitchAmt, "Range", { 356, 428, 72, 106 })->greyOn = greyed (pPitchAmt); dial (pFilter, "Filter", { 428, 428, 72, 106 });
    {
        auto* k = key ({}, { 504, 434, 68, 30 }, 8.5f, [] { return false; }, {}, typed.paramHelp (pSet) + " Click to choose.");
        k->onClick = [this] { sk::slate::pickChoice (typed, pSet, popCycles); };
        popCycles.push_back ({ k, pSet }); markChoice (k, pSet); k->dimIf = greyed (pSet);
    }
    key ("CLEAR", { 504, 468, 68, 30 }, 9.5f, [this] { return purgeTicks > 0; }, [this] { clearEchoes(); }, typed.paramHelp (pPurge));
    {   // ducking, the echoes' level and the limiter (they sat on GAME until 4.3.0): a small panel of their own
        const int pop = popPanel ("DUCKING AND LIMITER", "DUCK: how far the echoes step back while your sound plays. ECHOES: their level. CEILING: the limiter on the way out. Click outside to close.", 420, 176, { 240, 340 });
        auto noDuck = [this] { return par (pDuck) <= 0.0f; };
        popDial (pop, pDuck, "Duck", { 10, 26, 80, 104 });
        popDial (pop, pDuckAtk, "Attack", { 90, 26, 80, 104 })->greyOn = noDuck;
        popDial (pop, pDuckRel, "Release", { 170, 26, 80, 104 })->greyOn = noDuck;
        popDial (pop, pEcho, "Echoes", { 250, 26, 80, 104 });
        popDial (pop, pCeiling, "Ceiling", { 330, 26, 80, 104 });
        key ("DUCKING", { 504, 502, 68, 30 }, 8.5f, [this] { return par (pDuck) > 0.0f; }, [this, pop] { openPop (pop); }, "Ducking, the echoes' level and the limiter.");
    }
    card ({ 588, 410, 292, 130 }, "BACKWARDS AND WOW");
    dial (pReverse, "Reverse", { 592, 428, 70, 106 });
    dial (pGrain, "Grain", { 664, 428, 70, 106 })->greyOn = [this] { return par (pReverse) <= 0.0f; };
    dial (pWobble, "Wobble", { 736, 428, 70, 106 });
    dial (pWobRate, "Rate", { 808, 428, 70, 106 })->greyOn = [this] { return par (pWobble) <= 0.0f; };
}

//==============================================================================
// EXTRAS
void PrismConsole::sourceSwitch (int x, int y, int w0, int w1, float font)
{
    for (int i = 0; i < 2; ++i)
        key (i == 0 ? "DRAW" : "DROP A STONE", { x + i * (w0 + 4), y, i == 0 ? w0 : w1, 24 }, font, [this, i] { return terrain() == (i == 1); }, [this, i] { set (pSource, (float) i); hoverText = {}; },
             i == 0 ? "The echoes come when and where you drew them. The stone does nothing." : "A stone falls over a ground you draw, and every landing is an echo. Your own drawing waits: it comes back with Draw. Pitch and Filter stay yours.");
}
void PrismConsole::buildExtras()
{
    const juce::Rectangle<int> G (30, 72, 840, 282);
    panel ({ 20, 64, 860, 298 });
    glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { if (terrain()) paintTerrain (g, pad); else paintCast (g, pad); });

    auto drawn = [this] { return ! terrain(); };
    valueCell (cellRect (G, false, 0, 4), "SHAPE", pShape, [this] { return ! terrain() || oldStone(); });
    valueCell (cellRect (G, false, 1, 4), "GRAVITY", pGravity, drawn);
    valueCell (cellRect (G, false, 2, 4), "BOUNCE", pBounce, drawn);
    valueCell (cellRect (G, false, 3, 4), "STONE SIZE", pSize);
    valueCell (cellRect (G, true, 0, 4), "HARDNESS", pHard);
    toggleCell (cellRect (G, true, 1, 4), "WALLS", pWalls); glassCells.back().grey = drawn; glassCells.back().lit = [this] { return terrain() && par (pWalls) > 0.5f; };
    toggleCell (cellRect (G, true, 2, 4), "SKIP THE FALL", pSkip); glassCells.back().grey = drawn; glassCells.back().lit = [this] { return terrain() && par (pSkip) > 0.5f; };
    valueCell (cellRect (G, true, 3, 4), "LAUNCH", pLaunch, drawn);

    {
        auto h = std::make_unique<Pad>(); auto* pd = h.get();
        pd->setMouseCursor (juce::MouseCursor::CrosshairCursor);
        pd->setTooltip ("Drop a Stone: draw the ground, drag the stone, drag the arrow to throw it; every landing is an echo. Draw: drop or choose a recording, and its hits fill your drawing in.");
        pd->down = [this, pd] (const juce::MouseEvent& e) { groundDown (e.position, pd->getLocalBounds().toFloat()); };
        pd->drag = [this, pd] (const juce::MouseEvent& e) { groundDrag (e.position, pd->getLocalBounds().toFloat()); groundMove (e.position, pd->getLocalBounds().toFloat()); };
        pd->up = [this] (const juce::MouseEvent&) { release(); };
        pd->move = [this, pd] (const juce::MouseEvent& e) { groundMove (e.position, pd->getLocalBounds().toFloat()); };
        pd->leave = [this] { groundHover = { -1.0f, -1.0f }; hoverText = {}; };
        pd->setBounds (padRect (G)); addAndMakeVisible (*pd); reg (*pd); pads.push_back (std::move (h));
    }

    panel ({ 20, 368, 860, 36 }, true);
    sourceSwitch (28, 374, 52, 104, 9.5f);
    for (int i = 0; i < 7; ++i)
        groundKeys[(size_t) i] = key ({}, { 196 + i * 98, 374, 94, 24 }, 9.0f,
                                      [this, i] { return ! terrain() && ((i == 1 && haveView && view.castState != Dsp::castIdle) || (i == 2 && ! taps.isEmpty())); },
                                      [this, i] { if (terrain()) setGround (i); else castKey (i); }, "Drop a Stone: a ground to start from. Draw: where the rhythm to borrow comes from.");
    for (int i = 5; i < 7; ++i) groundKeys[(size_t) i]->enabledIf = [this] { return terrain(); };
    for (auto* k : groundKeys) keepFlat (*k);                                     // drawn over the plate: Drawn has five, Terrain seven (tick)

    card ({ 20, 410, 300, 130 }, "SHATTER");
    auto whole = [this] { return par (pShatter) <= 0.0f; };
    dial (pShatter, "Shatter", { 24, 428, 72, 106 });
    dial (pPieces, "Pieces", { 96, 428, 72, 106 })->greyOn = whole;
    dial (pScatter, "Scatter", { 168, 428, 72, 106 })->greyOn = whole;
    dial (pShards, "Pitch Up", { 240, 428, 72, 106 })->greyOn = whole;
    card ({ 328, 410, 296, 130 }, "SURFACE");
    for (int i = 0; i < 6; ++i)
        markChoice (key (juce::String (kSurfaceNames[i]).toUpperCase(), { 336 + (i % 3) * 68, 438 + (i / 3) * 34, 65, 28 }, 9.0f,
                         [this, i] { return juce::roundToInt (par (pSurface)) == i; }, [this, i] { set (pSurface, (float) i); }, typed.paramHelp (pSurface)), pSurface);
    dial (pSurfAmt, "Ring", { 544, 428, 72, 106 })->greyOn = [this] { return par (pSurface) < 0.5f; };
    card ({ 632, 410, 248, 130 }, "SPACE");
    dial (pSpread, "Spread", { 636, 428, 80, 106 })->greyOn = [this] { return idle (pSpread, now.data()); }; dial (pRotate, "Rotate", { 716, 428, 80, 106 }); dial (pDistance, "Radius", { 796, 428, 80, 106 })->greyOn = [this] { return idle (pDistance, now.data()); };
}

//==============================================================================
// GAME
void PrismConsole::buildGame()
{
    gameBand (pShatter, "Shatter");                                             // the game dial, THE GAME SENDS, Distance (y 64 to 190)

    card ({ 20, 198, 424, 206 }, "YOUR SOUND", "FOR PLAY AND THE VARIATIONS");
    auto* wave = screen ({ 28, 220, 408, 142 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto w = r.reduced (10.0f, 22.0f);
        if (sound.has)
        {
            g.setColour (kLit.withAlpha (0.9f)); const auto n = sound.wave.size();
            for (size_t i = 0; i < n; ++i) { const float h = juce::jmax (0.6f, juce::jmin (1.0f, sound.wave[i]) * w.getHeight() * 0.5f); g.fillRect (w.getX() + w.getWidth() * (float) i / (float) n, w.getCentreY() - h, juce::jmax (1.0f, w.getWidth() / (float) n * 0.7f), 2.0f * h); }
        }
        g.setColour (kText); g.setFont (mono (10.0f));
        const bool rec = haveView && view.recording, armed = haveView && view.armed;
        const juce::String t = msgTicks > 0 ? msg : rec ? juce::String ("RECORDING ...") : armed ? juce::String ("ARMED: PLAY A SOUND ON THIS TRACK") : sound.has ? sound.name.toUpperCase() : juce::String ("DROP A SOUND HERE, OR CLICK TO CHOOSE ONE");
        g.drawFittedText (t, (sound.has ? r.withHeight (20.0f) : r).reduced (10.0f, 0.0f).toNearestInt(), juce::Justification::centred, 2, 0.8f);
        if (rec) g.fillRect (r.getX(), r.getBottom() - 3.0f, r.getWidth() * view.progress, 3.0f);
    });
    {
        auto h = std::make_unique<Pad>(); auto* pd = h.get();
        pd->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        pd->setTooltip ("Your sound: drop a file here, or click to choose one. PLAY throws it through the echoes.");
        pd->up = [this, pd] (const juce::MouseEvent& e) { if (pd->getLocalBounds().contains (e.getPosition())) openFile (false); };
        pd->setBounds (wave->getBounds()); addAndMakeVisible (*pd); reg (*pd); pads.push_back (std::move (h));
    }
    key ("LOAD", { 28, 370, 98, 26 }, 10.0f, [] { return false; }, [this] { openFile (false); }, "Choose a recording as your sound.");
    key ("PLAY", { 130, 370, 98, 26 }, 10.0f, [this] { return haveView && view.playing; },
         [this] { if (sound.has) typed.sendCommand (haveView && view.playing ? Dsp::cmdStop : Dsp::cmdPlay); else say ("LOAD OR ARM A SOUND FIRST"); }, "Throws your sound through the echoes.");
    key ("ARM INPUT", { 232, 370, 98, 26 }, 10.0f, [this] { return haveView && (view.armed || view.recording); }, [this] { typed.sendCommand (Dsp::cmdArm); }, "Records the next sound on the track as your sound.");
    key ("FORGET", { 334, 370, 102, 26 }, 10.0f, [] { return false; }, [this] { sound.forget(); renders.renderNow(); }, "Empties your sound.");

    card ({ 452, 198, 428, 206 }, "EIGHT VARIATIONS", "DRAG THEM INTO YOUR DAW");
    auto* tiles = screen ({ 460, 220, 412, 176 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto files = sound.has ? renders.files() : std::vector<juce::File>();
        const bool busy = sound.has && renders.busy();
        for (int i = 0; i <= 8; ++i)
        {
            const auto t = tile (r, i);
            const bool ready = i < 8 ? (size_t) i < files.size() : ! files.empty();
            g.setColour (kTextDim.withAlpha (ready ? 0.7f : 0.3f)); g.drawRoundedRectangle (t.reduced (0.5f), 4.0f, 1.0f);
            g.setColour (kText.withAlpha (ready ? 1.0f : 0.45f));
            if (i == 8) { g.setFont (mono (10.0f)); g.drawText (! sound.has ? "LOAD OR ARM A SOUND FIRST" : busy && ! ready ? "THROWING ..." : "DRAG ALL EIGHT", t, juce::Justification::centred, false); continue; }
            g.setFont (mono (15.0f)); g.drawText (juce::String (i + 1), t.withTrimmedBottom (t.getHeight() * 0.36f), juce::Justification::centredBottom, false);
            g.setColour (kTextDim.withAlpha (ready ? 1.0f : 0.45f)); g.setFont (mono (8.0f));
            g.drawText ("SEED " + juce::String (sk::rite::variationSeed ((int) (typed.currentSeed() % 9999u) + 1, i)), t.withTrimmedTop (t.getHeight() * 0.64f), juce::Justification::centredTop, false);
        }
    });
    {
        auto h = std::make_unique<Pad>(); auto* pd = h.get();
        pd->setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        pd->setTooltip ("Eight variations of your sound with these settings, each with its own seed, stereo, 24 bit. Drag one tile, or the bar under them for all eight, into the DAW or a folder.");
        pd->drag = [this, pd] (const juce::MouseEvent& e)
        {
            if (dragging || e.getDistanceFromDragStart() < 6 || ! sound.has) return;
            const auto files = renders.files(); std::vector<juce::File> pick; const auto at = e.getMouseDownPosition().toFloat();
            const auto r = pd->getLocalBounds().toFloat().reduced (1.5f);
            for (int i = 0; i < (int) files.size() && i < 8; ++i) if (tile (r, 8).contains (at) || tile (r, i).contains (at)) pick.push_back (files[(size_t) i]);
            juce::StringArray paths; for (auto& f : pick) if (f.existsAsFile()) paths.add (f.getFullPathName());
            if (paths.isEmpty()) return;
            renders.keep (pick); dragging = true;
            juce::Component::SafePointer<PrismConsole> me (this);
            juce::DragAndDropContainer::performExternalDragDropOfFiles (paths, false, pd, [me] { if (me != nullptr) me->dragging = false; });
        };
        pd->up = [this] (const juce::MouseEvent&) { dragging = false; };
        pd->setBounds (tiles->getBounds()); addAndMakeVisible (*pd); reg (*pd); pads.push_back (std::move (h));
    }

    card ({ 20, 412, 430, 128 }, "HITS");
    for (int i = 0; i < 2; ++i)
        markChoice (key (i == 0 ? "EVERY SOUND" : "ON HITS", { 34, 440 + i * 34, 130, 28 }, 9.0f,
                         [this, i] { return juce::roundToInt (par (pTrigger)) == i; }, [this, i] { set (pTrigger, (float) i); }, typed.paramHelp (pTrigger)), pTrigger);
    dial (pSens, "Sensitivity", { 210, 430, 90, 104 });
    dial (pHitLen, "Hit Length", { 320, 430, 90, 104 })->greyOn = [this] { return par (pTrigger) < 0.5f; };

    card ({ 458, 412, 422, 128 }, "NO TWO THE SAME");
    dial (pHuman, "Humanise", { 500, 430, 90, 104 });
    toggleKey (pFreeze, "HOLD ONE", { 670, 432, 160, 28 }, 9.0f);
    key ("RE-ROLL", { 670, 466, 160, 28 }, 9.5f, [] { return false; }, [this] { typed.reroll(); }, "Another seed: other small changes, other shards.");
    {
        const int lock = typed.lockParam();
        auto* k = key ("LOCK SEED", { 670, 500, 160, 28 }, 9.0f, [this, lock] { return typed.getParam (lock) > 0.5f; },
                       [this, lock] { flip (typed.info (lock).id); }, typed.paramHelp (lock));
        juce::ignoreUnused (k);
    }
}

juce::Rectangle<float> PrismConsole::tile (juce::Rectangle<float> r, int i) const
{
    const auto a = r.reduced (8.0f);
    if (i == 8) return a.withTrimmedTop (a.getHeight() - 30.0f);
    const float gap = 6.0f, w = (a.getWidth() - 3.0f * gap) / 4.0f, h = (a.getHeight() - 30.0f - 2.0f * gap) / 2.0f;
    return { a.getX() + (w + gap) * (float) (i % 4), a.getY() + (h + gap) * (float) (i / 4), w, h };
}

//==============================================================================
void PrismConsole::set (int param, float v)
{
    const auto& i = typed.info (param); v = juce::jlimit (i.lo, i.hi, v);
    if (std::abs (par (param) - v) <= 1.0e-6f) return;
    auto* q = paramOf (param);
    if (grab == gNone || q == nullptr) { typed.setParamFromUi (param, v); return; }
    if (std::find (touched.begin(), touched.end(), q) == touched.end()) { q->beginChangeGesture(); touched.push_back (q); }   // one undo step a drag
    q->setValueNotifyingHost (q->convertTo0to1 (v));
}
void PrismConsole::release()
{
    for (auto* q : touched) q->endChangeGesture();
    touched.clear(); grab = gNone; grabEcho = -1;
}

Lanes PrismConsole::lanes() const
{
    Lanes l;
    for (int i = 0; i < kEchoes; ++i) { l.time[i] = par (pTime0 + i); l.level[i] = par (pLevel0 + i); l.semi[i] = par (pSemi0 + i); l.cut[i] = par (pCut0 + i); l.res[i] = par (pRes0 + i); l.type[i] = par (pType0 + i); l.az[i] = par (pAz0 + i); l.dist[i] = par (pDist0 + i); }
    return l;
}
void PrismConsole::setLanes (const Lanes& l, bool time, bool level, bool pitch, bool filter, bool place)
{
    for (int i = 0; i < kEchoes; ++i)
    {
        if (time) set (pTime0 + i, l.time[i]);
        if (level) set (pLevel0 + i, l.level[i]);
        if (pitch) set (pSemi0 + i, l.semi[i]);
        if (filter) { set (pCut0 + i, l.cut[i]); set (pRes0 + i, l.res[i]); set (pType0 + i, l.type[i]); }
        if (place) { set (pAz0 + i, l.az[i]); set (pDist0 + i, l.dist[i]); }
    }
}

void PrismConsole::Seen::work (const float* v, double bpm, juce::uint32 sd, juce::uint32 variation)
{
    const bool isReal = newStone (v);
    if (isReal && (! have || ! real || sd != seed || variation != var || ! sameThrow (v, of.data())))   // (the fall is only worked out again when it is another one)
    {
        auto t = stoneThrow (v, sd, variation); t.need = 0;                                            // the whole way, to the end of the last roll
        flyer.start (t, &way); flyer.finish(); l.choose (flyer, echoCount (v), v[pSkip] > 0.5f); have = true;
    }
    real = isReal; seed = sd; var = variation; std::copy (v, v + kNumParams, of.begin());
    makePattern (v, bpm, sd, variation, p, old, isReal ? &l : nullptr);
}
bool PrismConsole::Seen::at (double t, double& x, double& y, double& turn) const
{
    if (real) return way.at (t, x, y, turn);
    const bool ok = old.at (t, x, y); turn = -x * 4.0; return ok;
}
const Impact* PrismConsole::Seen::landing (int e) const
{
    if (! juce::isPositiveAndBelow (e, kEchoes) || ! p.e[e].on) return nullptr;
    if (real) return e < l.n ? &l.hit[e] : nullptr;
    const int i = e + (of[(size_t) pSkip] > 0.5f ? 1 : 0); return i < old.hits ? &old.hit[i] : nullptr;
}
const Impact* PrismConsole::Seen::fall() const
{
    if (of[(size_t) pSkip] < 0.5f) return nullptr;
    return real ? (flyer.hits > 0 ? &l.first : nullptr) : (old.hits > 0 ? &old.hit[0] : nullptr);
}

void PrismConsole::refreshPattern()
{
    for (int i = 0; i < kNumParams; ++i) now[(size_t) i] = par (i);
    const double bpm = haveView ? view.bpm : 120.0; const auto seed = haveView ? view.seed : typed.currentSeed();
    if (terrain()) seen.work (now.data(), bpm, seed, haveView && now[pHuman] > 0.0f ? view.variation : 0u);   // what is drawn is what was heard
    else { auto flat = now; flat[pHuman] = 0.0f; seen.work (flat.data(), bpm, seed, 0); }
    for (size_t k = 0; k < flying.size(); ++k)
    {
        auto& f = flying[k]; f.ok = false; f.age = -1.0f;
        if (! haveView || view.hit[k].age < 0.0f) continue;
        f.age = view.hit[k].age; f.f.work (now.data(), bpm, seed, now[pHuman] > 0.0f ? view.hit[k].variation : 0u); f.ok = true;
    }
}

void PrismConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    refreshPattern();
    double want = 0.05; for (auto& e : pat.e) if (e.on) want = juce::jmax (want, e.t);
    secs += (want * 1.06 - secs) * (grab == gStrip ? 0.0 : 0.3);
    if (msgTicks > 0) --msgTicks;
    if (purgeTicks > 0 && --purgeTicks == 0) typed.setParamFromUi (pPurge, 0.0f);

    static const char* const casts[7] = { "LOAD FILE", "RECORD INPUT", "TAP IT", "MORE HITS", "FEWER HITS", "", "" };
    auto say1 = [] (sk::con::Key* k, const juce::String& t) { if (k->text != t) { k->text = t; k->repaint(); } };
    for (int i = 0; i < 7; ++i)
    {
        say1 (shapeKeys[(size_t) i], shapeName (i));
        say1 (groundKeys[(size_t) i], terrain() ? groundName (i) : juce::String (casts[i]));
        if (auto* k = groundKeys[(size_t) i]; getPage() == 1)                      // drawn: five wide keys; Terrain: the seven grounds
        {
            const juce::Rectangle<int> to = terrain() ? juce::Rectangle<int> (196 + i * 98, 374, 94, 24) : juce::Rectangle<int> (196 + juce::jmin (i, 4) * 136, 374, 132, 24);
            if (k->getBounds() != to) k->setBounds (to);
            const bool want = terrain() || i < 5; if (k->isVisible() != want) k->setVisible (want);
        }
    }
    for (auto* k : timeKeys) say1 (k, terrain() ? "GROUND" : "TIME");
    for (auto& c : captions) { const auto t = c->say(); if (t != c->shown) { c->shown = t; c->repaint(); } }

    // a sound recorded into the plugin or brought back with the session, a rhythm heard on the input
    if (haveView)
    {
        if (view.memVersion != lastMem)
        {
            lastMem = view.memVersion;
            if (lastCaptures >= 0 && view.captures != lastCaptures) { typed.state->state.setProperty ("soundName", "Recorded from input", nullptr); say ("CAUGHT IT"); }
            lastCaptures = view.captures; sound.refresh(); renders.renderNow();
        }
        if (view.castState == Dsp::castReady)
        {
            std::vector<float> l, r; double rate = 48000;
            if (typed.engineForUi().copyCast (l, r, rate)) { typed.engineForUi().clearCast(); castFrom (std::move (l), std::move (r), rate, "the input"); }
        }
    }
    // a tapped rhythm is done when you stop
    if (taps.size() > 1 && juce::Time::getMillisecondCounterHiRes() - taps.getLast() > 1400.0)
    {
        castHitList.clear(); castPeaks.clear();
        for (double t : taps) { CastHit h; h.t = (t - taps[0]) * 0.001; h.level = 1.0; h.centroid = 4000; castHitList.push_back (h); }
        taps.clear(); castL.clear(); castR.clear(); castName = "your taps"; applyCast();
    }
    else if (taps.size() == 1 && juce::Time::getMillisecondCounterHiRes() - taps[0] > 3000.0) taps.clear();

    // the eight variations, rendered while the GAME page is open
    const bool open = getPage() == 2;
    if (open && ! exportOpen) { sound.refresh(); renders.renderNow(); }
    exportOpen = open;
    if (open)
    {
        if (typed.currentSeed() != lastSeed) { lastSeed = typed.currentSeed(); renders.renderNow(); }
        if (sound.has) renders.poll();
    }
}

//==============================================================================
// MAIN's glass: the time line, and the lane chosen
PrismConsole::MainGeom PrismConsole::mainGeom (juce::Rectangle<float> pad) const
{
    MainGeom m; auto a = pad.reduced (6.0f, 2.0f);
    m.title = a.removeFromTop (18.0f);
    m.strip = a.removeFromTop (groundOnMain() ? 46.0f : 74.0f); a.removeFromTop (4.0f);
    m.foot = a.removeFromBottom (15.0f);
    if (lane == lPlace && ! terrain()) { m.radar = a.removeFromLeft (a.getHeight()); a.removeFromLeft (10.0f); }
    m.lane = a;
    return m;
}
float PrismConsole::timeX (const MainGeom& m, double t) const { return m.strip.getX() + 10.0f + (float) (t / juce::jmax (0.03, secs)) * (m.strip.getWidth() - 20.0f); }
juce::Rectangle<float> PrismConsole::cornerKey (juce::Rectangle<float> pad, int i) const
{
    const float w0 = 134.0f, w1 = 176.0f, y = pad.getY() + (pad.getHeight() < 230.0f ? 4.0f : 24.0f);
    return i == 0 ? juce::Rectangle<float> (pad.getRight() - w0 - 8.0f, y, w0, 17.0f) : juce::Rectangle<float> (pad.getRight() - w0 - w1 - 14.0f, y, w1, 17.0f);
}
juce::String PrismConsole::stoneKeyText() const
{
    if (oldStone()) return "OLD STONE: TRY THE NEW ONE";
    return (bool) typed.state->state.getProperty (PrismTraits::hadOldStone(), false) ? juce::String ("BACK TO THE OLD STONE") : juce::String();
}
int PrismConsole::part (const MainGeom& m, juce::Point<float> p) const
{
    const float u = (p.y - m.lane.getY()) / m.lane.getHeight();
    if (lane == lFilter) return u < 0.6f ? 0 : u < 0.84f ? 1 : 2;
    if (lane == lPlace) return u < 0.58f ? 0 : 1;
    return 0;
}

void PrismConsole::stone (juce::Graphics& g, juce::Point<float> p, float r, float glow, float spin, juce::Colour tint)
{
    if (glow > 0.02f) sk::slate::halo (g, p, r * 3.5f, tint, 0.55f * glow);
    juce::Path s;
    for (int i = 0; i < 7; ++i)
    {
        const float a = spin + (float) i * 0.8976f, q = r * (0.86f + 0.16f * std::sin ((float) i * 2.7f)); const auto v = p + juce::Point<float> (std::cos (a) * q, std::sin (a) * q);
        if (i == 0) s.startNewSubPath (v); else s.lineTo (v);
    }
    s.closeSubPath();
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, p.x - r * 0.5f, p.y - r * 0.6f, tint, p.x + r, p.y + r, false)); g.fillPath (s);
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.strokePath (s, juce::PathStrokeType (0.8f));
}

void PrismConsole::body (juce::Graphics& g, juce::Point<float> p, float r, double turn, float glow, juce::Colour tint)
{
    const Body b (1.0, now[pShape] * 0.01); juce::Path s;                        // its outline, from how far it reaches each way
    for (int j = 0; j < 56; ++j) { const double u = j * 0.11219973762820691; double h, d; b.reach (turn, std::cos (u), std::sin (u), h, d); const auto v = p + juce::Point<float> ((float) (h * std::cos (u) - d * std::sin (u)), -(float) (h * std::sin (u) + d * std::cos (u))) * r; if (j == 0) s.startNewSubPath (v); else s.lineTo (v); }
    s.closeSubPath();
    if (glow > 0.02f) sk::slate::halo (g, p, r + 14.0f, tint, 0.6f * glow);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, p.x - r * 0.5f, p.y - r * 0.6f, tint.withMultipliedBrightness (0.75f), p.x + r, p.y + r, false)); g.fillPath (s);
    g.setColour (juce::Colours::black.withAlpha (0.65f)); g.strokePath (s, juce::PathStrokeType (0.9f));
}

juce::String PrismConsole::describe (int i) const
{
    const auto& x = pat.e[i];
    if (! x.on) return "ECHO " + juce::String (i + 1) + ": OFF";
    const double az = x.az * 57.29578;
    return "ECHO " + juce::String (i + 1) + ":  " + juce::String (x.t * 1000.0, x.t < 0.1 ? 1 : 0) + " MS,  " + juce::String (20.0 * std::log10 (juce::jmax (1e-5, x.gain)), 1) + " DB,  "
         + (x.semis > 0.005 ? "+" : "") + juce::String (x.semis, 1) + " ST,  " + (x.type == 0 && x.cut >= 17900 ? juce::String ("OPEN") : juce::String (kTypeNames[x.type]).toUpperCase() + " " + juce::String (juce::roundToInt (x.cut)) + " HZ")
         + ",  " + juce::String (juce::roundToInt (std::abs (az))) + (az < -0.5 ? " DEG LEFT" : az > 0.5 ? " DEG RIGHT" : " DEG") + ",  " + juce::String (x.dist, 1) + " M";
}

void PrismConsole::paintMain (juce::Graphics& g, juce::Rectangle<float> pad)
{
    const auto m = mainGeom (pad);
    static const char* const names[kLanes] = { "TIME", "LEVEL", "PITCH", "FILTER", "PLACE" };
    int n = 0; for (auto& e : pat.e) n += e.on ? 1 : 0;
    double longest = 0.0; for (auto& e : pat.e) if (e.on) longest = juce::jmax (longest, e.t);
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (groundOnMain() ? juce::String (">> THE FALLING STONE MAKES THE ECHOES") : juce::String (terrain() ? ">> THE FALLING STONE MAKES THE ECHOES . " : ">> YOUR DRAWING MAKES THE ECHOES . ") + names[lane], m.title, juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    const juce::String right = now[pHold] > 0.5f ? juce::String ("FROZEN")
                             : juce::String (n) + (n == 1 ? " ECHO . " : " ECHOES . ") + juce::String (juce::roundToInt (longest * 1000.0)) + " MS" + (now[pFeedback] > 0.0f ? " . FEEDBACK " + juce::String (juce::roundToInt (now[pFeedback])) + " %" : juce::String());
    g.drawText (right, m.title, juce::Justification::centredRight, false);
    paintStrip (g, m);
    if (! groundOnMain()) { paintLane (g, m); return; }
    juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (groundRect (m).toNearestInt()); paintTerrain (g, groundRect (m));
}

void PrismConsole::paintStrip (juce::Graphics& g, const MainGeom& m)
{
    const auto s = m.strip; const float base = s.getBottom() - 14.0f, topY = s.getY() + 6.0f;
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (s, 4.0f);
    const double span = juce::jmax (0.03, secs); double step = 0.005;
    for (double q : { 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0 }) if (span / step > 9.0) step = q;
    g.setFont (mono (8.0f));
    for (int k = 0; k * step <= span; ++k)
    {
        const float x = timeX (m, k * step); if (x > s.getRight() - 6.0f) break;
        g.setColour (kTextDim.withAlpha (0.35f)); g.fillRect (x, base, 1.0f, 4.0f);
        if (x < s.getRight() - 40.0f) { g.setColour (kTextDim); g.drawText (k == 0 ? juce::String ("SOUND") : (step < 1.0 ? juce::String (juce::roundToInt (k * step * 1000)) + " MS" : juce::String (k * step, 1) + " S"), juce::Rectangle<float> (x - (k == 0 ? 8.0f : 28.0f), base + 3.0f, 56.0f, 10.0f), k == 0 ? juce::Justification::centredLeft : juce::Justification::centred, false); }
    }
    g.setColour (kTextDim.withAlpha (0.5f)); g.fillRect (s.getX() + 6.0f, base, s.getWidth() - 12.0f, 1.0f);
    g.setColour (kText.withAlpha (0.7f)); g.fillRect (timeX (m, 0) - 1.0f, topY, 2.0f, base - topY);
    if (bent()) for (int i = 0; i < kEchoes; ++i) if (pat.e[i].on)              // where the stone landed, and where Grid or Tighten took the echo
    {
        const float x0 = timeX (m, pat.raw[i]), x1 = timeX (m, pat.e[i].t); if (x0 > s.getRight() - 6.0f) continue;
        g.setColour (kWarm.withAlpha (0.9f)); g.drawEllipse (x0 - 2.5f, base - 2.5f, 5.0f, 5.0f, 1.2f);
        juce::Path q; q.startNewSubPath (x0, base - 3.0f); q.quadraticTo ((x0 + x1) * 0.5f, base - 14.0f, x1, base - 1.0f); g.setColour (kWarm.withAlpha (0.55f)); g.strokePath (q, juce::PathStrokeType (1.0f));
    }
    for (int i = 0; i < kEchoes; ++i)
    {
        const auto& e = pat.e[i]; if (! e.on) continue;
        const float x = timeX (m, e.t), lv = juce::jlimit (0.05f, 1.0f, 1.0f + (float) (20.0 * std::log10 (juce::jmax (1e-4, e.gain))) / 42.0f), y = base - lv * (base - topY - 4.0f), lit = haveView ? view.land[i] : 0.0f;
        g.setColour (echoCol (i).withAlpha (0.45f + 0.5f * lit)); g.fillRect (x - 0.75f, y, 1.5f, base - y);
        stone (g, { x, y }, 3.6f + 2.6f * lit + (grabEcho == i && grab == gStrip ? 2.0f : 0.0f), lit, (float) i, echoCol (i));
    }
    // a small stone hops from echo to echo as they are heard
    for (auto& f : flying)
    {
        if (! f.ok || f.age > span * 1.02) continue;
        double a = 0.0, b = -1.0; for (auto& e : f.f.p.e) if (e.on) { if (e.t <= f.age) a = juce::jmax (a, e.t); else if (b < 0.0 || e.t < b) b = e.t; }
        if (b < 0.0) continue;
        const float u = (float) ((f.age - a) / juce::jmax (1.0e-4, b - a)), h = juce::jmin (base - topY, 8.0f + 90.0f * (float) ((b - a) / span));
        g.setColour (kWarm); g.fillEllipse (timeX (m, f.age) - 3.0f, base - 4.0f * u * (1.0f - u) * h - 3.0f, 6.0f, 6.0f);
    }
    if (haveView) for (auto& q : view.shard) if (q.echo >= 0 && q.echo < kEchoes)
    {
        const float u = q.age / 0.35f; if (u > 1.0f) continue;
        const float x = timeX (m, pat.e[q.echo].t) + std::sin (q.az * 3.0f + (float) q.echo) * 26.0f * u, y = base - 26.0f * u * (1.3f - u) * (1.0f + std::cos (q.az * 5.0f));
        g.setColour (echoCol (q.echo).withAlpha (1.0f - u)); g.fillRect (x - 1.2f, y - 1.2f, 2.4f, 2.4f);
    }
}

void PrismConsole::paintLane (juce::Graphics& g, const MainGeom& m)
{
    const auto l = m.lane; const float cw = l.getWidth() / kEchoes; const int count = juce::roundToInt (now[pCount]);
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (l, 4.0f);
    auto band = [&] (float a, float b) { return juce::Rectangle<float> (l.getX(), l.getY() + l.getHeight() * a, l.getWidth(), l.getHeight() * (b - a)); };
    auto col = [&] (const juce::Rectangle<float>& r, int i) { return juce::Rectangle<float> (r.getX() + cw * (float) i + 2.0f, r.getY() + 2.0f, cw - 4.0f, r.getHeight() - 4.0f); };
    const int hot = l.contains (hover) ? juce::jlimit (0, kEchoes - 1, (int) ((hover.x - l.getX()) / cw)) : -1;
    auto bar = [&] (juce::Rectangle<float> c, float u, int i, float zero = 0.0f)   // u and zero: 0 at the foot, 1 at the top
    {
        const float a = c.getBottom() - juce::jmax (u, zero) * c.getHeight(), b = c.getBottom() - juce::jmin (u, zero) * c.getHeight(), dim = i >= count ? 0.26f : 1.0f, lit = haveView ? view.land[i] : 0.0f;
        const auto k = echoCol (i);
        g.setColour (kTextDim.withAlpha (i == hot ? 0.18f : 0.07f)); g.fillRect (c);
        g.setGradientFill (juce::ColourGradient (k.withAlpha ((0.75f + 0.25f * lit) * dim), 0.0f, a, k.withAlpha (0.25f * dim), 0.0f, juce::jmax (b, a + 8.0f), false)); g.fillRect (c.getX(), a, c.getWidth(), juce::jmax (1.5f, b - a));
        g.setColour (kText.withAlpha (dim)); g.fillRect (c.getX(), c.getBottom() - u * c.getHeight() - 1.0f, c.getWidth(), 2.0f);
    };
    auto rule = [&] (const juce::Rectangle<float>& r, float u) { g.setColour (kTextDim.withAlpha (0.35f)); g.fillRect (r.getX(), r.getBottom() - 2.0f - u * (r.getHeight() - 4.0f), r.getWidth(), 1.0f); };
    auto name = [&] (const juce::Rectangle<float>& r, const juce::String& t) { const float w = (float) t.length() * 5.6f + 6.0f; tag (g, { r.getRight() - 3.0f - w, r.getY() + 3.0f, w, 12.0f }, t); };
    if (lane == lTime) { const auto r = band (0, 1); for (int i = 0; i < kEchoes; ++i) bar (col (r, i), now[(size_t) (pTime0 + i)] * 0.01f, i); }
    else if (lane == lLevel) { const auto r = band (0, 1); for (int i = 0; i < kEchoes; ++i) bar (col (r, i), now[(size_t) (pLevel0 + i)] * 0.01f, i); }
    else if (lane == lPitch)
    {
        const auto r = band (0, 1); for (float u : { 0.25f, 0.5f, 0.75f }) rule (r, u);
        for (int i = 0; i < kEchoes; ++i)
        {
            const auto c = col (r, i); const float s = now[(size_t) (pSemi0 + i)]; bar (c, 0.5f + s / 48.0f, i, 0.5f);
            const float heard = pat.e[i].on ? (float) pat.e[i].semis : s;
            if (std::abs (heard - s) > 0.05f) { const float y = c.getBottom() - juce::jlimit (0.0f, 1.0f, 0.5f + heard / 48.0f) * c.getHeight(); g.setColour (juce::Colours::white); g.fillEllipse (c.getCentreX() - 3.0f, y - 3.0f, 6.0f, 6.0f); }
        }
        for (int k = 0; k < 2; ++k) tag (g, { r.getX() + 1.0f, r.getY() + r.getHeight() * (k == 0 ? 0.25f : 0.75f) - 6.0f, 24.0f, 12.0f }, k == 0 ? "+12" : "-12");
    }
    else if (lane == lFilter)
    {
        const auto a = band (0, 0.6f), b = band (0.6f, 0.84f), c = band (0.84f, 1.0f);
        for (int i = 0; i < kEchoes; ++i)
        {
            bar (col (a, i), std::log (now[(size_t) (pCut0 + i)] / 60.0f) / std::log (300.0f), i); bar (col (b, i), now[(size_t) (pRes0 + i)] * 0.01f, i);
            const auto t = col (c, i).withSizeKeepingCentre (juce::jmin (24.0f, cw - 6.0f), juce::jmin (11.0f, c.getHeight() - 5.0f)); const int ty = juce::roundToInt (now[(size_t) (pType0 + i)]); juce::Path p;
            if (ty == 0) { p.startNewSubPath (t.getX(), t.getY() + 1); p.lineTo (t.getCentreX() + 2, t.getY() + 1); p.lineTo (t.getRight(), t.getBottom()); }
            else if (ty == 1) { p.startNewSubPath (t.getX(), t.getBottom()); p.lineTo (t.getCentreX(), t.getY()); p.lineTo (t.getRight(), t.getBottom()); }
            else { p.startNewSubPath (t.getX(), t.getBottom()); p.lineTo (t.getCentreX() - 2, t.getY() + 1); p.lineTo (t.getRight(), t.getY() + 1); }
            stroke (g, p, (i == hot && c.contains (hover) ? juce::Colours::white : kText).withAlpha (i < count ? 0.9f : 0.3f), 1.4f);
        }
        name (a, "CUTOFF"); name (b, "RESONANCE");
    }
    else
    {
        const auto a = band (0, 0.58f), b = band (0.58f, 1.0f); rule (a, 0.5f);
        for (int i = 0; i < kEchoes; ++i) { bar (col (a, i), 0.5f + now[(size_t) (pAz0 + i)] / 360.0f, i, 0.5f); bar (col (b, i), std::log (now[(size_t) (pDist0 + i)] / 0.5f) / std::log (80.0f), i); }
        name (a, "ANGLE, RIGHT UP"); name (b, "DISTANCE");
        // the room from above: you in the middle
        const auto r = m.radar; const auto c = r.getCentre(); const float R = r.getWidth() * 0.5f - 6.0f;
        g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillEllipse (r.reduced (2.0f));
        for (float q : { 0.33f, 0.66f, 1.0f }) { g.setColour (kTextDim.withAlpha (0.3f)); g.drawEllipse (c.x - R * q, c.y - R * q, 2 * R * q, 2 * R * q, 1.0f); }
        juce::Path head; head.addTriangle (c.x - 4, c.y + 3, c.x + 4, c.y + 3, c.x, c.y - 6); g.setColour (kText); g.fillPath (head);
        for (int i = kEchoes; --i >= 0;)
        {
            const auto& e = pat.e[i]; if (! e.on) continue;
            const float d = R * juce::jlimit (0.12f, 1.0f, (float) (std::log (e.dist / 0.3) / std::log (133.0))), lit = haveView ? view.land[i] : 0.0f;
            stone (g, { c.x + d * (float) std::sin (e.az), c.y - d * (float) std::cos (e.az) }, 3.4f + 2.5f * lit + (grab == gRadar && grabEcho == i ? 2.0f : 0.0f), lit, (float) i, echoCol (i));
        }
    }
    static const char* const hint[kLanes] = { "DRAG ACROSS: WHEN EACH ECHO COMES", "DRAG ACROSS: HOW LOUD. AT THE VERY BOTTOM AN ECHO IS OFF", "DRAG ACROSS: PITCH. A WHITE DOT IS WHAT YOU HEAR", "CUTOFF AND RESONANCE. CLICK A SIGN: LOW, BAND, HIGH PASS", "ANGLE AND DISTANCE, OR DRAG THE STONES ROUND YOU" };
    g.setColour (hoverText.isNotEmpty() ? kText : kTextDim); g.setFont (mono (8.5f));
    g.drawFittedText (msgTicks > 0 ? msg : hoverText.isNotEmpty() ? hoverText : juce::String (hint[lane]), m.foot.toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

void PrismConsole::drawAt (juce::Point<float> p, juce::Point<float> from, juce::Rectangle<float> pad, bool fine)
{
    const auto m = mainGeom (pad); const auto l = m.lane; const float cw = l.getWidth() / kEchoes;
    auto ix = [&] (float x) { return (x - l.getX()) / cw - 0.5f; };
    const float i0 = ix (from.x), i1 = ix (p.x);
    const int lo = juce::jlimit (0, kEchoes - 1, juce::roundToInt (juce::jmin (i0, i1))), hi = juce::jlimit (0, kEchoes - 1, juce::roundToInt (juce::jmax (i0, i1)));
    float a = 0, b = 1;
    if (lane == lFilter) { a = grabPart == 0 ? 0.0f : 0.6f; b = grabPart == 0 ? 0.6f : 0.84f; }
    else if (lane == lPlace) { a = grabPart == 0 ? 0.0f : 0.58f; b = grabPart == 0 ? 0.58f : 1.0f; }
    const float top = l.getY() + a * l.getHeight() + 2.0f, h = (b - a) * l.getHeight() - 4.0f;
    for (int i = lo; i <= hi; ++i)
    {
        const float u = std::abs (i1 - i0) < 0.01f ? 1.0f : juce::jlimit (0.0f, 1.0f, ((float) i - i0) / (i1 - i0)), v = juce::jlimit (0.0f, 1.0f, 1.0f - (from.y + (p.y - from.y) * u - top) / h);
        if (lane == lTime) set (pTime0 + i, 100.0f * v);
        else if (lane == lLevel) set (pLevel0 + i, 100.0f * v);
        else if (lane == lPitch) { const float s = (v - 0.5f) * 48.0f; set (pSemi0 + i, fine ? s : std::round (s)); }
        else if (lane == lFilter) { if (grabPart == 0) set (pCut0 + i, v > 0.985f ? 18000.0f : 60.0f * std::pow (300.0f, v)); else if (grabPart == 1) set (pRes0 + i, 100.0f * v); }
        else { if (grabPart == 0) { const float d = (v - 0.5f) * 360.0f; set (pAz0 + i, std::abs (d) < 4.0f ? 0.0f : d); } else set (pDist0 + i, 0.5f * std::pow (80.0f, v)); }
    }
}

void PrismConsole::mainDown (juce::Point<float> p, juce::Rectangle<float> pad)
{
    release(); last = p;
    const auto m = mainGeom (pad);
    if (groundOnMain()) { if (groundRect (m).contains (p)) groundDown (p, groundRect (m)); return; }
    if (m.strip.contains (p) && ! terrain())
    {
        float best = 14.0f;
        for (int i = 0; i < kEchoes; ++i) if (pat.e[i].on && std::abs (timeX (m, pat.e[i].t) - p.x) < best) { best = std::abs (timeX (m, pat.e[i].t) - p.x); grabEcho = i; }
        if (grabEcho >= 0) grab = gStrip;
        return;
    }
    if (lane == lPlace && m.radar.contains (p))
    {
        const auto c = m.radar.getCentre(); const float R = m.radar.getWidth() * 0.5f - 6.0f; float best = 14.0f;
        for (int i = 0; i < kEchoes; ++i)
        {
            const auto& x = pat.e[i]; if (! x.on) continue;
            const float d = R * juce::jlimit (0.12f, 1.0f, (float) (std::log (x.dist / 0.3) / std::log (133.0)));
            const float o = p.getDistanceFrom ({ c.x + d * (float) std::sin (x.az), c.y - d * (float) std::cos (x.az) });
            if (o < best) { best = o; grabEcho = i; }
        }
        if (grabEcho >= 0 && ! terrain()) grab = gRadar;
        return;
    }
    if (m.lane.contains (p))
    {
        grabPart = part (m, p); grab = gLaneGrab;
        if (lane == lFilter && grabPart == 2)
        {
            const int i = juce::jlimit (0, kEchoes - 1, (int) ((p.x - m.lane.getX()) / (m.lane.getWidth() / kEchoes)));
            grabEcho = (juce::roundToInt (par (pType0 + i)) + 1) % 3; set (pType0 + i, (float) grabEcho); return;
        }
        drawAt (p, p, pad, false);
    }
}

void PrismConsole::mainDrag (juce::Point<float> p, juce::Rectangle<float> pad, bool fine, float dy)
{
    const auto m = mainGeom (pad); hover = p;
    if (grab == gGround || grab == gStone || grab == gArrow) { groundDrag (p, groundRect (m)); return; }
    if (grab == gLaneGrab)
    {
        if (lane == lFilter && grabPart == 2) { if (m.lane.contains (p) && part (m, p) == 2) set (pType0 + juce::jlimit (0, kEchoes - 1, (int) ((p.x - m.lane.getX()) / (m.lane.getWidth() / kEchoes))), (float) grabEcho); }
        else drawAt (p, last, pad, fine);
    }
    else if (grab == gStrip)
    {   // the time under the pointer, and up or down for the level
        const double len = lengthSeconds (now.data(), haveView ? view.bpm : 120.0), t = (p.x - timeX (m, 0)) / (double) (timeX (m, 1.0) - timeX (m, 0));
        set (pTime0 + grabEcho, (float) (100.0 * juce::jmax (0.0, t) / len));
        if (dy != 0.0f) set (pLevel0 + grabEcho, par (pLevel0 + grabEcho) - (p.y - last.y) / (m.strip.getHeight() - 24.0f) * 100.0f);
    }
    else if (grab == gRadar)
    {
        const auto c = m.radar.getCentre(); const float R = m.radar.getWidth() * 0.5f - 6.0f; const auto d = p - c;
        const float sp = juce::jmax (0.05f, now[pSpread] * 0.01f), ds = juce::jmax (0.05f, now[pDistance] * 0.01f);
        float az = std::atan2 (d.x, -d.y) * 57.29578f - now[pRotate]; while (az > 180) az -= 360; while (az < -180) az += 360;
        set (pAz0 + grabEcho, az / sp);
        const float dist = 0.3f * std::pow (133.0f, juce::jlimit (0.12f, 1.0f, d.getDistanceFromOrigin() / R)); set (pDist0 + grabEcho, 1.0f + (dist - 1.0f) / ds);
    }
    last = p; refreshPattern();
}

void PrismConsole::mainMove (juce::Point<float> p, juce::Rectangle<float> pad)
{
    hover = p; hoverText = {};
    const auto m = mainGeom (pad); groundHover = { -1.0f, -1.0f };
    if (groundOnMain() && groundRect (m).contains (p)) { groundMove (p, groundRect (m)); return; }
    if (! groundOnMain() && m.lane.contains (p)) hoverText = describe (juce::jlimit (0, kEchoes - 1, (int) ((p.x - m.lane.getX()) / (m.lane.getWidth() / kEchoes))));
    else if (m.strip.contains (p))
    {
        float best = 12.0f; int k = -1;
        for (int i = 0; i < kEchoes; ++i) if (pat.e[i].on && std::abs (timeX (m, pat.e[i].t) - p.x) < best) { best = std::abs (timeX (m, pat.e[i].t) - p.x); k = i; }
        if (k >= 0) hoverText = describe (k);
    }
}

void PrismConsole::mainDouble (juce::Point<float> p, juce::Rectangle<float> pad)
{
    const auto m = mainGeom (pad);
    if (groundOnMain() || ! m.lane.contains (p)) return;
    const int i = juce::jlimit (0, kEchoes - 1, (int) ((p.x - m.lane.getX()) / (m.lane.getWidth() / kEchoes))), q = part (m, p);
    const int base[kLanes] = { pTime0, pLevel0, pSemi0, q == 0 ? (int) pCut0 : q == 1 ? (int) pRes0 : -1, q == 0 ? (int) pAz0 : (int) pDist0 };
    if (base[lane] >= 0) set (base[lane] + i, typed.info (base[lane] + i).def);
}

void PrismConsole::shape (int i)
{
    if (groundOnMain()) { setGround (i); return; }
    if (i == 6) { if (! terrain()) setPage (1); return; }                         // the borrowed rhythm is on the STONE page
    ++shapeSeed; const auto seed = (uint32_t) (typed.currentSeed() % 1000u) + shapeSeed * 13u; Lanes l = lanes(); Roll r (seed);
    if (lane == lTime) { if (i < kShapes) { shapePattern (i, seed, l); setLanes (l, true, true, false, false, true); } return; }
    if (i == 5)                                                                 // RESET: the lane shown, as it started
    {
        const int base[kLanes][3] = { { pTime0, -1, -1 }, { pLevel0, -1, -1 }, { pSemi0, -1, -1 }, { pCut0, pRes0, pType0 }, { pAz0, pDist0, -1 } };
        for (int first : base[lane]) if (first >= 0) for (int k = 0; k < kEchoes; ++k) set (first + k, typed.info (first + k).def);
        return;
    }
    if (lane == lPlace)
    {
        for (int k = 0; k < kEchoes; ++k)
        {
            const float u = (float) k / 15.0f;
            if (i == 0) { l.az[k] = -80.0f + 160.0f * u; l.dist[k] = 1.5f; }
            else if (i == 1) { l.az[k] = -180.0f + 22.5f * (float) k; l.dist[k] = 1.5f; }
            else if (i == 2) { l.az[k] = k % 2 ? 80.0f : -80.0f; l.dist[k] = 1.0f + 0.2f * (float) k; }
            else if (i == 3) { l.az[k] = -10.0f + 60.0f * u; l.dist[k] = std::pow (25.0f, u); }
            else { l.az[k] = (float) (180.0 * r.bip()); l.dist[k] = (float) (0.8 + 9.0 * r.uni() * r.uni()); }
        }
        setLanes (l, false, false, false, false, true); return;
    }
    for (int k = 0; k < kEchoes; ++k)
    {
        const double u = curveAt (i, k, r);
        if (lane == lLevel) l.level[k] = i == 0 ? 90.0f : (float) (45.0 + 55.0 * u);
        else if (lane == lPitch) l.semi[k] = i == 0 ? 0.0f : (float) std::round (i == 3 ? 12.0 * u : -12.0 + 24.0 * u);
        else l.cut[k] = i == 0 ? 18000.0f : (float) (350.0 * std::pow (45.0, u));
    }
    setLanes (l, false, lane == lLevel, lane == lPitch, lane == lFilter, false);
}

void PrismConsole::bakeTerrain()
{
    Lanes l = lanes(); double longest = 0.0; for (auto& e : pat.e) if (e.on) longest = juce::jmax (longest, e.t);
    if (longest <= 0.0) { say ("THE STONE LANDS NOWHERE: NOTHING TO COPY"); return; }
    const float sp = juce::jmax (0.05f, now[pSpread] * 0.01f), ds = juce::jmax (0.05f, now[pDistance] * 0.01f);
    for (int i = 0; i < kEchoes; ++i)
    {
        const auto& e = pat.e[i];
        l.time[i] = e.on ? (float) (100.0 * e.t / longest) : 100.0f; l.level[i] = e.on ? (float) gainLevel (e.gain) : 0.0f;
        if (e.on) { float az = (float) (e.az * 57.29578) - now[pRotate]; l.az[i] = juce::jlimit (-180.0f, 180.0f, az / sp); l.dist[i] = juce::jlimit (0.5f, 40.0f, 1.0f + (float) (e.dist - 1.0) / ds); }
    }
    setLanes (l, true, true, false, false, true);
    set (pSync, 0.0f); set (pGrid, 0.0f); set (pTighten, 0.0f); set (pLength, (float) (longest * 1000.0)); set (pSource, 0.0f);
    say ("THE STONE'S ECHOES ARE NOW YOURS TO DRAW");
}

//==============================================================================
// EXTRAS' glass: the ground and the stone, or a recording's rhythm
juce::Point<float> PrismConsole::world (juce::Rectangle<float> pad, double x, double y) const
{
    const auto c = pad.reduced (8.0f, 4.0f);
    return { c.getX() + (float) (x / kWorldW) * c.getWidth(), c.getBottom() - 16.0f - (float) (y / (kSkyH * 1.04)) * (c.getHeight() - (pad.getHeight() < 230.0f ? 18.0f : 34.0f)) };   // (MAIN's is lower and has no title)
}
// The stone is drawn where the sound is: a moment of the sound becomes a moment of the flight through the echoes on either side of it.
double PrismConsole::flightTime (double age, const Seen& f) const
{
    const auto& q = f.p;
    double a0 = 0.0, f0 = q.fallSkipped;
    for (int i = 0; i < kEchoes; ++i)
    {
        if (! q.e[i].on) continue;
        if (age < q.e[i].t) return f0 + (q.fly[i] - f0) * (q.e[i].t > a0 ? (age - a0) / (q.e[i].t - a0) : 1.0);
        a0 = q.e[i].t; f0 = q.fly[i];
    }
    return f0 + (age - a0) + (f.end() < f0 ? 1.0 : 0.0);
}

void PrismConsole::paintTerrain (juce::Graphics& g, juce::Rectangle<float> pad)
{
    const auto c = pad;
    const int s = juce::roundToInt (now[pSurface]); const auto k = surfaceColour (s); const float size = now[pSize] * 0.01f, alive = 1.0f; const bool real = seen.real, small = pad.getHeight() < 230.0f;
    // the ground
    juce::Path top, body;
    auto line = [&] (int i, int n, double x, double y) { const auto p = world (pad, x, y); if (i == 0) top.startNewSubPath (p.withX (c.getX())); top.lineTo (p); if (i == n) top.lineTo (p.withX (c.getRight())); };
    if (real) { double gy[kGround]; for (int i = 0; i < kGround; ++i) gy[i] = juce::jlimit (0.0f, 1.0f, now[(size_t) (pGround0 + i)] * 0.01f); Land land; land.set (gy); for (int i = 0; i <= Land::kSeg; ++i) line (i, Land::kSeg, i * Land::dx, land.y[i]); }
    else for (int i = 0; i < kGround; ++i) line (i, kGround - 1, groundX (i), kGroundH * now[(size_t) (pGround0 + i)] * 0.01);
    body = top; body.lineTo (c.getRight(), c.getBottom()); body.lineTo (c.getX(), c.getBottom()); body.closeSubPath();
    g.setGradientFill (juce::ColourGradient (k.withMultipliedBrightness (0.7f).withAlpha (alive), 0, c.getCentreY(), k.withMultipliedBrightness (0.2f).withAlpha (alive), 0, c.getBottom(), false)); g.fillPath (body);
    {
        juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (body);   // each surface has its own marks
        Roll r (9); g.setColour (k.brighter (0.25f).withAlpha (0.28f * alive));
        if (s == 0 || s == 1) for (int i = 0; i < 70; ++i) { const float x = c.getX() + c.getWidth() * (float) r.uni(), y = c.getBottom() - c.getHeight() * 0.7f * (float) r.uni(), z = 2.0f + 5.0f * (float) r.uni(); juce::Path q; q.addTriangle (x, y, x + z * 2, y + z * 0.6f, x + z * 0.5f, y + z); g.fillPath (q); }
        else if (s == 2) for (int i = 0; i < 24; ++i) { const float x = c.getX() + c.getWidth() * (float) i / 23.0f; g.drawLine (x, c.getY(), x - 30.0f, c.getBottom(), 1.0f); }
        else if (s == 3) for (int i = 0; i < 12; ++i) { const float y = c.getBottom() - 9.0f * (float) i; juce::Path q; q.startNewSubPath (c.getX(), y); for (int j = 1; j <= 12; ++j) q.lineTo (c.getX() + c.getWidth() * (float) j / 12.0f, y + 3.0f * std::sin ((float) (j * 1.7 + i * 2.1))); g.strokePath (q, juce::PathStrokeType (1.1f)); }
        else if (s == 4) for (int i = 0; i < 26; ++i) { const float x = c.getX() + c.getWidth() * (float) r.uni(), y = c.getBottom() - c.getHeight() * 0.7f * (float) r.uni(), z = 14.0f + 26.0f * (float) r.uni(); g.drawLine (x, y, x + z, y - z * 0.5f, 1.0f); g.drawLine (x + z * 0.4f, y - z * 0.2f, x + z * 0.6f, y + z * 0.3f, 1.0f); }
        else for (int i = 0; i < 60; ++i) { const float x = c.getX() + c.getWidth() * (float) r.uni(), y = c.getBottom() - c.getHeight() * 0.7f * (float) r.uni(), z = 2.0f + 6.0f * (float) r.uni(); g.fillEllipse (x, y, z * 2, z); }
    }
    stroke (g, top, k.brighter (0.7f).withAlpha (alive), 2.0f);
    // the way of the throw, as set
    auto way = [&] (double from, double to, juce::Colour col, float w)
    {
        juce::Path p; bool on = false;
        for (double t = from; t < to; t += 0.008) { double x = 0, y = 0, th = 0; seen.at (t, x, y, th); const auto q = world (pad, x, y); if (! on) p.startNewSubPath (q); else p.lineTo (q); on = true; }
        if (on) { juce::Path d; const float dash[2] = { 3.0f, 4.0f }; juce::PathStrokeType (w).createDashedStroke (d, p, dash, 2); g.setColour (col); g.fillPath (d); }
    };
    const float px = c.getWidth() / (float) kWorldW, rr = real ? juce::jmax (4.0f, (float) stoneRadius (size) * px) : 5.0f + 8.0f * size;
    {
        double heardTo = seen.end(), vmax = 0.01; for (int e = 0; e < kEchoes; ++e) if (auto* h = seen.landing (e)) { heardTo = h->t; vmax = juce::jmax (vmax, h->v); }
        if (pat.fallSkipped > 0.0) way (0.0, pat.fallSkipped, kTextDim.withAlpha (0.45f), 1.2f);
        way (pat.fallSkipped, heardTo, kLit.withAlpha (0.55f), 1.4f);
        if (real) for (int i = 0; i < seen.flyer.hits; ++i) { const auto p = world (pad, seen.flyer.hit[i].x, seen.flyer.hit[i].y); g.setColour (kTextDim.withAlpha (0.35f)); g.fillEllipse (p.x - 1.0f, p.y - 1.0f, 2.0f, 2.0f); }   // too quiet to be one of the echoes
        if (auto* h = seen.fall())   // the sound itself
        {
            const auto p = world (pad, h->x, h->y); g.setColour (kWarm); g.drawEllipse (p.x - 7.0f, p.y - 7.0f, 14.0f, 14.0f, 1.5f);
            g.setFont (mono (8.0f)); g.drawText ("YOUR SOUND", juce::Rectangle<float> (80.0f, 10.0f).withCentre ({ juce::jlimit (c.getX() + 42.0f, c.getRight() - 42.0f, p.x), juce::jmin (p.y + 14.0f, c.getBottom() - 21.0f) }), juce::Justification::centred, false);
        }
        for (int e = kEchoes; --e >= 0;)
        {
            const auto* h = seen.landing (e); if (h == nullptr) continue;
            const auto p = world (pad, h->x, h->y); const float q = 3.0f + 5.0f * (float) (h->v / vmax), lit = haveView ? view.land[e] : 0.0f;
            if (lit > 0.03f) { const float z = q + 16.0f * (1.0f - lit); g.setColour (kText.withAlpha (lit)); g.drawEllipse (p.x - z, p.y - z * 0.5f, 2 * z, z, 1.4f); }
            g.setColour (echoCol (e)); g.fillEllipse (p.x - q * 0.5f, p.y - q * 0.5f, q, q);
        }
    }
    // the stone in your hand, and the arrow of the throw
    const auto hand = world (pad, now[pStartX] * 0.01 * kWorldW, now[pStartY] * 0.01 * kSkyH);
    const float an = now[pAngle] * 0.0174533f; const auto tip = hand + juce::Point<float> (std::cos (an), -std::sin (an)) * (handRoom() + 7.0f * now[pLaunch]);
    { juce::Path a; a.addArrow ({ hand, tip }, 1.6f, 8.0f, 9.0f); g.setColour (kWarm.withAlpha (grab == gArrow || tip.getDistanceFrom (groundHover) < 12.0f ? 1.0f : 0.8f)); g.fillPath (a); }
    const float held = hand.getDistanceFrom (groundHover) < rr + 5.0f || grab == gStone ? 0.6f : 0.0f;
    if (real) this->body (g, hand, rr, 0.0, held, kLit); else stone (g, hand, rr, held, 0.4f, kLit);
    // the stones that are falling now, and their debris
    for (auto& f : flying)
    {
        if (! f.ok || f.f.end() <= 0.0) continue;
        double last = 0.0; for (int e = 0; e < kEchoes; ++e) if (auto* h = f.f.landing (e)) last = h->t;
        const double t = flightTime (f.age, f.f), stay = real ? juce::jmin (f.f.end(), last + 0.8) : last; if (t > stay + 0.4) continue;
        double x = 0, y = 0, th = 0; f.f.at (t, x, y, th); const float fade = (float) juce::jlimit (0.0, 1.0, 1.0 - (t - stay) / 0.4);
        for (int q = 4; q >= 1; --q) { double tx = 0, ty = 0, tt = 0; f.f.at (juce::jmax (0.0, t - 0.014 * q), tx, ty, tt); const auto p = world (pad, tx, ty); const float z = rr * (0.8f - 0.12f * (float) q); g.setColour (kLit.withAlpha (0.16f * fade)); g.fillEllipse (p.x - z, p.y - z, 2 * z, 2 * z); }
        if (fade <= 0.3f) continue;
        if (real) this->body (g, world (pad, x, y), rr, th, 0.5f * fade, kLit); else stone (g, world (pad, x, y), rr * 0.8f, 0.5f * fade, (float) (x * 4.0), kLit);
    }
    if (haveView) for (auto& q : view.shard) if (const auto* h = seen.landing (q.echo))
    {
        const float u = q.age / 0.5f; if (u > 1.0f) continue;
        const float side = std::sin (q.az * 7.0f + (float) q.echo * 1.3f), up = 0.5f + 0.5f * std::cos (q.az * 11.0f);
        const auto p = world (pad, h->x, h->y) + juce::Point<float> (side * 60.0f * u, -(36.0f + 40.0f * up) * u * (1.0f - u) * 1.8f); const float z = 1.4f + 2.0f * q.level;
        g.setColour (echoCol (q.echo).withAlpha (1.0f - u)); juce::Path t; t.addTriangle (p.x - z, p.y + z, p.x + z, p.y + z * 0.4f, p.x, p.y - z * 1.2f); g.fillPath (t);
    }
    glassKey (g, cornerKey (pad, 0), "COPY TO MY DRAWING", cornerKey (pad, 0).contains (groundHover));
    if (const auto old = stoneKeyText(); old.isNotEmpty()) glassKey (g, cornerKey (pad, 1), old, cornerKey (pad, 1).contains (groundHover));
    if (! small)
    {
        const int all = seen.landings(), heard = [this] { int n = 0; for (auto& e : pat.e) n += e.on ? 1 : 0; return n; }();
        g.setColour (kText); g.setFont (mono (11.0f));
        g.drawText (">> THE FALLING STONE MAKES THE ECHOES . " + juce::String (all) + (all == 1 ? " LANDING" : " LANDINGS") + (real && all > heard ? ", THE LOUDEST " + juce::String (heard) + " ARE HEARD" : juce::String()), c.withHeight (20.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft, false);
    }
    juce::String t = msgTicks > 0 ? msg : hoverText;
    if (t.isEmpty()) t = ! pat.e[0].on ? juce::String ("THIS THROW NEVER LANDS TWICE: MORE BOUNCE, MORE HEIGHT, OR WALLS")
                       : bent() ? juce::String (now[pGrid] > 0.5f ? "GRID" : "TIGHTEN") + " MOVES THE ECHOES OFF THE LANDINGS" + (small ? ": THE RINGS ARE WHERE THE STONE LANDED" : "")
                       : juce::String ("DRAW THE GROUND. DRAG THE STONE, AND THE ARROW TO THROW IT");
    const auto foot = c.withTop (c.getBottom() - 15.0f);
    g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRect (foot);
    g.setColour (kText); g.setFont (mono (8.5f)); g.drawFittedText (t, foot.reduced (8.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

void PrismConsole::paintCast (juce::Graphics& g, juce::Rectangle<float> pad)
{
    auto r = pad.reduced (6.0f, 2.0f);
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> YOUR DRAWING MAKES THE ECHOES . BORROW A RHYTHM FOR IT", r.removeFromTop (18.0f), juce::Justification::centredLeft, false);
    const auto foot = r.removeFromBottom (15.0f);
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (r, 4.0f);
    const bool rec = haveView && view.castState == Dsp::castRecording, armed = haveView && view.castState == Dsp::castArmed;
    if (! castPeaks.empty() || castHitList.size() > 1)
    {
        const double len = castPeaks.empty() ? castHitList.back().t * 1.05 + 0.05 : (double) castL.size() / castRate; const float mid = r.getCentreY();
        g.setColour (kTextDim.withAlpha (0.7f));
        for (size_t i = 0; i < castPeaks.size(); ++i) { const float h = juce::jmax (0.5f, castPeaks[i] * r.getHeight() * 0.44f); g.fillRect (r.getX() + r.getWidth() * (float) i / (float) castPeaks.size(), mid - h, r.getWidth() / (float) castPeaks.size() * 0.75f, h * 2); }
        Lanes l; double ms = 0; castPattern (castHitList, l, ms); const double t0 = castHitList.empty() ? 0.0 : castHitList[0].t;
        for (size_t i = 0; i < castHitList.size(); ++i)
        {
            const auto& h = castHitList[i]; const float x = r.getX() + (float) (h.t / len) * r.getWidth(), y = r.getY() + 6.0f + (1.0f - (float) std::sqrt (h.level)) * r.getHeight() * 0.5f;
            bool used = i == 0; for (int e = 0; e < kEchoes; ++e) used = used || (l.level[e] > 0 && std::abs (l.time[e] * 0.00001 * ms - (h.t - t0)) < 0.0005);
            g.setColour ((i == 0 ? kWarm : kLit).withAlpha (used ? 0.85f : 0.25f)); g.fillRect (x, y, 1.0f, r.getBottom() - y); g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);
        }
    }
    else
    {
        g.setColour (kText); g.setFont (mono (12.0f)); g.drawText ("DROP A RECORDING HERE", r.withHeight (r.getHeight() * 0.5f), juce::Justification::centredBottom, false);
        g.setColour (kTextDim); g.setFont (mono (9.0f)); g.drawFittedText ("Falling coins, a rockslide, a ricochet. Its hits become the echoes of your sound; the recording itself is never heard.", r.withTrimmedTop (r.getHeight() * 0.55f).reduced (20.0f, 0.0f).toNearestInt(), juce::Justification::centredTop, 3, 0.85f);
    }
    if (armed || rec)
    {
        g.setColour (juce::Colour (0xff0a0e12).withAlpha (0.78f)); g.fillRoundedRectangle (r, 4.0f); g.setColour (rec ? kWarm : kText); g.setFont (mono (12.0f));
        g.drawText (rec ? "LISTENING ... STOP FOR A SECOND WHEN IT IS DONE" : "ARMED: PLAY THE RHYTHM ON THIS TRACK", r, juce::Justification::centred, false);
        if (rec) g.fillRect (r.getX(), r.getBottom() - 3.0f, r.getWidth() * view.progress, 3.0f);
    }
    juce::String t = msgTicks > 0 ? msg : taps.size() > 0 ? juce::String (taps.size()) + " TAPS: STOP WHEN THE RHYTHM IS DONE" : castName.isNotEmpty() ? "THE RHYTHM COMES FROM " + castName.toUpperCase() : juce::String ("THE FIRST HIT IS YOUR SOUND, THE ECHOES ARE THE HITS AFTER IT");
    g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText (t, foot.toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

void PrismConsole::groundDown (juce::Point<float> p, juce::Rectangle<float> pad)
{
    release(); last = p;
    if (! terrain()) { if (castPeaks.empty() && castHitList.empty()) openFile (true); return; }
    if (cornerKey (pad, 0).contains (p)) { bakeTerrain(); return; }
    if (cornerKey (pad, 1).contains (p) && stoneKeyText().isNotEmpty())
    {
        typed.state->state.setProperty (PrismTraits::hadOldStone(), true, nullptr);
        const bool back = ! oldStone(); set (pOldStone, back ? 1.0f : 0.0f); say (back ? "THE OLD STONE IS BACK" : "THE NEW STONE: BOUNCE MAY WANT TO GO UP"); return;
    }
    const auto hand = world (pad, now[pStartX] * 0.01 * kWorldW, now[pStartY] * 0.01 * kSkyH); const float an = now[pAngle] * 0.0174533f;
    const auto tip = hand + juce::Point<float> (std::cos (an), -std::sin (an)) * (handRoom() + 7.0f * now[pLaunch]);
    grab = tip.getDistanceFrom (p) < 11.0f ? gArrow : hand.getDistanceFrom (p) < juce::jmax (15.0f, handRoom()) ? gStone : gGround;
    if (grab == gGround) groundDrag (p, pad);
}

void PrismConsole::groundDrag (juce::Point<float> p, juce::Rectangle<float> pad)
{
    groundHover = p;
    if (grab == gGround)
    {
        const auto a = world (pad, 0, 0), b = world (pad, kWorldW, kGroundH);
        auto ix = [&] (float x) { return (x - a.x) / (b.x - a.x) * (float) (kGround - 1); };
        const float i0 = ix (last.x), i1 = ix (p.x);
        const int lo = juce::jlimit (0, kGround - 1, juce::roundToInt (juce::jmin (i0, i1))), hi = juce::jlimit (0, kGround - 1, juce::roundToInt (juce::jmax (i0, i1)));
        for (int i = lo; i <= hi; ++i)
        {
            const float u = std::abs (i1 - i0) < 0.01f ? 1.0f : juce::jlimit (0.0f, 1.0f, ((float) i - i0) / (i1 - i0));
            set (pGround0 + i, 100.0f * juce::jlimit (0.0f, 1.0f, (last.y + (p.y - last.y) * u - a.y) / (b.y - a.y)));
        }
    }
    else if (grab == gStone) { const auto a = world (pad, 0, 0), b = world (pad, kWorldW, kSkyH); set (pStartX, 100.0f * (p.x - a.x) / (b.x - a.x)); set (pStartY, 100.0f * (p.y - a.y) / (b.y - a.y)); }
    else if (grab == gArrow)
    {
        const auto hand = world (pad, par (pStartX) * 0.01 * kWorldW, par (pStartY) * 0.01 * kSkyH); const auto d = p - hand;
        set (pLaunch, (d.getDistanceFromOrigin() - handRoom()) / 7.0f); if (d.getDistanceFromOrigin() > 8.0f) set (pAngle, std::atan2 (-d.y, d.x) * 57.29578f);
    }
    last = p; refreshPattern();
}

void PrismConsole::groundMove (juce::Point<float> p, juce::Rectangle<float> pad)
{
    groundHover = p; hoverText = {};
    if (! terrain()) return;
    float best = 9.0f; int k = -1;
    for (int e = 0; e < kEchoes; ++e) if (auto* q = seen.landing (e)) { const float d = world (pad, q->x, q->y).getDistanceFrom (p); if (d < best) { best = d; k = e; } }
    if (k >= 0) hoverText = describe (k);
}

void PrismConsole::setGround (int i)
{
    ++shapeSeed; const auto seed = (uint32_t) (typed.currentSeed() % 1000u) + shapeSeed * 13u;
    float g[kGround]; shapeGround (i, seed, g); for (int k = 0; k < kGround; ++k) set (pGround0 + k, g[k]);
}

void PrismConsole::castKey (int i)
{
    if (i == 0) openFile (true);
    else if (i == 1) typed.sendCommand (Dsp::cmdCastArm);
    else if (i == 2) tap();
    else if (i < 5) { castSens = juce::jlimit (0.0, 1.0, castSens + (i == 3 ? 0.15 : -0.15)); if (! castL.empty()) { castHitList = castHits (castL, castR, castRate, castSens); applyCast(); } else say ("LOAD OR RECORD A RHYTHM FIRST"); }
}

//==============================================================================
// cast, your sound, files
void PrismConsole::applyCast()
{
    Lanes l = lanes(); double ms = 0;
    const int n = castPattern (castHitList, l, ms);
    if (n <= 0) { say ("NO SECOND HIT IN IT: TRY MORE HITS"); return; }
    setLanes (l, true, true, false, false, true);
    set (pSource, 0.0f); set (pSync, 0.0f); set (pLength, (float) ms); set (pCount, (float) n);
    typed.state->state.setProperty ("castName", castName, nullptr);
    refreshPattern(); say (juce::String (n) + " ECHOES FROM " + castName.toUpperCase());
}
void PrismConsole::castFrom (std::vector<float> l, std::vector<float> r, double rate, const juce::String& name)
{
    castL = std::move (l); castR = std::move (r); castRate = rate; castName = name; castPeaks.assign (300, 0.0f); float top = 1e-6f;
    for (size_t i = 0; i < castL.size(); ++i) { auto& q = castPeaks[juce::jmin ((size_t) 299, i * 300 / juce::jmax ((size_t) 1, castL.size()))]; q = juce::jmax (q, std::abs (castL[i]), std::abs (castR[i])); top = juce::jmax (top, q); }
    for (auto& q : castPeaks) q /= top;
    castHitList = castHits (castL, castR, castRate, castSens); applyCast();
}
void PrismConsole::castFile (const juce::File& f)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
    if (rd == nullptr || rd->sampleRate < 1000.0 || rd->lengthInSamples < 64) { say ("THAT FILE ISN'T AUDIO I CAN READ"); return; }
    const int n = (int) juce::jmin (rd->lengthInSamples, (juce::int64) (20.0 * rd->sampleRate));
    juce::AudioBuffer<float> b (2, n); b.clear(); rd->read (&b, 0, n, 0, true, true); if (rd->numChannels < 2) b.copyFrom (1, 0, b, 0, 0, n);
    castFrom ({ b.getReadPointer (0), b.getReadPointer (0) + n }, { b.getReadPointer (1), b.getReadPointer (1) + n }, rd->sampleRate, f.getFileNameWithoutExtension());
}
void PrismConsole::tap() { taps.add (juce::Time::getMillisecondCounterHiRes()); if (taps.size() > 40) taps.remove (0); }
void PrismConsole::openFile (bool rhythm)
{
    chooser = std::make_unique<juce::FileChooser> (rhythm ? "A recording whose rhythm to take" : "Your sound", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    juce::Component::SafePointer<PrismConsole> me (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [me, rhythm] (const juce::FileChooser& fc)
    {
        if (me == nullptr || fc.getResult() == juce::File()) return;
        if (rhythm) { me->castFile (fc.getResult()); return; }
        juce::String err; if (! me->sound.load (fc.getResult(), err)) me->say (err.toUpperCase()); me->renders.renderNow();
    });
}
bool PrismConsole::isInterestedInFileDrag (const juce::StringArray& f) { for (auto& x : f) if (sk::render::isAudioFile (x)) return true; return false; }
void PrismConsole::filesDropped (const juce::StringArray& f, int, int)
{
    // EXTRAS takes a recording's rhythm; the other pages take it as your sound
    for (auto& q : f) if (sk::render::isAudioFile (q))
    {
        if (getPage() == 1) castFile (juce::File (q));
        else { juce::String err; if (sound.load (juce::File (q), err)) say (sound.name.toUpperCase() + " IS YOUR SOUND: PLAY IT ON THE GAME PAGE"); else say (err.toUpperCase()); renders.renderNow(); }
        break;
    }
}
