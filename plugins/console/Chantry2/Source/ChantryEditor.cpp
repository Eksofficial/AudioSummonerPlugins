#include "ChantryEditor.h"
#if CHANTRY2_PLATES
 #include "Chantry2Assets.h"
#endif
#include <algorithm>
#include <cmath>

using namespace chy;
using namespace sk::con;

namespace
{
    const char* const kNumerals[kPlaces] = { "I", "II", "III", "IV" };
    constexpr int kCardW = 164, kCardStep = 174, kCardY = 288, kCardH = 252;
    const juce::Rectangle<int> kGlass (30, 72, 840, 200);
}

juce::AudioProcessorEditor* Chantry2Traits::createEditor (sk::SkProcessorBase& p)
{
    sk::con::crt = true;
    setColours (juce::Colour (0xffe0b8ff), juce::Colour (0xffc07bff), juce::Colour (0xff1a1420), juce::Colour (0xffefe4f5), juce::Colour (0xff9a86a8));   // the first Chantry's
    skc::grimoireAccent() = { juce::Colour (0xffe0b8ff), juce::Colour (0xfff4e6ff), juce::Colour (0xffd8d2c4), juce::Colour (0xffc890ff) };
    auto content = std::make_unique<Chantry2Console> (static_cast<Chantry2Processor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), Chantry2Console::kW, Chantry2Console::kH, 0.7f);
}

//==============================================================================
int Chantry2Console::fxAt (int place) const { const int f = juce::roundToInt (typed.getParam (pPlace0 + place)) - 1; return f >= 0 && f < kNumFx ? f : -1; }

std::vector<float> Chantry2Console::values() const { std::vector<float> v ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = typed.getParam (i); return v; }
void Chantry2Console::setAll (const std::vector<float>& v) { for (int i = 0; i < kNumParams; ++i) if (typed.getParam (i) != v[(size_t) i]) typed.setParamFromUi (i, v[(size_t) i]); }

void Chantry2Console::choose (int place, int fx)
{
    if (fx == fxAt (place)) return;
    const float had = typed.getParam (pPlace0 + place);
    if (fx >= 0) for (int k = 0; k < kPlaces; ++k) if (k != place && fxAt (k) == fx) typed.setParamFromUi (pPlace0 + k, had);
    typed.setParamFromUi (pPlace0 + place, (float) (fx + 1));
}

void Chantry2Console::swapPlaces (int a, int b)
{
    if (a == b) return;
    for (int base : { (int) pPlace0, (int) pOn0, (int) pLock0 })
    {
        const float x = typed.getParam (base + a), y = typed.getParam (base + b);
        if (x != y) { typed.setParamFromUi (base + a, y); typed.setParamFromUi (base + b, x); }
    }
}

void Chantry2Console::effectMenu (int place, juce::Component* target)
{
    juce::PopupMenu m; const int cur = fxAt (place);
    auto add = [&] (const char* head, std::initializer_list<int> fx)
    {
        m.addSectionHeader (head);
        for (int f : fx)
        {
            juce::String t (kFxNames[f]);
            for (int k = 0; k < kPlaces; ++k) if (k != place && fxAt (k) == f) t << "  (in " << kNumerals[k] << ", they change places)";
            m.addItem (f + 2, t, true, f == cur);
        }
    };
    add ("SPACE", { fReverb, fShimmer }); add ("TIME", { fEcho, fStutter, fGrains }); add ("COLOUR", { fDirt, fFilter, fSweep }); add ("VOICES AND NOTES", { fChoir, fStrings });
    m.addSeparator(); m.addItem (1, "Empty", true, cur < 0);
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [safe = juce::Component::SafePointer<Chantry2Console> (this), place] (int r) { if (r > 0 && safe != nullptr) safe->choose (place, r - 2); });
}

void Chantry2Console::dice (bool nudgeIt)
{
    const auto cur = values(); auto next = cur;
    const auto seed = (unsigned int) juce::Random::getSystemRandom().nextInt();
    if (nudgeIt) chy::nudge (seed, cur.data(), next.data()); else chy::roll (seed, cur.data(), next.data());
    for (int i = 0; i < kNumParams; ++i) if (sk::rnd::isLocked (typed, i)) next[(size_t) i] = cur[(size_t) i];   // a padlock from a right-click holds here too
    setAll (next);
}

//==============================================================================
juce::Rectangle<float> Chantry2Console::archRect (juce::Rectangle<float> pad, int place) const
{
    const float w = 104.0f, gap = 14.0f, x0 = pad.getCentreX() - (w * 4.0f + gap * 3.0f) * 0.5f;
    return { x0 + (w + gap) * (float) place, pad.getY() + 14.0f, w, pad.getHeight() - 46.0f };
}

// what each effect does to a sound, drawn small; it moves with the sound and grows with the Amount at work
void Chantry2Console::drawPicture (juce::Graphics& g, juce::Rectangle<float> r, int fx, float amount, float level, juce::Colour c) const
{
    const float a = juce::jlimit (0.0f, 1.0f, amount), t = (float) std::fmod (clock, 1000.0), glow = 0.35f + 0.65f * juce::jlimit (0.0f, 1.0f, level), cx = r.getCentreX(), cy = r.getCentreY(), w = r.getWidth(), h = r.getHeight();
    auto wave = [&] (std::function<float (float)> y, float alpha, float thick) { juce::Path p; for (int i = 0; i <= 48; ++i) { const float u = (float) i / 48.0f, yy = cy - h * 0.5f * juce::jlimit (-1.0f, 1.0f, y (u)); if (i == 0) p.startNewSubPath (r.getX() + w * u, yy); else p.lineTo (r.getX() + w * u, yy); } g.setColour (c.withAlpha (juce::jlimit (0.0f, 1.0f, alpha))); g.strokePath (p, juce::PathStrokeType (thick)); };
    switch (fx)
    {
        case fReverb: case fShimmer:
            for (int i = 0; i < 7; ++i)
            {
                const float u = std::fmod ((float) i / 7.0f + t * 0.10f, 1.0f), rr = w * 0.5f * u; if (u > 0.4f + 0.6f * a) continue;
                g.setColour (c.withAlpha (glow * (1.0f - u))); juce::Path p; const float by = r.getBottom() - 4.0f - (fx == fShimmer ? u * h * 0.45f : 0.0f);
                p.addCentredArc (cx, by, rr, rr * 0.9f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true); g.strokePath (p, juce::PathStrokeType (1.4f));
            }
            break;
        case fEcho:
            for (int i = 0; i < 6; ++i) { const float k = std::pow (0.25f + 0.65f * a, (float) i), hh = h * 0.72f * k; g.setColour (c.withAlpha (glow * (0.2f + 0.8f * k))); g.fillRect (r.getX() + w * ((float) i + 0.3f) / 6.0f, cy - hh * 0.5f, 4.0f, hh); }
            break;
        case fStutter:
        {
            const int n = 8, at = (int) std::fmod (t * 4.0f, (float) n);
            for (int i = 0; i < n; ++i) { const bool rep = (float) (i % 4) < 4.0f * a; const float hh = h * (rep ? 0.6f : 0.25f + 0.12f * (float) ((i * 5) % 4)); g.setColour (c.withAlpha (glow * (i == at ? 1.0f : 0.45f))); g.fillRect (r.getX() + w * ((float) i + 0.2f) / (float) n, cy - hh * 0.5f, w / (float) n * 0.6f, hh); }
            break;
        }
        case fGrains:
            for (int i = 0; i < 40; ++i)
            {
                if ((float) i > 6.0f + 34.0f * a) break;
                const float u = std::fmod ((float) i * 0.618f + t * 0.05f, 1.0f), hs = std::sin ((float) i * 78.233f + 1.0f) * 437.585f, v = hs - std::floor (hs), s = 2.0f + 3.0f * std::fmod ((float) i * 0.71f, 1.0f);
                g.setColour (c.withAlpha (glow * (0.35f + 0.65f * std::sin (juce::MathConstants<float>::pi * u)))); g.fillEllipse (r.getX() + w * u - s * 0.5f, r.getY() + h * (0.1f + 0.8f * v) - s * 0.5f, s, s);
            }
            break;
        case fDirt: { const float d = 1.0f + 5.0f * a; wave ([=] (float u) { const float x = std::sin (u * 12.566f + t * 2.0f) * d; return 0.7f * std::sin (std::tanh (x * 0.6f) * 1.5708f * (1.0f + a)); }, glow, 1.6f); break; }
        case fStrings:
            for (int i = 0; i < 7; ++i) { const float x = r.getX() + w * ((float) i + 0.5f) / 7.0f, sw = 3.5f * a * glow * std::sin (t * (9.0f + 2.0f * (float) i)); juce::Path p; p.startNewSubPath (x, r.getY() + 4.0f); p.quadraticTo (x + sw * 2.0f, cy, x, r.getBottom() - 4.0f); g.setColour (c.withAlpha (glow * (0.5f + 0.5f * a))); g.strokePath (p, juce::PathStrokeType (1.4f)); }
            break;
        case fChoir: { const int n = 2 + juce::roundToInt (6.0f * a); for (int i = 0; i < n; ++i) { const float o = ((float) i - (float) (n - 1) * 0.5f) * 0.2f; wave ([=] (float u) { return o + 0.16f * std::sin (u * 9.0f + (float) i * 1.1f + t * (0.8f + 0.13f * (float) i)); }, glow * 0.85f, 1.3f); } break; }
        case fSweep: { const float m = std::sin (t * 0.8f); wave ([=] (float u) { return -0.75f + 1.5f * std::abs (std::cos (u * (6.0f + 5.0f * m))) * (0.3f + 0.7f * a); }, glow, 1.6f); break; }
        case fFilter:
        {
            const int kind = juce::roundToInt (typed.getParam (fxParam (fFilter, oB))); const float hz = typed.getParam (fxParam (fFilter, oA));
            const float f = std::log (hz / 20.0f) / std::log (1000.0f), from = kind == 1 ? 0.0f : 1.0f, x = kind == 2 ? f : from + (f - from) * std::min (1.0f, a * 1.25f);
            wave ([=] (float u) { const float d = (u - x) * 7.0f, lo = d > 0.0f ? 0.45f - d * 0.9f : 0.45f, hi = d < 0.0f ? 0.45f + d * 0.9f : 0.45f; const float y = kind == 0 ? lo : (kind == 1 ? hi : 0.45f - std::abs (d) * 0.6f * a); return y + 0.4f * a * std::exp (-d * d * 3.0f); }, glow, 1.8f);
            break;
        }
        default: break;
    }
}

void Chantry2Console::drawRow (juce::Graphics& g, juce::Rectangle<float> pad)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const auto a0 = archRect (pad, 0), a3 = archRect (pad, 3); const float y = a0.getCentreY();
    auto trace = [&] (juce::Rectangle<float> r, const std::array<float, 48>& v, const char* name)
    {
        const float bw = r.getWidth() / (float) v.size(); g.setColour (lit.withAlpha (0.8f));
        for (size_t i = 0; i < v.size(); ++i) { const float hh = juce::jmax (1.0f, r.getHeight() * v[i]); g.fillRect (r.getX() + bw * (float) i, r.getCentreY() - hh * 0.5f, juce::jmax (1.0f, bw - 0.4f), hh); }
        g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText (name, juce::Rectangle<float> (r.getX(), pad.getBottom() - 26.0f, r.getWidth(), 12.0f), juce::Justification::centred, false);
    };
    trace ({ pad.getX() + 8.0f, y - 40.0f, a0.getX() - pad.getX() - 20.0f, 80.0f }, inTrace, "IN");
    trace ({ a3.getRight() + 12.0f, y - 40.0f, pad.getRight() - a3.getRight() - 20.0f, 80.0f }, outTrace, "OUT");
    g.setColour (kTextDim.withAlpha (0.35f)); g.fillRect (a0.getX() - 8.0f, y, a3.getRight() - a0.getX() + 16.0f, 1.0f);

    for (int k = 0; k < kPlaces; ++k)
    {
        auto r = archRect (pad, k); const int f = fxAt (k); const bool on = f >= 0 && placeOn (k), target = dragFrom >= 0 && dragTo == k && dragTo != dragFrom;
        if (dragFrom == k) r = r.translated (dragX, 0.0f);
        const auto edge = target ? kText : (on ? lit : kTextDim);
        juce::Path arch; const float rad = r.getWidth() * 0.5f;
        arch.startNewSubPath (r.getX(), r.getBottom()); arch.lineTo (r.getX(), r.getY() + rad); arch.addCentredArc (r.getCentreX(), r.getY() + rad, rad, rad, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, false); arch.lineTo (r.getRight(), r.getBottom()); arch.closeSubPath();
        g.setColour (kScreen); g.fillPath (arch); g.setColour (lit.withAlpha (on ? 0.07f : 0.02f)); g.fillPath (arch);
        g.setColour (edge.withAlpha (on || target ? 0.9f : 0.4f)); g.strokePath (arch, juce::PathStrokeType (target ? 2.2f : 1.3f));
        const float amt = ! on ? 0.0f : (haveView ? (view.fx[(size_t) k] == f ? view.amount[(size_t) k] : 0.0f) : typed.getParam (fxParam (f, oAmount)) * typed.getParam (pIntensity) * 1.0e-4f), lv = haveView ? view.level[(size_t) k] : 0.0f;
        const auto pic = r.reduced (12.0f, 0.0f).withTrimmedTop (rad * 0.55f).withTrimmedBottom (12.0f);
        if (f >= 0) { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (arch); drawPicture (g, pic, f, amt, lv, on ? lit : kTextDim.withAlpha (0.5f)); }
        else { g.setColour (kTextDim.withAlpha (0.6f)); g.setFont (mono (8.5f)); g.drawText ("EMPTY", pic, juce::Justification::centred, false); }
        // how much of it is at work now, along the foot of the arch: it moves when the effect moves
        g.setColour (kTextDim.withAlpha (0.25f)); g.fillRect (r.getX() + 8.0f, r.getBottom() - 6.0f, r.getWidth() - 16.0f, 2.0f);
        g.setColour (lit.withAlpha (0.9f)); g.fillRect (r.getX() + 8.0f, r.getBottom() - 6.0f, (r.getWidth() - 16.0f) * juce::jlimit (0.0f, 1.0f, amt), 2.0f);
        g.setColour (on ? kText : kTextDim.withAlpha (0.7f)); g.setFont (mono (10.0f));
        g.drawText (juce::String (kNumerals[k]) + "  " + (f >= 0 ? juce::String (kFxNames[f]).toUpperCase() : juce::String ("EMPTY")) + (f >= 0 && ! placeOn (k) ? " . OFF" : ""), juce::Rectangle<float> (r.getX() - 6.0f, pad.getBottom() - 29.0f, r.getWidth() + 12.0f, 13.0f), juce::Justification::centred, false);
    }
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    const auto u = use();
    const char* const say = u.journey() ? "THE JOURNEY ON THE EXTRAS PAGE IS MOVING THE INTENSITY" : typed.getParam (pIntensity) <= 0.0f ? "INTENSITY IS AT 0, SO YOU HEAR ONLY YOUR OWN SOUND" : "DRAG AN ARCH TO CHANGE THE ORDER . CLICK IT TO SWITCH IT OFF OR ON";
    g.drawText (say, pad.withTrimmedTop (pad.getHeight() - 14.0f), juce::Justification::centred, false);
}

//==============================================================================
// EXTRAS: what the Low Cut and High Cut keep of the effects, the first echoes, and the journey
void Chantry2Console::drawTone (juce::Graphics& g, juce::Rectangle<float> r) const
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    sk::game::title (g, r, "WHAT THE EFFECTS KEEP");
    const auto a = r.reduced (12.0f, 0.0f).withTrimmedTop (30.0f).withTrimmedBottom (18.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    g.setColour (kTextDim.withAlpha (0.25f));
    g.setFont (mono (8.0f));
    static const char* const mark[3] = { "100", "1k", "10k" };
    for (int i = 0; i < 3; ++i)
    {
        const float x = a.getX() + a.getWidth() * std::log (5.0f * std::pow (10.0f, (float) i)) / std::log (1000.0f);
        g.setColour (kTextDim.withAlpha (0.25f)); g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
        g.setColour (kTextDim); g.drawText (mark[i], juce::Rectangle<float> (x - 20.0f, a.getBottom() + 2.0f, 40.0f, 11.0f), juce::Justification::centred, false);
    }
    const float lc = typed.getParam (pLowCut), hc = typed.getParam (pHighCut);
    sk::game::curve (g, a, [&] (float x)
    {
        const float hz = 20.0f * std::pow (1000.0f, x); float h = 1.0f;
        if (lc > 20.5f)    { const float q = (hz / lc) * (hz / lc); h *= q / std::sqrt (1.0f + q * q); }
        if (hc < 19999.0f) { const float q = (hz / hc) * (hz / hc); h *= 1.0f / std::sqrt (1.0f + q * q); }
        return 1.0f + juce::jlimit (-36.0f, 0.0f, 20.0f * std::log10 (std::max (1.0e-6f, h))) / 36.0f;
    }, lit, 2.0f);
    g.setColour (kTextDim); g.drawText ("0 dB", a.reduced (4.0f, 2.0f), juce::Justification::topRight, false);
    g.drawText ("-36 dB", a.reduced (4.0f, 2.0f), juce::Justification::bottomRight, false);
}

void Chantry2Console::drawEarly (juce::Graphics& g, juce::Rectangle<float> r) const
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    sk::game::title (g, r, "THE FIRST ECHOES");
    const auto a = r.reduced (12.0f, 0.0f).withTrimmedTop (30.0f).withTrimmedBottom (18.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    static const float tm[6] = { 7.3f, 13.1f, 19.9f, 29.3f, 41.7f, 53.9f }, tg[6] = { 0.7f, 0.6f, 0.5f, 0.4f, 0.3f, 0.25f };
    const float er = typed.getParam (pEarly) * 0.01f, dif = typed.getParam (pDiffuse) * 0.01f, mid = a.getCentreY(), half = a.getHeight() * 0.45f;
    g.setColour (kText); g.fillRect (a.getX() + 6.0f, mid - half, 3.0f, half * 2.0f);      // your sound
    for (int t = 0; t < 6; ++t)
    {
        const float x = a.getX() + 9.0f + (a.getWidth() - 24.0f) * tm[t] / 60.0f, hh = juce::jmax (1.5f, half * tg[t] * 1.4f * er), side = (t & 1) ? 1.0f : -1.0f;
        for (int k = 3; k >= 1; --k) if (dif > 0.01f) { g.setColour (lit.withAlpha (0.10f * dif)); g.fillRect (x - 2.0f - 3.0f * (float) k * dif, side < 0 ? mid - hh : mid, 4.0f + 6.0f * (float) k * dif, hh); }
        g.setColour (lit.withAlpha (er > 0.0f ? 0.9f : 0.3f)); g.fillRect (x - 2.0f, side < 0 ? mid - hh : mid, 4.0f, hh);
    }
    g.setColour (kTextDim.withAlpha (0.4f)); g.fillRect (a.getX(), mid, a.getWidth(), 1.0f);
    g.setFont (mono (8.0f)); g.setColour (kTextDim);
    g.drawText ("L", a.reduced (4.0f, 2.0f), juce::Justification::topRight, false); g.drawText ("R", a.reduced (4.0f, 2.0f), juce::Justification::bottomRight, false);
    g.drawText ("0", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.drawText ("60 MS", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredRight, false);
}

void Chantry2Console::drawJourney (juce::Graphics& g, juce::Rectangle<float> r) const
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const int mode = juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pJMode)));
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> INTENSITY . " + juce::String (mode == 0 ? "THE JOURNEY IS OFF" : mode == 1 ? "STARTS ON PLAY" : "STARTS ON EACH NOTE"), r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const auto a = r.reduced (12.0f, 22.0f).withTrimmedBottom (2.0f).withTrimmedRight (22.0f);
    for (int i = 0; i <= 4; ++i)
    {
        const float y = a.getBottom() - a.getHeight() * (float) i / 4.0f;
        g.setColour (kTextDim.withAlpha (0.18f)); g.fillRect (a.getX(), y, a.getWidth(), 1.0f);
    }
    const float from = typed.getParam (pJFrom), to = typed.getParam (pJTo), cv = typed.getParam (pJCurve) * 0.01f;
    auto Y = [&] (float d) { return a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, d / 100.0f); };
    juce::Path p;
    for (int i = 0; i <= 60; ++i) { const float u = (float) i / 60.0f, e = std::pow (u, std::exp ((0.5f - cv) * 2.0f)), x = a.getX() + a.getWidth() * u, y = Y (from + (to - from) * e); if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y); }
    g.setColour (mode == 0 ? kTextDim : lit); g.strokePath (p, juce::PathStrokeType (1.8f));
    const float u = haveView && view.journeyOn ? view.journey : 0.0f, now = haveView ? view.intensity : typed.getParam (pIntensity);
    const float xx = mode == 0 ? a.getX() + 4.0f : a.getX() + a.getWidth() * u;
    if (mode != 0) { g.setColour (kText.withAlpha (0.5f)); g.fillRect (xx - 0.5f, a.getY(), 1.0f, a.getHeight()); }
    sk::slate::halo (g, { xx, Y (now) }, 12.0f, lit, 0.5f); g.setColour (lit); g.fillEllipse (xx - 4.0f, Y (now) - 4.0f, 8.0f, 8.0f);
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("100", a.withX (a.getRight() + 4.0f).withWidth (24.0f).translated (0.0f, -4.0f), juce::Justification::topLeft, false); g.drawText ("0", a.withX (a.getRight() + 4.0f).withWidth (24.0f).translated (0.0f, 4.0f), juce::Justification::bottomLeft, false);   // beside the picture, clear of the line
    g.drawText (juce::String (juce::roundToInt (typed.getParam (pJBars))) + " BARS", a.reduced (3.0f, 1.0f), juce::Justification::bottomRight, false);
}

//==============================================================================
// GAME: the crowd and the menace (the first Chantry's page)
namespace
{
    const juce::Colour kFriendly (0xff7fe0c0), kMenace (0xffff6a5a);
}

void Chantry2Console::drawCrowd (juce::Graphics& g, juce::Rectangle<float> r) const
{
    using namespace sk::game;
    title (g, r, "THE CROWD ROUND YOU");
    const float t = now(), men = haveView ? view.menace : 0.0f;
    const auto col = kFriendly.interpolatedWith (kMenace, men);
    const juce::Point<float> c (r.getCentreX(), r.getCentreY() + 8.0f); const float R = std::min (r.getWidth() * 0.5f - 24.0f, r.getHeight() * 0.5f - 22.0f);
    g.setColour (kTextDim.withAlpha (0.22f));
    for (float f : { 0.4f, 0.7f, 1.0f }) g.drawEllipse (c.x - R * f, c.y - R * f, R * 2 * f, R * 2 * f, 1.0f);
    g.drawLine (c.x, c.y - R - 6, c.x, c.y + R + 6, 1.0f); g.drawLine (c.x - R - 6, c.y, c.x + R + 6, c.y, 1.0f);
    const float cn = haveView ? view.crowdN : 0.0f;
    for (int q = 0; q < 16; ++q)
    {
        const float on = juce::jlimit (0.0f, 1.0f, cn - (float) q), lv = haveView ? view.crowdLvl[(size_t) q] : 0.0f, ang = haveView ? view.crowdAng[(size_t) q] : std::fmod (28.6f + 137.5f * (float) q, 360.0f);
        const float rad = R * (0.62f + 0.3f * std::fmod ((float) q * 0.37f, 1.0f));
        const float tr = men * 3.5f;                                                                 // they shake as the menace rises
        const float a = juce::degreesToRadians (ang);
        const juce::Point<float> p (c.x + std::sin (a) * rad + tr * std::sin (t * 23.0f + (float) q * 1.7f), c.y - std::cos (a) * rad + tr * std::cos (t * 19.0f + (float) q * 2.3f));
        if (on < 0.02f) { g.setColour (kTextDim.withAlpha (0.25f)); g.drawEllipse (p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f, 1.0f); continue; }
        g.setColour (col.withAlpha (0.12f * on)); g.drawLine (p.x, p.y, c.x, c.y, 1.0f);
        const float rr = 4.0f + 7.0f * lv, ph = std::fmod (t * (0.5f + 0.5f * men) + (float) q * 0.13f, 1.0f);
        g.setColour (col.withAlpha (0.4f * (1.0f - ph) * on)); g.drawEllipse (p.x - rr - 9.0f * ph, p.y - rr - 9.0f * ph, (rr + 9.0f * ph) * 2.0f, (rr + 9.0f * ph) * 2.0f, 1.0f);
        sk::slate::halo (g, p, rr + 5.0f, col, 0.15f + 0.5f * lv);
        g.setColour (col.withAlpha (0.35f + 0.65f * on)); g.fillEllipse (p.x - rr * 0.6f, p.y - rr * 0.6f, rr * 1.2f, rr * 1.2f);
    }
    g.setColour (kText); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText (juce::String (juce::roundToInt (cn)) + " VOICES", r.withTrimmedTop (r.getHeight() - 14.0f).withTrimmedLeft (10.0f), juce::Justification::centredLeft, false);
    g.setColour (col); g.drawText ("MENACE " + juce::String (juce::roundToInt (men * 100.0f)) + "%", r.withTrimmedTop (r.getHeight() - 14.0f).withTrimmedRight (10.0f), juce::Justification::centredRight, false);
}

void Chantry2Console::drawVoice (juce::Graphics& g, juce::Rectangle<float> r) const
{
    using namespace sk::game;
    title (g, r, "WHAT ONE VOICE SOUNDS LIKE");
    const auto a = r.reduced (12.0f, 0.0f).withTrimmedTop (30.0f).withTrimmedBottom (18.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 6, 4);
    struct Cfg { float hp, lp, drive; };
    static const Cfg cf[4] = { { 900.0f, 7500.0f, 1.0f }, { 150.0f, 5000.0f, 1.0f }, { 90.0f, 2800.0f, 1.5f }, { 1800.0f, 9000.0f, 1.0f } };
    const int ty = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pCrowdType))); const float m = typed.getParam (pMenace) * 0.01f;
    const float hp = cf[ty].hp * (ty == 2 ? 1.0f - 0.3f * m : 1.0f), lp = cf[ty].lp * (ty == 3 ? 1.0f + 0.3f * m : 1.0f - 0.55f * m), drive = cf[ty].drive + 4.0f * m;
    auto fx = [&] (float f) { return a.getX() + a.getWidth() * (std::log (f) - std::log (20.0f)) / (std::log (20000.0f) - std::log (20.0f)); };
    auto yd = [&] (float d) { return a.getBottom() - a.getHeight() * (juce::jlimit (-48.0f, 6.0f, d) + 48.0f) / 54.0f; };
    auto resp = [&] (float f) { const float h = f / hp, l = f / lp; const float mh = h / std::sqrt (1.0f + h * h), ml = 1.0f / (1.0f + l * l); return 20.0f * std::log10 (std::max (1.0e-4f, mh * ml)); };
    const auto col = kFriendly.interpolatedWith (kMenace, m);
    juce::Path p, fill;
    for (int k = 0; k <= 80; ++k) { const float f = 20.0f * std::pow (1000.0f, (float) k / 80.0f), x = fx (f), y = yd (resp (f)); if (k == 0) { p.startNewSubPath (x, y); fill.startNewSubPath (x, a.getBottom()); fill.lineTo (x, y); } else { p.lineTo (x, y); fill.lineTo (x, y); } }
    fill.lineTo (a.getRight(), a.getBottom()); fill.closeSubPath();
    g.setColour (col.withAlpha (0.18f)); g.fillPath (fill); g.setColour (col); g.strokePath (p, juce::PathStrokeType (1.8f));
    // the grit: a squashed sine (the drive), drawn small
    const auto w = juce::Rectangle<float> (a.getRight() - 62.0f, a.getY() + 4.0f, 56.0f, 28.0f);
    juce::Path sp; for (int k = 0; k <= 40; ++k) { const float u = (float) k / 40.0f, y = std::tanh (std::sin (u * 6.2832f * 1.5f) * drive * 0.8f) / std::tanh (drive * 0.8f); const float x = w.getX() + w.getWidth() * u, yy = w.getCentreY() - w.getHeight() * 0.5f * y; if (k == 0) sp.startNewSubPath (x, yy); else sp.lineTo (x, yy); }
    g.setColour (kTextDim.withAlpha (0.4f)); g.drawRect (w, 1.0f); g.setColour (col); g.strokePath (sp, juce::PathStrokeType (1.4f));
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("20", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.drawText ("20K", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredRight, false);
    g.drawText ("GRIT x" + juce::String (drive, 1), a.withTrimmedTop (a.getHeight() - 11.0f).withTrimmedLeft (3.0f), juce::Justification::bottomLeft, false);
}

void Chantry2Console::drawTrace (juce::Graphics& g, juce::Rectangle<float> r) const
{
    using namespace sk::game;
    title (g, r, "THE LAST 8 SECONDS");
    const auto a = r.reduced (14.0f, 30.0f).withTrimmedBottom (16.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 8, 4);
    const int n = (int) trCrowd.size(); if (n < 2) return;
    auto xat = [&] (int i) { return a.getRight() - a.getWidth() * (float) (n - 1 - i) / 240.0f; };
    // the crowd's loudness as a filled body, the voices as a stair, the menace as a red line
    juce::Path body; body.startNewSubPath (xat (0), a.getBottom());
    for (int i = 0; i < n; ++i) body.lineTo (xat (i), a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, trOut[(size_t) i]));
    body.lineTo (xat (n - 1), a.getBottom()); body.closeSubPath();
    g.setColour (kFriendly.withAlpha (0.25f)); g.fillPath (body);
    juce::Path st, mn;
    for (int i = 0; i < n; ++i) { const float x = xat (i), ys = a.getBottom() - a.getHeight() * trCrowd[(size_t) i] / 16.0f, ym = a.getBottom() - a.getHeight() * trMenace[(size_t) i]; if (i == 0) { st.startNewSubPath (x, ys); mn.startNewSubPath (x, ym); } else { st.lineTo (x, ys); mn.lineTo (x, ym); } }
    g.setColour (kFriendly); g.strokePath (st, juce::PathStrokeType (1.6f)); g.setColour (kMenace); g.strokePath (mn, juce::PathStrokeType (1.8f));
    g.setFont (mono (8.5f)); g.setColour (kFriendly); g.drawText ("VOICES", a.withHeight (12.0f).translated (4.0f, 2.0f), juce::Justification::topLeft, false);
    g.setColour (kMenace); g.drawText ("MENACE", a.withHeight (12.0f).translated (58.0f, 2.0f), juce::Justification::topLeft, false);
    g.setColour (kTextDim); g.drawText ("-8 S", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredLeft, false); g.drawText ("NOW", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredRight, false);
}

//==============================================================================
void Chantry2Console::tick()
{
    clock += 1.0 / 30.0;
    if (crowdKey != nullptr) { const bool want = getPage() == 2 && typed.getParam (pCrowd) < 0.5f; if (crowdKey->isVisible() != want) crowdKey->setVisible (want); }
    if (typed.copyView (view)) haveView = true;
    std::rotate (inTrace.begin(), inTrace.begin() + 1, inTrace.end()); std::rotate (outTrace.begin(), outTrace.begin() + 1, outTrace.end());
    inTrace.back() = haveView ? view.inLevel : 0.0f; outTrace.back() = haveView ? view.outLevel : 0.0f;
    { float m8[8]; const int mk = typed.copyMeters (m8); float w8[8]; typed.copyWetMeters (w8); meters.update (m8, mk, w8); }
    if (haveView) { for (auto* v : { &trCrowd, &trMenace, &trOut }) if (v->size() >= 240) v->erase (v->begin()); trCrowd.push_back (view.crowdN); trMenace.push_back (view.menace); trOut.push_back (view.crowdOut); }
    if (getPage() != 0) repaint();
    auto put = [] (Key* k, const juce::String& t) { if (k != nullptr && k->text != t) { k->text = t; k->repaint(); } };
    { const int j = juce::roundToInt (typed.getParam (pJMode)); put (journeyKey, j == 0 ? "OFF" : j == 1 ? "STARTS ON PLAY" : "STARTS ON EACH NOTE"); }
    const auto u = use();
    for (int k = 0; k < kPlaces; ++k)
    {
        const int f = fxAt (k);
        put (fxKeys[(size_t) k], (f >= 0 ? juce::String (kFxNames[f]).toUpperCase() : juce::String ("EMPTY")) + "  ...");
        const int mv = f < 0 ? 0 : juce::jlimit (0, 3, u.move (k));
        put (moveKeys[(size_t) k], f < 0 ? juce::String ("-") : mv == mFollows || (mv == mAnswers && ! u.before (k)) ? juce::String ("FOLLOWS") : juce::String (kMoveNames[mv]).toUpperCase());   // (with no effect before it, Answers hears your sound: it follows)
    }
}

//==============================================================================
Chantry2Console::Chantry2Console (Chantry2Processor& p) : Console (p, "Chantry", "Four effects in a row", kW, kH), typed (p)
{
    // the dice on the glass take RND's place, and UNDO at the foot takes everything back, so the preset's name gets RND's room
    randKey.setVisible (false);
    nextKey.setBounds (476, 20, 32, 28); presetScreen.setBounds (272, 19, 200, 30);

    //==========================================================================
    // the glass: KEY, SCALE, BREATH | ROLL, NUDGE, DISTANCE; the row in the middle
    panel ({ 20, 64, 860, 216 });
    glass (kGlass, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawRow (g, pad); });
    // each is greyed while nothing uses it, and its foot says what would
    auto cell = [this] (int row, const char* top, int param, std::function<bool()> used, const char* needs)
    {
        choiceCell (cellRect (kGlass, false, row), top, param, [used] { return ! used(); });
        glassCells.back().bot = [used] { return juce::String (used() ? "CLICK TO CHOOSE" : ""); };
        GlassCell why; why.r = cellRect (kGlass, false, row); why.bot = [used, needs] { return juce::String (used() ? "" : needs); }; addCell (std::move (why), false);   // the reason stays readable
    };
    cell (0, "KEY", pKey, [this] { return use().key(); }, "STRINGS ONLY");
    cell (1, "SCALE", pScale, [this] { return use().scale(); }, "STRINGS OR HARMONY");
    cell (2, "BREATHES EVERY", pBreath, [this] { return use().breath(); }, "FOR MOVE: BREATHES");
    actionCell (cellRect (kGlass, true, 0), "DICE", [] { return juce::String ("ROLL"); }, [] { return juce::String ("NEW EFFECTS"); }, [] { return true; }, [this] { dice (false); }, "Rolls new effects into every place whose DICE LOCK is off. UNDO at the foot takes it back.");
    actionCell (cellRect (kGlass, true, 1), "DICE", [] { return juce::String ("NUDGE"); }, [] { return juce::String ("SMALL CHANGES"); }, [] { return true; }, [this] { dice (true); }, "Keeps the effects and moves their dials a little: a variation of the same sound, for takes that should not repeat. UNDO at the foot takes it back.");
    valueCell (cellRect (kGlass, true, 2), "DISTANCE", pGDist)->rnd = false;
    const auto padW = padRect (kGlass).toFloat();
    for (int k = 0; k < kPlaces; ++k)
    {
        auto* h = glassHit (archRect (padW, k).toNearestInt());
        h->hover = false; h->rnd = false;
        h->setTooltip ("Drag it along the row to change the order of the effects. Click it to switch it off or on.");
        h->onDown = [this, k] (const juce::MouseEvent&) { dragFrom = k; dragTo = k; dragX = 0.0f; };
        h->onDrag = [this, k, padW] (const juce::MouseEvent& e)
        {
            dragX = (float) e.getDistanceFromDragStartX(); const float x = archRect (padW, k).getCentreX() + dragX; int best = k; float d = 1.0e9f;
            for (int j = 0; j < kPlaces; ++j) { const float q = std::abs (archRect (padW, j).getCentreX() - x); if (q < d) { d = q; best = j; } }
            dragTo = best;
        };
        h->onUp = [this, k] (const juce::MouseEvent& e)
        {
            const int to = dragTo; dragFrom = dragTo = -1; dragX = 0.0f;
            if (e.mouseWasDraggedSinceMouseDown()) { if (to >= 0 && to != k) swapPlaces (k, to); }
            else if (fxAt (k) >= 0) flip (typed.info (pOn0 + k).id);
        };
    }

    //==========================================================================
    // a card for each place
    for (int k = 0; k < kPlaces; ++k)
    {
        const int x = 20 + kCardStep * k, y = kCardY;
        card (juce::Rectangle<int> (x, y, kCardW, kCardH).toFloat(), kNumerals[k]);
        auto* lk = key ("DICE LOCK", { x + 46, y + 5, 68, 18 }, 7.5f, [this, k] { return typed.getParam (pLock0 + k) > 0.5f; }, [this, k] { flip (typed.info (pLock0 + k).id); }, typed.paramHelp (pLock0 + k)); juce::ignoreUnused (lk);
        auto* onKey = key ("ON", { x + 118, y + 5, 38, 18 }, 7.5f, [this, k] { return fxAt (k) >= 0 && placeOn (k); }, [this, k] { flip (typed.info (pOn0 + k).id); }, typed.paramHelp (pOn0 + k));
        onKey->enabledIf = [this, k] { return fxAt (k) >= 0; };
        fxKeys[(size_t) k] = key ({}, { x + 8, y + 27, 148, 26 }, 11.0f, [] { return false; }, [this, k] { effectMenu (k, fxKeys[(size_t) k]); }, typed.paramHelp (pPlace0 + k));
        auto one = [this, k] (int o, const char* nm, juce::Rectangle<int> b, std::function<juce::String()> lbl)
        {
            auto* d = dial (fxParam (std::max (0, fxAt (k)), o), nm, b);
            d->pick = [this, k, o] { const int f = fxAt (k); return f < 0 ? -1 : fxParam (f, o); };
            d->pickLabel = std::move (lbl); d->enabledIf = [this, k] { return fxAt (k) >= 0; }; d->greyOn = [this, k, o] { const auto u = use(); return o == oAmount ? ! u.amount (k) : ! u.plays (k); };
            return d;
        };
        one (oAmount, "Amount", { x + 32, y + 57, 100, 88 }, [] { return juce::String ("Amount"); });
        for (int o : { (int) oA, (int) oB })
        {
            auto lbl = [this, k, o] { const int f = fxAt (k); return juce::String (f < 0 ? "-" : kDialNames[f][o - oA]); };
            one (o, "-", { o == oA ? x + 8 : x + 84, y + 151, 72, 68 }, lbl);
        }
        moveKeys[(size_t) k] = key ({}, { x + 8, y + 222, 92, 24 }, 8.5f, [] { return false; }, [this, k]
        {
            const int f = fxAt (k); if (f < 0) return; const int prm = fxParam (f, oMove), cur = juce::roundToInt (typed.getParam (prm));
            const juce::Component::SafePointer<Chantry2Console> safe (this);  // taken here: MSVC reads `this` in an init-capture of a nested lambda as the lambda itself
            juce::PopupMenu m; m.addSectionHeader ("WHAT MOVES THE AMOUNT");
            static const char* const say[4] = { "Still: nothing moves it", "Breathes: a slow rise and fall, in time with the song", "Follows the sound: more when your sound is loud", "Answers: more when the effect before it is loud" };
            const bool before = use().before (k); const int shown = cur == mAnswers && ! before ? (int) mFollows : cur;
            for (int i = 0; i < 4; ++i) m.addItem (i + 1, i == mAnswers && ! before ? "Answers: needs an effect before this one" : say[i], i != mAnswers || before, i == shown);
            m.setLookAndFeel (&getLookAndFeel());
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (moveKeys[(size_t) k]), [safe, prm] (int r) { if (r > 0 && safe != nullptr) safe->typed.setParamFromUi (prm, (float) (r - 1)); });
        }, typed.paramHelp (fxParam (0, oMove)));
        moveKeys[(size_t) k]->dimIf = [this, k] { return ! use().plays (k); };
        moveKeys[(size_t) k]->prefix = "MOVE: ";                                   // the key alone said only STILL
        // how far it moves: a small value window beside the key
        auto amtIdx = [this, k] { const int f = fxAt (k); return fxParam (f < 0 ? 0 : f, oMoveAmt); };
        screen ({ x + 104, y + 223, 52, 22 }, [this, k, amtIdx] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            const bool used = use().moves (k); const float v = typed.getParam (amtIdx());
            if (used) { g.setColour ((dark ? sk::slate::emberHi : kLit).withAlpha (0.18f)); g.fillRect (r.withWidth (r.getWidth() * v * 0.01f)); }
            g.setColour (used ? kText : kTextDim.withAlpha (0.5f)); g.setFont (mono (9.0f)); g.drawText (used ? juce::String (juce::roundToInt (v)) + " %" : juce::String ("-"), r, juce::Justification::centred, false);
        });
        auto* h = glassHit ({ x + 104, y + 223, 52, 22 }); makeValue (h, amtIdx); h->rnd = false;
        h->setTooltip (juce::String (typed.paramHelp (fxParam (0, oMoveAmt))) + " Drag up and down; double-click resets.");
    }

    //==========================================================================
    // all four together
    {
        const int x = 20 + kCardStep * 4, y = kCardY;
        card (juce::Rectangle<int> (x, y, kCardW, kCardH).toFloat(), "ALL FOUR");
        auto* in = dial (pIntensity, "Intensity", { x + 14, y + 26, 136, 126 });
        in->greyOn = [this] { return ! use().intensity(); };
        in->pick = [] { return (int) pIntensity; }; in->pickLabel = [this] { return juce::String (use().journey() ? "Moved by the Journey" : "Intensity"); };
        in->shownValue = [this] { return use().journey() && haveView ? view.intensity : typed.getParam (pIntensity); };      // while the Journey moves it, the dial shows where it is
        in->valueText = [this, in] { return skc::formatValue (typed.info (pIntensity), in->shownValue()); };
        dial (pDuck, "Duck", { x + 32, y + 156, 100, 88 })->greyOn = [this] { return ! use().duck(); };
    }
    // the foot: the Ceiling and the Output
    footFaders (-1, pOutput, 548, 80);
    undoKeys ({ 366, 556, 52, 24 }, { 422, 556, 52, 24 });
    abKeys ({ 480, 556, 26, 24 }, { 508, 556, 26, 24 });
    fader (pCeiling, "CEILING", { 32, 552, 328, 32 }, 56.0f)->rnd = false;

    //==========================================================================
    // EXTRAS. The glass: Low Cut, High Cut, Rear | Early, Diffusion, Duck release; what the effects keep and the first echoes. Under it the journey.
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    beginPage (1);
    {
        const juce::Rectangle<int> G (30, 72, 840, 264);
        panel ({ 20, 64, 860, 280 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            const float split = pad.getWidth() * 0.5f;
            drawTone (g, pad.withWidth (split).reduced (2.0f, 2.0f));
            g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect (pad.getX() + split, pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawEarly (g, pad.withTrimmedLeft (split + 1.0f).reduced (2.0f, 2.0f));
        });
        valueCell (cellRect (G, false, 0), "LOW CUT", pLowCut, [this] { return ! use().tone(); });
        valueCell (cellRect (G, false, 1), "HIGH CUT", pHighCut, [this] { return ! use().tone(); });
        valueCell (cellRect (G, false, 2), "REAR (SURROUND)", pRearLvl, [this] { return typed.getTotalNumOutputChannels() < 6; });
        valueCell (cellRect (G, true, 0), "FIRST ECHOES", pEarly);
        valueCell (cellRect (G, true, 1), "DIFFUSION", pDiffuse, [this] { return ! use().anyPlays(); });
        valueCell (cellRect (G, true, 2), "DUCK RELEASE", pDuckRel, [this] { return ! use().duckRelease(); });
    }
    card ({ 20, 352, 860, 188 }, "THE JOURNEY: INTENSITY THAT MOVES BY ITSELF");
    screen ({ 28, 374, 462, 158 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawJourney (g, r); });
    journeyKey = key ({}, { 502, 376, 366, 28 }, 9.5f, [this] { return use().journey(); }, [this]
    {
        juce::PopupMenu m; const int cur = juce::roundToInt (typed.getParam (pJMode)); const juce::Component::SafePointer<Chantry2Console> safe (this);
        static const char* const say[3] = { "Off: the Intensity dial sets it", "Starts on Play: when the song starts", "Starts on each note: at each new note or hit in your sound" };
        for (int i = 0; i < 3; ++i) m.addItem (i + 1, say[i], true, i == cur);
        m.setLookAndFeel (&getLookAndFeel());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (journeyKey), [safe] (int r) { if (r > 0 && safe != nullptr) safe->typed.setParamFromUi (pJMode, (float) (r - 1)); });
    }, typed.paramHelp (pJMode) + " Click to choose.");
    journeyKey->prefix = "JOURNEY: "; markChoice (journeyKey, pJMode);
    {   // Manual: the journey is off, so its four dials are greyed
        auto manual = [this] { return juce::roundToInt (typed.getParam (pJMode)) == 0; };
        dial (pJFrom, "From", { 502, 418, 84, 104 })->greyOn = manual; dial (pJTo, "To", { 596, 418, 84, 104 })->greyOn = manual;
        dial (pJBars, "Time", { 690, 418, 84, 104 })->greyOn = manual; dial (pJCurve, "Curve", { 784, 418, 84, 104 })->greyOn = manual;
    }
    fader (pCeiling, "CEILING", { 32, 552, 328, 32 }, 56.0f)->rnd = false;

    //==========================================================================
    // GAME. The crowd and the menace
    beginPage (2);
    gameBand (pMenace, "Menace");                                              // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
    // Menace turns the crowd hostile: with no crowd the dial is greyed and says so, and one key brings voices in
    auto alone = [this] { return typed.getParam (pCrowd) < 0.5f; };
    for (auto& d : dials) if (d->currentIndex() == pMenace) d->greyOn = alone;
    crowdKey = key ("NO CROWD YET: ADD 6 VOICES", { 330, 112, 236, 22 }, 9.0f, [] { return false; }, [this] { typed.setParamFromUi (pCrowd, 6.0f); },
                    "Menace works on the crowd, and there are no voices in it yet. This brings in six; CROWD below sets how many.");
    crowdKey->screenStyle = true;
    {
        const juce::Rectangle<int> G (30, 206, 840, 190);
        panel ({ 20, 198, 860, 206 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            const float split = 260.0f;
            drawCrowd (g, pad.withWidth (split).reduced (2.0f, 2.0f));
            g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect (pad.getX() + split, pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawTrace (g, pad.withTrimmedLeft (split + 1.0f).reduced (2.0f, 2.0f));
        });
        valueCell (cellRect (G, false, 0), "CROWD", pCrowd);
        valueCell (cellRect (G, false, 1), "LEVEL", pCrowdLvl, alone);
        choiceCell (cellRect (G, false, 2), "KIND OF VOICE", pCrowdType, alone);
        valueCell (cellRect (G, true, 0), "SCATTER", pCrowdScatter, alone);
        valueCell (cellRect (G, true, 1), "DETUNE", pCrowdDetune, alone);
        valueCell (cellRect (G, true, 2), "MENACE", pMenace, alone);
    }
    card ({ 20, 412, 560, 128 }, {});
    screen ({ 28, 420, 544, 114 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawVoice (g, r); });
    card ({ 588, 412, 292, 128 }, "EVERY SPEAKER");
    screen ({ 596, 430, 276, 104 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::drawMeters (g, r.reduced (6.0f, 4.0f), meters); });
    fader (pCeiling, "CEILING", { 32, 552, 328, 32 }, 56.0f)->rnd = false;
    beginPage (0);

   #if CHANTRY2_PLATES
    enable3D (Chantry2Assets::getNamedResource, "Chantry2");
   #else
    enable3D ([] (const char*, int&) -> const char* { return nullptr; }, "Chantry2");   // no plates yet: the flat drawing, and the layout for them can be written
   #endif
}
