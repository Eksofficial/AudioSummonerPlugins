#include "FarcallEditor.h"
#include "SkCard.h"
#include <algorithm>
#include <cmath>

using namespace fcl;

// Farcall 2.0: the wide Hand (frame 3, "The Three Dials"): a plate over three cards, WHERE, WHAT'S BETWEEN, WHAT HEARS IT.
// Syntax-checked only (no JUCE here); not seen in a build yet.

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;

    void farcallPalette()
    {
        // Grimoire only (kit plugins have no Classic): pale glacier blue on a cold slate ground, old gold for the second colour
        skc::grimoireAccent() = { juce::Colour (0xff6fc0d8), juce::Colour (0xffd9f1f7), juce::Colour (0xffd9b26a), juce::Colour (0xff112029) };
        // the rite chip (DRAG THE SET) reads this palette
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;
        P.panel = juce::Colour (0xff111a20);
        P.line = juce::Colour (0xff2c3e49);
        P.ink = juce::Colour (0xffe8eef0);
        P.dim = juce::Colour (0xff8a9ea8);
        P.accent = juce::Colour (0xff6fc0d8);
        P.accent2 = juce::Colour (0xffd9f1f7);
        P.glow = juce::Colour (0xff7ad0ea);
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }

    // each material has a colour (the slab is drawn in it)
    juce::Colour materialColour (int m)
    {
        static const juce::uint32 c[7] = { 0xff8a9ea8, 0xff9aa0ab, 0xff8fa4bd, 0xffb5834a, 0xffc4606a, 0xffc6d2e2, 0xff7fd6e8 };
        return juce::Colour (c[juce::jlimit (0, 6, m)]);
    }
    juce::Colour barrierColour (int b)
    {
        static const juce::uint32 c[6] = { 0xff8a9ea8, 0xffb09a76, 0xff8aa0b4, 0xff4aa3d6, 0xff7fd6e8, 0xffc59a5a };
        return juce::Colour (c[juce::jlimit (0, 5, b)]);
    }

    using PV = std::function<float (int)>;

    // a small gold caption on the plate: paints text, takes no clicks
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

    // the rest of the old window: closeness, doppler, ground, scatter, levels, output, ceiling, headphones, lfe, lock
    class ExtrasPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit ExtrasPanel (FarcallProcessor& p)
            : proc (p), closest (p, pClosest, "Closest"), doppler (p, pDoppler, "Doppler"), ground (p, pGround, "Ground"), scatter (p, pScatter, "Scatter"),
              match (p, pMatch, "Match levels (renders)"), output (p, pOutput, "Output"), ceiling (p, pCeiling, "Ceiling"),
              phones (p, p.headphonesParam(), "Headphones (Binaural)"), lfe (p, p.lfeParam(), "LFE Send"),
              lock (p, p.lockParam(), "Lock Randomness (repeatable)")
        {
            for (juce::Component* c : all()) addAndMakeVisible (c);
            setSize (340, 10 + 26 * 10 + 10);
            timerCallback();
            startTimerHz (5);
        }
        void resized() override
        {
            int y = 10;
            for (juce::Component* c : all()) { c->setBounds (10, y, getWidth() - 20, 22); y += 26; }
        }
        void paint (juce::Graphics& g) override { g.fillAll (skc::bg); }

    private:
        std::array<juce::Component*, 10> all() { return { &closest, &doppler, &ground, &scatter, &match, &output, &ceiling, &phones, &lfe, &lock }; }
        void timerCallback() override
        {
            const bool surround = proc.getOutputMode() >= 2;
            lfe.setDimmed (! surround, "5.1 / 7.1 only");
            phones.setAlpha (surround ? 0.4f : 1.0f);
            phones.setInterceptsMouseClicks (! surround, ! surround);
        }
        FarcallProcessor& proc;
        sk::ui::Row closest, doppler, ground, scatter;
        sk::ui::ToggleRow match;
        sk::ui::Row output, ceiling;
        sk::ui::ToggleRow phones;
        sk::ui::Row lfe;
        sk::ui::ToggleRow lock;
    };

    //==========================================================================
    // card I, WHERE: you on the left, the bell out on the ground, the way it travels
    void artWhere (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float u = juce::jlimit (0.0f, 1.0f, pv (pDistance) * 0.01f);
        const float gy = r.getBottom() - 14.0f, x0 = r.getX() + 18.0f, x1 = r.getRight() - 18.0f;
        const float bx = x0 + 22.0f + (x1 - x0 - 30.0f) * std::pow (u, 0.7f);
        g.setColour (skc::border);
        g.drawLine (r.getX() + 6.0f, gy, r.getRight() - 6.0f, gy, 1.0f);
        for (int i = 1; i <= 4; ++i)   // distance ticks
            g.fillRect (x0 + 22.0f + (x1 - x0 - 30.0f) * (float) i / 4.0f, gy - 3.0f, 1.0f, 6.0f);
        // you
        juce::Path me; me.addTriangle (x0 - 6.0f, gy, x0 + 6.0f, gy, x0, gy - 14.0f);
        g.setColour (skc::text); g.fillPath (me);
        // rings from the bell to you
        const float lv = v != nullptr ? juce::jlimit (0.0f, 1.0f, v->level) : 0.0f;
        for (int i = 0; i < 3; ++i)
        {
            const float f = (float) (i + 1) / 3.0f, rr = (bx - x0) * f * 0.5f;
            g.setColour (skc::brass.withAlpha ((0.14f + 0.3f * lv) * (1.0f - 0.25f * (float) i)));
            g.drawEllipse (bx - rr * 1.6f - 2.0f, gy - rr * 1.2f, rr * 3.2f, rr * 2.4f, 1.0f);
        }
        // the bell
        juce::Path b; b.startNewSubPath (bx - 7.0f, gy - 1.0f); b.quadraticTo (bx - 6.0f, gy - 15.0f, bx, gy - 17.0f); b.quadraticTo (bx + 6.0f, gy - 15.0f, bx + 7.0f, gy - 1.0f); b.closeSubPath();
        g.setColour (skc::spark); g.fillPath (b);
        g.fillEllipse (bx - 2.0f, gy - 3.0f, 4.0f, 4.0f);
        // the way it goes
        const int mo = juce::jlimit (0, 3, juce::roundToInt (pv (pMotion)));
        g.setColour (skc::alert.withAlpha (mo == 0 ? 0.0f : 0.8f));
        auto arrow = [&] (float a, float b2) { g.drawArrow (juce::Line<float> (a, gy - 26.0f, b2, gy - 26.0f), 1.4f, 7.0f, 6.0f); };
        if (mo == 1) arrow (bx, x0 + 14.0f);
        else if (mo == 2) arrow (bx, x1 - 4.0f);
        else if (mo == 3) { arrow (x1 - 4.0f, x0 + 14.0f); }
        if (v != nullptr && v->moving)
        {
            const float pu = v->motionU;
            const float px = mo == 1 ? bx + (x0 + 22.0f - bx) * pu : mo == 2 ? bx + (x1 - bx) * pu : x1 + (x0 - x1) * pu;
            g.setColour (skc::alert); g.fillEllipse (px - 3.0f, gy - 29.0f, 6.0f, 6.0f);
        }
        g.setColour (skc::dim);
        g.setFont (skc::sans (10.5f, true));
        const float m = v != nullptr ? v->metres : pv (pDistance) * 0.01f * pv (pRange);
        g.drawText (juce::String (m < 10.0f ? juce::String (m, 1) : juce::String (juce::roundToInt (m))) + " m",
                    juce::Rectangle<float> (r.getRight() - 64.0f, r.getY() + 2.0f, 60.0f, 14.0f), juce::Justification::centredRight, false);
    }

    // card II, WHAT'S BETWEEN: a section of the wall, three ways the sound gets to you
    void artBetween (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const int mat = juce::jlimit (0, 6, juce::roundToInt (pv (pMaterial))), bar = juce::jlimit (0, 5, juce::roundToInt (pv (pBarrier)));
        const float amt = juce::jlimit (0.0f, 1.0f, pv (pAmount) * 0.01f), op = juce::jlimit (0.0f, 1.0f, pv (pOpening) * 0.01f);
        const bool slab = mat > 0 || bar > 0;
        const auto col = mat > 0 ? materialColour (mat) : barrierColour (bar);
        const float cx = r.getCentreX(), top = r.getY() + 6.0f, bot = r.getBottom() - 6.0f, mid = (top + bot) * 0.5f;
        const float w = 6.0f + 24.0f * amt;
        const float ex = r.getX() + 16.0f, sx = r.getRight() - 16.0f;
        // you and the sound
        g.setColour (skc::text); g.fillEllipse (ex - 4.0f, mid - 4.0f, 8.0f, 8.0f);
        g.setColour (skc::spark); g.fillEllipse (sx - 4.0f, mid - 4.0f, 8.0f, 8.0f);
        // the three paths: through, over the edge, through the gap
        const float pB = juce::jlimit (0.0f, 1.0f, juce::jmax (v != nullptr ? v->pathB : 0.0f, slab ? 0.75f - 0.55f * amt : 0.0f) * (slab ? 1.0f : 0.0f));
        const float pA = juce::jlimit (0.0f, 1.0f, juce::jmax (v != nullptr ? v->pathA : 0.0f, (slab && bar == 2 ? 0.7f : 0.0f)));
        const float pC = juce::jlimit (0.0f, 1.0f, juce::jmax (v != nullptr ? v->pathC : 0.0f, op * 0.9f));
        if (! slab) { g.setColour (skc::brass.withAlpha (0.75f)); g.drawLine (ex + 6.0f, mid, sx - 6.0f, mid, 1.4f); }
        if (slab)
        {
            // the slab
            const auto s = juce::Rectangle<float> (cx - w * 0.5f, top, w, bot - top);
            g.setColour (col.withAlpha (mat == 5 ? 0.35f : 0.8f)); g.fillRect (s);
            g.setColour (col.brighter (0.4f).withAlpha (0.5f));
            for (float y = top + 6.0f; y < bot; y += 9.0f) g.drawLine (s.getX() + 2.0f, y, s.getRight() - 2.0f, y - 3.0f, 1.0f);   // the grain
            g.setColour (col.brighter (0.6f)); g.drawRect (s, 1.0f);
            if (op > 0.0f)   // the gap
            {
                const float gh = 3.0f + 14.0f * op, gy = top + (bot - top) * 0.62f;
                g.setColour (skc::bg); g.fillRect (cx - w * 0.5f - 1.0f, gy - gh * 0.5f, w + 2.0f, gh);
                g.setColour (skc::alert.withAlpha (0.4f + 0.6f * pC));
                g.drawLine (cx - w * 0.5f - 1.0f, gy - gh * 0.5f, cx + w * 0.5f + 1.0f, gy - gh * 0.5f, 1.0f);
                g.drawLine (cx - w * 0.5f - 1.0f, gy + gh * 0.5f, cx + w * 0.5f + 1.0f, gy + gh * 0.5f, 1.0f);
                // C: through the gap, a whistle
                juce::Path c; c.startNewSubPath (sx - 5.0f, mid); c.quadraticTo (cx + w, gy, cx, gy); c.quadraticTo (cx - w, gy, ex + 5.0f, mid);
                g.setColour (skc::alert.withAlpha (0.25f + 0.7f * pC)); g.strokePath (c, juce::PathStrokeType (1.4f));
                g.setFont (skc::sans (9.0f, true));
                g.drawText ("~", juce::Rectangle<float> (cx - 8.0f, gy - 20.0f, 16.0f, 12.0f), juce::Justification::centred, false);
            }
            // B: straight through the mass, the waves grow weaker
            juce::Path b; b.startNewSubPath (sx - 5.0f, mid);
            for (float x = sx - 5.0f; x > ex + 5.0f; x -= 3.0f)
            {
                const float inside = (x > cx - w * 0.5f && x < cx + w * 0.5f) ? 1.0f : 0.0f;
                b.lineTo (x, mid + std::sin (x * 0.7f) * (1.0f + 3.0f * pB * (1.0f - 0.8f * inside)));
            }
            g.setColour (skc::brass.withAlpha (0.2f + 0.75f * pB)); g.strokePath (b, juce::PathStrokeType (1.4f));
            // A: round the top edge
            juce::Path a; a.startNewSubPath (sx - 5.0f, mid - 3.0f); a.quadraticTo (cx + w * 0.5f, top - 4.0f, cx, top - 3.0f); a.quadraticTo (cx - w * 0.5f, top - 4.0f, ex + 5.0f, mid - 3.0f);
            g.setColour (skc::steel.withAlpha (0.2f + 0.75f * pA)); g.strokePath (a, juce::PathStrokeType (1.4f));
        }
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.5f, true));
        g.drawText (mat > 0 ? juce::String (kMaterials[mat]).toUpperCase() : (bar > 0 ? juce::String (kBarriers[bar]).toUpperCase() : juce::String ("OPEN")),
                    juce::Rectangle<float> (r.getX() + 4.0f, r.getY() + 1.0f, 120.0f, 12.0f), juce::Justification::centredLeft, false);
    }

    // card III, WHAT HEARS IT: a small room with echoes, early reflections, a haunting and weather
    void artHears (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const int sp = juce::jlimit (0, 4, juce::roundToInt (pv (pSpace))), haunt = juce::jlimit (0, 6, juce::roundToInt (pv (pHaunt)));
        const float room = juce::jlimit (0.0f, 1.0f, pv (pRoom) * 0.01f), jit = juce::jlimit (0.0f, 1.0f, pv (pJitter) * 0.01f);
        const float ech = pv (pHEchoes) * 0.01f, whi = pv (pHWhispers) * 0.01f, pre = pv (pHPresence) * 0.01f, wea = pv (pHWeather) * 0.01f;
        static const float size[5] = { 1.0f, 0.78f, 1.0f, 0.82f, 0.9f };
        const auto box = r.reduced (10.0f, 8.0f).withSizeKeepingCentre (r.getWidth() * 0.9f * size[sp], r.getHeight() * 0.8f * (sp == 4 ? 0.9f : 1.0f));
        g.setColour (skc::border.withAlpha (0.5f + 0.4f * room));
        if (sp == 0) { const float dashes[] = { 3.0f, 4.0f }; juce::Path p; p.addRectangle (box); juce::Path d; juce::PathStrokeType (1.0f).createDashedStroke (d, p, dashes, 2); g.fillPath (d); }
        else if (sp == 4) { g.drawRoundedRectangle (box, box.getHeight() * 0.45f, 1.4f); }
        else g.drawRect (box, 1.4f);
        const auto src = juce::Point<float> (box.getRight() - 22.0f, box.getCentreY());
        const auto me = juce::Point<float> (box.getX() + 16.0f, box.getCentreY());
        const float lv = v != nullptr ? juce::jlimit (0.0f, 1.0f, v->level) : 0.0f;
        // the echoes
        for (int i = 1; i <= 3; ++i)
        {
            g.setColour (skc::brass.withAlpha ((0.08f + 0.5f * room * (haunt > 0 ? 0.4f + ech : 0.7f)) / (float) i));
            const float rr = 8.0f + (float) i * 11.0f * (0.6f + 0.4f * room);
            g.drawEllipse (src.x - rr, src.y - rr * 0.7f, rr * 2.0f, rr * 1.4f, 1.0f);
        }
        // the early reflections (Jitter): taps fanning off the walls, each a hair out of place
        if (jit > 0.0f)
        {
            juce::Random rn (17);
            for (int i = 0; i < 9; ++i)
            {
                const float y = box.getY() + 4.0f + (box.getHeight() - 8.0f) * (float) i / 8.0f;
                const float wob = (rn.nextFloat() - 0.5f) * 10.0f * jit;
                g.setColour (skc::steel.withAlpha (0.2f + 0.6f * jit));
                g.drawLine (src.x - 10.0f, src.y, box.getCentreX() + wob, (i & 1) ? box.getY() + 1.0f : box.getBottom() - 1.0f, 0.8f);
                (void) y;
            }
        }
        g.setColour (skc::text); g.fillEllipse (me.x - 3.5f, me.y - 3.5f, 7.0f, 7.0f);
        g.setColour (skc::spark); g.fillEllipse (src.x - 4.0f, src.y - 4.0f, 8.0f, 8.0f);
        // the haunting: a pale presence an octave below, whispers
        if (haunt > 0)
        {
            const auto gc = juce::Colour (0xffb9a4ff);
            g.setColour (gc.withAlpha (0.12f + 0.4f * pre));
            g.fillEllipse (src.x - 28.0f - 16.0f * pre, src.y - 6.0f, 20.0f, 20.0f);
            for (int i = 0; i < 4; ++i)
            {
                g.setColour (gc.withAlpha (0.1f + 0.5f * whi));
                g.drawLine (box.getX() + 28.0f + (float) i * 7.0f, box.getBottom() - 6.0f, box.getX() + 24.0f + (float) i * 7.0f, box.getBottom() - 6.0f - 5.0f - 6.0f * (float) (i & 1), 1.0f);
            }
        }
        if (wea > 0.0f)
        {
            g.setColour (skc::steel.withAlpha (0.2f + 0.6f * wea));
            for (int i = 0; i < 6; ++i) { const float x = box.getX() + 8.0f + (float) i * (box.getWidth() - 16.0f) / 5.0f; g.drawLine (x, box.getY() - 1.0f + 2.0f * wea, x - 3.0f, box.getY() + 4.0f + 6.0f * wea, 1.0f); }
        }
        g.setColour (skc::dim.withAlpha (0.4f + 0.6f * lv));
        g.setFont (skc::sans (9.5f, true));
        g.drawText (juce::String (kSpaces[sp]).toUpperCase() + (haunt > 0 ? "  -  " + juce::String (kHaunts[haunt]).toUpperCase() : juce::String()),
                    juce::Rectangle<float> (r.getX() + 4.0f, r.getY() + 1.0f, r.getWidth() - 8.0f, 12.0f), juce::Justification::centredLeft, false);
    }

    double rmsOf (const std::vector<float>& L, const std::vector<float>& R, size_t n)
    {
        n = std::min ({ n, L.size(), R.size() });
        double s = 0.0;
        for (size_t i = 0; i < n; ++i) s += (double) L[i] * L[i] + (double) R[i] * R[i];
        return std::sqrt (s / (double) std::max<size_t> (1, n * 2));
    }
}

juce::AudioProcessorEditor* FarcallTraits::createEditor (sk::SkProcessorBase& p)
{
    farcallPalette();
    return sk::ui::makeEditor<FarcallEditor> (static_cast<FarcallProcessor&> (p));
}

//==============================================================================
FarcallMap::FarcallMap (FarcallProcessor& p)
    : MapBase (p), typed (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Farcall", [] (const sk::rite::TakeSet<FarcallProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<FarcallProcessor>::Out& out)
      {
          // the sound as it is (only used to level-match the takes)
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const size_t inLen = (size_t) std::max (1.0, s.meta[2] / ratio);
          double inRms = 0.0;
          {
              const size_t n = std::min<size_t> ((size_t) s.meta[2], s.audio.size());
              double acc = 0.0;
              for (size_t i = 0; i < n; ++i) acc += (double) s.audio[i] * s.audio[i];
              inRms = std::sqrt (acc / (double) std::max<size_t> (1, n));
          }
          const bool match = s.params[(size_t) pMatch] > 0.5f;
          const float range = juce::jmax (5.0f, s.params[(size_t) pRange]);
          const float pct[kTakes] = { juce::jmin (100.0f, 200.0f / range), 25.0f, 100.0f, 25.0f, 25.0f, 12.0f };
          const int barr[kTakes] = { 0, 0, 0, 1, 2, 3 };
          for (int k = 0; k <= kTakes; ++k)
          {
              auto p2 = s.params;
              if (k < kTakes) { p2[(size_t) pDistance] = pct[k]; p2[(size_t) pBarrier] = (float) barr[k]; }
              std::vector<float> L, R;
              if (! sk::render::renderOneShot<Dsp> (p2, s.seed, s.rate, s.audio, s.meta, cmdPlay, 30.0, cancel, L, R)) return false;
              if (match && k < kTakes)
              {
                  const double r = rmsOf (L, R, inLen);
                  double gain = r > 1.0e-9 ? inRms / r : 1.0;
                  gain = juce::jlimit (0.25, 60.0, gain);
                  float pk = 1.0e-6f;
                  for (size_t i = 0; i < L.size(); ++i) pk = juce::jmax (pk, std::abs (L[i]), std::abs (R[i]));
                  gain = juce::jmin (gain, 0.97 / (double) pk);
                  for (auto& v : L) v = (float) (v * gain);
                  for (auto& v : R) v = (float) (v * gain);
              }
              out.labels.push_back (k < kTakes ? juce::String (kTakeNames[k]) : "Dial " + juce::String (juce::roundToInt (s.params[(size_t) pDistance])) + "pct");
              out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
          }
          return true;
      })
{
    playButton.onClick = [this] { typed.sendCommand (cmdPlay); };
    playButton.setTooltip ("Play the bound sound through the field again.");
    loadButton.onClick = [this] { browse(); };
    loadButton.setTooltip ("Load a sound file (or drop one on the plate).");
    forgetButton.onClick = [this] { forget(); };
    forgetButton.setTooltip ("Forget the bound sound: Farcall carries only the track, live.");
    for (juce::Component* c : { (juce::Component*) &playButton, (juce::Component*) &loadButton, (juce::Component*) &forgetButton }) addAndMakeVisible (c);

    chip.readyText = "DRAG THE SET";
    chip.busyText = "RINGING THE SET...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the sound Near, Mid, Far, through a Wall, around a Corner, under Water, and as the dial is now, into your DAW or game project. Right-click to save copies.");
    addAndMakeVisible (chip);
}

void FarcallMap::resized()
{
    MapBase::resized();
    // the middle of the plate: x 332 to 636, clear of the option lists either side
    playButton.setBounds (332, 70, 96, 24);
    loadButton.setBounds (436, 70, 96, 24);
    forgetButton.setBounds (540, 70, 96, 24);
    chip.setBounds (332, 100, 304, 26);
}

void FarcallMap::browse()
{
    sound.browse ([safe = juce::Component::SafePointer<FarcallMap> (this)] (const juce::String& err)
    {
        if (safe != nullptr && err.isNotEmpty()) safe->say (err);
    });
}

void FarcallMap::forget() { sound.forget(); repaint(); }

void FarcallMap::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f))
        {
            juce::String err;
            if (sound.load (juce::File (f), err)) { say ("Bound: " + juce::File (f).getFileNameWithoutExtension()); typed.sendCommand (cmdPlay); }
            else say (err);
            break;
        }
    repaint();
}

float FarcallMap::fieldX (float distPct) const
{
    const auto f = fieldRect();
    return f.getX() + 30.0f + (f.getWidth() - 50.0f) * std::pow (juce::jlimit (0.0f, 1.0f, distPct * 0.01f), 0.7f);
}

void FarcallMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    if (haveView)
    {
        const bool changed = sound.poll (view.memVersion);
        if (lastCaptures >= 0 && view.captures != lastCaptures) sound.captured();
        lastCaptures = view.captures;
        set.poll (changed, sound.hasSound());
    }
    if (msgTicks > 0) --msgTicks;
    levelSm += (view.level - levelSm) * 0.3f;
    // rings crossing the field from the bell to you
    waveT += 1.0f / 30.0f;
    if (waveT > 0.45f - 0.25f * levelSm) { waveT = 0.0f; if (waves.size() < 8) waves.push_back (0.0f); }
    for (auto& w : waves) w += 0.03f;
    waves.erase (std::remove_if (waves.begin(), waves.end(), [] (float w) { return w > 1.0f; }), waves.end());
}

// A glowing orange flower of fine curved strands around a bright core (the bell). The same strands every time
// (a fixed seed); they only breathe, and swell a little with the level.
void FarcallMap::drawBloom (juce::Graphics& g, juce::Point<float> c, float R, float energy, float vis)
{
    const double t = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const juce::Colour core (0xfffff0b8), amber (0xfff39a1e), rust (0xff7a2406);
    {
        juce::ColourGradient cg (amber.withAlpha (vis * (0.22f + 0.3f * energy)), c.x, c.y, rust.withAlpha (0.0f), c.x + R * 1.3f, c.y, true);
        g.setGradientFill (cg);
        g.fillEllipse (c.x - R * 1.3f, c.y - R * 1.3f, R * 2.6f, R * 2.6f);
    }
    juce::Random rn (11);
    const int n = 160;
    for (int i = 0; i < n; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * ((float) i + rn.nextFloat() * 0.8f) / (float) n;
        const float len = R * (0.5f + 0.5f * rn.nextFloat()) * (1.0f + 0.07f * (float) std::sin (t * 0.9 + i * 0.7) + 0.12f * energy);
        const float r0 = R * (0.2f + 0.12f * rn.nextFloat());
        const float curl = (rn.nextFloat() - 0.5f) * 0.55f + 0.1f * (float) std::sin (t * 0.5 + i);
        const float w = 0.7f + 1.3f * rn.nextFloat(), mixc = rn.nextFloat();
        auto at = [&] (float ang, float rad) { return juce::Point<float> (c.x + std::cos (ang) * rad, c.y + std::sin (ang) * rad * 0.92f); };
        juce::Path path;
        path.startNewSubPath (at (a, r0));
        path.quadraticTo (at (a + curl, r0 + len * 0.5f), at (a + curl * 1.7f, r0 + len));
        g.setColour (rust.interpolatedWith (amber, mixc).withAlpha (vis * (0.3f + 0.25f * mixc)));
        g.strokePath (path, juce::PathStrokeType (w));
    }
    // the dark body of the flower, then the hot core
    {
        juce::ColourGradient body (rust.darker (0.4f).withAlpha (vis * 0.85f), c.x, c.y, rust.withAlpha (0.0f), c.x + R * 0.42f, c.y, true);
        g.setGradientFill (body);
        g.fillEllipse (c.x - R * 0.42f, c.y - R * 0.42f, R * 0.84f, R * 0.84f);
        juce::ColourGradient hot (core.withAlpha (vis), c.x, c.y, amber.withAlpha (0.0f), c.x + R * 0.3f, c.y, true);
        g.setGradientFill (hot);
        g.fillEllipse (c.x - R * 0.3f, c.y - R * 0.3f, R * 0.6f, R * 0.6f);
        g.setColour (core.withAlpha (vis));
        g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
    }
}

void FarcallMap::paint (juce::Graphics& g)
{
    beginClip (g);
    // the plate is an old card: a worn border inside the gilt corners (the rites' card, in Book II's blue)
    {
        if (! card.isValid()) card = sk::card::makeCard (860, 212, juce::Colour (0xff080c12), juce::Colour (0xff4a86a8), 2311u);
        g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));
    }
    grid (g, 30.0f, 0.03f);
    // two dotted rules set the middle (the sound and the field) apart from the option lists either side
    g.setColour (skc::border.withAlpha (0.7f));
    for (float y = 16.0f; y < 198.0f; y += 4.0f) { g.fillRect (322.0f, y, 1.0f, 1.5f); g.fillRect (646.0f, y, 1.0f, 1.5f); }

    // ---- the bloom: the bell as a glowing orange flower of fine strands, small and dim when far, dark behind a wall
    {
        const float d = juce::jlimit (0.0f, 1.0f, param (pDistance) * 0.01f);
        const int bar0 = juce::jlimit (0, 5, juce::roundToInt (param (pBarrier))), mat0 = juce::jlimit (0, 6, juce::roundToInt (param (pMaterial)));
        const float block = (bar0 > 0 || mat0 > 0) ? 0.35f : 0.0f;
        g.saveState();
        g.reduceClipRegion (juce::Rectangle<int> (326, 4, 316, 204));
        drawBloom (g, { fieldX (param (pDistance)), 104.0f }, 74.0f * (1.0f - 0.5f * d), levelSm, (1.0f - 0.55f * d) * (1.0f - block));
        g.restoreState();
    }

    // ---- your sound: a card with its waveform
    const auto cr = cardRect();
    g.setColour (skc::panel.withAlpha (0.9f)); g.fillRoundedRectangle (cr, 3.0f);
    g.setColour (dropping ? skc::alert : (cardHover ? skc::brass : skc::border)); g.drawRoundedRectangle (cr, 3.0f, 1.2f);
    g.setFont (captionFont());
    g.setColour (skc::brass);
    g.drawText ("YOUR SOUND", juce::Rectangle<float> (cr.getX() + 8.0f, cr.getY() + 2.0f, 130.0f, 16.0f), juce::Justification::centredLeft, false);
    if (sound.hasSound())
    {
        const auto& w = sound.wave();
        const auto wr = cr.reduced (8.0f, 4.0f).withTrimmedTop (16.0f);
        g.setColour (skc::spark.withAlpha (0.85f));
        if (! w.empty())
            for (size_t i = 0; i < w.size(); ++i)
            {
                const float x = wr.getX() + wr.getWidth() * (float) i / (float) w.size(), h = juce::jmax (1.0f, wr.getHeight() * juce::jlimit (0.0f, 1.0f, w[i]));
                g.fillRect (x, wr.getCentreY() - h * 0.5f, 1.6f, h);
            }
        g.setColour (skc::dim); g.setFont (skc::sans (9.5f, true));
        g.drawText (sound.soundName().substring (0, 22) + "  " + juce::String (sound.seconds(), 1) + " s", cr.reduced (8.0f, 3.0f), juce::Justification::topRight, false);
    }
    else
    {
        g.setColour (skc::dim); g.setFont (skc::sans (11.0f, false));
        g.drawText (dropping ? "DROP TO BIND" : "Drop a sound here, or click to load.  Live, it carries the track.", cr.reduced (10.0f, 8.0f).withTrimmedTop (12.0f), juce::Justification::centred, true);
    }

    // ---- the field: you, the bell, what stands between
    const auto f = fieldRect();
    g.setColour (skc::panel.withAlpha (0.55f)); g.fillRoundedRectangle (f, 3.0f);
    const float gy = f.getBottom() - 12.0f, mx = f.getX() + 14.0f;
    const float bx = fieldX (param (pDistance));
    g.setColour (skc::border); g.drawLine (f.getX() + 4.0f, gy, f.getRight() - 4.0f, gy, 1.0f);
    for (int i = 0; i <= 4; ++i)
    {
        const float x = fieldX ((float) i * 25.0f);
        g.setColour (skc::border.withAlpha (0.8f)); g.fillRect (x, gy - 2.0f, 1.0f, 5.0f);
    }
    // the barrier: a slab between you and the bell
    const int bar = juce::jlimit (0, 5, juce::roundToInt (param (pBarrier))), mat = juce::jlimit (0, 6, juce::roundToInt (param (pMaterial)));
    if (bar > 0 || mat > 0)
    {
        const float sx = mx + (bx - mx) * 0.5f, sw = 4.0f + 14.0f * param (pAmount) * 0.01f;
        const auto col = mat > 0 ? materialColour (mat) : barrierColour (bar);
        g.setColour (col.withAlpha (0.75f)); g.fillRect (sx - sw * 0.5f, f.getY() + 8.0f, sw, gy - f.getY() - 8.0f);
        if (param (pOpening) > 0.5f)
        {
            g.setColour (skc::bg);
            g.fillRect (sx - sw * 0.5f - 1.0f, gy - 24.0f, sw + 2.0f, 3.0f + 10.0f * param (pOpening) * 0.01f);
        }
    }
    // rings crossing
    for (float w : waves)
    {
        const float x = bx + (mx - bx) * w, a = (1.0f - w) * (0.15f + 0.5f * levelSm);
        g.setColour (skc::brass.withAlpha (a)); g.drawEllipse (x - 4.0f, gy - 12.0f, 8.0f, 12.0f, 1.0f);
    }
    juce::Path me; me.addTriangle (mx - 6.0f, gy, mx + 6.0f, gy, mx, gy - 14.0f);
    g.setColour (skc::text); g.fillPath (me);
    juce::Path bell; bell.startNewSubPath (bx - 7.0f, gy - 1.0f); bell.quadraticTo (bx - 6.0f, gy - 15.0f, bx, gy - 17.0f); bell.quadraticTo (bx + 6.0f, gy - 15.0f, bx + 7.0f, gy - 1.0f); bell.closeSubPath();
    g.setColour (draggingBell ? skc::alert : skc::spark); g.fillPath (bell); g.fillEllipse (bx - 2.0f, gy - 3.0f, 4.0f, 4.0f);
    const float metres = haveView ? view.metres : param (pDistance) * 0.01f * param (pRange);
    g.setColour (skc::text); g.setFont (skc::sans (10.5f, true));
    g.drawText (juce::String (metres < 10.0f ? juce::String (metres, 1) : juce::String (juce::roundToInt (metres))) + " m",
                juce::Rectangle<float> (f.getRight() - 70.0f, f.getY() + 2.0f, 66.0f, 14.0f), juce::Justification::centredRight, false);
    g.setColour (skc::dim);
    g.drawText ("drag the bell", juce::Rectangle<float> (f.getX() + 6.0f, f.getY() + 2.0f, 100.0f, 14.0f), juce::Justification::centredLeft, false);

    const auto m = takeMessage();
    if (m.isNotEmpty())
    {
        g.setColour (skc::alert); g.setFont (skc::sans (10.5f, true));
        g.drawText (m, juce::Rectangle<float> (cr.getX(), 126.0f, cr.getWidth(), 13.0f), juce::Justification::centredLeft, false);
    }
}

void FarcallMap::mouseDown (const juce::MouseEvent& e)
{
    if (cardRect().contains (e.position)) { browse(); return; }
    if (fieldRect().expanded (0.0f, 6.0f).contains (e.position))
    {
        draggingBell = true;
        dragBegin (pDistance, pDistance);
        mouseDrag (e);
    }
}

void FarcallMap::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingBell) return;
    const auto f = fieldRect();
    const float u = juce::jlimit (0.0f, 1.0f, (e.position.x - (f.getX() + 30.0f)) / (f.getWidth() - 50.0f));
    dragSet (pDistance, std::pow (u, 1.0f / 0.7f) * 100.0f);
}

void FarcallMap::mouseUp (const juce::MouseEvent&) { if (draggingBell) dragEnd(); draggingBell = false; repaint(); }

void FarcallMap::mouseMove (const juce::MouseEvent& e)
{
    const bool h = cardRect().contains (e.position);
    if (h != cardHover) { cardHover = h; repaint(); }
    setMouseCursor (h ? juce::MouseCursor::PointingHandCursor : (fieldRect().contains (e.position) ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor));
}

void FarcallMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (fieldRect().contains (e.position)) resetParams ({ pDistance });
}

//==============================================================================
FarcallEditor::FarcallEditor (FarcallProcessor& p)
    : Editor (p, { "Far", "call", "a sound at a distance, behind a wall, around a corner",
                   "FARCALL", "DISTANCE DESIGNER", { "FIELD" }, sk::ui::Emblem::bell, 3, "BOOK II", 2, 3 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();   // six rows (or a dial and three) fit a card only at 30 px apart

    // ---- the plate: the option lists and captions (plate coordinates, 860 x 212)
    auto list = [this] (int param, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, 1);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    const int rowH = 24;
    plate (std::make_unique<Caption> ("SPACE"),    { 16, 8, 88, 18 });     list (pSpace,    { 12, 28, 92, rowH * 5 });
    plate (std::make_unique<Caption> ("MOTION"),   { 112, 8, 80, 18 });    list (pMotion,   { 108, 28, 84, rowH * 4 });
    plate (std::make_unique<Caption> ("HAUNTED"),  { 200, 8, 118, 18 });   list (pHaunt,    { 196, 28, 122, rowH * 7 });
    plate (std::make_unique<Caption> ("BARRIER"),  { 656, 8, 80, 18 });    list (pBarrier,  { 652, 28, 84, rowH * 6 });
    plate (std::make_unique<Caption> ("MATERIAL"), { 746, 8, 100, 18 });   list (pMaterial, { 742, 28, 108, rowH * 7 });
    goButton = plate (std::make_unique<sk::ui::TextButton> ("GO"), { 108, 132, 84, 26 });
    plate (std::make_unique<sk::ui::Row> (proc, pSpeed, "Speed"), { 12, 170, 176, 22 });   // under Space and Motion, by GO
    goButton->onClick = [this] { typed.sendCommand (cmdGo); };
    goButton->setTooltip ("Send the sound on its way: Approach, Recede or Pass By (the Motion list), starting from where the bell is, at the Speed you set, with the pitch bending as it moves. Plays your bound sound too.");
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: Closest, Doppler, Ground, Scatter, Match levels, Output, Ceiling, headphones (binaural), LFE send and lock randomness.");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 654, 178, 24, 24 });   // under the Barrier list
    }

    // ---- the three cards (a wide Hand of three: each 280 px, 78 px of picture, dial = diameter + 40, rows 26)
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            if (which == 0) artWhere (g, box, pv, v);
            else if (which == 1) artBetween (g, box, pv, v);
            else artHears (g, box, pv, v);
        });
    };

    wideCard (0, "I WHERE", "how far, which way", art (0));
    dial (0, pDistance, "Distance", 46);
    row (0, pRange, "Range");
    row (0, pAir, "Air");
    row (0, pMakeup, "Make-up");

    wideCard (0, "II WHAT'S BETWEEN", "the wall, the gap", art (1));
    dial (0, pAmount, "Amount", 46);
    row (0, pOpening, "Opening");
    row (0, pBody, "Barrier Body");

    wideCard (0, "III WHAT HEARS IT", "the place, the haunting", art (2));
    row (0, pRoom, "Room");
    row (0, pHEchoes, "Echoes");
    row (0, pHWhispers, "Whispers");
    row (0, pHPresence, "Presence");
    row (0, pHWeather, "Weather");
    row (0, pJitter, "Jitter");

    finish();
}

void FarcallEditor::openExtras()
{
    if (gearButton == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (typed), gearButton->getBounds(), this);
}

void FarcallEditor::tick()
{
    if (goButton == nullptr || ! map.hasView()) return;
    static const char* const kMotionWord[] = { "GO", "APPROACH >", "RECEDE >", "PASS BY >" };
    const int mo = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pMotion)));
    const bool moving = map.currentView().moving;
    goButton->setToggleState (moving, juce::dontSendNotification);
    goButton->setButtonText (moving ? "MOVING..." : kMotionWord[mo]);
}

void FarcallEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("SOUND");   values.add (map.soundLabel().substring (0, 22));
    labels.add ("SET");     values.add (! map.hasSound() ? juce::String ("-") : (map.setBusy() ? juce::String ("ringing...") : juce::String ("ready")));
    labels.add ("LATENCY"); values.add (juce::String (proc.getSampleRate() > 0.0 ? 1000.0 * proc.getLatencySamples() / proc.getSampleRate() : 0.0, 1) + " ms");
    rightLabel = "PLACE";
    rightValue = fmt (pSpace) + (juce::roundToInt (proc.getParam (pMaterial)) > 0 ? ", " + fmt (pMaterial) : juce::String());
}
