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
    before = cur; setAll (next);
}
void Chantry2Console::undoDice() { if (before.size() != (size_t) kNumParams) return; const auto now = values(); setAll (before); before = now; }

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
    g.drawText ("DRAG AN ARCH TO CHANGE THE ORDER . CLICK IT TO SWITCH IT OFF", pad.withTrimmedTop (pad.getHeight() - 14.0f), juce::Justification::centred, false);
}

//==============================================================================
void Chantry2Console::tick()
{
    clock += 1.0 / 30.0;
    if (typed.copyView (view)) haveView = true;
    std::rotate (inTrace.begin(), inTrace.begin() + 1, inTrace.end()); std::rotate (outTrace.begin(), outTrace.begin() + 1, outTrace.end());
    inTrace.back() = haveView ? view.inLevel : 0.0f; outTrace.back() = haveView ? view.outLevel : 0.0f;
    auto put = [] (Key* k, const juce::String& t) { if (k != nullptr && k->text != t) { k->text = t; k->repaint(); } };
    for (int k = 0; k < kPlaces; ++k)
    {
        const int f = fxAt (k);
        put (fxKeys[(size_t) k], (f >= 0 ? juce::String (kFxNames[f]).toUpperCase() : juce::String ("EMPTY")) + "  ...");
        put (moveKeys[(size_t) k], f < 0 ? juce::String ("-") : (juce::roundToInt (typed.getParam (fxParam (f, oMove))) == mFollows ? juce::String ("FOLLOWS") : juce::String (kMoveNames[juce::jlimit (0, 3, juce::roundToInt (typed.getParam (fxParam (f, oMove))))]).toUpperCase()));
    }
}

//==============================================================================
Chantry2Console::Chantry2Console (Chantry2Processor& p) : Console (p, "Chantry", "Four effects in a row", kW, kH), typed (p)
{
    // one page: the page keys go, and the room holds UNDO for the dice
    pageKey2.setVisible (false);
    pageKey1.text = "UNDO"; pageKey1.isOn = [] { return false; }; pageKey1.onClick = [this] { undoDice(); }; pageKey1.setBounds (478, 20, 60, 28);
    pageKey1.setTooltip ("Takes back the last roll or nudge. Click again to have it back.");
    randKey.setVisible (false);                                                 // the dice on the glass take RND's place

    //==========================================================================
    // the glass: KEY, SCALE, BREATH | ROLL, NUDGE, DISTANCE; the row in the middle
    panel ({ 20, 64, 860, 216 });
    glass (kGlass, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawRow (g, pad); });
    choiceCell (cellRect (kGlass, false, 0), "KEY", pKey);
    choiceCell (cellRect (kGlass, false, 1), "SCALE", pScale);
    choiceCell (cellRect (kGlass, false, 2), "BREATH", pBreath);
    actionCell (cellRect (kGlass, true, 0), "DICE", [] { return juce::String ("ROLL"); }, [] { return juce::String ("NEW EFFECTS"); }, [] { return true; }, [this] { dice (false); }, "Rolls new effects into every place that is not locked. UNDO at the top takes it back.");
    actionCell (cellRect (kGlass, true, 1), "DICE", [] { return juce::String ("NUDGE"); }, [] { return juce::String ("A VARIATION"); }, [] { return true; }, [this] { dice (true); }, "Keeps the effects and moves their dials a little: a variation of the same sound, for takes that should not repeat. UNDO at the top takes it back.");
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
        auto* lk = key ("LOCK", { x + 74, y + 5, 40, 18 }, 7.5f, [this, k] { return typed.getParam (pLock0 + k) > 0.5f; }, [this, k] { flip (typed.info (pLock0 + k).id); }, typed.paramHelp (pLock0 + k)); juce::ignoreUnused (lk);
        key ("ON", { x + 118, y + 5, 38, 18 }, 7.5f, [this, k] { return fxAt (k) >= 0 && placeOn (k); }, [this, k] { flip (typed.info (pOn0 + k).id); }, typed.paramHelp (pOn0 + k));
        fxKeys[(size_t) k] = key ({}, { x + 8, y + 27, 148, 26 }, 11.0f, [] { return false; }, [this, k] { effectMenu (k, fxKeys[(size_t) k]); }, typed.paramHelp (pPlace0 + k));
        auto one = [this, k] (int o, const char* nm, juce::Rectangle<int> b, std::function<juce::String()> lbl)
        {
            auto* d = dial (fxParam (std::max (0, fxAt (k)), o), nm, b);
            d->pick = [this, k, o] { const int f = fxAt (k); return f < 0 ? -1 : fxParam (f, o); };
            d->pickLabel = std::move (lbl); d->enabledIf = [this, k] { return fxAt (k) >= 0; }; d->greyOn = [this, k] { return fxAt (k) < 0 || ! placeOn (k); };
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
            static const char* const say[4] = { "Still", "Breathes, in time with the song", "Follows the sound: more when it is loud", "Answers: more when the effect before it is loud" };
            for (int i = 0; i < 4; ++i) m.addItem (i + 1, say[i], true, i == cur);
            m.setLookAndFeel (&getLookAndFeel());
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (moveKeys[(size_t) k]), [safe, prm] (int r) { if (r > 0 && safe != nullptr) safe->typed.setParamFromUi (prm, (float) (r - 1)); });
        }, typed.paramHelp (fxParam (0, oMove)));
        // how far it moves: a small value window beside the key
        auto amtIdx = [this, k] { const int f = fxAt (k); return fxParam (f < 0 ? 0 : f, oMoveAmt); };
        screen ({ x + 104, y + 223, 52, 22 }, [this, k, amtIdx] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            const int f = fxAt (k); const bool used = f >= 0 && typed.getParam (fxParam (f, oMove)) > 0.5f; const float v = typed.getParam (amtIdx());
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
        dial (pIntensity, "Intensity", { x + 14, y + 26, 136, 126 });
        dial (pDuck, "Duck", { x + 32, y + 156, 100, 88 });
    }
    // the foot: the Ceiling and the Output
    footFaders (-1, pOutput);
    fader (pCeiling, "CEILING", { 32, 552, 380, 32 }, 56.0f)->rnd = false;

   #if CHANTRY2_PLATES
    enable3D (Chantry2Assets::getNamedResource, "Chantry2");
   #else
    enable3D ([] (const char*, int&) -> const char* { return nullptr; }, "Chantry2");   // no plates yet: the flat drawing, and the layout for them can be written
   #endif
}
