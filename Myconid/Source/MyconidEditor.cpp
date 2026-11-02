#include "MyconidEditor.h"
#include <algorithm>
#include <cmath>

using namespace myc;

namespace
{
    void myconidPalette()
    {
        // Classic: deep Underdark obsidian, bioluminescent cyan, spore violet, moss green
        skc::classic() = {
            juce::Colour (0xff0a0f12), // bg
            juce::Colour (0xff121919), // panel
            juce::Colour (0xff04070a), // mapBg
            juce::Colour (0xff1e3532), // border
            juce::Colour (0xff2d4c46), // line
            juce::Colour (0xffe2f4ed), // text
            juce::Colour (0xff82a69d), // dim
            juce::Colour (0xff3bf0c8), // brass (bioluminescent teal)
            juce::Colour (0xff7ce6ff), // steel
            juce::Colour (0xffb866e8), // rust (spore violet)
            juce::Colour (0xff2a5638), // tree (moss)
            juce::Colour (0xffd8e878), // spark (spore gold)
            juce::Colour (0xffe8524a), // alert
            juce::Colour (0xff101818), // menuBg
            juce::Colour (0xff1c302c)  // menuHi
        };
        skc::grimoireAccent() = {
            juce::Colour (0xff3bf0c8),
            juce::Colour (0xff7ce6ff),
            juce::Colour (0xffc48bf0),
            juce::Colour (0xff0e2c24)
        };
    }

    // One colour per caste: teal, moss, violet, ember.
    juce::Colour casteColour (int caste)
    {
        switch (caste)
        {
            case 1:  return juce::Colour (0xff8fe36e);
            case 2:  return juce::Colour (0xffc27bff);
            case 3:  return juce::Colour (0xffff5a3c);
            default: return juce::Colour (0xff3bf0c8);
        }
    }

    const juce::Colour kTaint (0xffff2fa0);

    void setParamPlain (sk::SkProcessorBase& proc, int index, float plain)
    {
        if (auto* p = proc.state->getParameter (proc.info (index).id))
        {
            const auto& in = proc.info (index);
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (in.lo, in.hi, plain)));
            p->endChangeGesture();
        }
    }

    juce::Font monoFont (float h)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, juce::Font::plain)).withExtraKerningFactor (0.08f);
    }

    constexpr float kPi = juce::MathConstants<float>::pi;
    constexpr float kTwoPi = juce::MathConstants<float>::twoPi;
    constexpr int kStones = 16;
}

juce::AudioProcessorEditor* MyconidTraits::createEditor (sk::SkProcessorBase& p)
{
    myconidPalette();
    return sk::ui::makeEditor<MyconidEditor> (static_cast<MyconidProcessor&> (p));
}

//==============================================================================
MyconidMap::MyconidMap (MyconidProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
    nodeSm.fill (0.0f);
}

juce::Point<float> MyconidMap::floorPt (float u, float t) const
{
    const float w = (float) getWidth(), h = (float) getHeight(), hy = h * 0.5f;
    t = juce::jlimit (0.0f, 1.0f, t);
    const float halfW = w * (0.18f + 0.52f * t);
    return { w * 0.5f + u * halfW, hy + (h - hy - 4.0f) * std::pow (t, 1.6f) };
}

juce::Point<float> MyconidMap::stepPoint (int k, int n) const
{
    const float th = kTwoPi * (float) k / (float) juce::jmax (1, n);
    return floorPt (0.62f * std::sin (th), 0.55f - 0.22f * std::cos (th));
}

juce::Point<float> MyconidMap::nodePoint (int i, int active) const
{
    const float a = kTwoPi * (float) i / (float) juce::jmax (1, active) + nodeAngle;
    return floorPt (0.78f * std::sin (a), 0.55f - 0.30f * std::cos (a));
}

juce::Point<float> MyconidMap::sovereignBase() const { return floorPt (0.0f, 0.55f); }

int MyconidMap::stepAt (juce::Point<float> p) const
{
    const int n = juce::jlimit (4, kStones, (int) std::lround (typed.getParam (pSteps)));
    int best = -1;
    float bestD = 18.0f * 18.0f;
    for (int k = 0; k < n; ++k)
    {
        const auto s = stepPoint (k, n);
        const float dx = p.x - s.x, dy = p.y - (s.y - 8.0f);
        const float d = dx * dx + dy * dy;
        if (d < bestD) { bestD = d; best = k; }
    }
    return best;
}

void MyconidMap::setStep (int index, bool on)
{
    setParamPlain (proc, pStep0 + index, on ? 1.0f : 0.0f);
}

//------------------------------------------------------------------------------
void MyconidMap::resized()
{
    rebuild();
}

void MyconidMap::rebuild()
{
    const int w = getWidth(), h = getHeight();
    if (w < 10 || h < 10) return;

    // the floor: ~1600 specks of light, evenly spread over the screen
    floorSpecks.clear();
    juce::Random rnd (11);
    for (int i = 0; i < 1600; ++i)
    {
        FloorSpeck s;
        s.t = std::pow (rnd.nextFloat(), 0.625f);
        s.u = (rnd.nextFloat() * 2.0f - 1.0f) * 1.5f;
        const auto pt = floorPt (s.u, s.t);
        if (pt.x < 2.0f || pt.x > (float) w - 2.0f) continue;
        s.sx = pt.x; s.sy = pt.y;
        s.size = 0.9f + 1.8f * s.t;
        s.seed = rnd.nextFloat();
        floorSpecks.push_back (s);
    }

    // drifting dust
    motes.clear();
    for (int i = 0; i < 70; ++i)
    {
        Mote m;
        m.x = rnd.nextFloat() * (float) w;
        m.y = rnd.nextFloat() * (float) h;
        m.vx = (rnd.nextFloat() - 0.5f) * 0.25f;
        m.vy = -(0.08f + rnd.nextFloat() * 0.3f);
        m.a = 0.2f + rnd.nextFloat() * 0.5f;
        m.ph = rnd.nextFloat() * kTwoPi;
        motes.push_back (m);
    }

    buildForest();
    beamX = (float) w * 0.5f;
    beamFoot = (float) h * 0.4f;
}

// The trunks, in three layers of fog, painted once.
void MyconidMap::buildForest()
{
    const int w = getWidth(), h = getHeight();
    builtW = w; builtH = h;
    forest = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Graphics g (forest);
    juce::Random rnd (7);
    const float hy = (float) h * 0.5f;

    struct Layer { int count; float minW, maxW, alpha, top; juce::uint32 col; };
    const Layer layers[] = {
        { 26, 5.0f,  11.0f, 0.34f, 0.0f, 0xff1a2a2e },
        { 15, 11.0f, 22.0f, 0.55f, 0.0f, 0xff0d171a },
        { 7,  26.0f, 54.0f, 0.95f, 0.0f, 0xff03070a }
    };
    for (const auto& L : layers)
    {
        for (int i = 0; i < L.count; ++i)
        {
            float x = rnd.nextFloat() * (float) w;
            if (L.minW > 20.0f)   // the near trunks hug the edges
                x = rnd.nextBool() ? rnd.nextFloat() * (float) w * 0.2f : (float) w * (0.8f + rnd.nextFloat() * 0.2f);
            const float tw = L.minW + rnd.nextFloat() * (L.maxW - L.minW);
            const float footY = hy + 8.0f + rnd.nextFloat() * 22.0f * (L.minW > 20.0f ? 5.0f : 1.0f);
            juce::Path trunk;
            trunk.startNewSubPath (x - tw * 0.5f, footY);
            trunk.lineTo (x - tw * 0.38f, 0.0f);
            trunk.lineTo (x + tw * 0.38f, 0.0f);
            trunk.lineTo (x + tw * 0.5f, footY);
            trunk.closeSubPath();
            juce::ColourGradient grad (juce::Colour (L.col).withAlpha (L.alpha), x - tw * 0.5f, 0.0f,
                                       juce::Colour (L.col).brighter (0.25f).withAlpha (L.alpha * 0.85f), x + tw * 0.5f, 0.0f, false);
            g.setGradientFill (grad);
            g.fillPath (trunk);
        }
    }
    // the canopy
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff010203).withAlpha (0.95f), 0.0f, 0.0f,
                                             juce::Colour (0xff010203).withAlpha (0.0f), 0.0f, hy * 0.7f, false));
    g.fillRect (0.0f, 0.0f, (float) w, hy * 0.7f);
}

//------------------------------------------------------------------------------
void MyconidMap::spawnOrb (const Dsp::GrainEv& e)
{
    if (orbs.size() >= 90) orbs.erase (orbs.begin());
    static juce::Random rnd (5);
    const float w = (float) getWidth();
    const float t = 0.34f + rnd.nextFloat() * 0.46f;
    const float u = std::sin (e.az) * 0.95f + (rnd.nextFloat() - 0.5f) * 0.12f;
    const auto pt = floorPt (u, t);
    Orb o;
    o.x = juce::jlimit (8.0f, w - 8.0f, pt.x);
    o.floorY = pt.y;
    const float oct = juce::jlimit (-1.0f, 1.0f, std::log2 (juce::jmax (0.25f, e.pitch)));   // -1 .. +1 octaves
    o.peak = 70.0f + 120.0f * (oct * 0.5f + 0.5f) + rnd.nextFloat() * 30.0f;
    o.age = 0.0f;
    o.dur = juce::jlimit (0.7f, 3.4f, e.size * 1.3f + 0.5f);
    o.size = (e.kind == 1 ? 4.5f : 1.8f) + e.amp * 4.2f;
    o.caste = e.caste;
    o.kind = e.kind;
    o.sway = (rnd.nextFloat() - 0.5f) * 40.0f;
    orbs.push_back (o);

    if (ripples.size() >= 18) ripples.erase (ripples.begin());
    ripples.push_back ({ u, t, 0.0f, 0.35f + 0.4f * e.amp });
}

void MyconidMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    if (floorSpecks.empty()) rebuild();

    const float k = 0.25f;
    taintSm += (view.taint - taintSm) * 0.15f;
    capSm   += (view.capPulse - capSm) * k;
    inSm    += (view.inLevel - inSm) * 0.35f;
    meldSm  += (view.meldEnergy - meldSm) * 0.15f;
    stepSm  += (view.stepPulse - stepSm) * 0.5f;
    echoSm  += (view.echoPulse - echoSm) * 0.3f;
    for (size_t i = 0; i < nodeSm.size(); ++i)
        nodeSm[i] += (juce::jlimit (0.0f, 1.0f, view.node[i] * 5.0f) - nodeSm[i]) * 0.3f;
    nodeAngle = view.vortexAngle * view.vortexAmount;

    // the caste's colour
    const int caste = juce::jlimit (0, 3, (int) std::lround (typed.getParam (pSporeType)));
    accent = accent.interpolatedWith (casteColour (caste), 0.10f);

    // new spores become orbs
    int fresh = view.grainSerial - lastSerial;
    if (fresh < 0) { lastSerial = view.grainSerial; fresh = 0; }
    if (fresh > Dsp::kEvents) { lastSerial = view.grainSerial - Dsp::kEvents; fresh = Dsp::kEvents; }
    for (int s = lastSerial; s < lastSerial + fresh; ++s)
        spawnOrb (view.grains[(size_t) (s % Dsp::kEvents)]);
    lastSerial = view.grainSerial;

    for (auto& o : orbs) o.age += 1.0f / 30.0f;
    orbs.erase (std::remove_if (orbs.begin(), orbs.end(), [] (const Orb& o) { return o.age >= o.dur; }), orbs.end());
    for (auto& r : ripples) { r.r += 0.045f; r.a *= 0.93f; }
    ripples.erase (std::remove_if (ripples.begin(), ripples.end(), [] (const Ripple& r) { return r.r > 0.7f || r.a < 0.02f; }), ripples.end());

    const float w = (float) getWidth(), h = (float) getHeight();
    const float density = 0.3f + 0.7f * typed.getParam (pSpores) * 0.01f;
    for (size_t i = 0; i < motes.size(); ++i)
    {
        auto& m = motes[i];
        m.ph += 0.05f;
        m.x += m.vx + std::sin (m.ph + (float) i) * 0.12f;
        m.y += m.vy * (0.6f + density);
        if (m.y < 0.0f) { m.y = h; m.x = (float) ((i * 53) % (int) juce::jmax (1.0f, w)); }
        if (m.x < 0.0f) m.x += w;
        if (m.x > w) m.x -= w;
    }

    // the beam
    const bool pattern = (int) std::lround (typed.getParam (pPuffRate)) == 1;
    const int n = juce::jlimit (4, kStones, (int) std::lround (typed.getParam (pSteps)));
    if (pattern)
    {
        const auto sp = stepPoint (juce::jlimit (0, n - 1, view.step), n);
        beamX += (sp.x - beamX) * 0.45f;
        beamFoot += ((sp.y - 6.0f) - beamFoot) * 0.45f;
        beamLevel = 0.3f + 0.7f * stepSm;
        lastStep = view.step;
    }
    else
    {
        const auto base = sovereignBase();
        beamX += ((float) getWidth() * 0.5f - beamX) * 0.3f;
        beamFoot += ((base.y - 0.93f * 150.0f) - beamFoot) * 0.3f;
        beamLevel = 0.16f + 0.84f * juce::jmin (1.0f, inSm + 0.35f * capSm);
    }
    hintFade = mouseIn ? juce::jmax (0.0f, hintFade - 0.01f) : hintFade;
}

//------------------------------------------------------------------------------
void MyconidMap::drawSovereign (juce::Graphics& g, juce::Colour c)
{
    const auto base = sovereignBase();
    const float S = 150.0f * (1.0f + 0.03f * capSm);

    // the outline, once: a stalk and a cap
    static const std::vector<juce::Point<float>> outline = []
    {
        std::vector<juce::Point<float>> p;
        auto seg = [&p] (juce::Point<float> a, juce::Point<float> b, int n)
        {
            for (int i = 0; i < n; ++i) p.push_back (a + (b - a) * ((float) i / (float) n));
        };
        seg ({ -0.12f, 0.0f }, { -0.075f, -0.30f }, 12);
        seg ({ -0.075f, -0.30f }, { -0.058f, -0.60f }, 12);
        seg ({ -0.058f, -0.60f }, { -0.30f, -0.575f }, 12);
        seg ({ -0.30f, -0.575f }, { -0.46f, -0.62f }, 7);
        for (int i = 0; i <= 56; ++i)
        {
            const float ph = kPi * (float) i / 56.0f;
            p.push_back ({ -0.46f * std::cos (ph), -0.62f - 0.31f * std::sin (ph) });
        }
        seg ({ 0.46f, -0.62f }, { 0.30f, -0.575f }, 7);
        seg ({ 0.30f, -0.575f }, { 0.058f, -0.60f }, 12);
        seg ({ 0.058f, -0.60f }, { 0.075f, -0.30f }, 12);
        seg ({ 0.075f, -0.30f }, { 0.12f, 0.0f }, 12);
        return p;
    }();

    auto at = [&] (juce::Point<float> p) { return juce::Point<float> (base.x + p.x * S, base.y + p.y * S); };

    glow (g, { base.x, base.y - 0.62f * S }, S * 0.8f, c, 0.10f + 0.28f * capSm);
    glow (g, base, S * 0.55f, c, 0.12f + 0.22f * capSm);

    juce::Path body;
    for (size_t i = 0; i < outline.size(); ++i)
    {
        const auto p = at (outline[i]);
        if (i == 0) body.startNewSubPath (p); else body.lineTo (p);
    }
    body.closeSubPath();
    g.setColour (juce::Colour (0xff010304).withAlpha (0.93f));
    g.fillPath (body);

    // the outline is made of light, like the specks of the floor
    juce::Random jit ((juce::int64) (time * 30.0));
    juce::RectangleList<float> dots;
    const float shake = 0.4f + 2.2f * taintSm;
    for (size_t i = 0; i < outline.size(); ++i)
    {
        const auto p = at (outline[i]);
        const float flick = 0.5f + 0.5f * std::sin ((float) time * 3.0f + (float) i * 0.7f);
        const float s = 1.3f + 0.9f * flick * (0.4f + capSm);
        dots.addWithoutMerging ({ p.x - s * 0.5f + (jit.nextFloat() - 0.5f) * shake, p.y - s * 0.5f + (jit.nextFloat() - 0.5f) * shake, s, s });
    }
    g.setColour (c.withAlpha (0.55f + 0.4f * capSm));
    g.fillRectList (dots);

    // glowing spots on the cap
    static const juce::Point<float> spots[] = { { -0.26f, -0.74f }, { -0.10f, -0.84f }, { 0.12f, -0.82f }, { 0.28f, -0.73f }, { 0.0f, -0.69f }, { -0.37f, -0.66f }, { 0.38f, -0.66f } };
    for (size_t i = 0; i < sizeof (spots) / sizeof (spots[0]); ++i)
    {
        const auto p = at (spots[i]);
        const float tw = 0.5f + 0.5f * std::sin ((float) time * 1.6f + (float) i * 1.9f);
        glow (g, p, 9.0f, c, (0.15f + 0.5f * tw) * (0.5f + 0.9f * capSm));
        g.setColour (juce::Colours::white.withAlpha (0.35f + 0.5f * tw));
        g.fillEllipse (p.x - 1.4f, p.y - 1.4f, 2.8f, 2.8f);
    }

    // corruption: writhing tendrils
    if (taintSm > 0.05f)
    {
        for (float side : { -1.0f, 1.0f })
        {
            juce::Path t;
            const float wag = std::sin ((float) time * 6.5f + side * 2.0f) * 14.0f * taintSm;
            t.startNewSubPath (base.x + side * 0.1f * S, base.y - 0.04f * S);
            t.quadraticTo (base.x + side * (0.30f * S + wag), base.y - 0.02f * S + 8.0f,
                           base.x + side * (0.42f * S - wag), base.y + 14.0f * taintSm);
            g.setColour (c.withAlpha (0.6f * taintSm));
            g.strokePath (t, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
}

//------------------------------------------------------------------------------
void MyconidMap::drawHud (juce::Graphics& g, juce::Colour c)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    const juce::Colour label = juce::Colours::white.withAlpha (0.30f);
    const juce::Colour value = juce::Colours::white.withAlpha (0.72f);

    const int ppqInt = (int) std::floor (juce::jmax (0.0, view.ppq));
    const double frac = juce::jmax (0.0, view.ppq) - std::floor (juce::jmax (0.0, view.ppq));
    const juce::String position = juce::String (ppqInt / 4 + 1) + "." + juce::String (ppqInt % 4 + 1) + "." + juce::String ((int) (frac * 4.0) + 1);

    struct Line { const char* label; juce::String value; };
    const Line lines[] = {
        { "TEMPO",     juce::String (juce::roundToInt ((float) view.bpm)) + " BPM" },
        { "STEP",      juce::String::formatted ("%02d / %02d", view.step + 1, view.steps) },
        { "HITS",      juce::String::formatted ("%02d", view.hits) },
        { "SPORES",    juce::String::formatted ("%02d", view.activeGrains) },
        { "POSITION",  position },
        { "PITCH",     view.voiced && view.f0 > 0.0f ? juce::String (juce::roundToInt (view.f0)) + " HZ" : juce::String ("--") },
        { "TRANSPORT", view.playing ? "playing" : "free" }
    };

    g.setFont (monoFont (9.5f));
    float y = 14.0f;
    for (const auto& l : lines)
    {
        g.setColour (label);
        g.drawText (l.label, juce::Rectangle<float> (w - 170.0f, y, 80.0f, 12.0f), juce::Justification::centredRight, false);
        g.setColour (value);
        g.drawText (l.value, juce::Rectangle<float> (w - 84.0f, y, 74.0f, 12.0f), juce::Justification::centredRight, false);
        y += 13.0f;
    }

    // the title, top left
    g.setColour (c.withAlpha (0.55f));
    g.setFont (monoFont (10.5f).withExtraKerningFactor (0.4f));
    g.drawText ("M Y C O N I D", juce::Rectangle<float> (14.0f, 12.0f, 200.0f, 14.0f), juce::Justification::centredLeft, false);

    // the bottom line
    const int caste = juce::jlimit (0, 3, (int) std::lround (typed.getParam (pSporeType)));
    const int ej = juce::jlimit (0, 3, (int) std::lround (typed.getParam (pPuffRate)));
    g.setFont (monoFont (9.0f));
    g.setColour (label);
    g.drawText (juce::String (kSporeTypes[caste]).toUpperCase() + "  /  " + juce::String (kPuffRates[ej]).toUpperCase(),
                juce::Rectangle<float> (14.0f, h - 22.0f, 260.0f, 12.0f), juce::Justification::centredLeft, false);
    g.drawText (juce::String (view.steps) + " STEPS  /  " + juce::String (kPuffSyncs[juce::jlimit (0, 5, (int) std::lround (typed.getParam (pPuffSync)))]).toUpperCase(),
                juce::Rectangle<float> (w - 274.0f, h - 22.0f, 260.0f, 12.0f), juce::Justification::centredRight, false);

    if (hintFade > 0.02f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.26f * hintFade));
        g.drawText ("click a stone to toggle a step  /  click the forest to sow spores",
                    juce::Rectangle<float> (0.0f, h - 40.0f, w, 12.0f), juce::Justification::centred, false);
    }
}

//------------------------------------------------------------------------------
void MyconidMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const float w = (float) getWidth(), h = (float) getHeight(), hy = h * 0.5f;
    if (floorSpecks.empty() || builtW != getWidth() || builtH != getHeight()) rebuild();

    const juce::Colour ac = accent.interpolatedWith (kTaint, taintSm * 0.85f);
    const int n = juce::jlimit (4, kStones, (int) std::lround (typed.getParam (pSteps)));
    const bool pattern = (int) std::lround (typed.getParam (pPuffRate)) == 1;
    const auto base = sovereignBase();

    // sky and ground
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff020406), 0.0f, 0.0f, juce::Colour (0xff0b1417), 0.0f, hy, false));
    g.fillRect (0.0f, 0.0f, w, hy);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b1417), 0.0f, hy, juce::Colour (0xff030506), 0.0f, h, false));
    g.fillRect (0.0f, hy, w, h - hy);
    if (forest.isValid()) g.drawImageAt (forest, 0, 0);

    // fog on the horizon
    g.setGradientFill (juce::ColourGradient (ac.withAlpha (0.0f), 0.0f, hy - 70.0f, ac.withAlpha (0.10f + 0.06f * inSm), 0.0f, hy + 4.0f, false));
    g.fillRect (0.0f, hy - 70.0f, w, 74.0f);
    g.setGradientFill (juce::ColourGradient (ac.withAlpha (0.10f + 0.06f * inSm), 0.0f, hy + 4.0f, ac.withAlpha (0.0f), 0.0f, hy + 60.0f, false));
    g.fillRect (0.0f, hy + 4.0f, w, 56.0f);

    // light sources that touch the floor
    struct Src { float x, y, r, s; };
    std::vector<Src> srcs;
    srcs.reserve (48);
    srcs.push_back ({ beamX, beamFoot + 8.0f, 75.0f, 0.75f * beamLevel });
    srcs.push_back ({ base.x, base.y, 95.0f, 0.18f + 0.45f * capSm });
    for (int k = 0; k < n; ++k)
        if (typed.getParam (pStep0 + k) > 0.5f)
        {
            const auto s = stepPoint (k, n);
            const float cur = (pattern && k == view.step) ? stepSm : 0.0f;
            srcs.push_back ({ s.x, s.y, 36.0f, 0.22f + 0.7f * cur });
        }
    const int active = juce::jlimit (3, 8, (int) std::lround (typed.getParam (pNetworkNodes)));
    for (int i = 0; i < active; ++i)
    {
        const auto s = nodePoint (i, active);
        srcs.push_back ({ s.x, s.y, 42.0f, 0.15f + 1.1f * nodeSm[(size_t) i] });
    }
    if (mouseIn) srcs.push_back ({ mouse.x, mouse.y, 60.0f, 0.3f });

    // the floor of light
    {
        static const int kLevels = 8;
        juce::RectangleList<float> lists[kLevels];
        const float tm = (float) time;
        for (const auto& sp : floorSpecks)
        {
            float L = 0.05f + 0.06f * sp.t + 0.025f * std::sin (tm * 0.8f + sp.seed * 40.0f);
            for (const auto& s : srcs)
            {
                const float dx = sp.sx - s.x;
                if (dx > s.r * 2.6f || dx < -s.r * 2.6f) continue;
                const float dy = (sp.sy - s.y) * 2.6f;
                L += s.s / (1.0f + (dx * dx + dy * dy) / (s.r * s.r) * 2.2f);
            }
            for (const auto& r : ripples)
            {
                const float du = sp.u - r.u, dt = (sp.t - r.t) * 1.4f;
                const float d = std::sqrt (du * du + dt * dt) - r.r;
                L += r.a * std::exp (-d * d / 0.0025f);
            }
            L *= 0.55f + 0.45f * sp.t;
            const int b = juce::jlimit (0, kLevels - 1, (int) (L * (float) kLevels));
            lists[b].addWithoutMerging ({ sp.sx - sp.size * 0.5f, sp.sy - sp.size * 0.5f, sp.size, sp.size });
        }
        const juce::Colour dim = ac.withBrightness (0.35f).withSaturation (0.5f);
        for (int b = 0; b < kLevels; ++b)
        {
            const float f = ((float) b + 0.5f) / (float) kLevels;
            juce::Colour c = dim.interpolatedWith (ac, juce::jmin (1.0f, f * 1.3f));
            if (f > 0.7f) c = c.interpolatedWith (juce::Colours::white, (f - 0.7f) * 1.7f);
            g.setColour (c.withAlpha (0.2f + 0.8f * f));
            g.fillRectList (lists[b]);
        }
    }

    // the hyphae under the moss: roots from the Sovereign to every node, and the ring between nodes
    {
        for (int i = 0; i < active; ++i)
        {
            const auto a = nodePoint (i, active);
            const auto b2 = nodePoint ((i + 1) % active, active);
            const float act = nodeSm[(size_t) i];
            juce::Path root;
            root.startNewSubPath (base);
            root.quadraticTo ((base.x + a.x) * 0.5f + (i % 2 ? 14.0f : -14.0f), (base.y + a.y) * 0.5f + 8.0f, a.x, a.y);
            g.setColour (ac.withAlpha (0.10f + 0.3f * act));
            g.strokePath (root, juce::PathStrokeType (0.9f + 0.9f * act));
            juce::Path link;
            link.startNewSubPath (a);
            link.quadraticTo ((a.x + b2.x) * 0.5f, (a.y + b2.y) * 0.5f + 10.0f, b2.x, b2.y);
            g.setColour (ac.withAlpha (0.06f + 0.18f * act));
            g.strokePath (link, juce::PathStrokeType (0.8f));
            if (act > 0.06f)
            {
                const float tt = std::fmod ((float) time * 1.4f + (float) i * 0.37f, 1.0f);
                const float px = (1.0f - tt) * (1.0f - tt) * base.x + 2.0f * (1.0f - tt) * tt * ((base.x + a.x) * 0.5f) + tt * tt * a.x;
                const float py = (1.0f - tt) * (1.0f - tt) * base.y + 2.0f * (1.0f - tt) * tt * ((base.y + a.y) * 0.5f + 8.0f) + tt * tt * a.y;
                glow (g, { px, py }, 12.0f, ac, act * 0.6f);
                g.setColour (juce::Colours::white.withAlpha (act));
                g.fillEllipse (px - 1.6f, py - 1.6f, 3.2f, 3.2f);
            }
        }
        for (int i = 0; i < active; ++i)
        {
            const auto a = nodePoint (i, active);
            const float act = nodeSm[(size_t) i];
            glow (g, a, 20.0f, ac, 0.15f + 0.65f * act);
            g.setColour (ac.withAlpha (0.55f + 0.45f * act));
            g.fillEllipse (a.x - 3.0f, a.y - 1.8f, 6.0f, 3.6f);
        }
    }

    // the Sovereign, standing in the middle of the ring
    drawSovereign (g, ac);

    // the Fairy Ring of stones
    for (int k = 0; k < n; ++k)
    {
        const auto s = stepPoint (k, n);
        const bool on = typed.getParam (pStep0 + k) > 0.5f;
        const bool cur = pattern && k == view.step;
        const bool hot = k == hoverStep;
        const float bob = on ? std::sin ((float) time * 1.8f + (float) k * 0.9f) * 1.6f : 0.0f;
        const float lift = on ? 10.0f + bob + (cur ? 5.0f * stepSm : 0.0f) : 0.0f;

        // the stone
        g.setColour (juce::Colour (0xff020406));
        g.fillEllipse (s.x - 9.0f, s.y - 3.5f, 18.0f, 7.0f);
        g.setColour (ac.withAlpha (hot ? 0.9f : (on ? 0.5f : 0.22f)));
        g.drawEllipse (s.x - 9.0f, s.y - 3.5f, 18.0f, 7.0f, 1.0f);
        if (k % 4 == 0)
        {
            g.setColour (ac.withAlpha (0.28f));
            g.drawEllipse (s.x - 12.5f, s.y - 5.5f, 25.0f, 11.0f, 0.8f);
        }
        if (on)
        {
            // a thread of light up to the orb, and the orb
            g.setColour (ac.withAlpha (0.35f));
            g.drawLine (s.x, s.y, s.x, s.y - lift, 1.0f);
            const float gl = 0.45f + 0.55f * (cur ? stepSm : 0.0f);
            glow (g, { s.x, s.y - lift }, 20.0f + 14.0f * (cur ? stepSm : 0.0f), ac, gl);
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.fillEllipse (s.x - 3.0f, s.y - lift - 3.0f, 6.0f, 6.0f);
            if (cur)
            {
                g.setColour (ac.withAlpha (0.4f + 0.6f * stepSm));
                g.drawEllipse (s.x - 7.0f - 5.0f * stepSm, s.y - lift - 7.0f - 5.0f * stepSm, 14.0f + 10.0f * stepSm, 14.0f + 10.0f * stepSm, 1.2f);
            }
        }
        else if (cur || hot)
        {
            g.setColour (ac.withAlpha (hot ? 0.6f : 0.35f));
            g.fillEllipse (s.x - 2.0f, s.y - 6.0f, 4.0f, 4.0f);
        }
    }

    // spores rising as orbs
    for (const auto& o : orbs)
    {
        const float p = o.age / o.dur;
        const float rise = 1.0f - (1.0f - p) * (1.0f - p);
        const float y = o.floorY - o.peak * rise;
        const float x = o.x + o.sway * rise + std::sin (o.age * 3.0f + o.x) * 3.0f;
        const float fade = (p < 0.08f ? p / 0.08f : 1.0f) * std::pow (1.0f - p, 1.2f);
        const auto col = (casteColour (o.caste)).interpolatedWith (kTaint, taintSm * 0.85f);
        glow (g, { x, y }, o.size * 4.5f, col, 0.55f * fade);
        if (o.kind == 1)
        {
            g.setColour (col.withAlpha (0.9f * fade));
            g.drawEllipse (x - o.size, y - o.size, o.size * 2.0f, o.size * 2.0f, 1.3f);
            g.setColour (juce::Colours::white.withAlpha (0.5f * fade));
            g.fillEllipse (x - 1.2f, y - 1.2f, 2.4f, 2.4f);
        }
        else
        {
            g.setColour (juce::Colours::white.withAlpha (0.92f * fade));
            g.fillEllipse (x - o.size * 0.5f, y - o.size * 0.5f, o.size, o.size);
        }
    }

    // dust in the air
    {
        juce::RectangleList<float> dust;
        for (const auto& m : motes)
        {
            const float tw = 0.5f + 0.5f * std::sin (m.ph);
            if (tw * m.a > 0.22f) dust.addWithoutMerging ({ m.x, m.y, 1.4f, 1.4f });
        }
        g.setColour (ac.withAlpha (0.45f));
        g.fillRectList (dust);
    }

    // the beam
    {
        const float lv = beamLevel;
        const float x = beamX;
        const float foot = juce::jmax (20.0f, beamFoot);
        auto col = [&] (float a) { return ac.interpolatedWith (juce::Colours::white, 0.3f).withAlpha (juce::jlimit (0.0f, 1.0f, a)); };
        g.setGradientFill (juce::ColourGradient (col (0.0f), x, 0.0f, col (0.10f * lv), x, foot, false));
        g.fillRect (x - 13.0f, 0.0f, 26.0f, foot);
        g.setGradientFill (juce::ColourGradient (col (0.0f), x, 0.0f, col (0.30f * lv), x, foot, false));
        g.fillRect (x - 4.0f, 0.0f, 8.0f, foot);
        g.setGradientFill (juce::ColourGradient (col (0.0f), x, 0.0f, juce::Colours::white.withAlpha (juce::jlimit (0.0f, 1.0f, 0.9f * lv)), x, foot, false));
        g.fillRect (x - 0.8f, 0.0f, 1.6f, foot);
        glow (g, { x, foot }, 26.0f + 18.0f * lv, ac, 0.55f * lv);
    }

    // edges fall into darkness
    {
        const juce::Colour dk (0xff010203);
        g.setGradientFill (juce::ColourGradient (dk.withAlpha (0.85f), 0.0f, 0.0f, dk.withAlpha (0.0f), w * 0.22f, 0.0f, false));
        g.fillRect (0.0f, 0.0f, w * 0.22f, h);
        g.setGradientFill (juce::ColourGradient (dk.withAlpha (0.85f), w, 0.0f, dk.withAlpha (0.0f), w * 0.78f, 0.0f, false));
        g.fillRect (w * 0.78f, 0.0f, w * 0.22f, h);
        g.setGradientFill (juce::ColourGradient (dk.withAlpha (0.9f), 0.0f, h, dk.withAlpha (0.0f), 0.0f, h - 60.0f, false));
        g.fillRect (0.0f, h - 60.0f, w, 60.0f);
    }

    if (haveView) drawHud (g, ac);
    endClip (g);
}

//------------------------------------------------------------------------------
void MyconidMap::mouseDown (const juce::MouseEvent& e)
{
    mouse = e.position;
    mouseIn = true;
    const int s = stepAt (e.position);
    if (s >= 0)
    {
        paintValue = typed.getParam (pStep0 + s) > 0.5f ? 0 : 1;
        setStep (s, paintValue == 1);
        return;
    }
    paintValue = -1;
    const float w = (float) getWidth(), h = (float) getHeight();
    const float ax = juce::jlimit (-1.0f, 1.0f, (e.position.x - w * 0.5f) / (w * 0.42f));
    const float vel = juce::jlimit (0.35f, 1.0f, 0.35f + 0.65f * (e.position.y - h * 0.5f) / (h * 0.5f));
    typed.postEvent (0, ax, vel);
    // instant feedback, ahead of the engine's own spores
    const float t = juce::jlimit (0.05f, 1.0f, std::pow (juce::jlimit (0.0f, 1.0f, (e.position.y - h * 0.5f) / (h * 0.5f - 4.0f)), 0.625f));
    const float halfW = w * (0.18f + 0.52f * t);
    ripples.push_back ({ (e.position.x - w * 0.5f) / halfW, t, 0.0f, 0.8f });
}

void MyconidMap::mouseDrag (const juce::MouseEvent& e)
{
    mouse = e.position;
    if (paintValue < 0) return;
    const int s = stepAt (e.position);
    if (s >= 0 && (typed.getParam (pStep0 + s) > 0.5f ? 1 : 0) != paintValue)
        setStep (s, paintValue == 1);
}

void MyconidMap::mouseUp (const juce::MouseEvent&) { paintValue = -1; }

void MyconidMap::mouseMove (const juce::MouseEvent& e)
{
    mouse = e.position;
    mouseIn = true;
    hoverStep = stepAt (e.position);
    setMouseCursor (hoverStep >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void MyconidMap::mouseExit (const juce::MouseEvent&)
{
    mouseIn = false;
    hoverStep = -1;
    mouse = { -100.0f, -100.0f };
}

//==============================================================================
MyconidStrip::MyconidStrip (MyconidProcessor& p) : proc (p)
{
    for (auto* b : { &bEuclid, &bRandom, &bClear, &bLeft, &bRight })
        addAndMakeVisible (*b);

    bEuclid.setTooltip ("Spread evenly: each press adds a hit");
    bRandom.setTooltip ("A random pattern");
    bClear.setTooltip ("Clear the ring");
    bLeft.setTooltip ("Rotate left");
    bRight.setTooltip ("Rotate right");

    bEuclid.onClick = [this]
    {
        const int n = stepCount();
        euclidHits = euclidHits >= n - 1 ? 2 : euclidHits + 1;
        std::vector<bool> s ((size_t) kMaxSteps, false);
        for (int i = 0; i < n; ++i) s[(size_t) i] = ((i * euclidHits) % n) < euclidHits;
        applyPattern (s);
    };
    bRandom.onClick = [this]
    {
        const int n = stepCount();
        juce::Random rnd;
        std::vector<bool> s ((size_t) kMaxSteps, false);
        for (int i = 0; i < n; ++i) s[(size_t) i] = rnd.nextFloat() < (i % 4 == 0 ? 0.7f : 0.3f);
        applyPattern (s);
    };
    bClear.onClick = [this] { applyPattern (std::vector<bool> ((size_t) kMaxSteps, false)); };
    bLeft.onClick = [this]
    {
        const int n = stepCount();
        auto s = current();
        std::vector<bool> r = s;
        for (int i = 0; i < n; ++i) r[(size_t) i] = s[(size_t) ((i + 1) % n)];
        applyPattern (r);
    };
    bRight.onClick = [this]
    {
        const int n = stepCount();
        auto s = current();
        std::vector<bool> r = s;
        for (int i = 0; i < n; ++i) r[(size_t) ((i + 1) % n)] = s[(size_t) i];
        applyPattern (r);
    };
    startTimerHz (15);
}

int MyconidStrip::stepCount() const { return juce::jlimit (4, kMaxSteps, (int) std::lround (proc.getParam (pSteps))); }

std::vector<bool> MyconidStrip::current() const
{
    std::vector<bool> s ((size_t) kMaxSteps, false);
    for (int i = 0; i < kMaxSteps; ++i) s[(size_t) i] = proc.getParam (pStep0 + i) > 0.5f;
    return s;
}

void MyconidStrip::applyPattern (const std::vector<bool>& s)
{
    for (int i = 0; i < kMaxSteps; ++i)
        if (s[(size_t) i] != (proc.getParam (pStep0 + i) > 0.5f))
            setStep (i, s[(size_t) i]);
}

void MyconidStrip::setStep (int i, bool on) { setParamPlain (proc, pStep0 + i, on ? 1.0f : 0.0f); }

void MyconidStrip::resized()
{
    const int y = 30, h = 26;
    int x = 0;
    const int widths[] = { 74, 74, 62, 40, 40 };
    juce::Button* bs[] = { &bEuclid, &bRandom, &bClear, &bLeft, &bRight };
    const int gap = (getWidth() - (74 + 74 + 62 + 40 + 40)) / 4;
    for (int i = 0; i < 5; ++i)
    {
        bs[i]->setBounds (x, y, widths[i], h);
        x += widths[i] + gap;
    }
}

int MyconidStrip::cellAt (juce::Point<float> p) const
{
    if (p.y < 0.0f || p.y > 26.0f) return -1;
    const int i = (int) (p.x / ((float) getWidth() / (float) kMaxSteps));
    return i >= 0 && i < stepCount() ? i : -1;
}

void MyconidStrip::mouseDown (const juce::MouseEvent& e)
{
    const int i = cellAt (e.position);
    if (i < 0) return;
    paintValue = proc.getParam (pStep0 + i) > 0.5f ? 0 : 1;
    setStep (i, paintValue == 1);
}

void MyconidStrip::mouseDrag (const juce::MouseEvent& e)
{
    if (paintValue < 0) return;
    const int i = cellAt (e.position);
    if (i >= 0 && (proc.getParam (pStep0 + i) > 0.5f ? 1 : 0) != paintValue) setStep (i, paintValue == 1);
}

void MyconidStrip::paint (juce::Graphics& g)
{
    Dsp::View vw;
    const bool have = proc.copyView (vw);
    const int n = stepCount();
    const float cw = (float) getWidth() / (float) kMaxSteps;
    const int caste = juce::jlimit (0, 3, (int) std::lround (proc.getParam (pSporeType)));
    const juce::Colour ac = casteColour (caste);
    for (int i = 0; i < kMaxSteps; ++i)
    {
        const auto r = juce::Rectangle<float> ((float) i * cw + 1.5f, 2.0f, cw - 3.0f, 22.0f);
        const bool inRing = i < n;
        const bool on = proc.getParam (pStep0 + i) > 0.5f;
        const bool cur = have && i == vw.step && inRing;
        if (! inRing)
        {
            g.setColour (skc::line.withAlpha (0.25f));
            g.drawRoundedRectangle (r, 3.0f, 1.0f);
            continue;
        }
        if (on)
        {
            g.setColour (ac.withAlpha (cur ? 1.0f : 0.72f));
            g.fillRoundedRectangle (r, 3.0f);
        }
        else
        {
            g.setColour (skc::panel.brighter (0.1f));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (skc::line);
            g.drawRoundedRectangle (r, 3.0f, 1.0f);
        }
        if (cur)
        {
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.fillRect (r.getX() + 2.0f, r.getBottom() + 1.0f, r.getWidth() - 4.0f, 1.5f);
        }
        if (i % 4 == 0)
        {
            g.setColour (on ? juce::Colour (0xff04070a) : skc::dim);
            g.fillEllipse (r.getCentreX() - 1.5f, r.getCentreY() - 1.5f, 3.0f, 3.0f);
        }
    }
}

//==============================================================================
MyconidEditor::MyconidEditor (MyconidProcessor& p)
    : Editor (p, { "My", "conid", "the fungal spore network",
                   "MYCONID", "THE SPORE NETWORK",
                   { "COLONY", "DANCE", "RAPPORT", "MIND", "OUTPUT" },
                   sk::ui::Emblem::leaf, 0 }),
      typed (p), map (p)
{
    setMap (map);

    // Four headline sigil knobs
    knob (pSpores, "Spores");
    knob (pMelding, "Melding");
    knob (pRot, "Rot");
    knob (pBloom, "Bloom");

    // Page 0: COLONY
    heading (0, "THE SPORE CLOUD");
    choices (0, pSporeType, 2);
    choices (0, pPuffRate, 4);
    heading (0, "THE SPORES");
    row (0, pCapSize, "Cap Size");
    row (0, pSporeSize, "Size");
    row (0, pScatter, "Scatter");
    row (0, pColonySpread, "Spread");
    row (0, pDecayFlutter, "Jitter");
    row (0, pCloud, "Level");

    // Page 1: DANCE
    heading (1, "CIRCLE DANCE");
    choices (1, pPuffSync, 3);
    row (1, pSwing, "Swing");
    row (1, pSteps, "Length");
    heading (1, "FAIRY RING");
    custom (1, std::make_unique<MyconidStrip> (p), 56);
    heading (1, "ANIMATING ECHO");
    row (1, pResurrect, "Ghosts");
    choices (1, pResurrectSync, 4);

    // Page 2: RAPPORT
    heading (2, "ACOUSTIC TELEPATHY");
    row (2, pRapport, "Level");
    row (2, pCrossBleed, "Bleed");
    heading (2, "MYCELIAL HYPHAE");
    row (2, pNetworkNodes, "Conduits");
    row (2, pHyphaeDelay, "Delay");
    choices (2, pCavityTune, 4);
    row (2, pCavity, "Cavity");
    heading (2, "FAIRY VORTEX");
    row (2, pVortex, "Orbit");
    row (2, pVortexRate, "Rate");

    // Page 3: MIND
    heading (3, "VELVET MELTER");
    row (3, pPacify, "Soften");
    row (3, pSloth, "Inertia");
    heading (3, "MOSS BEDS");
    row (3, pMossCutoff, "Cutoff");
    choices (3, pMeltTone, 3);
    heading (3, "PHANTASM");
    row (3, pHallucinate, "Flutter");
    row (3, pPhantasmRate, "Rate");
    heading (3, "ZUGGTMOY'S TAINT");
    row (3, pTaint, "Corruption");

    // Page 4: OUTPUT
    heading (4, "LEVELS & FIELD");
    row (4, pMix);
    row (4, pWidth);
    row (4, pOutput);
    row (4, pCeiling);
    heading (4, "THE CAVERN");
    row (4, pCavern, "Level");
    row (4, pCavernSize, "Size");
    outputSection (4);

    finish();
}

void MyconidEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("CASTE");
    values.add (kSporeTypes[juce::jlimit (0, kNumSporeTypes - 1, (int) std::lround (typed.getParam (pSporeType)))]);

    labels.add ("EJECTION");
    values.add (kPuffRates[juce::jlimit (0, 3, (int) std::lround (typed.getParam (pPuffRate)))]);

    labels.add ("PITCH");
    myc::Dsp::View vw;
    if (typed.copyView (vw) && vw.voiced && vw.f0 > 0.0f)
        values.add (juce::String ((int) std::lround (vw.f0)) + " Hz");
    else
        values.add ("-");

    rightLabel = "MELDING";
    rightValue = juce::String ((int) std::lround (typed.getParam (pMelding))) + " %";
}
