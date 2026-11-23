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

    // everything that is not on the window: the rarely used settings (two columns of rows, then the three choices)
    class ExtrasPanel : public juce::Component
    {
    public:
        explicit ExtrasPanel (CataclysmProcessor& p)
            : quant (p, pQuant, 4), key (p, pKey, 6), src (p, pFollowSrc, 2)
        {
            static const struct { int param; const char* label; } rs[] = {
                { pNote, "Fixed note" }, { pFold, "Fold to range" }, { pDetect, "Detect low-pass" }, { pLook, "Look-ahead" },
                { pWindow, "Window" }, { pCurve, "Curve" }, { pHitSens, "Hit sensitivity" }, { pDropTime, "Drop time" },
                { pFiltFollow, "Filter follow" }, { pReso, "Resonance" }, { pSubWarm, "Sub warmth" }, { pTone, "Top cut" },
                { pCavTime, "Cavern time" }, { pDryLows, "Dry lows cut" }, { pCavern, "Cavern" }, { pCeiling, "Ceiling" } };
            for (const auto& r : rs) { rows.push_back (std::make_unique<sk::ui::Row> (p, r.param, r.label)); addAndMakeVisible (*rows.back()); }
            for (juce::Component* c : { (juce::Component*) &quant, (juce::Component*) &key, (juce::Component*) &src }) addAndMakeVisible (c);
            setSize (2 * kColW + 30, 10 + kPerCol * 28 + 22 + 3 * 70 + 10);
        }
        void resized() override
        {
            for (size_t i = 0; i < rows.size(); ++i)
                rows[i]->setBounds (10 + (int) (i / kPerCol) * (kColW + 10), 10 + (int) (i % kPerCol) * 28, kColW, 26);
            int y = 10 + kPerCol * 28 + 22;
            for (juce::Component* c : { (juce::Component*) &quant, (juce::Component*) &key, (juce::Component*) &src }) { c->setBounds (10, y, getWidth() - 20, 44); y += 70; }
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::bg);
            g.setColour (skc::brass);
            g.setFont (captionFont());
            const int y0 = 10 + kPerCol * 28 + 4;
            const char* names[3] = { "QUANTIZE", "KEY", "FOLLOW SOURCE" };
            for (int i = 0; i < 3; ++i) g.drawText (names[i], 10, y0 + i * 70, getWidth() - 20, 16, juce::Justification::centredLeft, false);
        }

    private:
        static constexpr int kPerCol = 8, kColW = 330;
        std::vector<std::unique_ptr<sk::ui::Row>> rows;
        sk::ui::ChoiceGrid quant, key, src;
    };

    //==========================================================================
    // The four pictures on the cards (each box is about 190 x 44). They draw what the engine sees, live (30 frames a second).
    using V = cat::Dsp::View;
    const juce::Colour kHot (0xffffc27a), kRed (0xffd8341a);

    float nowSec() { return (float) (juce::Time::getMillisecondCounterHiRes() * 0.001); }
    float hash01 (float a, float b) { const float s = std::sin (a * 12.9898f + b * 78.233f) * 43758.5453f; return std::abs (s - std::floor (s)); }

    void glowDot (juce::Graphics& g, juce::Point<float> p, float r, juce::Colour c, float a)
    {
        g.setGradientFill (juce::ColourGradient (c.withAlpha (a), p.x, p.y, c.withAlpha (0.0f), p.x + r, p.y, true));
        g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
    }

    // a cycle stored in 64 points, read at a position in cycles (wraps)
    float cycAt (const std::array<float, kCyc>& c, float pos)
    {
        pos -= std::floor (pos);
        const float x = pos * (float) kCyc;
        const int i = (int) x;
        const float fr = x - (float) i;
        return c[(size_t) (i % kCyc)] + (c[(size_t) ((i + 1) % kCyc)] - c[(size_t) (i % kCyc)]) * fr;
    }

    // the engine's Drive curves (the same maths as CataclysmDsp.h), for the picture
    float shaper (int mode, float drive01, float x)
    {
        if (drive01 < 0.005f) return x;
        const float d = 1.0f + 29.0f * std::pow (drive01, 1.6f), norm = 1.0f / std::tanh (d * 0.7f);
        switch (mode)
        {
            case dTube:    return (std::tanh (d * x + 0.4f) - std::tanh (0.4f)) * norm;
            case dFold:    return std::sin (d * x * 1.2f) * 0.8f;
            case dHard:    return juce::jlimit (-1.0f, 1.0f, d * x) * 0.8f;
            case dRectify: { const float t = std::tanh (d * x); return (0.5f * t + 0.8f * std::abs (t)) * norm * 0.7f; }
            case dCrush:   { const float q = std::pow (2.0f, 9.0f - 6.0f * drive01); return std::round (juce::jlimit (-1.0f, 1.0f, x * 1.2f) * q) / q; }
            default:       return std::tanh (d * x) * norm;
        }
    }

    // spikes standing on a wave: the Edge
    void edgeSpikes (juce::Graphics& g, juce::Rectangle<float> r, float amount, float t, float yAt (float, void*), void* ctx)
    {
        if (amount < 0.04f) return;
        const int n = 34;
        const float frame = std::floor (t * 22.0f);
        for (int k = 0; k < n; ++k)
        {
            const float u = (float) k / (float) (n - 1), h = hash01 ((float) k, frame);
            if (h < 0.35f) continue;
            const float x = r.getX() + u * r.getWidth(), y = yAt (u, ctx), len = amount * (3.0f + 11.0f * h);
            g.setColour (kRed.withAlpha (0.35f + 0.5f * h));
            g.drawLine (x, y, x + (h - 0.6f) * 3.0f, y - len * (hash01 ((float) k, 3.0f) > 0.5f ? 1.0f : -1.0f), 1.0f);
        }
    }

    //---- I THE BODY: the voice's own wave, a clean sub sine behind it, heat shimmer and teeth
    void artBody (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const V* v)
    {
        const float t = nowSec();
        const float cy = r.getCentreY(), hh = r.getHeight() * 0.44f, x0 = r.getX() + 2.0f, w = r.getWidth() - 4.0f;
        const float bass = juce::jlimit (0.0f, 1.0f, pv (pBass) * 0.01f), sub = juce::jlimit (0.0f, 1.0f, pv (pSub) * 0.01f), wid = pv (pWidth) * 0.01f;
        const float lvl = v != nullptr ? juce::jlimit (0.0f, 1.0f, v->level) : 0.4f;
        const float edge = v != nullptr ? v->edgeNow : pv (pEdge) * 0.01f;
        const int type = juce::jlimit (0, kNumTypes - 1, juce::roundToInt (pv (pType)));
        const float scroll = t * 0.45f;

        // a heat haze behind everything, brighter with the level
        g.setGradientFill (juce::ColourGradient (skc::brass.withAlpha (0.05f + 0.22f * lvl), r.getCentreX(), cy, juce::Colours::transparentBlack, r.getX(), r.getY(), true));
        g.fillRect (r);
        g.setColour (skc::border.withAlpha (0.6f));
        g.drawHorizontalLine ((int) cy, x0, x0 + w);

        // the sub: a clean sine, two cycles, with a glow under it
        {
            juce::Path p;
            const float amp = hh * (0.2f + 0.8f * sub) * (0.3f + 0.7f * lvl);
            for (int i = 0; i <= 64; ++i)
            {
                const float u = (float) i / 64.0f, y = cy - std::sin (juce::MathConstants<float>::twoPi * (u * 2.0f - scroll * 0.8f)) * amp;
                if (i == 0) p.startNewSubPath (x0 + u * w, y); else p.lineTo (x0 + u * w, y);
            }
            g.setColour (skc::brass.withAlpha (0.16f + 0.2f * sub)); g.strokePath (p, juce::PathStrokeType (5.0f));
            g.setColour (skc::brass.withAlpha (0.55f)); g.strokePath (p, juce::PathStrokeType (1.4f));
        }

        // the body: the shape the voice is making right now (what the Type, Shape and Detune have made of it)
        struct Ctx { std::array<float, 81> y; };
        static thread_local Ctx cx;
        {
            juce::Path line;
            const float amp = hh * (0.25f + 0.75f * bass) * (0.35f + 0.65f * lvl);
            for (int i = 0; i <= 80; ++i)
            {
                const float u = (float) i / 80.0f;
                float val;
                if (v != nullptr) val = cycAt (v->cycBody, u * 2.0f - scroll);
                else { const float q = u * 2.0f - scroll; val = 2.0f * (q - std::floor (q)) - 1.0f; val *= 0.8f; }
                const float shimmer = lvl * 1.3f * std::sin (u * 55.0f + t * 46.0f) * (0.4f + 0.6f * hash01 (u * 10.0f, std::floor (t * 18.0f)));
                const float y = cy - val * amp + shimmer;
                cx.y[(size_t) i] = y;
                if (i == 0) line.startNewSubPath (x0 + u * w, y); else line.lineTo (x0 + u * w, y);
            }
            juce::Path area (line);
            area.lineTo (x0 + w, cy); area.lineTo (x0, cy); area.closeSubPath();
            juce::ColourGradient gr (skc::brass.withAlpha (0.5f), 0.0f, cy - hh, skc::brass.withAlpha (0.5f), 0.0f, cy + hh, false);
            gr.addColour (0.5, skc::brass.withAlpha (0.0f));
            g.setGradientFill (gr);
            g.fillPath (area);
            // the stereo hint: a ghost of the wave a little out of step, as wide as Width
            if (wid > 0.03f)
            {
                juce::Path gh;
                for (int i = 0; i <= 80; ++i)
                {
                    const float u = (float) i / 80.0f, val = v != nullptr ? cycAt (v->cycBody, u * 2.0f - scroll + 0.07f * wid) : 0.0f;
                    const float y = cy - val * amp * 0.9f;
                    if (i == 0) gh.startNewSubPath (x0 + u * w, y); else gh.lineTo (x0 + u * w, y);
                }
                g.setColour (skc::text.withAlpha (0.15f + 0.3f * wid)); g.strokePath (gh, juce::PathStrokeType (1.0f));
            }
            g.setColour (kHot.withAlpha (0.35f + 0.5f * lvl)); g.strokePath (line, juce::PathStrokeType (3.2f));
            g.setColour (kHot); g.strokePath (line, juce::PathStrokeType (1.2f));
            edgeSpikes (g, juce::Rectangle<float> (x0, r.getY(), w, r.getHeight()), edge,
                        t, [] (float u, void* c) { return static_cast<Ctx*> (c)->y[(size_t) juce::jlimit (0, 80, (int) (u * 80.0f))]; }, &cx);
        }
        g.setColour (skc::dim.withAlpha (0.8f)); g.setFont (skc::sans (8.5f));
        g.drawText (juce::String (kTypeNames[type]).toUpperCase(), (int) x0 + 2, (int) r.getY() + 1, 120, 10, juce::Justification::centredLeft, false);
    }

    //---- II THE PITCH: a piano roll of the last three seconds: what it heard (ghost dots), the note it plays (the line), the allowed range
    void artPitch (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const V* v)
    {
        const float t = nowSec();
        const float x0 = r.getX() + 3.0f, w = r.getWidth() - 6.0f, y0 = r.getY() + 3.0f, h = r.getHeight() - 6.0f;
        const float tr = pv (pTranspose);
        const bool fold = pv (pFold) > 0.5f, tracking = pv (pTrack) > 0.5f;
        const float mLo = (float) hzToMidi ((double) pv (pFloor)) + tr, mHi = (float) hzToMidi ((double) pv (pFloor) * std::pow (2.0, (double) pv (pSpan))) + tr;
        const float yLo = mLo - 3.0f, yHi = juce::jmax (mHi + 3.0f, yLo + 15.0f);
        auto Y = [&] (float m) { return juce::jlimit (y0, y0 + h, y0 + h - (m - yLo) / (yHi - yLo) * h); };

        // the allowed range, and a line for every semitone (the Cs brighter)
        g.setColour (skc::brass.withAlpha (fold ? 0.14f : 0.05f));
        g.fillRect (x0, Y (mHi), w, Y (mLo) - Y (mHi));
        for (int m = (int) std::ceil (yLo); m <= (int) yHi; ++m)
        {
            g.setColour (skc::border.withAlpha (m % 12 == 0 ? 0.9f : 0.28f));
            g.drawHorizontalLine ((int) Y ((float) m), x0, x0 + w);
        }
        g.setColour (skc::brass.withAlpha (0.5f));
        { const float dash[2] = { 3.0f, 3.0f }; g.drawDashedLine (juce::Line<float> (x0, Y (mHi), x0 + w, Y (mHi)), dash, 2, 1.0f); g.drawDashedLine (juce::Line<float> (x0, Y (mLo), x0 + w, Y (mLo)), dash, 2, 1.0f); }

        if (v == nullptr)
        {
            const float m = tracking ? (mLo + mHi) * 0.5f : pv (pNote) + tr;
            glowDot (g, { x0 + w - 6.0f, Y (m) }, 8.0f, skc::brass, 0.6f);
            return;
        }
        // what it heard, folded into the same octaves (the gap between a ghost and the line is the Glide, Quantize and Stability at work)
        for (int k = 0; k < kTrail; ++k)
        {
            const int idx = (v->trPos + k) % kTrail;
            float m = v->trRaw[(size_t) idx];
            if (m < 0.0f) continue;
            if (fold) { int guard = 0; while (m > mHi - tr && guard++ < 8) m -= 12.0f; guard = 0; while (m < mLo - tr && guard++ < 8) m += 12.0f; }
            m += tr;   // the engine folds first and transposes after
            g.setColour (skc::text.withAlpha (0.12f + 0.4f * (float) k / (float) kTrail));
            g.fillRect (x0 + w * (float) k / (float) (kTrail - 1) - 0.8f, Y (m) - 0.8f, 1.8f, 1.8f);
        }
        // hits at the foot
        for (int k = 0; k < kTrail; ++k)
        {
            const int idx = (v->trPos + k) % kTrail;
            if (v->trHit[(size_t) idx] > 0.0f) { g.setColour (kRed.withAlpha (0.8f)); g.fillRect (x0 + w * (float) k / (float) (kTrail - 1) - 0.5f, y0 + h - 5.0f, 1.5f, 5.0f); }
        }
        // the note it plays: older is fainter, and the head burns
        juce::Point<float> head;
        for (int k = 1; k < kTrail; ++k)
        {
            const float m0 = v->trMidi[(size_t) ((v->trPos + k - 1) % kTrail)], m1 = v->trMidi[(size_t) ((v->trPos + k) % kTrail)];
            if (m0 < 1.0f || m1 < 1.0f) continue;
            const float u = (float) k / (float) (kTrail - 1);
            const juce::Point<float> a (x0 + w * (u - 1.0f / (float) (kTrail - 1)), Y (m0)), b (x0 + w * u, Y (m1));
            g.setColour (kHot.withAlpha (0.15f + 0.8f * u * u)); g.drawLine (a.x, a.y, b.x, b.y, 1.0f + 1.6f * u);
            head = b;
        }
        if (head.x > 0.0f)
        {
            const float pulse = 0.7f + 0.3f * std::sin (t * 9.0f);
            glowDot (g, head, 9.0f + 4.0f * v->level, kHot, (v->voiced ? 0.65f : 0.25f) * pulse);
            g.setColour (v->voiced ? kHot : skc::dim); g.fillEllipse (head.x - 2.5f, head.y - 2.5f, 5.0f, 5.0f);
            if (! v->voiced) { g.setColour (skc::bg); g.fillEllipse (head.x - 1.2f, head.y - 1.2f, 2.4f, 2.4f); }
            g.setColour (skc::text.withAlpha (0.85f)); g.setFont (skc::sans (8.5f));
            g.drawText (noteName (v->midi), (int) head.x - 38, (int) head.y - 6, 32, 11, juce::Justification::centredRight, false);
        }
    }

    //---- III THE FOLLOW: the sound going in (ash), the bass it makes (fire), the Threshold, the Window (which Auto Level slides), the hits
    void artFollow (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const V* v)
    {
        const float x0 = r.getX() + 3.0f, w = r.getWidth() - 6.0f, y0 = r.getY() + 3.0f, h = r.getHeight() - 6.0f;
        auto yDb = [&] (float db) { return y0 + h - juce::jlimit (0.0f, 1.0f, (db + 72.0f) / 72.0f) * h; };
        const float thr = pv (pThresh), win = pv (pWindow);
        const float top = v != nullptr ? v->topDb : thr + win;

        // the window the level is read in: from (top - Window) to top
        g.setColour (skc::brass.withAlpha (0.1f));
        g.fillRect (x0, yDb (top), w, yDb (top - win) - yDb (top));
        g.setColour (skc::brass.withAlpha (0.45f));
        g.drawHorizontalLine ((int) yDb (top), x0, x0 + w);
        { const float dash[2] = { 2.0f, 3.0f }; g.setColour (skc::text.withAlpha (0.55f)); g.drawDashedLine (juce::Line<float> (x0, yDb (thr), x0 + w, yDb (thr)), dash, 2, 1.0f); }

        if (v == nullptr)
        {
            const float atk = juce::jlimit (0.0f, 1.0f, pv (pAttack) / 200.0f), rel = juce::jlimit (0.0f, 1.0f, pv (pRelease) / 2000.0f);
            juce::Path p; p.startNewSubPath (x0, y0 + h);
            p.lineTo (x0 + w * (0.08f + 0.3f * atk), y0 + 2.0f);
            p.quadraticTo (x0 + w * 0.5f, y0 + h * 0.85f, x0 + w * (0.55f + 0.4f * rel), y0 + h);
            g.setColour (skc::brass); g.strokePath (p, juce::PathStrokeType (1.8f));
            return;
        }
        juce::Path inArea, lvlLine, lvlArea;
        for (int k = 0; k < kTrail; ++k)
        {
            const int idx = (v->trPos + k) % kTrail;
            const float x = x0 + w * (float) k / (float) (kTrail - 1);
            const float yi = y0 + h - v->trEnv[(size_t) idx] * h, yl = y0 + h - juce::jlimit (0.0f, 1.0f, v->trLvl[(size_t) idx]) * h;
            if (k == 0) { inArea.startNewSubPath (x, y0 + h); inArea.lineTo (x, yi); lvlArea.startNewSubPath (x, y0 + h); lvlArea.lineTo (x, yl); lvlLine.startNewSubPath (x, yl); }
            else { inArea.lineTo (x, yi); lvlArea.lineTo (x, yl); lvlLine.lineTo (x, yl); }
        }
        inArea.lineTo (x0 + w, y0 + h); inArea.closeSubPath();
        lvlArea.lineTo (x0 + w, y0 + h); lvlArea.closeSubPath();
        g.setColour (skc::dim.withAlpha (0.3f)); g.fillPath (inArea);
        g.setGradientFill (juce::ColourGradient (kHot.withAlpha (0.6f), 0.0f, y0, skc::brass.withAlpha (0.1f), 0.0f, y0 + h, false));
        g.fillPath (lvlArea);
        g.setColour (kHot.withAlpha (0.4f)); g.strokePath (lvlLine, juce::PathStrokeType (3.4f));
        g.setColour (kHot); g.strokePath (lvlLine, juce::PathStrokeType (1.3f));
        // the hits
        for (int k = 0; k < kTrail; ++k)
        {
            const int idx = (v->trPos + k) % kTrail;
            if (v->trHit[(size_t) idx] <= 0.0f) continue;
            const float x = x0 + w * (float) k / (float) (kTrail - 1);
            g.setColour (kRed.withAlpha (0.75f)); g.drawLine (x, y0 + h, x, y0, 1.2f);
            juce::Path tri; tri.addTriangle (x - 3.0f, y0, x + 3.0f, y0, x, y0 + 4.5f); g.fillPath (tri);
        }
        // now
        const float yn = y0 + h - juce::jlimit (0.0f, 1.0f, v->level) * h;
        glowDot (g, { x0 + w, yn }, 9.0f, kHot, 0.55f);
    }

    //---- IV THE DIRT: the Drive curve with the signal sliding on it, what comes out of it (clipped, folded, toothed) and the two compressors
    struct DirtState { std::array<juce::Point<float>, 9> trail {}; int n = 0; };
    void artDirt (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const V* v, DirtState& st)
    {
        const float t = nowSec();
        const float drive = juce::jlimit (0.0f, 1.0f, pv (pDrive) * 0.01f);
        const int mode = juce::roundToInt (pv (pDistMode));
        const float edge = v != nullptr ? v->edgeNow : pv (pEdge) * 0.01f;
        const float lvl = v != nullptr ? juce::jlimit (0.0f, 1.0f, v->level) : 0.4f;

        // left: the transfer curve
        const juce::Rectangle<float> cb (r.getX() + 4.0f, r.getY() + 3.0f, r.getHeight() - 6.0f + 18.0f, r.getHeight() - 6.0f);
        const float cx = cb.getCentreX(), cy = cb.getCentreY(), sx = cb.getWidth() * 0.5f, sy = cb.getHeight() * 0.5f;
        g.setColour (skc::border.withAlpha (0.7f));
        g.drawHorizontalLine ((int) cy, cb.getX(), cb.getRight()); g.drawVerticalLine ((int) cx, cb.getY(), cb.getBottom());
        g.setColour (skc::border); g.drawLine (cb.getX(), cb.getBottom(), cb.getRight(), cb.getY(), 0.8f);
        juce::Path curve;
        for (int i = 0; i <= 72; ++i)
        {
            const float u = (float) i / 72.0f * 2.0f - 1.0f, y = juce::jlimit (-1.1f, 1.1f, shaper (mode, drive, u));
            const juce::Point<float> p (cx + u * sx, cy - y * sy);
            if (i == 0) curve.startNewSubPath (p); else curve.lineTo (p);
        }
        g.setColour (kHot.withAlpha (0.3f)); g.strokePath (curve, juce::PathStrokeType (3.4f));
        g.setColour (kHot); g.strokePath (curve, juce::PathStrokeType (1.3f));
        // the signal on the curve: a bright dot with a comet tail
        {
            const float x = v != nullptr ? juce::jlimit (-1.0f, 1.0f, v->xNow) : std::sin (t * 3.0f) * 0.6f * lvl;
            const juce::Point<float> p (cx + x * sx, cy - juce::jlimit (-1.1f, 1.1f, shaper (mode, drive, x)) * sy);
            for (int i = (int) st.trail.size() - 1; i > 0; --i) st.trail[(size_t) i] = st.trail[(size_t) i - 1];
            st.trail[0] = p; st.n = juce::jmin (st.n + 1, (int) st.trail.size());
            for (int i = st.n - 1; i >= 0; --i) glowDot (g, st.trail[(size_t) i], 2.0f + 3.0f * (1.0f - (float) i / 9.0f), kHot, 0.5f * (1.0f - (float) i / 9.0f));
            glowDot (g, p, 7.0f, kHot, 0.7f);
            g.setColour (skc::text); g.fillEllipse (p.x - 2.0f, p.y - 2.0f, 4.0f, 4.0f);
        }

        // middle: what comes out, the cycle after the Drive (and the teeth)
        const juce::Rectangle<float> wb (cb.getRight() + 8.0f, r.getY() + 3.0f, r.getRight() - cb.getRight() - 8.0f - 18.0f, r.getHeight() - 6.0f);
        {
            struct Ctx { std::array<float, 61> y; };
            static thread_local Ctx c2;
            juce::Path line;
            const float mid = wb.getCentreY(), amp = wb.getHeight() * 0.42f;
            for (int i = 0; i <= 60; ++i)
            {
                const float u = (float) i / 60.0f;
                float val = v != nullptr ? cycAt (v->cycPost, u * 1.5f - t * 0.3f) : std::sin (juce::MathConstants<float>::twoPi * u * 1.5f);
                val = juce::jlimit (-1.0f, 1.0f, val);
                const float y = mid - val * amp * (0.35f + 0.65f * lvl);
                c2.y[(size_t) i] = y;
                if (i == 0) line.startNewSubPath (wb.getX() + u * wb.getWidth(), y); else line.lineTo (wb.getX() + u * wb.getWidth(), y);
            }
            g.setColour (skc::border.withAlpha (0.6f)); g.drawHorizontalLine ((int) mid, wb.getX(), wb.getRight());
            g.setColour (kRed.withAlpha (0.25f + 0.3f * edge)); g.strokePath (line, juce::PathStrokeType (3.2f));
            g.setColour (kHot); g.strokePath (line, juce::PathStrokeType (1.2f));
            edgeSpikes (g, wb, edge, t, [] (float u, void* c) { return static_cast<Ctx*> (c)->y[(size_t) juce::jlimit (0, 60, (int) (u * 60.0f))]; }, &c2);
        }

        // right: the two compressors, gain reduction hanging from the top
        {
            const float sq = v != nullptr ? juce::jlimit (0.0f, 1.0f, -v->grSqueeze / 18.0f) : 0.0f, gl = v != nullptr ? juce::jlimit (0.0f, 1.0f, -v->grGlue / 12.0f) : 0.0f;
            const float bx = r.getRight() - 14.0f, by = r.getY() + 3.0f, bh = r.getHeight() - 6.0f;
            const bool sqOn = pv (pSqueeze) > 0.5f, glOn = pv (pGlue) > 0.5f;
            for (int k = 0; k < 2; ++k)
            {
                const float x = bx + (float) k * 7.0f, a = k == 0 ? sq : gl;
                g.setColour (skc::border.withAlpha (0.9f)); g.fillRect (x, by, 4.0f, bh);
                g.setColour ((k == 0 ? sqOn : glOn) ? kRed.withAlpha (0.9f) : skc::dim.withAlpha (0.4f)); g.fillRect (x, by, 4.0f, juce::jmax (1.0f, a * bh));
            }
        }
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
    if (onFrame) onFrame();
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
    plate (std::make_unique<sk::ui::Row> (proc, pWidth, "Width"), { 594, 146, 222, 26 });
    plate (std::make_unique<sk::ui::Row> (proc, pCavern, "Cavern"), { 594, 176, 222, 26 });
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: fixed note, folding, quantize and key, detection, look-ahead, the follower's window and curve, hit sensitivity and drop time, filter follow, resonance, sub warmth, top cut, cavern time, dry lows cut, ceiling.");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 824, 182, 24, 24 });
    }

    // ---- the four cards
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto dirt = std::make_shared<DirtState>();
    auto art = [this, pv, dirt] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which, dirt] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const cat::Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            if (which == 0) artBody (g, box, pv, v);
            else if (which == 1) artPitch (g, box, pv, v);
            else if (which == 2) artFollow (g, box, pv, v);
            else artDirt (g, box, pv, v, *dirt);
        });
    };
    map.onFrame = [this] { repaintCardPictures(); };   // the pictures are live: 30 frames a second

    wideCard (0, "I THE BODY", "what plays", art (0));
    row (0, pBass, "Bass");
    row (0, pSub, "Sub");
    row (0, pShape, "Shape");
    row (0, pDetune, "Detune");
    row (0, pEdge, "Edge");
    row (0, pDry, "Dry");

    wideCard (0, "II THE PITCH", "which note", art (1));
    row (0, pTranspose, "Transpose");
    row (0, pFloor, "Floor");
    row (0, pSpan, "Span");
    row (0, pGlide, "Glide");
    row (0, pConfidence, "Strictness");
    row (0, pStability, "Stability");

    wideCard (0, "III THE FOLLOW", "how loud", art (2));
    row (0, pFollow, "Follow");
    row (0, pAttack, "Attack");
    row (0, pRelease, "Release");
    row (0, pThresh, "Threshold");
    row (0, pAuto, "Auto level");
    row (0, pDrop, "Hit drop");

    wideCard (0, "IV THE DIRT", "and the glue", art (3));
    row (0, pDrive, "Drive");
    row (0, pCutoff, "Filter");
    row (0, pSqueeze, "Squeeze");
    row (0, pGlue, "Glue");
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
