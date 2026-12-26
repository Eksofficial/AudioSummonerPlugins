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
    // one colour for each echo, round the spectrum
    const juce::Colour kEchoCols[kEchoes] = { juce::Colour (0xffff8f9e), juce::Colour (0xffffb26b), juce::Colour (0xffffe070), juce::Colour (0xff9be88a),
                                              juce::Colour (0xff76e0d0), juce::Colour (0xff8fc4ff), juce::Colour (0xffb0a2ff), juce::Colour (0xffe79cf0) };
    const char* const kLaneNames[PrismConsole::kLanes] = { "TIME", "LEVEL", "PITCH", "FILTER", "PLACE" };
}

int PrismConsole::laneFirst (int l) { static const int f[kLanes] = { pTime0, pLevel0, pPitch0, pFilter0, pPlace0 }; return f[l]; }
float PrismConsole::laneLo (int l) { return kParams[laneFirst (l)].lo; }
float PrismConsole::laneHi (int l) { return kParams[laneFirst (l)].hi; }
juce::Rectangle<float> PrismConsole::plotOf (juce::Rectangle<float> pad) { return pad.withTrimmedLeft (34.0f).withTrimmedRight (26.0f).withTrimmedTop (28.0f).withTrimmedBottom (24.0f); }
double PrismConsole::echoPosition (int i) const { return echoPos (i, echoes(), typed.getParam (pPattern) * 0.01, typed.getParam (pTime0 + i)); }
float PrismConsole::echoX (juce::Rectangle<float> plot, int i) const { return plot.getX() + plot.getWidth() * (float) echoPosition (i); }

//==============================================================================
// the mouse on the echoes: drag one to set its value in the lane shown; drag on across to draw the others; double-click puts it back
class PrismConsole::LaneHit : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit LaneHit (PrismConsole& o) : owner (o)
    {
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
        setTooltip ("The echoes, from the sound on the left to the end of the pattern. Drag one up or down to set it in the lane shown (the keys below choose the lane); drag across to draw them all; in TIME drag sideways. Double-click puts one back. Shift: fine, and pitch between semitones.");
    }
    void mouseMove (const juce::MouseEvent& e) override { owner.hover = pick (e.position.x); }
    void mouseExit (const juce::MouseEvent&) override { owner.hover = -1; }
    void mouseDown (const juce::MouseEvent& e) override { grabbed = pick (e.position.x); owner.hover = grabbed; if (grabbed >= 0) set (grabbed, e); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (grabbed < 0) return;
        if (owner.lane != lTime) grabbed = pick (e.position.x);            // draw across
        owner.hover = grabbed;
        set (grabbed, e);
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        for (int i = 0; i < kEchoes; ++i) if (touched[i] != nullptr) { touched[i]->endChangeGesture(); touched[i] = nullptr; }
        grabbed = -1;
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int i = pick (e.position.x);
        if (i >= 0) { const int k = laneFirst (owner.lane) + i; owner.typed.setParamFromUi (k, kParams[k].def); }
    }
private:
    int pick (float x) const
    {
        const auto plot = plotOf (getLocalBounds().toFloat());
        int best = -1; float bd = 1.0e9f;
        for (int i = 0; i < owner.echoes(); ++i) { const float d = std::abs (owner.echoX (plot, i) - x); if (d < bd) { bd = d; best = i; } }
        return best;
    }
    void set (int i, const juce::MouseEvent& e)
    {
        const auto plot = plotOf (getLocalBounds().toFloat());
        const int k = laneFirst (owner.lane) + i;
        float v;
        if (owner.lane == lTime)
        {
            const double pos = (e.position.x - plot.getX()) / juce::jmax (1.0f, plot.getWidth());
            const double base = echoPos (i, owner.echoes(), owner.typed.getParam (pPattern) * 0.01, 0.0);
            v = (float) ((pos - base) * owner.echoes() * 100.0);
        }
        else v = laneLo (owner.lane) + (laneHi (owner.lane) - laneLo (owner.lane)) * (plot.getBottom() - e.position.y) / juce::jmax (1.0f, plot.getHeight());
        v = juce::jlimit (laneLo (owner.lane), laneHi (owner.lane), v);
        if (owner.lane == lPitch && ! e.mods.isShiftDown()) v = std::round (v);
        if (auto* q = owner.paramOf (k))
        {
            if (touched[i] == nullptr) { q->beginChangeGesture(); touched[i] = q; }
            q->setValueNotifyingHost (q->convertTo0to1 (v));
        }
    }
    PrismConsole& owner;
    int grabbed = -1;
    juce::RangedAudioParameter* touched[kEchoes] = {};
};

// the mouse in the room: drag an echo's dot round the listener (its Place)
class PrismConsole::RoomHit : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit RoomHit (PrismConsole& o) : owner (o)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("Every echo in the room. Drag a dot round the listener to place it (Width scales the places); double-click puts it back.");
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        slot = pick (e.position);
        if (slot < 0) return;
        q = owner.paramOf (pPlace0 + slot);
        if (q != nullptr) { q->beginChangeGesture(); mouseDrag (e); }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (slot < 0 || q == nullptr) return;
        const auto c = getLocalBounds().toFloat().getCentre();
        const float width = juce::jmax (0.05f, owner.typed.getParam (pWidth) * 0.01f);
        const float a = std::atan2 (e.position.x - c.x, c.y - e.position.y) * 57.29578f;
        q->setValueNotifyingHost (q->convertTo0to1 (juce::jlimit (-180.0f, 180.0f, std::round (a / width))));
    }
    void mouseUp (const juce::MouseEvent&) override { if (q != nullptr) q->endChangeGesture(); q = nullptr; slot = -1; }
    void mouseDoubleClick (const juce::MouseEvent& e) override { const int i = pick (e.position); if (i >= 0) owner.typed.setParamFromUi (pPlace0 + i, kPlaceDef[i]); }
private:
    int pick (juce::Point<float> p) const
    {
        const auto r = getLocalBounds().toFloat();
        int best = -1; float bd = 20.0f;
        for (int i = 0; i < owner.echoes(); ++i) { const float d = p.getDistanceFrom (owner.roomPoint (r, i)); if (d < bd) { bd = d; best = i; } }
        return best;
    }
    PrismConsole& owner;
    juce::RangedAudioParameter* q = nullptr;
    int slot = -1;
};

//==============================================================================
PrismConsole::PrismConsole (PrismProcessor& p) : Console (p, "Prism", "Echo network", kW, kH), typed (p)
{
    footFaders (pMix, pOutput);

    //==========================================================================
    // MAIN
    {
        const juce::Rectangle<int> G (30, 72, 840, 282);
        panel ({ 20, 64, 860, 298 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawLanes (g, pad); });
        choiceCell (cellRect (G, false, 0), "ROUTING", pRouting);
        choiceCell (cellRect (G, false, 1), "DELAY MODE", pMode);
        actionCell (cellRect (G, false, 2), "TEMPO SYNC",
                    [this] { return typed.getParam (pSync) > 0.5f ? juce::String (kDivNames[juce::jlimit (0, 8, juce::roundToInt (typed.getParam (pDiv)))]) : juce::String ("OFF"); },
                    [this] { return typed.getParam (pSync) > 0.5f ? juce::String ("CLICK: OFF") : juce::String ("CLICK: ON"); },
                    [this] { return typed.getParam (pSync) > 0.5f; }, [this] { flip (typed.info (pSync).id); }, typed.paramHelp (pSync));
        valueCell (cellRect (G, true, 0), "ECHOES", pEchoes);
        valueCell (cellRect (G, true, 1), "PATTERN", pPattern);
        valueCell (cellRect (G, true, 2), "FEEDBACK", pFeedback);
        auto h = std::make_unique<LaneHit> (*this);
        h->setBounds (padRect (G)); addAndMakeVisible (*h); reg (*h);
        hits.push_back (std::move (h));
    }
    panel ({ 20, 368, 860, 36 }, true);
    for (int i = 0; i < kLanes; ++i)
        key (kLaneNames[i], { 28 + i * 80, 374, 76, 24 }, 10.0f, [this, i] { return lane == i; }, [this, i] { lane = i; repaint(); },
             "Show the " + juce::String (kLaneNames[i]).toLowerCase() + " of every echo on the glass, to drag.");
    label ("SHAPE THE LANE", { 440.0f, 374.0f, 104.0f, 24.0f }, false, juce::Justification::centredRight);
    {
        static const char* const names[5] = { "RESET", "RISE", "FALL", "ZIGZAG", "DICE" };
        static const char* const tips[5] = { "Put the lane shown back to where it started.", "The lane rises from the first echo to the last.", "The lane falls from the first echo to the last.",
                                             "The lane goes to and fro, echo by echo.", "A new random lane each click." };
        for (int i = 0; i < 5; ++i) key (names[i], { 552 + i * 64, 374, 60, 24 }, 9.5f, [] { return false; }, [this, i] { shape (i); }, tips[i]);
    }

    card ({ 20, 410, 280, 130 }, "THE DELAY");
    {
        auto* d = dial (pTime, "Time", { 28, 428, 88, 106 });
        d->altIndex = pDiv; d->altLabel = "Note"; d->altOn = [this] { return typed.getParam (pSync) > 0.5f; };
        dial (pReverse, "Reverse", { 116, 428, 88, 106 });
        auto* iv = dial (pInterval, "Interval", { 204, 428, 88, 106 });
        iv->enabledIf = [this] { return typed.getParam (pMode) > 1.5f; };              // only Shimmer and De-Shimmer use it
    }
    card ({ 308, 410, 336, 130 }, "COLOUR (IN THE LOOP)");
    for (int i = 0; i < kColours; ++i)
        markChoice (key (juce::String (kColourNames[i]).toUpperCase(), { 316 + (i % 3) * 72, 430 + (i / 3) * 27, 69, 24 }, 8.5f,
                         [this, i] { return juce::roundToInt (typed.getParam (pColour)) == i; }, [this, i] { typed.setParamFromUi (pColour, (float) i); }, typed.paramHelp (pColour)), pColour);
    dial (pDepth, "Depth", { 540, 428, 96, 106 });
    card ({ 652, 410, 228, 130 }, "MOVEMENT");
    dial (pWidth, "Width", { 658, 426, 72, 82 }); dial (pWobble, "Wobble", { 730, 426, 72, 82 }); dial (pDuck, "Duck", { 802, 426, 72, 82 });
    toggleKey (pFreeze, "FREEZE", { 660, 510, 104, 24 }, 10.0f);
    key ("PURGE", { 768, 510, 104, 24 }, 10.0f, [this] { return purgeTicks > 0; }, [this] { typed.setParamFromUi (pPurge, 1.0f); purgeTicks = 8; }, typed.paramHelp (pPurge));

    //==========================================================================
    // EXTRAS
    beginPage (1);
    {
        const juce::Rectangle<int> G (30, 72, 840, 282);
        panel ({ 20, 64, 860, 298 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawRoom (g, pad); });
        choiceCell (cellRect (G, false, 0), "ECHO PATH", pPath);
        valueCell (cellRect (G, false, 1), "STEP", pStep);
        valueCell (cellRect (G, false, 2), "RADIUS", pDistance);
        valueCell (cellRect (G, true, 0), "REAR LEVEL", pRearLvl);
        valueCell (cellRect (G, true, 1), "DISTANCE", pGDist);
        valueCell (cellRect (G, true, 2), "GRAIN", pGrain);
        auto h = std::make_unique<RoomHit> (*this);
        h->setBounds (padRect (G)); addAndMakeVisible (*h); reg (*h);
        hits.push_back (std::move (h));
    }
    card ({ 20, 370, 280, 170 }, "TIMING");
    dial (pHumanize, "Humanize", { 28, 394, 88, 106 }); dial (pGlide, "Glide", { 116, 394, 88, 106 }); dial (pWobRate, "Wobble Rate", { 204, 394, 88, 106 });
    card ({ 308, 370, 300, 170 }, "DUCK");
    dial (pDuckAtk, "Attack", { 316, 394, 92, 86 }); dial (pDuckRel, "Release", { 412, 394, 92, 86 }); dial (pDuckSens, "Sensitivity", { 508, 394, 92, 86 });
    label ("LISTENS TO", { 316.0f, 482.0f, 100.0f, 11.0f }, true);
    {
        static const char* const nm[4] = { "ALL", "LOWS", "MIDDLE", "HIGHS" };
        for (int i = 0; i < 4; ++i)
            markChoice (key (nm[i], { 316 + i * 72, 500, 68, 24 }, 9.5f, [this, i] { return juce::roundToInt (typed.getParam (pDuckKey)) == i; },
                             [this, i] { typed.setParamFromUi (pDuckKey, (float) i); }, typed.paramHelp (pDuckKey)), pDuckKey);
    }
    card ({ 616, 370, 264, 170 }, "FREEZE, TAIL, CEILING");
    dial (pFrzBars, "Freeze Bars", { 624, 394, 82, 100 }); dial (pFade, "Tail Fade", { 706, 394, 82, 100 }); dial (pCeiling, "Ceiling", { 788, 394, 82, 100 });
    choiceKeys (pTail, { "Ring Out", "Cut", "Fade" }, { 624, 500, 80, 24 }, 84, 0, 9.5f);

    beginPage (0);
    enable3D (PrismAssets::getNamedResource, "Prism");                  // the 3D look: the plates in Assets/ (tools/console3d)
}

void PrismConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    if (purgeTicks > 0 && --purgeTicks == 0) typed.setParamFromUi (pPurge, 0.0f);
}

//==============================================================================
void PrismConsole::shape (int kind)
{
    const int n = echoes(), first = laneFirst (lane);
    for (int i = 0; i < kEchoes; ++i)
    {
        const float u = n > 1 ? (float) juce::jmin (i, n - 1) / (float) (n - 1) : 1.0f;
        float v = kParams[first + i].def;
        if (kind != 0)
        {
            const float x = kind == 1 ? u : (kind == 2 ? 1.0f - u : (kind == 3 ? (float) (i & 1) : dice.nextFloat()));
            switch (lane)
            {
                case lTime:   v = std::round ((x - 0.5f) * (kind == 4 ? 80.0f : 60.0f)); break;
                case lLevel:  v = std::round (30.0f + 70.0f * x); break;
                case lPitch:
                {
                    static const float scale[8] = { 0, 3, 5, 7, 10, 12, 15, 19 };             // a minor pentatonic, so a dice roll is still a chord
                    v = kind == 4 ? scale[dice.nextInt (6)] : (kind == 3 ? 12.0f * x : std::round (12.0f * x));
                    break;
                }
                case lFilter: v = std::round (-60.0f * (1.0f - x)); break;
                default:      v = kind == 4 ? std::round (x * 360.0f - 180.0f) : (kind == 3 ? (x > 0.5f ? 70.0f : -70.0f) : std::round (-90.0f + 180.0f * x)); break;
            }
        }
        typed.setParamFromUi (first + i, v);
    }
    repaint();
}

void PrismConsole::drawLanes (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto plot = plotOf (r);
    const int n = echoes();
    const float lo = laneLo (lane), hi = laneHi (lane);
    auto yOf = [&] (float v) { return plot.getBottom() - plot.getHeight() * (v - lo) / (hi - lo); };
    const bool sync = typed.getParam (pSync) > 0.5f;
    const float ms = haveView ? view.loopMs : typed.getParam (pTime);

    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> " + juce::String (n) + (n == 1 ? " ECHO . " : " ECHOES . ") + kLaneNames[lane], r.withHeight (24.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    g.drawText ("THE PATTERN " + (sync ? juce::String (kDivNames[juce::jlimit (0, 8, juce::roundToInt (typed.getParam (pDiv)))]) + " . " : juce::String()) + juce::String (juce::roundToInt (ms)) + " MS . AGAIN " + juce::String (juce::roundToInt (typed.getParam (pFeedback))) + " %",
                r.withHeight (24.0f).reduced (12.0f, 0.0f), juce::Justification::centredRight, false);

    // the lane's scale
    const float zero = lo < 0.0f ? 0.0f : lo;
    g.setFont (mono (8.0f));
    for (int k = 0; k <= 2; ++k)
    {
        const float v = lo + (hi - lo) * (float) k * 0.5f, y = yOf (v);
        g.setColour (kTextDim.withAlpha (0.22f)); g.fillRect (plot.getX() - 4.0f, y, plot.getWidth() + 14.0f, 1.0f);
        if (lane != lTime)
        {
            juce::String t = juce::String (juce::roundToInt (v));
            if (lane == lPlace) t = k == 0 ? "BACK" : (k == 1 ? "FRONT" : "BACK");
            if (lane == lFilter) t = k == 0 ? "DARK" : (k == 1 ? "OPEN" : "THIN");
            g.setColour (kTextDim); g.drawText (t, juce::Rectangle<float> (r.getX() + 2.0f, y - 6.0f, 32.0f, 12.0f), juce::Justification::centredRight, false);
        }
    }
    // the sound, and the end of the pattern (it comes round again from there)
    g.setColour (kText.withAlpha (0.55f)); g.fillRect (plot.getX() - 1.0f, plot.getY(), 2.0f, plot.getHeight());
    g.setColour (kTextDim.withAlpha (0.6f));
    for (float y = plot.getY(); y < plot.getBottom(); y += 8.0f) g.fillRect (plot.getRight() + 9.0f, y, 1.0f, 4.0f);
    g.setFont (mono (8.0f));
    g.drawText ("SOUND", juce::Rectangle<float> (plot.getX() - 20.0f, plot.getBottom() + 5.0f, 44.0f, 11.0f), juce::Justification::centred, false);

    // the echoes
    const bool serial = typed.getParam (pRouting) > 1.5f;
    juce::Path link; link.startNewSubPath (plot.getX(), yOf (zero));
    for (int i = 0; i < n; ++i)
    {
        const float x = echoX (plot, i), v = typed.getParam (laneFirst (lane) + i);
        const float live = haveView ? juce::jlimit (0.0f, 1.0f, view.echoLevel[(size_t) i] * 3.0f) : 0.0f;
        const auto col = kEchoCols[i];
        const float w = juce::jlimit (7.0f, 18.0f, plot.getWidth() / (float) n * 0.3f);
        float top;
        if (lane == lTime)
        {
            top = plot.getBottom() - plot.getHeight() * (0.15f + 0.75f * typed.getParam (pLevel0 + i) * 0.01f);
            g.setColour (col.withAlpha (0.55f + 0.45f * live)); g.fillRect (x - 1.5f, top, 3.0f, plot.getBottom() - top);
        }
        else
        {
            top = yOf (v);
            const float a = juce::jmin (top, yOf (zero)), b = juce::jmax (top, yOf (zero));
            g.setColour (col.withAlpha (0.20f + 0.35f * live)); g.fillRect (x - w * 0.5f, a, w, juce::jmax (1.0f, b - a));
            g.setColour (col.withAlpha (0.9f)); g.fillRect (x - w * 0.5f, top - 1.0f, w, 2.0f);
        }
        link.lineTo (x, top);
        if (live > 0.02f) sk::slate::halo (g, { x, top }, 8.0f + 10.0f * live, col, 0.55f * live);
        g.setColour (col); g.fillEllipse (x - 4.0f, top - 4.0f, 8.0f, 8.0f);
        g.setColour (i == hover ? kText : kTextDim); g.setFont (mono (8.5f));
        g.drawText (juce::String (i + 1), juce::Rectangle<float> (x - 10.0f, plot.getBottom() + 5.0f, 20.0f, 11.0f), juce::Justification::centred, false);
        if (i == hover)
        {
            juce::String t = skc::formatValue (typed.info (laneFirst (lane) + i), v).toUpperCase();
            if (lane == lTime) t = juce::String (juce::roundToInt ((float) echoPosition (i) * ms)) + " MS";
            g.setColour (kText); g.setFont (mono (9.5f));
            g.drawText (t, juce::Rectangle<float> (juce::jlimit (plot.getX(), plot.getRight() - 70.0f, x - 35.0f), juce::jmax (r.getY() + 24.0f, top - 18.0f), 70.0f, 12.0f), juce::Justification::centred, false);
        }
    }
    if (serial) { g.setColour (kText.withAlpha (0.35f)); g.strokePath (link, juce::PathStrokeType (1.0f)); }   // Cascade and Adrift: each feeds the next
}

juce::Point<float> PrismConsole::roomPoint (juce::Rectangle<float> r, int i) const
{
    const auto c = r.getCentre();
    const float R = juce::jmin (r.getWidth() * 0.4f, r.getHeight() * 0.38f);
    // as it sounds now (the Echo Path turns it), or as placed while the engine is not running
    const float a = (haveView ? view.echoAngle[(size_t) i] : typed.getParam (pPlace0 + i) * typed.getParam (pWidth) * 0.01f) * 0.0174533f;
    const float d = R * (0.25f + 0.75f * typed.getParam (pDistance) * 0.01f) * (1.0f - 0.055f * (float) (i % 3));   // three rings, so dots at one angle stay apart
    return { c.x + d * std::sin (a), c.y - d * std::cos (a) };
}

void PrismConsole::drawRoom (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto c = r.getCentre();
    const float R = juce::jmin (r.getWidth() * 0.4f, r.getHeight() * 0.38f);
    const int slots = haveView && view.slots >= 6 ? view.slots : (haveView && view.slots == 2 && ! typed.getBinaural() ? 2 : 8);
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> THE ROOM . " + juce::String (slots >= 8 ? "7.1" : slots >= 6 ? "5.1" : "STEREO"), r.withHeight (24.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    g.drawText ("DRAG A DOT TO PLACE ITS ECHO", r.withTrimmedTop (r.getHeight() - 20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    for (float f : { 0.5f, 1.0f }) { g.setColour (kTextDim.withAlpha (0.22f)); g.drawEllipse (c.x - R * f, c.y - R * f, R * 2.0f * f, R * 2.0f * f, 1.0f); }
    static constexpr float a2[2] = { -30, 30 }, a6[5] = { -30, 30, 0, -110, 110 }, a8[7] = { -30, 30, 0, -90, 90, -150, 150 };
    const int count = slots >= 8 ? 7 : (slots >= 6 ? 5 : 2);
    for (int k = 0; k < count; ++k)
    {
        const float a = (count == 7 ? a8[k] : (count == 5 ? a6[k] : a2[k])) * 0.0174533f;
        const juce::Point<float> s (c.x + R * 1.14f * std::sin (a), c.y - R * 1.14f * std::cos (a));
        g.setColour (kTextDim.withAlpha (0.8f)); g.drawRect (juce::Rectangle<float> (10.0f, 10.0f).withCentre (s), 1.2f);
    }
    g.setColour (kText.withAlpha (0.8f)); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
    for (int i = 0; i < echoes(); ++i)
    {
        const auto p = roomPoint (r, i);
        const float live = haveView ? juce::jlimit (0.0f, 1.0f, view.echoLevel[(size_t) i] * 3.0f) : 0.0f;
        if (live > 0.02f) sk::slate::halo (g, p, 10.0f + 12.0f * live, kEchoCols[i], 0.6f * live);
        g.setColour (kEchoCols[i]); g.fillEllipse (p.x - 8.0f, p.y - 8.0f, 16.0f, 16.0f);
        g.setColour (juce::Colour (0xff101418)); g.setFont (mono (9.0f));
        g.drawText (juce::String (i + 1), juce::Rectangle<float> (16.0f, 16.0f).withCentre (p), juce::Justification::centred, false);
    }
}
