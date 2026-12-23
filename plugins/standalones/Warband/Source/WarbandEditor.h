#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <memory>
#include <vector>
#include "WarbandProcessor.h"
#include "WarbandUI.h"
#include "SummonerKit/SkLicenseUI.h"
#include "SummonerKit/SkHelp.h"
#include "Brand.h"

//==============================================================================
// The animated war table: the army seen from above, reacting to the settings
// and lighting up voice by voice as the input reaches each one.
class WtMap : public juce::Component, private juce::Timer
{
public:
    explicit WtMap (WarbandAudioProcessor& p);
    ~WtMap() override { stopTimer(); }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    static constexpr int NV = wb::WarbandDsp::NV;
    static constexpr int maxDust = 180;

    struct Dust { float x = 0, y = 0, vx = 0, vy = 0, life = 0, seed = 0; };

    void timerCallback() override;
    float envAgo (float ms, bool output) const;
    float radiusFor (float metres) const;
    juce::Point<float> listener() const;
    juce::Point<float> voicePos (const WarbandAudioProcessor::VoiceView& v) const;

    // The surround view, shown only while Surround Wrap is in use (5.1 / 7.1 /
    // binaural with Wrap above 0): you at the centre, the army round you.
    void paintFront (juce::Graphics& g);
    void paintWrap (juce::Graphics& g);
    void updateWrap();
    juce::Point<float> wrapCentre() const;
    float wrapRadius (float metres) const;
    float wrapReach() const;   // radians either side of straight ahead

    WarbandAudioProcessor& proc;
    std::array<WarbandAudioProcessor::VoiceView, NV> views {};
    std::array<juce::Point<float>, NV> shown {};
    std::array<float, NV> act {}, sway {};
    std::array<bool, NV> placed {};
    std::array<Dust, maxDust> dust {};
    juce::Random rng { 4711 };

    float morph = 0.0f;                       // 0 = the front view (as before), 1 = the wrap view
    std::array<juce::Point<float>, NV> shownW {};
    std::array<bool, NV> placedW {};
    std::array<Dust, maxDust> dustW {};
    juce::Random rngW { 1999 };

    double time = 0.0;
    float inRef = 0.05f, outRef = 0.05f, inNow = 0.0f, outNow = 0.0f, echoPulse = 0.0f;
    bool haveView = false;

    juce::Point<int> dragStart;
    float dragDist = 0.0f, dragWidth = 0.0f;
    bool dragging = false;
};

//==============================================================================
// A page of controls with section headings.
class WtPage : public juce::Component
{
public:
    void addHeading (const juce::String& text, int y) { headings.push_back ({ text, y }); }

    void paint (juce::Graphics& g) override
    {
        for (auto& h : headings)
        {
            g.setColour (wt::brass);
            g.setFont (wt::title (11.0f));
            wt::fitText (g, h.first, 0, h.second, getWidth(), 16, juce::Justification::centredLeft);
            g.setColour (wt::border);
            g.fillRect (0, h.second + 17, getWidth(), 1);
        }
    }

private:
    std::vector<std::pair<juce::String, int>> headings;
};

//==============================================================================
// The output check on the TONE page: limiter gain reduction, output peak (held) and what folding the front pair to mono costs.
class WtMeterBox : public juce::Component
{
public:
    explicit WtMeterBox (WarbandAudioProcessor& p) : proc (p) {}

    void refresh()
    {
        const float pk = proc.getMeterPeak();
        peakHold = pk > peakHold ? pk : juce::jmax (pk, peakHold - 0.6f);   // falls about 6 dB a second at 10 Hz
        gr = proc.getMeterGr(); mono = proc.getMeterMono(); corr = proc.getMeterCorr();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const int w = getWidth();
        auto line = [&] (int y, const juce::String& label, const juce::String& value, juce::Colour c)
        {
            g.setColour (wt::dim);
            g.setFont (wt::title (11.0f));
            wt::fitText (g, label, 0, y, w / 2, 18, juce::Justification::centredLeft);
            g.setColour (c);
            wt::fitText (g, value, w / 2, y, w / 2, 18, juce::Justification::centredRight);
        };
        const bool hot = peakHold > -0.2f;
        line (0, "Limiter reduction", gr > -0.05f ? juce::String ("none") : juce::String (gr, 1) + " dB", gr < -6.0f ? juce::Colours::orangered : wt::text);
        // the bar: 0 to -12 dB
        const float f = juce::jlimit (0.0f, 1.0f, -gr / 12.0f);
        g.setColour (wt::border);  g.fillRect (0, 19, w, 3);
        g.setColour (wt::brass);   g.fillRect (0, 19, juce::roundToInt ((float) w * f), 3);
        line (24, "Output peak (held)", peakHold < -90.0f ? juce::String ("-inf") : juce::String (peakHold, 1) + " dBFS", hot ? juce::Colours::orangered : wt::text);
        line (44, "Mono fold (front pair)", juce::String (mono, 1) + " dB   corr " + juce::String (corr, 2), mono < -3.0f ? juce::Colours::orangered : wt::text);
    }

private:
    WarbandAudioProcessor& proc;
    float peakHold = -120.0f, gr = 0.0f, mono = 0.0f, corr = 1.0f;
};

//==============================================================================
// The output meter in the footer: a peak bar (60 dB, falling 20 dB a second), the number, and a light that is on while the limiter takes level off.
class WtOutMeter : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit WtOutMeter (WarbandAudioProcessor& p) : proc (p)
    {
        setTooltip ("Output level (peak, falling 20 dB a second). The light comes on while the limiter at the Ceiling is taking level off.");
        startTimerHz (30);
    }
    ~WtOutMeter() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const float cy = (float) getHeight() * 0.5f;
        g.setColour (limiting ? wt::alert : wt::border);
        g.fillEllipse (2.0f, cy - 4.0f, 8.0f, 8.0f);
        if (! limiting) { g.setColour (wt::line); g.drawEllipse (2.0f, cy - 4.0f, 8.0f, 8.0f, 1.0f); }
        const float x0 = 20.0f, bw = 104.0f;
        const float f = juce::jlimit (0.0f, 1.0f, (peakDb + 60.0f) / 60.0f);
        g.setColour (wt::bg);
        g.fillRoundedRectangle (x0, cy - 4.0f, bw, 8.0f, 2.0f);
        g.setColour (peakDb >= -1.0f ? wt::rust : (peakDb >= -6.0f ? wt::alert : wt::brass));
        g.fillRoundedRectangle (x0, cy - 4.0f, bw * f, 8.0f, 2.0f);
        g.setColour (wt::border);
        g.drawRoundedRectangle (x0, cy - 4.0f, bw, 8.0f, 2.0f, 1.0f);
        g.setColour (wt::dim);
        g.setFont (wt::sans (11.0f));
        wt::fitText (g, peakDb < -59.0f ? juce::String ("-inf") : juce::String (peakDb, 1) + " dB", (int) (x0 + bw + 8.0f), 0, getWidth() - (int) (x0 + bw + 8.0f), getHeight(),
                     juce::Justification::centredLeft);
    }

private:
    void timerCallback() override
    {
        const float now = proc.getMeterPeak();
        peakDb = juce::jmax (now, peakDb - 20.0f / 30.0f);
        const bool lim = proc.getMeterGr() < -0.3f;
        if (lim) holdLight = 6;
        const bool show = holdLight > 0;
        if (holdLight > 0) --holdLight;
        if (show != limiting) limiting = show;
        repaint();
    }

    WarbandAudioProcessor& proc;
    float peakDb = -100.0f;
    bool limiting = false;
    int holdLight = 0;
};

//==============================================================================
// MIX tab, card version: a framed card per layer with a live picture (its tone curve), and one for Duck (what it does to the army).
class WtMixCard : public juce::Component, private juce::Timer
{
public:
    // layer >= 0: that layer's card; layer < 0: the Duck card
    WtMixCard (WarbandAudioProcessor& p, int layerIndex) : proc (p), layer (layerIndex)
    {
        auto& st = proc.apvts;
        auto add = [&] (int param, const juce::String& label)
        {
            auto r = std::make_unique<WtRow> (st, param, label);
            r->setLabelWidth (44);
            addAndMakeVisible (*r);
            rows.push_back (std::move (r));
        };
        if (layer >= 0)
        {
            add (wb::layerParam (layer, wb::lyLevel), "Level");
            add (wb::layerParam (layer, wb::lyLow), "Low");
            add (wb::layerParam (layer, wb::lyHigh), "High");
            solo = std::make_unique<WtMiniToggle> (st, wb::layerParam (layer, wb::lySolo), "S", false);
            mute = std::make_unique<WtMiniToggle> (st, wb::layerParam (layer, wb::lyMute), "M", true);
            addAndMakeVisible (*solo);
            addAndMakeVisible (*mute);
        }
        else
        {
            add (wb::pDuck, "Duck");
            add (wb::pDuckRel, "Release");
        }
        startTimerHz (12);
    }
    ~WtMixCard() override { stopTimer(); }

    void resized() override
    {
        const int w = getWidth();
        const int rowH = 18;
        const int top = 20;
        const int x = 112;
        for (size_t i = 0; i < rows.size(); ++i)
            rows[i]->setBounds (x, top + (int) i * rowH, w - x - 8, rowH);
        if (solo != nullptr) { solo->setBounds (w - 46, 4, 17, 15); mute->setBounds (w - 25, 4, 17, 15); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool isLayer = layer >= 0;
        const bool soloed = isLayer && proc.getParam (wb::layerParam (layer, wb::lySolo)) > 0.5f;
        const bool muted  = isLayer && proc.getParam (wb::layerParam (layer, wb::lyMute)) > 0.5f;
        bool anySolo = false;
        for (int l = 0; l < wb::kNumLayers; ++l) anySolo = anySolo || proc.getParam (wb::layerParam (l, wb::lySolo)) > 0.5f;
        const bool silent = isLayer && (muted || (anySolo && ! soloed));

        g.setColour (wt::panel.withAlpha (0.55f));
        g.fillRoundedRectangle (b, 5.0f);
        g.setColour (soloed ? wt::brass : wt::border);
        g.drawRoundedRectangle (b, 5.0f, soloed ? 1.5f : 1.0f);

        // header: pip, numeral, name
        g.setColour (silent ? wt::dim.withAlpha (0.6f) : wt::brass);
        g.fillEllipse (9.0f, 9.0f, 5.0f, 5.0f);
        g.setFont (wt::title (11.5f));
        const juce::String name = isLayer ? juce::String (wb::kLayerNames[layer]).toUpperCase() : juce::String ("DUCK");
        wt::fitText (g, name, 20, 3, 90, 17, juce::Justification::centredLeft);
        if (silent)
        {
            g.setColour (wt::dim);
            g.setFont (wt::sans (9.5f, true));
            const int nx = 20 + (int) juce::GlyphArrangement::getStringWidth (wt::title (11.5f), name) + 10;
            wt::fitText (g, muted ? "MUTED" : "NOT SOLOED", nx, 3, getWidth() - nx - 52, 17, juce::Justification::centredLeft);
        }

        // the picture
        const auto pic = juce::Rectangle<float> (8.0f, 24.0f, 96.0f, (float) getHeight() - 32.0f);
        g.setColour (wt::bg);
        g.fillRoundedRectangle (pic, 3.0f);
        g.setColour (wt::border);
        g.drawRoundedRectangle (pic, 3.0f, 1.0f);
        g.saveState();
        g.reduceClipRegion (pic.toNearestInt());
        const auto ink = silent ? wt::dim.withAlpha (0.5f) : wt::brass;
        juce::Path curve, fillP;
        const float cx0 = pic.getX() + 3.0f, cx1 = pic.getRight() - 3.0f, cy = pic.getCentreY(), ch = pic.getHeight() * 0.5f - 4.0f;
        if (isLayer)
        {
            const double lv = proc.getParam (wb::layerParam (layer, wb::lyLevel));
            const double lo = std::pow (10.0, proc.getParam (wb::layerParam (layer, wb::lyLow)) / 20.0);
            const double hi = std::pow (10.0, proc.getParam (wb::layerParam (layer, wb::lyHigh)) / 20.0);
            g.setColour (wt::border);
            g.fillRect (cx0, cy, cx1 - cx0, 1.0f);   // 0 dB
            for (int i = 0; i <= 48; ++i)
            {
                const double t = i / 48.0, f = 40.0 * std::pow (16000.0 / 40.0, t);
                const double lp = 1.0 / std::sqrt (1.0 + (f / 250.0) * (f / 250.0));
                const double hp = (f / 3500.0) / std::sqrt (1.0 + (f / 3500.0) * (f / 3500.0));
                const double db = lv + 20.0 * std::log10 (std::max (0.05, 1.0 + lp * (lo - 1.0) + hp * (hi - 1.0)));
                const float x = cx0 + (float) t * (cx1 - cx0), y = cy - (float) juce::jlimit (-1.0, 1.0, db / 24.0) * ch;
                if (i == 0) { curve.startNewSubPath (x, y); fillP.startNewSubPath (x, cy); fillP.lineTo (x, y); }
                else { curve.lineTo (x, y); fillP.lineTo (x, y); }
            }
            fillP.lineTo (cx1, cy);
            fillP.closeSubPath();
            g.setColour (ink.withAlpha (0.18f));
            g.fillPath (fillP);
            g.setColour (ink);
            g.strokePath (curve, juce::PathStrokeType (1.6f));
        }
        else
        {
            // your sound (a block) and the army's level under it: down by Duck while it plays, back over the Release
            const double amt = proc.getParam (wb::pDuck) / 100.0, rel = proc.getParam (wb::pDuckRel) / 1000.0;
            const float x0 = pic.getX() + 4.0f, x1 = pic.getRight() - 4.0f, yTop = pic.getY() + 5.0f, yBot = pic.getBottom() - 5.0f;
            const float onA = x0 + (x1 - x0) * 0.12f, onB = x0 + (x1 - x0) * 0.42f;
            g.setColour (wt::steel.withAlpha (0.5f));
            g.fillRect (onA, yTop, onB - onA, 5.0f);   // your sound
            const float dn = (float) (amt * 0.874);
            for (int i = 0; i <= 60; ++i)
            {
                const float x = x0 + (x1 - x0) * (float) i / 60.0f;
                float gain = 1.0f;
                if (x >= onA && x <= onB) gain = 1.0f - dn;
                else if (x > onB) gain = 1.0f - dn * (float) std::exp (-(double) (x - onB) / ((x1 - x0) * 0.58 * (0.05 + rel) / 1.05) * 1.0);
                const float y = yBot - gain * (yBot - (yTop + 12.0f));
                if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
            }
            g.setColour (ink);
            g.strokePath (curve, juce::PathStrokeType (1.6f));
            g.setColour (wt::dim);
            g.setFont (wt::sans (8.5f));
            wt::fitText (g, "your sound", (int) onA - 2, (int) yTop + 6, 60, 10, juce::Justification::centredLeft);
        }
        g.restoreState();
    }

private:
    void timerCallback() override { if (isShowing()) repaint(); }

    WarbandAudioProcessor& proc;
    int layer;
    std::vector<std::unique_ptr<WtRow>> rows;
    std::unique_ptr<WtMiniToggle> solo, mute;
};

//==============================================================================
// 2.0: the muster roll: eight shields, one per recruit. Drop voices on a shield (or anywhere on the window), click an empty
// shield to pick files, click a filled one to hear it, its cross to dismiss it. ENLIST captures your next phrase into a free
// shield. The line beside the title says what is going on (2.3.0). Keyboard: arrows, Return, Delete.
class WtMusterRoll : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit WtMusterRoll (WarbandAudioProcessor& p) : proc (p)
    {
        setTitle ("The muster roll");
        setDescription ("Eight recruits. Arrow keys choose a shield, Return fills an empty one or plays a filled one, Delete dismisses.");
        setWantsKeyboardFocus (true);
        setTooltip ("Your recruits: other voices the army speaks with. Drop recordings on a shield or anywhere on the window, "
                    "or click an empty shield to choose files. Click a recruit to hear it alone, right-click for more. Each soldier takes one recruit's voice.");
        addAndMakeVisible (enlist);
        enlist.setTooltip ("Captures the next phrase on your track (from its first sound to a short pause, up to 12 s) as a new recruit, while your host plays. "
                           "Click again to stop waiting, or to end the take.");
        enlist.onClick = [this] { proc.clickEnlist(); refresh(); };
        startTimerHz (10);
    }
    ~WtMusterRoll() override { stopTimer(); }

    static constexpr int shieldW = 26, shieldH = 30, pitch = 38, x0 = 10, y0 = 18;

    void resized() override { enlist.setBounds (x0 + 8 * pitch + 4, y0 + 4, 76, 24); }

    juce::Rectangle<float> shieldBox (int k) const { return { (float) (x0 + k * pitch), (float) y0, (float) shieldW, (float) shieldH }; }
    juce::Rectangle<float> crossBox (int k) const { auto b = shieldBox (k); return { b.getRight() - 4.0f, b.getY() - 6.0f, 11.0f, 11.0f }; }

    void paint (juce::Graphics& g) override
    {
        g.setColour (wt::brass);
        g.setFont (wt::title (11.0f));
        wt::fitText (g, "THE MUSTER ROLL", 0, 0, 200, 14, juce::Justification::centredLeft);
        {
            const auto h = hint();
            g.setColour (noteFresh() ? wt::text : wt::dim);
            g.setFont (wt::sans (9.5f));
            wt::fitText (g, h, hintX, 0, getWidth() - hintX, 14, juce::Justification::centredLeft);
        }
        for (int k = 0; k < wb::kMaxRecruits; ++k)
        {
            const auto b = shieldBox (k);
            juce::Path sh;
            sh.startNewSubPath (b.getX(), b.getY());
            sh.lineTo (b.getRight(), b.getY());
            sh.lineTo (b.getRight(), b.getY() + b.getHeight() * 0.55f);
            sh.lineTo (b.getCentreX(), b.getBottom());
            sh.lineTo (b.getX(), b.getY() + b.getHeight() * 0.55f);
            sh.closeSubPath();
            const bool has = proc.hasRecruit (k);
            const bool over = hover == k || dropOn == k || (hasKeyboardFocus (false) && focus == k);
            const bool wait = proc.isLoading (k), playing = proc.auditioning() == k;
            if (has)
            {
                const auto c = wt::recruit (k);
                g.setColour (wt::light() ? c.withAlpha (0.25f) : c.withMultipliedBrightness (0.45f));
                g.fillPath (sh);
                g.setColour (c);
                g.strokePath (sh, juce::PathStrokeType (playing ? 2.6f : (over ? 1.8f : 1.2f)));
                g.fillRect (b.getX() + 3.0f, b.getY() + 3.0f, b.getWidth() - 6.0f, 1.6f);
                g.setColour (wt::light() ? wt::text : juce::Colour (0xfff5eee2));
                g.setFont (wt::title (12.0f));
                wt::fitText (g, juce::String (k + 1), b.withTrimmedBottom (b.getHeight() * 0.25f), juce::Justification::centred);
                g.setColour (wt::text);
                g.setFont (wt::sans (9.0f));
                wt::fitText (g, wait ? juce::String ("...") : shortName (proc.recruitName (k)), juce::Rectangle<float> (b.getCentreX() - pitch * 0.5f, b.getBottom() + 1.0f, (float) pitch, 12.0f),
                             juce::Justification::centred);
                if (hover == k && dropOn < 0)
                {
                    const auto x = crossBox (k);
                    g.setColour (wt::panel); g.fillEllipse (x);
                    g.setColour (wt::brass); g.drawEllipse (x, 1.0f);
                    g.drawLine (x.getX() + 3.0f, x.getY() + 3.0f, x.getRight() - 3.0f, x.getBottom() - 3.0f, 1.2f);
                    g.drawLine (x.getRight() - 3.0f, x.getY() + 3.0f, x.getX() + 3.0f, x.getBottom() - 3.0f, 1.2f);
                }
            }
            else
            {
                g.setColour (wt::panel.withAlpha (0.6f));
                g.fillPath (sh);
                g.setColour (over || (dropping && dropOn < 0) || wait ? wt::brass : wt::line);
                const float dash[] = { 3.0f, 2.5f };
                juce::Path dashed;
                juce::PathStrokeType (1.0f).createDashedStroke (dashed, sh, dash, 2);
                g.fillPath (dashed);
                g.setColour (over || (dropping && dropOn < 0) || wait ? wt::brass : wt::dim);
                g.setFont (wt::sans (13.0f));
                wt::fitText (g, wait ? "..." : "+", b.withTrimmedBottom (b.getHeight() * 0.25f), juce::Justification::centred);
                g.setFont (wt::sans (9.0f));
                wt::fitText (g, wait ? "loading" : "drop", juce::Rectangle<float> (b.getCentreX() - pitch * 0.5f, b.getBottom() + 1.0f, (float) pitch, 12.0f), juce::Justification::centred);
            }
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (shieldAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const int k = shieldAt (e.position);
        if (k < 0) return;
        focus = k;
        if (! proc.hasRecruit (k)) { if (! proc.isLoading (k)) choose (k); return; }
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m;
            m.addSectionHeader (proc.recruitName (k));
            m.addItem (1, proc.auditioning() == k ? "Stop" : "Hear it alone");
            m.addItem (2, "Replace...");
            m.addItem (3, "Dismiss");
            juce::Component::SafePointer<WtMusterRoll> self (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (shieldBox (k).toNearestInt())), [self, k] (int res)
            {
                if (self == nullptr) return;
                if (res == 1) self->proc.auditionRecruit (k);
                else if (res == 2) self->choose (k);
                else if (res == 3) self->proc.removeRecruit (k);
            });
            return;
        }
        if (crossBox (k).expanded (3.0f).contains (e.position)) proc.removeRecruit (k);
        else proc.auditionRecruit (k);
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        const int c = key.getKeyCode();
        if (c == juce::KeyPress::leftKey || c == juce::KeyPress::rightKey) { focus = juce::jlimit (0, wb::kMaxRecruits - 1, focus + (c == juce::KeyPress::rightKey ? 1 : -1)); repaint(); return true; }
        if (c == juce::KeyPress::returnKey) { if (proc.hasRecruit (focus)) proc.auditionRecruit (focus); else if (! proc.isLoading (focus)) choose (focus); return true; }
        if ((c == juce::KeyPress::deleteKey || c == juce::KeyPress::backspaceKey) && proc.hasRecruit (focus)) { proc.removeRecruit (focus); return true; }
        return false;
    }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

    // Which shield a drop at p (in this component) lands on; -1: none in particular
    int dropTarget (juce::Point<float> p) const { return shieldAt (p); }
    void setDropping (bool d, int on = -1) { if (d != dropping || on != dropOn) { dropping = d; dropOn = d ? on : -1; repaint(); } }
    void refresh()
    {
        const int e = proc.enlistState();
        enlist.setButtonText (e == 2 ? "RECORDING" : (e == 1 ? "SPEAK NOW" : "ENLIST"));
        enlist.setToggleState (e != 0, juce::dontSendNotification);
        repaint();
    }

private:
    static constexpr int hintX = 122;
    bool noteFresh() const { return proc.recruitNote.isNotEmpty() && juce::Time::getMillisecondCounter() - proc.recruitNoteTime < 5000u; }
    juce::String hint() const
    {
        if (dropping && dropOn >= 0) return proc.hasRecruit (dropOn) ? "Replace " + proc.recruitName (dropOn) : "Recruit " + juce::String (dropOn + 1);
        if (dropping && proc.freeRecruitSlot() < 0) return "The roll is full: drop on the recruit to replace";
        if (noteFresh()) return proc.recruitNote;
        const int e = proc.enlistState();
        if (e != 0 && ! proc.audioRunning()) return e == 1 ? "Press play in your host, then speak" : "Playback stopped: click RECORDING to end the take";
        if (e == 1) return "Listening: the next phrase joins the roll";
        if (e == 2) return "Taking your phrase: it ends at a short pause";
        const int k = hover >= 0 ? hover : (hasKeyboardFocus (false) ? focus : -1);
        if (k >= 0 && proc.hasRecruit (k)) return proc.recruitName (k) + ", " + juce::String (proc.recruitSeconds (k), 1) + " s. Click to hear it";
        if (proc.auditioning() >= 0) return "Hearing " + proc.recruitName (proc.auditioning());
        if (proc.recruitCount() == 0) return "drop voices here: each soldier takes one";
        return {};
    }
    // the start and the end of a long name, which is where files usually differ
    static juce::String shortName (const juce::String& n) { return n.length() <= 9 ? n : n.substring (0, 3) + ".." + n.substring (n.length() - 4); }
    void choose (int k)
    {
        chooser = std::make_unique<juce::FileChooser> ("Recruit voices", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
        juce::Component::SafePointer<WtMusterRoll> self (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                              [self, k] (const juce::FileChooser& fc)
                              {
                                  if (self == nullptr) return;
                                  juce::StringArray paths;
                                  for (auto& f : fc.getResults()) paths.add (f.getFullPathName());
                                  if (! paths.isEmpty()) self->proc.addRecruits (paths, k);
                              });
    }
    int shieldAt (juce::Point<float> p) const
    {
        for (int k = 0; k < wb::kMaxRecruits; ++k)
            if (shieldBox (k).expanded (6.0f, 4.0f).withBottom (shieldBox (k).getBottom() + 13.0f).contains (p) || crossBox (k).contains (p)) return k;
        return -1;
    }
    void setHover (int k) { if (k != hover) { hover = k; setMouseCursor (k >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); repaint(); } }
    void timerCallback() override
    {
        const int e = proc.enlistState();
        const bool busy = e != 0 || noteFresh() || proc.auditioning() >= 0;
        if (e != lastEnlist || busy || wasBusy) { lastEnlist = e; refresh(); }
        wasBusy = busy;
    }

    WarbandAudioProcessor& proc;
    WtTextButton enlist { "ENLIST" };
    std::unique_ptr<juce::FileChooser> chooser;
    int hover = -1, lastEnlist = 0, focus = 0, dropOn = -1;
    bool dropping = false, wasBusy = false;
};

//==============================================================================
class WarbandAudioProcessorEditor : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer, private grimoire::Listener
{
public:
    // 2.0: drop recordings anywhere on the window and they join the muster roll
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int x, int y) override { muster.setDropping (true, dropShield (x, y)); }
    void fileDragMove (const juce::StringArray&, int x, int y) override { muster.setDropping (true, dropShield (x, y)); }
    void fileDragExit (const juce::StringArray&) override { muster.setDropping (false); }
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    int dropShield (int x, int y) { return muster.dropTarget (muster.getLocalPoint (this, juce::Point<int> (x, y)).toFloat()); }

    explicit WarbandAudioProcessorEditor (WarbandAudioProcessor&);
    ~WarbandAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& k) override;

private:
    brand::Hook brandHook { *this };   // a click on the logo / "Audio Summoner" / the version opens the website (Brand.h)
    std::vector<float> snapshot() const;
    void trackUndo();
    void stepUndo (bool back);
    void timerCallback() override;
    void showTab (int index);
    void styleChanged() override;
    juce::Rectangle<int> badgeArea() const;

    WarbandAudioProcessor& proc;
    WtLookAndFeel lnf;
    grimoire::StyleSwitch styleSwitch;
    grimoire::ScopedListener styleListener { *this };

    WtMap map;
    WtPresetBar presetBar;
    WtTextButton bypassButton { "BYPASS" };
    WtTextButton rerollButton { "REROLL VOICES" };
    WtTextButton spaceButton { "CHOOSE A SPACE ..." };
    std::unique_ptr<WtToggleRow> babbleToggle;
    WtMeterBox meters { proc };
    WtOutMeter outMeter { proc };
    WtArrowButton undoButton { false }, redoButton { true };
    WtTextButton licenseButton { "UNLICENSED - ENTER KEY" };
    sk::help::Button helpButton;
    sk::help::TooltipWindow tooltips { this, 650 };
    int quietTicks = 0;

    std::array<std::unique_ptr<WtTextButton>, 6> tabs;
    std::array<WtPage, 6> pages;
    std::vector<std::unique_ptr<WtRow>> rows;
    std::unique_ptr<WtToggleRow> chantToggle;
    std::unique_ptr<WtShapeGrid> shapeGrid;
    WtRow* timingRow = nullptr;
    WtRow* lockRow = nullptr;
    WtRow* groupsRow = nullptr;
    WtRow* bandSpreadRow = nullptr;
    WtRow* lfeRow = nullptr;
    WtRow* wrapRow = nullptr;
    std::unique_ptr<WtToggleRow> headphonesToggle, lockToggle;
    std::unique_ptr<WtRow> footDry, footArmy;   // Dry and Army Level in the footer, always at hand
    WtMusterRoll muster { proc };                // 2.0: the recruits, under the map
    std::unique_ptr<WtRow> recruitsRow, rallyRow, chargeRow;
    std::unique_ptr<WtToggleRow> loopToggle;
    std::vector<std::unique_ptr<WtMiniToggle>> miniToggles;
    std::vector<std::unique_ptr<WtMixCard>> mixCards;
    std::vector<std::unique_ptr<WtToggleRow>> extraToggles;   // Clean Voices, Clean Echo
    std::unique_ptr<juce::ButtonParameterAttachment> bypassAtt;
    int currentTab = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WarbandAudioProcessorEditor)
};

//==============================================================================
// The plugin window: holds the editor at its design size and scales it to
// whatever size you drag the window to (fixed shape, 70 % .. 250 %).
class WarbandScaledEditor : public juce::AudioProcessorEditor
{
public:
    explicit WarbandScaledEditor (WarbandAudioProcessor& p);
    void resized() override;

private:
    WarbandAudioProcessor& proc;
    WarbandAudioProcessorEditor content;
    bool ready = false;
};
