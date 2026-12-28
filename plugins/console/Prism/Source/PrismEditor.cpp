#include "PrismEditor.h"
#include "PrismAssets.h"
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
    ground = juce::jlimit (0, 1, (int) typed.state->state.getProperty ("prismGround", (int) gTerrain));
    castName = typed.state->state.getProperty ("castName", "").toString();
    sound.refresh();
    refreshPattern();
    double longest = 0.05; for (auto& e : pat.e) if (e.on) longest = juce::jmax (longest, e.t);
    secs = longest * 1.06;

    footFaders (pMix, pOutput);
    buildMain();
    beginPage (1); buildExtras();
    beginPage (2); buildGame();
    beginPage (0);
    thirdPageKey ("GAME", "The GAME page: the game dial and Distance, your sound and its variations, hits and ducking.");
    enable3D (PrismAssets::getNamedResource, "Prism");                  // the 3D look: the plates in Assets/ (tools/console3d)
}

//==============================================================================
// MAIN
void PrismConsole::buildMain()
{
    const juce::Rectangle<int> G (30, 72, 840, 282);
    panel ({ 20, 64, 860, 298 });
    glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { paintMain (g, pad); });

    valueCell (cellRect (G, false, 0, 4), "ECHOES", pCount);
    {
        auto length = [this] { return par (pSync) > 0.5f ? (int) pDiv : (int) pLength; };
        valueCell (cellRect (G, false, 1, 4), "LENGTH", length, [this] { return terrain() && par (pSync) < 0.5f; });
    }
    toggleCell (cellRect (G, false, 2, 4), "TEMPO SYNC", pSync);
    toggleCell (cellRect (G, false, 3, 4), "FREEZE", pHold);
    auto noLoop = [this] { return par (pFeedback) <= 0.0f; };
    valueCell (cellRect (G, true, 0, 4), "FEEDBACK", pFeedback);
    choiceCell (cellRect (G, true, 1, 4), "FEEDS BACK", pFeed, noLoop);
    valueCell (cellRect (G, true, 2, 4), "FB TONE", pFbTone, noLoop);
    valueCell (cellRect (G, true, 3, 4), "REPEAT DRY", pRepeat);

    {
        auto h = std::make_unique<Pad>(); auto* pd = h.get();
        pd->setMouseCursor (juce::MouseCursor::CrosshairCursor);
        pd->setTooltip ("Top: the echoes in time; drag a stone for one echo's time and level. Below: the lane chosen by the keys underneath; drag across to draw all sixteen, double-click puts one back. Alt: pitch between semitones.");
        pd->down = [this, pd] (const juce::MouseEvent& e) { mainDown (e.position, pd->getLocalBounds().toFloat()); };
        pd->drag = [this, pd] (const juce::MouseEvent& e) { mainDrag (e.position, pd->getLocalBounds().toFloat(), e.mods.isAltDown(), (float) e.getDistanceFromDragStartY()); mainMove (e.position, pd->getLocalBounds().toFloat()); };
        pd->up = [this] (const juce::MouseEvent&) { release(); };
        pd->move = [this, pd] (const juce::MouseEvent& e) { mainMove (e.position, pd->getLocalBounds().toFloat()); };
        pd->leave = [this] { hover = { -1.0f, -1.0f }; hoverText = {}; };
        pd->twice = [this, pd] (const juce::MouseEvent& e) { mainDouble (e.position, pd->getLocalBounds().toFloat()); };
        pd->setBounds (padRect (G)); addAndMakeVisible (*pd); reg (*pd); pads.push_back (std::move (h));
    }

    panel ({ 20, 368, 860, 36 }, true);
    static const char* const names[kLanes] = { "TIME", "LEVEL", "PITCH", "FILTER", "PLACE" };
    for (int i = 0; i < kLanes; ++i)
        key (names[i], { 28 + i * 68, 374, 64, 24 }, 10.0f, [this, i] { return lane == i; }, [this, i] { lane = i; typed.state->state.setProperty ("prismLane", i, nullptr); hoverText = {}; },
             "Show the " + juce::String (names[i]).toLowerCase() + " of every echo on the glass, to draw.");
    label ("SHAPE", { 370.0f, 374.0f, 44.0f, 24.0f }, false, juce::Justification::centredRight);
    for (int i = 0; i < 6; ++i)
        shapeKeys[(size_t) i] = key ({}, { 418 + i * 76, 374, 72, 24 }, 9.0f, [] { return false; }, [this, i] { shape (i); },
                                     "A shape to start the lane from. Click again for another of the same kind. On the lanes other than TIME the last key puts the lane back.");

    card ({ 20, 410, 252, 130 }, "GRID AND TIGHTEN");
    dial (pGrid, "Grid", { 26, 428, 80, 106 }); dial (pTighten, "Tighten", { 106, 428, 80, 106 }); dial (pTone, "Tone", { 186, 428, 80, 106 });
    card ({ 280, 410, 300, 130 }, "PITCH AND FILTER");
    dial (pPitch, "Pitch", { 284, 428, 72, 106 }); dial (pPitchAmt, "Range", { 356, 428, 72, 106 }); dial (pFilter, "Filter", { 428, 428, 72, 106 });
    {
        auto* k = key ({}, { 504, 434, 68, 40 }, 8.5f, [] { return false; }, {}, typed.paramHelp (pSet) + " Click to choose.");
        k->onClick = [this] { sk::slate::pickChoice (typed, pSet, popCycles); };
        popCycles.push_back ({ k, pSet }); markChoice (k, pSet);
    }
    key ("PURGE", { 504, 486, 68, 40 }, 9.5f, [this] { return purgeTicks > 0; }, [this] { typed.setParamFromUi (pPurge, 1.0f); purgeTicks = 8; }, typed.paramHelp (pPurge));
    card ({ 588, 410, 292, 130 }, "BACKWARDS AND WOW");
    dial (pReverse, "Reverse", { 592, 428, 70, 106 });
    dial (pGrain, "Grain", { 664, 428, 70, 106 })->greyOn = [this] { return par (pReverse) <= 0.0f; };
    dial (pWobble, "Wobble", { 736, 428, 70, 106 });
    dial (pWobRate, "Rate", { 808, 428, 70, 106 })->greyOn = [this] { return par (pWobble) <= 0.0f; };
}

//==============================================================================
// EXTRAS
void PrismConsole::buildExtras()
{
    const juce::Rectangle<int> G (30, 72, 840, 282);
    panel ({ 20, 64, 860, 298 });
    glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { paintGround (g, pad); });

    auto drawn = [this] { return ! terrain(); };
    choiceCell (cellRect (G, false, 0, 4), "TIMES FROM", pSource);
    valueCell (cellRect (G, false, 1, 4), "GRAVITY", pGravity, drawn);
    valueCell (cellRect (G, false, 2, 4), "BOUNCE", pBounce, drawn);
    valueCell (cellRect (G, false, 3, 4), "STONE SIZE", pSize);
    valueCell (cellRect (G, true, 0, 4), "HARDNESS", pHard);
    toggleCell (cellRect (G, true, 1, 4), "WALLS", pWalls);
    toggleCell (cellRect (G, true, 2, 4), "SKIP THE FALL", pSkip);
    valueCell (cellRect (G, true, 3, 4), "LAUNCH", pLaunch, drawn);

    {
        auto h = std::make_unique<Pad>(); auto* pd = h.get();
        pd->setMouseCursor (juce::MouseCursor::CrosshairCursor);
        pd->setTooltip ("Terrain: draw the ground, drag the stone, drag the arrow to throw it; every landing is an echo. Cast: drop or choose a recording and its hits become the echoes.");
        pd->down = [this, pd] (const juce::MouseEvent& e) { groundDown (e.position, pd->getLocalBounds().toFloat()); };
        pd->drag = [this, pd] (const juce::MouseEvent& e) { groundDrag (e.position, pd->getLocalBounds().toFloat()); groundMove (e.position, pd->getLocalBounds().toFloat()); };
        pd->up = [this] (const juce::MouseEvent&) { release(); };
        pd->move = [this, pd] (const juce::MouseEvent& e) { groundMove (e.position, pd->getLocalBounds().toFloat()); };
        pd->leave = [this] { groundHover = { -1.0f, -1.0f }; hoverText = {}; };
        pd->setBounds (padRect (G)); addAndMakeVisible (*pd); reg (*pd); pads.push_back (std::move (h));
    }

    panel ({ 20, 368, 860, 36 }, true);
    for (int i = 0; i < 2; ++i)
        key (i == 0 ? "TERRAIN" : "CAST", { 28 + i * 80, 374, 76, 24 }, 10.0f, [this, i] { return ground == i; },
             [this, i] { ground = i; typed.state->state.setProperty ("prismGround", i, nullptr); hoverText = {}; if (i == gTerrain) set (pSource, 1.0f); },
             i == 0 ? "The ground and the stone: every landing is an echo. Choosing it makes the stone set the times."
                    : "Take the rhythm of a recording, of the input or of your taps.");
    for (int i = 0; i < 7; ++i)
        groundKeys[(size_t) i] = key ({}, { 196 + i * 98, 374, 94, 24 }, 9.0f,
                                      [this, i] { return ground == gCast && ((i == 1 && haveView && view.castState != Dsp::castIdle) || (i == 2 && ! taps.isEmpty())); },
                                      [this, i] { groundKey (i); }, "A ground to start from, or (in Cast) where the rhythm comes from.");
    for (int i = 5; i < 7; ++i) groundKeys[(size_t) i]->enabledIf = [this] { return ground == gTerrain; };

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
    dial (pSpread, "Spread", { 636, 428, 80, 106 }); dial (pRotate, "Rotate", { 716, 428, 80, 106 }); dial (pDistance, "Radius", { 796, 428, 80, 106 });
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

    card ({ 20, 412, 268, 128 }, "HITS");
    for (int i = 0; i < 2; ++i)
        markChoice (key (i == 0 ? "EVERY SOUND" : "ON HITS", { 28, 440 + i * 34, 92, 28 }, 8.5f,
                         [this, i] { return juce::roundToInt (par (pTrigger)) == i; }, [this, i] { set (pTrigger, (float) i); }, typed.paramHelp (pTrigger)), pTrigger);
    dial (pSens, "Sensitivity", { 124, 430, 80, 104 });
    dial (pHitLen, "Hit Length", { 204, 430, 80, 104 })->greyOn = [this] { return par (pTrigger) < 0.5f; };

    card ({ 296, 412, 190, 128 }, "NO TWO THE SAME");
    dial (pHuman, "Humanise", { 300, 430, 76, 104 });
    toggleKey (pFreeze, "HOLD ONE", { 380, 432, 98, 28 }, 9.0f);
    key ("RE-ROLL", { 380, 466, 98, 28 }, 9.5f, [] { return false; }, [this] { typed.reroll(); }, "Another seed: other small changes, other shards.");
    {
        const int lock = typed.lockParam();
        auto* k = key ("LOCK SEED", { 380, 500, 98, 28 }, 9.0f, [this, lock] { return typed.getParam (lock) > 0.5f; },
                       [this, lock] { flip (typed.info (lock).id); }, typed.paramHelp (lock));
        juce::ignoreUnused (k);
    }

    card ({ 494, 412, 386, 128 }, "DUCK AND LEVEL");
    auto noDuck = [this] { return par (pDuck) <= 0.0f; };
    dial (pDuck, "Duck", { 498, 430, 76, 104 });
    dial (pDuckAtk, "Attack", { 574, 430, 76, 104 })->greyOn = noDuck;
    dial (pDuckRel, "Release", { 650, 430, 76, 104 })->greyOn = noDuck;
    dial (pEcho, "Echoes", { 726, 430, 76, 104 });
    dial (pCeiling, "Ceiling", { 802, 430, 76, 104 });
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

void PrismConsole::refreshPattern()
{
    for (int i = 0; i < kNumParams; ++i) now[(size_t) i] = par (i);
    auto flat = now; flat[pHuman] = 0.0f;
    const double bpm = haveView ? view.bpm : 120.0; const auto seed = haveView ? view.seed : typed.currentSeed();
    makePattern (flat.data(), bpm, seed, 0, pat, flight);
    for (size_t k = 0; k < flying.size(); ++k)
    {
        auto& f = flying[k]; f.ok = false; f.age = -1.0f;
        if (! haveView || view.hit[k].age < 0.0f) continue;
        f.age = view.hit[k].age; makePattern (now.data(), bpm, seed, now[pHuman] > 0.0f ? view.hit[k].variation : 0u, f.p, f.f); f.ok = true;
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

    static const char* const times[6] = { "EVEN", "BOUNCE", "ACCEL", "SCATTER", "SWARM", "RICOCHET" };
    static const char* const curves[6] = { "FLAT", "RISE", "FALL", "ARCH", "DICE", "RESET" };
    static const char* const places[6] = { "FAN", "CIRCLE", "PING PONG", "FLY AWAY", "DICE", "RESET" };
    for (int i = 0; i < 6; ++i)
    {
        const juce::String t = lane == lTime ? times[i] : lane == lPlace ? places[i] : curves[i];
        if (shapeKeys[(size_t) i]->text != t) { shapeKeys[(size_t) i]->text = t; shapeKeys[(size_t) i]->repaint(); }
    }
    static const char* const grounds[7] = { "FLAT", "SLOPE", "STEPS", "PIT", "HILLS", "CANYON", "RUBBLE" };
    static const char* const casts[7] = { "LOAD FILE", "ARM INPUT", "TAP IT", "MORE HITS", "FEWER HITS", "", "" };
    for (int i = 0; i < 7; ++i)
    {
        const juce::String t = ground == gTerrain ? grounds[i] : casts[i];
        if (groundKeys[(size_t) i]->text != t) { groundKeys[(size_t) i]->text = t; groundKeys[(size_t) i]->repaint(); }
    }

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
    m.strip = a.removeFromTop (74.0f); a.removeFromTop (4.0f);
    m.foot = a.removeFromBottom (15.0f);
    if (lane == lPlace) { m.radar = a.removeFromLeft (a.getHeight()); a.removeFromLeft (10.0f); }
    m.lane = a;
    return m;
}
float PrismConsole::timeX (const MainGeom& m, double t) const { return m.strip.getX() + 10.0f + (float) (t / juce::jmax (0.03, secs)) * (m.strip.getWidth() - 20.0f); }
juce::Rectangle<float> PrismConsole::overKey (const MainGeom& m, int i) const { return juce::Rectangle<float> (182.0f, 24.0f).withCentre ({ m.lane.getCentreX() + (i == 0 ? -96.0f : 96.0f), m.lane.getCentreY() + 14.0f }); }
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
    const int n = juce::roundToInt (now[pCount]);
    double longest = 0.0; for (auto& e : pat.e) if (e.on) longest = juce::jmax (longest, e.t);
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> " + juce::String (n) + (n == 1 ? " ECHO . " : " ECHOES . ") + names[lane], m.title, juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    const juce::String right = now[pHold] > 0.5f ? juce::String ("FROZEN")
                             : juce::String (terrain() ? "THE STONE . " : "DRAWN . ") + juce::String (juce::roundToInt (longest * 1000.0)) + " MS" + (now[pFeedback] > 0.0f ? " . FEEDBACK " + juce::String (juce::roundToInt (now[pFeedback])) + " %" : juce::String());
    g.drawText (right, m.title, juce::Justification::centredRight, false);
    paintStrip (g, m);
    paintLane (g, m);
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
        double a = 0.0, b = -1.0; for (auto& e : f.p.e) if (e.on) { if (e.t <= f.age) a = juce::jmax (a, e.t); else if (b < 0.0 || e.t < b) b = e.t; }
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
    const bool taken = laneTaken();
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (l, 4.0f);
    auto band = [&] (float a, float b) { return juce::Rectangle<float> (l.getX(), l.getY() + l.getHeight() * a, l.getWidth(), l.getHeight() * (b - a)); };
    auto col = [&] (const juce::Rectangle<float>& r, int i) { return juce::Rectangle<float> (r.getX() + cw * (float) i + 2.0f, r.getY() + 2.0f, cw - 4.0f, r.getHeight() - 4.0f); };
    const int hot = l.contains (hover) ? juce::jlimit (0, kEchoes - 1, (int) ((hover.x - l.getX()) / cw)) : -1;
    auto bar = [&] (juce::Rectangle<float> c, float u, int i, float zero = 0.0f)   // u and zero: 0 at the foot, 1 at the top
    {
        const float a = c.getBottom() - juce::jmax (u, zero) * c.getHeight(), b = c.getBottom() - juce::jmin (u, zero) * c.getHeight(), dim = (i >= count || taken) ? 0.26f : 1.0f, lit = haveView ? view.land[i] : 0.0f;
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
    if (taken)
    {
        g.setColour (juce::Colour (0xff0a0e12).withAlpha (0.75f)); g.fillRoundedRectangle (l, 4.0f);
        g.setColour (kText); g.setFont (mono (10.0f)); g.drawFittedText ("THE FALLING STONE SETS TIME, LEVEL AND PLACE NOW (EXTRAS). PITCH AND FILTER ARE STILL YOURS.", l.withHeight (l.getHeight() * 0.48f).reduced (10.0f, 0.0f).toNearestInt(), juce::Justification::centred, 2, 0.85f);
        glassKey (g, overKey (m, 0), "DRAW MY OWN TIMES", overKey (m, 0).contains (hover));
        glassKey (g, overKey (m, 1), "COPY THE STONE'S HERE", overKey (m, 1).contains (hover));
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
    if (laneTaken() && m.lane.contains (p)) { if (overKey (m, 0).contains (p)) set (pSource, 0.0f); else if (overKey (m, 1).contains (p)) bakeTerrain(); return; }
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
    const auto m = mainGeom (pad);
    if (! laneTaken() && m.lane.contains (p)) hoverText = describe (juce::jlimit (0, kEchoes - 1, (int) ((p.x - m.lane.getX()) / (m.lane.getWidth() / kEchoes))));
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
    if (laneTaken() || ! m.lane.contains (p)) return;
    const int i = juce::jlimit (0, kEchoes - 1, (int) ((p.x - m.lane.getX()) / (m.lane.getWidth() / kEchoes))), q = part (m, p);
    const int base[kLanes] = { pTime0, pLevel0, pSemi0, q == 0 ? (int) pCut0 : q == 1 ? (int) pRes0 : -1, q == 0 ? (int) pAz0 : (int) pDist0 };
    if (base[lane] >= 0) set (base[lane] + i, typed.info (base[lane] + i).def);
}

void PrismConsole::shape (int i)
{
    if (laneTaken()) { say ("THE STONE SETS THIS LANE: DRAW YOUR OWN TIMES FIRST"); return; }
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
    return { c.getX() + (float) (x / kWorldW) * c.getWidth(), c.getBottom() - 16.0f - (float) (y / (kSkyH * 1.04)) * (c.getHeight() - 34.0f) };
}
// The stone is drawn where the sound is: a moment of the sound becomes a moment of the flight through the echoes on either side of it.
double PrismConsole::flightTime (double age, const Pattern& q, const Flight& f) const
{
    double a0 = 0.0, f0 = q.fallSkipped;
    for (int i = 0; i < kEchoes; ++i)
    {
        if (! q.e[i].on) continue;
        if (age < q.e[i].t) return f0 + (q.fly[i] - f0) * (q.e[i].t > a0 ? (age - a0) / (q.e[i].t - a0) : 1.0);
        a0 = q.e[i].t; f0 = q.fly[i];
    }
    return f0 + (age - a0) + (f.end < f0 ? 1.0 : 0.0);
}

void PrismConsole::paintGround (juce::Graphics& g, juce::Rectangle<float> pad)
{
    if (ground == gCast) paintCast (g, pad); else paintTerrain (g, pad);
}

void PrismConsole::paintTerrain (juce::Graphics& g, juce::Rectangle<float> pad)
{
    const auto c = pad;
    const int s = juce::roundToInt (now[pSurface]); const auto k = surfaceColour (s); const float size = now[pSize] * 0.01f, alive = terrain() ? 1.0f : 0.45f;
    // the ground
    juce::Path top, body;
    for (int i = 0; i < kGround; ++i)
    {
        const auto p = world (pad, groundX (i), kGroundH * now[(size_t) (pGround0 + i)] * 0.01);
        if (i == 0) top.startNewSubPath (p.withX (c.getX())); top.lineTo (p); if (i == kGround - 1) top.lineTo (p.withX (c.getRight()));
    }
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
        for (double t = from; t < to; t += 0.012) { double x = 0, y = 0; flight.at (t, x, y); const auto q = world (pad, x, y); if (! on) p.startNewSubPath (q); else p.lineTo (q); on = true; }
        if (on) { juce::Path d; const float dash[2] = { 3.0f, 4.0f }; juce::PathStrokeType (w).createDashedStroke (d, p, dash, 2); g.setColour (col); g.fillPath (d); }
    };
    const int first = now[pSkip] > 0.5f ? 1 : 0;
    if (terrain())
    {
        const double heardTo = flight.hits > 0 ? flight.hit[flight.hits - 1].t : flight.end;
        if (pat.fallSkipped > 0.0) way (0.0, pat.fallSkipped, kTextDim.withAlpha (0.45f), 1.2f);
        way (pat.fallSkipped, heardTo, kLit.withAlpha (0.55f), 1.4f);
        double vmax = 0.01; for (int i = 0; i < flight.hits; ++i) vmax = juce::jmax (vmax, flight.hit[i].v);
        for (int i = flight.hits; --i >= 0;)
        {
            const auto& h = flight.hit[i]; const auto p = world (pad, h.x, h.y); const int e = i - first; const float q = 2.0f + 6.0f * (float) (h.v / vmax);
            if (e < 0) { g.setColour (kWarm); g.drawEllipse (p.x - q - 2, p.y - q - 2, 2 * q + 4, 2 * q + 4, 1.5f); continue; }   // the sound itself
            const float lit = haveView && e < kEchoes ? view.land[e] : 0.0f; const bool heard = e < juce::roundToInt (now[pCount]);
            if (lit > 0.03f) { const float z = q + 16.0f * (1.0f - lit); g.setColour (kText.withAlpha (lit)); g.drawEllipse (p.x - z, p.y - z * 0.5f, 2 * z, z, 1.4f); }
            g.setColour (echoCol (juce::jmin (e, kEchoes - 1)).withAlpha (heard ? 0.95f : 0.25f)); g.fillEllipse (p.x - q * 0.5f, p.y - q * 0.5f, q, q);
        }
    }
    // the stone in your hand, and the arrow of the throw
    const float sr = 5.0f + 8.0f * size; const auto hand = world (pad, now[pStartX] * 0.01 * kWorldW, now[pStartY] * 0.01 * kSkyH);
    const float an = now[pAngle] * 0.0174533f; const auto tip = hand + juce::Point<float> (std::cos (an), -std::sin (an)) * (16.0f + 7.0f * now[pLaunch]);
    { juce::Path a; a.addArrow ({ hand, tip }, 1.6f, 8.0f, 9.0f); g.setColour (kWarm.withAlpha (grab == gArrow || tip.getDistanceFrom (groundHover) < 12.0f ? 1.0f : 0.8f)); g.fillPath (a); }
    stone (g, hand, sr, hand.getDistanceFrom (groundHover) < sr + 5.0f || grab == gStone ? 0.6f : 0.0f, 0.4f, kLit);
    // the stones that are falling now, and their debris
    if (terrain())
    {
        for (auto& f : flying)
        {
            if (! f.ok || f.f.legs == 0) continue;
            const double t = flightTime (f.age, f.p, f.f), end = f.f.hits > 0 ? f.f.hit[f.f.hits - 1].t : 0.0; if (t > end + 0.4) continue;
            double x = 0, y = 0; f.f.at (t, x, y); const float fade = (float) juce::jlimit (0.0, 1.0, 1.0 - (t - end) / 0.4);
            for (int q = 4; q >= 1; --q) { double tx = 0, ty = 0; f.f.at (juce::jmax (0.0, t - 0.014 * q), tx, ty); const auto p = world (pad, tx, ty); const float z = sr * (0.75f - 0.12f * (float) q); g.setColour (kLit.withAlpha (0.16f * fade)); g.fillEllipse (p.x - z, p.y - z, 2 * z, 2 * z); }
            if (fade > 0.3f) stone (g, world (pad, x, y), sr * 0.8f, 0.5f * fade, (float) (x * 4.0), kLit);
        }
        if (haveView) for (auto& q : view.shard) if (q.echo >= 0 && q.echo + first < flight.hits)
        {
            const auto& h = flight.hit[q.echo + first]; const float u = q.age / 0.5f; if (u > 1.0f) continue;
            const float side = std::sin (q.az * 7.0f + (float) q.echo * 1.3f), up = 0.5f + 0.5f * std::cos (q.az * 11.0f);
            const auto p = world (pad, h.x, h.y) + juce::Point<float> (side * 60.0f * u, -(36.0f + 40.0f * up) * u * (1.0f - u) * 1.8f); const float z = 1.4f + 2.0f * q.level;
            g.setColour (echoCol (q.echo).withAlpha (1.0f - u)); juce::Path t; t.addTriangle (p.x - z, p.y + z, p.x + z, p.y + z * 0.4f, p.x, p.y - z * 1.2f); g.fillPath (t);
        }
    }
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> THE GROUND . " + juce::String (terrain() ? juce::String (juce::jmax (0, flight.hits - first)) + " LANDINGS" : juce::String ("NOT IN USE: TIMES ARE DRAWN")), c.withHeight (20.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft, false);
    juce::String t = msgTicks > 0 ? msg : hoverText;
    if (t.isEmpty()) t = ! terrain() ? juce::String ("DRAW HERE OR SET TIMES FROM TO TERRAIN") : pat.e[0].on ? juce::String ("DRAW THE GROUND. DRAG THE STONE, AND THE ARROW TO THROW IT") : juce::String ("THIS THROW NEVER LANDS TWICE: MORE BOUNCE, MORE HEIGHT, OR WALLS");
    const auto foot = c.withTop (c.getBottom() - 15.0f);
    g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRect (foot);
    g.setColour (kText); g.setFont (mono (8.5f)); g.drawFittedText (t, foot.reduced (8.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

void PrismConsole::paintCast (juce::Graphics& g, juce::Rectangle<float> pad)
{
    auto r = pad.reduced (6.0f, 2.0f);
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> CAST . THE RHYTHM OF A RECORDING", r.removeFromTop (18.0f), juce::Justification::centredLeft, false);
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
    if (ground == gCast) { if (castPeaks.empty() && castHitList.empty()) openFile (true); return; }
    const auto hand = world (pad, now[pStartX] * 0.01 * kWorldW, now[pStartY] * 0.01 * kSkyH); const float an = now[pAngle] * 0.0174533f;
    const auto tip = hand + juce::Point<float> (std::cos (an), -std::sin (an)) * (16.0f + 7.0f * now[pLaunch]);
    if (! terrain()) set (pSource, 1.0f);                                        // drawing on the ground makes the stone the times
    grab = tip.getDistanceFrom (p) < 11.0f ? gArrow : hand.getDistanceFrom (p) < 15.0f ? gStone : gGround;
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
        set (pLaunch, (d.getDistanceFromOrigin() - 16.0f) / 7.0f); if (d.getDistanceFromOrigin() > 8.0f) set (pAngle, std::atan2 (-d.y, d.x) * 57.29578f);
    }
    last = p; refreshPattern();
}

void PrismConsole::groundMove (juce::Point<float> p, juce::Rectangle<float> pad)
{
    groundHover = p; hoverText = {};
    if (ground != gTerrain || ! terrain()) return;
    float best = 9.0f; const int first = now[pSkip] > 0.5f ? 1 : 0; int k = -1;
    for (int i = first; i < flight.hits; ++i) { const float d = world (pad, flight.hit[i].x, flight.hit[i].y).getDistanceFrom (p); if (d < best) { best = d; k = i - first; } }
    if (k >= 0 && k < kEchoes) hoverText = describe (k);
}

void PrismConsole::groundKey (int i)
{
    ++shapeSeed; const auto seed = (uint32_t) (typed.currentSeed() % 1000u) + shapeSeed * 13u;
    if (ground == gTerrain)
    {
        float g[kGround]; shapeGround (i, seed, g); for (int k = 0; k < kGround; ++k) set (pGround0 + k, g[k]);
        set (pSource, 1.0f); return;
    }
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
    castHitList = castHits (castL, castR, castRate, castSens); ground = gCast; typed.state->state.setProperty ("prismGround", ground, nullptr); applyCast();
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
