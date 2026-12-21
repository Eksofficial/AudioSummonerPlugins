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
    haloAngle += 0.0015f + 0.004f * view.level + 0.012f * view.dead * (0.3f + view.level) + 0.03f * barkS;
    eyes += ((0.25f + 0.75f * juce::jmin (1.0f, view.level * 1.5f)) * (0.4f + 0.6f * view.rasp) - eyes) * 0.3f;
    bristle += (juce::jmin (1.0f, view.growl * 0.8f + view.rasp * 0.5f + view.possessed * 0.5f) - bristle) * 0.2f;
    barkS += (view.bark - barkS) * 0.4f;
}

// The scene is made of short strokes, built once for the size of the map: the hills with their dark hatching,
// the halo of runes (in twelve groups, so rot can chip pieces away) and the fur of the figure.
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

void LichMap::drawHalo (juce::Graphics& g, juce::Point<float> c, float scale, float alpha, float spin, float chip)
{
    juce::Random chips (31);
    for (int k = 0; k < kHaloGroups; ++k)
    {
        if (chips.nextFloat() < chip) continue;   // rot chips pieces away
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

    const int room = juce::jlimit (0, 4, (int) std::lround (param (pEnv)));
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
    const float rot = view.rotNow;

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
        int i = 0;
        for (const auto& f : fur)
        {
            ++i;
            if (rot > 0.02f && (float) ((i * 2654435761u) >> 24) / 255.0f < rot * 0.55f) continue;   // rot thins the fur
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
        if (creature == 10 || view.tier == 2) for (float side : { -1.0f, 1.0f }) eye (side * 0.62f, 0.0f, 0.5f);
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
    static const float sizeScale[4] = { 0.8f, 1.0f, 1.1f, 1.28f };
    const int sizeIdx = juce::jlimit (0, 3, (int) std::lround (param (pSize)));

    // the figure: bigger with the throat and Size, farther up the valley with Distance; a bark makes it rear up, idle breathes
    juce::Random shake ((juce::int64) (time * 60.0));
    const float sh = 6.0f * view.possessed * sc;
    const float s = 58.0f * sc * std::pow (2.0f, -param (pThroat) / 48.0f) * sizeScale[sizeIdx] * (1.0f - 0.45f * dist)
                    * (1.0f + 0.10f * barkS + 0.015f * view.idle * std::sin ((float) time * 1.3f));
    const float feetY = groundY - 56.0f * sc * dist;
    const auto c = juce::Point<float> (b.getCentreX() + sh * (shake.nextFloat() - 0.5f), feetY - 1.85f * s + sh * (shake.nextFloat() - 0.5f));

    // the halo of runes behind it, with the Dead as fainter rings round it
    const float chip = view.rotNow * 0.5f;
    const float haloScale = 0.9f * sc * (1.0f - 0.3f * dist) * (1.0f + 0.1f * view.level + 0.1f * barkS);
    for (int i = 0; i < Dsp::NDEAD; ++i)
    {
        const float present = juce::jlimit (0.0f, 1.0f, view.dead * 1.2f) * (0.35f + 0.65f * view.deadLevel[(size_t) i]);
        if (present < 0.02f) continue;
        drawHalo (g, c, haloScale * (1.12f + 0.15f * (float) i), 0.3f * present, haloAngle * (i % 2 == 0 ? -0.7f : 0.9f), chip);
    }
    drawHalo (g, c, haloScale, 0.9f + 0.1f * barkS, haloAngle, chip);

    drawField (g);

    // the doubles: faint copies, each a little to the side (the ghost skulls of the plate)
    if (view.doubles > 0.01f)
    {
        const int n = juce::jlimit (1, 8, view.doubleCount);
        for (int k = 0; k < n; ++k)
        {
            const float side = (k % 2 == 0 ? -1.0f : 1.0f) * (float) (k / 2 + 1);
            const float dx = side * s * 0.45f + 4.0f * std::sin ((float) time * 0.7f + (float) k);
            const float dy = -std::abs (side) * s * 0.05f + 3.0f * std::cos ((float) time * 0.5f + (float) k * 1.7f);
            drawFigure (g, { c.x + dx, c.y + dy }, s * (0.92f - 0.03f * std::abs (side)), creature, juce::jlimit (0.0f, 0.3f, 0.06f + 0.22f * view.doubles) / (1.0f + 0.25f * std::abs (side)));
        }
    }
    if (view.secondCreature >= 0 && param (pSecondLevel) > 0.5f)
        drawFigure (g, { c.x - s * 1.5f, c.y + s * 0.2f }, s * 0.7f, view.secondCreature, 0.15f + 0.4f * view.second);

    drawFigure (g, c, s, creature, 1.0f);

    if (view.whisper > 0.0f)
    {
        // the whisper closing in, just before the words
        const float r = s * (3.2f - 1.8f * view.whisper);
        g.setColour (skc::brass.withAlpha (0.4f * view.whisper));
        g.drawEllipse (c.x - r, c.y - r * 0.8f, r * 2.0f, r * 1.6f, 1.0f);
    }

    // the drag cursor: pitch up/down, rot sideways
    {
        const float x = b.getX() + 16.0f + (b.getWidth() - 32.0f) * param (pRot) / 100.0f;
        const float y = b.getBottom() - 22.0f - (b.getHeight() - 56.0f) * (param (pPitch) + 24.0f) / 36.0f;
        g.setColour (skc::spark.withAlpha (0.8f));
        g.drawEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f, 1.2f);
    }

    // the read-outs sit on small dark plates (the hills are bright)
    auto tag = [&] (const juce::String& text, juce::Rectangle<float> r, juce::Justification j)
    {
        g.setFont (skc::sans (9.0f, true));
        const float tw = juce::jmin (r.getWidth(), juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text) + 10.0f);
        const auto box = j == juce::Justification::centredRight ? r.withLeft (r.getRight() - tw) : r.withWidth (tw);
        g.setColour (kInk.withAlpha (0.72f));
        g.fillRoundedRectangle (box, 3.0f);
        g.setColour (skc::spark.withAlpha (0.9f));
        g.drawFittedText (text, box.toNearestInt().reduced (4, 0), juce::Justification::centred, 1, 0.8f);
    };
    tag (juce::String (kCreatures[creature]).toUpperCase(), { b.getRight() - 154.0f, b.getBottom() - 19.0f, 146.0f, 13.0f }, juce::Justification::centredRight);
    {
        juce::String st;
        if (view.gated) st = "GATED";
        else if (view.f0 > 0.0f) st = juce::String ((int) std::lround (view.f0)) + " Hz";
        if (view.idle > 0.05f) st = juce::String (kIdles[juce::jlimit (0, 4, (int) std::lround (param (pIdle)))]).toUpperCase();
        if (view.possessed > 0.3f) st = "POSSESSED";
        if (st.isNotEmpty())
            tag (st, { b.getRight() - 154.0f, b.getBottom() - 34.0f, 146.0f, 13.0f }, juce::Justification::centredRight);
    }
    if (view.rotNow > 0.01f)
        tag ("ROT " + juce::String ((int) std::lround (view.rotNow * 100.0f)) + " %", { 8.0f, b.getBottom() - 19.0f, 90.0f, 13.0f }, juce::Justification::centredLeft);
    if (isMouseOverOrDragging())
        infoBox (g, { 8.0f, 8.0f, 150.0f, 28.0f }, "Drag up and down: pitch, sideways: rot", false);
}

void LichMap::mouseDown (const juce::MouseEvent& e)
{
    dragStart = e.position;
    dragBegin (pPitch, pRot);
}

void LichMap::mouseDrag (const juce::MouseEvent& e)
{
    dragSet (pPitch, dragV0 - (e.position.y - dragStart.y) / 5.0f);    // (the plate is 212 high: 5 px a semitone, 2.6 px a percent of rot)
    dragSet (pRot, dragH0 + (e.position.x - dragStart.x) / 2.6f);
}

void LichMap::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void LichMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pPitch, pRot }); }

//==============================================================================
namespace
{
    using sk::ui::Knob;
    using sk::ui::Row;
    using sk::ui::ToggleRow;

    constexpr int kStages = LichChain::kStages;

    float n01 (sk::SkProcessorBase& p, int idx)
    {
        const auto& in = p.info (idx);
        return juce::jlimit (0.0f, 1.0f, (p.getParam (idx) - in.lo) / (in.hi - in.lo));
    }

    juce::String choiceName (sk::SkProcessorBase& p, int param)
    {
        const auto& inf = p.info (param);
        const int i = juce::jlimit (0, juce::jmax (0, inf.numChoices - 1), (int) std::lround (p.getParam (param)));
        return inf.choices != nullptr ? juce::String (inf.choices[i]) : juce::String();
    }

    // the twelve modules in signal order, and the parameter that says how much of each is on
    struct ModDef { const char* name; int param; };
    const ModDef kChain[12] = {
        { "Growl", pGrowl }, { "Sub", pSub }, { "Doubles", pDoubles }, { "Harmony", pHarmony },
        { "Spirit", pSpirit }, { "Chorus", pChorus }, { "Tremble", pTremble }, { "Hex", pHex },
        { "Grave Echo", pEcho }, { "Second Voice", pSecondLevel }, { "Pre-whisper", pPreWhisper }, { "Possession", pPossess }
    };

    // the stages the big card can show: the name, the line under it, and a tip for the pane
    struct StageDef { const char* name; const char* line; const char* tip; };
    const StageDef kDefs[kStages] = {
        { "Input",        "What you feed it, and how it is cleaned.",       "Voice follows your pitch and is the cleanest. Instrument is for drums, chords and effects. Leveler steadies your level; Polish closes the gaps and takes the hiss off. Pitch Tracking off: no detection, fixed shifts." },
        { "Creature",     "How big, how dangerous, and what it does.",      "" },
        { "Growl",        "A growl inside your words.",                     "It follows your pitch and loudness. Pick the kind of growl on the right." },
        { "Sub",          "A voice an octave or two below.",                "Follows your pitch, one or two octaves down." },
        { "Doubles",      "One voice becomes many.",                        "Each copy is a little late, off pitch and in its own place. They stand beside the skull." },
        { "Harmony",      "A creature singing along with you.",             "A second creature voice, at the interval you choose." },
        { "Spirit",       "A thin ghost an octave above.",                  "A thin, airy ghost of the voice, an octave above." },
        { "Chorus",       "Slow and wide.",                                 "A slow, wide chorus on the creature's voice." },
        { "Tremble",      "A trembling pitch.",                             "A trembling pitch on top of the creature's own." },
        { "Hex",          "A metallic, inhuman edge.",                      "Ring modulation. Low is a buzzing rattle, high is cold metal." },
        { "Grave Echo",   "Echoes that darken as they repeat.",             "Echoes of the creature, darkening as they repeat." },
        { "Second Voice", "A second creature underneath.",                  "A second creature under the first, with its own pitch: the possessed double voice." },
        { "Pre-whisper",  "Your words, backwards, just before.",            "Your words whispered backwards just before you say them. Adds about 0.4 s of latency while it is on." },
        { "Possession",   "Pitch jumps and stuttering syllables.",          "Sudden pitch jumps, octave drops and stuttering syllables, wilder the higher it is." },
        { "Beast",        "Your animal recordings under the voice.",        "Load up to four recordings (click a row, or drop files on it). They play only while you speak, as loud as you are." },
        { "Render",       "A take, rendered with the whole line in view.",  "" }
    };

    // how much of a module's own knob is on (0 to 1): what its power button turns on and off
    float knobAmount (sk::SkProcessorBase& p, int m)
    {
        const int param = kChain[m].param;
        float amount = n01 (p, param);
        if (param == pSecondLevel && (int) std::lround (p.getParam (pSecond)) == 0) amount = 0.0f;   // no second voice
        return amount;
    }

    // is this module's Tier / Size share switched off by its power button (3.4.0)
    bool macroMuted (sk::SkProcessorBase& p, int m)
    {
        const int bit = Dsp::muteBit (kChain[m].param);
        return bit >= 0 && (((int) std::lround (p.getParam (pMacroMute)) >> bit) & 1) != 0;
    }

    // what Tier and Size add on top of the knob (they play even with the knob at 0, unless its power button muted them)
    float macroAmount (sk::SkProcessorBase& p, int m)
    {
        if (macroMuted (p, m)) return 0.0f;
        const int param = kChain[m].param;
        const int tierIdx = (int) std::lround (p.getParam (pTier)), size = (int) std::lround (p.getParam (pSize));
        if (param == pSecondLevel) return tierIdx == 2 && (int) std::lround (p.getParam (pSecond)) == 0 ? 0.4f : 0.0f;   // a Boss's lower voice
        return (float) Dsp::macroAdd (param, tierIdx, size);
    }

    // how much of a module plays (0 to 1): the knob and what Tier and Size add
    float moduleAmount (sk::SkProcessorBase& p, int m)
    {
        return juce::jmin (1.0f, knobAmount (p, m) + juce::jmax (0.0f, macroAmount (p, m)));
    }

    juce::String moduleValue (sk::SkProcessorBase& p, int m)
    {
        if (moduleAmount (p, m) <= 0.001f) return "off";
        const int param = kChain[m].param;
        const float add = macroAmount (p, m);
        const int tierIdx = (int) std::lround (p.getParam (pTier)), size = (int) std::lround (p.getParam (pSize));
        const bool bySize = Dsp::macroAdd (param, 0, size) > 0.0, byTier = Dsp::macroAdd (param, tierIdx, 1) > Dsp::macroAdd (param, 0, 1);
        const juce::String from = bySize && byTier ? "TIER + SIZE" : bySize ? "SIZE" : "TIER";
        if (knobAmount (p, m) <= 0.001f)   // on only through Tier / Size: say so (its power button mutes that too)
            return param == pSecondLevel ? juce::String ("BOSS VOICE") : from + " " + juce::String (juce::roundToInt (add * 100.0f)) + "%";
        const auto v = param == pSecondLevel ? choiceName (p, pSecond) : skc::formatValue (p.info (param), p.getParam (param));
        return add > 0.001f ? v + " +" + juce::String (juce::roundToInt (add * 100.0f)) : v;
    }

    // The little pictures of the stages (a 40 x 40 box, drawn as strokes)
    juce::Path glyphPath (int stage)
    {
        juce::Path p;
        auto svg = [&p] (const char* d) { p.addPath (juce::Drawable::parseSVGPath (d)); };
        auto circle = [&p] (float x, float y, float r) { p.addEllipse (x - r, y - r, r * 2.0f, r * 2.0f); };
        switch (stage)
        {
            case 0:  svg ("M6 20 H10 L13 10 L17 30 L21 12 L25 28 L28 20 H34"); break;
            case 1:  svg ("M20 6 C10 6 7 14 7 21 C7 26 10 28 12 30 V34 H28 V30 C30 28 33 26 33 21 C33 14 30 6 20 6 Z"); circle (14.0f, 21.0f, 3.0f); circle (26.0f, 21.0f, 3.0f); break;
            case 2:  svg ("M6 16 H34 M8 16 L12 26 L16 16 L20 26 L24 16 L28 26 L32 16"); break;
            case 3:  svg ("M4 14 q4 -8 8 0 t8 0 t8 0 t8 0 M20 22 V34 M14 28 L20 34 L26 28"); break;
            case 4:  circle (15.0f, 20.0f, 9.0f); circle (25.0f, 20.0f, 9.0f); break;
            case 5:  svg ("M6 12 H34 M6 20 H34 M6 28 H34"); circle (16.0f, 24.0f, 3.0f); circle (26.0f, 16.0f, 3.0f); break;
            case 6:  svg ("M20 6 C10 14 10 22 20 24 C30 26 28 34 20 34 M16 12 q4 6 -2 10"); break;
            case 7:  svg ("M4 14 q4 -6 8 0 t8 0 t8 0 t8 0 M4 22 q4 -6 8 0 t8 0 t8 0 t8 0 M4 30 q4 -6 8 0 t8 0 t8 0 t8 0"); break;
            case 8:  svg ("M4 20 q2 -12 4 0 t4 0 t4 0 t4 0 t4 0 t4 0 t4 0 t4 0"); break;
            case 9:  svg ("M20 5 L33 12 V28 L20 35 L7 28 V12 Z M20 5 V35 M7 12 L33 28 M33 12 L7 28"); break;
            case 10: svg ("M8 12 a12 12 0 0 1 0 16 M16 8 a18 18 0 0 1 0 24 M24 4 a24 24 0 0 1 0 32"); break;
            case 11: circle (14.0f, 14.0f, 8.0f); circle (26.0f, 26.0f, 8.0f); break;
            case 12: svg ("M34 20 H8 M16 12 L8 20 L16 28"); break;
            case 13: svg ("M20 20 m0 0 a3 3 0 0 1 6 0 a8 8 0 0 1 -16 0 a13 13 0 0 1 26 0 a18 18 0 0 1 -36 0"); break;
            case 14: svg ("M8 30 C10 22 14 20 20 20 C26 20 30 22 32 30 Z M9 15 L12 8 L15 15 M17 13 L20 5 L23 13 M25 15 L28 8 L31 15"); break;   // the Beast: a paw with claws
            default: svg ("M4 20 L8 20 L10 12 L13 28 L16 16 L19 24 L21 20 L24 20 M27 14 L34 20 L27 26"); break;                               // the render: a take, out
        }
        return p;
    }

    //==========================================================================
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

    // A small card's body: a dial (80 high), then a stack
    class DialStack : public juce::Component
    {
    public:
        DialStack (sk::SkProcessorBase& p, int dialParam, const juce::String& dialLabel, int secondParam = -1) : stack (p)
        {
            dial = std::make_unique<Knob> (p, dialParam, dialLabel);
            addAndMakeVisible (*dial);
            if (secondParam >= 0) { dial2 = std::make_unique<Knob> (p, secondParam, juce::String()); addAndMakeVisible (*dial2); }
            addAndMakeVisible (stack);
        }
        void resized() override
        {
            if (dial2 != nullptr)   // two dials side by side
            {
                dial->setBounds (0, 0, getWidth() / 2, 80);
                dial2->setBounds (getWidth() / 2, 0, getWidth() - getWidth() / 2, 80);
            }
            else dial->setBounds (0, 0, getWidth(), 80);
            stack.setBounds (0, 80, getWidth(), getHeight() - 80);
        }
        Stack stack;
    private:
        std::unique_ptr<Knob> dial, dial2;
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

    // RENDER: record a take (ARM INPUT) or load one, and drag out four takes rendered with the whole line in view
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
            arm = mk ("ARM INPUT", [this] { proc.sendCommand (cmdArm); });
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
            chip.busy = [this] { return set.busy(); };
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
                : juce::String ("no take: ARM INPUT or drop a file here");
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
                arm->setButtonText (view.recording ? "RECORDING" : (view.armed ? "ARMED..." : "ARM INPUT"));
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

    // One stage of the big card: a dial and a tip on the left, the settings on the right (317 x 184 in all)
    class Pane : public juce::Component
    {
    public:
        explicit Pane (sk::SkProcessorBase& p) : left (p), right (p)
        {
            addAndMakeVisible (left);
            addAndMakeVisible (right);
        }
        void setDial (std::unique_ptr<Knob> k) { dial = std::move (k); addAndMakeVisible (*dial); }
        void resized() override
        {
            const int cw = (getWidth() - 13) / 2;
            int ly = 0;
            if (dial != nullptr) { dial->setBounds (0, 0, cw, 100); ly = 100; }
            left.setBounds (0, ly, cw, getHeight() - ly);
            right.setBounds (cw + 13, 0, cw, getHeight());
        }
        Stack left, right;
    private:
        std::unique_ptr<Knob> dial;
    };

    // The gear's pop-up: the rarely used listening and rendering settings, and the latency note
    class ExtrasPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit ExtrasPanel (sk::SkProcessorBase& p) : proc (p), latency ("Pre-whisper adds about 0.4 s of latency while it is on; your DAW compensates for it.")
        {
            headphones = std::make_unique<ToggleRow> (p, p.headphonesParam(), "Headphones (Binaural)");
            lfe = std::make_unique<Row> (p, p.lfeParam(), "LFE Send");
            lock = std::make_unique<ToggleRow> (p, p.lockParam(), "Lock Randomness (repeatable)");
            reroll = std::make_unique<sk::ui::TextButton> ("RESEED");
            reroll->onClick = [this] { proc.reroll(); };
            reroll->setTooltip ("Draw a new random seed: the doubles, the takes of Variation and the other random choices.");
            int y = 30;
            for (juce::Component* c : { (juce::Component*) headphones.get(), (juce::Component*) lfe.get(), (juce::Component*) lock.get() })
            {
                c->setBounds (14, y, 272, 22);
                addAndMakeVisible (*c);
                y += 26;
            }
            reroll->setBounds (14, y + 6, 272, 28);
            addAndMakeVisible (reroll.get());
            y += 6 + 28 + 8;
            const int nh = latency.heightFor (272);
            latency.setBounds (14, y, 272, nh);
            addAndMakeVisible (latency);
            // 1.18: the bass and the glue (on by default)
            mixY = y + nh + 12;
            mixRows[0] = std::make_unique<Row> (p, pWeight, "Weight");
            mixRows[1] = std::make_unique<Row> (p, pGlue, "Glue");
            int my = mixY + 22;
            for (auto& r : mixRows) { r->setBounds (14, my, 272, 22); addAndMakeVisible (*r); my += 26; }
            // 1.13: the Matterize-style slam stage
            slamY = my + 6;
            slamRows[0] = std::make_unique<Row> (p, pSlam, "Slam");
            slamRows[1] = std::make_unique<Row> (p, pSquash, "Squash");
            slamRows[2] = std::make_unique<Row> (p, pPunch, "Punch");
            slamRows[3] = std::make_unique<Row> (p, pCrunch, "Crunch");
            int sy = slamY + 22;
            for (auto& r : slamRows) { r->setBounds (14, sy, 272, 22); addAndMakeVisible (*r); sy += 26; }
            setSize (300, sy + 8);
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
            g.drawText ("LISTENING & RENDERING", 14, 8, 272, 16, juce::Justification::centredLeft, false);
            g.drawText ("MIX-READY AND ALIVE", 14, mixY, 272, 16, juce::Justification::centredLeft, false);
            g.drawText ("SLAM (OFF BY DEFAULT)", 14, slamY, 272, 16, juce::Justification::centredLeft, false);
        }

    private:
        void timerCallback() override { update(); }
        void update()
        {
            const bool surround = proc.getOutputMode() >= 2;
            lfe->setDimmed (! surround, "5.1 / 7.1 only");
            headphones->setAlpha (surround ? 0.4f : 1.0f);
            headphones->setInterceptsMouseClicks (! surround, ! surround);
        }

        sk::SkProcessorBase& proc;
        std::unique_ptr<ToggleRow> headphones, lock;
        std::unique_ptr<Row> lfe;
        std::unique_ptr<sk::ui::TextButton> reroll;
        sk::ui::Note latency;
        std::array<std::unique_ptr<Row>, 4> slamRows;
        std::array<std::unique_ptr<Row>, 2> mixRows;
        int slamY = 200, mixY = 180;
    };

    //==========================================================================
    // The small pictures at the top of the three small cards (viewBox 150 x 46), each reading every parameter on its card.
    void drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box, sk::SkProcessorBase& p)
    {
        const float s = box.getHeight() / 46.0f;
        g.addTransform (juce::AffineTransform::scale (s).translated (box.getCentreX() - 75.0f * s, box.getY()));
        const auto gold = skc::brass, dimGold = skc::brass.withAlpha (0.45f);
        constexpr float twoPi = juce::MathConstants<float>::twoPi, halfPi = juce::MathConstants<float>::halfPi;
        auto hsh = [] (int i, float seed) { const float v = std::sin ((float) i * 12.9898f + seed) * 43758.5453f; return v - std::floor (v); };

        switch (which)
        {
            case 0:   // the voice: Ribcage = the chest, Throat = the neck (a bigger throat is a wider tube), Pitch = how fast the wave runs, Rasp = grit on it
            {
                const float pit = n01 (p, pPitch), thr = n01 (p, pThroat), rib = n01 (p, pRibcage), rasp = n01 (p, pRasp);
                const float cr = 6.0f + 12.0f * rib, rx = cr * 1.25f, cx = 10.0f + rx, cy = 23.0f;
                const float neck = 2.5f + 8.0f * (1.0f - thr);
                const float tubeX = cx + rx * 0.9f;
                g.setColour (dimGold);
                g.drawEllipse (cx - rx, cy - cr, rx * 2.0f, cr * 2.0f, 1.0f);
                g.drawLine (tubeX, cy - neck, 132.0f, cy - neck, 1.0f);
                g.drawLine (tubeX, cy + neck, 132.0f, cy + neck, 1.0f);
                g.drawLine (132.0f, cy - neck, 142.0f, cy - neck - 4.0f, 1.0f);
                g.drawLine (132.0f, cy + neck, 142.0f, cy + neck + 4.0f, 1.0f);
                juce::Path w;
                const float x0 = cx - rx * 0.8f, x1 = 138.0f;
                const float cycles = 2.5f + 7.5f * pit;
                for (int i = 0; i <= 64; ++i)
                {
                    const float x = x0 + (x1 - x0) * (float) i / 64.0f;
                    const float u = (x - cx) / rx;
                    const float half = u < 0.9f ? juce::jmax (neck, cr * std::sqrt (juce::jmax (0.0f, 1.0f - u * u))) : neck;
                    const float ph = (x - x0) / (x1 - x0) * cycles * twoPi;
                    const float y = cy + juce::jlimit (-half + 1.0f, half - 1.0f, std::sin (ph) * half * 0.7f + rasp * (hsh (i, 4.0f) - 0.5f) * half * 1.4f);
                    if (i == 0) w.startNewSubPath (x, y); else w.lineTo (x, y);
                }
                g.setColour (skc::spark);
                g.strokePath (w, juce::PathStrokeType (1.2f));
                break;
            }
            case 1:   // the rot: ribs that go missing with Rot, ghost copies above them for the Dead, a slope for Rot Over Time
            {
                const float dead = n01 (p, pDead), rot = n01 (p, pRot);
                const int dec = juce::jlimit (0, 2, (int) std::lround (p.getParam (pDecay)));
                const int ghosts = (int) std::ceil (dead * 3.0f);
                for (int k = ghosts; k >= 0; --k)
                    for (int i = 0; i < 17; ++i)
                    {
                        const float x = 11.0f + 7.8f * (float) i, h = 8.0f + 14.0f * hsh (i, 2.0f);
                        const bool gone = hsh (i, 5.0f) < rot * 0.85f;
                        const float yb = 42.0f - 5.0f * (float) k;
                        const float al = k == 0 ? 1.0f : dead * 0.55f / (float) k;
                        g.setColour ((k == 0 && ! gone ? gold : dimGold).withAlpha (k == 0 ? (gone ? 0.5f : 1.0f) : al));
                        g.drawLine (x, yb, x, yb - (gone && k == 0 ? h * 0.25f : h), k == 0 ? 1.6f : 1.0f);
                    }
                if (dec > 0)
                {
                    const float dashes[] = { 3.0f, 3.0f };
                    g.setColour (skc::rust.withAlpha (0.8f));
                    g.drawDashedLine (juce::Line<float> (10.0f, 6.0f, 140.0f, dec == 1 ? 20.0f : 38.0f), dashes, 2, 1.0f);
                }
                break;
            }
            default:  // the output: a meter held under the Ceiling (Output sets the height), a spread of wet dots (Spread, Mix) over a dry one
            {
                const float wd = n01 (p, pWidth), mx = n01 (p, pMix);
                // both on one dBFS scale (-30..+6): the bar is a typical -6 dBFS peak moved by Output, so it only goes rust when Output pushes that peak over the Ceiling
                const auto toN = [] (float db) { return juce::jlimit (0.0f, 1.0f, (db + 30.0f) / 36.0f); };
                const float outN = toN (-6.0f + p.getParam (pOutput)), ceilN = toN (p.getParam (pCeiling));
                const float bh = 34.0f * outN, ch = 34.0f * ceilN, top = juce::jmin (bh, ch);
                g.setColour (gold.withAlpha (0.8f));
                g.fillRect (14.0f, 42.0f - top, 16.0f, top);
                if (bh > ch) { g.setColour (skc::rust.withAlpha (0.6f)); g.fillRect (14.0f, 42.0f - bh, 16.0f, bh - ch); }
                const float dashes[] = { 3.0f, 2.0f };
                g.setColour (skc::rust.withAlpha (0.9f));
                g.drawDashedLine (juce::Line<float> (9.0f, 42.0f - ch, 35.0f, 42.0f - ch), dashes, 2, 1.0f);
                g.setColour (dimGold);
                g.drawLine (9.0f, 42.0f, 35.0f, 42.0f, 1.0f);
                const float span = 22.0f + 38.0f * wd;
                for (int i = 0; i < 7; ++i)
                {
                    const float t = (float) i / 6.0f - 0.5f;
                    const float x = 92.0f + t * 2.0f * span, y = 34.0f - 20.0f * (1.0f - 4.0f * t * t);
                    g.setColour (skc::spark.withAlpha (0.2f + 0.8f * mx));
                    g.fillEllipse (x - 2.2f, y - 2.2f, 4.4f, 4.4f);
                }
                g.setColour (skc::text.withAlpha (0.25f + 0.75f * (1.0f - mx)));
                g.fillEllipse (92.0f - 3.0f, 38.0f - 3.0f, 6.0f, 6.0f);
                g.setColour (dimGold);
                g.drawLine (92.0f - 62.0f, 42.0f, 92.0f + 62.0f, 42.0f, 0.8f);
                (void) halfPi;
                break;
            }
        }
    }

    // The big card's picture: the stage's little glyph, its name, the line about it, and how much of it is on
    void drawStageArt (juce::Graphics& g, juce::Rectangle<float> box, sk::SkProcessorBase& p, int stage)
    {
        const auto& d = kDefs[stage];
        const bool isModule = LichChain::isModule (stage);
        const bool on = stage == LichChain::kBeastStage ? n01 (p, pBeast) > 0.001f : (! isModule || moduleAmount (p, stage - 2) > 0.001f);
        const juce::Rectangle<float> gb (box.getX() + 6.0f, box.getY() + 4.0f, 36.0f, 36.0f);
        g.setColour (skc::brass.withAlpha (on ? 1.0f : 0.45f));
        g.strokePath (glyphPath (stage), juce::PathStrokeType (1.5f), juce::AffineTransform::scale (gb.getWidth() / 40.0f).translated (gb.getX(), gb.getY()));

        juce::String value;
        if (stage == 0)      value = choiceName (p, pInput);
        else if (stage == 1) value = choiceName (p, pCreature);
        else if (stage == LichChain::kBeastStage)  value = n01 (p, pBeast) > 0.001f ? skc::formatValue (p.info (pBeast), p.getParam (pBeast)) : juce::String ("off");
        else if (stage == LichChain::kRenderStage) value = juce::String();
        else                 value = moduleValue (p, stage - 2);

        const float tx = box.getX() + 52.0f;
        g.setColour (skc::text);
        g.setFont (grimoire::on() ? grimoire::display (15.0f) : skc::title (11.5f).withExtraKerningFactor (0.1f));
        g.drawFittedText (juce::String (d.name).toUpperCase(), juce::Rectangle<float> (tx, box.getY() + 3.0f, box.getWidth() - 52.0f - 84.0f, 17.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        g.setColour (on ? skc::brass : skc::dim);
        g.setFont (skc::sans (11.5f, true));
        g.drawFittedText (value, juce::Rectangle<float> (box.getRight() - 84.0f, box.getY() + 3.0f, 78.0f, 17.0f).toNearestInt(), juce::Justification::centredRight, 1, 0.7f);
        g.setColour (skc::dim);
        g.setFont (grimoire::on() ? grimoire::italic (12.0f) : skc::sans (10.5f));
        g.drawFittedText (d.line, juce::Rectangle<float> (tx, box.getY() + 21.0f, box.getWidth() - 52.0f - 8.0f, 20.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }
}

//==============================================================================
// The chain on the plate
juce::Rectangle<float> LichChain::chipRect (int stage) const
{
    constexpr float padX = 10.0f, gap = 8.0f;
    const float inner = (float) getWidth() - 2.0f * padX;
    // the top row: what comes in, who it becomes, the Beast under it, the render
    if (stage == 0) return { padX, 10.0f, 84.0f, 30.0f };
    if (stage == 1) return { padX + 90.0f, 10.0f, 112.0f, 30.0f };
    if (stage == kBeastStage)  return { padX + 208.0f, 10.0f, 74.0f, 30.0f };
    if (stage == kRenderStage) return { padX + 288.0f, 10.0f, 74.0f, 30.0f };
    const int m = stage - 2;
    const float cw = (inner - 3.0f * gap) / 4.0f;
    return { padX + (float) (m % 4) * (cw + gap), 50.0f + (float) (m / 4) * 41.0f, cw, 36.0f };
}

juce::Rectangle<float> LichChain::powerRect (int stage) const
{
    const auto r = chipRect (stage);
    return { r.getX(), r.getY(), 22.0f, 20.0f };
}

int LichChain::stageAt (juce::Point<float> p) const
{
    for (int s = 0; s < kStages; ++s)
        if (chipRect (s).contains (p)) return s;
    return -1;
}

void LichChain::setHover (int stage, bool power)
{
    if (stage != hover || power != hoverPower)
    {
        hover = stage; hoverPower = power;
        repaint();
    }
}

void LichChain::mouseMove (const juce::MouseEvent& e)
{
    const int s = stageAt (e.position);
    setHover (s, isModule (s) && powerRect (s).contains (e.position));
    setMouseCursor (s >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void LichChain::mouseDown (const juce::MouseEvent& e)
{
    const int s = stageAt (e.position);
    if (s < 0) return;
    if (isModule (s) && powerRect (s).contains (e.position)) togglePower (s - 2);
    else if (select) select (s);
    repaint();
}

// Off = nothing of the module plays: its knob at zero and what Tier / Size add muted (3.4.0: they kept playing).
// On = the mute lifted and the knob back where it was (or 50 % when nothing else would play). The second voice is on when a creature is chosen and its level is up.
void LichChain::togglePower (int m)
{
    const int param = kChain[m].param;
    const bool on = moduleAmount (proc, m) > 0.001f;
    const int bit = Dsp::muteBit (param);
    const int mute = (int) std::lround (proc.getParam (pMacroMute));
    if (bit >= 0) proc.setParamFromUi (pMacroMute, (float) (on ? (mute | (1 << bit)) : (mute & ~(1 << bit))));
    if (param == pSecondLevel)
    {
        if (on)
        {
            if ((int) std::lround (proc.getParam (pSecond)) != 0) memorySecond = proc.getParam (pSecond);
            proc.setParamFromUi (pSecond, 0.0f);
        }
        else if (memorySecond > 0.5f || moduleAmount (proc, m) <= 0.001f)   // (a Boss's own lower voice may be enough)
        {
            if ((int) std::lround (proc.getParam (pSecond)) == 0)
                proc.setParamFromUi (pSecond, memorySecond > 0.5f ? memorySecond : proc.getParam (pCreature) + 1.0f);   // (the same creature as yours)
            if (proc.getParam (pSecondLevel) < 0.5f) proc.setParamFromUi (pSecondLevel, 60.0f);
        }
        return;
    }
    const auto& inf = proc.info (param);
    if (on)
    {
        if (proc.getParam (param) > inf.lo + 0.5f) memory[(size_t) m] = proc.getParam (param);
        proc.setParamFromUi (param, inf.lo);
    }
    else if (memory[(size_t) m] > inf.lo + 0.5f)
        proc.setParamFromUi (param, memory[(size_t) m]);
    else if (moduleAmount (proc, m) <= 0.001f)
        proc.setParamFromUi (param, 50.0f);
}

void LichChain::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    if (skc::soft) skc::softInset (g, b, 10.0f);
    else
    {
        g.setColour (skc::bg.withAlpha (0.88f));
        g.fillRoundedRectangle (b, 3.0f);
        g.setColour (skc::border);
        g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.0f);
    }

    auto frame = [&] (juce::Rectangle<float> r, bool selected, bool hov, bool on)
    {
        g.setColour (selected ? skc::brass.withAlpha (0.2f) : (on ? skc::panel.brighter (0.05f) : skc::panel.darker (0.2f)));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (selected ? skc::brass : (hov ? skc::dim : (on ? skc::brass.withAlpha (0.5f) : skc::border)));
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, selected ? 1.6f : 1.0f);
    };
    auto chevron = [&] (float x, float y, bool on)
    {
        juce::Path ch;
        ch.startNewSubPath (x - 1.5f, y - 3.5f);
        ch.lineTo (x + 2.0f, y);
        ch.lineTo (x - 1.5f, y + 3.5f);
        g.setColour (skc::brass.withAlpha (on ? 0.8f : 0.3f));
        g.strokePath (ch, juce::PathStrokeType (1.2f));
    };

    // the top row: what comes in, who it becomes, the Beast under it, the render
    for (int s : { 0, 1, (int) kBeastStage, (int) kRenderStage })
    {
        const auto r = chipRect (s);
        const bool beastOn = n01 (proc, pBeast) > 0.001f;
        frame (r, sel == s, hover == s, s != kBeastStage || beastOn);
        g.setColour (skc::brass);
        g.setFont (grimoire::on() ? grimoire::display (11.5f) : skc::title (9.0f));
        const char* names[] = { "INPUT", "CREATURE", "BEAST", "RENDER" };
        g.drawText (names[s == 0 ? 0 : s == 1 ? 1 : s == kBeastStage ? 2 : 3], juce::Rectangle<float> (r.getX() + 8.0f, r.getY() + 2.0f, r.getWidth() - 16.0f, 12.0f), juce::Justification::centredLeft, false);
        juce::String v;
        if (s == 0) v = choiceName (proc, pInput);
        else if (s == 1) v = choiceName (proc, pCreature) + " " + choiceName (proc, pSize);
        else if (s == kBeastStage) v = beastOn ? skc::formatValue (proc.info (pBeast), proc.getParam (pBeast)) : juce::String ("off");
        else v = renderInfo ? renderInfo() : juce::String();
        g.setColour (s == kBeastStage && ! beastOn ? skc::dim : skc::text);
        g.setFont (skc::sans (11.0f, true));
        g.drawFittedText (v, juce::Rectangle<float> (r.getX() + 8.0f, r.getY() + 14.0f, r.getWidth() - 16.0f, 14.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    }
    chevron (chipRect (0).getRight() + 4.0f, chipRect (0).getCentreY(), true);

    // the twelve modules, in signal order
    for (int m = 0; m < 12; ++m)
    {
        const int s = m + 2;
        const auto r = chipRect (s);
        const float amount = moduleAmount (proc, m);
        const bool on = amount > 0.001f, selected = sel == s, hov = hover == s;
        frame (r, selected, hov, on);

        const juce::Rectangle<float> dot (r.getX() + 7.0f, r.getY() + 6.0f, 9.0f, 9.0f);
        const bool dotHover = hov && hoverPower;
        g.setColour (on ? skc::brass : skc::panel);
        g.fillEllipse (dot);
        g.setColour (on ? skc::brass : (dotHover ? skc::text : skc::dim));
        g.drawEllipse (dot.reduced (0.5f), dotHover ? 1.6f : 1.0f);

        g.setColour (on || selected ? skc::text : skc::dim);
        g.setFont (skc::sans (10.5f, on));
        g.drawFittedText (kChain[m].name, juce::Rectangle<float> (r.getX() + 20.0f, r.getY() + 3.0f, r.getWidth() - 24.0f, 14.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);

        g.setColour (on ? skc::brass : skc::dim);
        g.setFont (skc::sans (10.0f, on));
        g.drawFittedText (moduleValue (proc, m), juce::Rectangle<float> (r.getX() + 8.0f, r.getY() + 17.0f, r.getWidth() - 16.0f, 12.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);

        const juce::Rectangle<float> track (r.getX() + 8.0f, r.getY() + 31.0f, r.getWidth() - 16.0f, 3.0f);
        g.setColour (skc::bg);
        g.fillRect (track);
        if (on)
        {
            g.setColour (skc::brass);
            g.fillRect (track.withWidth (juce::jmax (2.0f, track.getWidth() * amount)));
        }
    }

    // the foot: where it goes, and what the chain costs in time
    const float fy = 174.0f;
    g.setFont (skc::sans (10.5f));
    g.setColour (skc::dim);
    {   // what is on (Mix, Output and Ceiling are on the OUTPUT card)
        int nOn = 0;
        for (int m = 0; m < 12; ++m) if (moduleAmount (proc, m) > 0.001f) ++nOn;
        g.drawFittedText (nOn == 0 ? juce::String ("no spells on: click a dot to switch one on") : juce::String (nOn) + (nOn == 1 ? " spell on" : " spells on"),
                          juce::Rectangle<float> (10.0f, fy, 250.0f, 18.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }
    const bool lat = proc.getParam (pPreWhisper) > 0.5f;
    g.setColour (lat ? skc::brass : skc::dim);
    g.drawFittedText (lat ? "latency 0.45 s (pre-whisper)" : "latency 48 ms", juce::Rectangle<float> (b.getWidth() - 10.0f - 130.0f, fy, 130.0f, 18.0f).toNearestInt(),
                      juce::Justification::centredRight, 1, 0.8f);
}

//==============================================================================
// The big card's panes
LichStageCard::LichStageCard (LichProcessor& typed)
{
    sk::SkProcessorBase& p = typed;
    for (int s = 0; s < kStages; ++s)
    {
        if (s == LichChain::kRenderStage)
        {
            auto rp = std::make_unique<RenderPane> (typed);
            render = rp.get();
            addChildComponent (*rp);
            panes.push_back (std::move (rp));
            continue;
        }
        auto pane = std::make_unique<Pane> (p);
        auto& L = pane->left;
        auto& R = pane->right;
        const juce::String tip = kDefs[s].tip;
        auto dial = [&] (int param, const juce::String& label = {}) { pane->setDial (std::make_unique<Knob> (p, param, label)); };

        switch (s)
        {
            case 0:   // the input: what it is, and the clean-up in front of the creature
                L.stepper (pInput, "Input");
                L.toggle (pTracking);
                L.toggle (pAutoLevel);
                L.note (tip);
                R.slider (pGate);
                R.slider (pDeEss, "De-Ess");
                R.slider (pLeveler, "Leveler");   // 1.18: a slow gain rider, so every take gives the same creature
                R.slider (pPolish, "Polish");     // 1.18: closes the gaps, takes the hiss off the airy layers
                break;
            case 1:   // the creature: size and danger, then what it does between and at the start of phrases
                L.stepper (pSize, "Size");
                L.stepper (pTier, "Tier");
                L.slider (pVary, "Variation");
                L.slider (pCreatureAmt, "Creature");   // 1.13: 0 bypasses the creature voice
                L.slider (pClarity, "Clarity");        // 1.13: your own consonants back over the creature
                R.stepper (pEnv, "Room");
                R.slider (pDistance);
                R.stepper (pIdle, "Idle");
                R.slider (pIdleLevel, "Idle Level");
                R.slider (pMouth, "Mouth");            // 3.2.0: the resonances move with your vowels
                break;
            case 2:  dial (pGrowl);  R.stepper (pGrowlType, "Type"); L.note (tip); break;
            case 3:  dial (pSub);    R.stepper (pSubOct, "Octave");  L.note (tip); break;
            case 4:  dial (pDoubles); R.slider (pDoubleCount, "Count"); R.slider (pLoose); L.note (tip); break;
            case 5:  dial (pHarmony); R.stepper (pInterval, "Interval"); L.note (tip); break;
            case 6:  dial (pSpirit); R.note (tip); break;
            case 7:  dial (pChorus); R.slider (pChorusRate, "Rate"); L.note (tip); break;
            case 8:  dial (pTremble); R.slider (pTrembleRate, "Rate"); L.note (tip); break;
            case 9:  dial (pHex);    R.slider (pHexFreq, "Tone"); L.note (tip); break;
            case 10: dial (pEcho);   R.slider (pEchoTime, "Time"); R.slider (pEchoFb, "Repeats"); L.note (tip); break;
            case 11: dial (pSecondLevel, "Level"); R.stepper (pSecond, "Creature"); R.slider (pSecondPitch, "Pitch"); L.note (tip); break;
            case 12: dial (pPreWhisper); R.note (tip); break;
            case LichChain::kBeastStage:
                dial (pBeast);
                L.custom (std::make_unique<BeastSlots> (typed), 80);
                R.stepper (pBeastSound, "Sound");
                R.slider (pBeastFollow, "Follow");
                R.slider (pBeastShape, "Shape");
                R.slider (pBeastPitch, "Pitch");
                break;
            default: dial (pPossess); R.note (tip); break;
        }
        addChildComponent (*pane);
        panes.push_back (std::move (pane));
    }
    show (2);
}

juce::String LichStageCard::renderInfo() const
{
    return render != nullptr ? static_cast<RenderPane*> (render)->info() : juce::String();
}

void LichStageCard::show (int stage)
{
    for (size_t i = 0; i < panes.size(); ++i) panes[i]->setVisible ((int) i == stage);
}

void LichStageCard::resized()
{
    for (auto& p : panes) p->setBounds (getLocalBounds());
}

//==============================================================================
LichEditor::LichEditor (LichProcessor& p)
    : Editor (p, { "Li", "ch", "your voice, undead",
                   "LICH", "UNDEAD VOICE", { "LICH" }, sk::ui::Emblem::eye, 3, "BOOK II", 2, 5 }),
      typed (p), map (p)
{
    setMap (map);

    setPosterArtHeight (43);   // the card pictures clear of the dials under them
    // the plate (860 x 212): the creatures at the left, the skull in the middle, the chain at the right, the gear in the corner
    plate (std::make_unique<LichCaption> ("CREATURE"), { 18, 11, 140, 18 });
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pCreature, 2);
        cg->setListStyle (true);
        plate (std::move (cg), { 14, 32, 152, 156 });   // six rows of 26
    }
    chain = plate (std::make_unique<LichChain> (proc, [this] (int s) { selectStage (s); }), LichMap::chainPanel);
    {
        auto* gr = plate (std::make_unique<LichGear>(), { 826, 14, 22, 22 });
        gr->setTooltip ("More: headphones (binaural), LFE send, lock randomness, RESEED, the latency note, the bass Weight and the Glue, and the Slam stage (Slam, Squash, Punch, Crunch).");
        gr->onClick = [this] { openExtras(); };
        gear = gr;
    }

    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box)
                                                                               { drawArt (which, g, box, proc); });
    };

    // ---- the row of cards (74 px header and picture, a 181 px body, a 46 px foot)
    wideCard (0, "VOICE", "its shape", art (0));
    {
        auto d = std::make_unique<DialStack> (proc, pPitch, juce::String(), pOrganic);   // 3.0.0: Organic, how alive the throat is, out of the gear
        d->stack.slider (pThroat);
        d->stack.slider (pRibcage);
        d->stack.slider (pRasp);
        custom (0, std::move (d), 181);
    }

    wideCard (0, "ROT", "its decay", art (1));
    {
        auto d = std::make_unique<DialStack> (proc, pRot, juce::String());
        d->stack.slider (pDead);
        d->stack.stepper (pDecay, "Rot Over Time");
        d->stack.button ("RESTORE", [this] { typed.sendCommand (cmdRestore); });
        custom (0, std::move (d), 181);
    }

    wideCard (0, "OUTPUT", "where it goes", art (2));
    {
        auto d = std::make_unique<DialStack> (proc, pMix, juce::String());
        d->stack.slider (pWidth, "Spread");
        d->stack.slider (pOutput);
        d->stack.slider (pCeiling);
        custom (0, std::move (d), 181);
    }

    // the big card takes two units: the stage picked on the chain
    wideCard (0, "SPELL", "pick one on the chain",
              [this] (juce::Graphics& g, juce::Rectangle<float> box) { drawStageArt (g, box, proc, stage); }, 2);
    stageCard = custom (0, std::make_unique<LichStageCard> (typed), 184);
    if (chain != nullptr) chain->renderInfo = [this] { return stageCard != nullptr ? stageCard->renderInfo() : juce::String(); };

    enableLightMode();
    finish();
    selectStage (stage);
}

void LichEditor::selectStage (int s)
{
    stage = juce::jlimit (0, kStages - 1, s);
    if (stageCard != nullptr) stageCard->show (stage);
    if (chain != nullptr) chain->setSelected (stage);
    repaint (20, kPosterY + 26, 860, 46);
}

void LichEditor::openExtras()
{
    if (gear == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (proc), getLocalArea (gear, gear->getLocalBounds()), this);
}

void LichEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    Dsp::View v;
    const bool have = typed.copyView (v);
    // live readings only (the creature and the pitch are on the plate and the VOICE card)
    labels.add ("VOICE");    values.add (have && v.voiced && v.f0 > 0.0f ? juce::String ((int) std::lround (v.f0)) + " Hz" : juce::String ("-"));
    labels.add ("GATE");     values.add (have ? juce::String (v.gated ? "shut" : "open") : juce::String ("-"));
    rightLabel = "ROT";
    rightValue = have ? juce::String ((int) std::lround (v.rotNow * 100.0f)) + " %" : fmt (pRot);
}
