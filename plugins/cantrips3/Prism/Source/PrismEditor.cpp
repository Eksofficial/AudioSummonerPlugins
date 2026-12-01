#include "PrismEditor.h"
#include <algorithm>
#include <cmath>

using namespace prm;

// Prism 1.0.0: the wide Hand (frame 3): the rainy-night plate on the left to right, four cards under it. The look comes from a picture you
// sent (glowing coloured lanes bending at a chord change, a vertical now line, piano keys lit under them, bokeh and rain).

namespace
{
    // the colour of each note (a chord chart's lanes: lavender-white, violet, cyan, pink, orange, ...)
    const juce::Colour kNote[12] =
    {
        juce::Colour (0xffe8e2ff), juce::Colour (0xff9a8cff), juce::Colour (0xff6f9bff), juce::Colour (0xff4fd8ff), juce::Colour (0xff6fe8c8), juce::Colour (0xff9be88a),
        juce::Colour (0xffe8e070), juce::Colour (0xffffb44f), juce::Colour (0xffff8f6a), juce::Colour (0xffff6fb5), juce::Colour (0xffd078ff), juce::Colour (0xffb8c4ff)
    };
    const char* const kNoteName[12] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };

    void prismPalette()
    {
        skc::grimoireAccent() = { juce::Colour (0xffb8a8ff), juce::Colour (0xffeef0ff), juce::Colour (0xff8f98c8), juce::Colour (0xff0b0e22) };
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

    // ---- the pictures on the cards
    void artTime (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv)
    {
        const float t = juce::jlimit (0.0f, 1.0f, std::log2 (juce::jmax (10.0f, pv (pTime)) / 10.0f) / 7.65f);
        const float x0 = r.getX() + 10.0f, w = r.getWidth() - 20.0f, y = r.getCentreY();
        g.setColour (skc::border);
        g.drawLine (x0, y, x0 + w, y, 1.2f);
        for (int k = 0; k < 4; ++k)
        {
            const float x = x0 + 6.0f + (w - 12.0f) * (float) k * (0.18f + 0.82f * t) / 3.0f;
            g.setColour (kNote[(k * 3) % 12].withAlpha (1.0f - 0.2f * (float) k));
            g.fillEllipse (x - 4.0f, y - 4.0f, 8.0f, 8.0f);
        }
    }

    void artLoop (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv)
    {
        const float fb = pv (pFeedback) * 0.01f, tone = pv (pTone) * 0.01f;
        const float x0 = r.getX() + 8.0f, w = r.getWidth() - 16.0f, base = r.getBottom() - 8.0f, hgt = r.getHeight() - 18.0f;
        for (int k = 0; k < 7; ++k)
        {
            const float a = std::pow (fb, (float) k), h = hgt * a * (tone < 0.0f ? 1.0f - 0.06f * (float) k * -tone : 1.0f);
            g.setColour (kNote[(k * 2) % 12].withAlpha (0.35f + 0.6f * a));
            g.fillRoundedRectangle (x0 + (float) k * (w / 7.0f), base - h, w / 7.0f - 4.0f, h, 2.0f);
        }
    }

    void artCrystal (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv)
    {
        const float c = pv (pCrystal) * 0.01f, gr = juce::jlimit (0.0f, 1.0f, pv (pGrain) / 500.0f);
        const float x0 = r.getX() + 10.0f, w = r.getWidth() - 20.0f, y = r.getCentreY(), h = r.getHeight() * 0.32f;
        const int n = 3 + juce::roundToInt (4.0f * (1.0f - gr));
        for (int i = 0; i < n; ++i)
        {
            const float xa = x0 + w * (float) i / (float) n, xb = x0 + w * (float) (i + 1) / (float) n - 3.0f;
            g.setColour (kNote[(i * 4) % 12].withAlpha (0.8f));
            juce::Path p;
            p.startNewSubPath (xa, y + h * (c > 0.5f ? -0.2f : 0.9f) * (i % 2 ? 1.0f : -1.0f) * 0.2f);
            p.lineTo (c > 0.5f ? xb : xa, y - h);
            p.lineTo (c > 0.5f ? xa : xb, y + h);
            g.strokePath (p, juce::PathStrokeType (1.5f));
        }
    }

    void artOut (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float mix = pv (pMix) * 0.01f, duck = pv (pDuck) * 0.01f;
        const float x0 = r.getX() + 12.0f, w = r.getWidth() - 24.0f, base = r.getBottom() - 8.0f, hgt = r.getHeight() - 18.0f;
        const float dryH = hgt * juce::jmin (1.0f, 2.0f * (1.0f - mix)), wetH = hgt * juce::jmin (1.0f, 2.0f * mix) * (v != nullptr ? v->duckGain : 1.0f - 0.0f * duck);
        g.setColour (skc::text.withAlpha (0.8f));  g.fillRoundedRectangle (x0 + w * 0.15f, base - dryH, w * 0.28f, dryH, 2.0f);
        g.setColour (kNote[3].withAlpha (0.9f));   g.fillRoundedRectangle (x0 + w * 0.57f, base - wetH, w * 0.28f, wetH, 2.0f);
    }
}

juce::AudioProcessorEditor* PrismTraits::createEditor (sk::SkProcessorBase& p)
{
    prismPalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<PrismEditor> (static_cast<PrismProcessor&> (p));
}

//==============================================================================
PrismMap::PrismMap (PrismProcessor& p) : MapBase (p), typed (p)
{
    juce::Random rnd (4417);
    for (auto& b : bokeh) b = { rnd.nextFloat() * 860.0f, rnd.nextFloat() * 212.0f, 8.0f + rnd.nextFloat() * 26.0f, 0.08f + rnd.nextFloat() * 0.14f, rnd.nextFloat(), (rnd.nextFloat() - 0.5f) * 0.12f };
    for (auto& r : rain) r = { rnd.nextFloat() * 900.0f, rnd.nextFloat() * 212.0f, 8.0f + rnd.nextFloat() * 14.0f, 40.0f + rnd.nextFloat() * 60.0f };
}

void PrismMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    t += 1.0f / 30.0f;
    inSm += (view.inLevel - inSm) * 0.35f;
    wetSm += (view.wetLevel - wetSm) * 0.25f;
    if (lastHits >= 0 && view.hits != lastHits) pulses.push_back ({ 0.0f });
    lastHits = view.hits;
    const float D = juce::jmax (0.01f, view.timeMs * 0.001f);
    for (auto& p : pulses) p.age += 1.0f / 30.0f;
    pulses.erase (std::remove_if (pulses.begin(), pulses.end(), [D] (const Pulse& p) { return p.age > D * 8.0f; }), pulses.end());
    if (pulses.size() > 12) pulses.erase (pulses.begin());
    for (auto& b : bokeh) { b.x += b.dx; if (b.x < -30.0f) b.x = 890.0f; if (b.x > 890.0f) b.x = -30.0f; }
    for (auto& r : rain) { r.y += r.speed / 30.0f; r.x -= r.speed * 0.18f / 30.0f; if (r.y > 215.0f) { r.y = -r.len; r.x = std::fmod (r.x * 7.31f + 913.0f, 900.0f); } if (r.x < -10.0f) r.x += 900.0f; }
    repaint();
}

void PrismMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const juce::Rectangle<float> all (0.0f, 0.0f, 860.0f, 212.0f);
    {
        juce::ColourGradient bg (juce::Colour (0xff0d1230), 0.0f, 0.0f, juce::Colour (0xff060814), 0.0f, 212.0f, false);
        g.setGradientFill (bg);
        g.fillRect (all);
    }
    for (const auto& b : bokeh)
    {
        const auto c = kNote[(int) (b.hue * 12.0f) % 12].withAlpha (b.a * (0.7f + 0.3f * std::sin (t * 0.6f + b.hue * 9.0f)));
        juce::ColourGradient grad (c, b.x, b.y, c.withAlpha (0.0f), b.x + b.r, b.y, true);
        g.setGradientFill (grad);
        g.fillEllipse (b.x - b.r, b.y - b.r, b.r * 2.0f, b.r * 2.0f);
    }
    g.setColour (juce::Colour (0xffb8c8ff).withAlpha (0.14f));
    for (const auto& r : rain) g.drawLine (r.x, r.y, r.x + r.len * 0.18f, r.y + r.len, 0.8f);

    const float pitch = param (pPitch), crystal = param (pCrystal) * 0.01f, fb = haveView ? juce::jmax (view.fb, 0.0f) : param (pFeedback) * 0.01f;
    const bool frozen = haveView ? view.frozen : param (pFreeze) > 0.5f;
    const float D = haveView ? view.timeMs : param (pTime);
    const float nowX = 300.0f, sp = 38.0f + 40.0f * juce::jlimit (0.0f, 1.0f, std::log2 (juce::jmax (60.0f, D) / 60.0f) / 5.06f);
    const float cy = 98.0f;
    auto yOf = [&] (int k) { return cy - juce::jlimit (-1.0f, 1.0f, (float) k * pitch / 30.0f) * 62.0f; };
    auto xOf = [&] (int k) { return nowX + (float) k * sp; };
    auto noteOf = [&] (int k) { return (((int) std::lround ((double) k * (double) pitch) % 12) + 12) % 12; };
    auto colOf = [&] (int k) { return pitch == 0.0f ? kNote[(k * 3 + 1) % 12].interpolatedWith (kNote[0], 0.25f) : kNote[noteOf (k)]; };
    auto gainOf = [&] (int k) { return frozen ? 1.0f : std::pow (juce::jlimit (0.0f, 1.0f, fb), (float) k); };

    // the now line, and the next repeat's
    g.setColour (juce::Colour (0xffe8e8ff).withAlpha (0.45f));
    g.drawLine (nowX, 36.0f, nowX, 160.0f, 1.0f);
    g.setColour (juce::Colour (0xffe8e8ff).withAlpha (0.16f));
    g.drawLine (xOf (1), 52.0f, xOf (1), 160.0f, 1.0f);

    // the sound you play: smears of light running into the now line
    {
        const float lv = juce::jlimit (0.0f, 1.0f, inSm * 1.3f);
        const float ys[3] = { yOf (0) - 11.0f, yOf (0), yOf (0) + 11.0f };
        for (int i = 0; i < 3; ++i)
        {
            const auto c = kNote[(i * 5) % 12];
            juce::ColourGradient grad (c.withAlpha (0.0f), 214.0f, ys[i], c.withAlpha (0.25f + 0.65f * lv), nowX, ys[i], false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (214.0f, ys[i] - 2.5f, nowX - 214.0f, 5.0f, 2.5f);
        }
    }

    // the lanes: the repeats, bending where the pitch steps
    for (int k = 0; k < 8; ++k)
    {
        const float a = gainOf (k);
        const auto c = colOf (k);
        if (k < 7)
        {
            const float x0 = xOf (k), x1 = xOf (k + 1), y0 = yOf (k), y1 = yOf (k + 1), mid = 0.5f * (x0 + x1);
            juce::Path p;
            p.startNewSubPath (x0, y0);
            p.cubicTo (mid, y0, mid, y1, x1, y1);
            g.setColour (c.withAlpha (0.12f * a)); g.strokePath (p, juce::PathStrokeType (7.0f));
            g.setColour (c.withAlpha (0.55f * a)); g.strokePath (p, juce::PathStrokeType (1.4f));
        }
        const float x = xOf (k), y = yOf (k), gr = 6.0f + 9.0f * a;
        juce::ColourGradient glow (c.withAlpha (0.7f * a), x, y, c.withAlpha (0.0f), x + gr * 1.6f, y, true);
        g.setGradientFill (glow);
        g.fillEllipse (x - gr * 1.6f, y - gr * 1.6f, gr * 3.2f, gr * 3.2f);
        g.setColour (juce::Colours::white.withAlpha (0.35f + 0.6f * a));
        g.fillEllipse (x - 2.8f, y - 2.8f, 5.6f, 5.6f);
        if (crystal > 0.05f && k > 0)
        {
            // a reversed grain: a little saw that leans backwards
            const float h = 9.0f * crystal;
            g.setColour (c.withAlpha (0.8f * a * crystal));
            juce::Path s;
            s.startNewSubPath (x + 9.0f, y - h); s.lineTo (x + 9.0f, y + h); s.lineTo (x + 15.0f, y - h);
            g.strokePath (s, juce::PathStrokeType (1.2f));
        }
    }

    // a pulse for every time you play: it runs along the lanes at the speed of the repeats
    if (haveView)
        for (const auto& p : pulses)
        {
            const float u = p.age / juce::jmax (0.01f, D * 0.001f);
            const int k = juce::jlimit (0, 6, (int) u);
            const float f = u - (float) k, mid = 0.5f * (xOf (k) + xOf (k + 1));
            const float x = xOf (k) + (xOf (k + 1) - xOf (k)) * f;
            const float tt = f, y0 = yOf (k), y1 = yOf (k + 1);
            const float y = (1 - tt) * (1 - tt) * (1 - tt) * y0 + 3 * (1 - tt) * (1 - tt) * tt * y0 + 3 * (1 - tt) * tt * tt * y1 + tt * tt * tt * y1;
            juce::ignoreUnused (mid);
            const float a = gainOf (k) * (1.0f - 0.1f * u);
            const auto c = colOf (k + 1);
            juce::ColourGradient glow (c.withAlpha (0.9f * a), x, y, c.withAlpha (0.0f), x + 14.0f, y, true);
            g.setGradientFill (glow); g.fillEllipse (x - 14.0f, y - 14.0f, 28.0f, 28.0f);
        }

    // what the pitch does, in the style of a chord chart
    {
        const int pi = (int) std::lround ((double) pitch);
        g.setColour (juce::Colour (0xffeef0ff));
        g.setFont (skc::title (28.0f));
        g.drawText ((frozen ? juce::String ("HELD") : (pi == 0 ? juce::String ("PLAIN") : (pi > 0 ? "+" : "") + juce::String (pitch, pi == (int) pitch ? 0 : 1) + " st")),
                    juce::Rectangle<float> (nowX + 20.0f, 6.0f, 190.0f, 34.0f), juce::Justification::centredLeft, false);
        g.setFont (skc::sans (10.0f)); g.setColour (juce::Colour (0xff8f98c8));
        g.drawText (crystal > 0.5f ? "PER REPEAT  .  REVERSED GRAINS" : "PER REPEAT", juce::Rectangle<float> (nowX + 200.0f, 14.0f, 230.0f, 14.0f), juce::Justification::centredLeft, false);
        g.setFont (skc::title (13.0f));
        float x = nowX + 20.0f;
        for (int k = 0; k < 6; ++k)
        {
            g.setColour (kNote[noteOf (k)].withAlpha (0.35f + 0.65f * gainOf (k)));
            g.drawText (kNoteName[noteOf (k)], juce::Rectangle<float> (x, 40.0f, 34.0f, 16.0f), juce::Justification::centredLeft, false);
            x += 36.0f;
        }
    }

    // the keys at the foot: two octaves from C, lit for the notes the repeats walk through
    {
        const float kx = 330.0f, kw = 22.0f, ky = 172.0f, kh = 32.0f;
        static const bool white[12] = { true, false, true, false, true, true, false, true, false, true, false, true };
        std::array<int, 12> lit {}; lit.fill (-1);
        for (int k = 5; k >= 0; --k) lit[(size_t) noteOf (k)] = k;
        int wi = 0;
        auto keyX = [&] (int idx) -> float
        {
            int w = 0; for (int i = 0; i < idx; ++i) if (white[i % 12]) ++w;
            return kx + (float) w * kw - (white[idx % 12] ? 0.0f : kw * 0.3f);
        };
        for (int idx = 0; idx < 24; ++idx)
        {
            if (! white[idx % 12]) continue;
            const float x = kx + (float) wi * kw; ++wi;
            g.setColour (juce::Colour (0xff1a1f3a)); g.fillRect (x, ky, kw - 1.0f, kh);
            const int k = lit[(size_t) (idx % 12)];
            if (k >= 0)
            {
                const auto c = kNote[(size_t) (idx % 12)];
                const float a = (idx < 12 ? 1.0f : 0.45f) * (0.45f + 0.55f * gainOf (k));
                g.setColour (c.withAlpha (a)); g.fillRect (x, ky + kh * 0.35f, kw - 1.0f, kh * 0.65f);
                juce::ColourGradient gl (c.withAlpha (0.4f * a), x + kw * 0.5f, ky, c.withAlpha (0.0f), x + kw * 0.5f, ky - 16.0f, false);
                g.setGradientFill (gl); g.fillRect (x - 4.0f, ky - 16.0f, kw + 7.0f, 16.0f);
            }
        }
        for (int idx = 0; idx < 24; ++idx)
        {
            if (white[idx % 12]) continue;
            const float x = keyX (idx) - kw * 0.0f - 0.5f * kw * 0.0f + kw * 0.0f;
            g.setColour (juce::Colour (0xff080a18)); g.fillRect (x - 0.5f * 0.0f, ky, kw * 0.62f, kh * 0.62f);
            const int k = lit[(size_t) (idx % 12)];
            if (k >= 0)
            {
                g.setColour (kNote[(size_t) (idx % 12)].withAlpha ((idx < 12 ? 1.0f : 0.45f) * (0.5f + 0.5f * gainOf (k))));
                g.fillRect (x, ky + kh * 0.28f, kw * 0.62f, kh * 0.34f);
            }
        }
    }
    endClip (g);
}

//==============================================================================
PrismEditor::PrismEditor (PrismProcessor& p)
    : Editor (p, { "Pri", "sm", "echoes that change as they go",
                   "PRISM", "DELAY AND CRYSTALLIZER", { "ECHO" }, sk::ui::Emblem::gem, 3, "BOOK III", 3, 4 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();

    // ---- the plate (860 x 212): the Note list and the two switches on the left, the lanes over the rest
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
    syncButton = toggleButton ("TEMPO SYNC", pSync, { 12, 8, 188, 28 });
    divCaption = plate (std::make_unique<Caption> ("NOTE"), { 16, 42, 120, 18 });
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pDiv, 2);
        cg->setListStyle (true);
        cg->setTooltip (proc.paramHelp (pDiv));
        divGrid = plate (std::move (cg), { 12, 60, 188, 24 * 5 });
    }
    freezeButton = toggleButton ("FREEZE", pFreeze, { 12, 184, 188, 26 });

    // ---- the four cards
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            if (which == 0) artTime (g, box, pv);
            else if (which == 1) artLoop (g, box, pv);
            else if (which == 2) artCrystal (g, box, pv);
            else artOut (g, box, pv, v);
        });
    };

    wideCard (0, "I TIME", "how long between repeats", art (0));
    timeRow = row (0, pTime, "Time");
    row (0, pWobble, "Wobble");
    row (0, pSpread, "Spread");

    wideCard (0, "II THE LOOP", "what each repeat becomes", art (1));
    row (0, pFeedback, "Feedback");
    row (0, pPitch, "Pitch");
    row (0, pTone, "Tone");

    wideCard (0, "III CRYSTAL", "reversed grains", art (2));
    row (0, pCrystal, "Crystal");
    row (0, pGrain, "Grain");

    wideCard (0, "IV THE OUTPUT", "duck, mix and level", art (3));
    row (0, pDuck, "Duck");
    row (0, pMix, "Mix");
    row (0, pOutput, "Output");
    row (0, pCeiling, "Ceiling");

    finish();
}

void PrismEditor::tick()
{
    const bool sync = typed.getParam (pSync) > 0.5f;
    if (syncButton != nullptr) syncButton->setToggleState (sync, juce::dontSendNotification);
    if (freezeButton != nullptr) freezeButton->setToggleState (typed.getParam (pFreeze) > 0.5f, juce::dontSendNotification);
    // Note only counts with Tempo Sync on; Time only counts with it off
    if (divGrid != nullptr) divGrid->setAlpha (sync ? 1.0f : 0.35f);
    if (divCaption != nullptr) divCaption->setAlpha (sync ? 1.0f : 0.45f);
    if (timeRow != nullptr) timeRow->setDimmed (sync, "Tempo Sync is on: Note sets it");
}

void PrismEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("TIME");
    values.add (map.hasView() ? juce::String (juce::roundToInt (map.currentView().timeMs)) + " ms" : juce::String ("380 ms"));
    labels.add ("PITCH");
    values.add (fmt (pPitch));
    rightLabel = "STATE";
    rightValue = typed.getParam (pFreeze) > 0.5f ? "frozen" : (typed.getParam (pCrystal) > 50.0f ? "crystal" : "echo");
}
