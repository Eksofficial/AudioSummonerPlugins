#include "ConfluxEditor.h"
#include <algorithm>
#include <cmath>

using namespace cfx;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void confluxPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff06080b);
        P.panel = juce::Colour (0xff0e1618);
        P.line = juce::Colour (0xff22302f);
        P.ink = juce::Colour (0xffe4dcc8);
        P.dim = juce::Colour (0xff8f9288);
        P.accent = juce::Colour (0xffd0a64f);      // antique gold
        P.accent2 = juce::Colour (0xffeed99a);
        P.glow = juce::Colour (0xff2fb9a8);        // deep teal light
    }

    const juce::Colour kViolet (0xff8a63d2), kVioletHi (0xffb79bf0), kTeal (0xff2fb9a8), kGold (0xffd0a64f);

    // the little mark beside the title: a ring broken at the top, with a diamond in the gap
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const auto m = r.getCentre();
        g.setColour (c);
        juce::Path p;
        p.addCentredArc (m.x, m.y, r.getWidth() * 0.5f, r.getWidth() * 0.5f, 0.0f, 0.35f, kTwoPi - 0.35f, true);
        g.strokePath (p, juce::PathStrokeType (1.5f));
        juce::Path d;
        d.addRectangle (-2.6f, -2.6f, 5.2f, 5.2f);
        d.applyTransform (juce::AffineTransform::rotation (kPi * 0.25f).translated (m.x, m.y - r.getWidth() * 0.5f));
        g.fillPath (d);
    }

    // the glyph of an Invocation
    void drawInvGlyph (juce::Graphics& g, int inv, juce::Point<float> c, float r, juce::Colour col, float alpha)
    {
        g.setColour (col.withAlpha (alpha));
        const float th = juce::jmax (1.1f, r * 0.11f);
        auto L = [&] (float x1, float y1, float x2, float y2) { g.drawLine (c.x + x1 * r, c.y + y1 * r, c.x + x2 * r, c.y + y2 * r, th); };
        auto C = [&] (float cx, float cy, float rr) { g.drawEllipse (c.x + (cx - rr) * r, c.y + (cy - rr) * r, rr * 2.0f * r, rr * 2.0f * r, th); };
        switch (inv)
        {
            case iVoid:
                C (0, 0, 1.0f); C (0, 0, 0.7f); C (0, 0, 0.4f);
                g.fillEllipse (c.x - 0.12f * r, c.y - 0.12f * r, 0.24f * r, 0.24f * r);
                break;
            case iEcho:
                C (-0.55f, 0, 0.45f); C (0.0f, 0, 0.36f); C (0.5f, 0, 0.27f);
                break;
            case iCorr:
            {
                juce::Path p;
                for (int i = 0; i <= 14; ++i)
                {
                    const float q = (float) i / 14.0f * kTwoPi, rr = (i % 2 ? 0.6f : 1.0f) * (0.92f + 0.08f * std::sin ((float) i * 5.3f));
                    const float x = c.x + std::sin (q) * rr * r, y = c.y - std::cos (q) * rr * r;
                    if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
                }
                p.closeSubPath();
                g.strokePath (p, juce::PathStrokeType (th));
                L (-0.1f, -0.5f, 0.15f, -0.1f); L (0.15f, -0.1f, -0.12f, 0.15f); L (-0.12f, 0.15f, 0.1f, 0.55f);
                break;
            }
            case iMany:
                C (0, -0.5f, 0.4f); C (-0.5f, 0.38f, 0.4f); C (0.5f, 0.38f, 0.4f);
                break;
            case iDist:
            {
                juce::Path p;
                for (int i = 0; i <= 20; ++i)
                {
                    const float x = -1.0f + (float) i / 10.0f;
                    const float y = std::sin ((float) i / 20.0f * kTwoPi * 1.5f) * 0.5f * (1.0f - std::abs (x) * 0.4f);
                    if (i == 0) p.startNewSubPath (c.x + x * r, c.y + y * r); else p.lineTo (c.x + x * r, c.y + y * r);
                }
                g.strokePath (p, juce::PathStrokeType (th));
                L (-1.0f, 0.8f, 1.0f, 0.8f);
                break;
            }
            case iDisp:
                C (-0.3f, 0, 0.7f); C (0.3f, 0, 0.7f); L (0, -0.7f, 0, 0.7f);
                break;
            case iVeil:
            {
                juce::Path p;
                p.addCentredArc (c.x, c.y + 0.2f * r, 0.8f * r, 0.8f * r, 0.0f, -kPi * 0.5f, kPi * 0.5f, true);
                g.strokePath (p, juce::PathStrokeType (th));
                for (int i = 0; i < 3; ++i) L (-(0.8f - (float) i * 0.22f), 0.2f + (float) i * 0.22f, 0.8f - (float) i * 0.22f, 0.2f + (float) i * 0.22f);
                break;
            }
            case iFrag:
            {
                static const float s[6][3] = { { -0.6f, -0.5f, 0.5f }, { 0.2f, -0.7f, 0.4f }, { 0.55f, -0.1f, 0.45f }, { -0.2f, 0.1f, 0.4f }, { -0.55f, 0.55f, 0.35f }, { 0.35f, 0.6f, 0.4f } };
                for (auto& q : s)
                {
                    juce::Path p;
                    p.startNewSubPath (c.x + q[0] * r, c.y + (q[1] - q[2] * 0.6f) * r);
                    p.lineTo (c.x + (q[0] + q[2] * 0.6f) * r, c.y + (q[1] + q[2] * 0.5f) * r);
                    p.lineTo (c.x + (q[0] - q[2] * 0.6f) * r, c.y + (q[1] + q[2] * 0.4f) * r);
                    p.closeSubPath();
                    g.strokePath (p, juce::PathStrokeType (th * 0.8f));
                }
                break;
            }
            default:
                L (-0.8f, -0.7f, 0.8f, -0.7f);
                L (-0.7f, -0.2f, 0.0f, 0.5f); L (0.0f, 0.5f, 0.7f, -0.2f);
                L (-0.7f, 0.35f, 0.0f, 1.0f); L (0.0f, 1.0f, 0.7f, 0.35f);
                break;
        }
    }

    // the mark of a Sigil
    void drawSigilGlyph (juce::Graphics& g, int k, juce::Point<float> c, float r, juce::Colour col)
    {
        g.setColour (col);
        const float th = 1.3f;
        auto L = [&] (float x1, float y1, float x2, float y2) { g.drawLine (c.x + x1 * r, c.y + y1 * r, c.x + x2 * r, c.y + y2 * r, th); };
        switch (k)
        {
            case 0: L (-0.7f, 0, -0.2f, 0); L (-0.2f, 0, -0.05f, -0.6f); L (-0.05f, -0.6f, 0.1f, 0.5f); L (0.1f, 0.5f, 0.25f, 0); L (0.25f, 0, 0.7f, 0); break;
            case 1: { juce::Path p; p.addCentredArc (c.x, c.y, 0.55f * r, 0.55f * r, 0.0f, 0.5f, kTwoPi - 0.5f, true); g.strokePath (p, juce::PathStrokeType (th)); L (0, -0.15f, 0, 0.25f); break; }
            case 2: { juce::Path p; for (int i = 0; i <= 12; ++i) { const float x = -0.7f + (float) i / 12.0f * 1.4f, y = std::sin ((float) i * 1.9f) * 0.4f; if (i == 0) p.startNewSubPath (c.x + x * r, c.y + y * r); else p.lineTo (c.x + x * r, c.y + y * r); } g.strokePath (p, juce::PathStrokeType (th)); break; }
            case 3: g.drawEllipse (c.x - 0.55f * r, c.y - 0.55f * r, 1.1f * r, 1.1f * r, th); g.fillEllipse (c.x - 0.15f * r, c.y - 0.5f * r, 0.9f * r, 1.0f * r); break;
            case 4: L (0, -0.7f, 0.6f, 0.5f); L (0.6f, 0.5f, -0.6f, 0.5f); L (-0.6f, 0.5f, 0, -0.7f); break;
            default: for (int i = 0; i < 3; ++i) { juce::Path p; p.addCentredArc (c.x, c.y, (0.2f + (float) i * 0.18f) * r, (0.2f + (float) i * 0.18f) * r, 0.0f, kPi * 0.6f, kPi * 1.4f, true); g.strokePath (p, juce::PathStrokeType (th)); } break;
        }
    }

    juce::Point<float> quad (juce::Point<float> a, juce::Point<float> c, juce::Point<float> b, float t)
    {
        const float u = 1.0f - t;
        return { u * u * a.x + 2.0f * u * t * c.x + t * t * b.x, u * u * a.y + 2.0f * u * t * c.y + t * t * b.y };
    }

    const char* const kAbout =
        "Conflux is a Ritual: eight places stand round a ring and the sound travels clockwise, in at the top and out at the top. "
        "Nine Invocations can stand in the ring, once each: The Void (reverb), The Echo (delay), Corruption (distortion), The Many (chorus), "
        "Disturbance (flanger), Displacement (phaser), The Veil (filter), Fragmentation (granular) and Suppression (compressor).\n\n"
        "Click an empty place to call an Invocation, drag one to another place to swap, right-click one to send it away. Click an Invocation to turn its dials. "
        "The two small arcs round each one are its Omens, two live values it publishes.\n\n"
        "A violet thread joins two Invocations when both stand in the ring and a Binding links them (click its diamond to switch it): "
        "the Echo's repeats fall deeper into the Void as they age, Corruption's rot eats the Veil's highs, and so on. The six Sigils on the outer ring "
        "each push one control up and down: click one, then click it again to choose what it drives.\n\n"
        "SACRAMENT places a fixed pair of Invocations with their settings. PURIFY heals the Corruption at once.";
}

juce::AudioProcessorEditor* ConfluxTraits::createEditor (sk::SkProcessorBase& p)
{
    confluxPalette();
    return sk::rite::makeEditor<ConfluxEditor> (static_cast<ConfluxProcessor&> (p));
}

//==============================================================================
ConfluxStage::ConfluxStage (ConfluxProcessor& p) : Stage (p), typed (p) {}

int ConfluxStage::invAt (int place) const
{
    const int v = (int) std::lround (param (slotParam (place)));
    if (v < 1 || v > kNumInv) return -1;
    if (place < kSlots)
    {
        for (int j = 0; j < place; ++j)
            if ((int) std::lround (param (slotParam (j))) == v) return -1;
    }
    else        // the parallel lane: the ring comes first, then earlier lane places
    {
        for (int j = 0; j < place; ++j)
            if ((int) std::lround (param (slotParam (j))) == v && (j >= kSlots || invAt (j) >= 0)) return -1;
    }
    return v - 1;
}

int ConfluxStage::placeOf (int inv) const
{
    for (int k = 0; k < kPlaces; ++k)
        if (invAt (k) == inv) return k;
    return -1;
}

juce::Point<float> ConfluxStage::sigilPos (int s) const
{
    static const float deg[kSigils] = { -130.0f, -78.0f, -26.0f, 26.0f, 78.0f, 130.0f };
    return sk::rite::onCircle (centre(), kSigR, deg[s] * kPi / 180.0f);
}

const float* ConfluxStage::omenOf (int inv) const
{
    if (! haveView) return nullptr;
    for (int j = 0; j < kSlots; ++j)
        if (view.slot[j] == inv) return view.omen[j];
    for (int j = 0; j < kLanes; ++j)
        if (view.lane[j] == inv) return view.laneOmen[j];
    return nullptr;
}

juce::Point<float> ConfluxStage::bindMid (int b, juce::Point<float>* a, juce::Point<float>* c, juce::Point<float>* z) const
{
    const auto p0 = slotPos (placeOf (kBindDefs[b].from)), p2 = slotPos (placeOf (kBindDefs[b].to));
    const auto ct = centre();
    const juce::Point<float> mid ((p0.x + p2.x) * 0.5f, (p0.y + p2.y) * 0.5f);
    const juce::Point<float> ctrl (ct.x + (mid.x - ct.x) * 0.2f, ct.y + (mid.y - ct.y) * 0.2f);
    if (a != nullptr) *a = p0;
    if (c != nullptr) *c = ctrl;
    if (z != nullptr) *z = p2;
    return quad (p0, ctrl, p2, 0.5f);
}

int ConfluxStage::slotAt (juce::Point<float> p) const
{
    for (int k = 0; k < kPlaces; ++k)
        if (p.getDistanceFrom (slotPos (k)) < nodeR (k) + 5.0f) return k;
    return -1;
}

void ConfluxStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.inLevel - levelSm) * 0.3f;
}

//------------------------------------------------------------------------------
void ConfluxStage::addMenu (int place)
{
    juce::PopupMenu m;
    m.addSectionHeader ("Call an Invocation");
    bool any = false;
    for (int inv = 0; inv < kNumInv; ++inv)
        if (placeOf (inv) < 0) { m.addItem (inv + 1, juce::String (kInvNames[inv]) + "  (" + kInvFns[inv] + ")"); any = true; }
    if (! any) m.addItem (1000, "All nine already stand in the ring", false, false);
    juce::Component::SafePointer<ConfluxStage> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, place] (int r)
    {
        if (safe == nullptr || r < 1 || r > kNumInv) return;
        safe->setParam (safe->slotParam (place), (float) r);
        safe->sel = place;
    });
}

void ConfluxStage::removeMenu (int place)
{
    juce::PopupMenu m;
    m.addItem (1, "Send away from the ring");
    juce::Component::SafePointer<ConfluxStage> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, place] (int r)
    {
        if (safe != nullptr && r == 1) safe->setParam (safe->slotParam (place), 0.0f);
    });
}

void ConfluxStage::sigilMenu (int s)
{
    juce::PopupMenu m;
    m.addItem (1, "Nothing", true, (int) std::lround (param (sigTargetParam (s))) == 0);
    const int cur = (int) std::lround (param (sigTargetParam (s)));
    for (int inv = 0; inv < kNumInv; ++inv)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < kNumTargets; ++i)
            if (Dsp::targetInv (i) == inv)
                sub.addItem (2 + i, juce::String (kTargets[i + 1]).fromFirstOccurrenceOf (": ", false, false), true, cur == i + 1);
        m.addSubMenu (kInvNames[inv], sub);
    }
    juce::Component::SafePointer<ConfluxStage> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, s] (int r)
    {
        if (safe == nullptr || r < 1) return;
        safe->setParam (sigTargetParam (s), r == 1 ? 0.0f : (float) (r - 1));
    });
}

void ConfluxStage::stageDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    dragSlot = -1; dragging = false;
    for (int b = 0; b < kBinds; ++b)
        if (bindShown (b) && p.getDistanceFrom (bindMid (b)) < 9.0f)
        {
            setParam (pBind0 + b, param (pBind0 + b) > 0.5f ? 0.0f : 1.0f);
            return;
        }
    for (int s = 0; s < kSigils; ++s)
        if (p.getDistanceFrom (sigilPos (s)) < 15.0f)
        {
            if (sel == 10 + s || e.mods.isPopupMenu()) sigilMenu (s);
            sel = 10 + s;
            return;
        }
    const int k = slotAt (p);
    if (k < 0) return;
    if (invAt (k) < 0) { addMenu (k); return; }
    sel = k;
    if (e.mods.isPopupMenu()) { removeMenu (k); return; }
    dragSlot = k; dragPos = downPos = p;
}

void ConfluxStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&)
{
    if (dragSlot < 0) return;
    dragPos = p;
    if (p.getDistanceFrom (downPos) > 6.0f) dragging = true;
}

void ConfluxStage::stageUp (juce::Point<float> p, const juce::MouseEvent&)
{
    if (dragSlot >= 0 && dragging)
    {
        const int t = slotAt (p);
        if (t >= 0 && t != dragSlot)
        {
            const float a = param (slotParam (dragSlot)), b = param (slotParam (t));
            setParam (slotParam (dragSlot), b);
            setParam (slotParam (t), a);
            sel = t;
        }
    }
    dragSlot = -1; dragging = false;
}

void ConfluxStage::stageMove (juce::Point<float> p)
{
    hoverText = {}; hoverBind = -1;
    for (int b = 0; b < kBinds; ++b)
        if (bindShown (b) && p.getDistanceFrom (bindMid (b)) < 9.0f)
        {
            hoverBind = b;
            hoverText = juce::String (kBindDefs[b].name) + (param (pBind0 + b) > 0.5f ? ": " : " (off, click to switch on): ") + kBindDefs[b].text;
            return;
        }
    const int k = slotAt (p);
    if (k >= 0 && invAt (k) >= 0) hoverText = juce::String (kInvNames[invAt (k)]) + ", " + kInvFns[invAt (k)] + ". Drag to swap, right-click to send away.";
    else if (k >= 0) hoverText = "An empty place. Click to call an Invocation.";
    for (int s = 0; s < kSigils; ++s)
        if (p.getDistanceFrom (sigilPos (s)) < 15.0f)
            hoverText = juce::String (kSigilNames[s]) + " drives " + kTargets[(int) std::lround (param (sigTargetParam (s)))] + ". Click it again to choose.";
}

//------------------------------------------------------------------------------
void ConfluxStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();
    const float t = (float) time;

    glow (g, c, 150.0f, P.glow, 0.05f + 0.12f * levelSm);
    g.setColour (P.line.withAlpha (0.7f));
    g.drawEllipse (c.x - kR, c.y - kR, kR * 2.0f, kR * 2.0f, 0.8f);

    // Suppression reaches to the Invocation it restrains
    if (haveView && view.suppTarget >= 0)
    {
        const int a = placeOf (iSupp), b = placeOf (view.suppTarget);
        if (a >= 0 && b >= 0)
        {
            g.setColour (kGold.withAlpha (0.35f));
            g.drawLine (slotPos (a).x, slotPos (a).y, slotPos (b).x, slotPos (b).y, 1.0f);
        }
    }

    // Sigil threads
    for (int s = 0; s < kSigils; ++s)
    {
        const int tg = (int) std::lround (param (sigTargetParam (s)));
        if (tg < 1) continue;
        const int place = placeOf (Dsp::targetInv (tg - 1));
        if (place < 0) continue;
        const bool hot = sel == 10 + s || sel == place;
        const auto a = sigilPos (s), b = slotPos (place);
        const juce::Point<float> ctrl (c.x + (a.x - c.x) * 0.55f, c.y + (a.y - c.y) * 0.55f);
        juce::Path p;
        p.startNewSubPath (a); p.quadraticTo (ctrl, b);
        g.setColour (kViolet.withAlpha (hot ? 0.8f : 0.25f));
        g.strokePath (p, juce::PathStrokeType (hot ? 1.5f : 1.0f));
    }

    // the Conduit: the ring path from IN through every Invocation to OUT
    {
        std::vector<juce::Point<float>> pts;
        pts.reserve (220);
        auto addArc = [&] (float d0, float d1)
        {
            const int n = std::max (2, (int) (std::abs (d1 - d0) / 3.0f));
            for (int i = 0; i <= n; ++i) pts.push_back (onCircle (c, kR, (d0 + (d1 - d0) * (float) i / (float) n) * kPi / 180.0f));
        };
        float prev = 12.0f; int count = 0;
        for (int k = 0; k < kSlots; ++k)
            if (invAt (k) >= 0) { addArc (prev, slotDeg (k)); prev = slotDeg (k); ++count; }
        if (count == 0) addArc (12.0f, -12.0f); else addArc (prev, 348.0f);
        juce::Path path;
        path.startNewSubPath (pts.front());
        for (size_t i = 1; i < pts.size(); ++i) path.lineTo (pts[i]);
        g.setColour (kTeal.withAlpha (0.18f));
        g.strokePath (path, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (kTeal.withAlpha (0.65f));
        g.strokePath (path, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (int i = 0; i < 16; ++i)
        {
            const float u = std::fmod (t * 0.16f + (float) i / 16.0f, 1.0f);
            const auto q = pts[(size_t) (u * (float) (pts.size() - 1))];
            g.setColour (juce::Colour (0xffd9fff6).withAlpha (0.25f + 0.5f * (0.5f + 0.5f * std::sin (u * kTwoPi))));
            g.fillEllipse (q.x - 1.6f, q.y - 1.6f, 3.2f, 3.2f);
        }
        for (auto m : { std::pair<float, const char*> { 12.0f, "IN" }, std::pair<float, const char*> { 348.0f, "OUT" } })
        {
            const auto q = onCircle (c, kR, m.first * kPi / 180.0f);
            juce::Path d;
            d.addRectangle (-3.5f, -3.5f, 7.0f, 7.0f);
            d.applyTransform (juce::AffineTransform::rotation (kPi * 0.25f).translated (q.x, q.y));
            g.setColour (P.bg); g.fillPath (d);
            g.setColour (kGold); g.strokePath (d, juce::PathStrokeType (1.3f));
            const auto lp = onCircle (c, kR + 17.0f, m.first * kPi / 180.0f);
            g.setFont (cinzel (9.0f).withExtraKerningFactor (0.15f));
            g.drawText (m.second, juce::Rectangle<float> (lp.x - 16.0f, lp.y - 6.0f, 32.0f, 12.0f), juce::Justification::centred, false);
        }
    }

    // Bindings
    for (int b = 0; b < kBinds; ++b)
    {
        if (! bindShown (b)) continue;
        const bool on = param (pBind0 + b) > 0.5f;
        juce::Point<float> p0, ctrl, p2;
        const auto mid = bindMid (b, &p0, &ctrl, &p2);
        const bool hot = hoverBind == b || (sel < kPlaces && (placeOf (kBindDefs[b].from) == sel || placeOf (kBindDefs[b].to) == sel));
        juce::Path path;
        path.startNewSubPath (p0); path.quadraticTo (ctrl, p2);
        g.setColour ((hot ? kVioletHi : kViolet).withAlpha (on ? (hot ? 0.9f : 0.5f) : 0.14f));
        g.strokePath (path, juce::PathStrokeType (on ? 1.3f : 0.9f));
        if (on)
            for (int i = 0; i < 7; ++i)
            {
                const auto q = quad (p0, ctrl, p2, std::fmod (t * 0.22f + (float) i / 7.0f, 1.0f));
                g.setColour (kVioletHi.withAlpha (0.8f));
                g.fillEllipse (q.x - 1.4f, q.y - 1.4f, 2.8f, 2.8f);
            }
        juce::Path d;
        d.addRectangle (-3.8f, -3.8f, 7.6f, 7.6f);
        d.applyTransform (juce::AffineTransform::rotation (kPi * 0.25f).translated (mid.x, mid.y));
        g.setColour (P.bg); g.fillPath (d);
        g.setColour (on ? (hot ? kGold.brighter (0.3f) : kGold) : P.dim.withAlpha (0.6f));
        g.strokePath (d, juce::PathStrokeType (1.4f));
        if (on) { g.fillEllipse (mid.x - 1.5f, mid.y - 1.5f, 3.0f, 3.0f); }
    }

    // Sigils
    for (int s = 0; s < kSigils; ++s)
    {
        const auto q = sigilPos (s);
        const bool isSel = sel == 10 + s;
        const float v = haveView ? view.sig[s] : 0.5f;
        const bool used = (int) std::lround (param (sigTargetParam (s))) > 0 && std::abs (param (sigDepthParam (s))) > 0.5f;
        g.setColour (juce::Colour (0xf00c0914)); g.fillEllipse (q.x - 12.0f, q.y - 12.0f, 24.0f, 24.0f);
        g.setColour ((isSel ? kVioletHi : kViolet).withAlpha (used || isSel ? 0.95f : 0.45f));
        g.drawEllipse (q.x - 12.0f, q.y - 12.0f, 24.0f, 24.0f, isSel ? 1.8f : 1.2f);
        arc (g, q, 15.5f, 0.0f, kTwoPi * juce::jlimit (0.02f, 1.0f, v), kViolet.withAlpha (used ? 0.9f : 0.3f), 2.0f);
        drawSigilGlyph (g, s, q, 8.0f, (isSel ? kVioletHi : kViolet).withAlpha (used || isSel ? 1.0f : 0.6f));
        const auto dir = juce::Point<float> (q.x - c.x, q.y - c.y);
        const float len = std::sqrt (dir.x * dir.x + dir.y * dir.y);
        const juce::Point<float> lp (q.x + dir.x / len * 23.0f, q.y + dir.y / len * 20.0f);
        g.setColour (P.dim.withAlpha (isSel ? 1.0f : 0.75f));
        g.setFont (cinzel (8.0f).withExtraKerningFactor (0.1f));
        g.drawText (juce::String (kSigilNames[s]).toUpperCase(), juce::Rectangle<float> (lp.x - 34.0f, lp.y - 6.0f, 68.0f, 12.0f), juce::Justification::centred, false);
    }

    // places and Invocations
    const int hotSlot = dragging ? slotAt (dragPos) : -1;
    {   // the parallel lane: two places below the middle, joined by a thread
        const auto a = slotPos (kSlots), b = slotPos (kSlots + 1);
        g.setColour (kTeal.withAlpha (invAt (kSlots) >= 0 || invAt (kSlots + 1) >= 0 ? 0.5f : 0.15f));
        g.drawLine (a.x + 15.0f, a.y, b.x - 15.0f, b.y, 1.2f);
        g.setColour (P.dim.withAlpha (0.8f));
        g.setFont (cinzel (8.0f).withExtraKerningFactor (0.2f));
        g.drawText ("PARALLEL", juce::Rectangle<float> (c.x - 40.0f, a.y + 17.0f, 80.0f, 12.0f), juce::Justification::centred, false);
    }
    for (int k = 0; k < kPlaces; ++k)
    {
        const auto q = slotPos (k);
        const int inv = invAt (k);
        const float nr = nodeR (k);
        if (inv < 0)
        {
            g.setColour (P.line.withAlpha (0.9f));
            g.drawEllipse (q.x - nr, q.y - nr, nr * 2.0f, nr * 2.0f, 1.0f);
            g.setColour (P.dim.withAlpha (hotSlot == k ? 1.0f : 0.5f));
            g.drawLine (q.x - 5.0f, q.y, q.x + 5.0f, q.y, 1.2f); g.drawLine (q.x, q.y - 5.0f, q.x, q.y + 5.0f, 1.2f);
            continue;
        }
        const bool isSel = sel == k;
        const float r = nr * (isSel ? 1.1f : 1.0f);
        glow (g, q, r * 1.7f, isSel ? kGold : kTeal, isSel ? 0.3f : 0.16f);
        g.setColour (juce::Colour (0xff070b0d)); g.fillEllipse (q.x - r, q.y - r, r * 2.0f, r * 2.0f);
        g.setColour (isSel ? kGold : kGold.withAlpha (0.6f));
        g.drawEllipse (q.x - r, q.y - r, r * 2.0f, r * 2.0f, isSel ? 2.0f : 1.4f);
        if (hotSlot == k && dragSlot != k) { g.setColour (kTeal); g.drawEllipse (q.x - r - 3.0f, q.y - r - 3.0f, (r + 3.0f) * 2.0f, (r + 3.0f) * 2.0f, 1.5f); }
        drawInvGlyph (g, inv, q, r * 0.5f, isSel ? kGold : juce::Colour (0xff9be3d8), dragSlot == k && dragging ? 0.3f : 1.0f);
        if (const float* om = omenOf (inv))
        {
            arc (g, q, r + 4.5f, 0.0f, kTwoPi, kViolet.withAlpha (0.2f), 2.0f);
            arc (g, q, r + 4.5f, 0.0f, kTwoPi * juce::jlimit (0.01f, 1.0f, om[0]), kViolet, 2.0f);
            arc (g, q, r + 8.5f, 0.0f, kTwoPi, kGold.withAlpha (0.16f), 1.6f);
            arc (g, q, r + 8.5f, 0.0f, kTwoPi * juce::jlimit (0.01f, 1.0f, om[1]), kGold, 1.6f);
        }
        const auto dir = juce::Point<float> (q.x - c.x, q.y - c.y);
        const float len = std::sqrt (dir.x * dir.x + dir.y * dir.y);
        const juce::Point<float> lp = k < kSlots ? juce::Point<float> (q.x + dir.x / len * (nr + 20.0f), q.y + dir.y / len * (nr + 15.0f))
                                                 : juce::Point<float> (q.x, q.y + nr + 10.0f);
        g.setColour (isSel ? kGold : P.ink.withAlpha (0.9f));
        g.setFont (cinzel (9.0f).withExtraKerningFactor (0.08f));
        g.drawText (juce::String (kInvNames[inv]).toUpperCase(), juce::Rectangle<float> (lp.x - 45.0f, lp.y - 6.0f, 90.0f, 12.0f), juce::Justification::centred, false);
    }

    // the one being dragged
    if (dragging && dragSlot >= 0 && invAt (dragSlot) >= 0)
    {
        g.setColour (juce::Colour (0xcc070b0d)); g.fillEllipse (dragPos.x - kNodeR, dragPos.y - kNodeR, kNodeR * 2.0f, kNodeR * 2.0f);
        g.setColour (kGold); g.drawEllipse (dragPos.x - kNodeR, dragPos.y - kNodeR, kNodeR * 2.0f, kNodeR * 2.0f, 1.8f);
        drawInvGlyph (g, invAt (dragSlot), dragPos, kNodeR * 0.5f, kGold, 1.0f);
    }

    // the middle
    {
        int n = 0;
        for (int k = 0; k < kSlots; ++k) if (invAt (k) >= 0) ++n;
        g.setColour (P.ink.withAlpha (0.85f));
        g.setFont (cinzel (13.0f).withExtraKerningFactor (0.3f));
        g.drawText ("RITUAL", juce::Rectangle<float> (c.x - 50.0f, c.y - 14.0f, 100.0f, 16.0f), juce::Justification::centred, false);
        g.setColour (P.dim);
        g.setFont (mono (9.0f));
        g.drawText (juce::String (n) + " OF 8 PLACES", juce::Rectangle<float> (c.x - 60.0f, c.y + 3.0f, 120.0f, 12.0f), juce::Justification::centred, false);
        if (haveView && view.gr > 0.02f)
        {
            g.setColour (kGold.withAlpha (0.8f));
            g.drawText ("HELD BACK " + juce::String (juce::roundToInt (view.gr * 18.0f)) + " DB", juce::Rectangle<float> (c.x - 60.0f, c.y + 17.0f, 120.0f, 12.0f), juce::Justification::centred, false);
        }
    }
}


//==============================================================================
// The Grimoire: every Manifestation, with a search box, categories and favourites (stars).
// Favourites are kept in a small text file in the user's application data folder.
namespace
{
    class GrimoirePanel : public juce::Component, private juce::ListBoxModel
    {
    public:
        GrimoirePanel (ConfluxProcessor& p, std::function<void()> onClose) : proc (p), close ("CLOSE")
        {
            loadFavourites();
            addAndMakeVisible (search);
            search.setTextToShowWhenEmpty ("Search the Grimoire", sk::rite::pal().dim);
            search.setColour (juce::TextEditor::backgroundColourId, sk::rite::pal().panel);
            search.setColour (juce::TextEditor::textColourId, sk::rite::pal().ink);
            search.setColour (juce::TextEditor::outlineColourId, sk::rite::pal().line);
            search.setColour (juce::TextEditor::focusedOutlineColourId, sk::rite::pal().accent);
            search.onTextChange = [this] { refilter(); };
            addAndMakeVisible (list);
            list.setModel (this);
            list.setRowHeight (28);
            list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
            names = { "All", "Starred" };
            for (int i = 0; i < kNumCategories; ++i) names.add (kCategoryNames[i]);
            names.add ("User");
            for (int i = 0; i < names.size(); ++i)
            {
                chips.push_back (std::make_unique<sk::rite::RiteButton> (names[i]));
                chips.back()->onClick = [this, i] { category = i; refresh(); };
                addAndMakeVisible (*chips.back());
            }
            addAndMakeVisible (close);
            close.onClick = std::move (onClose);
            refresh();
        }

        void paint (juce::Graphics& g) override
        {
            const auto& P = sk::rite::pal();
            g.fillAll (P.bg.withAlpha (0.98f));
            g.setColour (P.line); g.drawRect (getLocalBounds(), 1);
            g.setColour (P.accent);
            g.setFont (sk::rite::cinzel (13.0f).withExtraKerningFactor (0.3f));
            g.drawText ("THE GRIMOIRE", 20, 14, 220, 18, juce::Justification::centredLeft, false);
            g.setColour (P.dim);
            g.setFont (sk::rite::mono (9.0f));
            g.drawText (juce::String (shown.size()) + " MANIFESTATIONS", getWidth() - 240, 16, 150, 14, juce::Justification::centredRight, false);
        }

        void resized() override
        {
            close.setBounds (getWidth() - 20 - 70, 10, 70, 26);
            search.setBounds (20, 44, getWidth() - 40, 26);
            const int n = (int) chips.size(), w = (getWidth() - 40 - (n - 1) * 4) / n;
            for (int i = 0; i < n; ++i) chips[(size_t) i]->setBounds (20 + i * (w + 4), 78, w, 24);
            list.setBounds (20, 110, getWidth() - 40, getHeight() - 124);
        }

        void refresh()
        {
            for (size_t i = 0; i < chips.size(); ++i) chips[i]->setToggleState ((int) i == category, juce::dontSendNotification);
            refilter();
        }

    private:
        juce::String categoryOf (int index) const
        {
            if (proc.isUserPreset (index)) return "User";
            return juce::isPositiveAndBelow (index, (int) (sizeof (kCategories) / sizeof (kCategories[0]))) ? kCategories[index] : "";
        }

        void refilter()
        {
            shown.clear();
            const auto q = search.getText().trim().toLowerCase();
            for (int i = 0; i < proc.numPresets(); ++i)
            {
                const auto name = proc.presetName (i);
                const auto cat = categoryOf (i);
                if (category == 1 && ! favourites.contains (name)) continue;
                if (category >= 2 && cat != names[category]) continue;
                if (q.isNotEmpty() && ! (name.toLowerCase().contains (q) || cat.toLowerCase().contains (q))) continue;
                shown.push_back (i);
            }
            list.updateContent();
            list.repaint();
            repaint();
        }

        int getNumRows() override { return (int) shown.size(); }

        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
        {
            if (row < 0 || row >= (int) shown.size()) return;
            const auto& P = sk::rite::pal();
            const int idx = shown[(size_t) row];
            const bool current = idx == proc.getPresetIndex();
            const auto name = proc.presetName (idx);
            if (selected || current) { g.setColour (P.accent.withAlpha (current ? 0.16f : 0.08f)); g.fillRect (0, 0, w, h - 1); }
            g.setColour (P.line.withAlpha (0.6f)); g.fillRect (0, h - 1, w, 1);
            const bool fav = favourites.contains (name);
            juce::Path star;
            star.addStar ({ 18.0f, (float) h * 0.5f }, 5, 3.6f, 8.0f);
            g.setColour (fav ? P.accent : P.line); fav ? g.fillPath (star) : g.strokePath (star, juce::PathStrokeType (1.0f));
            g.setColour (current ? P.accent2 : P.ink);
            g.setFont (sk::rite::cinzel (12.0f).withExtraKerningFactor (0.06f));
            g.drawText (name.toUpperCase(), 40, 0, w - 140, h, juce::Justification::centredLeft, false);
            g.setColour (P.dim);
            g.setFont (sk::rite::mono (9.0f));
            g.drawText (categoryOf (idx).toUpperCase(), w - 100, 0, 90, h, juce::Justification::centredRight, false);
        }

        void listBoxItemClicked (int row, const juce::MouseEvent& e) override
        {
            if (row < 0 || row >= (int) shown.size()) return;
            const int idx = shown[(size_t) row];
            if (e.x < 34)
            {
                const auto name = proc.presetName (idx);
                if (favourites.contains (name)) favourites.removeString (name); else favourites.add (name);
                saveFavourites();
                if (category == 1) refilter(); else list.repaint();
                return;
            }
            proc.applyPreset (idx);
            list.repaint();
        }

        static juce::File favouritesFile()
        {
            return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Audio Summoner").getChildFile ("Conflux-favourites.txt");
        }
        void loadFavourites()
        {
            favourites.clear();
            const auto f = favouritesFile();
            if (f.existsAsFile()) favourites.addLines (f.loadFileAsString());
            favourites.removeEmptyStrings();
        }
        void saveFavourites() const
        {
            const auto f = favouritesFile();
            if (f.getParentDirectory().createDirectory().wasOk()) f.replaceWithText (favourites.joinIntoString ("\n"));
        }

        ConfluxProcessor& proc;
        juce::TextEditor search;
        juce::ListBox list { "grimoire", nullptr };
        std::vector<std::unique_ptr<sk::rite::RiteButton>> chips;
        sk::rite::RiteButton close;
        juce::StringArray names, favourites;
        std::vector<int> shown;
        int category = 0;
    };
}

//==============================================================================
ConfluxEditor::ConfluxEditor (ConfluxProcessor& p)
    : Editor (p, { "Conflux", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    auto label = [] (int param) { return juce::String (kParams[param].name).fromFirstOccurrenceOf (" ", false, false); };

    // every dial is built once and shown only for what is selected
    for (int inv = 0; inv < kNumInv; ++inv)
        for (int i = 0; i < kControls[inv].n; ++i)
        {
            auto* n = node (kControls[inv].p[i], label (kControls[inv].p[i]), 0.0f);
            n->setVisible (false);
            invNodes[(size_t) inv].push_back (n);
        }
    for (int s = 0; s < kSigils; ++s)
    {
        sigNodes[(size_t) s][0] = node (sigDepthParam (s), "Depth", 0.0f);
        sigNodes[(size_t) s][1] = node (sigRateParam (s), "Rate", 0.0f);
        sigNodes[(size_t) s][0]->setVisible (false);
        sigNodes[(size_t) s][1]->setVisible (false);
    }

    button ("PURIFY", [this] { typed.sendCommand (cmdPurify); })->setTooltip ("Heal the Corruption at once.");
    button ("SACRAMENT", [this] { showSacraments(); })->setTooltip ("Place a fixed pair or trio of Invocations with their settings.");
    button ("GRIMOIRE", [this] { showGrimoire(); })->setTooltip ("Search every Manifestation, by name or category, and keep favourites.");

    setting (pMix, "Master Mix");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    setting (pSpTarget, "Suppression restrains");
    setting (pLaneLevel, "Parallel lane level");
    setting (pBleed, "Neighbour bleed");
    setting (pEclGate, "Eclipse gates Sigils");
    outputSettings();
    settingsPage();
    for (int s = 0; s < kSigils; ++s) setting (sigTargetParam (s), juce::String (kSigilNames[s]) + " drives");
    settingsPage();
    for (int b = 0; b < kBinds; ++b) setting (pBind0 + b, kBindDefs[b].name);

    refreshControls();
}

void ConfluxEditor::refreshControls()
{
    for (auto& v : invNodes) for (auto* n : v) n->setVisible (false);
    for (auto& a : sigNodes) for (auto* n : a) n->setVisible (false);

    std::vector<sk::rite::Node*> show;
    const int inv = stage.sel < kPlaces ? stage.invAt (stage.sel) : -1;
    if (inv >= 0) show = invNodes[(size_t) inv];
    else if (stage.sel >= kPlaces) { show.push_back (sigNodes[(size_t) (stage.sel - kPlaces)][0]); show.push_back (sigNodes[(size_t) (stage.sel - kPlaces)][1]); }

    const int w = 84, total = (int) show.size() * w;
    int x = (kW - total) / 2;
    for (auto* n : show)
    {
        n->setBounds (x, 414, w, w);
        n->setVisible (true);
        x += w;
    }
    repaint();
}

void ConfluxEditor::tick()
{
    const int key = stage.sel >= kPlaces ? 1000 + stage.sel : stage.sel * 16 + (stage.invAt (stage.sel) + 1);
    if (key != shownKey) { shownKey = key; refreshControls(); }

    if (stage.haveView)
    {
        const int inv = stage.sel < kPlaces ? stage.invAt (stage.sel) : -1;
        if (inv >= 0)
        {
            float om0 = 0.0f;
            for (int j = 0; j < kSlots; ++j) if (stage.view.slot[j] == inv) om0 = stage.view.omen[j][0];
            for (int j = 0; j < kLanes; ++j) if (stage.view.lane[j] == inv) om0 = stage.view.laneOmen[j][0];
            for (auto* n : invNodes[(size_t) inv]) { n->lit = om0; n->repaint(); }
        }
        else if (stage.sel >= kPlaces)
        {
            for (auto* n : sigNodes[(size_t) (stage.sel - kPlaces)]) { n->lit = stage.view.sig[stage.sel - kPlaces]; n->repaint(); }
        }
    }
}

void ConfluxEditor::status (juce::String& s)
{
    if (stage.hoverText.isNotEmpty()) { s = stage.hoverText; return; }
    if (stage.sel >= kPlaces)
    {
        const int sg = stage.sel - kPlaces;
        s = juce::String (kSigilNames[sg]) + " drives " + kTargets[(int) std::lround (typed.getParam (sigTargetParam (sg)))];
        return;
    }
    const int inv = stage.invAt (stage.sel);
    if (inv < 0) { s = "An empty place: click it to call an Invocation"; return; }
    s = juce::String (kInvNames[inv]) + ", " + kInvFns[inv];
    if (stage.haveView && stage.view.suppTarget == inv) s += ", held back by Suppression";
}

void ConfluxEditor::showGrimoire()
{
    if (grimoire == nullptr)
    {
        grimoire = std::make_unique<GrimoirePanel> (typed, [this] { grimoire->setVisible (false); });
        addChildComponent (*grimoire);
        grimoire->setBounds (stageRect);
    }
    grimoire->setVisible (true);
    grimoire->toFront (true);
}

void ConfluxEditor::showSacraments()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Sacraments");
    const auto& all = sacraments();
    for (size_t i = 0; i < all.size(); ++i)
    {
        juce::String parts;
        for (int k = 0; k < all[i].n; ++k) parts += (k ? " + " : "") + juce::String (kInvNames[all[i].parts[k]]);
        m.addItem ((int) i + 1, juce::String (all[i].name) + "  (" + parts + ")");
    }
    juce::Component::SafePointer<ConfluxEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe == nullptr || r < 1 || r > (int) sacraments().size()) return;
        safe->applySacrament (sacraments()[(size_t) (r - 1)]);
    });
}

void ConfluxEditor::applySacrament (const Sacrament& sa)
{
    float slots[kSlots];
    for (int k = 0; k < kSlots; ++k) slots[k] = typed.getParam (pSlot0 + k);
    for (int i = 0; i < sa.n; ++i)
        for (int k = 0; k < kSlots; ++k)
            if ((int) std::lround (slots[k]) == sa.parts[i] + 1) slots[k] = 0.0f;

    int start = -1;
    for (int k = 0; k + sa.n <= kSlots && start < 0; ++k)
    {
        bool free = true;
        for (int i = 0; i < sa.n; ++i) if (slots[k + i] != 0.0f) free = false;
        if (free) start = k;
    }
    int firstPlace = 0;
    if (start >= 0)
    {
        for (int i = 0; i < sa.n; ++i) slots[start + i] = (float) (sa.parts[i] + 1);
        firstPlace = start;
    }
    else
    {
        int placed = 0;
        for (int k = 0; k < kSlots && placed < sa.n; ++k)
            if (slots[k] == 0.0f) { slots[k] = (float) (sa.parts[placed++] + 1); if (placed == 1) firstPlace = k; }
        for (int k = kSlots - 1; k >= 0 && placed < sa.n; --k)      // no room: take the last places
        {
            bool mine = false;
            for (int i = 0; i < placed; ++i) if ((int) std::lround (slots[k]) == sa.parts[i] + 1) mine = true;
            if (! mine) slots[k] = (float) (sa.parts[placed++] + 1);
        }
    }
    for (int k = 0; k < kSlots; ++k) stage.setPlain (pSlot0 + k, slots[k]);
    for (auto& kv : sa.values) stage.setPlain (kv.first, kv.second);
    for (int b = 0; b < kBinds; ++b)
    {
        bool from = false, to = false;
        for (int i = 0; i < sa.n; ++i) { if (kBindDefs[b].from == sa.parts[i]) from = true; if (kBindDefs[b].to == sa.parts[i]) to = true; }
        if (from && to) stage.setPlain (pBind0 + b, 1.0f);
    }
    stage.sel = firstPlace;
}
