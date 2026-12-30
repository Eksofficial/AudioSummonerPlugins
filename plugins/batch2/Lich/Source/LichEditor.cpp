#include "LichEditor.h"
#include "LichRender.h"
#include "SkRiteSound.h"

using namespace lch;

namespace
{
    // Black ink and one vermilion, like a woodcut.
    const juce::Colour kInk (0xff070403);

    void lichPalette()
    {
        skc::soft = true;   // the soft skin: matt grey panels with dark inset screens (SkUI.h)
        // Classic: soot black, vermilion, warm paper
        skc::classic() = { juce::Colour (0xff0b0706), juce::Colour (0xff130b09), juce::Colour (0xff090504), juce::Colour (0xff3a1a10),
                           juce::Colour (0xff5a2814), juce::Colour (0xfff2dccb), juce::Colour (0xff9a6a52), juce::Colour (0xffff4d14),
                           juce::Colour (0xffe8a27a), juce::Colour (0xffc8330c), juce::Colour (0xff3a140b), juce::Colour (0xffffd9b0),
                           juce::Colour (0xffff7a3c), juce::Colour (0xff130b09), juce::Colour (0xff4a1c0e) };
        // Grimoire: this plugin's own colour
        skc::grimoireAccent() = { juce::Colour (0xffff4d14), juce::Colour (0xffff7a3c), juce::Colour (0xffe8c9b0), juce::Colour (0xff3a1208) };
    }

    constexpr int kHaloGroups = 12;
}

juce::AudioProcessorEditor* LichTraits::createEditor (sk::SkProcessorBase& p)
{
    lichPalette();
    skc::soft = true; skc::softTheme = 1; skc::softRadius = 10.0f;   // the soft skin, coral on charcoal slate (as Vessel)
    skc::softBackTint = true; skc::softBackColour = juce::Colour (0xff5c1a12);   // the window fades to Lich's deep red from halfway down
    return sk::ui::makeEditor<LichEditor> (static_cast<LichProcessor&> (p));
}

//==============================================================================
LichMap::LichMap (LichProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

void LichMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    jaw += (view.jaw - jaw) * 0.5f;
    haloAngle += 0.0015f + 0.004f * view.level + 0.008f * view.breath * view.level;
    eyes += ((0.25f + 0.75f * juce::jmin (1.0f, view.level * 1.5f)) * (0.6f + 0.4f * juce::jmin (1.0f, view.growl)) - eyes) * 0.3f;
    bristle += (juce::jmin (1.0f, view.growl) - bristle) * 0.2f;
}

// The scene is made of short strokes, built once for the size of the map: the hills with their dark hatching,
// the halo of runes (in twelve groups, turning against each other) and the fur of the figure.
void LichMap::buildArt()
{
    artW = getWidth(); artH = getHeight();
    sc = (float) artH / 312.0f;   // (the old map was 340 high and 540 wide; the scene now stands in the middle of the plate)
    const float w = (float) sceneRect.getWidth(), h = (float) artH;
    groundY = h - 30.0f;
    const float cx = w * 0.5f;

    hillL.clear(); hillR.clear();
    hillL.startNewSubPath (0.0f, groundY - 125.0f * sc); hillL.lineTo (cx - 34.0f * sc, groundY - 28.0f * sc); hillL.lineTo (cx - 150.0f * sc, h); hillL.lineTo (0.0f, h); hillL.closeSubPath();
    hillR.startNewSubPath (w, groundY - 125.0f * sc);    hillR.lineTo (cx + 34.0f * sc, groundY - 28.0f * sc); hillR.lineTo (cx + 150.0f * sc, h); hillR.lineTo (w, h);    hillR.closeSubPath();

    grass.clear();
    juce::Random r (7);
    for (int k = 0; k < 2; ++k)
    {
        const auto& hp = k == 0 ? hillL : hillR;
        const auto bb = hp.getBounds();
        int n = 0;
        for (int attempt = 0; attempt < 2000 && n < 200; ++attempt)
        {
            const float x = bb.getX() + r.nextFloat() * bb.getWidth(), y = bb.getY() + r.nextFloat() * bb.getHeight();
            if (! hp.contains (x, y)) continue;
            grass.push_back ({ x, y, (7.0f + r.nextFloat() * 9.0f) * sc, r.nextFloat() * 6.2832f });
            ++n;
        }
    }

    // runes: small strokes spread outward from the middle, bigger the further out
    juce::Random gr (23);
    for (int k = 0; k < kHaloGroups; ++k)
    {
        auto& path = haloGroup[(size_t) k];
        path.clear();
        for (int i = 0; i < 34; ++i)
        {
            const float ang = gr.nextFloat() * 6.2832f, rad = 55.0f + 275.0f * std::pow (gr.nextFloat(), 0.8f);
            const float gs = 2.5f + 8.0f * rad / 330.0f, tw = ang + (gr.nextFloat() - 0.5f) * 1.4f;
            const float px = std::cos (ang) * rad, py = std::sin (ang) * rad;
            auto seg = [&] (float x1, float y1, float x2, float y2)
            {
                const float cs = std::cos (tw), sn = std::sin (tw);
                path.startNewSubPath (px + x1 * cs - y1 * sn, py + x1 * sn + y1 * cs);
                path.lineTo (px + x2 * cs - y2 * sn, py + x2 * sn + y2 * cs);
            };
            switch (gr.nextInt (6))
            {
                case 0: seg (-gs, 0.0f, gs, 0.0f); break;
                case 1: seg (-gs, -gs * 0.6f, 0.0f, gs * 0.2f); seg (0.0f, gs * 0.2f, gs, -gs * 0.6f); break;
                case 2: seg (-gs, 0.0f, gs, 0.0f); seg (0.0f, -gs, 0.0f, gs); break;
                case 3: path.addEllipse (px - gs * 0.5f, py - gs * 0.5f, gs, gs); break;
                case 4: seg (-gs * 0.6f, -gs, -gs * 0.6f, gs * 0.6f); seg (-gs * 0.6f, gs * 0.6f, gs, gs * 0.6f); break;
                default: seg (-gs, -gs * 0.5f, -gs * 0.3f, gs * 0.5f); seg (-gs * 0.3f, gs * 0.5f, gs * 0.3f, -gs * 0.5f); seg (gs * 0.3f, -gs * 0.5f, gs, gs * 0.5f); break;
            }
        }
    }

    // fur: streaks that run down the body (x in figure units, t from the shoulders to the hem)
    fur.clear();
    juce::Random fr (11);
    for (int attempt = 0; attempt < 6000 && fur.size() < 460; ++attempt)
    {
        const float t = fr.nextFloat(), x = fr.nextFloat() * 1.2f - 0.6f;
        if (std::abs (x) > 0.30f + 0.30f * std::pow (t, 0.8f)) continue;
        fur.push_back ({ x, t, 0.05f + 0.08f * fr.nextFloat(), (fr.nextFloat() - 0.5f) * 0.3f });
    }
}

void LichMap::drawHalo (juce::Graphics& g, juce::Point<float> c, float scale, float alpha, float spin)
{
    for (int k = 0; k < kHaloGroups; ++k)
    {
        juce::Path p (haloGroup[(size_t) k]);
        p.applyTransform (juce::AffineTransform::rotation (spin * (k % 2 == 0 ? 1.0f : -0.7f)).scaled (scale).translated (c.x, c.y));
        g.setColour (skc::brass.withAlpha (alpha * (0.6f + 0.2f * (float) (k % 3))));
        g.strokePath (p, juce::PathStrokeType (1.25f));
    }
}

// The hills the figure stands between (the grass leans in the wind of your voice), and the room around them.
void LichMap::drawField (juce::Graphics& g)
{
    const juce::Rectangle<float> b (0.0f, 0.0f, (float) sceneRect.getWidth(), (float) artH);
    const float w = b.getWidth();
    g.setColour (skc::brass.withAlpha (0.9f));
    g.fillPath (hillL);
    g.fillPath (hillR);

    juce::Path hatch;
    const float gust = 0.3f + view.level;
    for (const auto& st : grass)
    {
        const float lean = 0.5f * std::sin ((float) time * 1.1f + st.ph) * gust;
        hatch.startNewSubPath (st.x, st.y);
        hatch.lineTo (st.x + lean * st.len, st.y - st.len);
    }
    g.setColour (kInk.withAlpha (0.88f));
    g.strokePath (hatch, juce::PathStrokeType (1.1f));

    const int room = param (pRoomAmount) < 0.5f ? 0 : juce::jlimit (0, 4, (int) std::lround (param (pRoom)));
    const juce::PathStrokeType line (1.2f);
    if (room == 1)         // cave: teeth hanging from the roof
    {
        for (int i = 0; i < 7; ++i)
        {
            const float x = (i + 0.5f) * w / 7.0f, len = (22.0f + (float) ((i * 37) % 55)) * sc;
            juce::Path t;
            t.startNewSubPath (x - 14.0f, -2.0f); t.lineTo (x + 14.0f, -2.0f); t.lineTo (x + 3.0f * (float) ((i % 3) - 1), len); t.closeSubPath();
            g.setColour (kInk); g.fillPath (t);
            g.setColour (skc::brass.withAlpha (0.75f)); g.strokePath (t, line);
        }
    }
    else if (room == 2)    // hall: two columns
    {
        for (float x : { 0.1f, 0.9f })
        {
            const juce::Rectangle<float> col (w * x - 11.0f, -2.0f, 22.0f, b.getHeight() + 4.0f);
            g.setColour (kInk); g.fillRect (col);
            g.setColour (skc::brass.withAlpha (0.7f)); g.drawRect (col, 1.2f);
            for (int k = 1; k < 4; ++k) g.drawLine (col.getX() + 5.5f * (float) k, col.getY(), col.getX() + 5.5f * (float) k, col.getBottom(), 0.8f);
        }
    }
    else if (room == 3)    // forest: trunks, hatched
    {
        juce::Random tr (5);
        for (float x : { 0.07f, 0.2f, 0.8f, 0.93f })
        {
            const juce::Rectangle<float> trunk (w * x - 7.0f, -2.0f, 14.0f, groundY - 30.0f + 30.0f * x);
            g.setColour (kInk); g.fillRect (trunk);
            g.setColour (skc::brass.withAlpha (0.75f));
            for (int k = 0; k < 14; ++k)
            {
                const float yy = trunk.getY() + tr.nextFloat() * trunk.getHeight(), xx = trunk.getX() + 2.0f + tr.nextFloat() * 10.0f;
                g.drawLine (xx, yy, xx + 2.0f, yy + 8.0f, 1.0f);
            }
        }
    }
    else if (room == 4)    // open: a cold sun over the hills
    {
        const juce::Point<float> sun (w * 0.8f, groundY - 100.0f * sc);
        const float r0 = 34.0f * sc;
        g.setColour (skc::brass.withAlpha (0.8f));
        g.drawEllipse (sun.x - r0, sun.y - r0, r0 * 2.0f, r0 * 2.0f, 1.4f);
        for (int k = 0; k < 14; ++k)
        {
            const float a = 6.2832f * (float) k / 14.0f;
            g.drawLine (sun.x + std::cos (a) * (r0 + 5.0f), sun.y + std::sin (a) * (r0 + 5.0f), sun.x + std::cos (a) * (r0 + 15.0f), sun.y + std::sin (a) * (r0 + 15.0f), 1.0f);
        }
    }
}

// The cowled figure, in units where one unit is s pixels, (0, 0) is the middle of its hat's brim, and it stands 1.85 units below that.
// Each creature has its own head; all of them bristle with growl and rasp, and look out through a burning eye.
void LichMap::drawFigure (juce::Graphics& g, juce::Point<float> c, float s, int creature, float alpha)
{
    using F = juce::Point<float>;
    auto P = [&] (float x, float y) { return F (c.x + x * s, c.y + y * s); };
    auto poly = [&] (std::initializer_list<F> pts, bool close = true)
    {
        juce::Path p;
        bool first = true;
        for (auto q : pts) { if (first) p.startNewSubPath (P (q.x, q.y)); else p.lineTo (P (q.x, q.y)); first = false; }
        if (close) p.closeSubPath();
        return p;
    };
    auto inkFill = [&] (const juce::Path& p, float edge = 0.7f)
    {
        g.setColour (kInk.withAlpha (alpha)); g.fillPath (p);
        g.setColour (skc::brass.withAlpha (edge * alpha)); g.strokePath (p, juce::PathStrokeType (1.3f));
    };
    auto dome = [&] (float w, float h)
    {
        juce::Path p;
        p.startNewSubPath (P (-w, 0.02f));
        p.cubicTo (P (-w, -h * 1.35f), P (w, -h * 1.35f), P (w, 0.02f));
        p.closeSubPath();
        return p;
    };
    auto cone = [&] (float tipX, float tipY, float baseHalf)
    {
        juce::Path p;
        p.startNewSubPath (P (-baseHalf, 0.02f));
        p.quadraticTo (P (-baseHalf * 0.5f, tipY * 0.5f), P (tipX, tipY));
        p.quadraticTo (P (baseHalf * 0.5f, tipY * 0.5f), P (baseHalf, 0.02f));
        p.closeSubPath();
        return p;
    };
    const float t = (float) time;

    // wisps, hair and tentacles hang behind the body
    if (creature == 1)
    {
        g.setColour (skc::brass.withAlpha (0.6f * alpha));
        for (int i = 0; i < 6; ++i)
        {
            const float x = -0.5f + 0.2f * (float) i, sw = 0.08f * std::sin (t * 1.6f + (float) i);
            juce::Path w;
            w.startNewSubPath (P (x, 1.8f));
            w.cubicTo (P (x + sw, 2.0f), P (x - sw, 2.2f), P (x + sw * 1.5f, 2.45f));
            g.strokePath (w, juce::PathStrokeType (1.2f));
        }
    }
    if (creature == 3)
    {
        g.setColour (skc::brass.withAlpha (0.55f * alpha));
        for (int i = 0; i < 10; ++i)
        {
            const float side = i < 5 ? -1.0f : 1.0f, k = (float) (i % 5), sw = 0.07f * std::sin (t * 1.3f + (float) i);
            juce::Path h;
            h.startNewSubPath (P (side * (0.18f + 0.06f * k), -0.2f));
            h.cubicTo (P (side * (0.5f + 0.08f * k), 0.3f), P (side * (0.45f + 0.08f * k) + sw, 1.1f), P (side * (0.55f + 0.1f * k) + sw * 2.0f, 2.0f));
            g.strokePath (h, juce::PathStrokeType (1.0f));
        }
    }

    // the body: black, with an orange edge, then the fur on it
    auto body = poly ({ F (-0.30f, 0.05f), F (-0.42f, 0.5f), F (-0.56f, 1.2f), F (-0.6f, 1.85f), F (0.6f, 1.85f), F (0.56f, 1.2f), F (0.42f, 0.5f), F (0.30f, 0.05f) });
    inkFill (body, 0.5f);
    {
        juce::Path strokes;
        for (const auto& f : fur)
        {
            const float y = 0.05f + 1.8f * f.t;
            const float a = f.lean + (f.x > 0.0f ? 1.0f : -1.0f) * bristle * 0.6f + 0.05f * std::sin (t * 1.7f + f.t * 9.0f + f.x * 5.0f) * (0.4f + bristle);
            const float len = f.len * (1.0f + 0.7f * bristle);
            strokes.startNewSubPath (P (f.x, y));
            strokes.lineTo (P (f.x + std::sin (a) * len, y + std::cos (a) * len));
        }
        g.setColour (skc::brass.withAlpha (0.92f * alpha));
        g.strokePath (strokes, juce::PathStrokeType (1.1f));
    }

    // the head
    float brimX = 0.95f, brimY = 0.13f;
    switch (creature)
    {
        case 0:  inkFill (dome (0.52f, 0.5f)); brimX = 0.55f; brimY = 0.10f; break;
        case 1:  inkFill (cone (0.0f, -1.75f, 0.36f)); brimX = 0.42f; brimY = 0.07f; break;
        case 3:  inkFill (dome (0.42f, 0.6f)); brimX = 0.46f; brimY = 0.08f; break;
        case 4:
            inkFill (poly ({ F (-0.42f, 0.02f), F (-0.40f, -0.66f), F (0.40f, -0.66f), F (0.42f, 0.02f) }));
            g.setColour (skc::brass.withAlpha (0.8f * alpha));
            g.drawLine (P (-0.41f, -0.3f).x, P (-0.41f, -0.3f).y, P (0.41f, -0.3f).x, P (0.41f, -0.3f).y, 1.3f);
            for (float x : { -0.3f, 0.0f, 0.3f }) g.fillEllipse (P (x, -0.3f).x - 2.0f, P (x, -0.3f).y - 2.0f, 4.0f, 4.0f);
            brimX = 0.52f; brimY = 0.08f; break;
        case 5: case 6:
        {
            inkFill (dome (0.46f, 0.5f));
            for (float side : { -1.0f, 1.0f })
            {
                const float reach = creature == 6 ? 1.25f : 0.95f, rise = creature == 6 ? -0.9f : -1.05f;
                juce::Path h;
                h.startNewSubPath (P (side * 0.34f, -0.45f));
                h.quadraticTo (P (side * reach, -0.55f), P (side * (reach - 0.12f), rise - 0.35f));
                h.quadraticTo (P (side * (reach - 0.4f), -0.85f), P (side * 0.4f, -0.2f));
                h.closeSubPath();
                inkFill (h);
            }
            if (creature == 6)
                for (int i = 0; i < 5; ++i)
                    inkFill (poly ({ F (-0.3f + 0.15f * (float) i, -0.62f), F (-0.26f + 0.15f * (float) i, -0.82f - 0.05f * (float) (2 - std::abs (i - 2))), F (-0.22f + 0.15f * (float) i, -0.62f) }), 0.5f);
            brimX = 0.58f; brimY = 0.10f; break;
        }
        case 7:
            inkFill (dome (0.62f, 0.45f));
            for (float side : { -1.0f, 1.0f }) inkFill (poly ({ F (side * 0.18f, 0.16f), F (side * 0.27f, -0.14f), F (side * 0.3f, 0.16f) }), 0.9f);
            brimX = 0.68f; brimY = 0.11f; break;
        case 8:
        {
            juce::Path hat;
            hat.startNewSubPath (P (-0.36f, 0.02f)); hat.quadraticTo (P (-0.2f, -0.7f), P (0.55f, -0.85f)); hat.quadraticTo (P (0.2f, -0.45f), P (0.36f, 0.02f)); hat.closeSubPath();
            inkFill (hat);
            for (float side : { -1.0f, 1.0f })
            {
                const float tw = 0.04f * std::sin (t * 1.7f + side);
                inkFill (poly ({ F (side * 0.5f, -0.06f), F (side * 1.4f, -0.4f + tw), F (side * 0.52f, 0.2f) }));
            }
            brimX = 0.62f; brimY = 0.10f; break;
        }
        case 9:
            inkFill (dome (0.48f, 0.48f));
            g.setColour (skc::brass.withAlpha (0.85f * alpha));
            for (float side : { -1.0f, 1.0f })
            {
                const float tw = 0.1f * std::sin (t * 3.1f + side * 1.3f);
                juce::Path a;
                a.startNewSubPath (P (side * 0.2f, -0.55f));
                a.quadraticTo (P (side * 0.5f, -1.4f), P (side * (1.1f + tw), -1.55f));
                g.strokePath (a, juce::PathStrokeType (1.5f));
            }
            brimX = 0.55f; brimY = 0.09f; break;
        case 10:
            inkFill (cone (0.0f, -1.2f, 0.42f));
            g.setColour (skc::brass.withAlpha (0.8f * alpha));
            for (int i = 0; i < 6; ++i)
            {
                const float side = i < 3 ? -1.0f : 1.0f, x = side * (0.3f + 0.2f * (float) (i % 3)), sw = 0.12f * std::sin (t * 1.6f + (float) i * 1.1f);
                juce::Path te;
                te.startNewSubPath (P (x, 0.1f));
                te.cubicTo (P (x + sw, 0.5f), P (x - sw, 0.8f), P (x + sw * 1.4f, 1.1f + 0.08f * (float) (i % 3)));
                g.strokePath (te, juce::PathStrokeType (1.8f));
            }
            break;
        case 11:
        {
            inkFill (poly ({ F (-0.5f, 0.02f), F (-0.5f, -0.7f), F (0.5f, -0.7f), F (0.5f, 0.02f) }));
            g.setColour (skc::brass.withAlpha (0.8f * alpha));
            for (float x : { -0.42f, 0.42f }) for (float y : { -0.6f, -0.1f }) g.fillEllipse (P (x, y).x - 2.0f, P (x, y).y - 2.0f, 4.0f, 4.0f);
            for (int i = 0; i < 4; ++i) g.drawLine (P (-0.25f, 0.2f + 0.08f * (float) i).x, P (-0.25f, 0.2f + 0.08f * (float) i).y, P (0.25f, 0.2f + 0.08f * (float) i).x, P (0.25f, 0.2f + 0.08f * (float) i).y, 1.0f);
            g.drawLine (P (0.0f, -0.7f).x, P (0.0f, -0.7f).y, P (0.0f, -1.1f).x, P (0.0f, -1.1f).y, 1.4f);
            glow (g, P (0.0f, -1.14f), 0.1f * s, skc::brass, alpha * (0.3f + 0.6f * (std::fmod (t, 1.0f) < 0.5f ? 1.0f : 0.2f)));
            brimX = 0.0f; break;
        }
        default: inkFill (cone (0.05f, -1.25f, 0.42f)); break;   // the Lich: a pointed hat
    }
    if (brimX > 0.0f)
    {
        juce::Path brim;
        brim.addEllipse (c.x - brimX * s, c.y - brimY * s, brimX * 2.0f * s, brimY * 2.0f * s);
        inkFill (brim, 0.8f);
    }

    // the eye (jaw: how wide it opens; eyes: how it burns), or more of them
    const float open = 0.3f + 0.7f * juce::jmin (1.0f, jaw * 0.9f + 0.4f * eyes);
    auto eye = [&] (float x, float y, float size)
    {
        const auto e = P (x, y);
        glow (g, e, 0.5f * s * size * (0.5f + eyes), skc::brass, alpha * (0.15f + 0.4f * eyes));
        juce::Path al;
        const float ew = 0.17f * size, eh = 0.12f * size * open;
        al.startNewSubPath (P (x - ew, y));
        al.quadraticTo (P (x, y - eh * 2.0f), P (x + ew, y));
        al.quadraticTo (P (x, y + eh * 2.0f), P (x - ew, y));
        al.closeSubPath();
        g.setColour (skc::brass.withAlpha ((0.6f + 0.4f * eyes) * alpha)); g.fillPath (al);
        g.setColour (kInk.withAlpha (alpha));
        const float pr = (0.05f + 0.03f * view.level) * size * s;
        g.fillEllipse (e.x - pr * 0.7f, e.y - pr, pr * 1.4f, pr * 2.0f * juce::jmin (1.0f, open + 0.2f));
    };
    if (creature == 9)       { for (int i = 0; i < 5; ++i) eye (-0.42f + 0.21f * (float) i, 0.0f, 0.42f); }
    else if (creature == 11) { const auto e = P (0.0f, -0.35f); g.setColour (skc::brass.withAlpha ((0.5f + 0.5f * eyes) * alpha)); g.fillRect (e.x - 0.2f * s, e.y - 0.05f * s * open, 0.4f * s, 0.1f * s * open + 1.0f); }
    else
    {
        eye (0.0f, 0.0f, 1.0f);
        if (creature == 10) for (float side : { -1.0f, 1.0f }) eye (side * 0.62f, 0.0f, 0.5f);
    }
}

void LichMap::paint (juce::Graphics& g)
{
    beginClip (g);
    if (artW != getWidth() || artH != getHeight()) buildArt();

    // the backing of the creature list (the chain draws its own)
    if (skc::soft) skc::softInset (g, listPanel.toFloat(), 10.0f);
    else
    {
        g.setColour (skc::bg.withAlpha (0.88f));
        g.fillRoundedRectangle (listPanel.toFloat(), 3.0f);
        g.setColour (skc::border);
        g.drawRoundedRectangle (listPanel.toFloat().reduced (0.5f), 3.0f, 1.0f);
    }

    // the scene, in its own window in the middle of the plate
    {
        juce::Graphics::ScopedSaveState ss (g);
        if (skc::soft) { juce::Path clip; clip.addRoundedRectangle (sceneRect.toFloat().reduced (0.0f, 8.0f), 10.0f); g.reduceClipRegion (clip);
                      // the scene stands in a dark-red display with a faint chevron texture (as Vessel's)
                      const auto sr = sceneRect.toFloat();
                      g.setGradientFill (juce::ColourGradient (skc::bg.interpolatedWith (skc::brass, 0.24f), sr.getCentreX(), sr.getCentreY(), skc::bg.interpolatedWith (skc::brass, 0.07f), sr.getX(), sr.getY(), true));
                      g.fillRect (sr);
                      g.setColour (skc::brass.withAlpha (0.07f));
                      for (float x = sr.getX() - 200.0f; x < sr.getRight(); x += 14.0f) { g.drawLine (x, sr.getBottom(), x + 200.0f, sr.getY(), 1.0f); g.drawLine (x + 200.0f, sr.getBottom(), x, sr.getY(), 1.0f); } }
        else g.reduceClipRegion (sceneRect);
        g.addTransform (juce::AffineTransform::translation ((float) sceneRect.getX(), 0.0f));
        paintScene (g);
    }
    if (skc::soft) { g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (sceneRect.toFloat().reduced (0.5f, 8.5f), 10.0f, 1.2f); }
    else { g.setColour (skc::border); g.drawRect (sceneRect.toFloat().expanded (0.0f, -1.0f), 1.0f); }
    endClip (g);
}

// (the scene's own coordinates: 0, 0 is its top left corner)
void LichMap::paintScene (juce::Graphics& g)
{
    const juce::Rectangle<float> b (0.0f, 0.0f, (float) sceneRect.getWidth(), (float) artH);
    const int creature = juce::jlimit (0, kNumCreatures - 1, (int) std::lround (param (pCreature)));
    const float dist = juce::jlimit (0.0f, 1.0f, param (pDistance) / 100.0f);

    // the figure: bigger with Size, broader with Chest, farther up the valley with Distance; between words it breathes
    const float s = 58.0f * sc * std::pow (2.0f, -param (pSize) / 26.0f) * (0.94f + 0.12f * param (pChest) / 100.0f) * (1.0f - 0.45f * dist)
                    * (1.0f + 0.015f * view.idle * std::sin ((float) time * 1.3f));
    const auto c = juce::Point<float> (b.getCentreX(), groundY - 56.0f * sc * dist - 1.85f * s);

    // the halo of runes behind it, with one fainter ring more for the breath
    const float haloScale = 0.9f * sc * (1.0f - 0.3f * dist) * (1.0f + 0.1f * view.level);
    const float br = param (pBreath) / 100.0f;
    if (br > 0.02f) drawHalo (g, c, haloScale * 1.2f, 0.35f * br, -haloAngle * 0.7f);
    drawHalo (g, c, haloScale, 0.9f, haloAngle);

    drawField (g);

    // the voice underneath: a big dark shape behind the figure
    if (const float un = param (pUnder) / 100.0f; un > 0.02f)
        drawFigure (g, { c.x, c.y - s * 0.5f }, s * 1.45f, creature, 0.10f + 0.25f * un * (0.4f + 0.6f * juce::jmin (1.0f, view.level * 1.5f)));

    // the pack: faint copies, each a little to the side
    if (const float pk = param (pPack) / 100.0f; pk > 0.01f)
    {
        const int n = juce::jlimit (1, (int) Dsp::kPack, (int) std::lround (param (pPackCount)));
        for (int k = n - 1; k >= 0; --k)
        {
            const float side = (k % 2 == 0 ? -1.0f : 1.0f) * (float) (k / 2 + 1);
            const float dx = side * s * 0.62f + 4.0f * std::sin ((float) time * 0.7f + (float) k);
            const float dy = -std::abs (side) * s * 0.05f + 3.0f * std::cos ((float) time * 0.5f + (float) k * 1.7f);
            drawFigure (g, { c.x + dx, c.y + dy }, s * (0.9f - 0.04f * std::abs (side)), creature, (0.15f + 0.35f * pk) / (1.0f + 0.25f * std::abs (side)));
        }
    }
    drawFigure (g, c, s, creature, 1.0f);

    // the read-outs sit on small dark plates (the hills are bright)
    auto tag = [&] (const juce::String& text, juce::Rectangle<float> r)
    {
        g.setFont (skc::sans (9.0f, true));
        const float tw = juce::jmin (r.getWidth(), juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text) + 10.0f);
        const auto box = r.withLeft (r.getRight() - tw);
        g.setColour (kInk.withAlpha (0.72f));
        g.fillRoundedRectangle (box, 3.0f);
        g.setColour (skc::spark.withAlpha (0.9f));
        g.drawFittedText (text, box.toNearestInt().reduced (4, 0), juce::Justification::centred, 1, 0.8f);
    };
    tag (juce::String (kCreatures[creature]).toUpperCase(), { b.getRight() - 154.0f, b.getBottom() - 24.0f, 146.0f, 13.0f });
    {
        juce::String st;
        if (view.f0 > 0.0f) st = juce::String ((int) std::lround (view.f0)) + " Hz";
        else if (view.idle > 0.05f) st = juce::String (kIdles[juce::jlimit (0, 4, (int) std::lround (param (pIdle)))]).toUpperCase();
        if (st.isNotEmpty()) tag (st, { b.getRight() - 154.0f, b.getBottom() - 39.0f, 146.0f, 13.0f });
    }
    if (isMouseOverOrDragging())
        infoBox (g, { 8.0f, 14.0f, 172.0f, 28.0f }, "Drag up and down: pitch, sideways: size", false);
}

void LichMap::mouseDown (const juce::MouseEvent& e)
{
    dragStart = e.position;
    dragBegin (pPitch, pSize);
}

void LichMap::mouseDrag (const juce::MouseEvent& e)
{
    dragSet (pPitch, dragV0 - (e.position.y - dragStart.y) / 5.0f);    // (the plate is 212 high: 5 px a semitone)
    dragSet (pSize, dragH0 - (e.position.x - dragStart.x) / 9.0f);     // to the right: a bigger creature
}

void LichMap::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void LichMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pPitch, pSize }); }

//==============================================================================
namespace
{
    using sk::ui::Knob;
    using sk::ui::Row;
    using sk::ui::ToggleRow;

    // a small gold caption on the plate: paints text, takes no clicks
    class LichCaption : public juce::Component
    {
    public:
        explicit LichCaption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::brass);
            g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.18f));
            g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
        }
    private:
        juce::String text;
    };

    // the small gear on the plate: opens a call-out
    class LichGear : public juce::Button
    {
    public:
        LichGear() : juce::Button ("extras") {}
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

    // A choice parameter as a stepper: the label, and under it a box with the current choice between two arrows
    // (click the left third for the previous, anywhere else for the next).
    class ChoiceStep : public juce::Component, public juce::SettableTooltipClient,
                       private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
    {
    public:
        ChoiceStep (sk::SkProcessorBase& p, int paramIndex, const juce::String& labelText)
            : proc (p), idx (paramIndex), label (labelText)
        {
            setTooltip (p.paramHelp (paramIndex));
            proc.state->addParameterListener (proc.info (idx).id, this);
        }
        ~ChoiceStep() override { proc.state->removeParameterListener (proc.info (idx).id, this); cancelPendingUpdate(); }

        void paint (juce::Graphics& g) override
        {
            const int n = proc.info (idx).numChoices, cur = juce::jlimit (0, n - 1, (int) std::lround (proc.getParam (idx)));
            g.setFont (skc::sans (11.5f));
            g.setColour (skc::dim);
            g.drawText (skc::tr (label), 0, 0, getWidth(), 15, juce::Justification::centredLeft, true);
            const auto box = juce::Rectangle<float> (0.0f, 16.0f, (float) getWidth(), (float) getHeight() - 16.0f).reduced (0.5f);
            g.setColour (skc::bg.withAlpha (0.6f));
            g.fillRoundedRectangle (box, 3.0f);
            g.setColour (hover ? skc::brass : skc::border);
            g.drawRoundedRectangle (box, 3.0f, 1.0f);
            for (int side = 0; side < 2; ++side)
            {
                const float x = side == 0 ? box.getX() + 8.0f : box.getRight() - 8.0f, d = side == 0 ? 1.0f : -1.0f, cy = box.getCentreY();
                juce::Path ch;
                ch.startNewSubPath (x + d * 2.5f, cy - 3.5f);
                ch.lineTo (x - d * 1.5f, cy);
                ch.lineTo (x + d * 2.5f, cy + 3.5f);
                g.setColour (hover && ((side == 0) == (hoverX < getWidth() / 3)) ? skc::brass : skc::dim);
                g.strokePath (ch, juce::PathStrokeType (1.2f));
            }
            g.setColour (skc::text);
            g.setFont (skc::sans (11.0f, true));
            g.drawFittedText (skc::tr (juce::String (proc.info (idx).choices[cur])), box.toNearestInt().reduced (15, 0), juce::Justification::centred, 1, 0.7f);
        }
        void mouseMove (const juce::MouseEvent& e) override { hover = true; hoverX = e.x; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int n = proc.info (idx).numChoices, cur = (int) std::lround (proc.getParam (idx));
            const int next = e.x < getWidth() / 3 ? (cur + n - 1) % n : (cur + 1) % n;
            proc.setParamFromUi (idx, (float) next);
            repaint();
        }
    private:
        void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
        void handleAsyncUpdate() override { repaint(); }
        sk::SkProcessorBase& proc;
        int idx;
        juce::String label;
        bool hover = false;
        int hoverX = 0;
    };

    // A column of controls, stacked down a card: sliders (30 high), steppers, switches, buttons and notes. An entry can sit
    // beside the one before it (`adv` 0 on the first), as the Bark stepper and its FIRE button do.
    class Stack : public juce::Component
    {
    public:
        explicit Stack (sk::SkProcessorBase& p) : proc (p) {}

        void slider (int param, const juce::String& label = {})
        {
            auto r = std::make_unique<Row> (proc, param, label);
            r->setStacked (true);
            add (std::move (r), 30, 33);
        }
        void toggle (int param, const juce::String& label = {}) { add (std::make_unique<ToggleRow> (proc, param, label), 22, 26); }
        void stepper (int param, const juce::String& label, int x = 0, int w = -1, int adv = 33)
        {
            add (std::make_unique<ChoiceStep> (proc, param, label), 30, adv, x, w);
        }
        void button (const juce::String& text, std::function<void()> fn, int x = 0, int w = -1, int dy = 0, int h = 28, int adv = 34)
        {
            auto b = std::make_unique<sk::ui::TextButton> (text);
            b->onClick = std::move (fn);
            add (std::move (b), h, adv, x, w, dy);
        }
        void custom (std::unique_ptr<juce::Component> c, int h) { add (std::move (c), h, h + 4); }
        void note (const juce::String& text)
        {
            if (text.isEmpty()) return;
            add (std::make_unique<sk::ui::Note> (text), 15, 19);
            es.back().note = static_cast<sk::ui::Note*> (es.back().c.get());
        }

        void resized() override
        {
            int y = 0;
            for (auto& e : es)
            {
                const int w = e.w < 0 ? getWidth() - e.x : e.w;
                int h = e.h, adv = e.adv;
                if (e.note != nullptr) { h = juce::jmin (e.note->heightFor (w), juce::jmax (0, getHeight() - y)); adv = h + 4; }
                e.c->setBounds (e.x, y + e.dy, w, h);
                y += adv;
            }
        }

    private:
        struct E { std::unique_ptr<juce::Component> c; int x, w, h, adv, dy; sk::ui::Note* note; };
        void add (std::unique_ptr<juce::Component> c, int h, int adv, int x = 0, int w = -1, int dy = 0)
        {
            addAndMakeVisible (*c);
            es.push_back ({ std::move (c), x, w, h, adv, dy, nullptr });
        }
        sk::SkProcessorBase& proc;
        std::vector<E> es;
    };

    // Two dials side by side
    class TwoDials : public juce::Component
    {
    public:
        TwoDials (sk::SkProcessorBase& p, int a, int b) : left (p, a, {}), right (p, b, {}) { addAndMakeVisible (left); addAndMakeVisible (right); }
        void resized() override
        {
            left.setBounds (0, 0, getWidth() / 2, getHeight());
            right.setBounds (getWidth() / 2, 0, getWidth() - getWidth() / 2, getHeight());
        }
    private:
        Knob left, right;
    };

    // The Beast's four recordings (memory slots 1 to 4): click a row to load one, x to clear it, drop files on a row
    // to fill it and the empty ones after it. The row the Beast is playing is lit.
    class BeastSlots : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
    {
    public:
        explicit BeastSlots (LichProcessor& p) : proc (p) { startTimerHz (6); }

        void paint (juce::Graphics& g) override
        {
            const float rh = (float) getHeight() / 4.0f;
            for (int k = 0; k < 4; ++k)
            {
                const auto r = juce::Rectangle<float> (0.0f, k * rh, (float) getWidth(), rh).reduced (0.0f, 1.0f);
                const bool has = (view.beastMask >> k & 1) != 0, playing = view.beastPlaying == k + 1;
                g.setColour (dropRow == k ? skc::brass.withAlpha (0.3f) : (playing && has ? skc::brass.withAlpha (0.16f) : skc::panel.darker (0.2f)));
                g.fillRoundedRectangle (r, 2.5f);
                g.setColour (playing && has ? skc::brass : (hover == k ? skc::dim : skc::border));
                g.drawRoundedRectangle (r.reduced (0.5f), 2.5f, 1.0f);
                g.setFont (skc::sans (10.0f, true));
                g.setColour (has ? skc::brass : skc::dim);
                g.drawText (juce::String (k + 1), r.withWidth (14.0f).translated (4.0f, 0.0f), juce::Justification::centredLeft, false);
                g.setFont (skc::sans (10.0f, has));
                g.setColour (has ? skc::text : skc::dim);
                const juce::String nm = has ? name (k) : juce::String ("click or drop a sound");
                g.drawFittedText (nm, r.withTrimmedLeft (18.0f).withTrimmedRight (has ? 16.0f : 4.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
                if (has)
                {
                    g.setColour (hover == k && hoverX ? skc::text : skc::dim);
                    g.drawText ("x", r.withLeft (r.getRight() - 14.0f), juce::Justification::centred, false);
                }
            }
        }
        void mouseMove (const juce::MouseEvent& e) override
        {
            const int k = rowAt (e.y); const bool x = e.x > getWidth() - 16;
            if (k != hover || x != hoverX) { hover = k; hoverX = x; repaint(); }
        }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int k = rowAt (e.y);
            if (k < 0) return;
            if ((view.beastMask >> k & 1) != 0 && e.x > getWidth() - 16) { clear (k); return; }
            chooser = std::make_unique<juce::FileChooser> ("A recording for the Beast", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [this, k] (const juce::FileChooser& fc) { const auto f = fc.getResult(); if (f != juce::File()) loadFiles ({ f }, k); });
        }
        bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
        void fileDragMove (const juce::StringArray&, int, int y) override { const int k = rowAt (y); if (k != dropRow) { dropRow = k; repaint(); } }
        void fileDragExit (const juce::StringArray&) override { dropRow = -1; repaint(); }
        void filesDropped (const juce::StringArray& files, int, int y) override
        {
            dropRow = -1;
            std::vector<juce::File> fs;
            for (auto& f : files) if (sk::render::isAudioFile (f)) fs.push_back (juce::File (f));
            loadFiles (fs, juce::jmax (0, rowAt (y)));
        }

        // files dropped anywhere on the plate's list: into the first empty rows
        void add (const std::vector<juce::File>& fs)
        {
            int k = 0;
            while (k < 3 && (view.beastMask >> k & 1) != 0) ++k;
            loadFiles (fs, k);
        }

    private:
        int rowAt (int y) const { return juce::jlimit (-1, 3, y * 4 / juce::jmax (1, getHeight())); }
        juce::String name (int k) const
        {
            const auto n = proc.state->state.getProperty ("beastName" + juce::String (k + 1), "").toString();
            return n.isNotEmpty() ? n : juce::String ("Sound ") + juce::String (k + 1);
        }
        // every file decoded first, then one copy of the memory (back-to-back single loads would keep only the last)
        void loadFiles (const std::vector<juce::File>& fs, int first)
        {
            std::vector<sk::render::SlotLoad> loads;
            int k = first;
            for (auto& f : fs)
            {
                if (k > 3) break;
                std::vector<float> a, m; juce::String err;
                if (! sk::render::loadPacked (f, Dsp::kMemSeconds, a, m, err)) continue;
                loads.push_back ({ k + 1, std::move (a), m.size() >= 4 ? (double) m[0] : 48000.0, m.size() >= 4 ? m[3] : 1.0f });
                proc.state->state.setProperty ("beastName" + juce::String (k + 1), f.getFileNameWithoutExtension(), nullptr);
                ++k;
            }
            if (! loads.empty()) sk::render::setMemorySlots (proc, loads);
            if (proc.getParam (pBeast) < 0.5f && ! loads.empty()) proc.setParamFromUi (pBeast, 50.0f);   // a first sound: hear it
            repaint();
        }
        void clear (int k)
        {
            sk::render::setMemorySlot (proc, k + 1, {}, proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0, 0.0f);
            proc.state->state.setProperty ("beastName" + juce::String (k + 1), "", nullptr);
            repaint();
        }
        void timerCallback() override { if (proc.copyView (view)) repaint(); }

        LichProcessor& proc;
        Dsp::View view;
        int hover = -1, dropRow = -1;
        bool hoverX = false;
        std::unique_ptr<juce::FileChooser> chooser;
    };

    // RENDER: record a take (RECORD A TAKE) or load one, and drag out four takes rendered with the whole line in view
    // (LichRender.h): take 1 as set, takes 2 to 4 varied. They render again in the background whenever a setting changes.
    class RenderPane : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
    {
    public:
        explicit RenderPane (LichProcessor& p)
            : proc (p), sound (p, Dsp::kMemSeconds),
              set (p, "Lich", [] (const sk::rite::TakeSet<LichProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<LichProcessor>::Out& out)
              {
                  if (s.meta.size() < 5 || s.params.size() < (size_t) kNumParams) return false;
                  std::vector<float> prm (s.params.begin(), s.params.begin() + kNumParams);
                  const double rate = s.meta[0] > 1000.0f ? (double) s.meta[0] : s.rate;
                  std::vector<std::vector<float>> L, R; std::vector<std::string> labels;
                  if (! lch::render::renderTakes (prm, s.audio, s.meta, rate, s.seed, L, R, labels, &cancel)) return false;
                  for (size_t k = 0; k < L.size(); ++k) { out.L.push_back (std::move (L[k])); out.R.push_back (std::move (R[k])); out.labels.push_back (labels[k]); }
                  out.rate = rate;
                  return true;
              })
        {
            auto mk = [this] (const juce::String& t, std::function<void()> fn)
            {
                auto b = std::make_unique<sk::ui::TextButton> (t);
                b->onClick = std::move (fn);
                addAndMakeVisible (*b);
                return b;
            };
            arm = mk ("RECORD A TAKE", [this] { proc.sendCommand (cmdArm); });
            arm->setTooltip ("Arm, then say the line once on the track: it is recorded (up to 10 s, it stops after a pause) and rendered. Click again to cancel.");
            load = mk ("LOAD A TAKE", [this] { sound.browse ([this] (const juce::String& e) { msg = e; }); });
            load->setTooltip ("Load a recorded line from a file (up to 10 s) instead of recording it.");
            forget = mk ("FORGET THE TAKE", [this]
            {
                sk::render::setMemorySlot (proc, 0, {}, proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0, 0.0f);
                proc.state->state.setProperty ("soundName", "", nullptr);
                sound.refresh();
            });
            chip.readyText = "DRAG THE TAKES";
            chip.busyText = "RENDERING...";
            chip.files = [this] { return set.files(); };
            chip.busy = [this] { return sound.hasSound() && set.busy(); };
            chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
            chip.setTooltip ("Four takes of your line: 1 as set, 2 to 4 varied. Drag them onto a track. Right-click to save a copy.");
            addAndMakeVisible (chip);
            addAndMakeVisible (note);
            startTimerHz (10);
        }

        juce::String info() const
        {
            if (view.recording) return "recording";
            if (view.armed) return "armed";
            if (! sound.hasSound()) return "no take";
            return set.busy() ? juce::String ("rendering") : juce::String (sound.seconds(), 1) + " s";
        }

        void resized() override
        {
            const int cw = (getWidth() - 13) / 2;
            arm->setBounds (0, 4, cw, 28);
            load->setBounds (0, 38, cw, 24);
            forget->setBounds (0, 66, cw, 24);
            chip.setBounds (cw + 13, 4, cw, 86);
            note.setBounds (cw + 13, 96, cw, juce::jmin (getHeight() - 96, note.heightFor (cw)));
        }
        void paint (juce::Graphics& g) override
        {
            const int cw = (getWidth() - 13) / 2;
            auto r = juce::Rectangle<float> (0.0f, 98.0f, (float) cw, (float) getHeight() - 98.0f);
            g.setColour (dropping ? skc::brass.withAlpha (0.25f) : skc::panel.darker (0.25f));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (dropping ? skc::brass : skc::border);
            g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
            // the take's waveform, or how far the recording has got
            const auto& w = sound.wave();
            auto wr = r.reduced (6.0f, 18.0f).withTrimmedTop (2.0f);
            if (sound.hasSound() && ! w.empty())
            {
                g.setColour (skc::brass.withAlpha (0.8f));
                const float bw = wr.getWidth() / (float) w.size();
                for (size_t i = 0; i < w.size(); ++i)
                {
                    const float h = juce::jlimit (0.5f, wr.getHeight() * 0.5f, w[i] * wr.getHeight() * 0.5f);
                    g.fillRect (wr.getX() + i * bw, wr.getCentreY() - h, juce::jmax (1.0f, bw - 0.4f), 2.0f * h);
                }
            }
            if (view.recording)
            {
                g.setColour (skc::brass);
                g.fillRect (wr.withWidth (wr.getWidth() * juce::jlimit (0.0f, 1.0f, view.recProgress)).withHeight (3.0f).withY (wr.getBottom() - 3.0f));
            }
            g.setFont (skc::sans (10.0f, true));
            g.setColour (sound.hasSound() ? skc::text : skc::dim);
            const juce::String top = msg.isNotEmpty() ? msg
                : view.recording ? juce::String ("RECORDING: say the line")
                : view.armed ? juce::String ("ARMED: say the line on the track")
                : sound.hasSound() ? sound.soundName() + "  " + juce::String (sound.seconds(), 1) + " s"
                : juce::String ("no take: RECORD A TAKE or drop a file here");
            g.drawFittedText (top, r.reduced (6.0f, 2.0f).withHeight (14.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        }

        bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
        void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
        void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
        void filesDropped (const juce::StringArray& files, int, int) override
        {
            dropping = false;
            for (auto& f : files)
                if (sk::render::isAudioFile (f)) { juce::String err; if (! sound.load (juce::File (f), err)) msg = err; else msg.clear(); break; }
            repaint();
        }

    private:
        void timerCallback() override
        {
            if (proc.copyView (view))
            {
                const bool changed = sound.poll (view.memVersion);
                if (lastCaptures >= 0 && view.captures != lastCaptures) { sound.captured(); msg.clear(); }
                lastCaptures = view.captures;
                set.poll (changed, sound.hasSound());
                arm->setButtonText (view.recording ? "RECORDING" : (view.armed ? "ARMED..." : "RECORD A TAKE"));
            }
            chip.repaint();
            if (isShowing()) repaint();
        }

        LichProcessor& proc;
        sk::rite::SoundBox<LichProcessor> sound;
        sk::rite::TakeSet<LichProcessor> set;
        sk::rite::DragSet chip;
        sk::ui::Note note { "The whole line is analysed before it is rendered: steadier pitch than live, no octave slips, no latency, the tail kept, the Beast included." };
        std::unique_ptr<sk::ui::TextButton> arm, load, forget;
        Dsp::View view;
        juce::String msg;
        int lastCaptures = -1;
        bool dropping = false;
    };

    // The gear's pop-up: what you set once
    class ExtrasPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit ExtrasPanel (sk::SkProcessorBase& p) : proc (p)
        {
            int y = title (0, "THE VOICE", 8);
            y = row (pClean, y); y = row (pVary, y); y = row (pWidth, y); y = row (pCeiling, y);
            y = title (1, "ECHO", y + 6);
            y = row (pEchoTime, y); y = row (pEchoRepeats, y);
            y = title (2, "BETWEEN WORDS", y + 6);
            auto id = std::make_unique<sk::ui::ChoiceGrid> (p, pIdle, 5);
            y = put (std::move (id), y, 24);
            y = row (pIdleLevel, y);
            y = title (3, "LISTENING AND RENDERING", y + 6);
            headphones = put2 (std::make_unique<ToggleRow> (p, p.headphonesParam(), "Headphones (Binaural)"), y);
            lfe = put2 (std::make_unique<Row> (p, p.lfeParam(), "LFE Send"), y);
            put2 (std::make_unique<ToggleRow> (p, p.lockParam(), "Lock Randomness (repeatable)"), y);
            auto* reroll = put2 (std::make_unique<sk::ui::TextButton> ("RESEED"), y, 28);
            reroll->onClick = [this] { proc.reroll(); };
            reroll->setTooltip ("Draw a new random seed: the pack, the takes of Variation and the other random choices.");
            setSize (300, y + 6);
            update();
            sk::motion::decorateSliders (*this);
            startTimerHz (5);
        }
        ~ExtrasPanel() override { stopTimer(); }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (skc::brass);
            g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.15f));
            for (auto& t : titles) g.drawText (t.second, 14, t.first, 272, 16, juce::Justification::centredLeft, false);
        }

    private:
        int title (int i, const char* text, int y) { titles[(size_t) i] = { y, text }; return y + 21; }
        int put (std::unique_ptr<juce::Component> c, int y, int h) { c->setBounds (14, y, 272, h); addAndMakeVisible (*c); owned.push_back (std::move (c)); return y + h + 4; }
        template <class C> C* put2 (std::unique_ptr<C> c, int& y, int h = 22) { auto* raw = c.get(); y = put (std::move (c), y, h); return raw; }
        int row (int param, int y) { return put (std::make_unique<Row> (proc, param, juce::String()), y, 22); }
        void timerCallback() override { update(); }
        void update()
        {
            const bool surround = proc.getOutputMode() >= 2;
            lfe->setDimmed (! surround, "5.1 / 7.1 only");
            headphones->setAlpha (surround ? 0.4f : 1.0f);
            headphones->setInterceptsMouseClicks (! surround, ! surround);
        }

        sk::SkProcessorBase& proc;
        std::vector<std::unique_ptr<juce::Component>> owned;
        std::array<std::pair<int, juce::String>, 4> titles;
        ToggleRow* headphones = nullptr;
        Row* lfe = nullptr;
    };

    //==========================================================================
    // What you hear: one line for each part, how much of it is on, and a dot that switches it off and back on.
    // Drag along a bar to set the amount. The voice's own bar is a meter.
    class HearList : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        HearList (LichProcessor& p, std::function<void()> openBeast) : proc (p), beastPage (std::move (openBeast)) { startTimerHz (15); }

        void paint (juce::Graphics& g) override
        {
            for (int i = 0; i < kLines; ++i)
            {
                const auto r = line (i);
                const float amount = shown (i);
                const bool on = i == 0 || amount > 0.004f, hov = hover == i;
                const auto d = dot (i);
                g.setColour (on ? skc::brass : skc::bg);
                g.fillEllipse (d);
                g.setColour (on ? skc::brass : (hov ? skc::text : skc::dim));
                g.drawEllipse (d.reduced (0.5f), 1.1f);

                g.setColour (on || hov ? skc::text : skc::dim);
                g.setFont (grimoire::on() ? grimoire::display (13.5f) : skc::sans (11.5f, on));
                g.drawText (skc::tr (kNames[i]), r.withLeft (24.0f).withWidth (54.0f), juce::Justification::centredLeft, false);

                const auto t = bar (i);
                g.setColour (skc::text.withAlpha (0.09f));
                g.fillRect (t);
                const float w = i == 0 ? meter : amount;
                if (w > 0.004f) { g.setColour (skc::brass.withAlpha (on ? 1.0f : 0.4f)); g.fillRect (t.withWidth (juce::jmax (2.0f, t.getWidth() * w))); }

                g.setColour (on ? skc::text : skc::dim);
                g.setFont (skc::sans (10.5f, on));
                g.drawFittedText (value (i), r.withLeft (t.getRight() + 10.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
            }
        }

        juce::String getTooltip() override
        {
            static const char* const tips[kLines] = {
                "Your voice as the creature, and how loud it is now. Pitch and Size are on card I.",
                "The growl in your own throat pulses. Click the dot to switch it off and on, drag the bar to set it.",
                "Air and whisper in the shape of your words. Click the dot to switch it off and on, drag the bar to set it.",
                "A second, lower voice under yours. Click the dot to switch it off and on, drag the bar to set it.",
                "More throats beside yours, each with its own timing. Click the dot to switch it off and on, drag the bar to set it.",
                "Your own animal recordings, cut to your words. Click the name to choose the recordings, or drop files here." };
            return hover >= 0 ? juce::String (tips[hover]) : juce::String();
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            const int i = lineAt (e.position);
            if (i != hover) { hover = i; repaint(); }
            const bool click = i > 0 && (dotSide (e.position) || onBar (e.position) || i == kBeastLine);
            setMouseCursor (click ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int i = lineAt (e.position);
            held = -1;
            if (i <= 0) return;
            if (dotSide (e.position)) { toggle (i); return; }
            if (onBar (e.position))
            {
                held = i;
                if (auto* par = proc.state->getParameter (proc.info (kParam[i]).id)) par->beginChangeGesture();
                setFrom (e.position.x);
                return;
            }
            if (i == kBeastLine && beastPage) beastPage();
        }
        void mouseDrag (const juce::MouseEvent& e) override { if (held > 0) setFrom (e.position.x); }
        void mouseUp (const juce::MouseEvent&) override
        {
            if (held > 0) if (auto* par = proc.state->getParameter (proc.info (kParam[held]).id)) par->endChangeGesture();
            held = -1;
        }

    private:
        static constexpr int kLines = 6, kBeastLine = 5;
        static inline const char* const kNames[kLines] = { "Voice", "Growl", "Breath", "Under", "Pack", "Beast" };
        static inline const int kParam[kLines] = { pPitch, pGrowl, pBreath, pUnder, pPack, pBeast };

        juce::Rectangle<float> line (int i) const { const float h = (float) getHeight() / (float) kLines; return { 0.0f, h * (float) i, (float) getWidth(), h }; }
        juce::Rectangle<float> dot (int i) const { return juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ 9.0f, line (i).getCentreY() }); }
        juce::Rectangle<float> bar (int i) const { return { 80.0f, line (i).getCentreY() - 3.0f, (float) getWidth() - 80.0f - 100.0f, 6.0f }; }
        int lineAt (juce::Point<float> p) const { return juce::jlimit (0, kLines - 1, (int) (p.y * (float) kLines / (float) juce::jmax (1, getHeight()))); }
        static bool dotSide (juce::Point<float> p) { return p.x < 22.0f; }
        bool onBar (juce::Point<float> p) const { return p.x >= 78.0f && p.x <= bar (0).getRight() + 4.0f; }

        float shown (int i) const { return i == 0 ? 1.0f : juce::jlimit (0.0f, 1.0f, proc.getParam (kParam[i]) / 100.0f); }
        juce::String choice (int param) const
        {
            const auto& inf = proc.info (param);
            return skc::tr (juce::String (inf.choices[juce::jlimit (0, inf.numChoices - 1, (int) std::lround (proc.getParam (param)))]));
        }
        juce::String value (int i) const
        {
            if (i == 0) return (proc.getParam (pInput) > 0.5f ? choice (pInput) + ", " : juce::String()) + skc::formatValue (proc.info (pPitch), proc.getParam (pPitch));
            if (i == kBeastLine && view.beastMask == 0) return skc::tr ("drop a sound");
            const float v = proc.getParam (kParam[i]);
            if (v < 0.5f) return skc::tr ("off");
            const auto pc = juce::String (juce::roundToInt (v)) + " %";
            if (i == 1) return pc + "  " + choice (pGrowlType);
            if (i == 3) return pc + "  " + choice (pUnderDepth);
            if (i == 4) return pc + "  x " + juce::String (juce::roundToInt (proc.getParam (pPackCount)));
            return pc;
        }
        void toggle (int i)
        {
            const float v = proc.getParam (kParam[i]);
            if (v > 0.5f) { memory[(size_t) i] = v; proc.setParamFromUi (kParam[i], 0.0f); }
            else proc.setParamFromUi (kParam[i], memory[(size_t) i] > 0.5f ? memory[(size_t) i] : 50.0f);
            repaint();
        }
        void setFrom (float x)
        {
            const auto b = bar (held);
            if (auto* par = proc.state->getParameter (proc.info (kParam[held]).id))
                par->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, std::round ((x - b.getX()) / b.getWidth() * 100.0f) / 100.0f));
            repaint();
        }
        void timerCallback() override
        {
            proc.copyView (view);
            meter += (juce::jlimit (0.0f, 1.0f, view.voice) - meter) * 0.5f;
            if (isShowing()) repaint();
        }

        LichProcessor& proc;
        std::function<void()> beastPage;
        Dsp::View view;
        float meter = 0.0f;
        int hover = -1, held = -1;
        std::array<float, kLines> memory {};   // the amount a part had before its dot switched it off
    };

    //==========================================================================
    // The plate's right panel. Three pages in one place: what you hear, the Beast's recordings, the rendered takes.
    // (The takes stay alive while hidden, so they keep rendering in the background.)
    class HearPanel : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
    {
    public:
        enum Page { hear, beast, takes };

        HearPanel (LichProcessor& p, std::function<void()> openGear)
            : list (p, [this] { show (beast); }), input (p, pInput, 2), slots (p), render (p), left (p), right (p)
        {
            addAndMakeVisible (list);
            addAndMakeVisible (input);
            addChildComponent (slots);
            addChildComponent (left);
            addChildComponent (right);
            addChildComponent (render);
            left.slider (pBeast, "Beast");
            left.stepper (pBeastSound, "Sound");
            right.slider (pBeastFollow, "Follow");
            right.slider (pBeastShape, "Shape");
            right.slider (pBeastPitch, "Pitch");
            beastKey.setTooltip ("Your own animal recordings under the voice: up to four, cut to your words.");
            takesKey.setTooltip ("Record or load a line and drag out four finished takes of it.");
            back.setTooltip ("Back to what you hear.");
            gear.setTooltip ("More: clean, variation, spread, ceiling, echo time and repeats, the sound between words, headphones, LFE send, lock randomness and RESEED.");
            beastKey.onClick = [this] { show (beast); };
            takesKey.onClick = [this] { show (takes); };
            back.onClick = [this] { show (hear); };
            gear.onClick = std::move (openGear);
            addAndMakeVisible (beastKey);
            addAndMakeVisible (takesKey);
            addChildComponent (back);
            addAndMakeVisible (gear);
            startTimerHz (4);
        }

        void show (Page p)
        {
            page = p;
            for (auto* c : { (juce::Component*) &list, (juce::Component*) &input, (juce::Component*) &beastKey, (juce::Component*) &takesKey, (juce::Component*) &gear }) c->setVisible (p == hear);
            for (auto* c : { (juce::Component*) &slots, (juce::Component*) &left, (juce::Component*) &right }) c->setVisible (p == beast);
            render.setVisible (p == takes);
            back.setVisible (p != hear);
            repaint();
        }
        juce::Component& gearButton() { return gear; }

        void resized() override
        {
            const int w = getWidth(), h = getHeight();
            gear.setBounds (w - 30, 7, 22, 22);
            back.setBounds (w - 74, 7, 62, 22);
            list.setBounds (10, 30, w - 20, h - 30 - 38);
            input.setBounds (10, h - 34, 156, 26);
            beastKey.setBounds (172, h - 32, 58, 22);
            takesKey.setBounds (236, h - 32, 66, 22);
            render.setBounds (12, 32, w - 24, h - 40);
            const int cw = (w - 24 - 14) / 2;
            slots.setBounds (12, 34, cw, 84);
            left.setBounds (12, 124, cw, h - 130);
            right.setBounds (12 + cw + 14, 34, cw, h - 40);
        }

        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            skc::softInset (g, b, 10.0f);
            g.setColour (skc::brass);
            g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.12f));
            g.drawText (skc::tr (page == hear ? "WHAT YOU HEAR" : page == beast ? "THE BEAST" : "RENDER TAKES"), 12, 9, 220, 18, juce::Justification::centredLeft, false);
            g.setFont (skc::sans (10.0f));
            g.setColour (skc::dim);
            if (page == hear) g.drawFittedText (render.info() == "no take" ? skc::tr ("latency 74 ms") : skc::tr ("take: ") + render.info(), getWidth() - 102, getHeight() - 32, 92, 22, juce::Justification::centredRight, 1, 0.7f);
            if (page == beast)
                g.drawFittedText (skc::tr ("They play only while you speak, as loud as you are."), 12 + (getWidth() - 38) / 2 + 14, 136, (getWidth() - 38) / 2, 40, juce::Justification::topLeft, 2, 0.8f);
        }

        bool isInterestedInFileDrag (const juce::StringArray& files) override { return page != takes && sk::rite::wantsAudio (files); }
        void filesDropped (const juce::StringArray& files, int, int) override
        {
            std::vector<juce::File> fs;
            for (auto& f : files) if (sk::render::isAudioFile (f)) fs.push_back (juce::File (f));
            slots.add (fs);
            show (beast);
        }

    private:
        void timerCallback() override { if (page == hear && isShowing()) repaint (getWidth() - 110, getHeight() - 34, 110, 30); }

        HearList list;
        sk::ui::ChoiceGrid input;
        BeastSlots slots;
        RenderPane render;
        Stack left, right;
        sk::ui::TextButton beastKey { "BEAST" }, takesKey { "TAKES" }, back { "BACK" };
        LichGear gear;
        Page page = hear;
    };
}

namespace
{
    // The creature list: a pick also sets that creature's voice (LichParams.h). Only a click does this, so a preset or a session
    // that names a creature keeps its own values.
    class CreatureList : public sk::ui::ChoiceGrid
    {
    public:
        explicit CreatureList (sk::SkProcessorBase& p) : ChoiceGrid (p, lch::pCreature, 2), owner (p) {}
        void mouseDown (const juce::MouseEvent& e) override
        {
            ChoiceGrid::mouseDown (e);
            const float* v = lch::creatureVoice (current());
            for (int i = 0; i < lch::kNumVoiceParams; ++i) owner.setParamFromUi (lch::kVoiceParams[i], v[i]);
        }
    private:
        sk::SkProcessorBase& owner;
    };
}

//==============================================================================
LichEditor::LichEditor (LichProcessor& p)
    : Editor (p, { "Li", "ch", "your voice, undead",
                   "LICH", "UNDEAD VOICE", { "LICH" }, sk::ui::Emblem::eye, 3, "BOOK II", 2, 4 }),
      map (p)
{
    setMap (map);

    // the plate (860 x 212): the creatures at the left, the figure in the middle, what you hear at the right
    plate (std::make_unique<LichCaption> ("CREATURE"), { 18, 11, 140, 18 });
    {
        auto cg = std::make_unique<CreatureList> (proc);
        cg->setListStyle (true);
        plate (std::move (cg), { 14, 32, 152, 156 });   // six rows of 26
    }
    plate (std::make_unique<HearPanel> (p, [this] { openExtras(); }), LichMap::hearPanel);

    auto grid = [&p] (int param, int cols) { return std::make_unique<sk::ui::ChoiceGrid> (p, param, cols); };

    // ---- the row of four cards (a 34 px header, a 226 px body, a 46 px foot): from the throat outwards
    wideCard (0, "VOICE", "how high, how big");
    {
        auto s = std::make_unique<Stack> (proc);
        s->custom (std::make_unique<TwoDials> (proc, pPitch, pSize), 104);
        s->slider (pChest);
        s->slider (pAlive);
        s->note ("Alive: the small unevenness of a real throat.");
        custom (0, std::move (s), 226);
    }
    wideCard (0, "THROAT", "what it does with your words");
    {
        auto s = std::make_unique<Stack> (proc);
        s->custom (std::make_unique<Knob> (proc, pGrowl, juce::String()), 104);
        s->custom (grid (pGrowlType, 4), 26);
        s->slider (pBreath);
        s->note ("The growl follows how hard you push.");
        custom (0, std::move (s), 226);
    }
    wideCard (0, "OTHERS", "who speaks with you");
    {
        auto s = std::make_unique<Stack> (proc);
        s->custom (std::make_unique<TwoDials> (proc, pUnder, pPack), 80);
        s->custom (grid (pUnderDepth, 3), 24);
        s->slider (pPackCount);
        s->slider (pLoose);
        s->custom (grid (pPackPitch, 2), 44);
        custom (0, std::move (s), 226);
    }
    wideCard (0, "PLACE", "where it stands");
    {
        auto s = std::make_unique<Stack> (proc);
        s->custom (grid (pRoom, 5), 26);
        s->slider (pRoomAmount);
        s->slider (pDistance);
        s->slider (pEcho);
        s->slider (pMix);
        s->slider (pOutput);
        custom (0, std::move (s), 226);
    }

    enableLightMode();
    finish();
}

void LichEditor::openExtras()
{
    popup.open (std::make_unique<ExtrasPanel> (proc), map.getBounds().translated (LichMap::hearPanel.getX() + LichMap::hearPanel.getWidth() - 30, 7).withSize (22, 22), this);
}

void LichEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    Dsp::View v;
    const bool have = static_cast<LichProcessor&> (proc).copyView (v);
    labels.add ("VOICE");    values.add (have && v.voiced && v.f0 > 0.0f ? juce::String ((int) std::lround (v.f0)) + " Hz" : juce::String ("-"));
    labels.add ("MIC");      values.add (have ? juce::String (v.quiet ? "quiet" : "open") : juce::String ("-"));
    rightLabel = "PITCH";
    rightValue = fmt (pPitch);
}
