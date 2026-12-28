#include "HailstoneEditor.h"
#include <algorithm>
#include <cmath>

using namespace hail;

namespace
{
    const juce::Colour kIce (0xff9fd3e6), kWarm (0xffe8b46a);

    void hailPalette()
    {
        // accent, text, dim, ground: hail in a dark sky
        skc::grimoireAccent() = { juce::Colour (0xff86c6de), juce::Colour (0xffe9f1f4), juce::Colour (0xff93a7b0), juce::Colour (0xff0a0e12) };
    }

    using ParamGet = std::function<float (int)>;

    juce::Colour surfaceColour (int s)
    {
        static const juce::uint32 c[6] = { 0xff5b6670, 0xff7c756c, 0xff7f93a6, 0xff8d6844, 0xff8fbfd4, 0xff5a4632 };
        return juce::Colour (c[juce::jlimit (0, 5, s)]);
    }

    // ---- pictures for the cards
    void line (juce::Graphics& g, const juce::Path& p, juce::Colour c, float w = 2.0f) { g.setColour (c); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }

    // a word over the columns, on its own dark ground so that it reads on a tall one too
    void tag (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t) { g.setColour (juce::Colour (0xff0a0e12).withAlpha (0.8f)); g.fillRoundedRectangle (r, 2.5f); g.setColour (juce::Colour (0xffd5e0e4)); g.drawText (t, r, juce::Justification::centred, false); }

    // the card pictures sit on a dark ground in both skins, so their colours do not follow the skin
    const juce::Colour kPale (0xffe9f1f4), kGrey (0xff8b969d);

    void artTime (juce::Graphics& g, juce::Rectangle<float> r, const ParamGet& pv)
    {
        const float tight = pv (pTighten) * 0.01f; r = r.reduced (10.0f, 6.0f);
        for (int i = 0; i < 9; ++i)
        {
            const float even = 0.05f + 0.045f * (float) i, wide = 1.0f - std::pow (0.72f, (float) i), u = wide + (even - wide) * tight;
            const float h = r.getHeight() * (1.0f - 0.085f * (float) i);
            g.setColour (kIce.withAlpha (1.0f - 0.07f * (float) i)); g.fillRoundedRectangle (r.getX() + u * (r.getWidth() - 4.0f), r.getBottom() - h, 3.0f, h, 1.5f);
        }
    }
    void artStone (juce::Graphics& g, juce::Rectangle<float> r, const ParamGet& pv)
    {
        const float b = pv (pBounce) * 0.01f; r = r.reduced (10.0f, 5.0f); juce::Path p; float x = r.getX(), w = r.getWidth() * 0.34f, h = r.getHeight() - 6.0f; const float y = r.getBottom() - 2.0f;
        p.startNewSubPath (x, y - h); p.quadraticTo (x + w * 0.3f, y - h, x + w * 0.4f, y); x += w * 0.4f; h *= juce::jmax (0.02f, b * b); w *= juce::jmax (0.1f, b);
        for (int i = 0; i < 9 && x + w < r.getRight() + 2.0f; ++i) { p.quadraticTo (x + w * 0.5f, y - 2.0f * h, x + w, y); x += w; h *= juce::jmax (0.02f, b * b); w *= juce::jmax (0.1f, b); }
        line (g, p, kIce); const float s = 3.0f + pv (pSize) * 0.05f; g.setColour (kPale); g.fillEllipse (r.getX() - 1.0f, r.getY(), s * 2, s * 2); g.setColour (kGrey.withAlpha (0.6f)); g.fillRect (r.getX(), y + 1.0f, r.getWidth(), 1.0f);
    }
    void artSound (juce::Graphics& g, juce::Rectangle<float> r, const ParamGet& pv)
    {
        const int s = juce::roundToInt (pv (pSurface)); const float a = s == 0 ? 0.0f : pv (pSurfAmt) * 0.01f; r = r.reduced (10.0f, 5.0f); juce::Path p; const float ring[6] = { 10, 9, 2.2f, 5, 3, 14 }, f[6] = { 20, 26, 60, 20, 80, 9 };
        for (int i = 0; i <= 120; ++i) { const float u = (float) i / 120.0f, y = r.getCentreY() - r.getHeight() * 0.48f * ((1.0f - a) * std::exp (-u * 12.0f) * std::sin (u * 30.0f + 1.4f) + a * std::exp (-u * ring[s]) * std::sin (u * f[s] + 1.4f)); if (i == 0) p.startNewSubPath (r.getX(), y); else p.lineTo (r.getX() + u * r.getWidth(), y); }
        line (g, p, s == 0 ? kIce : surfaceColour (s).brighter (0.6f), 1.7f);
    }
    void artShatter (juce::Graphics& g, juce::Rectangle<float> r, const ParamGet& pv)
    {
        const float a = pv (pShatter) * 0.01f; const int n = juce::roundToInt (pv (pPieces)); const auto c = juce::Point<float> (r.getCentreX(), r.getCentreY() + 4.0f); Roll q (4);
        const float s = 9.0f * (1.0f - 0.45f * a); g.setColour (kIce); g.fillEllipse (c.x - s, c.y - s, 2 * s, 2 * s);
        if (a > 0.01f) for (int i = 0; i < n * 2; ++i) { const float an = (float) (q.uni() * 6.283), d = (12.0f + 26.0f * (float) q.uni()) * (0.4f + 0.6f * a), z = 1.4f + 2.2f * (float) q.uni(); g.setColour (kPale.withAlpha (0.35f + 0.6f * a)); juce::Path t; const float x = c.x + std::cos (an) * d * 1.7f, y = c.y + std::sin (an) * d * 0.55f; t.addTriangle (x - z, y + z, x + z, y + z * 0.4f, x, y - z * 1.3f); g.fillPath (t); }
    }
    void artPlace (juce::Graphics& g, juce::Rectangle<float> r, const ParamGet& pv)
    {
        const auto c = r.getCentre().translated (0.0f, 6.0f); const float sp = pv (pSpread) * 0.01f, ro = pv (pRotate) * 0.0174533f, di = 0.55f + 0.45f * juce::jmin (1.0f, pv (pDistance) * 0.01f);
        g.setColour (kGrey.withAlpha (0.35f)); g.drawEllipse (c.x - 17, c.y - 17, 34, 34, 1.0f); g.setColour (kPale); g.fillEllipse (c.x - 2.0f, c.y - 2.0f, 4, 4);
        for (int i = 0; i < 9; ++i) { const float a = ((float) i / 4.0f - 1.0f) * 1.75f * sp + ro; g.setColour (kIce.withAlpha (0.9f)); g.fillEllipse (c.x + std::sin (a) * 17 * di - 2.0f, c.y - std::cos (a) * 17 * di - 2.0f, 4, 4); }
    }
    void artOut (juce::Graphics& g, juce::Rectangle<float> r, const ParamGet& pv, const Dsp::View* v)
    {
        r = r.reduced (12.0f, 5.0f); const float m = pv (pMix) * 0.01f, dry = juce::jmin (1.0f, 2 * (1 - m)), wet = juce::jmin (1.0f, 2 * m), lv = v != nullptr ? juce::jlimit (0.0f, 1.0f, v->wet) : 0.0f;
        g.setColour (kGrey.withAlpha (0.25f)); g.fillRoundedRectangle (r.getX(), r.getY() + 1, r.getWidth(), 8, 3); g.fillRoundedRectangle (r.getX(), r.getBottom() - 9, r.getWidth(), 8, 3);
        g.setColour (kGrey); g.fillRoundedRectangle (r.getX(), r.getY() + 1, r.getWidth() * dry, 8, 3); g.setColour (kIce.withAlpha (0.45f)); g.fillRoundedRectangle (r.getX(), r.getBottom() - 9, r.getWidth() * wet, 8, 3); g.setColour (kIce.brighter (0.4f)); g.fillRoundedRectangle (r.getX(), r.getBottom() - 9, r.getWidth() * wet * lv, 8, 3);
    }
}

juce::AudioProcessorEditor* HailstoneTraits::createEditor (sk::SkProcessorBase& p)
{
    hailPalette();
    skc::useSoftSkin();
    return sk::ui::makeEditor<HailstoneEditor> (static_cast<HailstoneProcessor&> (p));
}

//==============================================================================
bool HailstoneSound::load (const juce::File& f, juce::String& error)
{
    if (! sk::render::loadFileToSlot (proc, f, 0, Dsp::kSoundSeconds, error)) return false;
    proc.state->state.setProperty ("soundName", f.getFileNameWithoutExtension(), nullptr);
    refresh(); return true;
}
void HailstoneSound::forget()
{
    proc.loadMemory ({}, { (float) proc.engineSampleRate(), 1.0f, 0.0f, 0.0f, 0.0f });
    proc.state->state.setProperty ("soundName", "", nullptr); refresh();
}
void HailstoneSound::refresh()
{
    std::vector<float> a, m; sk::render::detail::readLatest (proc, a, m, 0);
    has = m.size() >= 5 && m[4] > 0.0f && m[2] > 0.0f;
    wave = has ? sk::render::waveformPeaks (a, m, 160) : std::vector<float>();
    const auto n = proc.state->state.getProperty ("soundName", "").toString(); name = has ? (n.isNotEmpty() ? n : juce::String ("Your sound")) : juce::String();
    if (has) a.resize ((size_t) juce::jmin ((int) a.size(), (int) m[2])); else a.clear();
    const juce::ScopedLock sl (held->lock); held->audio = std::make_shared<const std::vector<float>> (std::move (a));
}

//==============================================================================
HailstoneMap::HailstoneMap (HailstoneProcessor& p, HailstoneSound& s) : MapBase (p), typed (p), sound (s)
{
    enableExpand();
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
    shown = juce::jlimit (0, (int) kViews - 1, (int) typed.state->state.getProperty ("hailView", typed.getParam (pSource) > 0.5f ? (int) vTerrain : (int) vTime));
    castName = typed.state->state.getProperty ("castName", "").toString(); wasTerrain = terrain();
    refreshPattern();
}

juce::Rectangle<float> HailstoneMap::tabRect (int v) const
{
    const float h = juce::jlimit (22.0f, 40.0f, ((float) getHeight() - 12.0f) / 9.0f);
    return { 8.0f, 6.0f + h * (float) v, 88.0f, h };
}
juce::Rectangle<float> HailstoneMap::centre() const { return { 104.0f, 8.0f, (float) getWidth() - 104.0f - 122.0f, (float) getHeight() - 16.0f }; }
juce::Rectangle<float> HailstoneMap::strip() const { auto c = centre(); return c.removeFromTop (juce::jmax (62.0f, c.getHeight() * 0.3f)); }
juce::Rectangle<float> HailstoneMap::lane() const
{
    auto c = centre(); c.removeFromTop (strip().getHeight() + 6.0f); c.removeFromBottom (15.0f);
    if (shown == vPlace) c.removeFromLeft (c.getHeight() + 14.0f);
    return c;
}
juce::Rectangle<float> HailstoneMap::radar() const { auto c = centre(); c.removeFromTop (strip().getHeight() + 6.0f); return c.removeFromLeft (c.getHeight()); }
juce::StringArray HailstoneMap::sideNames() const
{
    switch (shown)
    {
        case vTime:    return { "Even", "Bounce", "Accelerate", "Scatter", "Swarm", "Ricochet" };
        case vPlace:   return { "Fan", "Circle", "Ping Pong", "Fly Away", "Random" };
        case vTerrain: return { "Flat", "Slope", "Steps", "Pit", "Hills", "Canyon", "Rubble" };
        case vCast:    return { "Load File", "Arm Input", "Tap It", "More Hits", "Fewer Hits" };
        default:       return { "Flat", "Rise", "Fall", "Arch", "Random" };
    }
}
juce::Rectangle<float> HailstoneMap::sideKey (int i) const { return { (float) getWidth() - 112.0f, 34.0f + 24.5f * (float) i, 104.0f, 21.0f }; }
juce::Rectangle<float> HailstoneMap::overKey (int i) const { const auto l = lane(); return juce::Rectangle<float> (176.0f, 26.0f).withCentre ({ l.getCentreX() + (i == 0 ? -94.0f : 94.0f), l.getCentreY() + 14.0f }); }

void HailstoneMap::set (int param, float v)
{
    const auto& i = typed.info (param); v = juce::jlimit (i.lo, i.hi, v);
    if (std::abs (typed.getParam (param) - v) > 1.0e-6f) typed.setParamFromUi (param, v);
}
Lanes HailstoneMap::lanes() const
{
    Lanes l; for (int i = 0; i < kEchoes; ++i) { l.time[i] = typed.getParam (pTime0 + i); l.level[i] = typed.getParam (pLevel0 + i); l.semi[i] = typed.getParam (pSemi0 + i); l.cut[i] = typed.getParam (pCut0 + i); l.res[i] = typed.getParam (pRes0 + i); l.type[i] = typed.getParam (pType0 + i); l.az[i] = typed.getParam (pAz0 + i); l.dist[i] = typed.getParam (pDist0 + i); }
    return l;
}
void HailstoneMap::setLanes (const Lanes& l, bool time, bool level, bool pitch, bool filter, bool place)
{
    for (int i = 0; i < kEchoes; ++i)
    {
        if (time) set (pTime0 + i, l.time[i]);
        if (level) set (pLevel0 + i, l.level[i]);
        if (pitch) set (pSemi0 + i, l.semi[i]);
        if (filter) { set (pCut0 + i, l.cut[i]); set (pRes0 + i, l.res[i]); set (pType0 + i, l.type[i]); }
        if (place) { set (pAz0 + i, l.az[i]); set (pDist0 + i, l.dist[i]); }
    }
}
void HailstoneMap::show (int v)
{
    shown = v; typed.state->state.setProperty ("hailView", v, nullptr);
    if (v == vTerrain) set (pSource, 1.0f);
    hoverText = {}; repaint();
}

void HailstoneMap::refreshPattern()
{
    for (int i = 0; i < kNumParams; ++i) par[(size_t) i] = typed.getParam (i);
    auto flat = par; flat[pHuman] = 0.0f;
    const double bpm = haveView ? view.bpm : 120.0; const auto seed = haveView ? view.seed : typed.currentSeed();
    makePattern (flat.data(), bpm, seed, 0, pat, flight);
    for (size_t k = 0; k < flying.size(); ++k)
    {
        auto& f = flying[k]; f.ok = false; f.age = -1.0f;
        if (! haveView || view.hit[k].age < 0.0f) continue;
        f.age = view.hit[k].age; f.var = view.hit[k].variation; makePattern (par.data(), bpm, seed, par[pHuman] > 0.0f ? f.var : 0u, f.p, f.f); f.ok = true;
    }
}

void HailstoneMap::tick()
{
    // a preset (or undo) that changes where the times come from brings the plate to what is played
    if (const bool t = terrain(); t != wasTerrain) { wasTerrain = t; if (grab == gNone) { if (t && (shown == vTime || shown == vLevel || shown == vPlace)) show (vTerrain); else if (! t && shown == vTerrain) show (vTime); } }
    if (typed.copyView (view)) haveView = true;
    refreshPattern();
    double want = 0.05; for (auto& e : pat.e) if (e.on) want = juce::jmax (want, e.t);
    secs += (want * 1.06 - secs) * (grab == gStrip ? 0.0 : 0.3);
    if (msgTicks > 0) --msgTicks;
    // a set recorded into the plugin, from the session, or from a file
    if (haveView)
    {
        if (view.memVersion != lastMem) { lastMem = view.memVersion; if (lastCaptures >= 0 && view.captures != lastCaptures) { typed.state->state.setProperty ("soundName", "Recorded from input", nullptr); say ("Caught it. PLAY throws it through the echoes; the SOUND page exports variations."); } lastCaptures = view.captures; sound.refresh(); }
        if (view.castState == Dsp::castReady)
        {
            std::vector<float> l, r; double rate = 48000; if (typed.engineForUi().copyCast (l, r, rate)) { typed.engineForUi().clearCast(); castFrom (std::move (l), std::move (r), rate, "the input"); }
        }
    }
    // a tapped rhythm is done when you stop
    if (taps.size() > 1 && juce::Time::getMillisecondCounterHiRes() - taps.getLast() > 1400.0)
    {
        castHits.clear(); castPeaks.clear(); for (double t : taps) { CastHit h; h.t = (t - taps[0]) * 0.001; h.level = 1.0; h.centroid = 4000; castHits.push_back (h); }
        taps.clear(); castL.clear(); castR.clear(); castName = "your taps"; applyCast();
    }
    else if (taps.size() == 1 && juce::Time::getMillisecondCounterHiRes() - taps[0] > 3000.0) taps.clear();
}

double HailstoneMap::shownSeconds() const { return juce::jmax (0.03, secs); }
float HailstoneMap::timeX (double t) const { const auto s = strip(); return s.getX() + 10.0f + (float) (t / shownSeconds()) * (s.getWidth() - 20.0f); }
juce::Point<float> HailstoneMap::world (double x, double y) const
{
    const auto c = centre().reduced (6.0f, 4.0f); return { c.getX() + (float) (x / kWorldW) * c.getWidth(), c.getBottom() - 12.0f - (float) (y / (kSkyH * 1.04)) * (c.getHeight() - 14.0f) };
}

// The stone is drawn where the sound is: a moment of the sound becomes a moment of the flight through the echoes on either side of it.
double HailstoneMap::flightTime (double age, const Pattern& q, const Flight& f) const
{
    double a0 = 0.0, f0 = q.fallSkipped;
    for (int i = 0; i < kEchoes; ++i)
    {
        if (! q.e[i].on) continue;
        if (age < q.e[i].t) return f0 + (q.fly[i] - f0) * (q.e[i].t > a0 ? (age - a0) / (q.e[i].t - a0) : 1.0);
        a0 = q.e[i].t; f0 = q.fly[i];
    }
    return f0 + (age - a0) + (f.end < f0 ? 1.0 : 0.0);
}

//------------------------------------------------------------------------------ painting
void HailstoneMap::paintKey (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, bool on, bool faint)
{
    const bool over = r.contains (hover);
    g.setColour (on ? kIce.withAlpha (0.24f) : juce::Colours::black.withAlpha (over ? 0.5f : 0.3f)); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (on ? kIce : over ? skc::text.withAlpha (0.8f) : skc::dim.withAlpha (0.5f)); g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
    g.setColour (on || over ? skc::text : skc::text.withAlpha (faint ? 0.55f : 0.82f)); g.setFont (skc::sans (11.5f)); g.drawFittedText (t, r.reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
}
void HailstoneMap::stone (juce::Graphics& g, juce::Point<float> p, float r, float glow, float spin)
{
    if (glow > 0.02f) { juce::ColourGradient c (kIce.withAlpha (0.55f * glow), p.x, p.y, kIce.withAlpha (0.0f), p.x + r * 4.0f, p.y, true); g.setGradientFill (c); g.fillEllipse (p.x - r * 4, p.y - r * 4, r * 8, r * 8); }
    juce::Path s; for (int i = 0; i < 7; ++i) { const float a = spin + (float) i * 0.8976f, q = r * (0.86f + 0.16f * std::sin ((float) i * 2.7f)); const auto v = p + juce::Point<float> (std::cos (a) * q, std::sin (a) * q); if (i == 0) s.startNewSubPath (v); else s.lineTo (v); } s.closeSubPath();
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, p.x - r * 0.5f, p.y - r * 0.6f, surfaceColour (0).interpolatedWith (kIce, 0.55f), p.x + r, p.y + r, false)); g.fillPath (s);
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.strokePath (s, juce::PathStrokeType (0.8f));
}

void HailstoneMap::paintStrip (juce::Graphics& g)
{
    const auto s = strip(); const float base = s.getBottom() - 15.0f, topY = s.getY() + 6.0f;
    g.setColour (juce::Colours::black.withAlpha (0.34f)); g.fillRoundedRectangle (s, 4.0f);
    // the ruler
    const double span = shownSeconds(); double step = 0.005; for (double q : { 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0 }) if (span / step > 9.0) step = q;
    g.setFont (skc::sans (10.0f));
    for (int k = 0; k * step <= span; ++k)
    {
        const float x = timeX (k * step); if (x > s.getRight() - 6.0f) break;
        g.setColour (skc::dim.withAlpha (0.35f)); g.fillRect (x, base, 1.0f, 4.0f);
        if (x < s.getRight() - 40.0f) { g.setColour (skc::dim); g.drawText (k == 0 ? juce::String ("sound") : (step < 1.0 ? juce::String (juce::roundToInt (k * step * 1000)) + " ms" : juce::String (k * step, 1) + " s"), juce::Rectangle<float> (x - (k == 0 ? 8.0f : 24.0f), base + 3.0f, 48.0f, 12.0f), k == 0 ? juce::Justification::centredLeft : juce::Justification::centred, false); }
    }
    g.setColour (skc::dim.withAlpha (0.5f)); g.fillRect (s.getX() + 6.0f, base, s.getWidth() - 12.0f, 1.0f);
    g.setColour (kWarm); g.fillRoundedRectangle (timeX (0) - 1.5f, topY, 3.0f, base - topY, 1.5f);
    for (int i = 0; i < kEchoes; ++i)
    {
        const auto& e = pat.e[i]; if (! e.on) continue;
        const float x = timeX (e.t), lv = juce::jlimit (0.05f, 1.0f, 1.0f + (float) (20.0 * std::log10 (juce::jmax (1e-4, e.gain))) / 42.0f), y = base - lv * (base - topY - 4.0f), lit = haveView ? view.land[i] : 0.0f;
        g.setColour (kIce.withAlpha (0.35f + 0.5f * lit)); g.fillRect (x - 0.75f, y, 1.5f, base - y);
        stone (g, { x, y }, 3.6f + 2.6f * lit + (grabEcho == i && grab == gStrip ? 2.0f : 0.0f), lit, (float) i);
    }
    // a small stone hops from echo to echo as they are heard
    for (auto& f : flying)
    {
        if (! f.ok || f.age > span * 1.02f) continue;
        double a = 0.0, b = -1.0; for (auto& e : f.p.e) if (e.on) { if (e.t <= f.age) a = juce::jmax (a, e.t); else if (b < 0.0 || e.t < b) b = e.t; }
        if (b < 0.0) continue;
        const float u = (float) ((f.age - a) / juce::jmax (1.0e-4, b - a)), h = juce::jmin (base - topY, 8.0f + 90.0f * (float) ((b - a) / span));
        g.setColour (kWarm); const float x = timeX (f.age), y = base - 4.0f * u * (1.0f - u) * h; g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);
    }
    // shards
    if (haveView) for (auto& q : view.shard) if (q.echo >= 0 && q.echo < kEchoes) { const float u = q.age / 0.35f; if (u > 1.0f) continue; const float x = timeX (pat.e[q.echo].t) + std::sin (q.az * 3.0f + (float) q.echo) * 26.0f * u, y = base - 26.0f * u * (1.3f - u) * (1.0f + std::cos (q.az * 5.0f)) ; g.setColour (skc::text.withAlpha ((1.0f - u) * 0.9f)); g.fillRect (x - 1.2f, y - 1.2f, 2.4f, 2.4f); }
}

int HailstoneMap::part (juce::Point<float> p) const
{
    const auto l = lane(); const float u = (p.y - l.getY()) / l.getHeight();
    if (shown == vFilter) return u < 0.6f ? 0 : u < 0.84f ? 1 : 2;
    if (shown == vPlace) return u < 0.58f ? 0 : 1;
    return 0;
}

void HailstoneMap::paintLane (juce::Graphics& g)
{
    const auto l = lane(); const float cw = l.getWidth() / kEchoes; const int count = juce::roundToInt (par[pCount]);
    const bool taken = laneTaken();
    g.setColour (juce::Colours::black.withAlpha (0.34f)); g.fillRoundedRectangle (l, 4.0f);
    auto band = [&] (float a, float b) { return juce::Rectangle<float> (l.getX(), l.getY() + l.getHeight() * a, l.getWidth(), l.getHeight() * (b - a)); };
    auto col = [&] (const juce::Rectangle<float>& r, int i) { return juce::Rectangle<float> (r.getX() + cw * (float) i + 2.0f, r.getY() + 2.0f, cw - 4.0f, r.getHeight() - 4.0f); };
    const int hot = lane().contains (hover) ? juce::jlimit (0, 15, (int) ((hover.x - l.getX()) / cw)) : -1;
    auto bar = [&] (juce::Rectangle<float> c, float u, int i, juce::Colour k, float zero = 0.0f)   // u and zero: 0 at the foot, 1 at the top
    {
        const float a = c.getBottom() - juce::jmax (u, zero) * c.getHeight(), b = c.getBottom() - juce::jmin (u, zero) * c.getHeight(); const float dim = (i >= count || taken) ? 0.28f : 1.0f, lit = haveView ? view.land[i] : 0.0f;
        g.setColour (skc::dim.withAlpha (i == hot ? 0.18f : 0.08f)); g.fillRect (c);
        g.setGradientFill (juce::ColourGradient (k.withAlpha ((0.8f + 0.2f * lit) * dim), 0, a, k.withAlpha (0.3f * dim), 0, juce::jmax (b, a + 8.0f), false)); g.fillRect (c.getX(), a, c.getWidth(), juce::jmax (1.5f, b - a));
        const float tip = c.getBottom() - u * c.getHeight(); g.setColour (skc::text.withAlpha (dim)); g.fillRect (c.getX(), tip - 1.0f, c.getWidth(), 2.0f);
    };
    auto rule = [&] (const juce::Rectangle<float>& r, float u) { g.setColour (skc::dim.withAlpha (0.35f)); g.fillRect (r.getX(), r.getBottom() - 2.0f - u * (r.getHeight() - 4.0f), r.getWidth(), 1.0f); };
    auto name = [&] (const juce::Rectangle<float>& r, const juce::String& t) { g.setFont (skc::sans (10.0f)); tag (g, juce::Rectangle<float> (r.getRight() - 4.0f - (float) t.length() * 6.8f, r.getY() + 3.0f, (float) t.length() * 6.8f, 13.0f), t); };
    if (shown == vTime) { const auto r = band (0, 1); for (int i = 0; i < 16; ++i) bar (col (r, i), par[(size_t) (pTime0 + i)] * 0.01f, i, kIce); }
    else if (shown == vLevel) { const auto r = band (0, 1); for (int i = 0; i < 16; ++i) bar (col (r, i), par[(size_t) (pLevel0 + i)] * 0.01f, i, kIce); }
    else if (shown == vPitch)
    {
        const auto r = band (0, 1); for (float u : { 0.25f, 0.5f, 0.75f }) rule (r, u);
        for (int i = 0; i < 16; ++i)
        {
            const auto c = col (r, i); const float s = par[(size_t) (pSemi0 + i)]; bar (c, 0.5f + s / 48.0f, i, s >= 0 ? kIce : kWarm, 0.5f);
            const float heard = pat.e[i].on ? (float) pat.e[i].semis : s; if (std::abs (heard - s) > 0.05f) { const float y = c.getBottom() - juce::jlimit (0.0f, 1.0f, 0.5f + heard / 48.0f) * c.getHeight(); g.setColour (juce::Colours::white); g.fillEllipse (c.getCentreX() - 3.0f, y - 3.0f, 6.0f, 6.0f); }
        }
        g.setFont (skc::sans (10.0f)); for (int k = 0; k < 2; ++k) tag (g, { r.getX() + 1.0f, r.getY() + r.getHeight() * (k == 0 ? 0.25f : 0.75f) - 6.5f, 24.0f, 13.0f }, k == 0 ? "+12" : "-12");
    }
    else if (shown == vFilter)
    {
        const auto a = band (0, 0.6f), b = band (0.6f, 0.84f), c = band (0.84f, 1.0f);
        for (int i = 0; i < 16; ++i)
        {
            bar (col (a, i), std::log (par[(size_t) (pCut0 + i)] / 60.0f) / std::log (300.0f), i, kIce); bar (col (b, i), par[(size_t) (pRes0 + i)] * 0.01f, i, kWarm);
            const auto t = col (c, i).withSizeKeepingCentre (juce::jmin (26.0f, cw - 6.0f), juce::jmin (12.0f, c.getHeight() - 5.0f)); const int ty = juce::roundToInt (par[(size_t) (pType0 + i)]); juce::Path p;
            if (ty == 0) { p.startNewSubPath (t.getX(), t.getY() + 1); p.lineTo (t.getCentreX() + 2, t.getY() + 1); p.lineTo (t.getRight(), t.getBottom()); }
            else if (ty == 1) { p.startNewSubPath (t.getX(), t.getBottom()); p.lineTo (t.getCentreX(), t.getY()); p.lineTo (t.getRight(), t.getBottom()); }
            else { p.startNewSubPath (t.getX(), t.getBottom()); p.lineTo (t.getCentreX() - 2, t.getY() + 1); p.lineTo (t.getRight(), t.getY() + 1); }
            line (g, p, (i == hot && c.contains (hover) ? juce::Colours::white : skc::text).withAlpha (i < count ? 0.9f : 0.3f), 1.5f);
        }
        name (a, "CUTOFF"); name (b, "RESONANCE");
    }
    else
    {
        const auto a = band (0, 0.58f), b = band (0.58f, 1.0f); rule (a, 0.5f);
        for (int i = 0; i < 16; ++i) { bar (col (a, i), 0.5f + par[(size_t) (pAz0 + i)] / 360.0f, i, kIce, 0.5f); bar (col (b, i), std::log (par[(size_t) (pDist0 + i)] / 0.5f) / std::log (80.0f), i, kWarm); }
        name (a, "ANGLE, RIGHT UP"); name (b, "DISTANCE");
        // the room from above: you in the middle
        const auto r = radar(); const auto m = r.getCentre(); const float R = r.getWidth() * 0.5f - 4.0f;
        g.setColour (juce::Colours::black.withAlpha (0.34f)); g.fillEllipse (r.reduced (1.0f));
        for (float q : { 0.33f, 0.66f, 1.0f }) { g.setColour (skc::dim.withAlpha (0.3f)); g.drawEllipse (m.x - R * q, m.y - R * q, 2 * R * q, 2 * R * q, 1.0f); }
        juce::Path head; head.addTriangle (m.x - 4, m.y + 3, m.x + 4, m.y + 3, m.x, m.y - 6); g.setColour (skc::text); g.fillPath (head);
        for (int i = kEchoes; --i >= 0;) { const auto& e = pat.e[i]; if (! e.on) continue; const float d = R * juce::jlimit (0.12f, 1.0f, (float) (std::log (e.dist / 0.3) / std::log (133.0))), lit = haveView ? view.land[i] : 0.0f; stone (g, { m.x + d * (float) std::sin (e.az), m.y - d * (float) std::cos (e.az) }, 3.4f + 2.5f * lit + (grab == gRadar && grabEcho == i ? 2.0f : 0.0f), lit, (float) i); }
    }
    if (taken)
    {
        g.setColour (juce::Colour (0xff0a0e12).withAlpha (0.72f)); g.fillRoundedRectangle (l, 4.0f);
        g.setColour (skc::text); g.setFont (skc::sans (12.5f)); g.drawText ("The falling stone sets time, level and place now. Pitch and Filter are still yours to draw.", l.withHeight (l.getHeight() * 0.5f).reduced (8.0f, 0.0f), juce::Justification::centred, true);
        paintKey (g, overKey (0), "Draw my own times", false); paintKey (g, overKey (1), "Copy the stone's to here", false);
    }
    // the numbers of the echo under the pointer
    const auto foot = juce::Rectangle<float> (centre().getX(), l.getBottom() + 1.0f, centre().getWidth(), 14.0f).withTrimmedLeft (shown == vPlace ? l.getX() - centre().getX() : 0.0f);
    g.setColour (hoverText.isNotEmpty() ? skc::text : skc::dim); g.setFont (skc::sans (11.0f));
    static const char* const hint[5] = { "Drag across to draw when each of the 16 echoes comes. Double-click an echo to put it back.", "Drag across to draw the levels. At the very bottom an echo is off.", "Drag across to draw the pitches. Pitch Set (DETAIL) pulls them to a scale; a white dot is what you hear.", "Draw the cutoff and the resonance. Click a sign at the foot: low-pass, band-pass, high-pass.", "Draw angle and distance, or drag the stones round you." };
    g.drawFittedText (message().isNotEmpty() ? message() : hoverText.isNotEmpty() ? hoverText : taken ? juce::String() : juce::String (hint[shown]), foot.toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

void HailstoneMap::paintTerrain (juce::Graphics& g)
{
    const auto c = centre(); g.saveState(); { juce::Path q; q.addRoundedRectangle (c, 5.0f); g.reduceClipRegion (q); }
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff17222c), 0, c.getY(), juce::Colour (0xff0b1014), 0, c.getBottom(), false)); g.fillRect (c);
    const int s = juce::roundToInt (par[pSurface]); const auto k = surfaceColour (s); const float size = par[pSize] * 0.01f;
    // the ground
    juce::Path top, body; for (int i = 0; i < kGround; ++i) { const auto p = world (groundX (i), kGroundH * par[(size_t) (pGround0 + i)] * 0.01); if (i == 0) top.startNewSubPath (p.withX (c.getX() - 2)); top.lineTo (p); if (i == kGround - 1) top.lineTo (p.withX (c.getRight() + 2)); }
    body = top; body.lineTo (c.getRight() + 2, c.getBottom() + 2); body.lineTo (c.getX() - 2, c.getBottom() + 2); body.closeSubPath();
    g.setGradientFill (juce::ColourGradient (k.withMultipliedBrightness (0.72f), 0, c.getCentreY(), k.withMultipliedBrightness (0.22f), 0, c.getBottom(), false)); g.fillPath (body);
    g.saveState(); g.reduceClipRegion (body);   // each surface has its own marks
    Roll r (9); g.setColour (k.brighter (0.25f).withAlpha (0.28f));
    if (s == 1 || s == 0) for (int i = 0; i < 70; ++i) { const float x = c.getX() + c.getWidth() * (float) r.uni(), y = c.getBottom() - c.getHeight() * 0.7f * (float) r.uni(), z = 2.0f + 5.0f * (float) r.uni(); juce::Path q; q.addTriangle (x, y, x + z * 2, y + z * 0.6f, x + z * 0.5f, y + z); g.fillPath (q); }
    else if (s == 2) for (int i = 0; i < 24; ++i) { const float x = c.getX() + c.getWidth() * (float) i / 23.0f; g.drawLine (x, c.getY(), x - 30.0f, c.getBottom(), 1.0f); }
    else if (s == 3) for (int i = 0; i < 12; ++i) { const float y = c.getBottom() - 9.0f * (float) i; juce::Path q; q.startNewSubPath (c.getX(), y); for (int j = 1; j <= 12; ++j) q.lineTo (c.getX() + c.getWidth() * (float) j / 12.0f, y + 3.0f * std::sin ((float) (j * 1.7 + i * 2.1))); g.strokePath (q, juce::PathStrokeType (1.1f)); }
    else if (s == 4) for (int i = 0; i < 26; ++i) { const float x = c.getX() + c.getWidth() * (float) r.uni(), y = c.getBottom() - c.getHeight() * 0.7f * (float) r.uni(), z = 14.0f + 26.0f * (float) r.uni(); g.drawLine (x, y, x + z, y - z * 0.5f, 1.0f); g.drawLine (x + z * 0.4f, y - z * 0.2f, x + z * 0.6f, y + z * 0.3f, 1.0f); }
    else for (int i = 0; i < 60; ++i) { const float x = c.getX() + c.getWidth() * (float) r.uni(), y = c.getBottom() - c.getHeight() * 0.7f * (float) r.uni(), z = 2.0f + 6.0f * (float) r.uni(); g.fillEllipse (x, y, z * 2, z); }
    g.restoreState();
    line (g, top, k.brighter (0.7f), 2.0f);
    // the way of the throw, as set
    auto way = [&] (const Flight& f, double from, double to, juce::Colour col, float w) { juce::Path p; bool on = false; for (double t = from; t < to; t += 0.012) { double x = 0, y = 0; f.at (t, x, y); const auto q = world (x, y); if (! on) p.startNewSubPath (q); else p.lineTo (q); on = true; } if (on) { juce::Path d; const float dash[2] = { 3.0f, 4.0f }; juce::PathStrokeType (w).createDashedStroke (d, p, dash, 2); g.setColour (col); g.fillPath (d); } };
    const double heardTo = flight.hits > 0 ? flight.hit[flight.hits - 1].t : flight.end;
    if (pat.fallSkipped > 0.0) way (flight, 0.0, pat.fallSkipped, skc::dim.withAlpha (0.45f), 1.2f);
    way (flight, pat.fallSkipped, heardTo, kIce.withAlpha (0.55f), 1.4f);
    double vmax = 0.01; for (int i = 0; i < flight.hits; ++i) vmax = juce::jmax (vmax, flight.hit[i].v);
    const int first = par[pSkip] > 0.5f ? 1 : 0;
    for (int i = flight.hits; --i >= 0;)
    {
        const auto& h = flight.hit[i]; const auto p = world (h.x, h.y); const int e = i - first; const float q = 2.0f + 5.0f * (float) (h.v / vmax), lit = haveView && e >= 0 ? view.land[e] : 0.0f; const bool heard = e < juce::roundToInt (par[pCount]);
        if (e < 0) { g.setColour (kWarm); g.drawEllipse (p.x - q - 2, p.y - q - 2, 2 * q + 4, 2 * q + 4, 1.5f); continue; }   // the sound itself
        if (lit > 0.03f) { const float z = q + 16.0f * (1.0f - lit); g.setColour (skc::text.withAlpha (lit)); g.drawEllipse (p.x - z, p.y - z * 0.5f, 2 * z, z, 1.4f); }
        g.setColour (kIce.withAlpha (heard ? 0.9f : 0.25f)); g.fillEllipse (p.x - q * 0.5f, p.y - q * 0.5f, q, q);
    }
    // the stone in your hand, and the arrow of the throw
    const float sr = 5.0f + 8.0f * size; const auto hand = world (par[pStartX] * 0.01 * kWorldW, juce::jmax (par[pStartY] * 0.01 * kSkyH, 0.0)); const float an = par[pAngle] * 0.0174533f; const auto tip = hand + juce::Point<float> (std::cos (an), -std::sin (an)) * (16.0f + 7.0f * par[pLaunch]);
    { juce::Path a; a.addArrow ({ hand, tip }, 1.6f, 8.0f, 9.0f); g.setColour (kWarm.withAlpha (grab == gArrow || tip.getDistanceFrom (hover) < 12.0f ? 1.0f : 0.8f)); g.fillPath (a); }
    stone (g, hand, sr, hand.getDistanceFrom (hover) < sr + 5.0f || grab == gStone ? 0.6f : 0.0f, 0.4f);
    // the stones that are falling now
    for (auto& f : flying)
    {
        if (! f.ok || f.f.legs == 0) continue;
        const double t = flightTime (f.age, f.p, f.f), end = f.f.hits > 0 ? f.f.hit[f.f.hits - 1].t : 0.0; if (t > end + 0.4) continue;
        double x = 0, y = 0; f.f.at (t, x, y); const float fade = (float) juce::jlimit (0.0, 1.0, 1.0 - (t - end) / 0.4);
        for (int q = 4; q >= 1; --q) { double tx = 0, ty = 0; f.f.at (juce::jmax (0.0, t - 0.014 * q), tx, ty); const auto p = world (tx, ty); const float z = sr * (0.75f - 0.12f * (float) q); g.setColour (kIce.withAlpha (0.16f * fade)); g.fillEllipse (p.x - z, p.y - z, 2 * z, 2 * z); }
        g.setOpacity (1.0f); if (fade > 0.3f) stone (g, world (x, y), sr * 0.8f, 0.5f * fade, (float) (x * 4.0));
    }
    // debris
    if (haveView) for (auto& q : view.shard) if (q.echo >= 0 && q.echo + first < flight.hits)
    {
        const auto& h = flight.hit[q.echo + first]; const float u = q.age / 0.5f; if (u > 1.0f) continue; const float side = std::sin (q.az * 7.0f + (float) q.echo * 1.3f), up = 0.5f + 0.5f * std::cos (q.az * 11.0f);
        const auto p = world (h.x, h.y) + juce::Point<float> (side * 60.0f * u, -(36.0f + 40.0f * up) * u * (1.0f - u) * 1.8f); const float z = 1.4f + 2.0f * q.level; g.setColour (k.brighter (0.9f).withAlpha (1.0f - u)); juce::Path t; t.addTriangle (p.x - z, p.y + z, p.x + z, p.y + z * 0.4f, p.x, p.y - z * 1.2f); g.fillPath (t);
    }
    // a line of text over the sky
    juce::String t = message(); if (t.isEmpty()) t = hoverText; if (t.isEmpty()) t = pat.e[0].on ? "Draw the ground. Drag the stone, and the arrow to throw it. Every landing is an echo." : "This throw never lands twice: more Bounce, more height, or turn on Walls.";
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRect (c.withTop (c.getBottom() - 16.0f)); g.setColour (skc::text.withAlpha (0.9f)); g.setFont (skc::sans (11.0f)); g.drawFittedText (t, c.withTop (c.getBottom() - 16.0f).reduced (8.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    g.restoreState();
}

void HailstoneMap::paintCast (juce::Graphics& g)
{
    paintStrip (g);
    auto r = centre(); r.removeFromTop (strip().getHeight() + 6.0f); const auto foot = r.removeFromBottom (15.0f);
    g.setColour (juce::Colours::black.withAlpha (0.34f)); g.fillRoundedRectangle (r, 4.0f);
    const bool rec = haveView && view.castState == Dsp::castRecording, armed = haveView && view.castState == Dsp::castArmed;
    if (! castPeaks.empty() || castHits.size() > 1)
    {
        const double len = castPeaks.empty() ? castHits.back().t * 1.05 + 0.05 : (double) castL.size() / castRate; const float m = r.getCentreY();
        g.setColour (skc::dim.withAlpha (0.7f)); for (size_t i = 0; i < castPeaks.size(); ++i) { const float h = juce::jmax (0.5f, castPeaks[i] * r.getHeight() * 0.44f); g.fillRect (r.getX() + r.getWidth() * (float) i / (float) castPeaks.size(), m - h, r.getWidth() / (float) castPeaks.size() * 0.75f, h * 2); }
        Lanes l; double ms = 0; castPattern (castHits, l, ms); const double t0 = castHits.empty() ? 0.0 : castHits[0].t;
        for (size_t i = 0; i < castHits.size(); ++i)
        {
            const auto& h = castHits[i]; const float x = r.getX() + (float) (h.t / len) * r.getWidth(), y = r.getY() + 6.0f + (1.0f - (float) std::sqrt (h.level)) * r.getHeight() * 0.5f; bool used = i == 0; for (int e = 0; e < kEchoes; ++e) used = used || (l.level[e] > 0 && std::abs (l.time[e] * 0.00001 * ms - (h.t - t0)) < 0.0005);
            g.setColour ((i == 0 ? kWarm : kIce).withAlpha (used ? 0.8f : 0.25f)); g.fillRect (x, y, 1.0f, r.getBottom() - y); g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);
        }
    }
    else
    {
        g.setColour (skc::text); g.setFont (skc::title (15.0f)); g.drawText ("TAKE THE RHYTHM OF A RECORDING", r.withHeight (r.getHeight() * 0.52f), juce::Justification::centredBottom, false);
        g.setColour (skc::dim); g.setFont (skc::sans (12.0f)); g.drawFittedText ("Drop falling coins, a rockslide or a ricochet here. Its hits become the echoes of your sound; the recording itself is never heard.", r.withTrimmedTop (r.getHeight() * 0.56f).reduced (14.0f, 0.0f).toNearestInt(), juce::Justification::centredTop, 2, 0.85f);
    }
    if (armed || rec) { g.setColour (juce::Colour (0xff0a0e12).withAlpha (0.75f)); g.fillRoundedRectangle (r, 4.0f); g.setColour (rec ? kWarm : skc::text); g.setFont (skc::title (15.0f)); g.drawText (rec ? "LISTENING ... stop for a second when it is done" : "ARMED: play the rhythm on this track", r, juce::Justification::centred, false); if (rec) g.fillRect (r.getX(), r.getBottom() - 3.0f, r.getWidth() * view.progress, 3.0f); }
    juce::String t = message(); if (t.isEmpty()) t = hoverText; if (t.isEmpty()) t = taps.size() > 0 ? juce::String (taps.size()) + " taps: stop when the rhythm is done" : castName.isNotEmpty() ? "The rhythm comes from " + castName + ". The first hit is your sound itself, the echoes are the hits after it." : juce::String ("The first hit is your sound itself, the echoes are the hits after it.");
    g.setColour (skc::dim); g.setFont (skc::sans (11.0f)); g.drawFittedText (t, foot.toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

void HailstoneMap::paint (juce::Graphics& g)
{
    beginClip (g);
    static const char* const names[kViews] = { "TIME", "LEVEL", "PITCH", "FILTER", "PLACE", "TERRAIN", "CAST" };
    for (int v = 0; v < kViews; ++v)
    {
        const auto r = tabRect (v); const bool on = v == shown, over = r.contains (hover), source = v == vTerrain ? terrain() : v == vTime ? ! terrain() : false;
        if (on) { g.setColour (kIce.withAlpha (0.2f)); g.fillRoundedRectangle (r.reduced (0.0f, 1.0f), 3.0f); g.setColour (kIce); g.fillRect (r.getX(), r.getY() + 3.0f, 2.5f, r.getHeight() - 6.0f); }
        g.setColour (on || over ? skc::text : skc::text.withAlpha (0.66f)); g.setFont (skc::title (12.5f)); g.drawText (names[v], r.withTrimmedLeft (11.0f), juce::Justification::centredLeft, false);
        if (source) { juce::Path d; const auto c = juce::Point<float> (r.getRight() - 9.0f, r.getCentreY()); d.addQuadrilateral (c.x, c.y - 4.5f, c.x + 4.5f, c.y, c.x, c.y + 4.5f, c.x - 4.5f, c.y); g.setColour (kWarm); g.fillPath (d); }   // where the times come from
    }
    {   // the two keys under the list
        const float y = tabRect (kViews).getY() + 5.0f, h = 24.0f; const bool arm = haveView && (view.armed || view.recording), play = haveView && view.playing;
        paintKey (g, { 8.0f, y, 42.0f, h }, "Play", play, ! sound.has); paintKey (g, { 54.0f, y, 42.0f, h }, haveView && view.recording ? "Rec" : "Arm", arm);
    }
    if (shown == vTerrain) paintTerrain (g); else if (shown == vCast) paintCast (g); else { paintStrip (g); paintLane (g); }
    const auto side = sideNames(); g.setColour (skc::dim); g.setFont (skc::sans (10.5f)); g.drawText (shown == vCast ? "RHYTHM" : shown == vTerrain ? "GROUNDS" : "SHAPES", juce::Rectangle<float> ((float) getWidth() - 112.0f, 10.0f, 78.0f, 18.0f), juce::Justification::centredLeft, false);
    for (int i = 0; i < side.size(); ++i) paintKey (g, sideKey (i), side[i], shown == vCast && ((i == 1 && haveView && view.castState != Dsp::castIdle) || (i == 2 && taps.size() > 0)), laneTaken());
    if (dropping)
    {
        const auto a = getLocalBounds().toFloat().reduced (6.0f); const auto l = a.withWidth (a.getWidth() * 0.5f - 3.0f), r = a.withTrimmedLeft (a.getWidth() * 0.5f + 3.0f);
        for (int i = 0; i < 2; ++i) { const auto q = i == 0 ? l : r; const bool on = q.contains ((float) dropX, (float) dropY); g.setColour (juce::Colour (0xff0a0e12).withAlpha (0.93f)); g.fillRoundedRectangle (q, 6.0f); g.setColour (on ? kIce : skc::dim); g.drawRoundedRectangle (q.reduced (1.0f), 6.0f, on ? 2.5f : 1.0f); g.setColour (on ? juce::Colours::white : skc::text); g.setFont (skc::title (17.0f)); g.drawText (i == 0 ? "USE ITS RHYTHM" : "USE AS YOUR SOUND", q.withTrimmedBottom (q.getHeight() * 0.42f), juce::Justification::centredBottom, false); g.setColour (skc::dim); g.setFont (skc::sans (12.5f)); g.drawText (i == 0 ? "its hits become the echoes; it is not heard" : "for Play and for exporting variations", q.withTrimmedTop (q.getHeight() * 0.6f), juce::Justification::centredTop, false); }
    }
    endClip (g);
}

//------------------------------------------------------------------------------ the hand
void HailstoneMap::drawAt (juce::Point<float> p, juce::Point<float> from)
{
    if (grab == gGround)
    {
        const auto a = world (0, 0), b = world (kWorldW, kGroundH); auto ix = [&] (float x) { return (x - a.x) / (b.x - a.x) * (float) (kGround - 1); };
        const float i0 = ix (from.x), i1 = ix (p.x); const int lo = juce::jlimit (0, kGround - 1, juce::roundToInt (juce::jmin (i0, i1))), hi = juce::jlimit (0, kGround - 1, juce::roundToInt (juce::jmax (i0, i1)));
        for (int i = lo; i <= hi; ++i) { const float u = std::abs (i1 - i0) < 0.01f ? 1.0f : juce::jlimit (0.0f, 1.0f, ((float) i - i0) / (i1 - i0)); set (pGround0 + i, 100.0f * juce::jlimit (0.0f, 1.0f, (from.y + (p.y - from.y) * u - a.y) / (b.y - a.y))); }
        return;
    }
    const auto l = lane(); const float cw = l.getWidth() / kEchoes; auto ix = [&] (float x) { return (x - l.getX()) / cw - 0.5f; };
    const float i0 = ix (from.x), i1 = ix (p.x); const int lo = juce::jlimit (0, 15, juce::roundToInt (juce::jmin (i0, i1))), hi = juce::jlimit (0, 15, juce::roundToInt (juce::jmax (i0, i1)));
    float a = 0, b = 1; if (shown == vFilter) { a = grabPart == 0 ? 0.0f : 0.6f; b = grabPart == 0 ? 0.6f : 0.84f; } else if (shown == vPlace) { a = grabPart == 0 ? 0.0f : 0.58f; b = grabPart == 0 ? 0.58f : 1.0f; }
    const float top = l.getY() + a * l.getHeight() + 2.0f, h = (b - a) * l.getHeight() - 4.0f; const bool fine = juce::ModifierKeys::currentModifiers.isAltDown();
    for (int i = lo; i <= hi; ++i)
    {
        const float u = std::abs (i1 - i0) < 0.01f ? 1.0f : juce::jlimit (0.0f, 1.0f, ((float) i - i0) / (i1 - i0)), v = juce::jlimit (0.0f, 1.0f, 1.0f - (from.y + (p.y - from.y) * u - top) / h);
        if (shown == vTime) set (pTime0 + i, 100.0f * v);
        else if (shown == vLevel) set (pLevel0 + i, 100.0f * v);
        else if (shown == vPitch) { const float s = (v - 0.5f) * 48.0f; set (pSemi0 + i, fine ? s : std::round (s)); }
        else if (shown == vFilter) { if (grabPart == 0) set (pCut0 + i, v > 0.985f ? 18000.0f : 60.0f * std::pow (300.0f, v)); else if (grabPart == 1) set (pRes0 + i, 100.0f * v); }
        else if (shown == vPlace) { if (grabPart == 0) { const float d = (v - 0.5f) * 360.0f; set (pAz0 + i, std::abs (d) < 4.0f ? 0.0f : d); } else set (pDist0 + i, 0.5f * std::pow (80.0f, v)); }
    }
}

void HailstoneMap::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position; last = p; grab = gNone; grabEcho = -1;
    for (int v = 0; v < kViews; ++v) if (tabRect (v).contains (p)) { show (v); return; }
    { const float y = tabRect (kViews).getY() + 5.0f; if (juce::Rectangle<float> (8, y, 42, 24).contains (p)) { if (sound.has) typed.sendCommand (haveView && view.playing ? Dsp::cmdStop : Dsp::cmdPlay); else say ("Nothing to play yet: drop a sound here, or press Arm and play one on the track."); return; } if (juce::Rectangle<float> (54, y, 42, 24).contains (p)) { typed.sendCommand (Dsp::cmdArm); return; } }
    for (int i = 0; i < sideNames().size(); ++i) if (sideKey (i).contains (p)) { sideClick (i); return; }
    if (shown == vTerrain)
    {
        if (! centre().contains (p)) return;
        const auto hand = world (par[pStartX] * 0.01 * kWorldW, par[pStartY] * 0.01 * kSkyH); const float an = par[pAngle] * 0.0174533f; const auto tip = hand + juce::Point<float> (std::cos (an), -std::sin (an)) * (16.0f + 7.0f * par[pLaunch]);
        if (tip.getDistanceFrom (p) < 11.0f) grab = gArrow; else if (hand.getDistanceFrom (p) < 15.0f) grab = gStone; else { grab = gGround; drawAt (p, p); }
        return;
    }
    if (shown == vCast) { if (centre().contains (p) && castPeaks.empty() && castHits.empty()) openFile(); return; }
    if (laneTaken()) { if (overKey (0).contains (p)) { set (pSource, 0.0f); return; } if (overKey (1).contains (p)) { bakeTerrain(); return; } return; }
    if (strip().contains (p) && ! terrain())
    {
        float best = 14.0f; for (int i = 0; i < kEchoes; ++i) if (pat.e[i].on && std::abs (timeX (pat.e[i].t) - p.x) < best) { best = std::abs (timeX (pat.e[i].t) - p.x); grabEcho = i; } if (grabEcho >= 0) grab = gStrip; return;
    }
    if (shown == vPlace && radar().contains (p))
    {
        const auto r = radar(), q = r; const auto m = q.getCentre(); const float R = r.getWidth() * 0.5f - 4.0f; float best = 14.0f;
        for (int i = 0; i < kEchoes; ++i) { const auto& x = pat.e[i]; if (! x.on) continue; const float d = R * juce::jlimit (0.12f, 1.0f, (float) (std::log (x.dist / 0.3) / std::log (133.0))); const float o = p.getDistanceFrom ({ m.x + d * (float) std::sin (x.az), m.y - d * (float) std::cos (x.az) }); if (o < best) { best = o; grabEcho = i; } } if (grabEcho >= 0) grab = gRadar; return;
    }
    if (lane().contains (p))
    {
        grabPart = part (p);
        if (shown == vFilter && grabPart == 2) { const int i = juce::jlimit (0, 15, (int) ((p.x - lane().getX()) / (lane().getWidth() / kEchoes))); grabEcho = (juce::roundToInt (typed.getParam (pType0 + i)) + 1) % 3; set (pType0 + i, (float) grabEcho); grab = gLane; return; }
        grab = gLane; drawAt (p, p);
    }
}
void HailstoneMap::mouseDrag (const juce::MouseEvent& e)
{
    const auto p = e.position; hover = p;
    if (grab == gGround) drawAt (p, last);
    else if (grab == gLane) { if (shown == vFilter && grabPart == 2) { if (lane().contains (p) && part (p) == 2) set (pType0 + juce::jlimit (0, 15, (int) ((p.x - lane().getX()) / (lane().getWidth() / kEchoes))), (float) grabEcho); } else drawAt (p, last); }
    else if (grab == gStone) { const auto a = world (0, 0), b = world (kWorldW, kSkyH); set (pStartX, 100.0f * (p.x - a.x) / (b.x - a.x)); set (pStartY, 100.0f * (p.y - a.y) / (b.y - a.y)); }
    else if (grab == gArrow) { const auto hand = world (typed.getParam (pStartX) * 0.01 * kWorldW, typed.getParam (pStartY) * 0.01 * kSkyH); const auto d = p - hand; set (pLaunch, (d.getDistanceFromOrigin() - 16.0f) / 7.0f); if (d.getDistanceFromOrigin() > 8.0f) set (pAngle, std::atan2 (-d.y, d.x) * 57.29578f); }
    else if (grab == gStrip)
    {   // the time under the pointer, back through Tighten and the grid's length
        const double len = lengthSeconds (par.data(), haveView ? view.bpm : 120.0), t = (p.x - timeX (0)) / (double) (timeX (1.0) - timeX (0)); set (pTime0 + grabEcho, (float) (100.0 * juce::jmax (0.0, t) / len));
        const auto s = strip(); if (e.getDistanceFromDragStartY() != 0) set (pLevel0 + grabEcho, typed.getParam (pLevel0 + grabEcho) - (p.y - last.y) / (s.getHeight() - 24.0f) * 100.0f);
    }
    else if (grab == gRadar)
    {
        const auto r = radar(); const auto m = r.getCentre(); const float R = r.getWidth() * 0.5f - 4.0f; const auto d = p - m; const float sp = juce::jmax (0.05f, par[pSpread] * 0.01f), ds = juce::jmax (0.05f, par[pDistance] * 0.01f); float az = std::atan2 (d.x, -d.y) * 57.29578f - par[pRotate]; while (az > 180) az -= 360; while (az < -180) az += 360;
        set (pAz0 + grabEcho, az / sp); const float dist = 0.3f * std::pow (133.0f, juce::jlimit (0.12f, 1.0f, d.getDistanceFromOrigin() / R)); set (pDist0 + grabEcho, 1.0f + (dist - 1.0f) / ds);
    }
    last = p; refreshPattern(); mouseMove (e);
}
void HailstoneMap::mouseUp (const juce::MouseEvent&) { grab = gNone; grabEcho = -1; }
void HailstoneMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto p = e.position; if (shown >= vTerrain || laneTaken() || ! lane().contains (p)) return;
    const int i = juce::jlimit (0, 15, (int) ((p.x - lane().getX()) / (lane().getWidth() / kEchoes))), q = part (p);
    const int base[5] = { pTime0, pLevel0, pSemi0, q == 0 ? pCut0 : q == 1 ? pRes0 : -1, q == 0 ? pAz0 : pDist0 }; if (base[shown] >= 0) set (base[shown] + i, typed.info (base[shown] + i).def);
}
void HailstoneMap::mouseMove (const juce::MouseEvent& e)
{
    hover = e.position; juce::String t; auto say2 = [&] (int i) { const auto& x = pat.e[i]; if (! x.on) return "Echo " + juce::String (i + 1) + ": off"; const double az = x.az * 57.29578; return "Echo " + juce::String (i + 1) + ":  " + juce::String (x.t * 1000.0, x.t < 0.1 ? 1 : 0) + " ms,  " + juce::String (20.0 * std::log10 (juce::jmax (1e-5, x.gain)), 1) + " dB,  " + (x.semis > 0.005 ? "+" : "") + juce::String (x.semis, 1) + " st,  " + (x.type == 0 && x.cut >= 17900 ? juce::String ("open") : juce::String (kTypeNames[x.type]).toLowerCase() + " " + juce::String (juce::roundToInt (x.cut)) + " Hz") + ",  " + juce::String (juce::roundToInt (std::abs (az))) + (az < -0.5 ? " deg left" : az > 0.5 ? " deg right" : " deg") + ",  " + juce::String (x.dist, 1) + " m"; };
    if (shown < vTerrain && ! laneTaken() && lane().contains (hover)) t = say2 (juce::jlimit (0, 15, (int) ((hover.x - lane().getX()) / (lane().getWidth() / kEchoes))));
    else if (shown < vTerrain && strip().contains (hover)) { float b = 12.0f; int k = -1; for (int i = 0; i < 16; ++i) if (pat.e[i].on && std::abs (timeX (pat.e[i].t) - hover.x) < b) { b = std::abs (timeX (pat.e[i].t) - hover.x); k = i; } if (k >= 0) t = say2 (k); }
    else if (shown == vTerrain && centre().contains (hover)) { float b = 9.0f; const int first = par[pSkip] > 0.5f ? 1 : 0; int k = -1; for (int i = first; i < flight.hits; ++i) { const float d = world (flight.hit[i].x, flight.hit[i].y).getDistanceFrom (hover); if (d < b) { b = d; k = i - first; } } if (k >= 0) t = say2 (k); }
    hoverText = t; repaint();
}
juce::String HailstoneMap::getTooltip()
{
    const auto p = hover; static const char* const tips[kViews] = { "When each echo comes. The gold diamond shows where the times come from: here, or the Terrain.", "How loud each echo is.", "The pitch of each echo.", "A filter for each echo.", "Where each echo comes from.", "The ground and the stone: every landing is an echo.", "Take the rhythm of a recording, of the input or of your taps." };
    for (int v = 0; v < kViews; ++v) if (tabRect (v).contains (p)) return tips[v];
    const float y = tabRect (kViews).getY() + 5.0f; if (juce::Rectangle<float> (8, y, 42, 24).contains (p)) return "Throws your sound (dropped or armed) through the echoes."; if (juce::Rectangle<float> (54, y, 42, 24).contains (p)) return "Records the next sound on the track as your sound, for Play and for exporting variations.";
    static const char* const cast[5] = { "Choose a recording.", "Listens to the track: play the rhythm once, then stop for a second.", "Click the rhythm here with the mouse, then stop.", "Count smaller hits too.", "Count only the clear hits." };
    for (int i = 0; i < sideNames().size(); ++i) if (sideKey (i).contains (p)) return shown == vCast ? juce::String (cast[i]) : shown == vTerrain ? juce::String ("A ground to start from. Click again for another one of its kind.") : juce::String ("A shape to start from. Click again for another one of its kind.");
    return {};
}

void HailstoneMap::sideClick (int i)
{
    ++shapeSeed; const auto seed = (uint32_t) (typed.currentSeed() % 1000u) + shapeSeed * 13u; Lanes l = lanes(); Roll r (seed);
    if (shown == vCast)
    {
        if (i == 0) openFile(); else if (i == 1) typed.sendCommand (Dsp::cmdCastArm); else if (i == 2) tap();
        else { castSens = juce::jlimit (0.0, 1.0, castSens + (i == 3 ? 0.15 : -0.15)); if (! castL.empty()) { castHits = hail::castHits (castL, castR, castRate, castSens); applyCast(); } else say ("Load or record a rhythm first."); }
        return;
    }
    if (shown == vTerrain) { float g[kGround]; shapeGround (i, seed, g); for (int k = 0; k < kGround; ++k) set (pGround0 + k, g[k]); return; }
    if (laneTaken()) return;
    if (shown == vTime) { shapePattern (i, seed, l); setLanes (l, true, true, false, false, true); return; }
    if (shown == vPlace)
    {
        for (int k = 0; k < kEchoes; ++k)
        {
            const float u = (float) k / 15.0f; if (i == 0) { l.az[k] = -80.0f + 160.0f * u; l.dist[k] = 1.5f; } else if (i == 1) { l.az[k] = -180.0f + 22.5f * (float) k; l.dist[k] = 1.5f; } else if (i == 2) { l.az[k] = k % 2 ? 80.0f : -80.0f; l.dist[k] = 1.0f + 0.2f * (float) k; } else if (i == 3) { l.az[k] = -10.0f + 60.0f * u; l.dist[k] = std::pow (25.0f, u); } else { l.az[k] = (float) (180.0 * r.bip()); l.dist[k] = (float) (0.8 + 9.0 * r.uni() * r.uni()); }
        }
        setLanes (l, false, false, false, false, true); return;
    }
    for (int k = 0; k < kEchoes; ++k)
    {
        const double u = curveAt (i, k, r);
        if (shown == vLevel) l.level[k] = i == 0 ? 90.0f : (float) (45.0 + 55.0 * u);
        else if (shown == vPitch) l.semi[k] = i == 0 ? 0.0f : (float) std::round (i == 3 ? 12.0 * u : -12.0 + 24.0 * u);
        else l.cut[k] = i == 0 ? 18000.0f : (float) (350.0 * std::pow (45.0, u));
    }
    setLanes (l, false, shown == vLevel, shown == vPitch, shown == vFilter, false);
}

void HailstoneMap::bakeTerrain()
{
    Lanes l = lanes(); double last = 0.0; for (auto& e : pat.e) if (e.on) last = juce::jmax (last, e.t); if (last <= 0.0) { say ("The stone lands nowhere: nothing to copy."); return; }
    const float sp = juce::jmax (0.05f, par[pSpread] * 0.01f), ds = juce::jmax (0.05f, par[pDistance] * 0.01f);
    for (int i = 0; i < kEchoes; ++i) { const auto& e = pat.e[i]; l.time[i] = e.on ? (float) (100.0 * e.t / last) : 100.0f; l.level[i] = e.on ? (float) gainLevel (e.gain) : 0.0f; if (e.on) { l.az[i] = (float) juce::jlimit (-180.0, 180.0, (e.az * 57.29578 - par[pRotate]) / sp); l.dist[i] = (float) (1.0 + (e.dist - 1.0) / ds); } }
    set (pSync, 0.0f); set (pLength, (float) (last * 1000.0)); setLanes (l, true, true, false, false, true); set (pSource, 0.0f); say ("The stone's landings are now drawn echoes: change them as you like.");
}
void HailstoneMap::applyCast()
{
    Lanes l = lanes(); double ms = 0.0; const int n = castPattern (castHits, l, ms);
    if (n == 0) { say ("No rhythm in that: it needs at least two clear hits. Try More Hits."); return; }
    set (pSource, 0.0f); set (pSync, 0.0f); set (pGrid, 0.0f); set (pTighten, 0.0f); set (pCount, 16.0f); set (pLength, (float) ms); setLanes (l, true, true, false, ! castL.empty(), ! castL.empty());
    typed.state->state.setProperty ("castName", castName, nullptr);
    say (juce::String (castHits.size()) + " hits found, " + juce::String (n) + " echoes made over " + juce::String (juce::roundToInt (ms)) + " ms.");
}
void HailstoneMap::castFrom (std::vector<float> l, std::vector<float> r, double rate, const juce::String& name)
{
    castL = std::move (l); castR = std::move (r); castRate = rate; castName = name; castPeaks.assign (300, 0.0f); float top = 1e-6f;
    for (size_t i = 0; i < castL.size(); ++i) { auto& q = castPeaks[juce::jmin ((size_t) 299, i * 300 / juce::jmax ((size_t) 1, castL.size()))]; q = juce::jmax (q, std::abs (castL[i]), std::abs (castR[i])); top = juce::jmax (top, q); } for (auto& q : castPeaks) q /= top;
    castHits = hail::castHits (castL, castR, castRate, castSens); show (vCast); applyCast();
}
void HailstoneMap::castFile (const juce::File& f)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
    if (rd == nullptr || rd->sampleRate < 1000.0 || rd->lengthInSamples < 64) { say ("That file isn't an audio format I can read."); return; }
    const int n = (int) juce::jmin (rd->lengthInSamples, (juce::int64) (20.0 * rd->sampleRate)); juce::AudioBuffer<float> b (2, n); b.clear(); rd->read (&b, 0, n, 0, true, true); if (rd->numChannels < 2) b.copyFrom (1, 0, b, 0, 0, n);
    castFrom ({ b.getReadPointer (0), b.getReadPointer (0) + n }, { b.getReadPointer (1), b.getReadPointer (1) + n }, rd->sampleRate, f.getFileNameWithoutExtension());
}
void HailstoneMap::tap() { taps.add (juce::Time::getMillisecondCounterHiRes()); if (taps.size() > 40) taps.remove (0); }
void HailstoneMap::openFile()
{
    chooser = std::make_unique<juce::FileChooser> ("A recording whose rhythm to take", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a"); juce::Component::SafePointer<HailstoneMap> me (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [me] (const juce::FileChooser& fc) { if (me != nullptr && fc.getResult() != juce::File()) me->castFile (fc.getResult()); });
}
bool HailstoneMap::isInterestedInFileDrag (const juce::StringArray& f) { for (auto& x : f) if (sk::render::isAudioFile (x)) return true; return false; }
void HailstoneMap::filesDropped (const juce::StringArray& f, int x, int)
{
    dropping = false; for (auto& q : f) if (sk::render::isAudioFile (q)) { if (x < getWidth() / 2) castFile (juce::File (q)); else { juce::String err; if (sound.load (juce::File (q), err)) say (sound.name + " is your sound: press Play."); else say (err); } break; } repaint();
}

//==============================================================================
// The SOUND page: your sound, and its variations.
class HailstoneEditor::SoundBox : public juce::Component, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    explicit SoundBox (HailstoneEditor& e) : ed (e) { setTooltip ("Your sound: drop a file here, or click to choose one. Play throws it through the echoes."); }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f); g.setColour (juce::Colour (0xff10171d)); g.fillRoundedRectangle (b, 4.0f); g.setColour (drag || isMouseOver() ? kIce : skc::line); g.drawRoundedRectangle (b, 4.0f, drag ? 2.0f : 1.0f);
        const auto w = b.reduced (10.0f, 24.0f); if (ed.sound.has) { g.setColour (kIce); const auto n = ed.sound.wave.size(); for (size_t i = 0; i < n; ++i) { const float h = juce::jmax (0.6f, juce::jmin (1.0f, ed.sound.wave[i]) * w.getHeight() * 0.5f); g.fillRect (w.getX() + w.getWidth() * (float) i / (float) n, w.getCentreY() - h, juce::jmax (1.0f, w.getWidth() / (float) n * 0.7f), 2 * h); } }
        g.setColour (juce::Colour (0xffe9f1f4)); g.setFont (skc::sans (12.5f)); g.drawFittedText (ed.sound.has ? ed.sound.name : juce::String ("Drop a sound here, or click to choose one"), ed.sound.has ? b.withHeight (22.0f).reduced (10.0f, 0.0f).toNearestInt() : b.reduced (10.0f).toNearestInt(), juce::Justification::centred, 2, 0.8f);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent&) override
    {
        chooser = std::make_unique<juce::FileChooser> ("Your sound", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a"); juce::Component::SafePointer<SoundBox> me (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [me] (const juce::FileChooser& fc) { if (me != nullptr && fc.getResult() != juce::File()) me->take (fc.getResult()); });
    }
    void take (const juce::File& f) { juce::String err; if (! ed.sound.load (f, err)) ed.map.say (err); ed.renders.renderNow(); repaint(); }
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return ed.map.isInterestedInFileDrag (f); }
    void fileDragEnter (const juce::StringArray&, int, int) override { drag = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { drag = false; repaint(); }
    void filesDropped (const juce::StringArray& f, int, int) override { drag = false; for (auto& q : f) if (sk::render::isAudioFile (q)) { take (juce::File (q)); break; } }
private:
    HailstoneEditor& ed; bool drag = false; std::unique_ptr<juce::FileChooser> chooser;
};

class HailstoneEditor::ExportBox : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ExportBox (HailstoneEditor& e) : ed (e) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); setTooltip ("Eight variations of your sound with these settings, each with its own seed, stereo, 24 bit. Drag one tile, or the key under them for all eight, into the DAW or a folder."); }
    void paint (juce::Graphics& g) override
    {
        const auto files = ed.sound.has ? ed.renders.files() : std::vector<juce::File>(); const bool busy = ed.sound.has && ed.renders.busy();
        for (int i = 0; i <= 8; ++i)
        {
            const auto r = tile (i); const bool ready = i < 8 ? (size_t) i < files.size() : ! files.empty(), over = r.contains (getMouseXYRelative().toFloat());
            g.setColour (juce::Colour (0xff10171d)); g.fillRoundedRectangle (r, 4.0f); g.setColour (ready && over ? kIce : skc::line); g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f); g.setColour (juce::Colour (0xffe9f1f4).withAlpha (ready ? 1.0f : 0.5f));
            if (i == 8) { g.setFont (skc::title (14.0f)); g.drawFittedText (! ed.sound.has ? "LOAD OR ARM A SOUND FIRST" : busy && ! ready ? "THROWING ..." : "DRAG ALL EIGHT", r.toNearestInt(), juce::Justification::centred, 1, 0.8f); continue; }
            g.setFont (skc::title (18.0f)); g.drawText (juce::String (i + 1), r.withTrimmedBottom (r.getHeight() * 0.36f), juce::Justification::centredBottom, false);
            g.setFont (skc::sans (11.0f)); g.setColour (juce::Colour (0xff93a7b0)); g.drawText ("seed " + juce::String (sk::rite::variationSeed ((int) (ed.typed.currentSeed() % 9999u) + 1, i)), r.withTrimmedTop (r.getHeight() * 0.64f), juce::Justification::centredTop, false);
        }
    }
    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (going || e.getDistanceFromDragStart() < 6) return; const auto files = ed.sound.has ? ed.renders.files() : std::vector<juce::File>(); std::vector<juce::File> pick; const auto p = e.getMouseDownPosition().toFloat();
        for (int i = 0; i < (int) files.size() && i < 8; ++i) if (tile (8).contains (p) || tile (i).contains (p)) pick.push_back (files[(size_t) i]);
        juce::StringArray paths; for (auto& f : pick) if (f.existsAsFile()) paths.add (f.getFullPathName()); if (paths.isEmpty()) return;
        ed.renders.keep (pick); going = true; juce::Component::SafePointer<ExportBox> me (this); juce::DragAndDropContainer::performExternalDragDropOfFiles (paths, false, this, [me] { if (me != nullptr) me->going = false; });
    }
    void mouseUp (const juce::MouseEvent&) override { going = false; }
private:
    juce::Rectangle<float> tile (int i) const { const float gap = 6.0f, w = ((float) getWidth() - 3 * gap) / 4.0f, h = ((float) getHeight() - 40.0f - 2 * gap) / 2.0f; if (i == 8) return { 0.0f, (float) getHeight() - 38.0f, (float) getWidth(), 38.0f }; return { (w + gap) * (float) (i % 4), (h + gap) * (float) (i / 4), w, h }; }
    HailstoneEditor& ed; bool going = false;
};

//==============================================================================
HailstoneEditor::HailstoneEditor (HailstoneProcessor& p)
    : Editor (p, { "Hail", "stone", "sixteen echoes, thrown by hand",
                   "HAILSTONE", "SIXTEEN ECHOES", { "THROW", "DETAIL", "SOUND" }, sk::ui::Emblem::comet, 3, "BOOK III", 3, 6 }),
      typed (p), sound (p), map (p, sound),
      renders (p, "Hailstone", [held = sound.held, &p] (const sk::rite::ExportSet<HailstoneProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::ExportSet<HailstoneProcessor>::Out& out)
      {
          std::shared_ptr<const std::vector<float>> a; { const juce::ScopedLock sl (held->lock); a = held->audio; } if (a == nullptr || a->empty()) return false;
          const int base = (int) (p.currentSeed() % 9999u) + 1; const double bpm = p.hostBpm.load();
          for (int k = 0; k < 8; ++k) { const int seed = sk::rite::variationSeed (base, k); std::vector<float> L, R; if (! renderVariation (s.params, (unsigned) seed, s.rate, bpm, *a, L, R, &cancel)) return false; out.L.push_back (std::move (L)); out.R.push_back (std::move (R)); out.labels.push_back (juce::String (k + 1).paddedLeft ('0', 2) + " seed " + juce::String (seed)); }
          return true;
      })
{
    setMap (map); setTightRows(); setPosterArtHeight (33);
    sound.refresh();

    const ParamGet pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which) { return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> b) { if (which == 0) artTime (g, b, pv); else if (which == 1) artStone (g, b, pv); else if (which == 2) artSound (g, b, pv); else if (which == 3) artShatter (g, b, pv); else if (which == 4) artPlace (g, b, pv); else artOut (g, b, pv, map.hasView() ? &map.current() : nullptr); }); };

    // a dial and three rows over the card's name: the picture is lower than usual, and everything under it moves up into the room
    auto lift = [] (juce::Component* c, int row) { c->setTopLeftPosition (c->getX(), c->getY() - 10 - 3 * juce::jmax (0, row - 1)); };
    wideCard (0, "THE TIME", "how long, how tight", art (0));
    dLength = dial (0, pLength, "Length"); lift (dLength, 0); lift (row (0, pTighten, "Tighten"), 1); lift (row (0, pTone, "Tone"), 2); lift (row (0, pRepeat, "Repeat"), 3);
    wideCard (0, "THE STONE", "for Terrain, and the ring", art (1));
    dBounce = dial (0, pBounce, "Bounce"); lift (dBounce, 0); rGravity = row (0, pGravity, "Gravity"); lift (rGravity, 1); lift (row (0, pSize, "Stone size"), 2); lift (row (0, pHard, "Hardness"), 3);
    wideCard (0, "THE SURFACE", "what the echoes land on", art (2));
    lift (dial (0, pSurfAmt, "Ring"), 0); lift (row (0, pSurface, "Surface"), 1); lift (row (0, pPitch, "Pitch"), 2); lift (row (0, pFilter, "Filter shift"), 3);
    wideCard (0, "SHATTER", "echoes that break", art (3));
    lift (dial (0, pShatter, "Shatter"), 0); lift (row (0, pPieces, "Pieces"), 1); lift (row (0, pScatter, "Scatter"), 2); lift (row (0, pShards, "Shard pitch"), 3);
    wideCard (0, "THE PLACE", "round you, near and far", art (4));
    lift (dial (0, pSpread, "Spread"), 0); lift (row (0, pRotate, "Rotate"), 1); lift (row (0, pDistance, "Distance"), 2); lift (row (0, pHuman, "Humanise"), 3);
    wideCard (0, "THE OUTPUT", "dry, echoes, level", art (5));
    lift (dial (0, pMix, "Mix"), 0); lift (row (0, pDuck, "Duck"), 1); lift (row (0, pEcho, "Echo level"), 2); lift (row (0, pOutput, "Output"), 3);

    wideCard (1, "TEMPO", "in time with the song");
    toggle (1, pSync, "Tempo sync"); row (1, pDiv, "Lasts"); row (1, pGrid, "Grid"); row (1, pCount, "Echoes"); row (1, pSource, "Times from");
    wideCard (1, "PITCH", "over all sixteen");
    row (1, pPitch, "Pitch"); row (1, pPitchAmt, "Pitch range"); choices (1, pSet, 1, 16);
    wideCard (1, "THE THROW", "for Terrain");
    throwRows = { row (1, pLaunch, "Launch"), row (1, pAngle, "Angle"), row (1, pStartX, "Drop from"), row (1, pStartY, "Height"), toggle (1, pWalls, "Walls"), toggle (1, pSkip, "Skip the fall") };
    wideCard (1, "THE HITS", "what is let in");
    choices (1, pTrigger, 1, 25); row (1, pHitLen, "Hit length"); row (1, pSens, "Sensitivity");
    wideCard (1, "VARIATION", "no two hits the same");
    row (1, pHuman, "Humanise"); toggle (1, pFreeze, "Freeze"); button (1, "RE-ROLL", [this] { typed.reroll(); })->setTooltip ("Another seed: other small changes, other shards.");
    wideCard (1, "LISTENING", "and rendering");
    toggle (1, proc.headphonesParam(), "Headphones"); row (1, proc.lfeParam(), "LFE send"); toggle (1, proc.lockParam(), "Lock"); row (1, pCeiling, "Ceiling");

    wideCard (2, "YOUR SOUND", "for Play and the variations", {}, 2);
    { auto b = std::make_unique<SoundBox> (*this); soundBox = custom (2, std::move (b), 130); }
    button (2, "PLAY", [this] { typed.sendCommand (Dsp::cmdPlay); })->setTooltip ("Throws your sound through the echoes.");
    button (2, "ARM INPUT", [this] { typed.sendCommand (Dsp::cmdArm); })->setTooltip ("Records the next sound on the track as your sound.");
    wideCard (2, "EIGHT VARIATIONS", "the same throw, never the same twice", {}, 4);
    { auto b = std::make_unique<ExportBox> (*this); exportBox = custom (2, std::move (b), 200); }

    enableLightMode();
    finish();
}

HailstoneEditor::~HailstoneEditor() { }

void HailstoneEditor::tick()
{
    // what has nothing to do as it is set is dimmed (it can still be moved)
    const bool stone = typed.getParam (pSource) > 0.5f, sync = typed.getParam (pSync) > 0.5f; const float off = skc::dimmedAlpha (0.4f);
    if (dLength != nullptr) dLength->setAlpha (stone || sync ? off : 1.0f);
    if (dBounce != nullptr) dBounce->setAlpha (stone ? 1.0f : off);
    if (rGravity != nullptr) rGravity->setAlpha (stone ? 1.0f : off);
    for (auto* r : throwRows) r->setAlpha (stone ? 1.0f : off);
    // the tabs of this frame do not call onTab: the SOUND page is open when its tiles can be seen
    const bool open = exportBox != nullptr && exportBox->isShowing(); if (! open) { soundPage = false; return; }
    if (! soundPage) { soundPage = true; sound.refresh(); renders.renderNow(); }
    if (typed.currentSeed() != lastSeed) { lastSeed = typed.currentSeed(); renders.renderNow(); }
    if (sound.has) renders.poll();
    if (soundBox != nullptr) soundBox->repaint();
    exportBox->repaint();
}

void HailstoneEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const bool v = map.hasView(); const auto& w = map.current();
    labels.add ("TIMES FROM"); values.add (typed.getParam (pSource) > 0.5f ? "the falling stone" : "what you drew");
    labels.add ("HITS"); values.add (v ? juce::String (w.hits) : juce::String ("-"));
    labels.add ("SHARDS"); values.add (v ? juce::String (w.shards) : juce::String ("-"));
    rightLabel = "LIMITER"; rightValue = v ? juce::String (std::abs (w.gr) < 0.05f ? 0.0f : w.gr, 1) + " dB" : juce::String ("0.0 dB");
}
