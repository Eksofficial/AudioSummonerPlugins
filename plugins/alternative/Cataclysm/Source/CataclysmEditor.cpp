#include "CataclysmEditor.h"
#include <algorithm>
#include <cmath>

using namespace cat;

// Cataclysm 2.0: the wide Hand (frame 3) on a card: the low end on the plate, six cards under it. The window is new with the rework (an FX that
// adds low end and weight, no longer a bass synth).

namespace
{
    const juce::Colour kAdd (0xffe8742a), kCut (0xffc0453a), kIn (0xff8a7468);

    void cataclysmPalette()
    {
        // accent, text, dim, ground: embers on soot
        skc::grimoireAccent() = { juce::Colour (0xffe8742a), juce::Colour (0xfff4e2cf), juce::Colour (0xffae8a6c), juce::Colour (0xff120a06) };
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }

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

    // ---- pictures for the cards
    void artSub (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv)
    {
        const float x0 = r.getX() + 8.0f, w = r.getWidth() - 16.0f, cy = r.getCentreY(), h = r.getHeight() * 0.32f, sub = pv (pSub) * 0.01f;
        const int oct = juce::roundToInt (pv (pSubOct));
        juce::Path a, b;
        for (int i = 0; i <= 60; ++i)
        {
            const float u = (float) i / 60.0f;
            const float ya = cy - std::sin (u * 12.0f) * h * 0.55f, yb = cy - std::sin (u * (oct == 1 ? 3.0f : 6.0f)) * h * (0.4f + 0.6f * sub);
            if (i == 0) { a.startNewSubPath (x0, ya); b.startNewSubPath (x0, yb); } else { a.lineTo (x0 + u * w, ya); b.lineTo (x0 + u * w, yb); }
        }
        g.setColour (skc::dim.withAlpha (0.7f)); g.strokePath (a, juce::PathStrokeType (1.2f));
        g.setColour (kAdd); g.strokePath (b, juce::PathStrokeType (2.0f));
    }

    void artHarm (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv)
    {
        const float x0 = r.getX() + 12.0f, w = r.getWidth() - 24.0f, base = r.getBottom() - 8.0f, hgt = r.getHeight() - 18.0f, hm = pv (pHarm) * 0.01f, c = pv (pHarmColour) * 0.01f;
        const float amp[4] = { 1.0f, 0.8f * hm * (1.0f - c) + 0.05f, 0.7f * hm * (0.5f + 0.5f * c) + 0.04f, 0.25f * hm };
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (i == 0 ? skc::dim : kAdd.withAlpha (0.9f));
            const float h = hgt * amp[i];
            g.fillRect (x0 + w * (0.1f + 0.22f * (float) i), base - h, 8.0f, h);
        }
    }

    void artBody (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv)
    {
        const float x0 = r.getX() + 8.0f, w = r.getWidth() - 16.0f, cy = r.getCentreY() + 4.0f, bd = pv (pBody) / 12.0f, pn = pv (pPunch) * 0.01f;
        juce::Path p;
        p.startNewSubPath (x0, cy - r.getHeight() * 0.3f * bd);
        p.lineTo (x0 + w * 0.35f, cy - r.getHeight() * 0.3f * bd);
        p.lineTo (x0 + w * 0.6f, cy);
        p.lineTo (x0 + w, cy);
        g.setColour (kAdd); g.strokePath (p, juce::PathStrokeType (2.0f));
        g.setColour (skc::text.withAlpha (0.8f));
        g.fillRect (x0 + w * 0.7f, cy - r.getHeight() * (0.1f + 0.3f * pn), 4.0f, r.getHeight() * (0.1f + 0.3f * pn));
    }

    void artBus (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float x0 = r.getX() + 12.0f, w = r.getWidth() - 24.0f, base = r.getBottom() - 8.0f, hgt = r.getHeight() - 18.0f, tg = pv (pTight) * 0.01f, st = pv (pSat) * 0.01f;
        for (int i = 0; i < 6; ++i)
        {
            const float amp = 0.3f + 0.7f * std::abs (std::sin ((float) i * 1.7f));
            const float h = hgt * (amp * (1.0f - 0.45f * tg) * (1.0f - 0.2f * st));
            g.setColour (kAdd.withAlpha (0.8f)); g.fillRect (x0 + (float) i * w / 6.0f, base - h, w / 6.0f - 4.0f, h);
        }
        if (v != nullptr && v->tightGr > 0.3f) { g.setColour (kCut); g.fillRect (x0, r.getY() + 4.0f, w * juce::jlimit (0.0f, 1.0f, v->tightGr / 12.0f), 3.0f); }
    }

    void artDrop (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv)
    {
        const float x0 = r.getX() + 8.0f, w = r.getWidth() - 16.0f, base = r.getBottom() - 10.0f, hgt = r.getHeight() - 20.0f, dr = pv (pDrop) * 0.01f, len = juce::jlimit (0.0f, 1.0f, pv (pDropTime) / 1.5f);
        juce::Path p;
        for (int i = 0; i <= 40; ++i)
        {
            const float u = (float) i / 40.0f, y = base - hgt * (0.2f + 0.7f * std::exp (-u * (6.0f - 4.0f * len))) * (0.2f + 0.8f * dr);
            if (i == 0) p.startNewSubPath (x0, y); else p.lineTo (x0 + u * w, y);
        }
        g.setColour (kAdd); g.strokePath (p, juce::PathStrokeType (2.0f));
    }

    void artOut (juce::Graphics& g, juce::Rectangle<float> r, const Dsp::View* v)
    {
        const float lim = v != nullptr ? juce::jlimit (0.0f, 1.0f, v->gr / 6.0f) : 0.0f;
        const float x0 = r.getX() + 14.0f, w = r.getWidth() - 28.0f, y = r.getCentreY();
        g.setColour (skc::dim.withAlpha (0.4f)); g.fillRect (x0, y - 3.0f, w, 6.0f);
        g.setColour (lim > 0.05f ? kCut : kAdd); g.fillRect (x0, y - 3.0f, w * (0.25f + 0.7f * lim), 6.0f);
    }
}

juce::AudioProcessorEditor* CataclysmTraits::createEditor (sk::SkProcessorBase& p)
{
    cataclysmPalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<CataclysmEditor> (static_cast<CataclysmProcessor&> (p));
}

//==============================================================================
CataclysmMap::CataclysmMap (CataclysmProcessor& p) : MapBase (p), typed (p)
{
    inSm.fill (-90.0f); outSm.fill (-90.0f);
}

void CataclysmMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    for (int b = 0; b < kBands; ++b)
    {
        inSm[(size_t) b] += (juce::jmax (-90.0f, view.specIn[(size_t) b]) - inSm[(size_t) b]) * 0.35f;
        outSm[(size_t) b] += (juce::jmax (-90.0f, view.specOut[(size_t) b]) - outSm[(size_t) b]) * 0.35f;
    }
    const float v[8] = { view.sub, view.harm, view.body, view.punch, view.drop, juce::jlimit (0.0f, 1.0f, view.tightGr / 12.0f), juce::jlimit (0.0f, 1.0f, view.gr / 8.0f), 0.0f };
    for (int i = 0; i < 7; ++i) bar[(size_t) i] += (v[i] - bar[(size_t) i]) * 0.3f;
    if (lastHits >= 0 && view.hits != lastHits) flash = 1.0f;
    lastHits = view.hits;
    flash *= 0.9f;
    repaint();
}

void CataclysmMap::paint (juce::Graphics& g)
{
    beginClip (g);
    {
        juce::ColourGradient bg (juce::Colour (0xff1a0e08), 0.0f, 0.0f, juce::Colour (0xff0a0604), 0.0f, 212.0f, false);
        g.setGradientFill (bg);
        g.fillRect (juce::Rectangle<float> (0.0f, 0.0f, 860.0f, 212.0f));
    }
    const auto text = skc::text, dim = skc::dim;

    // ---- the low end: twelve bands
    const juce::Rectangle<float> area (232.0f, 30.0f, 404.0f, 150.0f);
    g.setColour (dim.withAlpha (0.18f));
    for (int i = 0; i <= 4; ++i) g.fillRect (area.getX(), area.getY() + area.getHeight() * (float) i / 4.0f, area.getWidth(), 1.0f);
    const float bw = area.getWidth() / (float) kBands;
    auto yOf = [&] (float dbv) { return area.getBottom() - area.getHeight() * juce::jlimit (0.0f, 1.0f, (dbv + 78.0f) / 66.0f); };
    for (int b = 0; b < kBands; ++b)
    {
        const float x = area.getX() + (float) b * bw + 3.0f, w = bw - 6.0f;
        const float yi = yOf (inSm[(size_t) b]), yo = yOf (outSm[(size_t) b]);
        g.setColour (kIn.withAlpha (0.55f)); g.fillRect (x, yi, w, area.getBottom() - yi);
        if (yo < yi) { g.setColour (kAdd.withAlpha (0.95f)); g.fillRect (x, yo, w, yi - yo); }
        else { g.setColour (kCut.withAlpha (0.8f)); g.fillRect (x, yi, w, yo - yi); }
        g.setColour (kAdd.withAlpha (0.35f)); g.drawLine (x, yo, x + w, yo, 1.5f);
        if (b % 2 == 0)
        {
            g.setColour (dim); g.setFont (skc::sans (9.0f));
            g.drawText (juce::String (juce::roundToInt ((float) kBandHz[b])), juce::Rectangle<float> (x - 4.0f, area.getBottom() + 3.0f, w + 8.0f, 11.0f), juce::Justification::centred, false);
        }
    }
    auto xOfHz = [&] (double hz)
    {
        hz = juce::jlimit (kBandHz[0], kBandHz[kBands - 1], hz);
        int b = 0; while (b < kBands - 2 && hz > kBandHz[b + 1]) ++b;
        const double u = std::log (hz / kBandHz[b]) / std::log (kBandHz[b + 1] / kBandHz[b]);
        return area.getX() + (float) (((double) b + 0.5 + u) * (double) bw);
    };
    // the top of the low band, and the sub
    const float xc = xOfHz (typed.getParam (pCross));
    g.setColour (text.withAlpha (0.6f)); g.drawLine (xc, area.getY(), xc, area.getBottom(), 1.2f);
    g.setFont (skc::sans (9.0f)); g.drawText ("LOW BAND TOP", juce::Rectangle<float> (xc + 4.0f, area.getY() + 2.0f, 90.0f, 11.0f), juce::Justification::centredLeft, false);
    if (haveView && view.subHz > 15.0f && typed.getParam (pSub) > 0.5f)
    {
        const float xs = xOfHz (view.subHz);
        juce::Path t; t.addTriangle (xs, area.getBottom() - 2.0f, xs - 5.0f, area.getBottom() + 5.0f, xs + 5.0f, area.getBottom() + 5.0f);
        g.setColour (kAdd); g.fillPath (t);
    }
    g.setColour (text); g.setFont (skc::title (11.0f));
    g.drawText ("LOW END  IN / OUT", juce::Rectangle<float> (area.getX(), 6.0f, 200.0f, 16.0f), juce::Justification::centredLeft, false);
    g.setColour (kIn); g.fillRect (area.getRight() - 150.0f, 11.0f, 8.0f, 8.0f); g.setColour (dim); g.setFont (skc::sans (9.5f)); g.drawText ("IN", juce::Rectangle<float> (area.getRight() - 138.0f, 7.0f, 24.0f, 16.0f), juce::Justification::centredLeft, false);
    g.setColour (kAdd); g.fillRect (area.getRight() - 108.0f, 11.0f, 8.0f, 8.0f); g.setColour (dim); g.drawText ("ADDED", juce::Rectangle<float> (area.getRight() - 96.0f, 7.0f, 44.0f, 16.0f), juce::Justification::centredLeft, false);
    g.setColour (kCut); g.fillRect (area.getRight() - 52.0f, 11.0f, 8.0f, 8.0f); g.setColour (dim); g.drawText ("TAKEN", juce::Rectangle<float> (area.getRight() - 40.0f, 7.0f, 44.0f, 16.0f), juce::Justification::centredLeft, false);

    // ---- what each part is adding
    static const char* const names[7] = { "SUB", "HARMONICS", "BODY", "PUNCH", "DROP", "TIGHT", "LIMIT" };
    for (int i = 0; i < 7; ++i)
    {
        const float y = 22.0f + 24.0f * (float) i;
        g.setColour (dim); g.setFont (skc::sans (9.5f)); g.drawText (names[i], juce::Rectangle<float> (664.0f, y, 80.0f, 12.0f), juce::Justification::centredLeft, false);
        g.setColour (dim.withAlpha (0.3f)); g.fillRoundedRectangle (664.0f, y + 12.0f, 182.0f, 6.0f, 3.0f);
        g.setColour (i >= 5 ? kCut : kAdd); g.fillRoundedRectangle (664.0f, y + 12.0f, 182.0f * juce::jlimit (0.0f, 1.0f, bar[(size_t) i]), 6.0f, 3.0f);
    }
    if (flash > 0.05f) { g.setColour (kAdd.withAlpha (0.18f * flash)); g.fillRect (juce::Rectangle<float> (0.0f, 0.0f, 860.0f, 212.0f)); }
    endClip (g);
}

//==============================================================================
CataclysmEditor::CataclysmEditor (CataclysmProcessor& p)
    : Editor (p, { "Cata", "clysm", "low end and weight for anything",
                   "CATACLYSM", "LOW END AND WEIGHT", { "WEIGHT", "FINE" }, sk::ui::Emblem::bolt, 3, "BOOK III", 3, 6 }),
      typed (p), map (p)
{
    setMap (map);

    // ---- the plate (860 x 212)
    plate (std::make_unique<Caption> ("SUB OCTAVES"), { 16, 8, 160, 18 });
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pSubOct, 1);
        cg->setListStyle (true);
        cg->setTooltip (proc.paramHelp (pSubOct));
        plate (std::move (cg), { 12, 28, 196, 24 * 3 });
    }
    auto toggleButton = [this] (const char* text, int param, juce::Rectangle<int> r)
    {
        auto b = std::make_unique<sk::ui::TextButton> (text);
        b->setTooltip (proc.paramHelp (param));
        b->onClick = [this, param]
        {
            if (auto* prm = typed.state->getParameter (typed.info (param).id))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (typed.getParam (param) > 0.5f ? 0.0f : 1.0f);
                prm->endChangeGesture();
            }
        };
        return plate (std::move (b), r);
    };
    monoButton = toggleButton ("LOWS MONO", pMono, { 12, 106, 96, 28 });
    soloButton = toggleButton ("SOLO ADDED", pListen, { 112, 106, 96, 28 });
    plate (std::make_unique<sk::ui::Row> (proc, pAmount, "Amount"), { 12, 144, 196, 24 });
    plate (std::make_unique<sk::ui::Row> (proc, pOutput, "Output"), { 12, 170, 196, 24 });

    // ---- the six cards
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            if (which == 0) artSub (g, box, pv);
            else if (which == 1) artHarm (g, box, pv);
            else if (which == 2) artBody (g, box, pv);
            else if (which == 3) artBus (g, box, pv, v);
            else if (which == 4) artDrop (g, box, pv);
            else artOut (g, box, v);
        });
    };

    // MAIN: a big dial for what each part is, one slider under it, and the picture of the part. FINE: everything else.
    wideCard (0, "I THE SUB", "an octave down, from the sound", art (0));
    dial (0, pSub, "Sub");
    row (0, pSubTone, "Sub tone");

    wideCard (0, "II HARMONICS", "weight you can hear anywhere", art (1));
    dial (0, pHarm, "Harmonics");
    row (0, pHarmColour, "Colour");

    wideCard (0, "III BODY AND PUNCH", "the lows, bigger and harder", art (2));
    dial (0, pPunch, "Punch");
    row (0, pBody, "Body");

    wideCard (0, "IV THE LOW BUS", "tight, warm, and where it is", art (3));
    dial (0, pTight, "Tight");
    row (0, pSat, "Saturation");

    wideCard (0, "V THE DROP", "optional: a falling tone on hits", art (4));
    dial (0, pDrop, "Drop");
    row (0, pDropTime, "Drop time");

    wideCard (0, "VI THE OUTPUT", "level and ceiling", art (5));
    dial (0, pAmount, "Amount");
    row (0, pOutput, "Output");

    // ---- FINE
    wideCard (1, "SUB SHAPE", "the waveform of the sub");
    choices (1, pSubShape, 1, 24);

    wideCard (1, "SUB TUNING", "what the divider hears");
    row (1, pSubTone, "Sub tone");
    row (1, pSubGate, "Sub gate");
    row (1, pSubSource, "Sub source");

    wideCard (1, "HARMONICS AND BODY", "where they live");
    row (1, pHarm, "Harmonics");
    row (1, pHarmTop, "Harm top");
    row (1, pBody, "Body");
    row (1, pBodyFreq, "Body freq");

    wideCard (1, "THE LOW BUS", "the band and the dry lows");
    row (1, pCross, "Band top");
    row (1, pDryLows, "Dry lows");
    row (1, pTight, "Tight");

    wideCard (1, "THE DROP", "when and how low");
    row (1, pDropFreq, "Drop pitch");
    row (1, pDropTime, "Drop time");
    row (1, pDropSens, "Sensitivity");

    wideCard (1, "THE OUTPUT", "the ceiling");
    row (1, pCeiling, "Ceiling");
    row (1, pOutput, "Output");

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
}

void CataclysmEditor::tick()
{
    if (monoButton != nullptr) monoButton->setToggleState (typed.getParam (pMono) > 0.5f, juce::dontSendNotification);
    if (soloButton != nullptr) soloButton->setToggleState (typed.getParam (pListen) > 0.5f, juce::dontSendNotification);
}

void CataclysmEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("LOW BAND");
    values.add ("below " + juce::String (juce::roundToInt (typed.getParam (pCross))) + " Hz");
    labels.add ("SUB");
    values.add (map.hasView() && map.currentView().subHz > 15.0f && typed.getParam (pSub) > 0.5f ? juce::String (juce::roundToInt (map.currentView().subHz)) + " Hz" : juce::String ("-"));
    rightLabel = "LIMITER";
    rightValue = map.hasView() ? juce::String (map.currentView().gr, 1) + " dB" : juce::String ("0.0 dB");
}
