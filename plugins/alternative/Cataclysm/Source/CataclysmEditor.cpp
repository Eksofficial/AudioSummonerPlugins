#include "CataclysmEditor.h"
#include <algorithm>
#include <cmath>

using namespace cat;

namespace
{
    void cataclysmPalette()
    {
        // accent, text, dim, ground: embers on soot
        skc::grimoireAccent() = { juce::Colour (0xffe8742a), juce::Colour (0xfff4e2cf), juce::Colour (0xffae8a6c), juce::Colour (0xff120a06) };
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }

    juce::String noteName (float midi)
    {
        static const char* const names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int n = juce::roundToInt (midi);
        return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
    }

    using PV = std::function<float (int)>;

    class Caption : public juce::Component
    {
    public:
        explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::brass);
            g.setFont (captionFont());
            g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
        }
    private:
        juce::String text;
    };

    class GearButton : public juce::Button
    {
    public:
        GearButton() : juce::Button ("extras") {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (3.0f);
            const auto c = b.getCentre();
            const float r = b.getWidth() * 0.5f;
            g.setColour (down || over ? skc::text : skc::brass);
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
                g.drawLine (c.x + std::cos (a) * r * 0.7f, c.y + std::sin (a) * r * 0.7f, c.x + std::cos (a) * r, c.y + std::sin (a) * r, 2.2f);
            }
            g.drawEllipse (c.x - r * 0.68f, c.y - r * 0.68f, r * 1.36f, r * 1.36f, 1.4f);
            g.drawEllipse (c.x - r * 0.26f, c.y - r * 0.26f, r * 0.52f, r * 0.52f, 1.2f);
        }
    };

    // everything that is not on the window: the rarely used settings (two columns since 1.7.0: the old ones, and Make room / Trigger / Hit shape / Range)
    class ExtrasPanel : public juce::Component
    {
    public:
        explicit ExtrasPanel (CataclysmProcessor& p)
            : quant (p, pQuant, 4), key (p, pKey, 6), src (p, pFollowSrc, 2), range (p, pRange, 4), trigToggle (p, pTrigOn, "Trigger filter")
        {
            static const struct { int param; const char* label; } rs[] = {
                { pNote, "Fixed note" }, { pFold, "Fold to range" }, { pDetect, "Detect low-pass" }, { pConfidence, "Pitch strictness" },
                { pWindow, "Window" }, { pCurve, "Curve" }, { pHitSens, "Hit sensitivity" }, { pFiltFollow, "Filter follow" },
                { pTone, "Top cut" }, { pCavTime, "Cavern time" }, { pDryLows, "Dry lows cut" }, { pCeiling, "Ceiling" } };
            for (const auto& r : rs) { rows.push_back (std::make_unique<sk::ui::Row> (p, r.param, r.label)); addAndMakeVisible (*rows.back()); }
            static const struct { int param; const char* label; } rs2[] = {
                { pDuck, "Duck" }, { pDuckFreq, "Duck below" }, { pDuckRel, "Duck release" },
                { pTrigFreq, "Trigger band" }, { pTrigWidth, "Trigger width" }, { pTrigThr, "Trigger level" },
                { pHitAtk, "Hit attack" }, { pHitDec, "Hit decay" }, { pHitSus, "Hit sustain" } };
            for (const auto& r : rs2) { rows2.push_back (std::make_unique<sk::ui::Row> (p, r.param, r.label)); addAndMakeVisible (*rows2.back()); }
            for (juce::Component* c : { (juce::Component*) &quant, (juce::Component*) &key, (juce::Component*) &src, (juce::Component*) &range, (juce::Component*) &trigToggle }) addAndMakeVisible (c);
            setSize (840, 12 + (int) rows.size() * 28 + 3 * 70 + 10);
        }
        void resized() override
        {
            const int colW = (getWidth() - 30) / 2;
            int y = 10;
            for (auto& r : rows) { r->setBounds (10, y, colW, 26); y += 28; }
            y += 22;
            for (juce::Component* c : { (juce::Component*) &quant, (juce::Component*) &key, (juce::Component*) &src }) { c->setBounds (10, y, colW, 44); y += 70; }
            const int x2 = 20 + colW;
            y2 = 10; secY[0] = y2; y2 += 22;
            for (int i = 0; i < 3; ++i) { rows2[(size_t) i]->setBounds (x2, y2, colW, 26); y2 += 28; }
            y2 += 8; secY[1] = y2; y2 += 22;
            trigToggle.setBounds (x2, y2, colW, 26); y2 += 28;
            for (int i = 3; i < 6; ++i) { rows2[(size_t) i]->setBounds (x2, y2, colW, 26); y2 += 28; }
            y2 += 8; secY[2] = y2; y2 += 22;
            for (int i = 6; i < 9; ++i) { rows2[(size_t) i]->setBounds (x2, y2, colW, 26); y2 += 28; }
            y2 += 8; secY[3] = y2; y2 += 22;
            range.setBounds (x2, y2, colW, 44);
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::bg);
            g.setColour (skc::brass);
            g.setFont (captionFont());
            const int colW = (getWidth() - 30) / 2, x2 = 20 + colW;
            const int y0 = 10 + (int) rows.size() * 28 + 4;
            const char* names[3] = { "QUANTIZE", "KEY", "FOLLOW SOURCE" };
            for (int i = 0; i < 3; ++i) g.drawText (names[i], 10, y0 + i * 70, colW, 16, juce::Justification::centredLeft, false);
            const char* names2[4] = { "MAKE ROOM (DUCK THE DRY LOWS)", "TRIGGER", "HIT SHAPE", "RANGE (WHAT THE INPUT IS READ THROUGH)" };
            for (int i = 0; i < 4; ++i) g.drawText (names2[i], x2, secY[i], colW, 16, juce::Justification::centredLeft, false);
        }

    private:
        std::vector<std::unique_ptr<sk::ui::Row>> rows, rows2;
        sk::ui::ChoiceGrid quant, key, src, range;
        sk::ui::ToggleRow trigToggle;
        int secY[4] = {}, y2 = 0;
    };

    // two small bars: how hard each subharmonic band is working (1.7.0)
    class ActMeters : public juce::Component, private juce::Timer
    {
    public:
        explicit ActMeters (CataclysmMap& m) : map (m) { setInterceptsMouseClicks (false, false); startTimerHz (20); }
        ~ActMeters() override { stopTimer(); }
        void paint (juce::Graphics& g) override
        {
            const float a[2] = { sm[0], sm[1] };
            const char* lab[2] = { "LOW", "MID" };
            g.setFont (captionFont());
            for (int i = 0; i < 2; ++i)
            {
                const float x = (float) i * (float) getWidth() * 0.5f;
                g.setColour (skc::dim);
                g.drawText (lab[i], juce::Rectangle<float> (x, 0.0f, 30.0f, (float) getHeight()), juce::Justification::centredLeft, false);
                const juce::Rectangle<float> bar (x + 32.0f, (float) getHeight() * 0.5f - 3.0f, (float) getWidth() * 0.5f - 44.0f, 6.0f);
                g.setColour (skc::bg.brighter (0.15f)); g.fillRoundedRectangle (bar, 3.0f);
                g.setColour (skc::brass); g.fillRoundedRectangle (bar.withWidth (juce::jmax (0.0f, bar.getWidth() * a[i])), 3.0f);
            }
        }
    private:
        void timerCallback() override
        {
            const auto& v = map.currentView();
            const float t[2] = { map.hasView() ? v.actA : 0.0f, map.hasView() ? v.actB : 0.0f };
            for (int i = 0; i < 2; ++i) sm[i] += (t[i] - sm[i]) * 0.35f;
            repaint();
        }
        CataclysmMap& map;
        float sm[2] = { 0.0f, 0.0f };
    };

    //==========================================================================
    // small pictures for the cards
    void artBody (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const cat::Dsp::View* v)
    {
        const float bass = juce::jlimit (0.0f, 1.0f, pv (pBass) * 0.01f), sub = juce::jlimit (0.0f, 1.0f, pv (pSub) * 0.01f);
        const float lvl = v != nullptr ? juce::jlimit (0.0f, 1.0f, v->outLevel * 2.0f) : 0.0f;
        const float x0 = r.getX() + 14.0f, base = r.getBottom() - 8.0f, h = r.getHeight() - 20.0f;
        g.setColour (skc::brass.withAlpha (0.35f + 0.5f * lvl)); g.fillRect (x0, base - h * sub, 22.0f, h * sub);
        g.setColour (skc::brass); g.fillRect (x0 + 30.0f, base - h * bass, 22.0f, h * bass);
        g.setColour (skc::dim); g.setFont (skc::sans (9.0f));
        g.drawText ("SUB", (int) x0, (int) base - 1, 22, 10, juce::Justification::centred, false);
    }

    void artPitch (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const cat::Dsp::View* v)
    {
        const float x0 = r.getX() + 10.0f, w = r.getWidth() - 20.0f, y0 = r.getY() + 8.0f, h = r.getHeight() - 16.0f;
        const float floorHz = pv (pFloor), span = pv (pSpan);
        const float lo = y0 + h, hi = y0 + h * (1.0f - juce::jlimit (0.1f, 1.0f, span / 3.0f));
        g.setColour (skc::brass.withAlpha (0.25f)); g.fillRect (x0, hi, w, lo - hi);
        g.setColour (skc::dim); g.setFont (skc::sans (9.0f));
        g.drawText (juce::String (juce::roundToInt (floorHz)) + " Hz", (int) x0 + 2, (int) lo - 11, 60, 10, juce::Justification::centredLeft, false);
        if (v != nullptr)
        {
            const float f = juce::jlimit (0.0f, 1.0f, (v->midi - 12.0f) / 60.0f);
            g.setColour (skc::text); g.fillEllipse (x0 + w * 0.5f - 4.0f, lo - f * h - 4.0f, 8.0f, 8.0f);
        }
    }

    void artFollow (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const cat::Dsp::View* v)
    {
        const float atk = juce::jlimit (0.0f, 1.0f, pv (pAttack) / 200.0f), rel = juce::jlimit (0.0f, 1.0f, pv (pRelease) / 2000.0f);
        const float x0 = r.getX() + 10.0f, w = r.getWidth() - 20.0f, base = r.getBottom() - 10.0f, h = r.getHeight() - 24.0f;
        juce::Path p; p.startNewSubPath (x0, base);
        p.lineTo (x0 + w * (0.08f + 0.3f * atk), base - h);
        p.quadraticTo (x0 + w * 0.5f, base - h * 0.15f, x0 + w * (0.55f + 0.4f * rel), base);
        g.setColour (skc::brass); g.strokePath (p, juce::PathStrokeType (1.8f));
        if (v != nullptr) { const float lv = juce::jlimit (0.0f, 1.0f, v->level); g.setColour (skc::text.withAlpha (0.7f)); g.fillRect (r.getRight() - 16.0f, base - h * lv, 6.0f, h * lv); }
    }

    void artDirt (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const cat::Dsp::View*)
    {
        const float drive = juce::jlimit (0.0f, 1.0f, pv (pDrive) * 0.01f);
        const float cx = r.getCentreX(), cy = r.getCentreY(), w = r.getWidth() * 0.4f, h = r.getHeight() * 0.35f;
        juce::Path p;
        for (int i = 0; i <= 40; ++i)
        {
            const float u = (float) i / 40.0f * 2.0f - 1.0f, k = 1.0f + 6.0f * drive;
            const float y = std::tanh (u * k) / std::tanh (k);
            if (i == 0) p.startNewSubPath (cx + u * w, cy - y * h); else p.lineTo (cx + u * w, cy - y * h);
        }
        g.setColour (skc::brass); g.strokePath (p, juce::PathStrokeType (1.8f));
    }
}

juce::AudioProcessorEditor* CataclysmTraits::createEditor (sk::SkProcessorBase& p)
{
    cataclysmPalette();
    return sk::ui::makeEditor<CataclysmEditor> (static_cast<CataclysmProcessor&> (p));
}

//==============================================================================
CataclysmMap::CataclysmMap (CataclysmProcessor& p) : MapBase (p), typed (p) {}

void CataclysmMap::mouseDoubleClick (const juce::MouseEvent&)
{
    proc.setParamFromUi (pTrack, param (pTrack) < 0.5f ? 1.0f : 0.0f);
}

void CataclysmMap::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    proc.setParamFromUi (pShape, juce::jlimit (0.0f, 100.0f, param (pShape) + w.deltaY * 20.0f));
}

void CataclysmMap::tick()
{
    const float dt = 1.0f / 30.0f;
    time += dt;
    if (typed.copyView (view)) haveView = true;
    if (! haveView) { repaint(); return; }
    levelSm += (view.level - levelSm) * 0.25f;
    shake += (view.outLevel - shake) * 0.3f;
    if (lastHits >= 0 && view.hits != lastHits)
    {
        waves[(size_t) nextWave] = { 0.0f, juce::jlimit (0.2f, 1.0f, view.level + 0.2f) };
        nextWave = (nextWave + 1) % (int) waves.size();
    }
    lastHits = view.hits;
    for (auto& w : waves) w.age += dt;
    repaint();
}

void CataclysmMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const juce::Point<float> c (430.0f, 106.0f);
    const float lv = levelSm, t = time;
    const auto accent = skc::brass, line = skc::border, text = skc::text, dim = skc::dim;
    auto onCircle = [] (juce::Point<float> o, float r, float a) { return juce::Point<float> (o.x + r * std::sin (a), o.y - r * std::cos (a)); };
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    // the cracks: a fixed set of fault lines that open as the level rises (they run out to the sides of the plate)
    {
        juce::Random rnd (1234);
        for (int k = 0; k < 14; ++k)
        {
            const float a0 = twoPi * (float) k / 14.0f + rnd.nextFloat() * 0.4f;
            const float reach = 50.0f + 190.0f * juce::jlimit (0.0f, 1.0f, lv * (0.6f + 0.5f * rnd.nextFloat()) * 1.15f);
            juce::Path p;
            p.startNewSubPath (onCircle (c, 34.0f, a0));
            float r = 34.0f, a = a0;
            while (r < reach)
            {
                r += 9.0f + rnd.nextFloat() * 12.0f;
                a += (rnd.nextFloat() - 0.5f) * 0.32f;
                p.lineTo (onCircle (c, juce::jmin (r, reach), a));
            }
            g.setColour (accent.withAlpha (0.10f + 0.5f * lv));
            g.strokePath (p, juce::PathStrokeType (1.0f + 1.6f * lv));
            g.setColour (line.withAlpha (0.7f));
            g.strokePath (p, juce::PathStrokeType (0.6f));
        }
    }

    // shockwaves from hits
    for (auto& w : waves)
    {
        if (w.age > 1.2f) continue;
        const float u = w.age / 1.2f, r = 40.0f + 170.0f * std::sqrt (u);
        g.setColour (accent.withAlpha (0.55f * (1.0f - u) * w.power));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 2.0f * (1.0f - u) + 0.6f);
    }
    for (int k = 0; k < 2; ++k)
    {
        const float r = 76.0f + 12.0f * (float) k;
        g.setColour (line.withAlpha (0.8f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.9f);
    }
    {
        juce::ColourGradient grad (accent.withAlpha (0.10f + 0.35f * lv), c.x, c.y, accent.withAlpha (0.0f), c.x + 90.0f + 30.0f * lv, c.y, true);
        g.setGradientFill (grad);
        g.fillEllipse (c.x - 120.0f, c.y - 120.0f, 240.0f, 240.0f);
    }

    // the seismograph: the last two seconds of the output
    {
        const float x0 = c.x - 140.0f, w = 280.0f, yMid = c.y + 6.0f, hh = 34.0f;
        g.setColour (line.withAlpha (0.8f));
        g.drawHorizontalLine ((int) yMid, x0, x0 + w);
        if (haveView)
        {
            juce::Path top, bot;
            for (int i = 0; i < kScope; ++i)
            {
                const int idx = (view.scopePos + i) % kScope;
                const float mn = view.scope[(size_t) (2 * idx)], mx = view.scope[(size_t) (2 * idx + 1)];
                const float x = x0 + w * (float) i / (float) (kScope - 1);
                if (i == 0) { top.startNewSubPath (x, yMid - mx * hh); bot.startNewSubPath (x, yMid - mn * hh); }
                else { top.lineTo (x, yMid - mx * hh); bot.lineTo (x, yMid - mn * hh); }
            }
            const float jitter = shake * 1.2f * std::sin (t * 60.0f);
            g.saveState();
            g.addTransform (juce::AffineTransform::translation (0.0f, jitter));
            g.setColour (text.withAlpha (0.9f)); g.strokePath (top, juce::PathStrokeType (1.2f));
            g.setColour (accent.withAlpha (0.8f)); g.strokePath (bot, juce::PathStrokeType (1.2f));
            g.restoreState();
        }
    }

    // the note
    {
        const bool tr = haveView ? view.tracking : param (pTrack) > 0.5f;
        const float midi = haveView ? view.midi : 33.0f, hz = haveView ? view.pitchHz : 55.0f;
        g.setColour (text);
        {   // the note letter in the title font, the octave number in the plain font (the title font draws a 1 like a capital I: "A1" read "AI")
            const auto nn = noteName (midi);
            const auto letter = nn.dropLastCharacters (juce::String (juce::roundToInt (midi) / 12 - 1).length()), octave = nn.substring (letter.length());
            const auto f1 = skc::title (26.0f), f2 = skc::sans (24.0f, true);
            auto width = [] (const juce::Font& f, const juce::String& t) { juce::GlyphArrangement ga; ga.addLineOfText (f, t, 0.0f, 0.0f); return ga.getBoundingBox (0, -1, true).getWidth(); };
            const float w1 = width (f1, letter), w2 = width (f2, octave), x0 = c.x - (w1 + w2 + 2.0f) * 0.5f;
            const juce::Rectangle<float> row (c.x - 90.0f, c.y - 76.0f, 180.0f, 32.0f);
            g.setFont (f1);
            g.drawText (letter, juce::Rectangle<float> (x0, row.getY(), w1 + 4.0f, row.getHeight()), juce::Justification::centredLeft, false);
            g.setFont (f2);
            g.drawText (octave, juce::Rectangle<float> (x0 + w1 + 2.0f, row.getY(), w2 + 4.0f, row.getHeight()), juce::Justification::centredLeft, false);
        }
        g.setColour (dim);
        g.setFont (skc::sans (10.0f));
        g.drawText (juce::String (hz, 1) + " HZ", juce::Rectangle<float> (c.x - 90.0f, c.y - 46.0f, 180.0f, 12.0f), juce::Justification::centred, false);
        const int ty = juce::jlimit (0, kNumTypes - 1, juce::roundToInt (param (pType)));
        g.setColour (text);
        g.setFont (skc::title (13.0f));
        g.drawText (juce::String (kTypeNames[ty]).toUpperCase(), juce::Rectangle<float> (c.x - 100.0f, c.y + 50.0f, 200.0f, 18.0f), juce::Justification::centred, false);
        const bool sure = haveView && view.voiced && tr;
        g.setColour (dim);
        g.setFont (skc::sans (9.5f));
        g.drawText (tr ? (sure ? "TRACKING" : "LISTENING") : "FIXED NOTE", juce::Rectangle<float> (c.x - 90.0f, c.y + 72.0f, 180.0f, 12.0f), juce::Justification::centred, false);
        if (tr) { g.setColour (sure ? text : line); g.fillEllipse (c.x - 54.0f, c.y + 76.0f, 4.0f, 4.0f); }
    }
    endClip (g);
}

//==============================================================================
CataclysmEditor::CataclysmEditor (CataclysmProcessor& p)
    : Editor (p, { "Cata", "clysm", "makes the floor shake under the sound",
                   "CATACLYSM", "BASS AND SUB", { "BASS" }, sk::ui::Emblem::bolt, 3, "BOOK III", 3, 4 }),
      typed (p), map (p)
{
    sk::motion::setIntensity (2.0f);   // the animations (SkAnim.h) are twice as strong here: more overshoot, hop, rings, sparks and breath
    setMap (map);
    setTightRows();

    // ---- the plate (860 x 212): the Type on the left, the Distortion and two switches on the right, the seismograph in the middle
    auto list = [this] (int param, int cols, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, cols);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    const int rowH = 24;
    plate (std::make_unique<Caption> ("TYPE"), { 16, 6, 130, 18 });          list (pType, 2, { 12, 24, 270, rowH * 5 });
    plate (std::make_unique<Caption> ("DISTORTION"), { 598, 6, 130, 18 });   list (pDistMode, 2, { 594, 24, 254, rowH * 3 });
    {
        auto b = std::make_unique<sk::ui::TextButton> ("TRACK PITCH");
        b->setTooltip ("Pitch tracking on or off. Off plays the fixed Note (double-click the plate too).");
        b->onClick = [this] { flip (pTrack); };
        trackButton = plate (std::move (b), { 594, 112, 124, 26 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("SUB OCTAVE");
        b->setTooltip ("Plays the sub sine an octave under the body.");
        b->onClick = [this] { flip (pSubOct); };
        subButton = plate (std::move (b), { 724, 112, 124, 26 });
    }
    plate (std::make_unique<Caption> ("SUB SOURCE"), { 598, 142, 130, 16 });
    plate (std::make_unique<sk::ui::ChoiceGrid> (proc, pSubSrc, 3), { 594, 158, 254, 24 });
    plate (std::make_unique<ActMeters> (map), { 598, 188, 210, 16 });
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: Duck (make room for the bass), the Trigger band, the Hit shape, Range, fixed note, folding, quantize and key, detection, the follower's window and curve, filter follow, top cut, cavern time, dry lows cut, ceiling.");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 824, 182, 24, 24 });
    }

    // ---- the four cards
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const cat::Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            if (which == 0) artBody (g, box, pv, v);
            else if (which == 1) artPitch (g, box, pv, v);
            else if (which == 2) artFollow (g, box, pv, v);
            else artDirt (g, box, pv, v);
        });
    };

    wideCard (0, "I THE BODY", "what plays", art (0));
    row (0, pBass, "Bass");
    row (0, pSub, "Sub");
    row (0, pShape, "Shape");
    row (0, pDetune, "Detune");
    row (0, pWidth, "Width");
    row (0, pDry, "Dry");

    wideCard (0, "II THE PITCH", "which note", art (1));
    row (0, pTranspose, "Transpose");
    row (0, pFloor, "Floor");
    row (0, pSpan, "Span");
    row (0, pGlide, "Glide");
    row (0, pConfidence, "Strictness");
    row (0, pLook, "Look-ahead");

    wideCard (0, "III THE FOLLOW", "how loud", art (2));
    row (0, pFollow, "Follow");
    row (0, pAttack, "Attack");
    row (0, pRelease, "Release");
    row (0, pThresh, "Threshold");
    row (0, pDrop, "Hit drop");
    row (0, pDropTime, "Drop time");

    wideCard (0, "IV THE DIRT", "and the room", art (3));
    row (0, pDrive, "Drive");
    row (0, pCutoff, "Filter");
    row (0, pReso, "Resonance");
    row (0, pCavern, "Cavern");
    row (0, pSlam, "Slam");
    row (0, pOutput, "Output");

    finish();
}

void CataclysmEditor::openExtras()
{
    if (gearButton == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (typed), getLocalArea (gearButton, gearButton->getLocalBounds()), this);
}

void CataclysmEditor::flip (int param)
{
    if (auto* prm = typed.state->getParameter (typed.info (param).id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (typed.getParam (param) < 0.5f ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

void CataclysmEditor::tick()
{
    if (trackButton != nullptr) trackButton->setToggleState (typed.getParam (pTrack) > 0.5f, juce::dontSendNotification);
    if (subButton != nullptr) subButton->setToggleState (typed.getParam (pSubOct) > 0.5f, juce::dontSendNotification);
}

void CataclysmEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("PITCH");
    if (! map.hasView()) values.add ("Listening");
    else
    {
        const auto& v = map.currentView();
        values.add (v.tracking ? (v.voiced ? "Tracking, " + juce::String (v.conf * 100.0f, 0) + " % sure" : "No pitch yet") : "Fixed note");
    }
    rightLabel = "TYPE";
    rightValue = fmt (pType);
}
