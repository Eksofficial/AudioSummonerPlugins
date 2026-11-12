#include "LichEditor.h"

using namespace lch;

namespace
{
    // Black ink and one vermilion, like a woodcut.
    const juce::Colour kInk (0xff070403);

    void lichPalette()
    {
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
    const float w = (float) artW, h = (float) artH;
    groundY = h - 34.0f;
    const float cx = w * 0.5f;

    hillL.clear(); hillR.clear();
    hillL.startNewSubPath (0.0f, groundY - 125.0f); hillL.lineTo (cx - 34.0f, groundY - 28.0f); hillL.lineTo (cx - 150.0f, h); hillL.lineTo (0.0f, h); hillL.closeSubPath();
    hillR.startNewSubPath (w, groundY - 125.0f);    hillR.lineTo (cx + 34.0f, groundY - 28.0f); hillR.lineTo (cx + 150.0f, h); hillR.lineTo (w, h);    hillR.closeSubPath();

    grass.clear();
    juce::Random r (7);
    for (int k = 0; k < 2; ++k)
    {
        const auto& hp = k == 0 ? hillL : hillR;
        const auto bb = hp.getBounds();
        int n = 0;
        for (int attempt = 0; attempt < 4000 && n < 520; ++attempt)
        {
            const float x = bb.getX() + r.nextFloat() * bb.getWidth(), y = bb.getY() + r.nextFloat() * bb.getHeight();
            if (! hp.contains (x, y)) continue;
            grass.push_back ({ x, y, 7.0f + r.nextFloat() * 9.0f, r.nextFloat() * 6.2832f });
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
    const auto b = getLocalBounds().toFloat();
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
        for (int i = 0; i < 10; ++i)
        {
            const float x = (i + 0.5f) * w / 10.0f, len = 26.0f + (float) ((i * 37) % 55);
            juce::Path t;
            t.startNewSubPath (x - 16.0f, -2.0f); t.lineTo (x + 16.0f, -2.0f); t.lineTo (x + 3.0f * (float) ((i % 3) - 1), len); t.closeSubPath();
            g.setColour (kInk); g.fillPath (t);
            g.setColour (skc::brass.withAlpha (0.75f)); g.strokePath (t, line);
        }
    }
    else if (room == 2)    // hall: two columns
    {
        for (float x : { 0.1f, 0.9f })
        {
            const juce::Rectangle<float> col (w * x - 16.0f, -2.0f, 32.0f, b.getHeight() + 4.0f);
            g.setColour (kInk); g.fillRect (col);
            g.setColour (skc::brass.withAlpha (0.7f)); g.drawRect (col, 1.2f);
            for (int k = 1; k < 4; ++k) g.drawLine (col.getX() + 8.0f * (float) k, col.getY(), col.getX() + 8.0f * (float) k, col.getBottom(), 0.8f);
        }
    }
    else if (room == 3)    // forest: trunks, hatched
    {
        juce::Random tr (5);
        for (float x : { 0.07f, 0.2f, 0.8f, 0.93f })
        {
            const juce::Rectangle<float> trunk (w * x - 10.0f, -2.0f, 20.0f, groundY - 40.0f + 40.0f * x);
            g.setColour (kInk); g.fillRect (trunk);
            g.setColour (skc::brass.withAlpha (0.75f));
            for (int k = 0; k < 26; ++k)
            {
                const float yy = trunk.getY() + tr.nextFloat() * trunk.getHeight(), xx = trunk.getX() + 2.0f + tr.nextFloat() * 16.0f;
                g.drawLine (xx, yy, xx + 2.0f, yy + 9.0f, 1.0f);
            }
        }
    }
    else if (room == 4)    // open: a cold sun over the hills
    {
        const juce::Point<float> sun (w * 0.82f, groundY - 150.0f);
        g.setColour (skc::brass.withAlpha (0.8f));
        g.drawEllipse (sun.x - 34.0f, sun.y - 34.0f, 68.0f, 68.0f, 1.4f);
        for (int k = 0; k < 14; ++k)
        {
            const float a = 6.2832f * (float) k / 14.0f;
            g.drawLine (sun.x + std::cos (a) * 40.0f, sun.y + std::sin (a) * 40.0f, sun.x + std::cos (a) * 54.0f, sun.y + std::sin (a) * 54.0f, 1.0f);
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
    const auto b = getLocalBounds().toFloat();
    const int creature = juce::jlimit (0, kNumCreatures - 1, (int) std::lround (param (pCreature)));
    const float dist = juce::jlimit (0.0f, 1.0f, param (pDistance) / 100.0f);
    static const float sizeScale[4] = { 0.8f, 1.0f, 1.1f, 1.28f };
    const int sizeIdx = juce::jlimit (0, 3, (int) std::lround (param (pSize)));

    // the figure: bigger with the throat and Size, farther up the valley with Distance; a bark makes it rear up, idle breathes
    juce::Random shake ((juce::int64) (time * 60.0));
    const float sh = 6.0f * view.possessed;
    const float s = 58.0f * std::pow (2.0f, -param (pThroat) / 48.0f) * sizeScale[sizeIdx] * (1.0f - 0.45f * dist)
                    * (1.0f + 0.10f * barkS + 0.015f * view.idle * std::sin ((float) time * 1.3f));
    const float feetY = groundY - 56.0f * dist;
    const auto c = juce::Point<float> (b.getCentreX() + sh * (shake.nextFloat() - 0.5f), feetY - 1.85f * s + sh * (shake.nextFloat() - 0.5f));

    // the halo of runes behind it, with the Dead as fainter rings round it
    const float chip = view.rotNow * 0.5f;
    const float haloScale = 0.9f * (1.0f - 0.3f * dist) * (1.0f + 0.1f * view.level + 0.1f * barkS);
    for (int i = 0; i < Dsp::NDEAD; ++i)
    {
        const float present = juce::jlimit (0.0f, 1.0f, view.dead * 1.2f) * (0.35f + 0.65f * view.deadLevel[(size_t) i]);
        if (present < 0.02f) continue;
        drawHalo (g, c, haloScale * (1.12f + 0.15f * (float) i), 0.3f * present, haloAngle * (i % 2 == 0 ? -0.7f : 0.9f), chip);
    }
    drawHalo (g, c, haloScale, 0.9f + 0.1f * barkS, haloAngle, chip);

    drawField (g);

    // the doubles: faint copies, each a little to the side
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
        const float x = b.getX() + 24.0f + (b.getWidth() - 48.0f) * param (pRot) / 100.0f;
        const float y = b.getBottom() - 30.0f - (b.getHeight() - 70.0f) * (param (pPitch) + 24.0f) / 36.0f;
        g.setColour (skc::spark.withAlpha (0.8f));
        g.drawEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f, 1.2f);
    }
    g.setColour (skc::spark.withAlpha (0.85f));
    g.setFont (skc::sans (9.0f, true));
    g.drawText (juce::String (kCreatures[creature]).toUpperCase(), juce::Rectangle<float> (b.getRight() - 160.0f, b.getBottom() - 22.0f, 148.0f, 12.0f),
                juce::Justification::centredRight, false);
    {
        juce::String st;
        if (view.gated) st = "GATED";
        else if (view.f0 > 0.0f) st = juce::String ((int) std::lround (view.f0)) + " Hz";
        if (view.idle > 0.05f) st = juce::String (kIdles[juce::jlimit (0, 4, (int) std::lround (param (pIdle)))]).toUpperCase();
        if (view.barkKind > 0 && barkS > 0.05f) st = juce::String (kBarks[juce::jlimit (0, 5, view.barkKind)]).toUpperCase();
        if (view.possessed > 0.3f) st = "POSSESSED";
        if (st.isNotEmpty())
            g.drawText (st, juce::Rectangle<float> (b.getRight() - 160.0f, b.getBottom() - 36.0f, 148.0f, 12.0f), juce::Justification::centredRight, false);
    }
    if (view.rotNow > 0.01f)
        g.drawText ("ROT " + juce::String ((int) std::lround (view.rotNow * 100.0f)) + " %", juce::Rectangle<float> (12.0f, b.getBottom() - 22.0f, 150.0f, 12.0f),
                    juce::Justification::centredLeft, false);
    infoBox (g, { 12.0f, 10.0f, 250.0f, 22.0f }, "Drag up/down: pitch  -  sideways: rot", false);
    endClip (g);
}

void LichMap::mouseDown (const juce::MouseEvent& e)
{
    dragStart = e.position;
    dragBegin (pPitch, pRot);
}

void LichMap::mouseDrag (const juce::MouseEvent& e)
{
    dragSet (pPitch, dragV0 - (e.position.y - dragStart.y) / 8.0f);
    dragSet (pRot, dragH0 + (e.position.x - dragStart.x) / 3.0f);
}

void LichMap::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void LichMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pPitch, pRot }); }

//==============================================================================
LichEditor::LichEditor (LichProcessor& p)
    : Editor (p, { "Li", "ch", "your voice, undead",
                   "LICH", "UNDEAD VOICE", { "BODY", "VOICES", "SPELLS", "BEYOND", "GAME", "OUT", "CHAIN" }, sk::ui::Emblem::eye, 2, "BOOK II", 2 }),
      typed (p), map (p)
{
    setMap (map);

    knob (pPitch);
    knob (pThroat);
    knob (pGrowl);
    knob (pDoubles);
    knob (pDead, "Dead");

    custom (6, std::make_unique<LichChain> (p, [this] (int t) { selectTab (t); }), LichChain::kRows * LichChain::kRowH + 4);

    heading (0, "CREATURE");
    choices (0, pCreature, 3);
    heading (0, "THROAT");
    row (0, pRibcage);
    row (0, pRasp);
    heading (0, "GROWL");
    row (0, pGrowl, "Amount");
    choices (0, pGrowlType, 3);
    note (0, "Pitch moves the voice and, most of the way, its throat too (a lower voice is a bigger creature). Throat moves only the throat: down for bigger, up for smaller.", 3);

    heading (1, "SUB");
    row (1, pSub, "Level");
    choices (1, pSubOct, 2);
    heading (1, "DOUBLES");
    row (1, pDoubles, "Level");
    row (1, pDoubleCount, "Count");
    row (1, pLoose);
    heading (1, "HARMONY");
    row (1, pHarmony, "Level");
    choices (1, pInterval, 3);
    heading (1, "SPIRIT & THE DEAD");
    row (1, pSpirit);
    row (1, pDead);

    heading (2, "CHORUS");
    row (2, pChorus, "Level");
    row (2, pChorusRate, "Rate");
    heading (2, "TREMBLE");
    row (2, pTremble, "Depth");
    row (2, pTrembleRate, "Rate");
    heading (2, "HEX");
    row (2, pHex, "Level");
    row (2, pHexFreq, "Tone");
    heading (2, "GRAVE ECHO");
    row (2, pEcho, "Level");
    row (2, pEchoTime, "Time");
    row (2, pEchoFb, "Repeats");

    heading (3, "SECOND VOICE");
    choices (3, pSecond, 4);
    row (3, pSecondPitch, "Pitch");
    row (3, pSecondLevel, "Level");
    heading (3, "PRE-WHISPER (adds 0.4 s latency)");
    row (3, pPreWhisper, "Amount");
    heading (3, "POSSESSION");
    row (3, pPossess, "Amount");
    heading (3, "ROT");
    row (3, pRot);
    choices (3, pDecay, 3);
    button (3, "RESTORE", [this] { typed.sendCommand (cmdRestore); });

    heading (4, "BARKS");
    choices (4, pBark, 3);
    row (4, pBarkAmt, "Intensity");
    row (4, pVary);
    button (4, "FIRE BARK", [this] { typed.sendCommand (cmdBark); });

    heading (4, "SIZE & TIER");
    choices (4, pSize, 4);
    choices (4, pTier, 3);

    heading (4, "PLACE");
    row (4, pDistance);
    choices (4, pEnv, 5);

    heading (4, "IDLE");
    choices (4, pIdle, 5);
    row (4, pIdleLevel, "Level");

    heading (5, "INPUT");
    choices (5, pInput, 2);
    heading (5, "CLEAN INPUT");
    row (5, pGate);
    row (5, pDeEss);
    toggle (5, pAutoLevel);
    heading (5, "OUTPUT");
    row (5, pWidth, "Spread");
    row (5, pMix);
    row (5, pOutput);
    row (5, pCeiling);
    outputSection (5);
    button (5, "RESEED", [this] { typed.reroll(); });

    finish();
}

namespace
{
    struct ChainRow { const char* name; int param; int tab; };
    // the twelve modules in signal order, the page each lives on, and the parameter that says how much of it is on
    const ChainRow kChain[] = {
        { "Growl", pGrowl, 0 }, { "Sub", pSub, 1 }, { "Doubles", pDoubles, 1 }, { "Harmony", pHarmony, 1 }, { "Spirit", pSpirit, 1 },
        { "Chorus", pChorus, 2 }, { "Tremble", pTremble, 2 }, { "Hex", pHex, 2 }, { "Grave Echo", pEcho, 2 },
        { "Second Voice", pSecondLevel, 3 }, { "Pre-whisper", pPreWhisper, 3 }, { "Possession", pPossess, 3 }
    };
}

void LichChain::paint (juce::Graphics& g)
{
    const auto W = (float) getWidth();
    auto text = [&] (const juce::String& t, float x, float y, float w, bool right, juce::Colour c, bool bold)
    {
        g.setColour (c);
        g.setFont (skc::sans (11.5f, bold));
        g.drawText (t, juce::Rectangle<float> (x, y, w, (float) kRowH), right ? juce::Justification::centredRight : juce::Justification::centredLeft, true);
    };
    auto choiceName = [&] (int param) -> juce::String
    {
        const auto& inf = proc.info (param);
        const int i = juce::jlimit (0, juce::jmax (0, inf.numChoices - 1), (int) std::lround (proc.getParam (param)));
        return inf.choices != nullptr ? juce::String (inf.choices[i]) : juce::String();
    };
    // the line the chain hangs on
    g.setColour (skc::border);
    g.fillRect (13.0f, 8.0f, 1.0f, (float) (kRows * kRowH) - 16.0f);
    auto dot = [&] (int row, bool on, juce::Colour c)
    {
        const float cy = (float) (row * kRowH) + kRowH * 0.5f;
        g.setColour (on ? c : skc::panel);
        g.fillEllipse (9.0f, cy - 4.5f, 9.0f, 9.0f);
        g.setColour (c);
        g.drawEllipse (9.5f, cy - 4.0f, 8.0f, 8.0f, 1.0f);
    };
    int row = 0;
    dot (row, true, skc::text);
    text ("Input", 26.0f, 0.0f, 80.0f, false, skc::dim, false);
    text (choiceName (pInput), 110.0f, 0.0f, W - 116.0f, true, skc::text, true);
    row = 1;
    dot (row, true, skc::brass);
    text ("Creature", 26.0f, (float) kRowH, 80.0f, false, skc::dim, false);
    text (choiceName (pCreature), 110.0f, (float) kRowH, W - 116.0f, true, skc::text, true);
    for (int i = 0; i < 12; ++i)
    {
        row = 2 + i;
        const auto& m = kChain[i];
        const auto& inf = proc.info (m.param);
        const float v = proc.getParam (m.param);
        float amount = juce::jlimit (0.0f, 1.0f, (v - inf.lo) / (inf.hi - inf.lo));
        if (m.param == pSecondLevel && (int) std::lround (proc.getParam (pSecond)) == 0) amount = 0.0f;   // no second voice
        const bool on = amount > 0.001f;
        const float y = (float) (row * kRowH);
        dot (row, on, skc::brass);
        text (m.name, 26.0f, y, 94.0f, false, on ? skc::text : skc::dim, on);
        const juce::Rectangle<float> track (124.0f, y + kRowH * 0.5f - 3.0f, W - 124.0f - 62.0f, 6.0f);
        g.setColour (skc::panel);
        g.fillRect (track);
        g.setColour (on ? skc::brass : skc::border);
        g.fillRect (track.withWidth (juce::jmax (on ? 2.0f : 0.0f, track.getWidth() * amount)));
        juce::String val = on ? (m.param == pSecondLevel ? choiceName (pSecond) : skc::formatValue (inf, v)) : juce::String ("off");
        text (val, W - 60.0f, y, 58.0f, true, on ? skc::text : skc::dim, false);
    }
    row = 14;
    dot (row, true, skc::text);
    text ("Mix", 26.0f, (float) (row * kRowH), 40.0f, false, skc::dim, false);
    text (skc::formatValue (proc.info (pMix), proc.getParam (pMix)) + "  out  " + skc::formatValue (proc.info (pOutput), proc.getParam (pOutput)),
          70.0f, (float) (row * kRowH), W - 76.0f, true, skc::text, true);
}

void LichChain::mouseDown (const juce::MouseEvent& e)
{
    const int r = rowAt (e.y);
    if (r < 0 || ! go) return;
    if (r == 0 || r == 14) go (5);          // input, mix and output
    else if (r == 1) go (0);                // the creature
    else go (kChain[r - 2].tab);
}

void LichEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("CREATURE"); values.add (fmt (pCreature));
    labels.add ("PITCH");    values.add (fmt (pPitch));
    Dsp::View v;
    const bool have = typed.copyView (v);
    rightLabel = "ROT";
    rightValue = have ? juce::String ((int) std::lround (v.rotNow * 100.0f)) + " %" : fmt (pRot);
}
