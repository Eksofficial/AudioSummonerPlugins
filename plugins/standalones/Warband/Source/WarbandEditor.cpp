#include "WarbandEditor.h"

namespace
{
    constexpr int kW = 900;
    constexpr int kH = 662;     // 2.0: 584 + the muster roll band
    constexpr int footY = 584;

    const juce::Rectangle<int> mapRect   (20, 64, 540, 432);
    const juce::Rectangle<int> panelRect (578, 64, 302, 432);
    const juce::Rectangle<int> musterRect (20, 506, 860, 70);   // 2.0: the recruits, Rally and Charge

    constexpr float maxMetres = 330.0f;

    juce::String metres (float m) { return juce::String (juce::roundToInt (m)) + " M"; }
}

//==============================================================================
WtMap::WtMap (WarbandAudioProcessor& p) : proc (p)
{
    for (int i = 0; i < NV; ++i)
        sway[(size_t) i] = rng.nextFloat() * juce::MathConstants<float>::twoPi;

    for (auto& d : dust)
        d.life = 0.0f;

    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
    startTimerHz (30);
}

juce::Point<float> WtMap::listener() const
{
    return { getWidth() * 0.5f, getHeight() - 58.0f };
}

float WtMap::radiusFor (float m) const
{
    const float maxR = listener().y - 34.0f;
    return maxR * std::sqrt (juce::jlimit (0.0f, maxMetres, m) / maxMetres);
}

juce::Point<float> WtMap::voicePos (const WarbandAudioProcessor::VoiceView& v) const
{
    const auto l = listener();
    const float r = radiusFor (v.depthM);
    const float spread = 235.0f * (0.6f + 0.4f * r / (l.y - 34.0f));
    return { l.x + v.pan * spread, l.y - r };
}

float WtMap::envAgo (float ms, bool output) const
{
    const int count = proc.getEnvFrameCount();
    const int back = juce::roundToInt (ms / 10.0f);
    if (count <= 0 || back >= WarbandAudioProcessor::envFrames - 2 || back >= count)
        return 0.0f;
    const int f = count - 1 - back;
    return output ? proc.getOutputEnv (f) : proc.getInputEnv (f);
}

void WtMap::timerCallback()
{
    time += 1.0 / 30.0;
    haveView = proc.copyVoices (views) || haveView;

    // Auto-ranging reference so the animation works at any input level
    float inPeak = 0.0f, outPeak = 0.0f;
    for (int k = 0; k < 300; k += 3)
    {
        inPeak  = juce::jmax (inPeak,  envAgo ((float) k * 10.0f, false));
        outPeak = juce::jmax (outPeak, envAgo ((float) k * 10.0f, true));
    }
    inRef  = juce::jmax (0.02f, inPeak);
    outRef = juce::jmax (0.02f, outPeak);
    inNow  = juce::jlimit (0.0f, 1.0f, envAgo (0.0f, false) / inRef);
    outNow = juce::jlimit (0.0f, 1.0f, envAgo (0.0f, true) / outRef);

    const float wobble = proc.getParam (wb::pWobble);

    for (int i = 0; i < NV; ++i)
    {
        const auto& v = views[(size_t) i];
        if (v.gain < 0.01f)
        {
            act[(size_t) i] *= 0.8f;
            continue;
        }

        // Each voice lights up when the input reaches it (its own reaction time)
        const float e = juce::jlimit (0.0f, 1.0f, envAgo (v.delayMs, false) / inRef);
        const float target = std::pow (e, 0.7f);
        float& a = act[(size_t) i];
        a += (target - a) * (target > a ? 0.6f : 0.18f);

        auto p = voicePos (v);
        p.x += std::sin ((float) time * (1.1f + 0.013f * (float) (i % 37)) + sway[(size_t) i]) * (0.6f + wobble * 0.08f);
        p.y += std::cos ((float) time * (0.7f + 0.011f * (float) (i % 23)) + sway[(size_t) i]) * (0.4f + wobble * 0.04f);

        if (! placed[(size_t) i]) { shown[(size_t) i] = p; placed[(size_t) i] = true; }
        shown[(size_t) i] += (p - shown[(size_t) i]) * 0.18f;
    }

    // Murmur and swarm dust drifting around the army
    const float mass   = proc.getParam (wb::pMass) / 100.0f;
    const float murmur = juce::jmin (1.0f, proc.getParam (wb::pMurmur) / 100.0f + 0.6f * mass);
    const float swarm  = juce::jmin (1.4f, proc.getParam (wb::pSwarm) / 100.0f + 0.9f * mass);
    const int want = juce::jlimit (0, maxDust, (int) (110.0f * murmur + 50.0f * swarm));

    for (int k = 0; k < maxDust; ++k)
    {
        auto& d = dust[(size_t) k];
        if (d.life <= 0.0f)
        {
            if (k >= want || ! haveView) continue;
            const int vi = rng.nextInt (NV);
            if (views[(size_t) vi].gain < 0.01f) continue;
            const auto p = shown[(size_t) vi];
            d.x = p.x + (rng.nextFloat() - 0.5f) * 60.0f;
            d.y = p.y + (rng.nextFloat() - 0.5f) * 40.0f;
            d.vx = (rng.nextFloat() - 0.5f) * 0.6f;
            d.vy = -0.1f - rng.nextFloat() * 0.35f;
            d.life = 1.0f;
            d.seed = rng.nextFloat();
        }
        d.x += d.vx;
        d.y += d.vy;
        d.life -= 0.006f + 0.004f * d.seed;
        if (k >= want) d.life -= 0.05f;
    }

    // Echo: a wave from the hillside, lit by the input as it was one echo ago
    const float echoAmt = proc.getShown (wb::pEcho) / 100.0f;
    echoPulse = echoAmt * juce::jlimit (0.0f, 1.0f, envAgo (proc.getParam (wb::pEchoTime), false) / inRef);

    updateWrap();
    repaint();
}

void WtMap::paint (juce::Graphics& g)
{
    // Stereo, or Wrap at 0: exactly the front view. Otherwise the wrap view,
    // dissolving between the two when it switches.
    if (morph <= 0.001f) { paintFront (g); return; }
    if (morph >= 0.999f) { paintWrap (g); return; }
    g.beginTransparencyLayer (1.0f - morph);
    paintFront (g);
    g.endTransparencyLayer();
    g.beginTransparencyLayer (morph);
    paintWrap (g);
    g.endTransparencyLayer();
}

//==============================================================================
juce::Point<float> WtMap::wrapCentre() const { return { getWidth() * 0.5f, getHeight() * 0.5f + 10.0f }; }

float WtMap::wrapRadius (float m) const
{
    const float maxR = juce::jmin (getWidth(), getHeight()) * 0.5f - 34.0f;
    return 36.0f + (maxR - 36.0f) * std::sqrt (juce::jlimit (0.0f, maxMetres, m) / maxMetres);
}

float WtMap::wrapReach() const
{
    return (75.0f + 105.0f * proc.getParam (wb::pWrap) / 100.0f) * juce::MathConstants<float>::pi / 180.0f;
}

void WtMap::updateWrap()
{
    const bool wrapOn = proc.getOutputMode() != 0 && proc.getParam (wb::pWrap) > 0.5f;
    const float target = wrapOn ? 1.0f : 0.0f;
    morph += juce::jlimit (-0.1f, 0.1f, target - morph);
    if (morph <= 0.001f && ! wrapOn) { placedW.fill (false); return; }

    const auto c = wrapCentre();
    const float reach = wrapReach();
    const float wobble = proc.getParam (wb::pWobble);
    for (int i = 0; i < NV; ++i)
    {
        const auto& v = views[(size_t) i];
        if (v.gain < 0.01f) continue;
        const float az = v.pan * reach;
        const float r = wrapRadius (v.depthM);
        auto p = c + juce::Point<float> (std::sin (az) * r, -std::cos (az) * r);
        p.x += std::sin ((float) time * (1.1f + 0.013f * (float) (i % 37)) + sway[(size_t) i]) * (0.6f + wobble * 0.08f);
        p.y += std::cos ((float) time * (0.7f + 0.011f * (float) (i % 23)) + sway[(size_t) i]) * (0.4f + wobble * 0.04f);
        if (! placedW[(size_t) i]) { shownW[(size_t) i] = p; placedW[(size_t) i] = true; }
        shownW[(size_t) i] += (p - shownW[(size_t) i]) * 0.18f;
    }

    // murmur and swarm dust, round the army
    const float mass   = proc.getParam (wb::pMass) / 100.0f;
    const float murmur = juce::jmin (1.0f, proc.getParam (wb::pMurmur) / 100.0f + 0.6f * mass);
    const float swarm  = juce::jmin (1.4f, proc.getParam (wb::pSwarm) / 100.0f + 0.9f * mass);
    const int want = juce::jlimit (0, maxDust, (int) (110.0f * murmur + 50.0f * swarm));
    for (int k = 0; k < maxDust; ++k)
    {
        auto& d = dustW[(size_t) k];
        if (d.life <= 0.0f)
        {
            if (k >= want || ! haveView) continue;
            const int vi = rngW.nextInt (NV);
            if (views[(size_t) vi].gain < 0.01f || ! placedW[(size_t) vi]) continue;
            const auto p = shownW[(size_t) vi];
            d.x = p.x + (rngW.nextFloat() - 0.5f) * 50.0f;
            d.y = p.y + (rngW.nextFloat() - 0.5f) * 50.0f;
            d.vx = (rngW.nextFloat() - 0.5f) * 0.6f;
            d.vy = -0.1f - rngW.nextFloat() * 0.35f;
            d.life = 1.0f;
            d.seed = rngW.nextFloat();
        }
        d.x += d.vx;
        d.y += d.vy;
        d.life -= 0.006f + 0.004f * d.seed;
        if (k >= want) d.life -= 0.05f;
    }
}

void WtMap::paintWrap (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = wrapCentre();
    const float reach = wrapReach();
    const float outerR = wrapRadius (maxMetres);

    juce::Path clip;
    clip.addRoundedRectangle (b, 10.0f);
    g.saveState();
    g.reduceClipRegion (clip);

    // ground and grid
    g.setColour (wt::mapBg);
    g.fillRect (b);
    g.setColour (wt::brass.withAlpha (0.06f));
    for (float x = 0.0f; x < b.getWidth(); x += 30.0f) g.fillRect (x, 0.0f, 1.0f, b.getHeight());
    for (float y = 0.0f; y < b.getHeight(); y += 30.0f) g.fillRect (0.0f, y, b.getWidth(), 1.0f);

    // the forest all round the field
    const float forest = proc.getShown (wb::pForest) / 100.0f;
    const int trees = (int) (forest * 46.0f);
    juce::Random tr (99);
    for (int i = 0; i < 46; ++i)
    {
        const float a = tr.nextFloat() * juce::MathConstants<float>::twoPi;
        const float rr = outerR + 8.0f + tr.nextFloat() * 40.0f;
        const float x = c.x + std::sin (a) * rr * 1.25f, y = c.y - std::cos (a) * rr;
        const float s = 5.0f + tr.nextFloat() * 6.0f;
        if (i >= trees) continue;
        juce::Path t;
        t.addTriangle (x - s, y + s * 1.8f, x + s, y + s * 1.8f, x, y);
        g.setColour (wt::tree.withAlpha (0.75f));
        g.fillPath (t);
    }

    // how far the army wraps round you
    if (reach < juce::MathConstants<float>::pi - 0.01f)
    {
        juce::Path wedge;
        wedge.startNewSubPath (c);
        wedge.addCentredArc (c.x, c.y, outerR, outerR, 0.0f, -reach, reach, false);
        wedge.closeSubPath();
        g.setColour (wt::brass.withAlpha (0.05f));
        g.fillPath (wedge);
        g.setColour (wt::brass.withAlpha (0.3f));
        for (float a : { -reach, reach })
            g.drawLine (c.x, c.y, c.x + std::sin (a) * outerR, c.y - std::cos (a) * outerR, 1.0f);
    }
    else
    {
        g.setColour (wt::brass.withAlpha (0.05f));
        g.fillEllipse (c.x - outerR, c.y - outerR, outerR * 2.0f, outerR * 2.0f);
    }
    {
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, outerR + 5.0f, outerR + 5.0f, 0.0f, -reach, reach, true);
        g.setColour (wt::brass.withAlpha (0.6f));
        g.strokePath (arc, juce::PathStrokeType (2.0f));
    }

    // distance rings, all the way round
    const float ringsM[] = { 25.0f, 60.0f, 120.0f, 240.0f };
    for (float m : ringsM)
    {
        const float r = wrapRadius (m);
        juce::Path ring, dashed;
        ring.addEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        const float dashes[] = { 4.0f, 5.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, ring, dashes, 2);
        g.setColour (wt::brass.withAlpha (0.24f - m / 2000.0f));
        g.fillPath (dashed);
        g.setColour (wt::dim);
        g.setFont (wt::sans (9.0f, true));
        g.drawText (metres (m), juce::Rectangle<float> (c.x + r * 0.71f + 3.0f, c.y - r * 0.71f - 12.0f, 50.0f, 11.0f), juce::Justification::centredLeft, false);
    }

    // hillside echoes coming back from either side
    if (echoPulse > 0.01f)
    {
        const float period = juce::jmax (0.1f, proc.getParam (wb::pEchoTime) / 1000.0f);
        const float ph = (float) std::fmod (time / period, 1.0);
        const float r = outerR + 20.0f - ph * (outerR * 0.7f);
        for (float a : { -0.9f, 0.9f })
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, r, r, 0.0f, a - 0.4f, a + 0.4f, true);
            g.setColour (wt::text.withAlpha (0.35f * echoPulse * (1.0f - ph)));
            g.strokePath (arc, juce::PathStrokeType (1.5f));
        }
    }

    // reverb haze round the army
    const float reverb = proc.getShown (wb::pReverb) / 100.0f;
    if (haveView && reverb > 0.01f)
    {
        const float a = (0.05f + 0.16f * outNow) * reverb;
        const float hr = wrapRadius (proc.getShown (wb::pDistance) + proc.getShown (wb::pDepth) * 0.5f) + 60.0f;
        g.setGradientFill (juce::ColourGradient (wt::brass.withAlpha (0.0f), c.x, c.y, wt::brass.withAlpha (a), c.x + hr, c.y, true));
        g.fillEllipse (c.x - hr, c.y - hr, hr * 2.0f, hr * 2.0f);
    }

    // dust (Murmur / Swarm)
    for (auto& d : dustW)
    {
        if (d.life <= 0.0f) continue;
        const float a = d.life * (0.12f + 0.5f * outNow) * (0.6f + 0.4f * d.seed);
        g.setColour (wt::brass.withAlpha (juce::jlimit (0.0f, 1.0f, a)));
        const float s = 1.5f + d.seed * 1.5f;
        g.fillEllipse (d.x - s * 0.5f, d.y - s * 0.5f, s, s);
    }

    // the army
    if (haveView)
        for (int i = 0; i < NV; ++i)
        {
            const auto& v = views[(size_t) i];
            if (v.gain < 0.01f || ! placedW[(size_t) i]) continue;
            const auto p = shownW[(size_t) i];
            const float a = act[(size_t) i];
            const float far = juce::jlimit (0.0f, 1.0f, p.getDistanceFrom (c) / outerR);
            const float base = v.gain * (0.35f + 0.65f * a) * (1.0f - 0.35f * far);
            juce::Colour col = v.kind == 1 ? wt::steel : (v.kind == 2 ? wt::rust : (v.kind == 3 ? wt::spark : wt::voice));
            if (v.src >= 0) col = wt::recruit (v.src);   // a soldier speaking with a recruit wears its colour
            float r = v.kind == 2 ? 6.0f : (v.kind == 1 ? 3.6f : (v.kind == 3 ? 2.2f : 3.0f));
            r *= 1.0f - 0.3f * far;
            if (wt::light()) r *= 1.4f;   // the Light skin's dots are larger, like the mock-up's
            if (a > 0.08f)
            {
                const float gr = r * (2.5f + 3.5f * a);
                g.setGradientFill (juce::ColourGradient (wt::brass.withAlpha (0.45f * a * v.gain), p.x, p.y,
                                                         wt::brass.withAlpha (0.0f), p.x + gr, p.y, true));
                g.fillEllipse (p.x - gr, p.y - gr, gr * 2.0f, gr * 2.0f);
            }
            g.setColour (col.withAlpha (juce::jlimit (0.0f, 1.0f, base)));
            if (v.kind == 2) g.drawEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f, 2.0f);
            else g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
        }

    // distance, straight ahead
    {
        const float distM = proc.getShown (wb::pDistance);
        const float r = wrapRadius (distM);
        g.setColour (wt::text.withAlpha (0.45f));
        const float dash[] = { 4.0f, 4.0f };
        g.drawDashedLine (juce::Line<float> (c.x, c.y - 30.0f, c.x, c.y - r), dash, 2, 1.0f);
        g.setColour (wt::text);
        g.setFont (wt::sans (9.5f, true));
        wt::fitText (g, "DISTANCE " + metres (distM), juce::Rectangle<float> (c.x + 8.0f, c.y - (30.0f + r) * 0.5f - 6.0f, 120.0f, 12.0f),
                    juce::Justification::centredLeft);
    }

    // you, in the middle of it
    const auto l = c;
    if (grimoire::on())
    {
        const float sr = 34.0f;
        g.setColour (wt::text.withAlpha (0.18f));
        g.drawEllipse (l.x - sr, l.y - sr, sr * 2.0f, sr * 2.0f, 1.0f);
        for (int i = 0; i < 24; ++i)
        {
            const float a = (float) i / 24.0f * juce::MathConstants<float>::twoPi + (float) time * 0.06f;
            const float r1 = sr + ((i % 2) ? 4.0f : 7.0f);
            g.drawLine (l.x + sr * std::sin (a), l.y - sr * std::cos (a), l.x + r1 * std::sin (a), l.y - r1 * std::cos (a), 1.0f);
        }
        juce::Path pent;
        for (int i = 0; i <= 5; ++i)
        {
            const float a = (float) ((i * 2) % 5) / 5.0f * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi - (float) time * 0.04f;
            const float x = l.x + std::cos (a) * sr * 0.85f, y = l.y + std::sin (a) * sr * 0.85f;
            if (i == 0) pent.startNewSubPath (x, y); else pent.lineTo (x, y);
        }
        g.setColour (wt::brass.withAlpha (0.35f + 0.4f * inNow));
        g.strokePath (pent, juce::PathStrokeType (1.0f));
    }
    if (inNow > 0.02f)
    {
        const float pr = 14.0f + 22.0f * inNow;
        g.setColour (wt::brass.withAlpha (0.45f * inNow));
        g.drawEllipse (l.x - pr, l.y - pr, pr * 2.0f, pr * 2.0f, 1.2f);
    }
    juce::Path you;
    you.addTriangle (l.x - 11.0f, l.y + 8.0f, l.x + 11.0f, l.y + 8.0f, l.x, l.y - 8.0f);
    g.setColour (wt::brass);
    g.fillPath (you);
    g.setFont (wt::sans (9.5f, true));
    g.drawText ("YOU", juce::Rectangle<float> (l.x - 30.0f, l.y + 12.0f, 60.0f, 12.0f), juce::Justification::centred, false);

    // legend, wrap label and hint
    {
        const juce::Rectangle<float> leg (12.0f, 12.0f, 212.0f, 24.0f);
        g.setColour (wt::bg.withAlpha (0.82f));
        grimoire::fillBox (g, leg, 6.0f);
        g.setFont (wt::sans (10.0f));
        float x = leg.getX() + 10.0f;
        auto item = [&] (juce::Colour col, float r, bool ring, const juce::String& t)
        {
            g.setColour (col);
            if (ring) g.drawEllipse (x, leg.getCentreY() - r, r * 2.0f, r * 2.0f, 1.6f);
            else g.fillEllipse (x, leg.getCentreY() - r, r * 2.0f, r * 2.0f);
            g.setColour (wt::dim);
            wt::fitText (g, t, juce::Rectangle<float> (x + r * 2.0f + 5.0f, leg.getY(), 50.0f, leg.getHeight()), juce::Justification::centredLeft);
            x += r * 2.0f + 5.0f + juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t) + 12.0f;
        };
        item (wt::voice, 3.0f, false, "Voice");
        item (wt::steel, 3.5f, false, "Deep");
        item (wt::rust, 4.5f, true, "Giant");
        item (wt::spark, 2.2f, false, "High");

        const juce::Rectangle<float> hint (b.getRight() - 214.0f, 12.0f, 202.0f, 24.0f);
        g.setColour (wt::bg.withAlpha (0.82f));
        grimoire::fillBox (g, hint, 6.0f);
        g.setColour (wt::dim);
        wt::fitText (g, "Drag: up/down distance, sideways width", hint, juce::Justification::centred);

        const juce::Rectangle<float> wl (12.0f, b.getBottom() - 36.0f, 150.0f, 24.0f);
        g.setColour (wt::bg.withAlpha (0.82f));
        grimoire::fillBox (g, wl, 6.0f);
        g.setColour (wt::brass);
        g.setFont (wt::sans (9.5f, true));
        wt::fitText (g, "SURROUND WRAP " + juce::String (juce::roundToInt (proc.getParam (wb::pWrap))) + " %", wl, juce::Justification::centred);
    }

    g.restoreState();
    g.setColour (wt::border);
    grimoire::drawBox (g, b.reduced (0.5f), 10.0f, 1.0f);
}

void WtMap::paintFront (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto l = listener();
    const float maxR = l.y - 34.0f;

    juce::Path clip;
    clip.addRoundedRectangle (b, 10.0f);
    g.saveState();
    g.reduceClipRegion (clip);

    // Leather ground and brass grid
    g.setColour (wt::mapBg);
    g.fillRect (b);
    g.setColour (wt::brass.withAlpha (0.06f));
    for (float x = 0.0f; x < b.getWidth(); x += 30.0f) g.fillRect (x, 0.0f, 1.0f, b.getHeight());
    for (float y = 0.0f; y < b.getHeight(); y += 30.0f) g.fillRect (0.0f, y, b.getWidth(), 1.0f);

    // Tree line (Forest Density)
    const float forest = proc.getShown (wb::pForest) / 100.0f;
    const int trees = (int) (forest * 46.0f);
    juce::Random tr (99);
    for (int i = 0; i < 46; ++i)
    {
        const float x = tr.nextFloat() * b.getWidth();
        const float y = 6.0f + tr.nextFloat() * 30.0f + (std::abs (x - l.x) > 200.0f ? tr.nextFloat() * 70.0f : 0.0f);
        const float s = 5.0f + tr.nextFloat() * 6.0f;
        if (i >= trees) continue;
        juce::Path t;
        t.addTriangle (x - s, y + s * 1.8f, x + s, y + s * 1.8f, x, y);
        g.setColour (wt::tree.withAlpha (0.75f));
        g.fillPath (t);
    }

    // Distance rings
    const float ringsM[] = { 25.0f, 60.0f, 120.0f, 240.0f };
    for (float m : ringsM)
    {
        const float r = radiusFor (m);
        juce::Path arc;
        arc.addCentredArc (l.x, l.y, r, r, 0.0f, -1.45f, 1.45f, true);
        juce::Path dashed;
        const float dashes[] = { 4.0f, 5.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, arc, dashes, 2);
        g.setColour (wt::brass.withAlpha (0.24f - m / 2000.0f));
        g.fillPath (dashed);
        g.setColour (wt::dim);
        g.setFont (wt::sans (9.0f, true));
        g.drawText (metres (m), juce::Rectangle<float> (l.x + 6.0f, l.y - r - 13.0f, 50.0f, 11.0f), juce::Justification::centredLeft, false);
    }

    // Echo wave
    if (echoPulse > 0.01f)
    {
        const float period = juce::jmax (0.1f, proc.getParam (wb::pEchoTime) / 1000.0f);
        const float ph = (float) std::fmod (time / period, 1.0);
        const float r = maxR + 20.0f - ph * (maxR * 0.7f);
        juce::Path arc;
        arc.addCentredArc (l.x, l.y, r, r, 0.0f, -0.9f, 0.9f, true);
        g.setColour (wt::text.withAlpha (0.35f * echoPulse * (1.0f - ph)));
        g.strokePath (arc, juce::PathStrokeType (1.5f));
    }

    // Army bounds (front and back rank) for haze, distance line and depth bracket
    float frontY = 0.0f, backY = b.getHeight(), cxSum = 0.0f, cySum = 0.0f;
    int count = 0, nArmy = 0, nGiant = 0, nUp = 0;
    if (haveView)
    {
        for (int i = 0; i < NV; ++i)
        {
            const auto& v = views[(size_t) i];
            if (v.gain < 0.5f) continue;
            const float y = voicePos (v).y;
            frontY = juce::jmax (frontY, y);
            backY = juce::jmin (backY, y);
            cxSum += shown[(size_t) i].x;
            cySum += shown[(size_t) i].y;
            ++count;
            if (v.kind == 2) ++nGiant; else if (v.kind == 3) ++nUp; else ++nArmy;
        }
    }

    // Reverb haze over the army
    const float reverb = proc.getShown (wb::pReverb) / 100.0f;
    if (count > 0 && reverb > 0.01f)
    {
        const juce::Point<float> c (cxSum / count, cySum / count);
        const float a = (0.05f + 0.16f * outNow) * reverb;
        g.setGradientFill (juce::ColourGradient (wt::brass.withAlpha (a), c.x, c.y,
                                                 wt::brass.withAlpha (0.0f), c.x + 190.0f, c.y, true));
        g.fillEllipse (juce::Rectangle<float> (380.0f, 230.0f).withCentre (c));
    }

    // Dust (Murmur / Swarm)
    for (auto& d : dust)
    {
        if (d.life <= 0.0f) continue;
        const float a = d.life * (0.12f + 0.5f * outNow) * (0.6f + 0.4f * d.seed);
        g.setColour (wt::brass.withAlpha (juce::jlimit (0.0f, 1.0f, a)));
        const float s = 1.5f + d.seed * 1.5f;
        g.fillEllipse (d.x - s * 0.5f, d.y - s * 0.5f, s, s);
    }

    // Voices
    if (haveView)
    {
        for (int i = 0; i < NV; ++i)
        {
            const auto& v = views[(size_t) i];
            if (v.gain < 0.01f) continue;

            const auto p = shown[(size_t) i];
            const float a = act[(size_t) i];
            const float far = juce::jlimit (0.0f, 1.0f, (l.y - p.y) / maxR);
            const float base = v.gain * (0.35f + 0.65f * a) * (1.0f - 0.35f * far);

            juce::Colour c = v.kind == 1 ? wt::steel : (v.kind == 2 ? wt::rust : (v.kind == 3 ? wt::spark : wt::voice));
            if (v.src >= 0) c = wt::recruit (v.src);   // a soldier speaking with a recruit wears its colour
            float r = v.kind == 2 ? 6.0f : (v.kind == 1 ? 3.6f : (v.kind == 3 ? 2.2f : 3.0f));
            r *= 1.0f - 0.3f * far;
            if (wt::light()) r *= 1.4f;   // the Light skin's dots are larger, like the mock-up's

            if (a > 0.08f)
            {
                const float gr = r * (2.5f + 3.5f * a);
                g.setGradientFill (juce::ColourGradient (wt::brass.withAlpha (0.45f * a * v.gain), p.x, p.y,
                                                         wt::brass.withAlpha (0.0f), p.x + gr, p.y, true));
                g.fillEllipse (p.x - gr, p.y - gr, gr * 2.0f, gr * 2.0f);
            }

            g.setColour (c.withAlpha (juce::jlimit (0.0f, 1.0f, base)));
            if (v.kind == 2)
                g.drawEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f, 2.0f);
            else
                g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
        }
    }

    // Distance line and depth bracket
    if (count > 0)
    {
        const float distM = proc.getShown (wb::pDistance);
        g.setColour (wt::text.withAlpha (0.45f));
        const float dash[] = { 4.0f, 4.0f };
        g.drawDashedLine (juce::Line<float> (l.x, l.y - 14.0f, l.x, frontY + 8.0f), dash, 2, 1.0f);
        g.setColour (wt::text);
        g.setFont (wt::sans (9.5f, true));
        wt::fitText (g, "DISTANCE " + metres (distM), juce::Rectangle<float> (l.x + 8.0f, (l.y + frontY) * 0.5f - 6.0f, 120.0f, 12.0f),
                    juce::Justification::centredLeft);

        const float depthM = proc.getShown (wb::pDepth);
        g.setColour (wt::brass);
        g.fillRect (36.0f, backY, 1.0f, juce::jmax (2.0f, frontY - backY));
        g.fillRect (30.0f, backY, 13.0f, 1.0f);
        g.fillRect (30.0f, frontY, 13.0f, 1.0f);
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, 24.0f, (backY + frontY) * 0.5f));
        g.setFont (wt::sans (9.0f, true));
        wt::fitText (g, "DEPTH " + metres (depthM), juce::Rectangle<float> (24.0f - 60.0f, (backY + frontY) * 0.5f - 6.0f, 120.0f, 12.0f),
                    juce::Justification::centred);
        g.restoreState();
    }

    // Grimoire: a summoning circle drawn around the listener
    if (grimoire::on())
    {
        const float sr = 34.0f;
        g.setColour (wt::text.withAlpha (0.18f));
        g.drawEllipse (l.x - sr, l.y - sr, sr * 2.0f, sr * 2.0f, 1.0f);
        for (int i = 0; i < 24; ++i)
        {
            const float a = (float) i / 24.0f * juce::MathConstants<float>::twoPi + (float) time * 0.06f;
            const float r1 = sr + ((i % 2) ? 4.0f : 7.0f);
            g.drawLine (l.x + sr * std::sin (a), l.y - sr * std::cos (a), l.x + r1 * std::sin (a), l.y - r1 * std::cos (a), 1.0f);
        }
        juce::Path pent;
        for (int i = 0; i <= 5; ++i)
        {
            const float a = (float) ((i * 2) % 5) / 5.0f * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi - (float) time * 0.04f;
            const float x = l.x + std::cos (a) * sr * 0.85f, y = l.y + std::sin (a) * sr * 0.85f;
            if (i == 0) pent.startNewSubPath (x, y); else pent.lineTo (x, y);
        }
        g.setColour (wt::brass.withAlpha (0.35f + 0.4f * inNow));
        g.strokePath (pent, juce::PathStrokeType (1.0f));
    }

    // Listener (YOU), pulsing with the input
    if (inNow > 0.02f)
    {
        const float pr = 14.0f + 22.0f * inNow;
        g.setColour (wt::brass.withAlpha (0.45f * inNow));
        g.drawEllipse (l.x - pr, l.y - pr + 6.0f, pr * 2.0f, pr * 2.0f, 1.2f);
    }
    juce::Path you;
    you.addTriangle (l.x - 11.0f, l.y + 8.0f, l.x + 11.0f, l.y + 8.0f, l.x, l.y - 8.0f);
    g.setColour (wt::brass);
    g.fillPath (you);
    g.setFont (wt::sans (9.5f, true));
    g.drawText ("YOU", juce::Rectangle<float> (l.x - 30.0f, l.y + 12.0f, 60.0f, 12.0f), juce::Justification::centred, false);

    // Legend and hint
    {
        const juce::Rectangle<float> leg (12.0f, 12.0f, 212.0f, 24.0f);
        g.setColour (wt::bg.withAlpha (0.82f));
        grimoire::fillBox (g, leg, 6.0f);
        g.setFont (wt::sans (10.0f));
        float x = leg.getX() + 10.0f;
        auto item = [&] (juce::Colour c, float r, bool ring, const juce::String& t)
        {
            g.setColour (c);
            if (ring) g.drawEllipse (x, leg.getCentreY() - r, r * 2.0f, r * 2.0f, 1.6f);
            else g.fillEllipse (x, leg.getCentreY() - r, r * 2.0f, r * 2.0f);
            g.setColour (wt::dim);
            wt::fitText (g, t, juce::Rectangle<float> (x + r * 2.0f + 5.0f, leg.getY(), 50.0f, leg.getHeight()), juce::Justification::centredLeft);
            x += r * 2.0f + 5.0f + juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t) + 12.0f;
        };
        item (wt::voice, 3.0f, false, "Voice");
        item (wt::steel, 3.5f, false, "Deep");
        item (wt::rust, 4.5f, true, "Giant");
        item (wt::spark, 2.2f, false, "High");

        const juce::Rectangle<float> hint (b.getRight() - 214.0f, 12.0f, 202.0f, 24.0f);
        g.setColour (wt::bg.withAlpha (0.82f));
        grimoire::fillBox (g, hint, 6.0f);
        g.setColour (wt::dim);
        wt::fitText (g, "Drag: up/down distance, sideways width", hint, juce::Justification::centred);
    }

    g.restoreState();
    g.setColour (wt::border);
    grimoire::drawBox (g, b.reduced (0.5f), 10.0f, 1.0f);
}

void WtMap::mouseDown (const juce::MouseEvent& e)
{
    dragStart = e.getPosition();
    dragDist  = proc.getParam (wb::pDistance);
    dragWidth = proc.getParam (wb::pWidth);
    dragging  = true;
    for (auto* id : { "distance", "width" })
        if (auto* p = proc.apvts.getParameter (id)) p->beginChangeGesture();
}

void WtMap::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float dy = (float) (dragStart.y - e.y);
    const float dx = (float) (e.x - dragStart.x);

    if (auto* p = proc.apvts.getParameter ("distance"))
        p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (0.0f, 200.0f, dragDist + dy * 0.6f)));
    if (auto* p = proc.apvts.getParameter ("width"))
        p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (0.0f, 100.0f, dragWidth + dx * 0.3f)));
}

void WtMap::mouseUp (const juce::MouseEvent&)
{
    if (! dragging) return;
    dragging = false;
    for (auto* id : { "distance", "width" })
        if (auto* p = proc.apvts.getParameter (id)) p->endChangeGesture();
}

void WtMap::mouseDoubleClick (const juce::MouseEvent&)
{
    for (auto* id : { "distance", "width" })
        if (auto* p = proc.apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->getDefaultValue());
            p->endChangeGesture();
        }
}

//==============================================================================
WarbandAudioProcessorEditor::WarbandAudioProcessorEditor (WarbandAudioProcessor& p)
    : proc (p), map (p), presetBar (p)
{
    licenseButton.onClick = [this]
    {
        sk::lic::showDialog (*this, "Warband", [this] (const juce::String& k) { return proc.activateLicense (k); },
                             [this] { licenseButton.setVisible (false); });
    };
    licenseButton.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    proc.recheckLicense();
    addChildComponent (licenseButton);
    licenseButton.setVisible (! proc.licensed.load());
    undoButton.onClick = [this] { stepUndo (true); };
    redoButton.onClick = [this] { stepUndo (false); };
    undoButton.setTooltip ("Undo (Ctrl/Cmd + Z)");
    redoButton.setTooltip ("Redo (Ctrl/Cmd + Shift + Z)");
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);
    setWantsKeyboardFocus (true);
    addMouseListener (this, true);   // to know when you touched something (for Undo)
    wt::applyStyle();
    lnf.refresh();
    setLookAndFeel (&lnf);
    addAndMakeVisible (styleSwitch);

    addAndMakeVisible (map);
    addAndMakeVisible (outMeter);
    addAndMakeVisible (presetBar);
    helpButton.accent = [] { return wt::brass; };
    helpButton.ink    = [] { return wt::text; };
    helpButton.edge   = [] { return wt::line; };
    helpButton.fill   = [] { return wt::panel; };
    addAndMakeVisible (helpButton);
    addAndMakeVisible (bypassButton);

    bypassButton.setClickingTogglesState (true);
    bypassAtt = std::make_unique<juce::ButtonParameterAttachment> (*proc.apvts.getParameter ("bypass"), bypassButton, nullptr);

    // Tabs follow the signal flow; the page numbers below keep their build order
    // (0 ARMY, 1 VOICES, 2 SPACE, 3 OUTPUT, 4 TONE, 5 MIX): tab i shows page kTabPage[i].
    const char* tabNames[6] = { "ARMY", "VOICES", "MIX", "SPACE", "TONE", "OUTPUT" };
    for (int i = 0; i < 6; ++i)
    {
        tabs[(size_t) i] = std::make_unique<WtTextButton> (tabNames[i], true);
        tabs[(size_t) i]->onClick = [this, i] { showTab (i); };
        addAndMakeVisible (*tabs[(size_t) i]);
        addChildComponent (pages[(size_t) i]);
    }

    auto row = [this] (int page, int paramIndex, const juce::String& label, int y) -> WtRow*
    {
        auto r = std::make_unique<WtRow> (proc.apvts, paramIndex, label);
        r->setBounds (0, y, panelRect.getWidth(), 22);
        pages[(size_t) page].addAndMakeVisible (*r);
        auto* raw = r.get();
        rows.push_back (std::move (r));
        return raw;
    };

    // S and M for a layer, between a row's slider and its value (the same parameters as on the MIX tab)
    auto layerButtons = [this] (int page, WtRow* r, int layer)
    {
        constexpr int bw = 18, gap = 3;
        r->setReserve (2 * bw + gap + 6);
        const int right = panelRect.getWidth() - WtRow::valueWidth() - 2;
        const int y = r->getY() + (r->getHeight() - bw) / 2;
        auto s = std::make_unique<WtMiniToggle> (proc.apvts, wb::layerParam (layer, wb::lySolo), "S", false);
        auto m = std::make_unique<WtMiniToggle> (proc.apvts, wb::layerParam (layer, wb::lyMute), "M", true);
        s->setBounds (right - 2 * bw - gap, y, bw, bw);
        m->setBounds (right - bw, y, bw, bw);
        pages[(size_t) page].addAndMakeVisible (*s);
        pages[(size_t) page].addAndMakeVisible (*m);
        miniToggles.push_back (std::move (s));
        miniToggles.push_back (std::move (m));
    };

    // ARMY
    auto& army = pages[0];
    army.addHeading ("THE HOST", 0);
    layerButtons (0, row (0, wb::pSize, "Army Size", 22), 0);
    row (0, wb::pMass, "Mass", 48);
    row (0, wb::pDistance, "Distance", 74);
    row (0, wb::pDepth, "Depth of Ranks", 100);
    row (0, wb::pWidth, "Width", 126);
    row (0, wb::pBands, "Bands", 152);
    bandSpreadRow = row (0, wb::pBandSpread, "Band Spread", 178);
    army.addHeading ("TIMING", 208);
    timingRow = row (0, wb::pTiming, "Timing Spread", 230);
    shapeGrid = std::make_unique<WtShapeGrid> (proc.apvts);
    shapeGrid->setBounds (0, 256, panelRect.getWidth(), 50);
    army.addAndMakeVisible (*shapeGrid);
    chantToggle = std::make_unique<WtToggleRow> (proc.apvts, wb::kParams[wb::pChant].id, "Chant Timing");
    chantToggle->setBounds (0, 312, panelRect.getWidth(), 22);
    army.addAndMakeVisible (*chantToggle);
    lockRow   = row (0, wb::pChantLock, "Chant Lock", 338);
    groupsRow = row (0, wb::pChantGroups, "Chant Groups", 364);

    // VOICES (a page is 396 px tall)
    auto toggle = [this] (int page, const char* id, const juce::String& label, int y)
    {
        auto t = std::make_unique<WtToggleRow> (proc.apvts, id, label);
        t->setBounds (0, y, panelRect.getWidth(), 22);
        pages[(size_t) page].addAndMakeVisible (*t);
        extraToggles.push_back (std::move (t));
    };
    pages[1].addHeading ("PERSONALITY", 0);
    row (1, wb::pPitch, "Pitch Spread", 20);
    row (1, wb::pTone, "Tone Variation", 42);
    row (1, wb::pWobble, "Wobble", 64);
    row (1, wb::pVoiceSize, "Voice Size", 86);
    row (1, wb::pGrit, "Grit", 108);
    toggle (1, "clean", "Clean Voices (clear hits)", 130);
    pages[1].addHeading ("LAYERS", 156);
    layerButtons (1, row (1, wb::pDeep, "Deep Voices", 176), 1);
    layerButtons (1, row (1, wb::pGiants, "Giants", 198), 2);
    layerButtons (1, row (1, wb::pOctUp, "Octave Up", 220), 3);
    pages[1].addHeading ("SWARM", 246);
    row (1, wb::pSwarm, "Swarm", 266);
    row (1, wb::pSwarmDepth, "Swarm Depth", 288);
    pages[1].addHeading ("BABBLE (DIFFERENT WORDS)", 314);
    babbleToggle = std::make_unique<WtToggleRow> (proc.apvts, "babble", "Babble");
    babbleToggle->setBounds (0, 334, panelRect.getWidth(), 22);
    pages[1].addAndMakeVisible (*babbleToggle);
    row (1, wb::pBabbleAmt, "Babble Amount", 356);

    // SPACE
    pages[2].addHeading ("PLACE", 0);
    spaceButton.setBounds (0, 22, panelRect.getWidth(), 26);
    spaceButton.onClick = [this]
    {
        juce::PopupMenu m;
        for (int i = 0; i < wb::kNumSpaces; ++i) m.addItem (i + 1, wb::kSpaces[i].name);
        juce::Component::SafePointer<WarbandAudioProcessorEditor> self (this);
        m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&spaceButton), [self] (int r) { if (self != nullptr && r > 0) self->proc.applySpace (r - 1); });
    };
    pages[2].addAndMakeVisible (spaceButton);
    pages[2].addHeading ("OUTDOOR SPACE", 56);
    row (2, wb::pReverb, "Reverb", 78);
    row (2, wb::pDecay, "Decay", 102);
    row (2, wb::pForest, "Forest Density", 126);
    row (2, wb::pAir, "Air Damping", 150);
    pages[2].addHeading ("HILLSIDE ECHO", 176);
    row (2, wb::pEcho, "Echo", 198);
    row (2, wb::pEchoTime, "Echo Time", 222);
    row (2, wb::pEchoFb, "Echo Feedback", 246);
    toggle (2, "cleanEcho", "Clean Echo (clear bounces)", 270);
    pages[2].addHeading ("CROWD BED", 296);
    row (2, wb::pMurmur, "Murmur", 318);
    row (2, wb::pMurmurLen, "Murmur Spread", 342);
    row (2, wb::pSmear, "Smear", 366);

    // OUTPUT
    pages[3].addHeading ("CROWD SQUASH", 0);
    row (3, wb::pSquash, "Crowd Squash", 22);
    row (3, wb::pMakeup, "Squash Makeup", 48);
    pages[3].addHeading ("OUTPUT", 82);
    row (3, wb::pLevel, "Army Level", 104);
    row (3, wb::pDry, "Dry (your sound)", 130);
    row (3, wb::pCeiling, "Ceiling", 156);
    pages[3].addHeading ("PERSONALITIES", 190);
    rerollButton.setBounds (0, 214, panelRect.getWidth(), 30);
    rerollButton.setTooltip ("Draws a new set of voice personalities (pitch, position, timing, tone) from a new random seed.");
    rerollButton.onClick = [this] { proc.reroll(); };
    pages[3].addAndMakeVisible (rerollButton);

    // how you listen and render: surround, binaural, repeatable renders
    pages[3].addHeading ("LISTENING & RENDERING", 260);
    headphonesToggle = std::make_unique<WtToggleRow> (proc.apvts, "headphones", "Headphones (Binaural)");
    headphonesToggle->setBounds (0, 282, panelRect.getWidth(), 22);
    pages[3].addAndMakeVisible (*headphonesToggle);
    lfeRow  = row (3, wb::pLfe, "LFE Send", 308);
    wrapRow = row (3, wb::pWrap, "Surround Wrap", 334);
    lockToggle = std::make_unique<WtToggleRow> (proc.apvts, "lock", "Lock Randomness (repeatable)");
    lockToggle->setBounds (0, 360, panelRect.getWidth(), 22);
    pages[3].addAndMakeVisible (*lockToggle);

    // TONE: the EQs, Tame and Voice Scatter (not part of the presets), Velvet Spread, and the output check
    pages[4].addHeading ("KEEP THE MIDS UP FRONT", 0);
    row (4, wb::pTame, "Tame", 22);
    pages[4].addHeading ("PRE EQ (WHAT THE ARMY HEARS)", 50);
    row (4, wb::pPreLow, "Low", 72);
    row (4, wb::pPreMid, "Mid", 96);
    row (4, wb::pPreHigh, "High", 120);
    pages[4].addHeading ("POST EQ (THE ARMY)", 146);
    row (4, wb::pPostLow, "Low", 168);
    row (4, wb::pPostMid, "Mid", 192);
    row (4, wb::pPostHigh, "High", 216);
    pages[4].addHeading ("PHASING", 242);
    row (4, wb::pScatter, "Voice Scatter", 264);
    toggle (4, "velvet", "Velvet Spread (less phasey unison)", 288);
    pages[4].addHeading ("OUTPUT CHECK", 314);
    meters.setBounds (0, 334, panelRect.getWidth(), 62);
    pages[4].addAndMakeVisible (meters);

    // MIX: a card per layer (a picture of its tone, solo, mute, level, low, high) and one for Duck
    {
        auto& mix = pages[5];
        const int w = panelRect.getWidth();
        for (int l = 0; l < wb::kNumLayers; ++l)
        {
            auto c = std::make_unique<WtMixCard> (proc, l);
            c->setBounds (0, l * 80, w, 78);
            mix.addAndMakeVisible (*c);
            mixCards.push_back (std::move (c));
        }
        auto d = std::make_unique<WtMixCard> (proc, -1);
        d->setBounds (0, wb::kNumLayers * 80, w, 62);
        mix.addAndMakeVisible (*d);
        mixCards.push_back (std::move (d));
    }

    // the footer: Dry and Army Level, always at hand
    footDry  = std::make_unique<WtRow> (proc.apvts, wb::pDry, "DRY");
    footArmy = std::make_unique<WtRow> (proc.apvts, wb::pLevel, "ARMY");
    footDry->setLabelWidth (34);
    footArmy->setLabelWidth (40);
    footDry->setBounds (20, footY + 10, 190, 22);
    footArmy->setBounds (222, footY + 10, 200, 22);
    addAndMakeVisible (*footDry);
    addAndMakeVisible (*footArmy);

    // 2.0: the muster roll band under the map: the recruits and ENLIST, Recruits and Loop, then Rally and Charge
    addAndMakeVisible (muster);
    recruitsRow = std::make_unique<WtRow> (proc.apvts, wb::pRecruits, "Recruits");
    loopToggle  = std::make_unique<WtToggleRow> (proc.apvts, "recruitLoop", "Loop (talk on their own)");
    rallyRow    = std::make_unique<WtRow> (proc.apvts, wb::pRally, "Rally");
    chargeRow   = std::make_unique<WtRow> (proc.apvts, wb::pCharge, "Charge");
    recruitsRow->setLabelWidth (58);
    rallyRow->setLabelWidth (48);
    chargeRow->setLabelWidth (48);
    for (auto* c : std::initializer_list<juce::Component*> { recruitsRow.get(), loopToggle.get(), rallyRow.get(), chargeRow.get() }) addAndMakeVisible (*c);
    {
        juce::Component::SafePointer<WarbandAudioProcessorEditor> self (this);
        proc.onRecruitsChanged = [self]
        {
            juce::MessageManager::callAsync ([self] { if (self != nullptr) { self->muster.refresh(); self->repaint (musterRect.expanded (4)); } });
        };
    }

    presetBar.onSelect = [this] (int i)
    {
        proc.applyPreset (i, true);
        presetBar.setState (i, false);
        // these stay as they are when a preset changes, so say so
        juce::StringArray kept;
        if (proc.getParam (wb::pCharge) > 0.5f) kept.add ("Charge " + juce::String (juce::roundToInt (proc.getParam (wb::pCharge))) + " %");
        if (proc.getParam (wb::pRally) > 0.5f) kept.add ("Rally " + juce::String (juce::roundToInt (proc.getParam (wb::pRally))) + " %");
        if (! kept.isEmpty()) proc.say (kept.joinIntoString (" and ") + (kept.size() > 1 ? " stay on with every preset" : " stays on with every preset"));
    };
    presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());

    showTab (0);
    setSize (kW, kH);
    sk::motion::decorateSliders (*this);   // shift = fine control (SkMotion.h)
    startTimerHz (10);
}

WarbandAudioProcessorEditor::~WarbandAudioProcessorEditor()
{
    proc.onRecruitsChanged = nullptr;
    stopTimer();
    setLookAndFeel (nullptr);
}

void WarbandAudioProcessorEditor::showTab (int index)
{
    static constexpr int kTabPage[6] = { 0, 1, 5, 2, 4, 3 };
    currentTab = kTabPage[index];   // the page number (4 = TONE)
    for (int i = 0; i < 6; ++i)
    {
        tabs[(size_t) i]->setToggleState (i == index, juce::dontSendNotification);
        pages[(size_t) kTabPage[i]].setVisible (i == index);
    }
}

void WarbandAudioProcessorEditor::timerCallback()
{
    trackUndo();
    if (currentTab == 4) meters.refresh();
    presetBar.setState (proc.getPresetIndex(), proc.presetIsEdited());
    if (shapeGrid != nullptr) shapeGrid->repaint();
    // Show how Chant Timing and the other timing controls depend on each other
    const bool chant = proc.getParam (wb::pChant) > 0.5f;
    if (timingRow != nullptr) timingRow->setLabel (chant ? "Group Spacing" : "Timing Spread");
    if (shapeGrid != nullptr) shapeGrid->setNote (chant ? "Chant Timing sets the order (groups)" : juce::String());
    if (lockRow != nullptr)   lockRow->setDimmed (! chant, "needs Chant");
    if (groupsRow != nullptr) groupsRow->setDimmed (! chant, "needs Chant");
    if (bandSpreadRow != nullptr) bandSpreadRow->setDimmed (proc.getParam (wb::pBands) < 1.5f, "2+ bands");

    const bool roll = proc.recruitCount() > 0;
    if (recruitsRow != nullptr) recruitsRow->setDimmed (! roll, "no recruits");
    if (loopToggle != nullptr) loopToggle->setAlpha (roll ? 1.0f : grimoire::dimmed (0.4f));

    const int mode = proc.getOutputMode();
    if (lfeRow != nullptr)  lfeRow->setDimmed (mode < 2, "5.1 / 7.1 only");
    if (wrapRow != nullptr) wrapRow->setDimmed (mode == 0, "surround / binaural");
    if (headphonesToggle != nullptr)
    {
        headphonesToggle->setAlpha (mode >= 2 ? grimoire::dimmed (0.4f) : 1.0f);
        headphonesToggle->setInterceptsMouseClicks (mode < 2, mode < 2);
    }
    repaint (badgeArea());

    repaint (0, footY - 6, kW, kH - footY + 6);
}

void WarbandAudioProcessorEditor::resized()
{
    map.setBounds (mapRect);
    presetBar.setBounds (kW - 20 - 270, 18, 270, 30);
    styleSwitch.setBounds (430, footY + 9, 140, 24);
    helpButton.setBounds (kW - 20 - 270 - 4 - 26, 20, 26, 26);
    bypassButton.setBounds (helpButton.getX() - 6 - 66, 18, 66, 30);
    redoButton.setBounds (bypassButton.getX() - 8 - 30, 18, 30, 30);
    undoButton.setBounds (redoButton.getX() - 4 - 30, 18, 30, 30);
    licenseButton.setBounds (20, kH - 33, 200, 22);
    muster.setBounds (musterRect.getX() + 12, musterRect.getY() + 6, 400, musterRect.getHeight() - 8);
    recruitsRow->setBounds (musterRect.getX() + 428, musterRect.getY() + 12, 206, 22);
    loopToggle->setBounds  (musterRect.getX() + 428, musterRect.getY() + 40, 206, 22);
    rallyRow->setBounds    (musterRect.getX() + 660, musterRect.getY() + 12, 190, 22);
    chargeRow->setBounds   (musterRect.getX() + 660, musterRect.getY() + 40, 190, 22);
    outMeter.setBounds (kW - 20 - 200, kH - 33, 200, 22);

    const int tabW = panelRect.getWidth() / 6;
    for (int i = 0; i < 6; ++i)
        tabs[(size_t) i]->setBounds (panelRect.getX() + i * tabW, panelRect.getY(), tabW, 26);

    for (auto& page : pages)
        page.setBounds (panelRect.getX(), panelRect.getY() + 36, panelRect.getWidth(), panelRect.getHeight() - 36);
}

juce::Rectangle<int> WarbandAudioProcessorEditor::badgeArea() const { return { 350, 20, 78, 24 }; }

//==============================================================================
// Undo / Redo: parameter snapshots, taken when a gesture in the editor ends
// (host automation folds in silently and is never undone).
std::vector<float> WarbandAudioProcessorEditor::snapshot() const
{
    std::vector<float> v ((size_t) wb::kNumAllParams);
    for (int i = 0; i < wb::kNumAllParams; ++i) v[(size_t) i] = proc.getParam (i);
    return v;
}

// 2.3.0: a step is only what was moved from the window (its gestures, a preset, a space), so host automation neither makes
// steps nor is taken back with one.
void WarbandAudioProcessorEditor::trackUndo()
{
    auto cur = snapshot();
    auto& snap = proc.undoSnap;
    if (snap.size() != cur.size()) snap = cur;
    if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return;
    if (juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0) return;   // a value being typed
    WarbandAudioProcessor::UndoStep step;
    for (size_t i = 0; i < cur.size(); ++i)
        if (proc.touched[i].load() && cur[i] != snap[i]) { step.params.push_back ({ (int) i, snap[i] }); proc.touched[i].store (false); }
    if (! step.params.empty()) proc.pushUndo (std::move (step));
    if (cur == snap) { if (++quietTicks > 5) for (auto& t : proc.touched) t.store (false); }   // a gesture that changed nothing
    else quietTicks = 0;
    snap = cur;
    undoButton.setEnabled (! proc.undoStack.empty());
    redoButton.setEnabled (! proc.redoStack.empty());
}

void WarbandAudioProcessorEditor::stepUndo (bool back)
{
    trackUndo();                                                      // what was just moved is a step of its own
    auto& from = back ? proc.undoStack : proc.redoStack;
    auto& to = back ? proc.redoStack : proc.undoStack;
    if (from.empty()) return;
    const auto step = from.back();
    from.pop_back();
    WarbandAudioProcessor::UndoStep reverse;
    for (const auto& kv : step.params) reverse.params.push_back ({ kv.first, proc.getParam (kv.first) });
    if (step.roll != nullptr) reverse.roll = proc.rollNow();
    to.push_back (std::move (reverse));
    for (const auto& kv : step.params)
        if (auto* p = proc.apvts.getParameter (wb::paramInfo (kv.first).id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (kv.second));
            p->endChangeGesture();
            proc.touched[(size_t) kv.first].store (false);
        }
    if (step.roll != nullptr) proc.setRoll (*step.roll);
    proc.undoSnap = snapshot();
    undoButton.setEnabled (! proc.undoStack.empty());
    redoButton.setEnabled (! proc.redoStack.empty());
}

bool WarbandAudioProcessorEditor::keyPressed (const juce::KeyPress& k)
{
    const auto m = k.getModifiers();
    if (m.isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z')) { stepUndo (! m.isShiftDown()); return true; }
    if (m.isCommandDown() && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y')) { stepUndo (false); return true; }
    return false;
}

//==============================================================================
WarbandScaledEditor::WarbandScaledEditor (WarbandAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), content (p)
{
    const float sc = juce::jlimit (0.7f, 2.5f, p.uiScale);
    content.setBounds (0, 0, kW, kH);
    addAndMakeVisible (content);
    setResizable (true, true);
    setResizeLimits ((int) (kW * 0.7f), (int) (kH * 0.7f), (int) (kW * 2.5f), (int) (kH * 2.5f));
    if (auto* cons = getConstrainer()) cons->setFixedAspectRatio ((double) kW / (double) kH);
    setSize (juce::roundToInt (kW * sc), juce::roundToInt (kH * sc));
    ready = true;
}

void WarbandScaledEditor::resized()
{
    const float sc = (float) getWidth() / (float) kW;
    content.setTransform (juce::AffineTransform::scale (sc));
    if (ready) proc.uiScale = sc;
}

void WarbandAudioProcessorEditor::styleChanged()
{
    wt::applyStyle();
    lnf.refresh();
    repaint();
    for (auto* c : getChildren())
        c->repaint();
    for (auto& p : pages)
        for (auto* c : p.getChildren())
            c->repaint();
}

// 2.5.3: a little "v2!" war banner planted at the end of the title: a gold spear pole and a swallow-tailed ember cloth.
static void paintV2Banner (juce::Graphics& g, juce::Point<float> c)
{
    const juce::Graphics::ScopedSaveState save (g);
    constexpr float u = 0.5f;                       // drawing units to window pixels
    g.addTransform (juce::AffineTransform::scale (u).followedBy (juce::AffineTransform::rotation (-0.105f)).translated (c.x, c.y));

    juce::Path cloth;
    cloth.startNewSubPath (-22.0f, -20.0f);
    for (auto p : { juce::Point<float> (-8.0f, -22.0f), { 8.0f, -17.0f }, { 30.0f, -19.0f }, { 21.0f, -5.0f },
                    { 31.0f, 9.0f }, { 9.0f, 11.0f }, { -7.0f, 6.0f }, { -22.0f, 8.0f } })
        cloth.lineTo (p);
    cloth.closeSubPath();

    g.setColour (juce::Colours::black.withAlpha (wt::light() ? 0.22f : 0.5f));
    g.fillPath (cloth, juce::AffineTransform::translation (1.4f, 2.4f));
    g.setColour (wt::brass);
    g.fillPath (cloth);
    const juce::Colour gold (wt::light() ? 0xffb8903f : 0xffe2bc6a), cream (0xfffff1d6);
    g.setColour (gold);
    g.strokePath (cloth, juce::PathStrokeType (1.8f));
    g.fillRect (juce::Rectangle<float> (-24.5f, -26.0f, 3.0f, 52.0f));
    juce::Path tip;
    tip.addQuadrilateral (-23.0f, -35.0f, -19.0f, -27.0f, -23.0f, -23.0f, -27.0f, -27.0f);
    g.fillPath (tip);
    g.setColour (cream);
    g.setFont (grimoire::display (24.0f).boldened());
    g.drawText ("v2!", juce::Rectangle<float> (-20.0f, -19.0f, 42.0f, 24.0f), juce::Justification::centred, false);
}

void WarbandAudioProcessorEditor::paint (juce::Graphics& g)
{
    if (grimoire::on())
    {
        grimoire::background (g, getLocalBounds().toFloat());
        grimoire::title (g, "War", "band", juce::Rectangle<float> (20.0f, 12.0f, 200.0f, 40.0f), 32.0f);
        paintV2Banner (g, { 154.0f, 19.0f });
        g.setColour (wt::dim);
        g.setFont (grimoire::italic (16.0f));
       #ifdef SK_GRIMOIRE_STAND
        wt::fitText (g, "one voice, summoned into an army", 154, 22, 194, 24, juce::Justification::centredLeft);   // stops short of the layout badge
       #else
        wt::fitText (g, "one voice, summoned into an army", 158, 22, 260, 24, juce::Justification::centredLeft);
       #endif
    }
    else
    {
        g.fillAll (wt::bg);
        grimoire::backdropWash (g, getLocalBounds().toFloat());   // (Slate: the accent deepens toward the foot)
        g.setColour (wt::brass);
        g.setFont (wt::title (24.0f).withExtraKerningFactor (0.18f).withHorizontalScale (0.92f));
        wt::fitText (g, "WARBAND", 20, 14, 200, 36, juce::Justification::centredLeft);
        g.setColour (wt::dim);
        g.setFont (wt::sans (10.0f).withExtraKerningFactor (0.22f).withHorizontalScale (0.92f));
        wt::fitText (g, "ARMY VOICE MULTIPLIER", 178, 27, 220, 16, juce::Justification::centredLeft);
    }

    // output format badge (and a padlock while Lock Randomness is on)
    {
        static const char* names[4] = { "STEREO", "BINAURAL", "5.1", "7.1" };
        const auto badge = badgeArea().toFloat().reduced (2.0f);
        g.setColour (wt::brass.withAlpha (0.15f));
        grimoire::fillBox (g, badge, 3.0f);
        g.setColour (wt::brass);
        grimoire::drawBox (g, badge.reduced (0.5f), 3.0f, 1.0f);
        const bool locked = proc.getParam (wb::pLock) > 0.5f;
        g.setFont (wt::sans (9.5f, true));
        wt::fitText (g, names[juce::jlimit (0, 3, proc.getOutputMode())], badge.withTrimmedRight (locked ? 14.0f : 0.0f),
                    juce::Justification::centred);
        if (locked)
        {
            const float lx = badge.getRight() - 14.0f, ly = badge.getY() + 3.0f;
            juce::Path shackle;
            shackle.addCentredArc (lx + 4.0f, ly + 5.0f, 3.0f, 3.5f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
            g.strokePath (shackle, juce::PathStrokeType (1.3f));
            grimoire::fillBox (g, lx, ly + 5.0f, 8.0f, 7.0f, 1.0f);
        }
    }

    g.setColour (wt::border);
    g.fillRect (panelRect.getX(), panelRect.getY() + 27, panelRect.getWidth(), 1);

    // 2.0: the muster roll band
    {
        const auto b = musterRect.toFloat().reduced (0.5f);
        g.setColour (wt::light() ? wt::panel.withAlpha (0.55f) : wt::panel.withAlpha (0.7f));
        grimoire::fillBox (g, b, 8.0f);
        g.setColour (wt::light() ? wt::edge : wt::line);
        grimoire::drawBox (g, b, 8.0f, 1.0f);
        g.fillRect (musterRect.getX() + 646, musterRect.getY() + 12, 1, musterRect.getHeight() - 24);
    }

    // Footer
    g.setColour (wt::border);
    g.fillRect (20, footY, kW - 40, 1);
    g.setFont (wt::sans (11.0f));
    const int army  = juce::jmin ((int) std::lround (proc.getParam (wb::pSize)), 128);
    const int giant = (int) std::ceil (proc.getParam (wb::pGiants) / 100.0f * 24.0f);
    const int up    = (int) std::ceil (proc.getParam (wb::pOctUp) / 100.0f * 24.0f);
    juce::String voices (army);
    if (proc.getParam (wb::pRally) > 0.5f) voices = juce::String (juce::jmin (army, proc.liveVoices())) + " of " + juce::String (army);   // Rally: how many are answering now
    if (giant > 0) voices << " + " << giant << " giants";
    if (up > 0)    voices << " + " << up << " high";
    const int vw = (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), voices) + 1;
    g.setColour (wt::brass);
    wt::fitText (g, voices, kW - 20 - vw, footY + 10, vw, 22, juce::Justification::centredRight);
    g.setColour (wt::dim);
    wt::fitText (g, "VOICES", kW - 20 - vw - 66, footY + 10, 60, 22, juce::Justification::centredRight);

    // the wide Hand's frame: gilt corners round the window and the map
    if (wt::light())
    {
        // a double rule round the window and a fine edge on the map, instead of the gilt corners
        g.setColour (wt::dim);
        g.drawRect (juce::Rectangle<float> (5.0f, 5.0f, (float) kW - 10.0f, (float) kH - 10.0f), 1.6f);
        g.setColour (wt::dim.withAlpha (0.55f));
        g.drawRect (juce::Rectangle<float> (9.0f, 9.0f, (float) kW - 18.0f, (float) kH - 18.0f), 0.8f);
        g.setColour (wt::edge);
        grimoire::drawBox (g, mapRect.toFloat().reduced (0.5f), 10.0f, 1.0f);
    }
    else
    {
    wt::corners (g, juce::Rectangle<float> (7.0f, 7.0f, (float) kW - 14.0f, (float) kH - 14.0f), wt::brass.withAlpha (0.55f), 16.0f);
    wt::corners (g, mapRect.toFloat().expanded (5.0f), wt::brass.withAlpha (0.4f), 12.0f);
    }

    grimoire::credit (g, juce::Rectangle<float> (20.0f, (float) kH - 30.0f, (float) kW - 40.0f, 18.0f), wt::dim.withAlpha (0.8f),
                      juce::Justification::centred);
}

//==============================================================================
// 2.0: recordings dropped anywhere on the window join the muster roll. 2.3.0: a drop on a shield goes to that shield, and a
// file that can't be read is named instead of being ignored.
bool WarbandAudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray& files) { return ! files.isEmpty(); }

void WarbandAudioProcessorEditor::filesDropped (const juce::StringArray& files, int x, int y)
{
    muster.setDropping (false);
    proc.addRecruits (files, dropShield (x, y));
}
