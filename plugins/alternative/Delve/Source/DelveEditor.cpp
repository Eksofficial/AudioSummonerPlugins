#include "DelveEditor.h"
#include "DelveRender.h"
#include "SkCard.h"
#include <algorithm>
#include <cmath>

using namespace dlv;

// Delve 1.0.0: the wide Hand (frame 3): the map of the eight places on the plate, six cards under it, and one page of cards for each place
// (the page follows the place you are in; the tab strip is hidden). Written without JUCE here: syntax-checked by eye only, not compiled
// and not seen. Expect a compile error or two on the first build.

namespace
{
    const juce::Colour kCalm (0xff6fbf9a), kAmber (0xffe0a53a), kRed (0xffd9503a), kGold (0xfff0c860);

    void delvePalette()
    {
        // the wide Hand's look, and the Rite palette for the drag chip
        skc::grimoireAccent() = { juce::Colour (0xff6fbf9a), juce::Colour (0xffe6f0d8), juce::Colour (0xff8fa89a), juce::Colour (0xff0d1412) };
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff0d1412);
        P.panel = juce::Colour (0xff141c19);
        P.line = juce::Colour (0xff3d5247);
        P.ink = juce::Colour (0xffe6f0d8);
        P.dim = juce::Colour (0xff8fa89a);
        P.accent = juce::Colour (0xff6fbf9a);
        P.accent2 = juce::Colour (0xffe6f0d8);
        P.glow = juce::Colour (0xff9fe0bc);
    }

    juce::Colour dreadColour (float d)
    {
        d = juce::jlimit (0.0f, 1.0f, d);
        return d < 0.5f ? kCalm.interpolatedWith (kAmber, d * 2.0f) : kAmber.interpolatedWith (kRed, (d - 0.5f) * 2.0f);
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }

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

    //==========================================================================
    // small pictures for the cards (each follows the place it belongs to)
    void artBed (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, int loc)
    {
        const float drone = pv (lp (loc, lDrone)) * 0.01f, air = pv (lp (loc, lAir)) * 0.01f, dark = pv (lp (loc, lDark)) * 0.01f;
        const int chord = juce::roundToInt (pv (lp (loc, lChord)));
        int semi[4], nn;
        chordSemis (chord, semi, nn);
        const float x0 = r.getX() + 8.0f, w = r.getWidth() - 16.0f, base = r.getBottom() - 8.0f, hgt = r.getHeight() - 20.0f;
        g.setColour (skc::brass.withAlpha (0.3f + 0.5f * air));
        juce::Path wind;
        for (int i = 0; i <= 40; ++i)
        {
            const float u = (float) i / 40.0f, y = base - hgt * (0.25f + 0.2f * air * std::sin (u * 11.0f) * (1.0f - 0.5f * dark));
            if (i == 0) wind.startNewSubPath (x0, y); else wind.lineTo (x0 + u * w, y);
        }
        g.strokePath (wind, juce::PathStrokeType (1.4f));
        g.setColour (skc::brass);
        for (int n = 0; n < nn; ++n)
        {
            const float x = x0 + w * (0.15f + 0.7f * (float) n / (float) juce::jmax (1, nn - 1 + (nn == 1 ? 1 : 0)));
            g.fillRect (x - 1.5f, base - hgt * (0.2f + 0.7f * drone) * (1.0f - 0.04f * (float) semi[n]), 3.0f, hgt * (0.2f + 0.7f * drone) * (1.0f - 0.04f * (float) semi[n]));
        }
    }

    void artWeight (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, int loc)
    {
        const float wt = pv (lp (loc, lWeight)) * 0.01f, dark = pv (lp (loc, lDark)) * 0.01f, mo = pv (lp (loc, lMotion)) * 0.01f;
        const float x0 = r.getX() + 8.0f, w = r.getWidth() - 16.0f, cy = r.getCentreY();
        juce::Path p;
        for (int i = 0; i <= 60; ++i)
        {
            const float u = (float) i / 60.0f;
            const float y = cy - (r.getHeight() * 0.38f) * (0.15f + 0.85f * wt) * std::sin (u * 6.3f * 2.0f) * (1.0f + 0.5f * mo * std::sin (u * 3.1f));
            if (i == 0) p.startNewSubPath (x0, y); else p.lineTo (x0 + u * w, y);
        }
        g.setColour (skc::brass);
        g.strokePath (p, juce::PathStrokeType (1.8f));
        g.setColour (skc::panel.withAlpha (0.6f * dark));
        g.fillRect (x0 + w * (1.0f - dark * 0.6f), r.getY() + 4.0f, w * dark * 0.6f, r.getHeight() - 8.0f);
    }

    void artEvents (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, int loc, const Dsp::View* v)
    {
        const float rate = juce::jlimit (0.0f, 1.0f, pv (lp (loc, lEvRate)) / 30.0f), dist = pv (lp (loc, lDist)) * 0.01f;
        const int n = 4 + juce::roundToInt (14.0f * rate);
        for (int i = 0; i < n; ++i)
        {
            const float u = std::fmod ((float) i * 0.6180339f, 1.0f), d = std::fmod ((float) i * 0.7548776f, 1.0f);
            const float far = d * dist;
            g.setColour (skc::brass.withAlpha (0.9f - 0.65f * far));
            const float rad = 3.0f - 1.8f * far;
            g.fillEllipse (r.getX() + 8.0f + u * (r.getWidth() - 16.0f) - rad, r.getY() + 8.0f + d * (r.getHeight() - 16.0f) - rad, rad * 2.0f, rad * 2.0f);
        }
        juce::ignoreUnused (v);
    }

    void artEnemy (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, int loc, const Dsp::View* v)
    {
        const float dread = pv (lp (loc, lDread)) * 0.01f;
        const int en = juce::roundToInt (pv (lp (loc, lEnemy)));
        const auto c = r.getCentre();
        for (int k = 1; k <= 3; ++k)
        {
            g.setColour (skc::border.withAlpha (0.5f));
            const float rr = (float) k * 0.16f * r.getWidth();
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.0f);
        }
        g.setColour (skc::text);
        g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
        if (en > 0)
        {
            const float near = v != nullptr && v->cur == loc ? 1.0f - v->enDist : dread;
            const float rr = (0.16f + 0.34f * (1.0f - near)) * r.getWidth();
            const float a = v != nullptr && v->cur == loc ? v->enAz : 0.8f;
            g.setColour (dreadColour (0.6f + 0.4f * near));
            g.fillEllipse (c.x + std::sin (a) * rr - 4.0f, c.y - std::cos (a) * rr - 4.0f, 8.0f, 8.0f);
        }
    }

    void artWorld (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float rise = juce::jlimit (0.0f, 1.0f, pv (pRise) / 120.0f), fall = juce::jlimit (0.0f, 1.0f, pv (pFall) / 120.0f);
        const float x0 = r.getX() + 8.0f, w = r.getWidth() - 16.0f, base = r.getBottom() - 10.0f, hgt = r.getHeight() - 22.0f;
        juce::Path p;
        p.startNewSubPath (x0, base);
        const float xa = x0 + w * (0.1f + 0.3f * rise), xb = xa + w * 0.18f, xc = juce::jmin (x0 + w, xb + w * (0.1f + 0.3f * fall));
        p.lineTo (xa, base - hgt);
        p.lineTo (xb, base - hgt);
        p.lineTo (xc, base);
        g.setColour (skc::brass);
        g.strokePath (p, juce::PathStrokeType (1.8f));
        if (v != nullptr)
        {
            g.setColour (dreadColour (v->dread));
            g.fillRect (x0, r.getBottom() - 6.0f, w * juce::jlimit (0.0f, 1.0f, v->dread), 4.0f);
        }
    }

    void artOut (juce::Graphics& g, juce::Rectangle<float> r, const Dsp::View* v)
    {
        const float lvl = v != nullptr ? juce::jlimit (0.0f, 1.0f, v->level) : 0.0f;
        const float x0 = r.getX() + 12.0f, w = r.getWidth() - 24.0f, base = r.getBottom() - 8.0f, hgt = r.getHeight() - 18.0f;
        for (int i = 0; i < 12; ++i)
        {
            const bool on = (float) i / 12.0f < lvl;
            g.setColour (on ? (i > 9 ? kRed : (i > 7 ? kAmber : skc::brass)) : skc::brass.withAlpha (0.25f));
            g.fillRect (x0 + (float) i * (w / 12.0f), base - hgt * (0.3f + 0.7f * (float) i / 12.0f), w / 12.0f - 2.0f, hgt * (0.3f + 0.7f * (float) i / 12.0f));
        }
    }
}

juce::AudioProcessorEditor* DelveTraits::createEditor (sk::SkProcessorBase& p)
{
    delvePalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<DelveEditor> (static_cast<DelveProcessor&> (p));
}

//==============================================================================
DelveMap::DelveMap (DelveProcessor& p) : MapBase (p), typed (p) {}

juce::Point<float> DelveMap::roomPos (int i)
{
    static const juce::Point<float> pos[kLoc] = { { 262.0f, 66.0f }, { 352.0f, 40.0f }, { 456.0f, 74.0f }, { 556.0f, 46.0f },
                                                  { 276.0f, 150.0f }, { 372.0f, 172.0f }, { 480.0f, 140.0f }, { 578.0f, 164.0f } };
    return pos[i];
}

float DelveMap::dreadOf (int room) const
{
    const float base = param (lp (room, lDread)) * 0.01f, tension = param (pTension) * 0.01f;
    if (haveView && view.cur == room) return view.dread;
    return base + (1.0f - base) * tension;
}

int DelveMap::roomAt (juce::Point<float> p) const
{
    int n = -1;
    float best = 22.0f;
    for (int i = 0; i < kLoc; ++i)
    {
        const float d = p.getDistanceFrom (roomPos (i));
        if (d < best) { best = d; n = i; }
    }
    return n;
}

void DelveMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    combatSm += (view.combat - combatSm) * 0.2f;
    padFlash *= 0.9f; enFlash *= 0.88f; shake *= 0.85f;
    if (lastEv >= 0 && view.evSeq != lastEv)
    {
        const auto c = roomPos (juce::jlimit (0, kLoc - 1, view.cur));
        ripples[(size_t) nextRipple] = { c, 0.0f }; nextRipple = (nextRipple + 1) % (int) ripples.size();
    }
    if (lastEn >= 0 && view.enSeq != lastEn) enFlash = 1.0f;
    if (lastPad >= 0 && view.padSeq != lastPad) { padFlash = 1.0f; shake = 1.0f; }
    lastEv = view.evSeq; lastEn = view.enSeq; lastPad = view.padSeq;
    for (auto& r : ripples) if (r.age < 1.0f) r.age = juce::jmin (1.0f, r.age + 0.025f);
    repaint();
}

void DelveMap::paint (juce::Graphics& g)
{
    beginClip (g);
    if (! card.isValid()) card = sk::card::makeCard (860, 212, juce::Colour (0xff0a100e), juce::Colour (0xff4f8f6d), 7741u);
    if (! skc::softPlate) g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));   // (the soft skin's plate is a textured screen, SkUI.h)

    const auto light = skc::text, dim = skc::dim;
    const int cur = haveView ? juce::jlimit (0, kLoc - 1, view.cur) : juce::jlimit (0, kLoc - 1, juce::roundToInt (param (pLoc)) - 1);
    const int sel = juce::jlimit (0, kLoc - 1, juce::roundToInt (param (pLoc)) - 1);

    // the corridors
    static const int edges[][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 4, 5 }, { 5, 6 }, { 6, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }, { 1, 4 }, { 2, 5 }, { 3, 6 } };
    for (auto& e : edges)
    {
        g.setColour (skc::border.withAlpha (0.55f));
        g.drawLine (juce::Line<float> (roomPos (e[0]), roomPos (e[1])), 1.6f);
    }
    // a move: a light runs along the corridor from the old place to the new
    if (haveView && view.prev >= 0 && view.prev < kLoc && view.travel < 1.0f)
    {
        const auto a = roomPos (view.prev), b = roomPos (cur);
        const auto q = a + (b - a) * view.travel;
        g.setColour (kGold.withAlpha (0.4f)); g.drawLine (juce::Line<float> (a, b), 2.4f);
        g.setColour (kGold); g.fillEllipse (q.x - 4.0f, q.y - 4.0f, 8.0f, 8.0f);
    }

    // the rooms
    for (int i = 0; i < kLoc; ++i)
    {
        auto c = roomPos (i);
        if (i == cur && shake > 0.02f) c = c + juce::Point<float> (shake * 1.6f * std::sin (shake * 40.0f), shake * 1.2f * std::cos (shake * 33.0f));
        const float d = dreadOf (i);
        const auto col = dreadColour (d);
        const bool isCur = i == cur, hot = i == hover || i == sel;
        const float gr = isCur ? 30.0f + 6.0f * levelSm : (hot ? 24.0f : 18.0f);
        juce::ColourGradient grad (col.withAlpha (isCur ? 0.55f : 0.28f), c.x, c.y, col.withAlpha (0.0f), c.x + gr, c.y, true);
        g.setGradientFill (grad);
        g.fillEllipse (c.x - gr, c.y - gr, gr * 2.0f, gr * 2.0f);
        g.setColour (skc::panel.withAlpha (0.95f));
        g.fillEllipse (c.x - 15.0f, c.y - 15.0f, 30.0f, 30.0f);
        g.setColour (col);
        g.drawEllipse (c.x - 15.0f, c.y - 15.0f, 30.0f, 30.0f, isCur ? 2.6f : 1.6f);
        if (isCur) { g.setColour (kGold); g.drawEllipse (c.x - 19.0f, c.y - 19.0f, 38.0f, 38.0f, 1.4f); }
        g.setColour (isCur ? light : dim);
        g.setFont (skc::title (12.0f));
        g.drawText (juce::String (i + 1), juce::Rectangle<float> (c.x - 15.0f, c.y - 9.0f, 30.0f, 18.0f), juce::Justification::centred, false);
        g.setFont (skc::sans (9.0f));
        g.setColour (dim.withAlpha (isCur ? 1.0f : 0.8f));
        g.drawText (kKindNames[juce::jlimit (0, kKinds - 1, juce::roundToInt (param (lp (i, lKind))))], juce::Rectangle<float> (c.x - 32.0f, c.y + 18.0f, 64.0f, 11.0f), juce::Justification::centred, false);
        if (juce::roundToInt (param (lp (i, lEnemy))) > 0)
        {
            g.setColour (kRed.withAlpha (0.85f));
            g.fillEllipse (c.x + 11.0f, c.y - 17.0f, 5.0f, 5.0f);
        }
    }

    // the enemy circling the place you are in, and ripples from its events
    if (haveView)
    {
        const auto c = roomPos (cur);
        if (view.presence > 0.02f && juce::roundToInt (param (lp (cur, lEnemy))) > 0)
        {
            const float rr = 24.0f + 30.0f * view.enDist;
            const float a = view.enAz;
            const juce::Point<float> q (c.x + std::sin (a) * rr, c.y - std::cos (a) * rr);
            juce::ColourGradient grad (kRed.withAlpha (0.5f + 0.4f * enFlash), q.x, q.y, kRed.withAlpha (0.0f), q.x + 10.0f, q.y, true);
            g.setGradientFill (grad); g.fillEllipse (q.x - 10.0f, q.y - 10.0f, 20.0f, 20.0f);
            g.setColour (kRed); g.fillEllipse (q.x - 3.0f, q.y - 3.0f, 6.0f, 6.0f);
        }
        for (auto& r : ripples)
            if (r.age < 1.0f)
            {
                g.setColour (light.withAlpha (0.35f * (1.0f - r.age)));
                const float rad = 18.0f + 40.0f * r.age;
                g.drawEllipse (r.at.x - rad, r.at.y - rad, rad * 2.0f, rad * 2.0f, 1.2f);
            }
        if (combatSm > 0.05f)
        {
            g.setColour (kRed.withAlpha (0.55f * combatSm));
            g.drawEllipse (c.x - 44.0f, c.y - 44.0f, 88.0f, 88.0f, 2.4f);
        }
        if (padFlash > 0.05f)
        {
            g.setColour (light.withAlpha (0.12f * padFlash));
            g.fillRect (getLocalBounds().toFloat().reduced (8.0f));
        }

        // the state, and where the bed is in its loop
        g.setFont (skc::title (12.0f));
        g.setColour (dreadColour (view.state == sCombat ? 1.0f : view.dread));
        g.drawText (kStateNames[juce::jlimit (0, kStates - 1, view.state)], juce::Rectangle<float> (228.0f, 190.0f, 200.0f, 16.0f), juce::Justification::centredLeft, false);
        g.setColour (skc::border.withAlpha (0.7f));
        g.drawRect (450.0f, 196.0f, 170.0f, 4.0f, 1.0f);
        g.setColour (skc::brass.withAlpha (0.8f));
        g.fillRect (450.0f + 170.0f * view.loopPos - 1.0f, 193.0f, 2.0f, 10.0f);
    }
    endClip (g);
}

void DelveMap::mouseDown (const juce::MouseEvent& e)
{
    const int n = roomAt (e.position);
    if (n < 0) return;
    if (auto* prm = typed.state->getParameter (typed.info (pLoc).id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) (n + 1)));
        prm->endChangeGesture();
    }
}

void DelveMap::mouseMove (const juce::MouseEvent& e)
{
    const int h = roomAt (e.position);
    if (h != hover) { hover = h; setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }
}

//==============================================================================
DelveEditor::DelveEditor (DelveProcessor& p)
    : Editor (p, { "Del", "ve", "eight places for your table",
                   "DELVE", "D&D AMBIENCE, DANGER AND BATTLE", { "I", "II", "III", "IV", "V", "VI", "VII", "VIII" }, sk::ui::Emblem::gate, 3, "BOOK III", 3, 6 }),
      typed (p), map (p),
      set (p, "Delve", [] (const sk::rite::ExportSet<DelveProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::ExportSet<DelveProcessor>::Out& out)
      {
          // the place you are in: four loops of one length (Calm, Tense, Combat, the bed alone) and the eight one-shots
          const int loc = juce::jlimit (0, kLoc - 1, juce::roundToInt (s.params[(size_t) pLoc]) - 1);
          const juce::String kindName = kKindNames[juce::jlimit (0, kKinds - 1, juce::roundToInt (s.params[(size_t) lp (loc, lKind)]))];
          const juce::String head = juce::String (loc + 1) + " " + kindName + " - ";
          for (int st = 0; st < kLoopStates; ++st)
          {
              std::vector<float> L, R;
              if (! renderLoop (s.params, s.rate, loc, st, cancel, L, R)) return false;
              out.labels.push_back (head + kLoopNames[st]); out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
          }
          for (int pd = 0; pd < 8; ++pd)
          {
              std::vector<float> L, R;
              if (! renderPad (s.params, s.rate, loc, pd, cancel, L, R)) return false;
              out.labels.push_back (head + juce::String (kPadNames[pd]).toLowerCase()); out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
          }
          return true;
      })
{
    setMap (map);
    hideTabStrip();   // eight pages, one for each place: they follow the room you are in, so they keep the full card height
    setTightRows();   // six rows fit a card only at 30 px apart

    // ---- the plate (860 x 212): the move and the loop on the left, the map in the middle, tension, combat and the pads on the right
    plate (std::make_unique<Caption> ("TRAVEL"), { 16, 6, 120, 18 });
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pTravel, 1);
        cg->setListStyle (true);
        plate (std::move (cg), { 12, 24, 188, 24 * 4 });
    }
    plate (std::make_unique<sk::ui::Row> (proc, pTravelTime, "Travel time"), { 12, 124, 188, 24 });
    plate (std::make_unique<sk::ui::Row> (proc, pLoop, "Loop length"), { 12, 148, 188, 24 });
    {
        auto b = std::make_unique<sk::ui::TextButton> ("RENDER LOOPS");
        b->setTooltip ("Renders the place you are in, in the background: four loops of one length that loop without a seam (Calm, Tense, Combat, and the bed alone) and the eight one-shots. Then drag them out with the chip beside it. Render again after changing a dial.");
        b->onClick = [this] { set.renderNow(); set.poll(); renderTicks = 1; };
        renderButton = plate (std::move (b), { 12, 178, 90, 26 });
    }
    {
        auto d = std::make_unique<sk::rite::DragSet>();
        d->readyText = "DRAG OUT";
        d->busyText = "WAIT...";
        d->files = [this] { return set.files(); };
        d->busy = [this] { return renderTicks > 0 && set.busy(); };   // (set.busy() is also true before the first render)
        d->onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
        d->setTooltip ("Drag the files into your DAW or game project: for the place you are in, the Calm, Tense, Combat and bed-only loops (all the same length, so a game can crossfade between them) and the eight one-shots. Stereo files. Right-click to save a copy.");
        plate (std::move (d), { 106, 178, 94, 26 });
    }

    plate (std::make_unique<sk::ui::Row> (proc, pTension, "Tension"), { 640, 4, 208, 22 });
    plate (std::make_unique<sk::ui::Row> (proc, pThreat, "Menace"), { 640, 26, 208, 22 });
    {
        // the table's buttons: ROLL INITIATIVE starts the fight at round 1 (then the same button moves to the NEXT ROUND), VICTORY ends it
        // with a fanfare (out of combat the same button lays the party down to REST), BLOODIED, END COMBAT
        auto b = std::make_unique<sk::ui::TextButton> ("ROLL INITIATIVE");
        b->setTooltip ("Out of combat: roll initiative (a fanfare and drum roll, combat on at round 1). In combat: the next round (the battle grows each round, see Round Swell).");
        b->onClick = [this]
        {
            if (typed.getParam (pCombat) > 0.5f)
            {
                setParamValue (pRound, juce::jmin (20.0f, typed.getParam (pRound) + 1.0f));
                typed.sendCommand (cmdRound);
            }
            else
            {
                setParamValue (pRest, 0.0f); setParamValue (pRound, 1.0f); setParamValue (pCombat, 1.0f);
                typed.sendCommand (cmdInitiative);
            }
        };
        initButton = plate (std::move (b), { 640, 50, 102, 25 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("REST");
        b->setTooltip ("In combat: victory (a fanfare, then the aftermath). Out of combat: rest (a campfire, no danger, no creatures) or wake up.");
        b->onClick = [this]
        {
            if (typed.getParam (pCombat) > 0.5f)
            {
                setParamValue (pCombat, 0.0f); setParamValue (pRound, 1.0f); setParamValue (pBloodied, 0.0f);
                typed.sendCommand (cmdVictory);
            }
            else setParamValue (pRest, typed.getParam (pRest) > 0.5f ? 0.0f : 1.0f);
        };
        restButton = plate (std::move (b), { 746, 50, 102, 25 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("BLOODIED");
        b->setTooltip (proc.paramHelp (pBloodied));
        b->onClick = [this] { setParamValue (pBloodied, typed.getParam (pBloodied) > 0.5f ? 0.0f : 1.0f); };
        bloodButton = plate (std::move (b), { 640, 77, 102, 25 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("COMBAT");
        b->setTooltip (proc.paramHelp (pCombat));
        b->onClick = [this]
        {
            const bool on = typed.getParam (pCombat) > 0.5f;
            if (! on) setParamValue (pRest, 0.0f);
            else setParamValue (pRound, 1.0f);
            setParamValue (pCombat, on ? 0.0f : 1.0f);
        };
        combatButton = plate (std::move (b), { 746, 77, 102, 25 });
    }
    for (int i = 0; i < 8; ++i)
    {
        auto b = std::make_unique<sk::ui::TextButton> (kPadNames[i]);
        b->setTooltip (juce::String ("Cue: ") + kPadTips[i]);
        b->onClick = [this, i] { typed.sendCommand (cmdPad0 + i); };
        plate (std::move (b), { 640 + (i % 2) * 106, 104 + (i / 2) * 26, 102, 24 });
    }

    // ---- the cards: one page for each place, and every page has the same six
    const PV pv = [this] (int i) { return typed.getParam (i); };
    for (int loc = 0; loc < kLoc; ++loc)
    {
        auto art = [this, pv, loc] (int which)
        {
            return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, loc, which] (juce::Graphics& g, juce::Rectangle<float> box)
            {
                const Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
                if (which == 0) artBed (g, box, pv, loc);
                else if (which == 1) artWeight (g, box, pv, loc);
                else if (which == 2) artEvents (g, box, pv, loc, v);
                else if (which == 3) artEnemy (g, box, pv, loc, v);
                else if (which == 4) artWorld (g, box, pv, v);
                else artOut (g, box, v);
            });
        };
        const juce::String n = juce::String (loc + 1);
        wideCard (loc, "I THE BED", "place " + n + ": what holds it", art (0));
        row (loc, lp (loc, lKind), "Terrain");
        row (loc, lp (loc, lLevel), "Bed level");
        row (loc, lp (loc, lDrone), "Drone");
        row (loc, lp (loc, lRoot), "Root");
        row (loc, lp (loc, lChord), "Chord");
        row (loc, lp (loc, lAir), "Air");

        wideCard (loc, "II THE WEIGHT", "low end and shape", art (1));
        row (loc, lp (loc, lWeight), "Weight");
        row (loc, lp (loc, lDark), "Dark");
        row (loc, lp (loc, lMotion), "Motion");
        row (loc, lp (loc, lSpace), "Space");
        row (loc, lp (loc, lVar), "Variation");

        wideCard (loc, "III EVENTS", "what happens here", art (2));
        row (loc, lp (loc, lEvKind), "Event kind");
        row (loc, lp (loc, lEvRate), "Event rate");
        row (loc, lp (loc, lEvLevel), "Event level");
        row (loc, lp (loc, lDist), "Distance");

        wideCard (loc, "IV THE CREATURE", "what lurks, the danger, the battle", art (3));
        row (loc, lp (loc, lEnemy), "Creature");
        row (loc, lp (loc, lEnLevel), "Creature level");
        row (loc, lp (loc, lDread), "Danger");
        row (loc, pRound, "Round");
        row (loc, pRoundSwell, "Round swell");

        wideCard (loc, "V THE WORLD", "tension and the battle", art (4));
        row (loc, pRise, "Tension rise");
        row (loc, pFall, "Tension fall");
        row (loc, pAfter, "Aftermath");
        row (loc, pBpm, "Battle tempo");
        row (loc, pCombatLevel, "Battle level");
        row (loc, pDuck, "Duck");

        wideCard (loc, "VI THE OUTPUT", "and the level", art (5));
        row (loc, pSeed, "Seed");
        row (loc, pOneLevel, "Cue level");
        row (loc, pWidth, "Width");
        row (loc, pDry, "Dry");
        row (loc, pOutput, "Output");
        row (loc, pCeiling, "Ceiling");
    }

    finish();
}

void DelveEditor::setParamValue (int index, float value)
{
    if (auto* prm = typed.state->getParameter (typed.info (index).id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
        prm->endChangeGesture();
    }
}

void DelveEditor::tick()
{
    // the page follows the place you chose
    const int page = juce::jlimit (0, kLoc - 1, juce::roundToInt (typed.getParam (pLoc)) - 1);
    if (page != shownPage) { shownPage = page; selectTab (page); }
    if (combatButton != nullptr)
    {
        const bool on = typed.getParam (pCombat) > 0.5f;
        combatButton->setToggleState (on, juce::dontSendNotification);
        combatButton->setButtonText (on ? "END COMBAT" : "COMBAT");
    }
    {
        const bool on = typed.getParam (pCombat) > 0.5f;
        if (initButton != nullptr) initButton->setButtonText (on ? "NEXT ROUND" : "ROLL INITIATIVE");
        if (restButton != nullptr)
        {
            const bool rest = typed.getParam (pRest) > 0.5f;
            restButton->setButtonText (on ? "VICTORY" : (rest ? "WAKE UP" : "REST"));
            restButton->setToggleState (! on && rest, juce::dontSendNotification);
        }
        if (bloodButton != nullptr) bloodButton->setToggleState (typed.getParam (pBloodied) > 0.5f, juce::dontSendNotification);
    }
    if (renderButton != nullptr)
    {
        if (renderTicks > 0 && ! set.busy()) renderTicks = 0;
        renderButton->setButtonText (set.busy() && renderTicks > 0 ? "RENDERING" : "RENDER LOOPS");
    }
    if (renderTicks > 0) { set.poll(); }   // (the render runs once, for the click; it does not follow the dials while you play)
    if (msgTicks > 0) --msgTicks;
}

void DelveEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("PLACE");
    const int loc = juce::jlimit (0, kLoc - 1, juce::roundToInt (typed.getParam (pLoc)) - 1);
    values.add (juce::String (loc + 1) + "  " + kKindNames[juce::jlimit (0, kKinds - 1, juce::roundToInt (typed.getParam (lp (loc, lKind))))]);
    labels.add ("DANGER");
    values.add (map.hasView() ? juce::String (juce::roundToInt (100.0f * map.currentView().dread)) + " %" : juce::String ("0 %"));
    rightLabel = "STATE";
    rightValue = map.hasView() ? juce::String (kStateNames[juce::jlimit (0, kStates - 1, map.currentView().state)]) : juce::String (kStateNames[0]);
    if (map.hasView() && map.currentView().state == sCombat) rightValue << " - ROUND " << juce::String (map.currentView().round);
    if (typed.getParam (pBloodied) > 0.5f) rightValue << "  BLOODIED";
}
