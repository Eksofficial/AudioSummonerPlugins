#include "AshesEditor.h"
#include <algorithm>
#include <chrono>
#include <cmath>

using namespace ash;
using namespace ash::ui;

namespace
{
    // Embers and gold leaf on soot; page B in ash
    const juce::Colour kAccent (0xffd9913f), kAccentHi (0xfff2c27a), kSecond (0xffbdb5a8), kGlow (0xff2a1408);
    const juce::Colour kAsh (0xffb9c0c6);      // page B, beside the gold of page A
    const juce::Colour kEmber (0xffe0582a), kFrost (0xffcfe6f2), kInk (0xff120d0a);
    constexpr float kTwoPi = juce::MathConstants<float>::twoPi;

    void ashesPalette()
    {
        skc::classic() = { juce::Colour (0xff141110), juce::Colour (0xff1c1816), juce::Colour (0xff201a16), juce::Colour (0xff3a302a),
                           juce::Colour (0xff4b3f36), juce::Colour (0xffe8ddcf), juce::Colour (0xff9e9182), kAccent,
                           juce::Colour (0xffa9b2b9), juce::Colour (0xffc4573a), juce::Colour (0xff3e3a30), juce::Colour (0xfffff1c8),
                           kAccentHi, juce::Colour (0xff1c1816), juce::Colour (0xff4a3624) };
        skc::grimoireAccent() = { kAccent, kAccentHi, kSecond, kGlow };
    }

    juce::Colour slotColour (int s) { return s == 0 ? kAccent : kAsh; }
    juce::Font capFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.18f); }
    juce::Font smallCap (float h) { return (grimoire::on() ? grimoire::display (h) : skc::title (h * 0.8f)).withExtraKerningFactor (0.16f); }
    int choiceOf (const sk::SkProcessorBase& p, int param) { return (int) std::lround (p.getParam (param)); }
    float rnd() { return juce::Random::getSystemRandom().nextFloat(); }

    // ink on the page: transparent, then soot-red, the slot's colour, bone at the loudest
    juce::Colour inkFor (int slot, int v)
    {
        const float x = (float) v / 255.0f;
        const juce::Colour c = slotColour (slot);
        if (x < 0.35f) return kEmber.darker (1.6f).withAlpha (x / 0.35f * 0.55f);
        if (x < 0.75f) return kEmber.darker (1.6f).interpolatedWith (c, (x - 0.35f) / 0.4f).withAlpha (0.55f + (x - 0.35f));
        return c.interpolatedWith (juce::Colour (0xfffff3dc), (x - 0.75f) / 0.25f);
    }

    // a candle flame: a teardrop at p, of height h
    void flame (juce::Graphics& g, juce::Point<float> p, float h, float flick, juce::Colour c, float alpha)
    {
        if (alpha < 0.01f) return;
        g.setGradientFill (juce::ColourGradient (c.withAlpha (0.45f * alpha), p.x, p.y, c.withAlpha (0.0f), p.x + h * 1.6f, p.y, true));
        g.fillEllipse (p.x - h * 1.6f, p.y - h * 1.6f, h * 3.2f, h * 3.2f);
        juce::Path f;
        const float w = h * 0.32f, tip = h * (1.0f + 0.15f * flick);
        f.startNewSubPath (p.x, p.y - tip);
        f.cubicTo (p.x + w * 1.2f, p.y - tip * 0.45f, p.x + w, p.y + h * 0.25f, p.x, p.y + h * 0.3f);
        f.cubicTo (p.x - w, p.y + h * 0.25f, p.x - w * 1.2f, p.y - tip * 0.45f, p.x + flick * w * 0.4f, p.y - tip);
        g.setColour (kAccentHi.withAlpha (alpha));
        g.fillPath (f);
        g.setColour (juce::Colours::white.withAlpha (0.7f * alpha));
        g.fillEllipse (p.x - w * 0.35f, p.y - h * 0.1f, w * 0.7f, h * 0.35f);
    }

    // a torn edge from top to bottom at x, its teeth seeded so it stays still
    juce::Path tear (juce::Rectangle<float> r, float x, bool closeLeft)
    {
        juce::Path p;
        juce::Random rr (1913);
        const int n = 14;
        p.startNewSubPath (closeLeft ? r.getX() : r.getRight(), r.getY());
        p.lineTo (x, r.getY());
        for (int i = 1; i <= n; ++i)
            p.lineTo (x + (rr.nextFloat() - 0.5f) * 7.0f, r.getY() + r.getHeight() * (float) i / (float) n);
        p.lineTo (closeLeft ? r.getX() : r.getRight(), r.getBottom());
        p.closeSubPath();
        return p;
    }

    void frost (juce::Graphics& g, juce::Rectangle<float> r, float amount, float t)
    {
        if (amount < 0.01f) return;
        g.setColour (kFrost.withAlpha (0.08f * amount));
        g.fillRect (r);
        juce::Random rr (77);
        for (int i = 0; i < 26; ++i)
        {
            const int side = i % 4;
            float x = r.getX() + rr.nextFloat() * r.getWidth(), y = r.getY() + rr.nextFloat() * r.getHeight();
            if (side == 0) y = r.getY() + rr.nextFloat() * 10.0f;
            else if (side == 1) y = r.getBottom() - rr.nextFloat() * 10.0f;
            else if (side == 2) x = r.getX() + rr.nextFloat() * 10.0f;
            else x = r.getRight() - rr.nextFloat() * 10.0f;
            const float s = 2.5f + rr.nextFloat() * 4.5f, a = rr.nextFloat() * 1.0f + t * 0.05f;
            g.setColour (kFrost.withAlpha (0.55f * amount));
            for (int k = 0; k < 3; ++k)
            {
                const float ang = a + (float) k * juce::MathConstants<float>::pi / 3.0f;
                g.drawLine (x - std::cos (ang) * s, y - std::sin (ang) * s, x + std::cos (ang) * s, y + std::sin (ang) * s, 0.8f);
            }
        }
    }

    juce::String noteName (int m)
    {
        static const char* const n[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        return juce::String (n[((m % 12) + 12) % 12]) + juce::String (m / 12 - 1);
    }

    float rowOfHz (double hz) { return (float) juce::jlimit (0.0, (double) kPicRows, picRowPos (hz)) / (float) kPicRows; }

    //==========================================================================
    class Caption : public juce::Component
    {
    public:
        Caption (const juce::String& t, std::function<juce::String()> v = {}) : text (t), value (std::move (v)) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            const auto f = capFont();
            g.setColour (skc::brass);
            g.setFont (f);
            g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
            if (! value) return;
            shown = value();
            const int x = (int) std::ceil (juce::GlyphArrangement::getStringWidth (f, text)) + 8;
            g.setColour (skc::text);
            g.setFont (grimoire::on() ? grimoire::display (13.0f) : skc::sans (10.5f));
            g.drawFittedText (shown, x, 0, getWidth() - x, getHeight(), juce::Justification::centredLeft, 1, 0.8f);
        }
    private:
        juce::String text, shown;
        std::function<juce::String()> value;
    };

    class Gear : public juce::Button
    {
    public:
        Gear() : juce::Button ("Settings") { setTooltip ("Auto Root and Root, how MIDI plays Ashes, and the card effects."); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto c = getLocalBounds().toFloat().getCentre();
            g.setColour (down ? skc::text : (over ? skc::text.withAlpha (0.9f) : skc::brass));
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i / 8.0f * kTwoPi;
                g.drawLine (c.x + 6.0f * std::sin (a), c.y - 6.0f * std::cos (a), c.x + 9.0f * std::sin (a), c.y - 9.0f * std::cos (a), 2.4f);
            }
            g.drawEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f, 1.6f);
            g.drawEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f, 1.2f);
        }
    };

    // One card's controls under its picture: a dial, then stacked rows, an optional note (as in Pestilence).
    class CardBody : public juce::Component
    {
    public:
        static constexpr int knobH = 78, rowH = 27, adv = 30;
        CardBody (sk::SkProcessorBase& p, int dialParam, const juce::String& dialLabel = {})
        {
            knob = std::make_unique<sk::ui::Knob> (p, dialParam, dialLabel);
            addAndMakeVisible (*knob);
        }
        template <class C> C* add (std::unique_ptr<C> c)
        {
            auto* raw = c.get();
            if (auto* r = dynamic_cast<sk::ui::Row*> (static_cast<juce::Component*> (raw))) r->setStacked (true);
            addAndMakeVisible (*raw);
            items.push_back (std::unique_ptr<juce::Component> (c.release()));
            return raw;
        }
        void setNote (const juce::String& t) { note = std::make_unique<sk::ui::Note> (t); addAndMakeVisible (*note); }
        int heightNeeded (int w) const
        {
            int h = knobH + (int) items.size() * adv;
            if (note != nullptr) h += note->heightFor (w) + 2;
            return h;
        }
        void resized() override
        {
            knob->setBounds (0, 0, getWidth(), knobH);
            int y = knobH;
            for (auto& c : items) { c->setBounds (0, y, getWidth(), rowH); y += adv; }
            if (note != nullptr) note->setBounds (0, y + 2, getWidth(), juce::jmax (0, juce::jmin (note->heightFor (getWidth()), getHeight() - y - 2)));
        }
    private:
        std::unique_ptr<sk::ui::Knob> knob;
        std::vector<std::unique_ptr<juce::Component>> items;
        std::unique_ptr<sk::ui::Note> note;
    };

    //==========================================================================
    class SettingsPanel : public juce::Component
    {
    public:
        explicit SettingsPanel (sk::SkProcessorBase& p)
        {
            autoRoot = std::make_unique<sk::ui::ToggleRow> (p, pRootAuto, "Auto Root");
            root = std::make_unique<sk::ui::Row> (p, pRoot, "Root");
            autoRoot->setBounds (14, 30, 272, 22);
            root->setBounds (14, 56, 272, 22);
            addAndMakeVisible (*autoRoot);
            addAndMakeVisible (*root);
            midi = std::make_unique<sk::ui::Note> (AshesTraits::fx ? "Route MIDI to this effect and Notes on the AFTERIMAGE page says what it does. Tune: held notes pull the "
                                                   "tones onto them. Play: each note plays the snapshot, middle C as it is. Pages: notes play the two pages as in "
                                                   "Ashes, into the same afterimage. The sustain pedal holds and the pitch wheel bends the image two semitones."
                                                                   : "MIDI on any channel. Every note plays the likeness at its pitch; with Auto Root on, the note of the "
                                                   "sound's own pitch plays it as recorded. The sustain pedal holds, the pitch wheel bends two semitones "
                                                   "and the mod wheel adds to the Drift. Press the illumination in the middle to hear it without a keyboard.");
            const int mh = midi->heightFor (272);
            midi->setBounds (14, 112, 272, mh);
            addAndMakeVisible (*midi);
            const int y = 112 + mh + 12;
            for (int i = 0; i < 2; ++i)
            {
                auto& b = keys[(size_t) i];
                b = std::make_unique<sk::ui::TextButton> (i == 0 ? "COPY" : "PASTE");
                b->setTooltip (i == 0 ? "Copies everything (settings, sounds, painting, a held picture) to the clipboard, to paste into another Ashes or Ashes FX."
                                      : "Puts a setup copied from Ashes or Ashes FX in place of this one.");
                b->setBounds (14 + i * 140, y + 22, 132, 26);
                addAndMakeVisible (*b);
            }
            keys[0]->onClick = [&p, this] { juce::MemoryBlock mb; p.getStateInformation (mb); juce::SystemClipboard::copyTextToClipboard ("ASHES:" + mb.toBase64Encoding()); keys[0]->setButtonText ("COPIED"); };
            keys[1]->onClick = [&p, this]
            {
                const auto text = juce::SystemClipboard::getTextFromClipboard().trim();
                juce::MemoryBlock mb;
                const bool ok = text.startsWith ("ASHES:") && mb.fromBase64Encoding (text.substring (6)) && juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()) != nullptr;
                if (ok) p.setStateInformation (mb.getData(), (int) mb.getSize());
                keys[1]->setButtonText (ok ? "PASTED" : "NOTHING COPIED");
            };
            copyY = y;
            setSize (300, y + 60);
            sk::motion::decorateSliders (*this);
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (skc::brass);
            g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.15f));
            g.drawText ("TUNING THE PAGES", 14, 8, 272, 16, juce::Justification::centredLeft, false);
            g.drawText ("PLAYING IT FROM MIDI", 14, 90, 272, 16, juce::Justification::centredLeft, false);
            g.drawText (AshesTraits::fx ? "TO ASHES AND BACK" : "TO ASHES FX AND BACK", 14, copyY, 272, 16, juce::Justification::centredLeft, false);
        }
    private:
        std::unique_ptr<sk::ui::ToggleRow> autoRoot;
        std::unique_ptr<sk::ui::Row> root;
        std::unique_ptr<sk::ui::Note> midi;
        std::array<std::unique_ptr<sk::ui::TextButton>, 2> keys; int copyY = 0;
    };

    //==========================================================================
    // the small pictures at the top of the cards, live
    void drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box, const sk::SkProcessorBase& p, const Dsp::View& v)
    {
        auto prm = [&] (int i) { return p.getParam (i); };
        const auto r = box.reduced (8.0f, 6.0f);
        const juce::Colour gold = skc::brass, ink = skc::text.withAlpha (0.75f), dim = skc::dim.withAlpha (0.6f);
        g.setColour (dim);
        switch (which)
        {
            case 0:   // the reading: a line of the sound, the Start ribbon, the loop, the direction
            {
                const float y = r.getCentreY();
                g.drawLine (r.getX(), y, r.getRight(), y, 1.0f);
                const int end = choiceOf (p, pEnd);
                if (end >= endLoop)
                {
                    const float a = r.getX() + r.getWidth() * prm (pLoopFrom) * 0.01f, b = r.getX() + r.getWidth() * prm (pLoopTo) * 0.01f;
                    g.setColour (gold.withAlpha (0.25f));
                    g.fillRect (juce::Rectangle<float> (juce::jmin (a, b), y - 8.0f, std::abs (b - a), 16.0f));
                    g.setColour (gold);
                    g.drawLine (a, y - 10.0f, a, y + 10.0f, 1.4f);
                    g.drawLine (b, y - 10.0f, b, y + 10.0f, 1.4f);
                }
                const float sx = r.getX() + r.getWidth() * prm (pStart) * 0.01f;
                juce::Path rib; rib.addTriangle (sx - 4.0f, r.getY(), sx + 4.0f, r.getY(), sx, r.getY() + 9.0f);
                g.setColour (kEmber); g.fillPath (rib);
                g.drawLine (sx, r.getY() + 8.0f, sx, y + 6.0f, 1.2f);
                const float sp = prm (pSpeed) * 0.01f;
                if (prm (pFreeze) > 0.5f) frost (g, r, 1.0f, 0.0f);
                else if (std::abs (sp) > 0.005f)
                {
                    const float dir = sp > 0 ? 1.0f : -1.0f, len = juce::jlimit (8.0f, 40.0f, 10.0f * std::abs (sp));
                    juce::Path ar; ar.startNewSubPath (sx, y + 12.0f); ar.lineTo (sx + dir * len, y + 12.0f);
                    g.setColour (ink); g.strokePath (ar, juce::PathStrokeType (1.4f));
                    juce::Path h; h.addTriangle (sx + dir * (len + 5.0f), y + 12.0f, sx + dir * len, y + 9.0f, sx + dir * len, y + 15.0f);
                    g.fillPath (h);
                }
                break;
            }
            case 1:   // the pitch: a staff and the note it moves to
            {
                for (int i = 0; i < 5; ++i) { const float y = r.getY() + 4.0f + (float) i * 5.0f; g.drawLine (r.getX(), y, r.getRight(), y, 0.7f); }
                const float semis = prm (pPitch) + prm (pFine) * 0.01f;
                const float y0 = r.getY() + 14.0f, y1 = y0 - semis * 1.1f;
                g.setColour (dim); g.fillEllipse (r.getCentreX() - 22.0f, y0 - 3.0f, 8.0f, 6.0f);
                g.setColour (gold); g.fillEllipse (r.getCentreX() + 10.0f, y1 - 3.0f, 8.0f, 6.0f);
                g.drawLine (r.getCentreX() - 13.0f, y0, r.getCentreX() + 9.0f, y1, 1.0f);
                // the formant: a vowel arch that moves apart from the note
                const float fy = r.getBottom() - 3.0f - prm (pFormant) * 0.5f;
                juce::Path a; a.startNewSubPath (r.getX() + 8.0f, r.getBottom()); a.quadraticTo (r.getCentreX(), fy - 6.0f, r.getRight() - 8.0f, r.getBottom());
                g.setColour (kEmber.withAlpha (0.8f)); g.strokePath (a, juce::PathStrokeType (1.3f));
                break;
            }
            case 2:   // the gilding: partial bars, pulled onto the series or pushed off it by Prism, their breath beside
            {
                const int n = juce::jlimit (2, 24, (int) prm (pPartials) / 4);
                const float pr = prm (pPrism) * 0.01f;
                for (int k = 1; k <= n; ++k)
                {
                    float x = std::log2 ((float) k) / std::log2 ((float) n + 1.0f);
                    x += pr * 0.03f * std::sin ((float) k * 2.3f);
                    const float xx = r.getX() + juce::jlimit (0.0f, 1.0f, x) * r.getWidth();
                    const float h = r.getHeight() * 0.9f / std::sqrt ((float) k);
                    g.setColour (gold.withAlpha (0.85f));
                    g.fillRect (xx - 1.0f, r.getBottom() - h, 2.0f, h);
                }
                const float nz = prm (pNoise) * 0.005f;
                juce::Random rr (5);
                g.setColour (skc::text.withAlpha (0.35f * nz));
                for (int i = 0; i < 60; ++i) g.fillRect (r.getX() + rr.nextFloat() * r.getWidth(), r.getBottom() - rr.nextFloat() * r.getHeight() * 0.5f, 1.0f, 1.0f);
                break;
            }
            case 3:   // the relic: the harmonics carved by Twins and Comb, shortened by Pluck
            {
                const int n = 16;
                const float tw = prm (pTwins) * 0.01f, cb = prm (pComb) * 0.01f, sp = juce::jmax (1.0f, prm (pCombSpace));
                for (int k = 1; k <= n; ++k)
                {
                    float gk = 1.0f;
                    if (tw < 0.0f && k % 2 == 0 && k > 1) gk *= 1.0f + tw;
                    if (tw > 0.0f && k % 2 == 1 && k > 1) gk *= 1.0f - tw;
                    gk *= 1.0f - cb * (0.5f + 0.5f * std::cos (kTwoPi * (float) k / sp));
                    gk *= std::exp (-prm (pPluck) * 0.01f * (float) k * 0.12f);
                    const float x = r.getX() + r.getWidth() * ((float) k - 0.5f) / (float) n, h = r.getHeight() * gk;
                    g.setColour (gold.withAlpha (0.25f));
                    g.fillRect (x - 2.0f, r.getY(), 4.0f, r.getHeight());
                    g.setColour (gold);
                    g.fillRect (x - 2.0f, r.getBottom() - h, 4.0f, h);
                }
                break;
            }
            case 4:   // the craft: a quill and a knife over a page
            {
                g.setColour (kAsh.withAlpha (0.2f));
                g.fillRoundedRectangle (r.reduced (r.getWidth() * 0.2f, 0.0f), 2.0f);
                juce::Path q; q.startNewSubPath (r.getCentreX() - 26.0f, r.getBottom() - 2.0f);
                q.quadraticTo (r.getCentreX() - 12.0f, r.getY() + 10.0f, r.getCentreX() + 4.0f, r.getY());
                g.setColour (gold); g.strokePath (q, juce::PathStrokeType (1.6f));
                juce::Path vane; vane.startNewSubPath (r.getCentreX() - 18.0f, r.getBottom() - 14.0f);
                vane.quadraticTo (r.getCentreX() - 2.0f, r.getY() + 14.0f, r.getCentreX() + 4.0f, r.getY());
                vane.quadraticTo (r.getCentreX() - 8.0f, r.getY() + 24.0f, r.getCentreX() - 18.0f, r.getBottom() - 14.0f);
                g.setColour (gold.withAlpha (0.4f)); g.fillPath (vane);
                juce::Path k; k.addRectangle (r.getCentreX() + 8.0f, r.getY() + 8.0f, 30.0f, 4.0f);
                k.applyTransform (juce::AffineTransform::rotation (0.6f, r.getCentreX() + 8.0f, r.getY() + 8.0f));
                g.setColour (ink); g.fillPath (k);
                const float paint = prm (pPaint) * 0.01f;
                g.setColour (kEmber.withAlpha (0.6f * paint));
                g.drawLine (r.getCentreX() - 6.0f, r.getBottom() - 4.0f, r.getCentreX() + 22.0f, r.getBottom() - 4.0f, 2.0f);
                break;
            }
            case 5:   // the breath: the envelope's shape
            {
                const float a = prm (pAttack), d = prm (pDecay), s = prm (pSustain) * 0.01f, rl = prm (pRelease);
                auto tx = [&] (float ms) { return std::sqrt (ms / 10000.0f); };
                const float wa = tx (a), wd = tx (d), wr = tx (rl), hold = 0.35f, tot = wa + wd + hold + wr + 1.0e-3f;
                const float W = r.getWidth(), x0 = r.getX(), yb = r.getBottom(), yt = r.getY() + 2.0f;
                juce::Path e;
                e.startNewSubPath (x0, yb);
                float x = x0 + W * wa / tot; e.lineTo (x, yt);
                const float ys = yb - (yb - yt) * s;
                x += W * wd / tot; e.quadraticTo (x - W * wd / tot * 0.6f, ys, x, ys);
                x += W * hold / tot; e.lineTo (x, ys);
                x += W * wr / tot; e.quadraticTo (x - W * wr / tot * 0.7f, yb, x, yb);
                g.setColour (gold.withAlpha (0.18f)); { auto f = e; f.closeSubPath(); g.fillPath (f); }
                g.setColour (gold); g.strokePath (e, juce::PathStrokeType (1.5f));
                break;
            }
            case 6:   // the tone: the low-pass curve with its resonance, tilted by Brightness
            {
                const float fc = prm (pCutoff), q = prm (pReso) * 0.01f, tilt = prm (pBright);
                juce::Path c;
                for (int i = 0; i <= 60; ++i)
                {
                    const float f = 30.0f * std::pow (600.0f, (float) i / 60.0f), w = f / fc;
                    const float qq = 0.707f + q * 6.0f;
                    const float mag = 1.0f / std::sqrt ((1.0f - w * w) * (1.0f - w * w) + (w / qq) * (w / qq));
                    float db = 20.0f * std::log10 (mag + 1.0e-6f) + tilt * std::log2 (f / 1000.0f);
                    db = juce::jlimit (-36.0f, 18.0f, db);
                    const float x = r.getX() + r.getWidth() * (float) i / 60.0f, y = r.getY() + r.getHeight() * (18.0f - db) / 54.0f;
                    if (i == 0) c.startNewSubPath (x, y); else c.lineTo (x, y);
                }
                g.setColour (gold); g.strokePath (c, juce::PathStrokeType (1.5f));
                break;
            }
            case 7:   // the hands: one candle per note playing, or one gliding in Mono
            {
                const bool mono = prm (pMono) > 0.5f;
                const int n = mono ? 1 : juce::jlimit (0, 16, v.voicesOn);
                const float t = (float) juce::Time::getMillisecondCounter() * 0.001f;
                for (int i = 0; i < (mono ? 1 : 16); ++i)
                {
                    const float x = mono ? r.getCentreX() : r.getX() + r.getWidth() * ((float) i + 0.5f) / 16.0f;
                    const bool lit = i < n && (! mono || v.voicesOn > 0);
                    g.setColour (skc::text.withAlpha (lit ? 0.7f : 0.25f));
                    g.fillRect (x - 1.5f, r.getBottom() - 14.0f, 3.0f, 14.0f);
                    if (lit) flame (g, { x, r.getBottom() - 19.0f }, 5.0f, std::sin (t * 9.0f + (float) i), kAccentHi, 1.0f);
                }
                if (mono)
                {
                    juce::Path gl; gl.startNewSubPath (r.getX() + 6.0f, r.getBottom() - 4.0f);
                    gl.quadraticTo (r.getCentreX(), r.getY() - 6.0f - prm (pGlide) * 0.01f, r.getRight() - 6.0f, r.getBottom() - 4.0f);
                    g.setColour (gold.withAlpha (0.6f)); g.strokePath (gl, juce::PathStrokeType (1.0f));
                }
                break;
            }
            case 8:   // the drift: its wave, its depth, its phase now
            {
                const float rate = prm (pDriftRate), dep = juce::jmax (0.05f, prm (pDriftDepth) * 0.01f);
                const float cycles = juce::jlimit (0.5f, 6.0f, 0.6f + std::log2 (1.0f + rate) * 1.2f);
                juce::Path w;
                for (int i = 0; i <= 50; ++i)
                {
                    const float x = r.getX() + r.getWidth() * (float) i / 50.0f;
                    const float y = r.getCentreY() - std::sin (kTwoPi * cycles * (float) i / 50.0f) * r.getHeight() * 0.42f * dep;
                    if (i == 0) w.startNewSubPath (x, y); else w.lineTo (x, y);
                }
                g.setColour (gold); g.strokePath (w, juce::PathStrokeType (1.4f));
                g.setColour (kEmber);
                const float y = r.getCentreY() - v.drift * r.getHeight() * 0.42f * dep;
                g.fillEllipse (r.getRight() - 5.0f, y - 3.0f, 6.0f, 6.0f);
                break;
            }
            case 9:   // the output: an urn of ash that glows with the level
            {
                const float lv = juce::jlimit (0.0f, 1.0f, v.level);
                juce::Path u;
                const float cx = r.getCentreX(), top = r.getY() + 2.0f, bot = r.getBottom();
                u.startNewSubPath (cx - 14.0f, top); u.lineTo (cx + 14.0f, top);
                u.quadraticTo (cx + 26.0f, (top + bot) * 0.5f, cx + 10.0f, bot); u.lineTo (cx - 10.0f, bot);
                u.quadraticTo (cx - 26.0f, (top + bot) * 0.5f, cx - 14.0f, top); u.closeSubPath();
                g.setColour (kEmber.withAlpha (0.15f + 0.7f * lv)); g.fillPath (u);
                g.setColour (gold); g.strokePath (u, juce::PathStrokeType (1.3f));
                break;
            }
            case 10:   // the snapshot: the pictures along time, each lingering under the next (Smear), sliding with Glide, dying with Fade
            {
                const int clock = choiceOf (p, pImgClock); const float slice = clock >= icDiv ? 250.0f * (float) divBeats (clock - icDiv) * 2.0f : prm (pImgSlice);
                const float step = juce::jlimit (9.0f, 34.0f, 9.0f + 25.0f * std::sqrt (slice / 1500.0f)), tail = juce::jlimit (1.0f, 60.0f, step * 0.15f + 60.0f * std::sqrt (prm (pImgSmear) / 8000.0f)), sl = prm (pImgGlide) * 0.01f;
                juce::Random rr (5); float yl = r.getCentreY();
                g.saveState(); g.reduceClipRegion (r.toNearestInt());
                for (float x = r.getX() + 2.0f; x < r.getRight(); x += clock == icHits ? step * (0.5f + rr.nextFloat()) : step)
                {
                    const float y = r.getY() + 5.0f + rr.nextFloat() * (r.getHeight() - 10.0f), len = juce::jmin (step + tail, prm (pImgFade) >= kFadeHold - 1.0f ? 200.0f : 4.0f + prm (pImgFade) * 0.03f);
                    g.setGradientFill (juce::ColourGradient (gold, x, y, gold.withAlpha (0.0f), x + juce::jmax (4.0f, len), y, false));
                    g.fillRect (x, y - 1.5f, len, 3.0f);
                    if (sl > 0.02f && x > r.getX() + 3.0f) { g.setColour (kEmber.withAlpha (sl)); g.drawLine (x - step * 0.6f, yl, x, y, 1.3f); }
                    g.setColour (kSecond.withAlpha (0.25f)); g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
                    yl = y;
                }
                g.restoreState();
                if (prm (pImgFreeze) > 0.5f) frost (g, r, 1.0f, 0.0f);
                break;
            }
            case 11:   // the tones: as many as Tones says, moved by Warp and Shift
            {
                const int n = juce::roundToInt (prm (pImgTones)); const float w = prm (pImgWarp) * 0.01f, sh = prm (pImgShift) / 24.0f * r.getWidth() * 0.25f;
                for (int i = 0; i < n; ++i)
                {
                    const float u = std::log2 (1.0f + (float) i) / std::log2 (34.0f), wob = std::sin ((float) i * 2.7f) * std::abs (w) * w * 9.0f;
                    const float x = r.getX() + 4.0f + u * (r.getWidth() - 8.0f) * (w > 0.0f ? 1.0f + 0.3f * w : 1.0f + 0.7f * w) + sh + wob, h = r.getHeight() * (0.95f - 0.6f * u);
                    if (x < r.getX() || x > r.getRight() - 1.0f) continue;
                    g.setColour (gold.interpolatedWith (kFrost, u * 0.6f)); g.fillRect (x, r.getBottom() - h, 2.0f, h);
                }
                break;
            }
            case 12:   // the echo: the repeats, each with fewer tones, climbing or sinking
            {
                const float e = prm (pImgEcho) * 0.01f, keep = 1.0f - 0.7f * prm (pImgLoss) * 0.01f, cl = prm (pImgClimb) / 12.0f;
                float n = 8.0f, a = 1.0f;
                for (int k = 0; k < 9; ++k)
                {
                    const float x = r.getX() + 3.0f + (float) k * (r.getWidth() - 14.0f) / 8.0f; const int m = juce::jmax (1, juce::roundToInt (n));
                    for (int i = 0; i < m; ++i)
                    {
                        const float y = r.getBottom() - 3.0f - (r.getHeight() - 6.0f) * (float) ((i * 5) % 8) / 7.0f - cl * (float) k * 3.0f;
                        if (y < r.getY() || y > r.getBottom()) continue;
                        g.setColour (gold.interpolatedWith (kFrost, (float) k / 8.0f).withAlpha (juce::jmin (1.0f, a))); g.fillRect (x, y - 1.0f, 8.0f, 2.0f);
                    }
                    n *= keep; a *= e;
                }
                break;
            }
            case 13:   // the flesh: the sound's hits (spikes) and breath (dust) between Lowest and Highest
            {
                auto xOf = [&] (float hz) { return r.getX() + r.getWidth() * std::log (hz / 40.0f) / std::log (400.0f); };
                const float a = xOf (prm (pImgLow)), b = juce::jmax (a + 4.0f, xOf (prm (pImgHigh)));
                g.setColour (gold.withAlpha (0.16f)); g.fillRect (a, r.getY(), b - a, r.getHeight());
                g.setColour (gold); g.drawLine (a, r.getY(), a, r.getBottom(), 1.3f); g.drawLine (b, r.getY(), b, r.getBottom(), 1.3f);
                juce::Random rr (9); g.setColour (kFrost.withAlpha (0.8f));
                for (int i = 0; i < (int) (prm (pImgBreath) * 1.4f); ++i) g.fillEllipse (a + rr.nextFloat() * (b - a), r.getY() + rr.nextFloat() * r.getHeight(), 1.4f, 1.4f);
                g.setColour (kEmber);
                for (int i = 0; i < 3; ++i) { const float x = r.getX() + r.getWidth() * (0.2f + 0.3f * (float) i), h = r.getHeight() * prm (pImgHits) * 0.01f; juce::Path q; q.addTriangle (x - 2.5f, r.getBottom(), x + 2.5f, r.getBottom(), x, r.getBottom() - h); g.fillPath (q); }
                break;
            }
            case 14:   // the hands: an octave of keys, the held ones lit
            {
                const int mode = choiceOf (p, pImgNotes); const float w = r.getWidth() / 14.0f;
                for (int i = 0; i < 14; ++i) { g.setColour (kSecond.withAlpha (mode == inPages ? 0.3f : 0.8f)); g.drawRect (r.getX() + w * (float) i, r.getY() + 2.0f, w + 1.0f, r.getHeight() - 4.0f, 1.0f); }
                static const int black[] = { 0, 1, 3, 4, 5 };
                for (int o = 0; o < 2; ++o) for (int q : black) { g.setColour (mode == inPages ? kSecond.withAlpha (0.4f) : gold); g.fillRect (r.getX() + w * (float) (o * 7 + q + 1) - w * 0.3f, r.getY() + 2.0f, w * 0.6f, r.getHeight() * 0.55f); }
                const int lit = v.imageOn ? v.image.held : 0;
                g.setColour (kEmber); for (int i = 0; i < juce::jmin (7, lit); ++i) g.fillEllipse (r.getX() + w * (float) (1 + 2 * i) - 3.0f + w * 0.5f, r.getBottom() - 11.0f, 6.0f, 6.0f);
                break;
            }
            default: break;
        }
    }
}

//==============================================================================
// A page of the manuscript
//==============================================================================
PageView::PageView (AshesProcessor& p, AshesMap& m, int s) : proc (p), map (m), slot (s)
{
    setRepaintsOnMouseActivity (false);
    setTooltip (juce::String ("Page ") + (slot == 0 ? "A" : "B") + ": the sound Ashes rebuilds, as it read it (low pitches at the foot, time across). "
                "Drop a sound here (up to 30 s), or click OPEN. A candle burns for each note at the place it reads. "
                "Paint on it: drag cuts that part of the sound, right-drag or Shift-drag gilds it (louder), Alt-drag rubs the painting out.");
}

void PageView::resized()
{
    pic = getLocalBounds().toFloat().withTrimmedTop (22.0f).withTrimmedBottom (16.0f);
}

juce::String PageView::soundName() const
{
    const auto& v = map.current();
    if (! v.pic[slot].own) return slot == 0 ? "the built-in voice" : "the built-in bell";
    const auto n = proc.state->state.getProperty ("soundName" + juce::String (slot), "").toString();
    return n.isNotEmpty() ? n : juce::String ("your sound");
}

bool PageView::load (const juce::File& f)
{
    juce::String err;
    if (! sk::render::loadFileToSlot (proc, f, slot, Dsp::kMaxSeconds, err)) { say (err.isNotEmpty() ? err : juce::String ("That file could not be read.")); return false; }
    proc.state->state.setProperty ("soundName" + juce::String (slot), f.getFileNameWithoutExtension(), nullptr);
    say ("Burning the page: " + f.getFileNameWithoutExtension());
    return true;
}

void PageView::browse()
{
    chooser = std::make_unique<juce::FileChooser> ("A sound for page " + juce::String (slot == 0 ? "A" : "B"), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    juce::Component::SafePointer<PageView> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            const auto f = fc.getResult();
            if (f != juce::File()) safe->load (f);
        });
}

void PageView::forget()
{
    sk::render::setMemorySlot (proc, slot, {}, proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0, 0.0f);
    proc.state->state.setProperty ("soundName" + juce::String (slot), "", nullptr);
    say ("Back to " + juce::String (slot == 0 ? "the built-in voice" : "the built-in bell"));
}

bool PageView::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void PageView::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    map.loadDropped (files, slot);
    repaint();
}

bool AshesMap::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void AshesMap::loadDropped (const juce::StringArray& files, int firstSlot)
{
    juce::StringArray audio;
    for (auto& f : files) if (sk::render::isAudioFile (f)) audio.add (f);
    if (audio.isEmpty()) return;
    int a = firstSlot;
    if (a < 0) a = ! view.pic[0].own ? 0 : (! view.pic[1].own ? 1 : 0);
    if (pages[(size_t) a] != nullptr) pages[(size_t) a]->load (juce::File (audio[0]));
    if (audio.size() > 1 && pages[(size_t) (1 - a)] != nullptr) pages[(size_t) (1 - a)]->load (juce::File (audio[1]));
}

void PageView::rebuild()
{
    const auto& P = map.current().pic[slot];
    if (! img.isValid()) img = juce::Image (juce::Image::ARGB, kPicCols, kPicRows, true);
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
    for (int c = 0; c < kPicCols; ++c)
        for (int r = 0; r < kPicRows; ++r)
        {
            const int v = c < P.cols ? (int) P.spec[(size_t) (c * kPicRows + r)] : 0;
            bd.setPixelColour (c, kPicRows - 1 - r, v > 2 ? inkFor (slot, v) : juce::Colours::transparentBlack);
        }
}

void PageView::step (float dt)
{
    time += dt;
    const auto& P = map.current().pic[slot];
    if (P.version != shownVersion || P.cols != shownCols)
    {
        // a new sound starts its picture from the first column: the old page burns away while the scribe begins the new one
        if (shownCols > 8 && P.cols < shownCols && img.isValid()) { oldImg = img.createCopy(); burn = 0.0f; }
        shownVersion = P.version; shownCols = P.cols;
        rebuild();
    }
    if (burn < 1.0f)
    {
        burn = juce::jmin (1.0f, burn + dt / 1.1f);
        if (sk::motion::on())
            for (int i = 0; i < 3; ++i)
                embers.push_back ({ pic.getX() + burn * pic.getWidth() + (rnd() - 0.5f) * 6.0f, pic.getY() + rnd() * pic.getHeight(),
                                    (rnd() - 0.3f) * 14.0f, -20.0f - rnd() * 30.0f, 1.0f });
    }
    for (auto& e : embers)
    {
        e.x += e.vx * dt; e.y += e.vy * dt;
        if (e.kind == 1) e.vy += 70.0f * dt;                       // soot falls
        else if (e.kind == 3) { e.vx *= 0.96f; e.vy *= 0.96f; }    // dust hangs
        else if (e.kind == 4) { const float a = time * 6.0f + e.life * 9.0f; e.vx += std::cos (a) * 40.0f * dt; e.vy += std::sin (a) * 40.0f * dt; }
        else e.vy -= 6.0f * dt;
        e.life -= dt * (e.kind == 1 ? 1.2f : 0.9f);
    }
    // the playhead of a scrub: a glowing thread that leaves a comet of light and throws sparks
    headGlow += ((scrubbing ? 1.0f : 0.0f) - headGlow) * 0.25f;
    if (scrubbing)
    {
        headTrail.push_back ({ scrubX, pic.getCentreY() });
        if (sk::motion::on()) sprinkle ({ scrubX, pic.getY() + rnd() * pic.getHeight() }, 2, 1);
    }
    else if (! headTrail.empty()) headTrail.pop_front();
    while (headTrail.size() > 22) headTrail.pop_front();
    embers.erase (std::remove_if (embers.begin(), embers.end(), [] (const Ember& e) { return e.life <= 0.0f; }), embers.end());
    if (embers.size() > 80) embers.erase (embers.begin(), embers.begin() + (long) (embers.size() - 80));
    quillWob = std::sin (time * 11.0f);
    if (msgTime > 0.0f) msgTime -= dt;
}

void PageView::paint (juce::Graphics& g)
{
    const auto& v = map.current();
    const auto& P = v.pic[slot];
    const juce::Colour col = slotColour (slot);
    const bool done = P.ready && P.pagesReady;
    const float wA = 1.0f - juce::jlimit (0.0f, 1.0f, v.blend), wMine = slot == 0 ? wA : 1.0f - wA;

    // ---- the header: PAGE A, its sound, OPEN and FORGET
    g.setFont (capFont());
    g.setColour (col);
    const juce::String head = slot == 0 ? "PAGE A" : "PAGE B";
    g.drawText (head, 2, 0, 70, 18, juce::Justification::centredLeft, false);
    const int hx = (int) std::ceil (juce::GlyphArrangement::getStringWidth (capFont(), head)) + 10;
    const float rw = 104.0f;
    forgetHit = P.own ? juce::Rectangle<float> ((float) getWidth() - 62.0f, 1.0f, 62.0f, 17.0f) : juce::Rectangle<float>();
    openHit = juce::Rectangle<float> ((float) getWidth() - (P.own ? 62.0f + 46.0f : 44.0f), 1.0f, 42.0f, 17.0f);
    g.setColour (skc::text);
    g.setFont (grimoire::on() ? grimoire::display (13.0f) : skc::sans (10.5f));
    g.drawFittedText (soundName(), hx, 0, getWidth() - hx - (int) rw, 18, juce::Justification::centredLeft, 1, 0.8f);
    auto linkBtn = [&] (juce::Rectangle<float> r, const juce::String& t, bool over)
    {
        if (r.isEmpty()) return;
        g.setColour (over ? col.withAlpha (0.2f) : juce::Colours::transparentBlack);
        grimoire::fillBox (g, r, 3.0f);
        g.setColour (col.withAlpha (over ? 1.0f : 0.75f));
        grimoire::drawBox (g, r.reduced (0.5f), 3.0f, 1.0f);
        g.setFont (smallCap (11.0f));
        g.drawText (t, r, juce::Justification::centred, false);
    };
    linkBtn (openHit, "OPEN", overOpen);
    linkBtn (forgetHit, "FORGET", overForget);

    // ---- the page itself
    g.setColour (kInk.withAlpha (0.85f));
    grimoire::fillBox (g, pic, 3.0f);
    {
        // a faint parchment warmth from the middle
        g.setGradientFill (juce::ColourGradient (col.withAlpha (0.07f), pic.getCentreX(), pic.getCentreY(), col.withAlpha (0.0f), pic.getX(), pic.getY(), true));
        grimoire::fillBox (g, pic, 3.0f);
    }
    g.saveState();
    g.reduceClipRegion (pic.toNearestInt());
    const float dimmed = 0.45f + 0.55f * juce::jlimit (0.0f, 1.0f, wMine * 1.6f);
    g.setOpacity (dimmed);
    if (img.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.drawImage (img, pic, juce::RectanglePlacement::stretchToFit);
    }
    if (burn < 1.0f && oldImg.isValid())
    {
        // the old page, burning away from the left
        const float fx = pic.getX() + burn * pic.getWidth();
        g.saveState();
        g.reduceClipRegion (juce::Rectangle<float> (fx, pic.getY(), pic.getRight() - fx, pic.getHeight()).toNearestInt());
        g.drawImage (oldImg, pic, juce::RectanglePlacement::stretchToFit);
        g.restoreState();
        g.setOpacity (1.0f);
        juce::Path edge;
        juce::Random rr (shownVersion + 3);
        edge.startNewSubPath (fx, pic.getY());
        for (int i = 1; i <= 12; ++i) edge.lineTo (fx + (rr.nextFloat() - 0.5f) * 8.0f, pic.getY() + pic.getHeight() * (float) i / 12.0f);
        g.setColour (kEmber.withAlpha (0.9f));
        g.strokePath (edge, juce::PathStrokeType (2.2f));
        g.setColour (kAccentHi.withAlpha (0.6f));
        g.strokePath (edge, juce::PathStrokeType (0.8f));
    }
    g.setOpacity (1.0f);

    // the strongest partials as threads of gold leaf (brightest in Gilded)
    if (P.cols > 1)
    {
        const float a0 = v.method == mGilded ? 0.75f : 0.3f;
        for (int k = 0; k < kPicTrk; ++k)
        {
            juce::Path pth; bool open = false;
            float lastY = 0.0f;
            for (int c = 0; c < P.cols; ++c)
            {
                const int lev = P.trk[(size_t) ((c * kPicTrk + k) * 2 + 1)];
                const float rp = (float) P.trk[(size_t) ((c * kPicTrk + k) * 2)] / 255.0f;
                const float x = pic.getX() + pic.getWidth() * ((float) c + 0.5f) / (float) kPicCols;
                const float y = pic.getBottom() - rp * pic.getHeight();
                if (lev < 40 || rp <= 0.0f) { open = false; continue; }
                if (open && std::abs (y - lastY) < 5.0f) pth.lineTo (x, y); else { pth.startNewSubPath (x, y); open = true; }
                lastY = y;
            }
            g.setColour (col.interpolatedWith (juce::Colours::white, 0.25f).withAlpha (a0 * dimmed * (1.0f - (float) k / (float) kPicTrk * 0.6f)));
            g.strokePath (pth, juce::PathStrokeType (k < 3 ? 1.1f : 0.7f));
        }
        // the sound's pitch as a thin line of red ink (what Tapestry and Voice play from)
        if (v.method == mTapestry || v.method == mVoice)
        {
            juce::Path pl; bool open = false;
            for (int c = 0; c < P.cols; ++c)
            {
                const int pv = P.pitch[(size_t) c];
                if (pv == 0) { open = false; continue; }
                const double hz = 50.0 * std::pow (1100.0 / 50.0, (double) (pv - 1) / 254.0);
                const float x = pic.getX() + pic.getWidth() * ((float) c + 0.5f) / (float) kPicCols, y = pic.getBottom() - rowOfHz (hz) * pic.getHeight();
                if (open) pl.lineTo (x, y); else { pl.startNewSubPath (x, y); open = true; }
            }
            g.setColour (kEmber.withAlpha (0.75f * dimmed));
            g.strokePath (pl, juce::PathStrokeType (1.0f));
        }
        if (v.method == mPages)
        {
            g.setColour (col.withAlpha (0.12f));
            for (int pg = 1; pg < kPages; pg += 4)
            {
                const float x = pic.getX() + pic.getWidth() * (float) pg / (float) kPages;
                g.drawVerticalLine ((int) x, pic.getY(), pic.getBottom());
            }
        }
    }

    // the painting: the knife's cuts as soot, gilding as gold wash
    for (int c = 0; c < kMaskCols; ++c)
        for (int b = 0; b < kB; ++b)
        {
            const float m = map.maskAt (c, b);
            if (std::abs (m - 1.0f) < 0.02f) continue;
            const juce::Rectangle<float> cell (pic.getX() + pic.getWidth() * (float) c / (float) kMaskCols, pic.getBottom() - pic.getHeight() * (float) (b + 1) / (float) kB,
                                               pic.getWidth() / (float) kMaskCols + 0.5f, pic.getHeight() / (float) kB + 0.5f);
            if (m < 1.0f) { g.setColour (juce::Colours::black.withAlpha (0.7f * (1.0f - m))); g.fillRect (cell); }
            else { g.setColour (kAccentHi.withAlpha (0.35f * juce::jmin (1.0f, m - 1.0f))); g.fillRect (cell); }
        }

    // the loop's bracket and the Start ribbon
    if (v.end >= endLoop)
    {
        const float a = pic.getX() + pic.getWidth() * juce::jmin (v.loopFrom, v.loopTo), b = pic.getX() + pic.getWidth() * juce::jmax (v.loopFrom, v.loopTo);
        g.setColour (col.withAlpha (0.08f));
        g.fillRect (juce::Rectangle<float> (a, pic.getY(), b - a, pic.getHeight()));
        g.setColour (col.withAlpha (0.7f));
        for (float x : { a, b })
        {
            g.drawVerticalLine ((int) x, pic.getY() + 2.0f, pic.getBottom() - 2.0f);
            g.drawLine (x, pic.getY() + 2.0f, x + (x == a ? 5.0f : -5.0f), pic.getY() + 2.0f, 1.0f);
            g.drawLine (x, pic.getBottom() - 2.0f, x + (x == a ? 5.0f : -5.0f), pic.getBottom() - 2.0f, 1.0f);
        }
    }
    {
        const float sx = pic.getX() + pic.getWidth() * v.start;
        juce::Path rib;
        rib.startNewSubPath (sx - 4.0f, pic.getY()); rib.lineTo (sx + 4.0f, pic.getY()); rib.lineTo (sx + 4.0f, pic.getY() + 14.0f);
        rib.lineTo (sx, pic.getY() + 10.0f); rib.lineTo (sx - 4.0f, pic.getY() + 14.0f); rib.closeSubPath();
        g.setColour (kEmber.withAlpha (0.9f));
        g.fillPath (rib);
    }

    // the candles: one for each note, at the place in the sound it reads
    if (done)
        for (int i = 0; i < kVoices; ++i)
        {
            if (! v.vOn[(size_t) i]) continue;
            const float x = pic.getX() + pic.getWidth() * juce::jlimit (0.0f, 1.0f, v.vPos[(size_t) i]);
            const float lv = juce::jlimit (0.0f, 1.0f, v.vLevel[(size_t) i] * 3.0f), a = juce::jlimit (0.15f, 1.0f, wMine * 1.3f);
            g.setGradientFill (juce::ColourGradient (kAccentHi.withAlpha (0.0f), x, pic.getY(), kAccentHi.withAlpha (0.35f * a * (0.3f + lv)), x, pic.getBottom(), false));
            g.fillRect (x - 1.0f, pic.getY() + 14.0f, 2.0f, pic.getHeight() - 14.0f);
            const float fl = sk::motion::on() ? std::sin (time * 13.0f + (float) i * 1.7f) * 0.6f + std::sin (time * 7.1f + (float) i) * 0.4f : 0.0f;
            flame (g, { x, pic.getY() + 10.0f }, 4.0f + 4.0f * lv, fl, kAccentHi, a);
        }

    if (v.freeze) frost (g, pic, 1.0f, time);

    // the scribe, copying the sound while it is read
    if (! done && P.valid)
    {
        const float prog = P.ready ? 1.0f : juce::jlimit (0.0f, 1.0f, P.progress);
        const float qx = pic.getX() + pic.getWidth() * juce::jlimit (0.0f, 1.0f, (float) P.cols / (float) kPicCols);
        const float qy = pic.getCentreY() + quillWob * pic.getHeight() * 0.25f;
        g.setColour (col.withAlpha (0.18f));
        g.fillRect (juce::Rectangle<float> (qx, pic.getY(), pic.getRight() - qx, pic.getHeight()));
        juce::Path q; q.startNewSubPath (qx, qy); q.quadraticTo (qx + 10.0f, qy - 20.0f, qx + 26.0f, qy - 36.0f);
        g.setColour (kAccentHi); g.strokePath (q, juce::PathStrokeType (1.6f));
        juce::Path vane; vane.startNewSubPath (qx + 6.0f, qy - 10.0f); vane.quadraticTo (qx + 26.0f, qy - 24.0f, qx + 26.0f, qy - 36.0f);
        vane.quadraticTo (qx + 12.0f, qy - 30.0f, qx + 6.0f, qy - 10.0f);
        g.setColour (kAccentHi.withAlpha (0.45f)); g.fillPath (vane);
        g.setColour (kAccentHi.withAlpha (0.8f)); g.fillEllipse (qx - 2.0f, qy - 2.0f, 4.0f, 4.0f);
        g.setFont (smallCap (11.0f));
        g.setColour (skc::text.withAlpha (0.9f));
        g.drawText (P.ready ? "THE SCRIBE CUTS THE TABLES" : "THE SCRIBE COPIES  " + juce::String (juce::roundToInt (prog * 100.0f)) + "%",
                    pic.reduced (6.0f, 4.0f), juce::Justification::bottomRight, false);
    }

    if (headGlow > 0.02f && sk::motion::on())
    {
        for (size_t i = 0; i < headTrail.size(); ++i)
        {
            const float k = (float) i / (float) juce::jmax<size_t> (1, headTrail.size());
            g.setColour (kAccentHi.withAlpha (0.10f * k * headGlow));
            g.fillRect (headTrail[i].x - 1.0f - 5.0f * (1.0f - k), pic.getY(), 2.0f + 10.0f * (1.0f - k), pic.getHeight());
        }
        g.setColour (kAccentHi.withAlpha (0.85f * headGlow));
        g.fillRect (scrubX - 0.75f, pic.getY(), 1.5f, pic.getHeight());
        g.setColour (juce::Colours::white.withAlpha (0.7f * headGlow));
        g.fillEllipse (scrubX - 3.0f, pic.getCentreY() - 3.0f + std::sin (time * 14.0f) * pic.getHeight() * 0.3f, 6.0f, 6.0f);
    }
    for (auto& e : embers)
    {
        const float a = juce::jlimit (0.0f, 1.0f, e.life);
        switch (e.kind)
        {
            case 1:  g.setColour (juce::Colour (0xff0b0907).withAlpha (a)); g.fillEllipse (e.x - 1.6f, e.y - 1.6f, 3.2f, 3.2f); break;
            case 2:  g.setColour (juce::Colour (0xfff4d36a).withAlpha (a)); g.fillRect (e.x - 1.0f, e.y - 1.0f, 2.0f, 2.0f); g.setColour (juce::Colours::white.withAlpha (a * 0.6f)); g.fillRect (e.x - 0.4f, e.y - 0.4f, 0.8f, 0.8f); break;
            case 3:  g.setColour (juce::Colour (0xffb9a78a).withAlpha (a * 0.5f)); g.fillEllipse (e.x - 2.0f, e.y - 2.0f, 4.0f, 4.0f); break;
            case 4:  g.setColour (col.withAlpha (a * 0.8f)); g.fillEllipse (e.x - 1.0f, e.y - 1.0f, 2.0f, 2.0f); break;
            default:
                g.setColour (kEmber.interpolatedWith (kAccentHi, e.life).withAlpha (a));
                g.fillEllipse (e.x - 1.2f, e.y - 1.2f, 2.4f, 2.4f);
        }
    }
    g.restoreState();

    g.setColour (col.withAlpha (dropping ? 0.9f : 0.35f));
    grimoire::drawBox (g, pic.reduced (0.5f), 3.0f, dropping ? 2.0f : 1.0f);
    if (dropping)
    {
        g.setColour (col.withAlpha (0.16f));
        grimoire::fillBox (g, pic, 3.0f);
        g.setColour (skc::text);
        g.setFont (capFont());
        g.drawText ("DROP: THIS PAGE BURNS, THE SCRIBE COPIES YOURS", pic.reduced (6.0f), juce::Justification::centred, true);
    }

    // ---- the tools, small in the corner of the page: PLAY scrubs the sound under your pointer, SOOT cuts, GILD raises, RUB takes paint off
    {
        static const char* const names[5] = { "PLAY", "SOOT", "GILD", "RUB", "SMEAR" };
        float x = pic.getRight() - 4.0f;
        for (int i = 5; i >= 0; --i)
        {
            const float w = i == 5 ? 22.0f : (i == 4 ? 40.0f : 34.0f);
            x -= w;
            toolHit[(size_t) i] = juce::Rectangle<float> (x, pic.getY() + 3.0f, w, 15.0f);
            x -= 3.0f;
        }
        for (int i = 0; i < 6; ++i)
        {
            const auto r = toolHit[(size_t) i];
            const bool on = i < 5 && map.tool == i, over = overTool == i;
            g.setColour (on ? col.withAlpha (0.9f) : kInk.withAlpha (over ? 0.9f : 0.65f));
            grimoire::fillBox (g, r, 3.0f);
            g.setColour (col.withAlpha (over || on ? 1.0f : 0.6f));
            grimoire::drawBox (g, r.reduced (0.5f), 3.0f, 1.0f);
            g.setFont (smallCap (10.0f));
            g.setColour (on ? kInk : col.brighter (over ? 0.4f : 0.0f));
            if (i < 5) g.drawFittedText (names[i], r.reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
            else
            {
                g.drawText (juce::String (map.brush), r.withTrimmedRight (9.0f), juce::Justification::centredRight, false);
                g.fillEllipse (r.getRight() - 9.0f, r.getCentreY() - 1.0f - (float) map.brush * 0.6f, 2.0f + (float) map.brush * 1.2f, 2.0f + (float) map.brush * 1.2f);
            }
        }
    }

    // ---- the line under the page
    g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (10.0f));
    g.setColour (skc::dim);
    juce::String foot;
    if (msgTime > 0.0f && msg.isNotEmpty()) { foot = msg; g.setColour (skc::text); }
    else if (! map.isLive()) foot = "The scribe reads once the track plays";
    else if (! P.valid) foot = "Empty";
    else
    {
        foot = juce::String (P.seconds, P.seconds < 10.0f ? 2 : 1) + " s";
        if (P.rootHz > 20.0f)
        {
            const int note = juce::roundToInt (69.0 + 12.0 * std::log2 (P.rootHz / 440.0));
            foot << "   .   sings " << noteName (note) << " (" << (P.rootHz < 100.0f ? juce::String (P.rootHz, 1) : juce::String (juce::roundToInt (P.rootHz))) << " Hz)";
        }
        else if (done) foot << "   .   no pitch found";
        foot << "   .   " << juce::String (juce::roundToInt (wMine * 100.0f)) << "% in the mix";
    }
    g.drawFittedText (foot, 2, getHeight() - 15, getWidth() - 4, 15, juce::Justification::centredLeft, 1, 0.8f);
}

void PageView::mouseMove (const juce::MouseEvent& e)
{
    const int ot = toolAt (e.position);
    if (ot != overTool) { overTool = ot; repaint(); }
    const bool o = openHit.contains (e.position), f = forgetHit.contains (e.position);
    if (o != overOpen || f != overForget) { overOpen = o; overForget = f; repaint(); }
    setMouseCursor (o || f ? juce::MouseCursor::PointingHandCursor : (pic.contains (e.position) ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor));
}

void PageView::mouseExit (const juce::MouseEvent&)
{
    if (overTool >= 0) { overTool = -1; repaint(); }
    if (overOpen || overForget) { overOpen = overForget = false; repaint(); }
}

int PageView::toolAt (juce::Point<float> p) const
{
    for (int i = 0; i < 6; ++i) if (toolHit[(size_t) i].contains (p)) return i;
    return -1;
}

void PageView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! pic.contains (e.position)) return;
    map.brush = juce::jlimit (1, 4, map.brush + (w.deltaY > 0 ? 1 : -1));
    for (auto* p : map.pages) if (p != nullptr) p->repaint();
}

void PageView::mouseDown (const juce::MouseEvent& e)
{
    if (openHit.contains (e.position)) { browse(); return; }
    if (forgetHit.contains (e.position)) { forget(); return; }
    const int t = toolAt (e.position);
    if (t >= 0)
    {
        if (t == 5) map.brush = map.brush % 4 + 1; else map.tool = t;
        for (auto* p : map.pages) if (p != nullptr) p->repaint();
        return;
    }
    if (! pic.contains (e.position)) return;
    const bool gild = e.mods.isPopupMenu() || e.mods.isShiftDown(), rub = e.mods.isAltDown();
    if (map.tool == 0 && ! gild && ! rub)
    {
        // PLAY: the held note follows the pointer through the sound
        scrubbing = true; scrubX = e.position.x;
        map.startScrub (shareAt (e.position));
        return;
    }
    paintGain = rub ? 1.0f : (gild ? 2.0f : (map.tool == 2 ? 2.0f : (map.tool == 3 ? 1.0f : (map.tool == 4 ? -1.0f : 0.0f))));
    painting = true;
    map.beginStroke();
    paintAt (e.position, paintGain);
}

void PageView::mouseDrag (const juce::MouseEvent& e)
{
    if (scrubbing) { scrubX = e.position.x; map.moveScrub (shareAt (e.position)); }
    else if (painting) paintAt (e.position, paintGain);
}

void PageView::mouseUp (const juce::MouseEvent&)
{
    painting = false;
    if (scrubbing) { scrubbing = false; map.endScrub(); }
}

void PageView::sprinkle (juce::Point<float> p, int kind, int n)
{
    if (! sk::motion::on()) return;
    for (int i = 0; i < n; ++i)
    {
        const float up = kind == 2 ? -1.0f : (kind == 1 ? 0.3f : 0.0f);
        embers.push_back ({ p.x + (rnd() - 0.5f) * 8.0f, p.y + (rnd() - 0.5f) * 8.0f, (rnd() - 0.5f) * 26.0f, up * (10.0f + rnd() * 30.0f) + (rnd() - 0.5f) * 14.0f, 0.6f + rnd() * 0.5f, kind });
    }
    if (embers.size() > 160) embers.erase (embers.begin(), embers.begin() + (long) (embers.size() - 160));
}

void PageView::paintAt (juce::Point<float> p, float gain)
{
    sprinkle (p, gain < 0.0f ? 4 : (gain == 0.0f ? 1 : (gain > 1.0f ? 2 : 3)), 2);
    const int r = map.brush;
    if (gain < 0.0f)
    {
        // SMEAR: each cell moves halfway to the average of its neighbours, wider along time than across the bands, so cuts and gilding bleed
        const int c0 = (int) std::floor ((p.x - pic.getX()) / pic.getWidth() * (float) kMaskCols);
        const int b0 = (int) std::floor ((pic.getBottom() - p.y) / pic.getHeight() * (float) kB);
        std::array<float, 81> nv {}; std::array<int, 81> ci {}, bi {}; int n = 0;
        for (int dc = -r; dc <= r && n < 81; ++dc)
            for (int db = -r; db <= r && n < 81; ++db)
            {
                const int c = c0 + dc, b = b0 + db;
                if (c < 0 || c >= kMaskCols || b < 0 || b >= kB) continue;
                float s = 0.0f, w = 0.0f;
                for (int a = -3; a <= 3; ++a)
                    for (int d = -1; d <= 1; ++d)
                    {
                        const int cc = c + a, bb = b + d;
                        if (cc < 0 || cc >= kMaskCols || bb < 0 || bb >= kB) continue;
                        const float k = (4 - std::abs (a)) * (2 - std::abs (d));
                        s += map.maskAt (cc, bb) * k; w += k;
                    }
                nv[(size_t) n] = 0.5f * (map.maskAt (c, b) + s / w); ci[(size_t) n] = c; bi[(size_t) n] = b; ++n;
            }
        for (int i = 0; i < n; ++i) map.paintCell (ci[(size_t) i], bi[(size_t) i], nv[(size_t) i]);
        repaint();
        return;
    }
    const int c0 = (int) std::floor ((p.x - pic.getX()) / pic.getWidth() * (float) kMaskCols);
    const int b0 = (int) std::floor ((pic.getBottom() - p.y) / pic.getHeight() * (float) kB);
    for (int dc = -r; dc <= r; ++dc)
        for (int db = -r; db <= r; ++db)
        {
            const int c = c0 + dc, b = b0 + db;
            if (c < 0 || c >= kMaskCols || b < 0 || b >= kB) continue;
            const int d = juce::jmax (std::abs (dc), std::abs (db));
            if (gain == 1.0f || d < r) map.paintCell (c, b, gain);
            else
            {
                // the brush's edge goes halfway
                const float now = map.maskAt (c, b), half = 0.5f * (now + gain);
                if (std::abs (half - 1.0f) > std::abs (now - 1.0f)) map.paintCell (c, b, half);
            }
        }
    repaint();
}

//==============================================================================
// The plate
//==============================================================================
AshesMap::AshesMap (AshesProcessor& p) : MapBase (p), typed (p)
{
    shadow.fill (128);
    setTooltip ("The illumination of the method: gold leaf for Gilded (its partials), a loom for Tapestry (its resonators), a stone mask "
                "for Voice (its bands), a turning book for Pages (its tables), torn between page A and page B by Blend. Press it to hear the "
                "sound at its own pitch. Press and drag: left to right is Blend from A to B, up and down is Formant.");
}

void AshesMap::paintOverChildren (juce::Graphics& g)
{
    MapBase::paintOverChildren (g);   // (Light: gives the page its paper colours back, which beginClip swapped for the dark plate's)
    if (showImage) return;
    // the pointer's crosshair with a comet of light while the illumination is dragged (Blend left to right, Formant up and down)
    if (xyGesture && sk::motion::on())
    {
        for (size_t i = 0; i < xyTrail.size(); ++i)
        {
            const float k = (float) (i + 1) / (float) xyTrail.size();
            g.setColour (juce::Colour (0xfff4d36a).withAlpha (0.35f * k));
            g.fillEllipse (xyTrail[i].x - 2.5f * k, xyTrail[i].y - 2.5f * k, 5.0f * k, 5.0f * k);
        }
        g.setColour (juce::Colour (0xfff4d36a).withAlpha (0.35f));
        g.drawLine (scene.getX(), xyNow.y, scene.getRight(), xyNow.y, 0.7f);
        g.drawLine (xyNow.x, scene.getY(), xyNow.x, scene.getBottom(), 0.7f);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawEllipse (xyNow.x - 6.0f, xyNow.y - 6.0f, 12.0f, 12.0f, 1.2f);
    }
    {
        const auto r = exportHit();
        const int st = exportState.load();
        const bool busy = st == 1;
        const juce::Colour gold (0xffe0a93b);
        g.setColour (juce::Colour (0xff0b0907).withAlpha (overExport ? 0.9f : 0.7f)); grimoire::fillBox (g, r, 3.0f);
        g.setColour (gold.withAlpha (overExport || busy ? 1.0f : 0.6f)); grimoire::drawBox (g, r.reduced (0.5f), 3.0f, 1.0f);
        if (busy)
        {
            g.setColour (gold.withAlpha (0.35f));
            const float sw = std::fmod (t * 1.4f, 1.0f);
            g.fillRoundedRectangle (r.getX() + 1.0f, r.getY() + 1.0f, (r.getWidth() - 2.0f) * sw, r.getHeight() - 2.0f, 2.0f);
        }
        g.setFont (juce::Font (juce::FontOptions (10.0f)));
        g.setColour (gold.brighter (overExport ? 0.4f : 0.0f));
        g.drawText (busy ? "RENDERING..." : st == 2 ? "SAVED  (AGAIN)" : st == 3 ? "FAILED - RETRY" : "EXPORT WAV", r, juce::Justification::centred, false);
    }
    if (! dropOver) return;
    const auto r = scene.expanded (4.0f);
    g.setColour (juce::Colours::black.withAlpha (0.55f)); grimoire::fillBox (g, r, 6.0f);
    const float pulse = 0.5f + 0.5f * std::sin (t * 9.0f);
    g.setColour (juce::Colour (0xffe0a93b).withAlpha (0.6f + 0.4f * pulse)); grimoire::drawBox (g, r.reduced (1.0f), 6.0f, 2.0f);
    g.setFont (juce::Font (juce::FontOptions (13.0f)));
    g.drawFittedText ("DROP A SOUND HERE\none fills a page, two fill A and B", r.toNearestInt(), juce::Justification::centred, 2);
}

void AshesMap::paintCell (int col, int band, float gain)
{
    const auto byte = (std::uint8_t) juce::jlimit (0, 255, juce::roundToInt (gain * 128.0f));
    auto& s = shadow[(size_t) (col * kB + band)];
    if (s == byte) return;
    s = byte;
    queue.push_back ({ (float) col, (float) band, gain });
}

void AshesMap::undoStroke()
{
    if (undoStack.empty()) return;
    const auto undo = undoStack.back();
    undoStack.pop_back();
    for (int c = 0; c < kMaskCols; ++c)
        for (int b = 0; b < kB; ++b)
            if (undo[(size_t) (c * kB + b)] != shadow[(size_t) (c * kB + b)])
                paintCell (c, b, (float) undo[(size_t) (c * kB + b)] / 128.0f);
    for (auto* p : pages) if (p != nullptr) p->repaint();
}

void AshesMap::startScrub (float u)
{
    if (auditioning >= 0) return;
    auditioning = auditionNote();
    typed.postEvent (Dsp::evAudition, (float) auditioning, 100.0f);
    typed.postEvent (Dsp::evScrub, u, 0.0f);
}

void AshesMap::moveScrub (float u) { typed.postEvent (Dsp::evScrub, u, 0.0f); }

void AshesMap::endScrub()
{
    typed.postEvent (Dsp::evScrubOff, 0.0f, 0.0f);
    if (auditioning >= 0) typed.postEvent (Dsp::evAuditionOff, (float) auditioning);
    auditioning = -1;
}

void AshesMap::restoreAll()
{
    beginStroke();
    queue.clear();
    shadow.fill (128);
    typed.postEvent (Dsp::evMaskReset);
}

int AshesMap::auditionNote() const
{
    if (param (pRootAuto) < 0.5f) return juce::roundToInt (param (pRoot));
    const auto& P = view.pic[view.blend >= 0.5f ? 1 : 0];
    if (P.rootHz > 20.0f) return juce::jlimit (12, 108, juce::roundToInt (69.0 + 12.0 * std::log2 (P.rootHz / 440.0)));
    return 60;
}

void AshesMap::mouseDown (const juce::MouseEvent& e)
{
    if (showImage) return;
    if (exportHit().contains (e.position)) { if (exportState.load() != 1) exportMenu(); return; }
    if (! scene.contains (e.position) || auditioning >= 0) return;
    auditioning = auditionNote();
    typed.postEvent (Dsp::evAudition, (float) auditioning, 100.0f);
    pressAt = e.position; xyActive = true; xyGesture = false; xyNow = e.position; xyTrail.clear();
}

// Press and drag the illumination: left to right moves Blend from page A to page B, up and down moves the Formant (a vowel
// turning into another, a voice into a giant or a child). A plain press only plays.
void AshesMap::mouseDrag (const juce::MouseEvent& e)
{
    if (! xyActive || auditioning < 0) return;
    if (! xyGesture && e.position.getDistanceFrom (pressAt) < 6.0f) return;
    auto set = [&] (int idx, float value, bool begin)
    {
        if (auto* prm = typed.state->getParameter (typed.info (idx).id))
        {
            if (begin) prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
        }
    };
    const bool begin = ! xyGesture; xyGesture = true;
    xyNow = e.position; xyTrail.push_back (e.position); while (xyTrail.size() > 16) xyTrail.pop_front();
    set (pBlend, juce::jlimit (0.0f, 100.0f, (e.position.x - scene.getX()) / scene.getWidth() * 100.0f), begin);
    set (pFormant, juce::jlimit (-12.0f, 12.0f, (0.5f - (e.position.y - scene.getY()) / scene.getHeight()) * 24.0f), begin);
}

void AshesMap::mouseUp (const juce::MouseEvent&)
{
    xyTrail.clear();
    if (xyGesture)
    {
        for (int idx : { (int) pBlend, (int) pFormant })
            if (auto* prm = typed.state->getParameter (typed.info (idx).id)) prm->endChangeGesture();
        xyGesture = false;
    }
    xyActive = false;
    if (auditioning < 0) return;
    typed.postEvent (Dsp::evAuditionOff, (float) auditioning);
    auditioning = -1;
}

void AshesMap::tick()
{
    if (typed.copyView (view)) live = true;
    if (! live)
    {
        if (preview == nullptr && ++idleTicks == 15)
        {
            const double sr = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
            preview = std::make_unique<Dsp>();
            previewJob = std::async (std::launch::async, [p = preview.get(), sr] { p->prepare (sr); });
        }
        else if (preview != nullptr && ! previewDone && previewJob.valid()
                 && previewJob.wait_for (std::chrono::seconds (0)) == std::future_status::ready)
        {
            previewJob.get(); preview->fillView (view); previewDone = true;
        }
    }
    else if (preview != nullptr && previewJob.valid() && previewJob.wait_for (std::chrono::seconds (0)) == std::future_status::ready)
    { previewJob = {}; preview.reset(); previewDone = false; }
    constexpr float dt = 1.0f / 30.0f;
    t += dt;

    // the painting goes out a little at a time; once it has all gone, the engine's copy is the truth again
    for (int n = 0; n < 192 && ! queue.empty(); ++n)
    {
        const auto& q = queue.front();
        if (! typed.postEvent (Dsp::evMaskCell, q[0], q[1], q[2])) break;
        queue.pop_front();
    }
    if (queue.empty() && view.maskVersion != shadowVersion) { shadow = view.mask; shadowVersion = view.maskVersion; }

    levelSm += (view.level - levelSm) * (view.level > levelSm ? 0.5f : 0.12f);
    float amax = 1.0e-9f;
    for (int k = 0; k < kPicTrk; ++k) amax = juce::jmax (amax, view.liveA[(size_t) k]);
    for (int k = 0; k < kPicTrk; ++k)
    {
        const float want = view.voicesOn > 0 ? std::sqrt (juce::jlimit (0.0f, 1.0f, view.liveA[(size_t) k] / amax)) : 0.0f;
        liveSm[(size_t) k] += (want - liveSm[(size_t) k]) * 0.35f;
    }

    // the leaf, the ash: flakes rising from the illumination while notes play
    if (sk::motion::on())
    {
        const int spawn = view.voicesOn > 0 ? 1 + (int) (levelSm * 4.0f) : (rnd() < 0.08f ? 1 : 0);
        for (int i = 0; i < spawn; ++i)
            flakes.push_back ({ scene.getX() + rnd() * scene.getWidth(), scene.getBottom() - 4.0f, (rnd() - 0.5f) * 10.0f, -12.0f - rnd() * 28.0f * (0.3f + levelSm), 1.0f, rnd() });
    }
    for (auto& f : flakes) { f.x += f.vx * dt + std::sin (t * 2.0f + f.hue * 9.0f) * 0.3f; f.y += f.vy * dt; f.life -= dt * 0.55f; }
    flakes.erase (std::remove_if (flakes.begin(), flakes.end(), [] (const Flake& f) { return f.life <= 0.0f || f.y < scene.getY() - 40.0f; }), flakes.end());
    if (flakes.size() > 90) flakes.erase (flakes.begin(), flakes.begin() + (long) (flakes.size() - 90));

    // Pages: the leaf turns when the newest note reads into another table
    if (view.method == mPages)
    {
        float pos = view.start;
        for (int i = 0; i < kVoices; ++i) if (view.vOn[(size_t) i]) { pos = view.vPos[(size_t) i]; }
        const int pg = juce::jlimit (0, kPages - 1, (int) (pos * (float) kPages));
        if (lastPage >= 0 && pg != lastPage && flip >= 1.0f) { flipFrom = lastPage; flip = 0.0f; }
        lastPage = pg;
    }
    if (flip < 1.0f) flip = juce::jmin (1.0f, flip + dt / 0.35f);

    if (showImage) { if (mirrors != nullptr) mirrors->step (dt); return; }
    for (auto* pv : pages) if (pv != nullptr) pv->step (dt);
}

void AshesMap::paint (juce::Graphics& g)
{
    beginClip (g);
    if (showImage) { endClip (g); return; }
    const auto& v = view;
    const auto r = scene;
    float amax = 1.0e-9f;
    for (int k = 0; k < kPicTrk; ++k) amax = juce::jmax (amax, v.liveA[(size_t) k]);

    // the panel under the illumination, torn between A (gold) and B (ash) where Blend says
    {
        g.setColour (kInk.withAlpha (0.8f));
        grimoire::fillBox (g, r, 4.0f);
        const float bx = r.getX() + r.getWidth() * juce::jlimit (0.0f, 1.0f, v.blend);
        g.saveState();
        g.reduceClipRegion (juce::Rectangle<float> (r).toNearestInt());
        g.setColour (slotColour (0).withAlpha (0.10f));
        g.fillPath (tear (r, juce::jlimit (r.getX() + 2.0f, r.getRight() - 2.0f, r.getRight() - (bx - r.getX())), true));
        g.setColour (slotColour (1).withAlpha (0.08f));
        g.fillPath (tear (r, juce::jlimit (r.getX() + 2.0f, r.getRight() - 2.0f, r.getRight() - (bx - r.getX())), false));
        g.restoreState();
    }

    g.saveState();
    g.reduceClipRegion (r.reduced (1.0f).toNearestInt());
    switch (v.method)
    {
        case mGilded:   drawGilded (g, r, amax); break;
        case mTapestry: drawLoom (g, r, amax); break;
        case mVoice:    drawMask (g, r, amax); break;
        default:        drawBook (g, r); break;
    }
    for (auto& f : flakes)
    {
        const juce::Colour c = v.method == mGilded ? kAccentHi : (v.method == mVoice ? kEmber : kSecond);
        g.setColour (c.withAlpha (0.8f * juce::jlimit (0.0f, 1.0f, f.life)));
        const float s = 1.0f + f.hue * 1.6f;
        if (v.method == mGilded) g.fillRect (f.x, f.y, s * 1.6f, s * 0.8f); else g.fillEllipse (f.x, f.y, s, s);
    }
    if (v.freeze) frost (g, r, 1.0f, t);
    g.restoreState();

    // the method's name, and a word on what to do
    g.setFont (smallCap (12.0f));
    g.setColour (skc::brass);
    static const char* const titles[kMethods] = { "THE GILDING", "THE LOOM", "THE MASK", "THE BOOK" };
    g.drawText (titles[juce::jlimit (0, kMethods - 1, v.method)], r.reduced (8.0f, 4.0f), juce::Justification::topLeft, false);
    if (v.voicesOn == 0)
    {
        g.setColour (skc::dim.withAlpha (0.8f));
        g.setFont (grimoire::on() ? grimoire::italic (11.5f) : skc::sans (9.5f));
        g.drawText ("press to hear it", r.reduced (8.0f, 4.0f), juce::Justification::bottomRight, false);
    }
    g.setColour (skc::brass.withAlpha (0.35f + 0.4f * levelSm));
    grimoire::drawBox (g, r.reduced (0.5f), 4.0f, 1.0f);
    endClip (g);
}

// Gilded: each partial a leaf of gold at its pitch, as long as it is loud, trembling
void AshesMap::drawGilded (juce::Graphics& g, juce::Rectangle<float> r, float amax)
{
    juce::ignoreUnused (amax);
    const auto& v = view;
    const auto area = r.reduced (10.0f, 18.0f);
    for (int k = kPicTrk - 1; k >= 0; --k)
    {
        float a = liveSm[(size_t) k];
        double f = v.liveF[(size_t) k];
        if (v.voicesOn == 0)
        {
            // at rest: the leaf of the sound at its Start, dim
            const auto& P = v.pic[v.blend >= 0.5f ? 1 : 0];
            const int c = juce::jlimit (0, juce::jmax (0, P.cols - 1), (int) (v.start * (float) kPicCols));
            if (P.cols <= 0) continue;
            a = 0.35f * (float) P.trk[(size_t) ((c * kPicTrk + k) * 2 + 1)] / 255.0f;
            const float rp = (float) P.trk[(size_t) ((c * kPicTrk + k) * 2)] / 255.0f;
            if (rp <= 0.0f) continue;
            f = kBandLo * std::pow (kBandHi / kBandLo, (double) rp);
        }
        if (a < 0.02f || f <= 0.0) continue;
        const float y = area.getBottom() - rowOfHz (f) * area.getHeight();
        const float len = area.getWidth() * (0.15f + 0.85f * a);
        const float wob = sk::motion::on() ? std::sin (t * (3.0f + (float) k) + (float) k) * 2.0f * a : 0.0f;
        const float x0 = area.getCentreX() - len * 0.5f + wob;
        juce::Path leaf;
        leaf.startNewSubPath (x0, y);
        leaf.quadraticTo (x0 + len * 0.5f, y - 3.0f - 3.0f * a, x0 + len, y);
        leaf.quadraticTo (x0 + len * 0.5f, y + 2.0f + 2.0f * a, x0, y);
        g.setGradientFill (juce::ColourGradient (kAccent.withAlpha (0.9f), x0, y, kAccentHi.withAlpha (0.95f), x0 + len * 0.5f, y - 4.0f, false));
        g.fillPath (leaf);
        if (a > 0.5f && sk::motion::on())
        {
            const float gx = x0 + len * (0.5f + 0.45f * std::sin (t * 1.7f + (float) k * 2.0f));
            g.setColour (juce::Colours::white.withAlpha (0.5f * (a - 0.5f) * 2.0f));
            g.fillEllipse (gx - 1.5f, y - 2.5f, 3.0f, 3.0f);
        }
    }
}

// Tapestry: the resonators as warp threads, each shaking with its own loudness, finer as Thread rises
void AshesMap::drawLoom (juce::Graphics& g, juce::Rectangle<float> r, float amax)
{
    juce::ignoreUnused (amax);
    const auto area = r.reduced (14.0f, 20.0f);
    const float thread = param (pThread) * 0.01f;
    // the weft, drifting
    g.setColour (kSecond.withAlpha (0.1f));
    for (int i = 0; i < 9; ++i)
    {
        const float y = area.getY() + std::fmod ((float) i / 9.0f * area.getHeight() + t * 6.0f, area.getHeight());
        g.drawHorizontalLine ((int) y, area.getX(), area.getRight());
    }
    for (int k = 0; k < kPicTrk; ++k)
    {
        const float x = area.getX() + area.getWidth() * ((float) k + 0.5f) / (float) kPicTrk;
        const float a = view.voicesOn > 0 ? liveSm[(size_t) k] : 0.0f;
        const float freq = 1.5f + (float) k * 0.35f;
        juce::Path th;
        for (int i = 0; i <= 24; ++i)
        {
            const float yy = area.getY() + area.getHeight() * (float) i / 24.0f;
            const float env = std::sin (juce::MathConstants<float>::pi * (float) i / 24.0f);
            const float dx = (sk::motion::on() ? std::sin (t * freq * 6.0f + (float) i * 0.9f) : 0.6f) * env * a * 6.0f;
            if (i == 0) th.startNewSubPath (x + dx, yy); else th.lineTo (x + dx, yy);
        }
        g.setColour (kSecond.interpolatedWith (kAccentHi, a).withAlpha (0.35f + 0.6f * a));
        g.strokePath (th, juce::PathStrokeType (0.7f + (1.0f - thread) * 2.2f));
    }
    // the beam of the loom
    g.setColour (kAccent.withAlpha (0.6f));
    g.fillRect (area.getX() - 4.0f, area.getY() - 3.0f, area.getWidth() + 8.0f, 2.5f);
    g.fillRect (area.getX() - 4.0f, area.getBottom() + 1.0f, area.getWidth() + 8.0f, 2.5f);
}

// Voice: a stone mask; its eyes burn with the level, its mouth opens and shows the bands inside
void AshesMap::drawMask (juce::Graphics& g, juce::Rectangle<float> r, float amax)
{
    juce::ignoreUnused (amax);
    const auto c = r.getCentre().translated (0.0f, 4.0f);
    const float W = 74.0f, H = 48.0f;
    juce::Path face;
    face.addEllipse (c.x - W, c.y - H, W * 2.0f, H * 2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a524b), c.x - 20.0f, c.y - 30.0f, juce::Colour (0xff221d19), c.x + 40.0f, c.y + 50.0f, true));
    g.fillPath (face);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.strokePath (face, juce::PathStrokeType (1.5f));
    // cracks
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawLine (c.x + 30.0f, c.y - 44.0f, c.x + 22.0f, c.y - 20.0f, 1.0f);
    g.drawLine (c.x + 22.0f, c.y - 20.0f, c.x + 34.0f, c.y - 6.0f, 1.0f);
    const float lv = juce::jlimit (0.0f, 1.0f, levelSm * 1.5f);
    for (int s = -1; s <= 1; s += 2)
    {
        juce::Path eye;
        const float ex = c.x + (float) s * 30.0f, ey = c.y - 14.0f;
        eye.startNewSubPath (ex - 14.0f, ey);
        eye.quadraticTo (ex, ey - 9.0f, ex + 14.0f, ey);
        eye.quadraticTo (ex, ey + 6.0f, ex - 14.0f, ey);
        g.setColour (juce::Colours::black.withAlpha (0.85f));
        g.fillPath (eye);
        g.setColour (kEmber.withAlpha (0.25f + 0.75f * lv));
        g.fillEllipse (ex - 3.5f, ey - 3.5f, 7.0f, 7.0f);
    }
    const float open = 3.0f + 18.0f * lv;
    const juce::Rectangle<float> mouth (c.x - 34.0f, c.y + 14.0f - open * 0.3f, 68.0f, open);
    g.setColour (juce::Colours::black.withAlpha (0.9f));
    g.fillRoundedRectangle (mouth, open * 0.45f);
    for (int k = 0; k < kPicTrk; ++k)
    {
        const float a = view.voicesOn > 0 ? liveSm[(size_t) k] : 0.0f;
        const float x = mouth.getX() + 4.0f + (mouth.getWidth() - 8.0f) * ((float) k + 0.5f) / (float) kPicTrk;
        const float h = (mouth.getHeight() - 2.0f) * a;
        g.setColour (kEmber.interpolatedWith (kAccentHi, a).withAlpha (0.4f + 0.6f * a));
        g.fillRect (x - 1.5f, mouth.getCentreY() - h * 0.5f, 3.0f, h);
    }
    g.setFont (smallCap (10.5f));
    g.setColour (skc::dim);
    static const char* const car[] = { "BUZZ", "PULSE", "SAWS", "NOISE" };
    g.drawText (juce::String ("CARRIER: ") + car[juce::jlimit (0, 3, (int) std::lround (param (pCarrier)))], r.reduced (8.0f, 4.0f), juce::Justification::bottomLeft, false);
}

// Pages: an open book; each leaf holds one cycle of the sound at the place the newest note reads, and turns when it moves on
void AshesMap::drawBook (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& v = view;
    const auto& P = v.pic[v.blend >= 0.5f ? 1 : 0];
    const auto book = r.reduced (24.0f, 20.0f);
    const float spine = book.getCentreX();
    auto leafShape = [&] (bool right)
    {
        juce::Path p;
        const float x0 = right ? spine : book.getX(), x1 = right ? book.getRight() : spine;
        p.startNewSubPath (x0, book.getY() + (right ? 0.0f : 3.0f));
        p.quadraticTo ((x0 + x1) * 0.5f, book.getY() - 4.0f, x1, book.getY() + (right ? 3.0f : 0.0f));
        p.lineTo (x1, book.getBottom());
        p.quadraticTo ((x0 + x1) * 0.5f, book.getBottom() - 5.0f, x0, book.getBottom());
        p.closeSubPath();
        return p;
    };
    auto cycle = [&] (int pageIndex, juce::Rectangle<float> box, juce::Colour col)
    {
        // one cycle of the table: the sound's own harmonics at its root, read from the page's picture
        if (P.cols <= 0 || P.rootHz <= 20.0f) return;
        const int c = juce::jlimit (0, P.cols - 1, (int) ((float) pageIndex / (float) kPages * (float) kPicCols));
        float amp[12];
        for (int k = 0; k < 12; ++k)
        {
            const float row = rowOfHz (P.rootHz * (k + 1)) * (float) kPicRows;
            const int rr = juce::jlimit (0, kPicRows - 1, (int) row);
            amp[k] = (float) P.spec[(size_t) (c * kPicRows + rr)] / 255.0f;
            amp[k] *= amp[k];
        }
        juce::Path w; float mx = 1.0e-6f;
        float ys[65];
        for (int i = 0; i <= 64; ++i)
        {
            float y = 0.0f;
            for (int k = 0; k < 12; ++k) y += amp[k] * std::sin (kTwoPi * (float) (k + 1) * (float) i / 64.0f + (float) k * 0.7f);
            ys[i] = y; mx = juce::jmax (mx, std::abs (y));
        }
        for (int i = 0; i <= 64; ++i)
        {
            const float x = box.getX() + box.getWidth() * (float) i / 64.0f, y = box.getCentreY() - ys[i] / mx * box.getHeight() * 0.4f;
            if (i == 0) w.startNewSubPath (x, y); else w.lineTo (x, y);
        }
        g.setColour (col);
        g.strokePath (w, juce::PathStrokeType (1.3f));
    };
    const int pg = juce::jmax (0, lastPage);
    g.setColour (juce::Colour (0xff3a322a)); g.fillPath (leafShape (false));
    g.setColour (juce::Colour (0xff403730)); g.fillPath (leafShape (true));
    cycle (juce::jmax (0, pg - 1), juce::Rectangle<float> (book.getX() + 8.0f, book.getY() + 6.0f, book.getWidth() * 0.5f - 16.0f, book.getHeight() - 12.0f), kSecond.withAlpha (0.55f));
    cycle (pg, juce::Rectangle<float> (spine + 8.0f, book.getY() + 6.0f, book.getWidth() * 0.5f - 16.0f, book.getHeight() - 12.0f), kAccentHi.withAlpha (0.9f));
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawVerticalLine ((int) spine, book.getY(), book.getBottom());
    if (flip < 1.0f && sk::motion::on())
    {
        // the turning leaf: it rises from the right, stands on its edge and falls to the left
        const float a = flip * juce::MathConstants<float>::pi;
        const float w = std::cos (a) * book.getWidth() * 0.5f;
        juce::Path lf;
        lf.startNewSubPath (spine, book.getY());
        lf.quadraticTo (spine + w * 0.6f, book.getY() - 10.0f * std::sin (a), spine + w, book.getY() + 2.0f);
        lf.lineTo (spine + w, book.getBottom());
        lf.quadraticTo (spine + w * 0.6f, book.getBottom() - 8.0f * std::sin (a), spine, book.getBottom());
        lf.closeSubPath();
        g.setColour (juce::Colour (0xff4c4238).withAlpha (0.95f));
        g.fillPath (lf);
        g.setColour (kAccent.withAlpha (0.4f));
        g.strokePath (lf, juce::PathStrokeType (0.8f));
        juce::ignoreUnused (flipFrom);
    }
    g.setFont (smallCap (10.5f));
    g.setColour (skc::dim);
    g.drawText ("LEAF " + juce::String (pg + 1) + " OF " + juce::String (kPages), r.reduced (8.0f, 4.0f), juce::Justification::bottomLeft, false);
}

//==============================================================================
// The hall of mirrors (the AFTERIMAGE page)
//==============================================================================
ImageView::ImageView (AshesProcessor& p, AshesMap& m) : proc (p), map (m)
{
    setTooltip ("The afterimage. In the large mirror: the tones of the snapshot as they move, low at the foot (a tick at the foot is a snapshot). In the small ones: the repeats, "
                "each with the tones it still remembers. Drag in the large mirror: left and right is Warp, up and down is Tones. Drag over the small ones: left and right "
                "is Echo, up and down is Loss. Double-click puts them back.");
}

juce::Rectangle<float> ImageView::mirror (int k) const
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f).withTrimmedBottom (17.0f);
    const float big = r.getWidth() * 0.42f;
    if (k <= 0) return r.withWidth (big);
    // each repeat 0.86 of the width and 0.91 of the height of the one before it
    const float gap = 7.0f, room = r.getWidth() - big - gap * 8.0f; float w = room * (1.0f - 0.86f) / (1.0f - std::pow (0.86f, 8.0f)), h = r.getHeight() * 0.9f, x = r.getX() + big + gap;
    for (int i = 1; i < k; ++i) { x += w + gap; w *= 0.86f; h *= 0.91f; }
    return { x, r.getCentreY() - h * 0.5f, w, h };
}
float ImageView::yOf (float st, juce::Rectangle<float> r) { return r.getBottom() - 6.0f - (r.getHeight() - 12.0f) * juce::jlimit (0.0f, 1.0f, (st - 26.0f) / 108.0f); }

void ImageView::step (float dt)
{
    const auto& v = map.current(); const auto& im = v.image;
    t += dt; in += (im.in - in) * 0.4f;
    shown += ((v.imageOn ? 1.0f : 0.0f) - shown) * 0.2f;
    for (int k = 0; k < kIL; ++k)
    {
        float pw = 0.0f; for (int i = 0; i < im.lay[(size_t) k].n; ++i) pw = juce::jmax (pw, im.lay[(size_t) k].a[(size_t) i]);
        const float want = v.imageOn ? juce::jlimit (0.0f, 1.0f, std::sqrt (pw * im.lay[(size_t) k].gain * 2.5f)) : 0.0f;
        glow[(size_t) k] += (want - glow[(size_t) k]) * (want > glow[(size_t) k] ? 0.6f : 0.2f);
    }
    if (! isVisible()) return;
    // the moving picture: a strip that is written once and read round
    const int W = 340, H = 300;
    if (! trail.isValid()) trail = juce::Image (juce::Image::ARGB, W, H, true);
    for (int c = 0; c < 2; ++c)
    {
        trail.clear ({ trailAt, 0, 1, H });
        if (v.imageOn)
        {
            juce::Image::BitmapData bd (trail, trailAt, 0, 1, H, juce::Image::BitmapData::readWrite);
            const auto& L = im.lay[0]; const juce::Rectangle<float> box (0, 0, 1, (float) H);
            for (int i = 0; i < L.n; ++i)
            {
                const float a = juce::jlimit (0.0f, 1.0f, std::pow (L.a[(size_t) i] * 6.0f, 0.45f)), y = yOf (L.st[(size_t) i], box);
                const auto col = (im.frozen ? kFrost : kEmber).interpolatedWith (im.frozen ? juce::Colours::white : kAccentHi, a);
                for (int d = -2; d <= 2; ++d)
                {
                    const int yy = (int) y + d; if (yy < 0 || yy >= H) continue;
                    const float fall = 1.0f - std::abs ((float) yy + 0.5f - y) / 2.4f; if (fall <= 0.0f) continue;
                    const auto was = bd.getPixelColour (0, yy); const auto now = col.withAlpha (a * fall);
                    if (now.getFloatAlpha() > was.getFloatAlpha()) bd.setPixelColour (0, yy, now);
                }
            }
            if (c == 0 && im.snaps != lastSnaps) for (int y = H - 9; y < H; ++y) bd.setPixelColour (0, y, kAccentHi.withAlpha (0.75f));
        }
        trailAt = (trailAt + 1) % W;
    }
    if (im.snaps != lastSnaps) { flash = 1.0f; lastSnaps = im.snaps; }
    flash = juce::jmax (0.0f, flash - dt * 5.0f);
    repaint();
}

void ImageView::paint (juce::Graphics& g)
{
    const auto& v = map.current(); const auto& im = v.image;
    auto glass = [&] (juce::Rectangle<float> r, int k)
    {
        const float far = (float) k / 8.0f, gl = glow[(size_t) k];
        const auto edge = kAccent.interpolatedWith (kAsh, juce::jmin (1.0f, 0.25f + far)).withAlpha ((0.75f - 0.45f * far) * (0.4f + 0.6f * shown));
        g.setGradientFill (juce::ColourGradient (kInk.interpolatedWith (kEmber, 0.05f + 0.14f * gl), r.getCentreX(), r.getBottom(), kInk.interpolatedWith (juce::Colours::black, 0.4f), r.getCentreX(), r.getY(), false));
        grimoire::fillBox (g, r, 4.0f);
        // the light across the glass
        juce::Path sh; sh.addQuadrilateral (r.getX() + r.getWidth() * 0.62f, r.getY(), r.getX() + r.getWidth() * 0.8f, r.getY(), r.getX() + r.getWidth() * 0.45f, r.getBottom(), r.getX() + r.getWidth() * 0.27f, r.getBottom());
        g.setColour (kFrost.withAlpha (0.035f)); g.fillPath (sh);
        g.setColour (edge); grimoire::drawBox (g, r.reduced (0.5f), 4.0f, k == 0 ? 1.4f : 1.0f);
    };
    // the repeats, the furthest first
    for (int k = kIL - 1; k >= 1; --k)
    {
        const auto r = mirror (k); glass (r, k);
        const auto& L = im.lay[(size_t) k]; const float far = (float) k / 8.0f; const int n = glow[(size_t) k] > 0.03f ? L.tones : 0;
        g.saveState(); g.reduceClipRegion (r.reduced (1.5f).toNearestInt());
        if (v.imageOn)
            for (int i = 0; i < L.n; ++i)
            {
                const float a0 = L.a[(size_t) i], a = juce::jlimit (0.0f, 1.0f, std::pow (a0 * L.gain * 9.0f, 0.4f));
                if (a < 0.03f) continue;
                const float y = yOf (L.st[(size_t) i], r), w = (r.getWidth() - 6.0f) * (0.35f + 0.65f * a) * 0.5f, cx = r.getCentreX(), wob = (0.8f + 1.6f * far) * (sk::motion::on() && ! im.frozen ? 1.0f : 0.4f);
                juce::Path p;
                for (int q = 0; q <= 8; ++q) { const float x = cx - w + 2.0f * w * (float) q / 8.0f, yy = y + wob * std::sin (t * (1.3f + 0.2f * (float) k) + (float) q * 0.9f + (float) i * 1.7f); if (q == 0) p.startNewSubPath (x, yy); else p.lineTo (x, yy); }
                const auto col = kAccentHi.interpolatedWith (kFrost, juce::jmin (1.0f, far * 1.3f));
                g.setColour (col.withAlpha (a * 0.22f)); g.strokePath (p, juce::PathStrokeType (4.0f));
                g.setColour (col.withAlpha (a * 0.95f)); g.strokePath (p, juce::PathStrokeType (1.3f));
            }
        if (im.frozen) { g.setColour (kFrost.withAlpha (0.05f)); g.fillRect (r); }
        g.restoreState();
        if (n > 0) { g.setColour (kAccent.interpolatedWith (kAsh, far).withAlpha (0.9f)); g.setFont (smallCap (11.5f)); g.drawText (juce::String (n), r.withY (r.getBottom() - 15.0f).withHeight (13.0f), juce::Justification::centred, false); }
    }
    // the image itself
    const auto m = mirror (0); glass (m, 0);
    g.saveState(); g.reduceClipRegion (m.reduced (1.5f).toNearestInt());
    for (int o = 1; o <= 7; ++o)
    {
        const float y = yOf ((float) (12 + 12 * o + 12), m); g.setColour (kAsh.withAlpha (0.08f)); g.drawHorizontalLine ((int) y, m.getX(), m.getRight());
    }
    if (trail.isValid())
    {
        // the strip in two parts, so its newest column is at the right edge
        const int W = trail.getWidth(), H = trail.getHeight(); const float s = m.getWidth() / (float) W;
        const int a = W - trailAt;   // columns from trailAt to the end are the oldest
        g.setOpacity (1.0f);
        g.drawImage (trail, juce::Rectangle<float> (m.getX(), m.getY(), (float) a * s, m.getHeight()).toNearestInt().getX(), (int) m.getY(), (int) std::ceil ((float) a * s), (int) m.getHeight(), trailAt, 0, a, H);
        if (trailAt > 0) g.drawImage (trail, (int) (m.getX() + (float) a * s), (int) m.getY(), (int) std::ceil ((float) trailAt * s), (int) m.getHeight(), 0, 0, trailAt, H);
    }
    if (flash > 0.01f && sk::motion::on() && proc.getParam (pImgSlice) > 60.0f)
    { g.setGradientFill (juce::ColourGradient (kAccentHi.withAlpha (0.13f * flash), m.getRight(), 0.0f, kAccentHi.withAlpha (0.0f), m.getRight() - 90.0f, 0.0f, false)); g.fillRect (m); }
    if (im.frozen) frost (g, m, 1.0f, 0.0f);
    g.restoreState();

    auto say = [&] (const juce::String& s) { g.setColour (skc::text.withAlpha (0.9f)); g.setFont (grimoire::on() ? grimoire::italic (15.0f) : skc::sans (12.0f)); g.drawFittedText (s, m.reduced (20.0f, 10.0f).toNearestInt(), juce::Justification::centred, 3, 0.9f); };
    if (! v.imageOn && map.isLive()) say ("Afterimage is off");
    else if (! im.have && glow[0] < 0.02f)
        say (v.imageNotes == inPlay && ! im.have ? (AshesTraits::fx ? "Play the track: the snapshot it takes is what your notes play" : "Notes on Play need a snapshot: freeze one with Notes on Pages, then come back to Play")
                                                 : (AshesTraits::fx ? "Play the track to see its afterimage" : "Play a note to see its afterimage"));
    else if (v.imageNotes == inPlay && im.voices == 0 && glow[0] < 0.02f) say ("Play a note");

    // the line under the mirrors
    juce::String s;
    if (v.imageOn && im.have)
    {
        const int clock = choiceOf (proc, pImgClock), ec = choiceOf (proc, pImgEchoClock);
        s << im.lay[0].tones << (im.lay[0].tones == 1 ? " tone" : " tones") << (im.frozen ? ", held" : (clock == icHits ? ", a snapshot on every hit" : (clock >= icDiv ? juce::String (", a snapshot every ") + kClockChoices[clock] : ", a snapshot every " + juce::String (juce::roundToInt (proc.getParam (pImgSlice))) + " ms")));
        if (proc.getParam (pImgEcho) > 0.5f) s << (ec > 0 ? juce::String (", repeats ") + kEchoClockChoices[ec] + " apart" : ", repeats " + juce::String (juce::roundToInt (proc.getParam (pImgEchoTime))) + " ms apart");
        if (v.imageNotes == inTune && im.held > 0) s << ", tuned to " << im.held << (im.held == 1 ? " note" : " notes");
    }
    else s = "Snapshots of the sound, played back as tones; each repeat remembers fewer of them";
    g.setColour (skc::dim); g.setFont (grimoire::on() ? grimoire::italic (12.5f) : skc::sans (10.5f));
    g.drawFittedText (s, getLocalBounds().removeFromBottom (15), juce::Justification::centredLeft, 1, 0.9f);
}

void ImageView::set (int param, float value, bool begin)
{
    if (auto* prm = proc.state->getParameter (proc.info (param).id)) { if (begin) prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (value)); }
}
void ImageView::mouseDown (const juce::MouseEvent& e)
{
    drag = e.position.x < mirror (0).getRight() + 3.0f ? 1 : 2;
    fromA = proc.getParam (drag == 1 ? pImgWarp : pImgEcho); fromB = proc.getParam (drag == 1 ? pImgTones : pImgLoss);
    set (drag == 1 ? pImgWarp : pImgEcho, fromA, true); set (drag == 1 ? pImgTones : pImgLoss, fromB, true);
}
void ImageView::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == 0) return;
    const float dx = (float) e.getDistanceFromDragStartX(), dy = (float) e.getDistanceFromDragStartY();
    if (drag == 1) { set (pImgWarp, juce::jlimit (-100.0f, 100.0f, fromA + dx * 0.6f), false); set (pImgTones, juce::jlimit (1.0f, 33.0f, fromB - dy * 0.22f), false); }
    else           { set (pImgEcho, juce::jlimit (0.0f, 100.0f, fromA + dx * 0.35f), false); set (pImgLoss, juce::jlimit (0.0f, 100.0f, fromB + dy * 0.7f), false); }
}
void ImageView::mouseUp (const juce::MouseEvent&)
{
    if (drag == 0) return;
    for (int i : { drag == 1 ? (int) pImgWarp : (int) pImgEcho, drag == 1 ? (int) pImgTones : (int) pImgLoss }) if (auto* prm = proc.state->getParameter (proc.info (i).id)) prm->endChangeGesture();
    drag = 0;
}
void ImageView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const bool big = e.position.x < mirror (0).getRight() + 3.0f;
    for (int i : { big ? (int) pImgWarp : (int) pImgEcho, big ? (int) pImgTones : (int) pImgLoss }) set (i, proc.info (i).def, false);
}

//==============================================================================
juce::AudioProcessorEditor* AshesTraits::createEditor (sk::SkProcessorBase& p)
{
    ashesPalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h), in Ashes's ember gold
    skc::softBackTint = true;   // the window behind everything fades to burnt umber from halfway down
    skc::softBackColour = juce::Colour (0xff2e1c12);
    return sk::ui::makeEditor<AshesEditor> (static_cast<AshesProcessor&> (p));
}

AshesEditor::AshesEditor (AshesProcessor& p)
    : Editor (p, { "As", AshesTraits::fx ? "hes FX" : "hes", AshesTraits::fx ? "what the sound leaves behind" : "the likeness, rebuilt",
                   AshesTraits::fx ? "ASHES FX" : "ASHES", AshesTraits::fx ? "AFTERIMAGE SUMMONER" : "RESYNTH SUMMONER",
                   AshesTraits::fx ? juce::StringArray { "AFTERIMAGE", "LIKENESS", "BODY" } : juce::StringArray { "LIKENESS", "BODY", "AFTERIMAGE" },
                   sk::ui::Emblem::flame, 3, "BOOK I", 1, 5 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();
    setPosterArtHeight (43);

    // ---- the plate (860 x 212): page A, the illumination, page B
    for (int s = 0; s < Dsp::SLOTS; ++s)
        plateSound.push_back (map.pages[(size_t) s] = plate (std::make_unique<PageView> (p, map, s), s == 0 ? juce::Rectangle<int> { 12, 6, 286, 200 } : juce::Rectangle<int> { 562, 6, 286, 200 }));
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pMethod, 4);
        plateSound.push_back (plate (std::move (cg), { 306, 22, 248, 26 }));
    }
    plateSound.push_back (plate (std::make_unique<Caption> ("METHOD", [this] { return juce::String (kMethodChoices[juce::jlimit (0, kMethods - 1, choiceOf (proc, pMethod))]); }), { 308, 2, 244, 18 }));
    {
        auto b = std::make_unique<sk::ui::Row> (proc, pBlend, "Blend");
        b->setStacked (true);
        plateSound.push_back (plate (std::move (b), { 308, 177, 80, 27 }));
        auto lk = std::make_unique<sk::ui::Row> (proc, pLikeness, "Likeness");   // 0.5.0: how much of the sound's own colour is kept
        lk->setStacked (true);
        rowLikeness = plate (std::move (lk), { 392, 177, 80, 27 });
        plateSound.push_back (rowLikeness);
    }
    {
        auto f = std::make_unique<sk::ui::TextButton> ("FREEZE");
        f->setTooltip (proc.paramHelp (pFreeze));
        f->setClickingTogglesState (false);
        f->onClick = [this]
        {
            if (auto* prm = proc.state->getParameter (proc.info (pFreeze).id))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (proc.getParam (pFreeze) > 0.5f ? 0.0f : 1.0f);
                prm->endChangeGesture();
            }
        };
        freezeButton = plate (std::move (f), { 476, 180, 50, 22 });
        plateSound.push_back (freezeButton);
    }
    {
        auto gr = std::make_unique<Gear>();
        gr->onClick = [this] { openSettings(); };
        gear = plate (std::move (gr), { 530, 179, 24, 24 });
    }

    // ---- the same plate on the AFTERIMAGE page: the hall of mirrors, a key for it and one to hold it
    map.mirrors = plate (std::make_unique<ImageView> (p, map), { 12, 30, 836, 176 });
    plateImage.push_back (map.mirrors);
    plateImage.push_back (plate (std::make_unique<Caption> ("AFTERIMAGE"), { 14, 6, 150, 18 }));
    auto key = [this] (int param, const juce::String& text, juce::Rectangle<int> r)
    {
        auto f = std::make_unique<sk::ui::TextButton> (text);
        f->setTooltip (proc.paramHelp (param));
        f->setClickingTogglesState (false);
        f->onClick = [this, param]
        {
            if (auto* prm = proc.state->getParameter (proc.info (param).id))
            {
                prm->beginChangeGesture(); prm->setValueNotifyingHost (proc.getParam (param) > 0.5f ? 0.0f : 1.0f); prm->endChangeGesture();
            }
        };
        auto* raw = plate (std::move (f), r); plateImage.push_back (raw); return raw;
    };
    imageButton = key (pImage, "ON", { 628, 4, 62, 22 });
    holdButton = key (pImgFreeze, "FREEZE", { 698, 4, 112, 22 });

    // ---- the cards
    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box)
                                                                               { drawArt (which, g, box, proc, map.current()); });
    };
    auto body = [this] (int page, std::unique_ptr<CardBody> b)
    {
        const int h = b->heightNeeded (144);
        return custom (page, std::move (b), h);
    };
    auto rowOf = [this] (int param, const juce::String& label = {}) { return std::make_unique<sk::ui::Row> (proc, param, label); };

    const int pgI = AshesTraits::fx ? 0 : 2, pgL = AshesTraits::fx ? 1 : 0, pgB = AshesTraits::fx ? 2 : 1;
    // page LIKENESS: what is read, at what pitch, and how it is rebuilt
    wideCard (pgL, "THE READING", "where a note reads", art (0));
    pageAnchor[0] = row (pgL, pStart);
    row (pgL, pSpeed);
    row (pgL, pEnd);
    rowLoopFrom = row (pgL, pLoopFrom);
    rowLoopTo = row (pgL, pLoopTo);

    wideCard (pgL, "THE PITCH", "what note it sings", art (1));
    row (pgL, pPitch);
    row (pgL, pFine);
    row (pgL, pFormant);
    toggle (pgL, pKeepFormant);
    note (pgL, "Auto Root and Root are in the gear on the plate.", 2);

    wideCard (pgL, "THE GILDING", "partials and breath", art (2));
    gildRows[0] = row (pgL, pPartials);
    gildRows[1] = row (pgL, pNoise);
    gildRows[2] = row (pgL, pPrism);
    gildRows[3] = row (pgL, pBlur);
    row (pgL, pChoir);

    wideCard (pgL, "THE RELIC", "carving the harmonics", art (3));
    gildRows[4] = row (pgL, pTwins);
    gildRows[5] = row (pgL, pComb);
    gildRows[6] = row (pgL, pCombSpace, "Comb Space");
    rowStretch = row (pgL, pStretch);
    rowScatter = row (pgL, pScatter);

    wideCard (pgL, "THE CRAFT", "each method's own", art (4));
    rowThread = row (pgL, pThread);
    rowCarrier = row (pgL, pCarrier);
    row (pgL, pPaint);
    button (pgL, "UNDO STROKE", [this] { map.undoStroke(); })->setTooltip ("Takes back your last stroke of paint (up to 24 strokes back).");
    button (pgL, "RESTORE PAGES", [this] { map.restoreAll(); })->setTooltip ("Washes all the painting off both pages (UNDO STROKE brings it back).");

    // page BODY: how a note lives
    wideCard (pgB, "THE BREATH", "rise, fall, hold, fade", art (5));
    pageAnchor[1] = row (pgB, pAttack);
    row (pgB, pDecay);
    row (pgB, pSustain);
    row (pgB, pRelease);
    row (pgB, pVelocity);

    wideCard (pgB, "THE TONE", "a filter on each note", art (6));
    {
        auto b = std::make_unique<CardBody> (proc, pCutoff);
        b->add (rowOf (pReso));
        b->add (rowOf (pBright));
        gildRows[7] = b->add (rowOf (pPluck));
        body (pgB, std::move (b));
    }

    wideCard (pgB, "THE HANDS", "how many at once", art (7));
    toggle (pgB, pMono);
    rowGlide = row (pgB, pGlide);
    note (pgB, "16 notes at once, or one that glides. The sustain pedal holds; the pitch wheel bends two semitones.", 4);

    wideCard (pgB, "THE DRIFT", "a slow hand on it", art (8));
    row (pgB, pDriftTarget, "Drifts");
    row (pgB, pDriftRate);
    row (pgB, pDriftDepth);
    note (pgB, "The mod wheel adds to its depth.", 2);

    wideCard (pgB, "THE OUTPUT", "what leaves", art (9));
    {
        auto b = std::make_unique<CardBody> (proc, pOutput);
        b->add (rowOf (pCeiling));
        b->add (std::make_unique<sk::ui::ToggleRow> (proc, proc.lockParam(), "Lock Randomness"));
        body (pgB, std::move (b));
    }

    // page AFTERIMAGE: what is taken, how it is played, how it comes back
    wideCard (pgI, "THE SNAPSHOT", "when, and how long", art (10));
    pageAnchor[2] = row (pgI, pImgClock, "Clock");
    rowSlice = row (pgI, pImgSlice, "Slice");
    row (pgI, pImgSmear, "Smear");
    row (pgI, pImgGlide, "Glide");
    rowFade = row (pgI, pImgFade, "Fade");

    wideCard (pgI, "THE TONES", "what it is drawn with", art (11));
    row (pgI, pImgTones, "Tones");
    row (pgI, pImgWave, "Wave");
    row (pgI, pImgWarp, "Warp");
    row (pgI, pImgShift, "Shift");
    row (pgI, pImgSpread, "Spread");

    wideCard (pgI, "THE ECHO", "each time less of it", art (12));
    row (pgI, pImgEcho, "Echo");
    echoRows[0] = row (pgI, pImgEchoClock, "Echo Clock");
    rowEchoTime = echoRows[1] = row (pgI, pImgEchoTime, "Echo Time");
    echoRows[2] = row (pgI, pImgLoss, "Loss");
    echoRows[3] = row (pgI, pImgClimb, "Climb");

    wideCard (pgI, "THE FLESH", "hits, breath and range", art (13));
    row (pgI, pImgHits, "Hits");
    row (pgI, pImgBreath, "Breath");
    row (pgI, pImgLow, "Lowest");
    row (pgI, pImgHigh, "Highest");

    wideCard (pgI, "THE HANDS", "what notes do, and how much", art (14));
    row (pgI, pImgNotes, "Notes");
    playRows[0] = row (pgI, pAttack);
    playRows[1] = row (pgI, pRelease);
    row (pgI, pImgMix, "Mix");
    row (pgI, pOutput);

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
    // card effects: on at Calm unless its own ON / OFF switch in the gear says OFF; a card shows them only while the pointer is on it
    sk::fx::useOwnSwitch ("ashes");
    cardFxWakeOnPointer();
    enableCardFx (true);
    showImagePage (AshesTraits::fx);
    addComponentListener (this);
    imageHolder = pageAnchor[2];
    while (imageHolder != nullptr && imageHolder->getParentComponent() != this) imageHolder = imageHolder->getParentComponent();
    if (imageHolder != nullptr) imageHolder->addComponentListener (this);
}

void AshesEditor::showImagePage (bool on)
{
    imagePage = map.showImage = on;
    for (auto* c : plateSound) if (c != nullptr) c->setVisible (! on);
    for (auto* c : plateImage) if (c != nullptr) c->setVisible (on);
    if (gear != nullptr) gear->setTopLeftPosition (on ? 820 : 530, on ? 3 : 179);
    map.repaint();
}

void AshesEditor::openSettings()
{
    if (gear == nullptr) return;
    juce::CallOutBox::launchAsynchronously (withFxSwitch (std::make_unique<SettingsPanel> (proc)), getLocalArea (gear, gear->getLocalBounds()), this);
}

void AshesEditor::tick()
{
    const auto& v = map.current();
    const int m = v.method;
    if (freezeButton != nullptr && freezeButton->getToggleState() != v.freeze) freezeButton->setToggleState (v.freeze, juce::dontSendNotification);

    if (map.mirrors != nullptr && map.mirrors->isVisible() != imagePage) showImagePage (imagePage);
    const bool imageOn = proc.getParam (pImage) > 0.5f;
    if (imageButton != nullptr && (imageButton->getToggleState() != imageOn || (imageButton->getButtonText() == "ON") != imageOn))
    { imageButton->setToggleState (imageOn, juce::dontSendNotification); imageButton->setButtonText (imageOn ? "ON" : "OFF"); }
    const bool holdOn = proc.getParam (pImgFreeze) > 0.5f;
    if (holdButton != nullptr && holdButton->getToggleState() != holdOn) holdButton->setToggleState (holdOn, juce::dontSendNotification);
    if (rowSlice != nullptr) rowSlice->setDimmed (choiceOf (proc, pImgClock) != icFree, "Clock on Free");
    if (rowFade != nullptr) rowFade->setLabel (proc.getParam (pImgFade) >= kFadeHold - 0.5f ? "Fade (off)" : "Fade");
    const bool echoes = proc.getParam (pImgEcho) > 0.5f;
    for (auto* r : echoRows) if (r != nullptr && r != rowEchoTime) r->setDimmed (! echoes, "Echo is 0");
    if (rowEchoTime != nullptr) rowEchoTime->setDimmed (! echoes || choiceOf (proc, pImgEchoClock) != 0, echoes ? "Echo Clock on Free" : "Echo is 0");
    for (auto* r : playRows) if (r != nullptr) r->setDimmed (AshesTraits::fx && choiceOf (proc, pImgNotes) == inTune, "Notes on Play");

    // what does not apply to the method now is dimmed, with the reason
    const bool gild = m == mGilded;
    for (int i = 0; i < 8; ++i)
        if (auto* r = gildRows[(size_t) i])
        {
            const bool applies = i < 4 ? (i == 1 ? (m == mGilded || m == mVoice) : gild)      // Partials, Noise, Prism, Blur
                                       : (i == 7 ? m != mPages : m != mPages);                     // Twins, Comb, Comb Space (Voice too since 0.5.0); Pluck
            r->setDimmed (! applies, "not in " + juce::String (kMethodChoices[juce::jlimit (0, kMethods - 1, m)]));
        }
    for (auto* r : { rowStretch, rowScatter })
        if (r != nullptr) r->setDimmed (m != mGilded && m != mTapestry, "Gilded or Tapestry");
    if (rowLikeness != nullptr) rowLikeness->setDimmed (m == mPages, "not in Pages");
    if (rowThread != nullptr) rowThread->setDimmed (m != mTapestry, "Tapestry only");
    if (rowCarrier != nullptr) rowCarrier->setDimmed (m != mVoice, "Voice only");
    if (rowGlide != nullptr) rowGlide->setDimmed (proc.getParam (pMono) < 0.5f, "Mono only");
    const bool loops = v.end >= endLoop;
    if (rowLoopFrom != nullptr) rowLoopFrom->setDimmed (! loops, "Loop or Bounce");
    if (rowLoopTo != nullptr) rowLoopTo->setDimmed (! loops, "Loop or Bounce");

    // the live pictures at the top of the cards
    for (auto* a : pageAnchor)
        if (a != nullptr && a->isShowing())
            if (auto* page = a->getParentComponent())
                page->repaint (0, 0, page->getWidth(), 80);
}

void AshesEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    if (AshesTraits::fx)
    {
        const auto& im = map.current().image;
        labels.add ("TONES"); values.add (fmt (pImgTones));
        labels.add ("SMEAR"); values.add (fmt (pImgSmear));
        labels.add ("ECHO");  values.add (fmt (pImgEcho));
        labels.add ("NOTES"); values.add (fmt (pImgNotes));
        rightLabel = "THE IMAGE";
        rightValue = ! map.current().imageOn ? "off" : (im.frozen ? "held" : (im.have ? "moving" : "waiting for sound"));
        return;
    }
    labels.add ("METHOD"); values.add (fmt (pMethod));
    labels.add ("BLEND");  values.add (fmt (pBlend));
    labels.add ("LIKENESS"); values.add (fmt (pLikeness));
    labels.add ("NOTES");  values.add (juce::String (map.current().voicesOn));
    rightLabel = "THE PAGES";
    auto nameOf = [this] (int s) { return map.pages[(size_t) s] != nullptr ? map.pages[(size_t) s]->soundName() : juce::String(); };
    rightValue = "A: " + nameOf (0) + ",  B: " + nameOf (1);
}

//==============================================================================
// Export: the sound as it plays, rendered offline on a private engine from a snapshot of the sounds, the painting and the settings
//==============================================================================
void AshesMap::exportMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "A held note (middle C, 3 s and its release)");
    m.addItem (2, "A chord (C, E, G)");
    m.addItem (3, "A low note (C two octaves down)");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (exportHit().toNearestInt())),
        [this] (int kind)
        {
            if (kind == 0) return;
            exportChooser = std::make_unique<juce::FileChooser> ("Save the sound as a WAV", sk::render::renderFolder ("Ashes").getChildFile (kind == 2 ? "Ashes chord.wav" : "Ashes note.wav"), "*.wav");
            exportChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                [this, kind] (const juce::FileChooser& fc)
                {
                    auto f = fc.getResult();
                    if (f == juce::File()) return;
                    exportWav (kind, f.withFileExtension ("wav"));
                });
        });
}

void AshesMap::exportWav (int kind, juce::File file)
{
    std::vector<float> audio, meta, params ((size_t) typed.numParams());
    typed.readLatestMemory (audio, meta);
    for (int i = 0; i < typed.numParams(); ++i) params[(size_t) i] = typed.getParam (i);
    std::string mask = "ashes1:"; static const char* hx = "0123456789abcdef";
    for (auto v : shadow) { mask += hx[v >> 4]; mask += hx[v & 15]; }
    // a held picture goes along; without one, notes on Play would have nothing to play: they play the pages then
    const bool image = params[(size_t) pImage] > 0.5f;
    std::string held; if (image && params[(size_t) pImgFreeze] > 0.5f) held = typed.engineForUi().image().save();
    if (! held.empty()) mask += ";img1:" + held;
    else if (params[(size_t) pImgNotes] > 1.5f) params[(size_t) pImgNotes] = (float) inPages;
    const double bpm = typed.hostBpm.load();
    const unsigned int seed = typed.currentSeed();
    const double rate = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
    exportState = 1; repaint();
    if (exportJob.valid()) exportJob.wait();
    juce::Component::SafePointer<AshesMap> sp (this);
    exportJob = std::async (std::launch::async, [this, sp, audio = std::move (audio), meta = std::move (meta), params = std::move (params), mask = std::move (mask), seed, rate, kind, file, image, bpm]
    {
        auto d = std::make_unique<Dsp>();
        d->prepare (rate);
        const int cap = d->memSlotCap();
        if (meta.size() >= 2 + (size_t) Dsp::SLOTS * 3)
        {
            size_t off = 0;
            for (int s = 0; s < Dsp::SLOTS; ++s)
            {
                const int len = juce::jlimit (0, cap, (int) meta[(size_t) (2 + s * 3)]);
                if (off + (size_t) len <= audio.size() && len > 0)
                    std::copy (audio.begin() + (long) off, audio.begin() + (long) off + len, d->memAudio().begin() + (long) s * cap);
                d->memMeta()[(size_t) (s * 3)] = (float) len;
                d->memMeta()[(size_t) (s * 3 + 1)] = meta[(size_t) (2 + s * 3 + 1)];
                d->memMeta()[(size_t) (s * 3 + 2)] = meta[(size_t) (2 + s * 3 + 2)];
                off += (size_t) meta[(size_t) (2 + s * 3)];
            }
            d->memorySwapped();
        }
        d->finishAnalysis();
        d->loadExtra (mask);
        d->regenerate (seed);
        if (image) d->setTransport (bpm, 0.0, false);
        d->setParams (params.data());
        const int root = kind == 3 ? 36 : 60;
        const int notes[3] = { root, root + 4, root + 7 };
        const int nn = kind == 2 ? 3 : 1;
        for (int i = 0; i < nn; ++i) d->midiEvent (sk::inst::noteOn, 0, notes[i], 100);
        const int hold = (int) (3.0 * rate), total = hold + (int) ((image ? 8.0 : 2.5) * rate);   // (the repeats need longer)
        std::vector<float> L, R; L.reserve ((size_t) total); R.reserve ((size_t) total);
        double out[sk::MaxOut];
        for (int i = 0; i < total; ++i)
        {
            if (i == hold) for (int k = 0; k < nn; ++k) d->midiEvent (sk::inst::noteOff, 0, notes[k], 0);
            if ((i & 63) == 0) d->setParams (params.data());
            d->process (0, 0, out);
            L.push_back ((float) out[0]); R.push_back ((float) out[1]);
        }
        // the tail's silence is trimmed, with a short fade
        size_t last = L.size();
        while (last > (size_t) hold && std::abs (L[last - 1]) < 0.0005f && std::abs (R[last - 1]) < 0.0005f) --last;
        last = std::min (L.size(), last + (size_t) (0.05 * rate));
        L.resize (last); R.resize (last);
        if (image) { const size_t n = std::min (last, (size_t) (0.3 * rate)); for (size_t i = 0; i < n; ++i) { const float q = (float) i / (float) n; L[last - 1 - i] *= q; R[last - 1 - i] *= q; } }
        const bool ok = sk::render::writeWav (file, L, R, rate);
        exportState = ok ? 2 : 3;
        juce::MessageManager::callAsync ([sp] { if (sp != nullptr) sp->repaint(); });
    });
}
