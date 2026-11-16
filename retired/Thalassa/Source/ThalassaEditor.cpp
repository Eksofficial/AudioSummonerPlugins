#include "ThalassaEditor.h"

using namespace tha;

namespace
{
    // Grimoire only (kit plugins have no Classic): a cold sea-green on a black-green ground, blood for the second colour
    void thalassaPalette()
    {
        skc::grimoireAccent() = { juce::Colour (0xff4fb8a0), juce::Colour (0xff9af0d0), juce::Colour (0xffc8483c), juce::Colour (0xff04110f) };
    }

    const juce::Colour kTeal (0xff4fb8a0), kTealHi (0xff9af0d0), kBlood (0xffd2433a), kBone (0xffcfd8cf), kDeep (0xff020807), kWater (0xff0a2a2a);

    juce::Path diamondPath (float x, float y, float hw, float hh)
    {
        juce::Path d;
        d.startNewSubPath (x, y - hh); d.lineTo (x + hw, y); d.lineTo (x, y + hh); d.lineTo (x - hw, y); d.closeSubPath();
        return d;
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.16f); }

    // a small caption on the plate: paints text, takes no clicks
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

    // the small gear in the plate's corner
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

    // what the old OUTPUT page held, in a call-out: headphones, LFE send, lock randomness, plus RESEED
    class ExtrasPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit ExtrasPanel (ThalassaProcessor& p)
            : proc (p), width (p, pWidth, "Width"),
              phones (p, p.headphonesParam(), "Headphones (Binaural)"), lfe (p, p.lfeParam(), "LFE Send"),
              lock (p, p.lockParam(), "Lock Randomness (repeatable)"), reseed ("RESEED")
        {
            reseed.onClick = [&p] { p.reroll(); };
            reseed.setTooltip ("Roll another night: new creatures, ships, creaks and bubbles.");
            for (juce::Component* c : { (juce::Component*) &width, (juce::Component*) &phones, (juce::Component*) &lfe, (juce::Component*) &lock, (juce::Component*) &reseed })
                addAndMakeVisible (c);
            setSize (320, 10 + 26 * 4 + 28 + 10);
            timerCallback();
            startTimerHz (5);
        }
        void resized() override
        {
            int y = 10;
            for (juce::Component* c : { (juce::Component*) &width, (juce::Component*) &phones, (juce::Component*) &lfe, (juce::Component*) &lock })
            {
                c->setBounds (10, y, getWidth() - 20, 22);
                y += 26;
            }
            reseed.setBounds (10, y, getWidth() - 20, 28);
        }
        void paint (juce::Graphics& g) override { g.fillAll (skc::bg); }

    private:
        void timerCallback() override
        {
            const bool surround = proc.getOutputMode() >= 2;
            lfe.setDimmed (! surround, "5.1 / 7.1 only");
            phones.setAlpha (surround ? 0.4f : 1.0f);
            phones.setInterceptsMouseClicks (! surround, ! surround);
        }
        ThalassaProcessor& proc;
        sk::ui::Row width;
        sk::ui::ToggleRow phones;
        sk::ui::Row lfe;
        sk::ui::ToggleRow lock;
        sk::ui::TextButton reseed;
    };

    // the eight recording slots (drop files on a tile or the row; click a tile to load or clear it)
    class RecordingsPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit RecordingsPanel (ThalassaProcessor& p)
            : typed (p), bank (p, { { "Creatures", 0, Dsp::CSLOTS }, { "Ambience loops", Dsp::CSLOTS, Dsp::SLOTS - Dsp::CSLOTS } }, Dsp::kMaxSeconds),
              note ("Creatures: calls, groans, whale or seal recordings (up to 15 s). Thalassa calls them from far away, never twice running, through the same water. Ambience loops: any steady underwater ambience (a hydrophone, a hull, a reef): each loops seamlessly, quietly round you, all the time. Drop files on the plate to fill the creature slots.")
        {
            addAndMakeVisible (bank);
            addAndMakeVisible (note);
            constexpr int w = 520;
            noteH = note.heightFor (w - 24);
            setSize (w, 10 + 48 + 8 + noteH + 10);
            update();
            startTimerHz (10);
        }
        ~RecordingsPanel() override { stopTimer(); }
        void resized() override
        {
            bank.setBounds (12, 10, getWidth() - 24, 48);
            note.setBounds (12, 10 + 48 + 8, getWidth() - 24, noteH);
        }
        void paint (juce::Graphics& g) override { g.fillAll (skc::panel); }

    private:
        void timerCallback() override { update(); }
        void update()
        {
            Dsp::View v;
            if (! typed.copyView (v)) return;
            std::vector<float> lens ((size_t) Dsp::SLOTS);
            for (int i = 0; i < Dsp::SLOTS; ++i) lens[(size_t) i] = v.slotLen[(size_t) i];
            bank.setLengths (lens);
        }
        ThalassaProcessor& typed;
        sk::ui::SoundBank<ThalassaProcessor> bank;
        sk::ui::Note note;
        int noteH = 30;
    };

    //==========================================================================
    // the small pictures at the head of the cards
    float norm (float v, int p) { const auto& i = kParams[p]; return juce::jlimit (0.0f, 1.0f, (v - i.lo) / (i.hi - i.lo)); }
    float logNorm (float v, float lo, float hi) { return juce::jlimit (0.0f, 1.0f, std::log (juce::jmax (v, lo) / lo) / std::log (hi / lo)); }

    void artPlace (juce::Graphics& g, juce::Rectangle<float> r, float range, float srcDepth, float seabed)
    {
        g.setGradientFill (juce::ColourGradient (kWater.withAlpha (0.8f), r.getX(), r.getY(), kDeep, r.getX(), r.getBottom(), false));
        g.fillRect (r);
        const float bedY = r.getY() + r.getHeight() * (0.55f + 0.4f * logNorm (seabed, 30.0f, 6000.0f));
        g.setColour (kTeal.withAlpha (0.25f));
        g.drawHorizontalLine ((int) r.getY() + 8, r.getX(), r.getRight());
        g.setColour (kBone.withAlpha (0.18f));
        g.drawHorizontalLine ((int) juce::jmin (bedY, r.getBottom() - 4.0f), r.getX(), r.getRight());
        const auto eye = juce::Point<float> (r.getX() + 16.0f, r.getY() + r.getHeight() * (0.3f + 0.3f * logNorm (srcDepth, 1.0f, 4000.0f)));
        const float sx = r.getX() + 16.0f + (r.getWidth() - 32.0f) * logNorm (range, 10.0f, 50000.0f);
        g.setColour (kBlood.withAlpha (0.9f));
        g.fillEllipse (eye.x - 4.0f, eye.y - 4.0f, 8.0f, 8.0f);
        g.setColour (kTealHi);
        g.fillPath (diamondPath (sx, eye.y, 5.0f, 5.0f));
        g.setColour (kTeal.withAlpha (0.5f));
        g.drawLine (eye.x + 4.0f, eye.y, sx - 5.0f, eye.y, 1.0f);
    }

    void artWater (juce::Graphics& g, juce::Rectangle<float> r, float channel, float murk, float surface, float waver)
    {
        g.setGradientFill (juce::ColourGradient (kWater.withAlpha (0.7f), r.getX(), r.getY(), kDeep, r.getX(), r.getBottom(), false));
        g.fillRect (r);
        g.setColour (kTeal.withAlpha (0.1f + 0.4f * channel));
        g.fillRect (r.getX(), r.getCentreY() - 3.0f - 4.0f * channel, r.getWidth(), 6.0f + 8.0f * channel);
        juce::Random rnd (11);
        g.setColour (kBone.withAlpha (0.12f + 0.4f * murk));
        for (int i = 0; i < 26; ++i) g.fillRect (r.getX() + rnd.nextFloat() * r.getWidth(), r.getY() + rnd.nextFloat() * r.getHeight(), 1.4f, 1.4f);
        juce::Path w;
        for (int i = 0; i <= 40; ++i)
        {
            const float x = r.getX() + r.getWidth() * (float) i / 40.0f;
            const float y = r.getY() + 9.0f + (2.0f + 6.0f * surface) * std::sin ((float) i * 0.7f) + 3.0f * waver * std::sin ((float) i * 1.9f);
            if (i == 0) w.startNewSubPath (x, y); else w.lineTo (x, y);
        }
        g.setColour (kTealHi.withAlpha (0.7f));
        g.strokePath (w, juce::PathStrokeType (1.3f));
    }

    void artBed (juce::Graphics& g, juce::Rectangle<float> r, float ocean, float ship, float ice, float vent)
    {
        g.setGradientFill (juce::ColourGradient (kWater.withAlpha (0.6f), r.getX(), r.getY(), kDeep, r.getX(), r.getBottom(), false));
        g.fillRect (r);
        for (int k = 0; k < 3; ++k)
        {
            juce::Path w;
            for (int i = 0; i <= 50; ++i)
            {
                const float x = r.getX() + r.getWidth() * (float) i / 50.0f;
                const float y = r.getCentreY() + (float) (k - 1) * 12.0f + (3.0f + 9.0f * ocean) * std::sin ((float) i * (0.3f + 0.17f * (float) k) + (float) k);
                if (i == 0) w.startNewSubPath (x, y); else w.lineTo (x, y);
            }
            g.setColour (kTeal.withAlpha (0.18f + 0.5f * ocean));
            g.strokePath (w, juce::PathStrokeType (1.2f));
        }
        g.setColour (kBone.withAlpha (0.2f + 0.7f * ship));
        juce::Path t; t.addTriangle (r.getX() + 14.0f, r.getY() + 12.0f, r.getX() + 30.0f, r.getY() + 12.0f, r.getX() + 22.0f, r.getY() + 4.0f);
        g.fillPath (t);
        g.setColour (kTealHi.withAlpha (0.1f + 0.8f * ice));
        g.drawLine (r.getRight() - 36.0f, r.getY() + 6.0f, r.getRight() - 26.0f, r.getY() + 18.0f, 1.4f);
        g.drawLine (r.getRight() - 26.0f, r.getY() + 18.0f, r.getRight() - 32.0f, r.getY() + 26.0f, 1.4f);
        g.setColour (kBlood.withAlpha (0.1f + 0.8f * vent));
        for (int i = 0; i < 4; ++i) g.drawLine (r.getCentreX() - 9.0f + (float) i * 6.0f, r.getBottom() - 4.0f, r.getCentreX() - 9.0f + (float) i * 6.0f + 2.0f, r.getBottom() - 8.0f - 12.0f * vent, 1.4f);
    }

    void artSmall (juce::Graphics& g, juce::Rectangle<float> r, float bubbles, float crackle, float sonar)
    {
        g.setGradientFill (juce::ColourGradient (kWater.withAlpha (0.6f), r.getX(), r.getY(), kDeep, r.getX(), r.getBottom(), false));
        g.fillRect (r);
        juce::Random rnd (5);
        g.setColour (kTealHi.withAlpha (0.2f + 0.7f * bubbles));
        for (int i = 0; i < 9; ++i)
        {
            const float rad = 1.2f + 3.4f * rnd.nextFloat() * (0.4f + bubbles);
            g.drawEllipse (r.getX() + 8.0f + rnd.nextFloat() * (r.getWidth() - 16.0f), r.getY() + 8.0f + rnd.nextFloat() * (r.getHeight() - 16.0f), rad, rad, 1.0f);
        }
        g.setColour (kBone.withAlpha (0.15f + 0.8f * crackle));
        for (int i = 0; i < 24; ++i) g.fillRect (r.getX() + rnd.nextFloat() * r.getWidth(), r.getBottom() - 4.0f - rnd.nextFloat() * 20.0f * (0.2f + crackle), 1.4f, 1.4f);
        g.setColour (kBlood.withAlpha (0.1f + 0.8f * sonar));
        const auto c = juce::Point<float> (r.getRight() - 22.0f, r.getY() + 20.0f);
        for (int i = 1; i <= 3; ++i) g.drawEllipse (c.x - 4.0f * (float) i, c.y - 4.0f * (float) i, 8.0f * (float) i, 8.0f * (float) i, 1.0f);
    }

    void artDeep (juce::Graphics& g, juce::Rectangle<float> r, float rec, float fant, float range)
    {
        g.setGradientFill (juce::ColourGradient (kDeep, r.getX(), r.getY(), kWater.withAlpha (0.5f), r.getCentreX(), r.getBottom(), true));
        g.fillRect (r);
        const float near = 1.0f - range;
        const float eyeR = 1.5f + 3.5f * near;
        const float cx = r.getCentreX() + 8.0f * rec - 8.0f * fant, cy = r.getCentreY();
        g.setColour (kBlood.withAlpha (0.1f + 0.85f * juce::jmax (rec, fant)));
        g.fillEllipse (cx - 9.0f - eyeR, cy - eyeR, eyeR * 2.0f, eyeR * 2.0f);
        g.fillEllipse (cx + 9.0f - eyeR, cy - eyeR, eyeR * 2.0f, eyeR * 2.0f);
        g.setColour (kBone.withAlpha (0.25f * rec));
        g.fillEllipse (cx - 8.0f - eyeR * 0.4f, cy - eyeR * 0.4f, eyeR * 0.8f, eyeR * 0.8f);
        g.fillEllipse (cx + 10.0f - eyeR * 0.4f, cy - eyeR * 0.4f, eyeR * 0.8f, eyeR * 0.8f);
    }

    void artSeal (juce::Graphics& g, juce::Rectangle<float> r, float level, float dry, float ceiling)
    {
        g.setGradientFill (juce::ColourGradient (kWater.withAlpha (0.5f), r.getX(), r.getY(), kDeep, r.getX(), r.getBottom(), false));
        g.fillRect (r);
        const float x0 = r.getX() + 14.0f, w = r.getWidth() - 28.0f;
        g.setColour (kTeal.withAlpha (0.2f));
        g.fillRect (x0, r.getCentreY() - 6.0f, w, 5.0f);
        g.setColour (kTealHi);
        g.fillRect (x0, r.getCentreY() - 6.0f, w * level, 5.0f);
        g.setColour (kBone.withAlpha (0.2f));
        g.fillRect (x0, r.getCentreY() + 6.0f, w, 5.0f);
        g.setColour (kBone.withAlpha (0.8f));
        g.fillRect (x0, r.getCentreY() + 6.0f, w * dry, 5.0f);
        g.setColour (kBlood);
        g.drawLine (x0 + w * ceiling, r.getY() + 10.0f, x0 + w * ceiling, r.getBottom() - 10.0f, 1.6f);
    }
}

juce::AudioProcessorEditor* ThalassaTraits::createEditor (sk::SkProcessorBase& p)
{
    thalassaPalette();
    return sk::ui::makeEditor<ThalassaEditor> (static_cast<ThalassaProcessor&> (p));
}

//==============================================================================
ThalassaMap::ThalassaMap (ThalassaProcessor& p) : MapBase (p), typed (p)
{
    callButton.onClick = [this] { typed.sendCommand (cmdCall); };
    callButton.setTooltip ("Call a creature now, from the recordings and the fantastical voices you have turned up.");
    addAndMakeVisible (callButton);
    pingButton.onClick = [this] { typed.sendCommand (cmdPing); };
    pingButton.setTooltip ("A sonar ping from far away, and its echoes.");
    addAndMakeVisible (pingButton);
    recButton.setTooltip ("Your recordings: eight creature calls and four ambience loops (drop files on the plate for the creatures).");
    addAndMakeVisible (recButton);
    juce::Random rnd (404);
    for (auto& m : motes2) { m.x = rnd.nextFloat(); m.y = rnd.nextFloat(); m.s = 0.4f + rnd.nextFloat() * 1.6f; m.v = 0.02f + rnd.nextFloat() * 0.06f; }
    for (auto& b : seabedBumps) b = rnd.nextFloat();
}

void ThalassaMap::resized()
{
    // plate coordinates (860 x 212); right column x 686 to 850
    callButton.setBounds (686, 130, 79, 26);
    pingButton.setBounds (771, 130, 79, 26);
    recButton.setBounds (686, 162, 164, 26);
}

bool ThalassaMap::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

int ThalassaMap::loadedCount() const
{
    int n = 0;
    for (int i = 0; i < Dsp::SLOTS; ++i) if (view.slotLen[(size_t) i] > 0.0f) ++n;
    return n;
}

void ThalassaMap::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    std::array<bool, Dsp::CSLOTS> taken {};
    for (int i = 0; i < Dsp::CSLOTS; ++i) taken[(size_t) i] = view.slotLen[(size_t) i] > 0.0f;
    int s = 0;
    for (auto& f : files)
    {
        if (! sk::render::isAudioFile (f)) continue;
        while (s < Dsp::CSLOTS && taken[(size_t) s]) ++s;
        if (s >= Dsp::CSLOTS) { error = "All eight creature slots are full: clear one first."; errorAge = 0.0f; break; }
        juce::String err;
        if (sk::render::loadFileToSlot (typed, juce::File (f), s, Dsp::kMaxSeconds, err)) taken[(size_t) s] = true;
        else { error = err; errorAge = 0.0f; }
        ++s;
    }
    repaint();
}

void ThalassaMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    clockT += 1.0f / 30.0f;
    errorAge += 1.0f / 30.0f;
    flash *= 0.9f; pingFlash *= 0.93f;
    if (haveView)
    {
        if (lastCalls >= 0 && view.calls != lastCalls) flash = 1.0f;
        if (lastPings >= 0 && view.pings != lastPings) pingFlash = 1.0f;
        lastCalls = view.calls; lastPings = view.pings; lastCracks = view.cracks;
    }
    recButton.setButtonText (loadedCount() > 0 ? juce::String ("RECORDINGS (") + juce::String (loadedCount()) + ")" : juce::String ("RECORDINGS"));
}

//==============================================================================
void ThalassaMap::paintSection (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float range = param (pRange), zs = param (pSrcDepth), zl = param (pListenDepth), H = juce::jmax (param (pSeabed), juce::jmax (zs, zl) + 5.0f);
    const float surface = param (pSurface), murk = param (pMurk), channel = param (pChannel) / 100.0f;
    const float surfY = r.getY() + 16.0f, bedY = r.getBottom() - 14.0f;
    const auto yOf = [&] (float depth) { return surfY + (bedY - surfY) * juce::jlimit (0.0f, 1.0f, depth / H); };

    g.setColour (kDeep);
    g.fillRect (r);
    g.setGradientFill (juce::ColourGradient (kWater.withAlpha (0.9f), r.getX(), surfY, kDeep, r.getX(), bedY, false));
    g.fillRect (juce::Rectangle<float> (r.getX(), surfY, r.getWidth(), bedY - surfY));

    // the sound channel: a faint band around the slowest depth
    g.setColour (kTeal.withAlpha (0.04f + 0.2f * channel));
    g.fillRect (r.getX(), yOf (H * 0.45f) - 6.0f - 10.0f * channel, r.getWidth(), 12.0f + 20.0f * channel);

    // murk: motes drifting slowly
    g.setColour (kBone.withAlpha (0.05f + 0.35f * murk / 100.0f));
    for (auto& m : motes2)
    {
        const float x = r.getX() + std::fmod (m.x + clockT * m.v * 0.3f, 1.0f) * r.getWidth();
        const float y = surfY + std::fmod (m.y - clockT * m.v * 0.2f + 1.0f, 1.0f) * (bedY - surfY);
        g.fillRect (x, y, m.s, m.s);
    }

    // the surface, as rough as it is
    {
        juce::Path w;
        const float amp = 1.0f + 5.0f * surface / 100.0f, speed = 1.0f + 3.0f * surface / 100.0f;
        for (float x = 0.0f; x <= r.getWidth(); x += 3.0f)
        {
            const float y = surfY + amp * std::sin (x * 0.09f + clockT * speed) + 0.6f * amp * std::sin (x * 0.23f - clockT * 1.7f * speed);
            if (x == 0.0f) w.startNewSubPath (r.getX() + x, y); else w.lineTo (r.getX() + x, y);
        }
        g.setColour (kTealHi.withAlpha (0.8f));
        g.strokePath (w, juce::PathStrokeType (1.4f));
    }
    // the seabed
    {
        juce::Path s;
        for (int i = 0; i < 24; ++i)
        {
            const float x = r.getX() + r.getWidth() * (float) i / 23.0f;
            const float y = bedY + 2.0f + 8.0f * seabedBumps[(size_t) i];
            if (i == 0) s.startNewSubPath (x, y); else s.lineTo (x, y);
        }
        s.lineTo (r.getRight(), r.getBottom()); s.lineTo (r.getX(), r.getBottom()); s.closeSubPath();
        g.setColour (juce::Colour (0xff10130f)); g.fillPath (s);
        g.setColour (kBone.withAlpha (0.35f)); g.strokePath (s, juce::PathStrokeType (1.0f));
    }

    // the rays: direct, off the surface, off the seabed
    const float xs = r.getX() + 24.0f, xl = r.getRight() - 24.0f, ys = yOf (zs), yl = yOf (zl);
    const float xSurf = xs + (xl - xs) * zs / juce::jmax (1.0f, zs + zl);
    const float xBed = xs + (xl - xs) * (H - zs) / juce::jmax (1.0f, (H - zs) + (H - zl));
    const float surfA = 0.55f * (1.0f - 0.7f * surface / 100.0f), bedA = 0.4f * (1.0f - 0.5f * murk / 100.0f);
    g.setColour (kTealHi.withAlpha (0.35f * surfA + 0.1f));
    g.drawLine (xs, ys, xSurf, surfY, 1.0f); g.drawLine (xSurf, surfY, xl, yl, 1.0f);
    g.setColour (kBone.withAlpha (0.4f * bedA + 0.05f));
    g.drawLine (xs, ys, xBed, bedY, 1.0f); g.drawLine (xBed, bedY, xl, yl, 1.0f);
    g.setColour (kTealHi.withAlpha (0.9f));
    g.drawLine (xs, ys, xl, yl, 1.6f);

    // the source (a diamond that rings with the input) and you (an eye)
    {
        const float pulse = haveView ? view.level : 0.0f;
        g.setColour (kTealHi);
        g.fillPath (diamondPath (xs, ys, 6.0f + 4.0f * pulse, 6.0f + 4.0f * pulse));
        g.setColour (kBlood);
        g.fillEllipse (xl - 5.0f, yl - 5.0f, 10.0f, 10.0f);
        g.setColour (kDeep);
        g.fillEllipse (xl - 1.8f, yl - 1.8f, 3.6f, 3.6f);
    }

    g.setColour (skc::dim);
    g.setFont (skc::sans (9.0f, true));
    g.drawText ("SURFACE", juce::Rectangle<float> (r.getX() + 4.0f, r.getY() + 1.0f, 80.0f, 12.0f), juce::Justification::centredLeft, false);
    g.drawText (juce::String ((int) H) + " m", juce::Rectangle<float> (r.getRight() - 84.0f, bedY - 14.0f, 80.0f, 12.0f), juce::Justification::centredRight, false);
    g.setColour (kTealHi);
    const juce::String rs = range >= 1000.0f ? juce::String (range / 1000.0f, 1) + " km" : juce::String ((int) range) + " m";
    g.drawText (rs, juce::Rectangle<float> (r.getCentreX() - 40.0f, bedY - 14.0f, 80.0f, 12.0f), juce::Justification::centred, false);
}

void ThalassaMap::paintScope (juce::Graphics& g, juce::Point<float> c, float R)
{
    const float maxM = juce::jmax (param (pCreatureRange), param (pRange)) * 1.15f;
    const float lmax = std::log10 (juce::jmax (maxM, 200.0f) / 10.0f);
    const auto rad = [&] (float m) { return R * juce::jlimit (0.0f, 1.0f, std::log10 (juce::jmax (m, 10.0f) / 10.0f) / lmax); };
    const auto pos = [&] (float az, float m) { const float rr = rad (m); return juce::Point<float> (c.x + std::sin (az) * rr, c.y - std::cos (az) * rr); };

    g.setGradientFill (juce::ColourGradient (kWater.withAlpha (0.55f), c.x, c.y, kDeep, c.x + R, c.y, true));
    g.fillEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);
    g.setColour (kTeal.withAlpha (0.35f));
    g.drawEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f, 1.2f);
    g.setFont (skc::sans (8.5f));
    for (float m : { 100.0f, 1000.0f, 10000.0f, 100000.0f })
        if (m < maxM)
        {
            const float rr = rad (m);
            g.setColour (kTeal.withAlpha (0.16f));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.0f);
            g.setColour (skc::dim.withAlpha (0.8f));
            g.drawText (m >= 1000.0f ? juce::String ((int) (m / 1000.0f)) + " km" : juce::String ((int) m) + " m", juce::Rectangle<float> (c.x + 2.0f, c.y - rr - 10.0f, 40.0f, 10.0f), juce::Justification::centredLeft, false);
        }
    g.setColour (kTeal.withAlpha (0.14f));
    g.drawLine (c.x - R, c.y, c.x + R, c.y, 1.0f);
    g.drawLine (c.x, c.y - R, c.x, c.y + R, 1.0f);

    // the sweep
    const float a0 = clockT * 0.7f;
    for (int i = 0; i < 26; ++i)
    {
        const float a = a0 - (float) i * 0.04f;
        g.setColour (kTealHi.withAlpha (0.2f * (1.0f - (float) i / 26.0f)));
        g.drawLine (c.x, c.y, c.x + std::sin (a) * R, c.y - std::cos (a) * R, 1.4f);
    }

    // a ping rolls outward
    if (haveView && view.pingAge < 7.0f)
    {
        const float rr = R * view.pingAge / 7.0f;
        g.setColour (kBone.withAlpha (0.55f * (1.0f - view.pingAge / 7.0f)));
        g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.4f);
    }

    // your source, straight ahead
    {
        const auto p = pos (0.0f, param (pRange));
        g.setColour (kTealHi);
        g.fillPath (diamondPath (p.x, p.y, 5.0f, 5.0f));
        g.setColour (skc::dim);
        g.setFont (skc::sans (8.5f, true));
        g.drawText ("SOURCE", juce::Rectangle<float> (p.x + 7.0f, p.y - 6.0f, 50.0f, 12.0f), juce::Justification::centredLeft, false);
    }

    if (haveView)
    {
        if (view.shipOn)
        {
            const auto p = pos (view.shipAz, view.shipRange);
            g.setColour (kBone.withAlpha (0.35f + 0.6f * view.shipLevel));
            juce::Path t; t.addTriangle (p.x - 4.0f, p.y + 3.0f, p.x + 4.0f, p.y + 3.0f, p.x, p.y - 5.0f);
            g.fillPath (t);
        }
        for (auto& b : view.blips)
        {
            if (! b.on) continue;
            const auto p = pos (b.az, b.range);
            if (b.arriving)
            {
                const float ph = 0.5f + 0.5f * std::sin (clockT * 4.0f);
                g.setColour (kBlood.withAlpha (0.15f + 0.3f * ph));
                g.drawEllipse (p.x - 6.0f - 3.0f * ph, p.y - 6.0f - 3.0f * ph, 12.0f + 6.0f * ph, 12.0f + 6.0f * ph, 1.0f);
                continue;
            }
            const float lv = juce::jlimit (0.15f, 1.0f, b.level + 0.2f);
            g.setColour (kBlood.withAlpha (0.18f * lv));
            g.fillEllipse (p.x - 14.0f, p.y - 14.0f, 28.0f, 28.0f);
            if (b.kind == 0)
            {
                g.setColour (kBlood.withAlpha (0.4f + 0.6f * lv));
                g.fillEllipse (p.x - 3.5f, p.y - 3.5f, 7.0f, 7.0f);
            }
            else
            {
                // the not-quite-real ones show as a pair of eyes
                g.setColour (kBlood.withAlpha (0.4f + 0.6f * lv));
                g.fillEllipse (p.x - 6.5f, p.y - 2.0f, 4.0f, 4.0f);
                g.fillEllipse (p.x + 2.5f, p.y - 2.0f, 4.0f, 4.0f);
            }
        }
    }

    // you, in the middle
    g.setColour (kBlood);
    g.fillEllipse (c.x - 3.5f, c.y - 3.5f, 7.0f, 7.0f);
    g.setColour (kDeep);
    g.fillEllipse (c.x - 1.3f, c.y - 1.3f, 2.6f, 2.6f);
}

void ThalassaMap::paint (juce::Graphics& g)
{
    beginClip (g);
    g.setColour (kDeep.withAlpha (0.55f));
    g.fillAll();

    // the middle of the plate; the lists stand clear of the glow on either side
    g.saveState();
    g.reduceClipRegion (juce::Rectangle<int> (232, 0, 448, getHeight()));

    paintSection (g, juce::Rectangle<float> (238.0f, 12.0f, 190.0f, 188.0f));
    paintScope (g, { 556.0f, 106.0f }, 92.0f);

    if (flash > 0.02f)
    {
        g.setColour (kBlood.withAlpha (0.12f * flash));
        g.fillAll();
    }
    if (dropping)
    {
        g.setColour (kDeep.withAlpha (0.7f));
        g.fillRect (232, 0, 448, getHeight());
        g.setColour (kTealHi);
        g.setFont (captionFont().withHeight (18.0f));
        g.drawText ("DROP RECORDINGS", juce::Rectangle<int> (232, 0, 448, getHeight()), juce::Justification::centred, false);
    }
    g.restoreState();

    // a line on where you are, under the Perspective list
    {
        static const char* notes[4] = { "Open water. Far things reach you late, dull and smeared.",
                                        "At the surface. Your head breaks the water now and then.",
                                        "Inside a steel hull. The sea comes through the plates.",
                                        "In a helmet. Your own breath, close and loud." };
        const int pe = juce::jlimit (0, 3, (int) std::lround (param (pPerspective)));
        g.setColour (skc::dim);
        g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (10.0f));
        g.drawFittedText (notes[pe], juce::Rectangle<int> (16, 164, 206, 42), juce::Justification::topLeft, 3);
    }
    {
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.0f));
        g.drawText (error.isNotEmpty() && errorAge < 6.0f ? error : juce::String ("drop sound files on the plate"), juce::Rectangle<int> (686, 192, 164, 14), juce::Justification::centred, false);
    }

    // a vignette over everything: the dark presses in
    {
        const auto b = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), b.getCentreX(), b.getCentreY(),
                                                 juce::Colours::black.withAlpha (0.55f), b.getX(), b.getY(), true));
        g.fillRect (b);
    }
    endClip (g);
}

//==============================================================================
ThalassaEditor::ThalassaEditor (ThalassaProcessor& p)
    : Editor (p, { "Thal", "assa", "the sea answers, and something answers it",
                   "THALASSA", "UNDERWATER AMBIENCE", { "THALASSA" }, sk::ui::Emblem::eye, 3, "BOOK II", 2, 6 }),
      typed (p), map (p)
{
    setMap (map);

    // ---- the plate: Perspective and Width on the left, Calls, Size and Travel on the right (plate coordinates, 860 x 212)
    plate (std::make_unique<Caption> ("WHERE YOU ARE"), { 18, 6, 200, 18 });
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pPerspective, 1);
        cg->setListStyle (true);
        plate (std::move (cg), { 14, 24, 208, 100 });
    }
    plate (std::make_unique<sk::ui::Row> (proc, pEnclosure, "Enclosure"), { 14, 130, 208, 22 });
    plate (std::make_unique<Caption> ("CALLS"), { 690, 6, 130, 18 });
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pTrigger, 1);
        cg->setListStyle (true);
        plate (std::move (cg), { 686, 24, 164, 75 });
    }
    plate (std::make_unique<sk::ui::Row> (proc, pSize, "Size"), { 686, 102, 164, 22 });
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: width, headphones (binaural), LFE send, lock randomness and RESEED (another night).");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 830, 5, 22, 22 });
    }
    map.recButton.onClick = [this] { openRecordings(); };

    // ---- the row of six cards
    constexpr int d = 56;
    auto P = [this] (int i) { return typed.getParam (i); };

    wideCard (0, "THE PLACE", "range and depth", [P] (juce::Graphics& g, juce::Rectangle<float> r)
              { artPlace (g, r, P (pRange), P (pSrcDepth), P (pSeabed)); });
    dial (0, pRange, "Range", d);
    row (0, pSrcDepth, "Source Depth");
    row (0, pListenDepth, "Listener Depth");
    row (0, pSeabed, "Seabed");

    wideCard (0, "THE WATER", "what it does to sound", [P] (juce::Graphics& g, juce::Rectangle<float> r)
              { artWater (g, r, P (pChannel) / 100.0f, P (pMurk) / 100.0f, P (pSurface) / 100.0f, P (pWaver) / 100.0f); });
    dial (0, pChannel, "Channel", d);
    row (0, pMurk, "Murk");
    row (0, pSurface, "Surface");
    row (0, pWaver, "Waver");

    wideCard (0, "THE BED", "what is always there", [P] (juce::Graphics& g, juce::Rectangle<float> r)
              { artBed (g, r, P (pBed) / 100.0f, P (pShip) / 100.0f, P (pIce) / 100.0f, P (pVent) / 100.0f); });
    dial (0, pBed, "Ocean", d);
    row (0, pShip, "Ships");
    row (0, pIce, "Ice");
    row (0, pVent, "Vents");

    wideCard (0, "THE SMALL THINGS", "bubbles, shrimp, loops", [P] (juce::Graphics& g, juce::Rectangle<float> r)
              { artSmall (g, r, P (pBubbles) / 100.0f, P (pCrackle) / 100.0f, P (pSonar) / 100.0f); });
    dial (0, pBubbles, "Bubbles", d);
    row (0, pCrackle, "Crackle");
    row (0, pSonar, "Sonar");
    row (0, pLoops, "Loops");

    wideCard (0, "THE DEEP", "what calls from far away", [P] (juce::Graphics& g, juce::Rectangle<float> r)
              { artDeep (g, r, P (pRecordings) / 100.0f, P (pFantastical) / 100.0f, logNorm (P (pCreatureRange), 100.0f, 40000.0f)); });
    dial (0, pRecordings, "Recordings", d);
    row (0, pFantastical, "Fantastical");
    row (0, pCreatureRange, "Creature Range");
    row (0, pGap, "Gap");

    wideCard (0, "THE SEAL", "what leaves", [P] (juce::Graphics& g, juce::Rectangle<float> r)
              { artSeal (g, r, norm (P (pOutput), pOutput), P (pDry) / 100.0f, norm (P (pCeiling), pCeiling)); });
    dial (0, pOutput, "Level", d);
    row (0, pInput, "Input");
    row (0, pDry, "Dry");
    row (0, pTravel, "Travel Time");

    finish();
}

void ThalassaEditor::openExtras()
{
    if (gearButton == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (typed), gearButton->getBounds(), this);
}

void ThalassaEditor::openRecordings()
{
    juce::CallOutBox::launchAsynchronously (std::make_unique<RecordingsPanel> (typed), getLocalArea (&map, map.recButton.getBounds()), this);
}

void ThalassaEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("RANGE");  values.add (fmt (pRange));
    labels.add ("VIEW");   values.add (fmt (pPerspective));
    rightLabel = "YOU ARE AT";
    rightValue = fmt (pListenDepth);
}
