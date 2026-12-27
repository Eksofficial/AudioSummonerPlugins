#include "ForsakenEditor.h"
#include <algorithm>
#include <cmath>

using namespace fsk;

namespace
{
    const juce::Colour kDusk (0xffa99bf2), kPale (0xffe6dffb), kEmber (0xffff8f5e), kAsh (0xff6a6878);

    void forsakenPalette() { sk::rite2::slate (kDusk, kPale, juce::Colour (0xffb7a8ff), juce::Colour (0xff0a0910)); }

    // the mark beside the title: a thread, cut
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
       #ifdef SK_GRIMOIRE
    {
        const auto m = r.getCentre();
        const auto a = sk::rite::pal().accent, k = sk::gm::ink();
        g.setColour (k); g.fillRoundedRectangle (m.x - 5.5f, m.y - 3.5f, 1.6f, 7.0f, 0.8f); g.fillRoundedRectangle (m.x - 2.5f, m.y - 6.0f, 1.6f, 12.0f, 0.8f);
        g.setColour (a); g.fillRoundedRectangle (m.x + 0.8f, m.y - 7.0f, 1.8f, 14.0f, 0.9f);
        g.setColour (k); g.fillEllipse (m.x + 4.6f, m.y - 3.0f, 1.9f, 1.9f); g.fillEllipse (m.x + 4.6f, m.y + 1.2f, 1.9f, 1.9f);
        return;
    }
       #endif
        g.setColour (c);
        const auto m = r.getCentre();
        juce::Path p;
        p.startNewSubPath (m.x - 8.0f, m.y + 1.0f); p.quadraticTo (m.x - 5.0f, m.y - 4.0f, m.x - 1.5f, m.y);
        p.startNewSubPath (m.x + 2.5f, m.y + 1.5f); p.quadraticTo (m.x + 5.0f, m.y + 3.0f, m.x + 5.5f, m.y + 7.5f);
        p.startNewSubPath (m.x + 3.5f, m.y - 7.5f); p.lineTo (m.x - 2.5f, m.y + 7.5f);
        g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const char* const kAbout =
        "A player cancels the spell, the reload, the charge. Forsaken makes the sound of that: it cuts your sound at any moment and gives it an ending made from its own last instant, so it goes on without a click or a gap and then collapses.\n\n"
        "Drop a sound on the screen, or press Arm and play one on the track. The blade is the exit point: drag it. Click one of the ten endings to hear it from there; click anywhere on the waveform to hear the cancel at that spot, and double-click to put another blade there. Right-click a blade to take it away. Points spreads up to eight of them evenly, or finds the sound's own events. Play runs from the start.\n\n"
        "Length and Force are how long and how violent it is, Space the room it dies in. Pitch, Tone and Scatter shape the way down. The ending is made of your sound alone; Layer adds a synthesised thump or spark, and is off until you turn it.\n\n"
        "DRAG THE FILES gives every exit point in several variations. Ending only starts exactly at the exit point: stop the source there and start the file, and they join. The time to stop at is in the file's name. Start + ending is the whole cancelled sound.\n\n"
        "Live, on a track: click the waveform or an ending to cut what is passing and hear it end; it comes back by itself. Cancel (a click, automation or any MIDI note) cuts whatever is passing and ends it, in every speaker of a surround track. Under the gear: when the sound comes back, how much of the last moment is held (Grab) and how far apart the variations are.";

    // each ending as nine bars
    void drawEnding (juce::Graphics& g, int e, juce::Rectangle<float> r, juce::Colour c)
    {
        static const float h[kNumEndings][9] = { { .8f, .9f, .6f, .75f, .3f, .5f, .15f, .3f, .1f }, { 1, .7f, .3f, .1f, .1f, .6f, .35f, .08f, .05f }, { 1, .95f, .85f, .72f, .58f, .44f, .3f, .17f, .08f },
                                                 { .8f, .35f, .25f, .3f, .42f, .6f, .8f, 1, .05f }, { 1, .3f, .75f, .15f, .55f, .3f, .1f, .35f, .15f }, { .9f, .15f, .8f, .05f, .65f, .05f, .05f, .4f, .05f },
                                                 { 1, .55f, .5f, .42f, .34f, .26f, .19f, .12f, .06f }, { .35f, .5f, .65f, .85f, .06f, 1, .7f, .35f, .12f }, { .8f, .65f, .55f, .45f, .36f, .28f, .2f, .14f, .1f },
                                                 { .9f, .08f, .8f, .06f, .06f, .75f, .05f, .05f, 1 } };
        g.setColour (c);
        const float w = r.getWidth() / 9.0f;
        for (int i = 0; i < 9; ++i)
        {
            const float v = juce::jmax (1.4f, h[e][i] * r.getHeight()), x = r.getX() + w * (float) i;
            float cy = r.getCentreY();
            if (e == eDrop) cy += 0.5f * (r.getHeight() - v);                                   // falls
            if (e == eDispel) cy -= 0.42f * r.getHeight() * (float) i / 8.0f;                    // lifts
            if (e == eShatter) cy += (i % 3 - 1) * 0.16f * r.getHeight() * (i > 0 ? 1.0f : 0.0f);  // flies apart
            if (e == eSmother && i > 0) { g.setColour (c.withMultipliedAlpha (0.55f)); }
            const float bw = e == eFizzle && i > 3 ? 1.4f : w * 0.55f;
            g.fillRect (juce::Rectangle<float> (x + (w - bw) * 0.5f, juce::jmax (r.getY(), cy - v * 0.5f), bw, juce::jmin (v, r.getHeight())));
        }
    }
}

juce::AudioProcessorEditor* ForsakenTraits::createEditor (sk::SkProcessorBase& p)
{
    forsakenPalette();
    return sk::rite2::makeEditor<ForsakenEditor> (static_cast<ForsakenProcessor&> (p));
}

//==============================================================================
ForsakenStage::ForsakenStage (ForsakenProcessor& p, std::shared_ptr<ForsakenPreview> pre) : typed (p), preview (std::move (pre)) {}

void ForsakenStage::setSound (std::vector<float> w, double seconds)
{
    const bool had = secs > 0.0;
    waveTop = 1.0e-4f; for (float v : w) waveTop = juce::jmax (waveTop, v);
    wave = std::move (w);
    for (auto& v : wave) v /= waveTop;
    secs = wave.empty() ? 0.0 : seconds;
    ghost = -1.0f;
    for (auto& e : ends) e.clear();
    previewVersion = -1;
    if (secs > 0.0) { if (! had) live = false; span = spanTo = secs * 1.25; } else live = true;
}

void ForsakenStage::setPlaces (const std::vector<float>& at)
{
    const int n = juce::jmin (kMaxPoints, (int) at.size());
    if (n < 1) return;
    for (int i = 0; i < n; ++i) typed.setParamFromUi (pExit1 + i, 100.0f * juce::jlimit (0.0f, 1.0f, at[(size_t) i]));
    typed.setParamFromUi (pPoints, (float) n);
    sel = juce::jmin (sel, n - 1);
}

void ForsakenStage::audition (float at, float runUp)
{
    if (secs <= 0.0) return;
    typed.postEvent (evAudition, at, runUp);
}

void ForsakenStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files) if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

int ForsakenStage::pointAt (juce::Point<float> p) const
{
    if (live || secs <= 0.0 || ! inWave (p)) return -1;
    int best = -1; float bd = 7.0f;
    for (int i = 0; i < points(); ++i)
    {
        const float d = std::abs (xOf (place (i) * secs) - p.x) - (i == chosen() ? 0.5f : 0.0f);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

void ForsakenStage::mouseDown (const juce::MouseEvent& e)
{
    dragging = -1; moved = false;
    if (const int en = endingAt (e.position); en >= 0)
    {
        typed.setParamFromUi (pEnding, (float) en);
        if (live) typed.sendCommand (cmdTap); else audition (place (chosen()), 0.35f);
        return;
    }
    if (secs > 0.0)
        for (int i = 0; i < 2; ++i) if (tab (i).contains (e.position)) { live = i == 1; return; }
    if (live && e.position.y < 170.0f && passing()) { if (! e.mods.isPopupMenu()) typed.sendCommand (cmdTap); return; }
    if (secs <= 0.0) { if (e.position.y < 150.0f && onBrowse) onBrowse(); return; }
    if (live || ! inWave (e.position)) return;
    const int k = pointAt (e.position);
    if (k >= 0)
    {
        if (e.mods.isPopupMenu())
        {
            if (points() < 2) { if (onSay) onSay ("The last exit point stays"); return; }
            std::vector<float> at; for (int i = 0; i < points(); ++i) if (i != k) at.push_back (place (i));
            setPlaces (at);
            return;
        }
        sel = k; dragging = k; ghost = -1.0f;
        return;
    }
    if (e.mods.isPopupMenu() || e.getNumberOfClicks() > 1) return;
    ghost = whereOf (e.position.x);
    if (ghost * secs < 0.002) ghost = (float) (0.002 / secs);
    audition (ghost, 0.35f);
}

void ForsakenStage::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0 || (! moved && e.getDistanceFromDragStart() < 2)) return;
    moved = true;
    const float w = whereOf (e.position.x);
    typed.setParamFromUi (pExit1 + dragging, 100.0f * juce::jmax (w, (float) (0.002 / juce::jmax (0.01, secs))));
}

void ForsakenStage::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0) audition (place (dragging), 0.35f);
    dragging = -1;
}

void ForsakenStage::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (live || secs <= 0.0 || ! inWave (e.position) || pointAt (e.position) >= 0) return;
    const int n = points();
    if (n >= kMaxPoints) { if (onSay) onSay ("Eight exit points at most"); return; }
    typed.setParamFromUi (pExit1 + n, 100.0f * whereOf (e.position.x));
    typed.setParamFromUi (pPoints, (float) (n + 1));
    sel = n; ghost = -1.0f;
}

void ForsakenStage::mouseMove (const juce::MouseEvent& e)
{
    hoverEnding = endingAt (e.position);
    hoverPoint = pointAt (e.position);
    setMouseCursor (hoverPoint >= 0 ? juce::MouseCursor::LeftRightResizeCursor
                  : hoverEnding >= 0 || (secs <= 0.0 && e.position.y < 150.0f) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

juce::String ForsakenStage::getTooltip()
{
    if (hoverEnding >= 0)
    {
        static const char* const what[kNumEndings] = {
            "Fizzle: it breaks into thinning crackle and its highs die.", "Choke: gulped shut, a swallowed bump, then nothing.", "Drop: the power goes; it slows down and sinks.",
            "Snap Back: the last moment is sucked backwards, faster and faster, into a stop.", "Shatter: it cracks and its pieces fly apart, ringing.", "Gutter: it flickers out like a flame.",
            "Smother: a hand over it, and a dull tail.", "Backfire: it swells, holds its breath and bursts.", "Dispel: it lifts away, thinner and higher.", "Jam: its sharpest moment slams, slower each time, and locks." };
        return what[hoverEnding];
    }
    if (secs <= 0.0) return "Drop a sound here or click to choose one. Without one, Forsaken cuts what passes on the track.";
    if (live) return "Click here, or an ending, to cut what is passing. Lit: heard; grey: cut; ember: the ending made of it.";
    if (hoverPoint >= 0) return "An exit point: drag it. Right-click takes it away.";
    return "Click to hear the sound cancelled there. Double-click puts an exit point there.";
}

void ForsakenStage::shed (float x, float y, int n, bool ember)
{
    for (auto& a : ash)
    {
        if (n <= 0) return;
        if (a.life > 0.0f) continue;
        --n;
        a = { x + 3.0f * (rnd.nextFloat() - 0.5f), y + kHalf * 1.2f * (rnd.nextFloat() - 0.5f), 0.2f + 1.5f * rnd.nextFloat(), -0.7f + 0.9f * rnd.nextFloat(), 1.0f, 1.0f + 1.5f * rnd.nextFloat(), ember };
    }
}

void ForsakenStage::update()
{
    time += 1.0 / 30.0;
    if (typed.copyView (view)) haveView = true;
    if (view.cuts != lastCuts) { if (view.cuts > lastCuts) { flash = 1.0f; if (live) shed (kX1 - 6.0f, kMid, 26, true); } lastCuts = view.cuts; }
    flash *= 0.88f;
    head = (head + 1) % (int) frames.size();
    float in = 0, out = 0; for (float ms : { 0.0f, 10.0f, 20.0f }) { in = juce::jmax (in, typed.envAgo (ms, false)); out = juce::jmax (out, typed.envAgo (ms, true)); }
    frames[(size_t) head] = { in, out, view.cancelled };

    // the endings the render thread has made
    {
        const std::unique_lock<std::mutex> sl (preview->lock, std::try_to_lock);
        if (sl.owns_lock() && preview->version != previewVersion) { previewVersion = preview->version; ends = preview->peaks; }
    }
    if (secs > 0.0)
    {   // room after the sound for the ending, the same wherever the exit point is
        const double total = 0.15 + typed.getParam (pLength) * 1.25;
        spanTo = secs + juce::jmin (total, secs * 0.75);
        span += (spanTo - span) * 0.25;
        if (view.playEnding && ! live && rnd.nextFloat() < 0.8f)
            shed (xOf (view.cutAt + view.endT), kMid, view.endT < 0.06f ? 16 : 2, true);
    }
    for (auto& a : ash)
    {
        if (a.life <= 0.0f) continue;
        a.x += a.vx + 0.3f * std::sin ((float) time * 3.0f + a.y * 0.1f); a.y += a.vy; a.vy += 0.045f; a.vx *= 0.96f; a.life -= 0.022f;
        if (a.y > 168.0f) a.life = 0.0f;
    }
}

void ForsakenStage::drawSound (juce::Graphics& g)
{
    using sk::rite::mono;
    const auto& P = sk::rite::screenOrPal();
    const int n = points(), cur = chosen();
    const float cutS = (float) (place (cur) * secs), cx = xOf (cutS), endX = xOf (secs);

    // the sound: lit up to the cut, ash after it
    const int bins = (int) wave.size();
    const float step = 2.0f;
    for (float x = kX0; x < endX - 0.5f; x += step)
    {
        const float a = (x - kX0) / (endX - kX0), b = (x + step - kX0) / (endX - kX0);
        float v = 0; for (int i = (int) (a * (float) bins); i <= (int) (b * (float) bins) && i < bins; ++i) v = juce::jmax (v, wave[(size_t) i]);
        const float h = juce::jmax (0.7f, std::pow (v, 0.75f) * kHalf);
        const bool before = x < cx;
        if (before)
        {
            const float near = juce::jlimit (0.0f, 1.0f, 1.0f - (cx - x) / 46.0f);
            g.setColour (P.accent.interpolatedWith (kPale, 0.7f * near).withAlpha (0.55f + 0.4f * near));
        }
        else g.setColour (kAsh.withAlpha (0.30f));
        g.fillRect (x, kMid - h, step - 0.6f, 2.0f * h);
    }
    // the ending of the chosen point
    const auto& en = ends[(size_t) cur];
    if (! en.empty())
    {
        const float px = (kX1 - kX0) / (float) juce::jmax (0.05, span);
        for (float x = cx; x < kX1; x += step)
        {
            const float t0 = (x - cx) / px, t1 = (x + step - cx) / px;
            const int i0 = (int) (t0 / ForsakenPreview::kStep), i1 = juce::jmax (i0, (int) (t1 / ForsakenPreview::kStep));
            if (i0 >= (int) en.size()) break;
            float v = 0; for (int i = i0; i <= i1 && i < (int) en.size(); ++i) v = juce::jmax (v, en[(size_t) i]);
            const float h = juce::jmin (kHalf + 5.0f, std::pow (v / waveTop, 0.75f) * kHalf);
            if (h < 0.4f) continue;
            const float fade = juce::jlimit (0.0f, 1.0f, (x - cx) / 90.0f);
            g.setColour (juce::Colour (0xffffd9b0).interpolatedWith (kEmber, fade).withAlpha (0.92f - 0.25f * fade));
            g.fillRect (x, kMid - h, step - 0.6f, 2.0f * h);
        }
    }
    // where it was last clicked
    if (ghost >= 0.0f)
    {
        const float x = xOf (ghost * secs);
        g.setColour (kPale.withAlpha (0.45f));
        for (float y = kTop; y < kBottom; y += 6.0f) g.fillRect (x - 0.5f, y, 1.0f, 3.0f);
    }
    // the blades
    float lastRight = -100.0f;
    std::vector<int> order; for (int i = 0; i < n; ++i) order.push_back (i);
    std::sort (order.begin(), order.end(), [this] (int a, int b) { return place (a) < place (b); });
    for (int i : order)
    {
        const bool on = i == cur, hot = i == hoverPoint || i == dragging;
        const float x = xOf (place (i) * secs);
        if (on) sk::rite::glow (g, { x, kMid }, 34.0f, kEmber, 0.10f + 0.10f * flash);
        g.setColour (on ? juce::Colours::white.withAlpha (0.92f) : (hot ? kPale : kPale.withAlpha (0.55f)));
        g.fillRect (x - (on ? 0.8f : 0.5f), kTop + 2.0f, on ? 1.6f : 1.0f, kBottom - kTop - 2.0f);
        juce::Path b; b.startNewSubPath (x - 5.0f, kTop - 4.0f); b.lineTo (x + 5.0f, kTop - 4.0f); b.lineTo (x + 5.0f, kTop + 3.0f); b.lineTo (x, kTop + 10.0f); b.lineTo (x - 5.0f, kTop + 3.0f); b.closeSubPath();
        g.setColour (on ? kEmber : (hot ? P.accent : juce::Colour (0xff4a4563)));
        g.fillPath (b);
        // its time, under it
        const auto t = juce::String (juce::roundToInt (place (i) * secs * 1000.0)) + (on ? " ms" : "");
        g.setFont (mono (on ? 9.5f : 8.5f, 0.0f));
        const float tw = g.getCurrentFont().getStringWidthFloat (t) + 4.0f, tx = juce::jlimit (kX0, kX1 - tw, x - tw * 0.5f);
        if (on || tx > lastRight)
        {
            if (on || std::abs (x - cx) > 42.0f) { g.setColour (on ? kPale : P.dim); g.drawText (t, juce::Rectangle<float> (tx, kBottom + 4.0f, tw, 12.0f), juce::Justification::centred, false); lastRight = tx + tw; }
        }
    }
    // where it is playing
    if (view.playing || view.playEnding)
    {
        const float x = xOf (view.playEnding ? view.cutAt + view.endT : view.playAt);
        if (x < kX1) { g.setColour ((view.playEnding ? kEmber : kPale).withAlpha (0.9f)); g.fillRect (x - 0.6f, kTop + 12.0f, 1.2f, kBottom - kTop - 12.0f); }
    }
}

// is anything coming into the track (the last quarter of a second)?
bool ForsakenStage::passing() const
{
    const int n = (int) frames.size();
    for (int i = 0; i < 8 && i < n; ++i) if (frames[(size_t) ((head - i + n) % n)].in > 0.002f) return true;
    return false;
}

void ForsakenStage::drawLive (juce::Graphics& g)
{
    using sk::rite::mono;
    using sk::rite::cinzel;
    const auto& P = sk::rite::screenOrPal();
    const int n = (int) frames.size();
    const float w = (kX1 - kX0) / (float) n;
    float heard = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const auto& f = frames[(size_t) ((head + 1 + i) % n)];
        const float x = kX0 + w * (float) i, hi = juce::jmin (1.0f, std::pow (f.in, 0.6f)) * kHalf, ho = juce::jmin (1.0f, std::pow (f.out, 0.6f)) * kHalf;
        heard = juce::jmax (heard, hi, ho);
        if (hi > 0.5f && f.cut) { g.setColour (kAsh.withAlpha (0.32f)); g.fillRect (x, kMid - hi, w * 0.7f, 2.0f * hi); }
        if (ho > 0.5f) { g.setColour (f.cut ? kEmber.withAlpha (0.88f) : P.accent.withAlpha (0.75f)); g.fillRect (x, kMid - ho, w * 0.7f, 2.0f * ho); }
        if (f.cut && ! frames[(size_t) ((head + i) % n)].cut && i > 0) { g.setColour (juce::Colours::white.withAlpha (0.85f)); g.fillRect (x - 0.8f, kTop, 1.6f, kBottom - kTop); }
    }
    g.setColour (P.line.withAlpha (0.6f)); g.fillRect (kX0, kMid - 0.35f, kX1 - kX0, 0.7f);
    if (secs <= 0.0 && heard < 2.0f)
    {
        g.setColour (kPale); g.setFont (cinzel (14.0f).withExtraKerningFactor (0.16f));
        g.drawText ("DROP A SOUND", juce::Rectangle<float> (0.0f, 54.0f, 314.0f, 20.0f), juce::Justification::centred, false);
        g.setColour (P.dim); g.setFont (mono (9.5f, 0.0f));
        g.drawText ("or Arm and play one on the track,", juce::Rectangle<float> (0.0f, 96.0f, 314.0f, 13.0f), juce::Justification::centred, false);
        g.drawText ("or just Cancel what is passing", juce::Rectangle<float> (0.0f, 110.0f, 314.0f, 13.0f), juce::Justification::centred, false);
    }
    g.setFont (mono (9.0f, 0.02f)); g.setColour (view.cancelled ? kEmber : P.dim);
    g.drawText (view.cancelled ? (view.ending ? "CUT: ENDING" : "CUT: SILENT") : "PASSING", juce::Rectangle<float> (kX0, kBottom + 4.0f, 150.0f, 12.0f), juce::Justification::centredLeft, false);
    if (! view.cancelled) g.drawText (passing() ? "CLICK TO CUT" : "NOTHING IS PASSING", juce::Rectangle<float> (kX0, kBottom + 4.0f, kX1 - kX0, 12.0f), juce::Justification::centred, false);
    g.setColour (P.dim); g.drawText ("5 S", juce::Rectangle<float> (kX1 - 60.0f, kBottom + 4.0f, 60.0f, 12.0f), juce::Justification::centredRight, false);
}

void ForsakenStage::drawEndings (juce::Graphics& g)
{
    using sk::rite::cinzel;
    const auto& P = sk::rite::screenOrPal();
    const int cur = juce::roundToInt (typed.getParam (pEnding));
    for (int e = 0; e < kNumEndings; ++e)
    {
        const auto r = endingBox (e);
        const bool on = e == cur, hot = e == hoverEnding;
        g.setColour (on ? kEmber.withAlpha (0.16f) : juce::Colours::white.withAlpha (hot ? 0.09f : 0.035f)); g.fillRoundedRectangle (r, 4.0f);
        g.setColour (on ? kEmber.withAlpha (0.9f) : P.line.withAlpha (hot ? 1.0f : 0.75f)); g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, on ? 1.3f : 0.9f);
        drawEnding (g, e, r.withTrimmedTop (7.0f).withHeight (17.0f).reduced (11.0f, 0.0f), on ? kEmber : (hot ? kPale : P.accent.withAlpha (0.7f)));
        g.setColour (on ? juce::Colours::white : (hot ? kPale : juce::Colour (0xffb4b1c2)));
        g.setFont (cinzel (8.6f).withExtraKerningFactor (0.04f));
        g.drawFittedText (juce::String (kEndingNames[e]).toUpperCase(), r.withTrimmedTop (28.0f).reduced (1.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
}

void ForsakenStage::paint (juce::Graphics& g)
{
    using sk::rite::mono;
    const auto& P = sk::rite::screenOrPal();
    const auto all = getLocalBounds().toFloat();
    sk::rite2::drawWell (g, all);
    g.setColour (P.line.withAlpha (0.45f)); g.fillRect (6.0f, 170.5f, 302.0f, 1.0f);

    if (live) drawLive (g); else drawSound (g);
    for (auto& a : ash)
    {
        if (a.life <= 0.0f) continue;
        g.setColour ((a.ember ? kEmber.interpolatedWith (kAsh, 1.0f - a.life) : kAsh).withAlpha (juce::jlimit (0.0f, 1.0f, a.life)));
        g.fillEllipse (a.x, a.y, a.size, a.size);
    }
    drawEndings (g);

    if (secs > 0.0)
    {
        g.setColour (P.dim); g.setFont (mono (9.0f, 0.0f));
        const auto name = typed.state->state.getProperty ("soundName", "").toString();
        g.drawText ((name.isNotEmpty() ? name : juce::String ("Your sound")) + "  " + juce::String (secs, 2) + " s", juce::Rectangle<float> (kX0 + 2.0f, 5.0f, 206.0f, 13.0f), juce::Justification::centredLeft, true);
        for (int i = 0; i < 2; ++i)
        {
            const auto r = tab (i); const bool on = (i == 1) == live;
            g.setColour (on ? P.accent.withAlpha (0.22f) : juce::Colours::transparentBlack); g.fillRoundedRectangle (r, 3.0f);
            g.setColour (on ? kPale : P.dim); g.setFont (mono (8.5f, 0.02f)); g.drawText (i == 0 ? "SOUND" : "LIVE", r, juce::Justification::centred, false);
        }
    }
    else { g.setColour (P.dim); g.setFont (mono (9.0f, 0.02f)); g.drawText ("LIVE", juce::Rectangle<float> (kX0 + 2.0f, 5.0f, 60.0f, 13.0f), juce::Justification::centredLeft, false); }

    if (dropping)
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (all.withHeight (170.0f), 9.0f);
        g.setColour (kPale); g.setFont (sk::rite::cinzel (14.0f).withExtraKerningFactor (0.16f));
        g.drawText ("LET IT GO HERE", all.withHeight (170.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
ForsakenEditor::ForsakenEditor (ForsakenProcessor& p)
    : Editor (p, { "Forsaken", kAbout, drawMark, "cancels a sound and gives it an ending" }), typed (p), preview (std::make_shared<ForsakenPreview>()), stage (p, preview), sound (p, Dsp::kMaxSeconds),
      set (p, "Forsaken", [pre = preview] (const sk::rite::TakeSet<ForsakenProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<ForsakenProcessor>::Out& out)
      {
          if (s.meta.size() < 5) return false;
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          std::vector<float> ch[2];
          size_t off = 0;
          for (int k = 0; k < juce::jmin (2, (int) s.meta[1], (int) (s.meta.size() - 2) / 3); ++k)
          {
              const int len = juce::jmax (0, (int) s.meta[(size_t) (2 + k * 3)]);
              if (off + (size_t) len > s.audio.size()) break;
              ch[k].resize ((size_t) (len / ratio));
              if (! ch[k].empty()) sk::resampleSinc (s.audio.data() + off, len, ratio, ch[k].data(), (int) ch[k].size());
              off += (size_t) len;
          }
          const int len = (int) ch[0].size();
          if (len < 256) return false;
          const float* R = ch[1].size() >= ch[0].size() ? ch[1].data() : nullptr;
          const float* prm = s.params.data();
          const int pts = juce::jlimit (1, kMaxPoints, (int) std::lround (prm[pPoints])), vars = variationsThatFit (prm, len / s.rate);
          const bool whole = prm[pExport] > 0.5f;
          const juce::String name (kEndingNames[juce::jlimit (0, kNumEndings - 1, (int) std::lround (prm[pEnding]))]);
          auto voice = std::make_unique<Voice>(); voice->prepare (s.rate);
          std::vector<std::pair<int, int>> order;   // (the cut, which point)
          for (int i = 0; i < pts; ++i) order.push_back ({ cutSample (prm[pExit1 + i] * 0.01, len, s.rate), i });
          std::sort (order.begin(), order.end());
          std::array<std::vector<float>, kMaxPoints> peaks;
          for (size_t o = 0; o < order.size(); ++o)
          {
              const auto [cut, point] = order[o];
              const bool again = o > 0 && order[o - 1].first == cut;
              for (int k = 0; k < (again ? 1 : vars); ++k)
              {
                  std::vector<float> L, Rr;
                  if (! renderCancel (*voice, ch[0].data(), R, len, cut, s.rate, prm, s.seed, k, whole, L, Rr, &cancel)) return false;
                  if (k == 0)
                  {
                      const size_t from = whole ? (size_t) cut : 0; const double hop = ForsakenPreview::kStep * s.rate;
                      auto& pk = peaks[(size_t) point]; pk.assign ((size_t) ((double) (L.size() - from) / hop) + 1, 0.0f);
                      for (size_t i = from; i < L.size(); ++i) { auto& q = pk[juce::jmin (pk.size() - 1, (size_t) ((double) (i - from) / hop))]; q = juce::jmax (q, std::abs (L[i]), std::abs (Rr[i])); }
                  }
                  if (again) continue;   // (two points on the same millisecond make one set of files)
                  const auto ms = juce::String (juce::roundToInt (cut / s.rate * 1000.0));
                  out.labels.push_back (whole ? "cancelled at " + ms + " ms " + name + " v" + juce::String (k + 1) : name + " from " + ms + " ms v" + juce::String (k + 1));
                  out.L.push_back (std::move (L)); out.R.push_back (std::move (Rr));
              }
          }
          const std::lock_guard<std::mutex> sl (pre->lock);
          pre->peaks = std::move (peaks); ++pre->version;
          return true;
      })
{
    setStage (stage);

    using sk::rite2::Icon;
    cell (false, 0, pPitch, "Pitch", Icon::none).iconFn = [this] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {   // the bend itself
        const float v = typed.getParam (pPitch) / 24.0f;
        juce::Path q; const float x0 = r.getX() + 2.0f, x1 = r.getRight() - 2.0f, y = r.getCentreY();
        for (int i = 0; i <= 16; ++i) { const float t = (float) i / 16.0f, yy = y - 10.0f * v * std::pow (t, 0.8f); if (i == 0) q.startNewSubPath (x0, yy); else q.lineTo (x0 + (x1 - x0) * t, yy); }
        g.setColour (c.withMultipliedAlpha (0.35f)); g.fillRect (x0, y - 0.4f, x1 - x0, 0.8f);
        g.setColour (c); g.strokePath (q, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    auto& tone = cell (false, 1, pTone, "Tone", Icon::lowcut);
    tone.valueFn = [this] { const int v = juce::roundToInt (typed.getParam (pTone)); return v == 0 ? juce::String ("As it is") : juce::String (std::abs (v)) + (v < 0 ? " dark" : " bright"); };
    cell (false, 2, pScatter, "Scatter", Icon::noise);
    auto& pts = cell (true, 0, -1, "Points", Icon::none);
    pts.iconFn = [this] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const int n = stage.points();
        g.setColour (c.withMultipliedAlpha (0.4f)); g.fillRect (r.getX(), r.getCentreY() - 0.5f, r.getWidth(), 1.0f);
        g.setColour (c);
        for (int i = 0; i < n; ++i) g.fillRect (r.getX() + r.getWidth() * ((float) i + 0.5f) / (float) n - 0.8f, r.getY() + 5.0f, 1.6f, r.getHeight() - 10.0f);
    };
    pts.valueFn = [this] { const int n = stage.points(); return juce::String (n) + (n == 1 ? " exit" : " exits"); };
    pts.menuFn = [this] (juce::PopupMenu& m) { pointsMenu (m); };
    pts.pickFn = [this] (int r) { pickPoints (r); };
    pts.setTooltip ("How many places the sound can be cut at: spread evenly, or found at the sound's own events. Drag the blades on the screen to move them.");
    auto& layer = cell (true, 1, pLayer, "Layer", Icon::click);
    layer.valueFn = [this] { const int v = juce::roundToInt (typed.getParam (pLayer)); return v == 0 ? juce::String ("Off") : juce::String (v < 0 ? "Thump " : "Spark ") + juce::String (std::abs (v)); };
    armCell = &actionCell (true, 2, "Arm", Icon::learn, [this] { typed.sendCommand (cmdArm); }, "Records the next sound on the track (in stereo, up to 20 seconds) as the one to cancel.");
    armCell->litFn = [this] { return stage.view.armed || stage.view.recording; };
    armCell->valueFn = [this] { return juce::String (stage.view.recording ? "Recording" : stage.view.armed ? "Waiting" : "Input"); };

    knob (0, pLength, "Length");
    knob (1, pForce, "Force");
    knob (2, pSpace, "Space");

    segments ({ { "Ending only", Icon::none }, { "Start + ending", Icon::none } }).bindChoice (p, pExport);
    cancelPill = &actionPill ("Cancel", [this] { return stage.view.cancelled; }, [this]
    {
        if (juce::roundToInt (typed.getParam (pRearm)) == raReleased)
        {
            const bool on = typed.getParam (pCancel) > 0.5f;
            typed.setParamFromUi (pCancel, on ? 0.0f : 1.0f);
        }
        else { if (typed.getParam (pCancel) > 0.5f) typed.setParamFromUi (pCancel, 0.0f); typed.sendCommand (cmdCancel); }
        if (! sound.hasSound()) stage.live = true;
    }, fsk::help (pCancel));
    playPill = &actionPill ("Play", [this] { return stage.view.playing || stage.view.playEnding; }, [this]
    {
        if (stage.view.playing || stage.view.playEnding) { typed.sendCommand (cmdStop); return; }
        if (! sound.hasSound()) { say (stage.hasSound() ? "The host is not running audio: start it and press Play" : "No sound yet: drop one on the screen, or Arm"); return; }
        stage.live = false; stage.audition (stage.place (stage.chosen()), -1.0f);
    }, "Plays your sound from the start up to the chosen exit point, and then its ending.");

    footRow (0, pVariations, "Variations");
    addAndMakeVisible (chip);
    chip.setBounds (30, 554, kW - 60, 30);
    chip.readyText = "DRAG THE FILES";
    chip.busyText = "MAKING THE ENDINGS...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return sound.hasSound() && set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag out every exit point in all its variations. The time to stop the source at is in each name. Right-click to save copies.");

    stage.onFile = [this] (const juce::File& f) { load (f); };
    stage.onBrowse = [this] { browse(); };
    stage.onSay = [this] (const juce::String& s) { say (s); };

    for (auto [param, label] : { std::pair<int, const char*> { pGrab, "Grab" }, { pVary, "Vary" }, { pRearm, "Sound returns" }, { pReturn, "Return fade" }, { pMidi, "MIDI notes cancel" }, { pOutput, "Output" }, { pCeiling, "Ceiling" } })
        setting (param, label);
    settingButton ("LOAD SOUND", [this] { browse(); });
    settingButton ("FORGET SOUND", [this] { typed.sendCommand (cmdStop); sound.forget(); readSound(); });
    enableLightMode (forsakenPalette);
    readSound();
}

// stereo, untouched at both ends, so the exit times are the file's own
bool ForsakenEditor::load (const juce::File& file)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (file));
    if (r == nullptr || r->sampleRate < 1000.0) { say ("That file isn't an audio format I can read."); return false; }
    if (r->lengthInSamples < 256) { say ("That file is empty."); return false; }
    const int n = (int) juce::jmin (r->lengthInSamples, (juce::int64) (Dsp::kMaxSeconds * r->sampleRate));
    const bool cutShort = r->lengthInSamples > n, two = r->numChannels > 1;
    juce::AudioBuffer<float> b (2, n); r->read (&b, 0, n, 0, true, two);
    const float peak = juce::jmax (b.getMagnitude (0, 0, n), two ? b.getMagnitude (1, 0, n) : 0.0f);
    if (peak < 1.0e-5f) { say ("That file is silent."); return false; }
    if (cutShort) b.applyGainRamp (n - (int) (0.005 * r->sampleRate), (int) (0.005 * r->sampleRate), 1.0f, 0.0f);
    std::vector<sk::render::SlotLoad> in;
    in.push_back ({ 0, std::vector<float> (b.getReadPointer (0), b.getReadPointer (0) + n), r->sampleRate, peak });
    in.push_back ({ 1, two ? std::vector<float> (b.getReadPointer (1), b.getReadPointer (1) + n) : std::vector<float>(), r->sampleRate, two ? peak : 0.0f });
    typed.sendCommand (cmdStop);
    typed.state->state.setProperty ("soundName", file.getFileNameWithoutExtension(), nullptr);
    sk::render::setMemorySlots (typed, in);
    sound.refresh(); readSound(); set.renderNow();
    stage.live = ! stage.hasSound();
    say (cutShort ? juce::String ("Only its first 20 seconds are kept") : "Loaded " + file.getFileNameWithoutExtension());
    return true;
}

void ForsakenEditor::browse()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a sound", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc) { if (const auto f = fc.getResult(); f != juce::File()) load (f); });
}

// the waveform and the events, from the kept sound
void ForsakenEditor::readSound()
{
    std::vector<float> a, m;
    typed.readLatestMemory (a, m);   // (a load shows at once, also while the host is not running audio)
    events.clear();
    const int n = m.size() >= 5 ? juce::jmin ((int) a.size(), (int) m[2]) : 0;
    if (n < 256) { stage.setSound ({}, 0.0); return; }
    const float* R = m.size() >= 8 && m[5] >= m[2] && (int) a.size() >= 2 * n ? a.data() + n : nullptr;
    std::vector<float> w (600, 0.0f);
    for (int i = 0; i < n; ++i) { auto& v = w[(size_t) ((juce::int64) i * 600 / n)]; v = juce::jmax (v, std::abs (a[(size_t) i]), R != nullptr ? std::abs (R[i]) : 0.0f); }
    const double rate = m[0] > 1000.0f ? m[0] : 48000.0;
    events = findExits (a.data(), R, n, rate, kMaxPoints);
    stage.setSound (std::move (w), n / rate);
}

void ForsakenEditor::pointsMenu (juce::PopupMenu& m)
{
    m.addItem (20, events.empty() ? juce::String ("At its own events (none found)") : "At its own events (" + juce::String ((int) events.size()) + ")", ! events.empty());
    m.addSeparator();
    for (int i = 1; i <= kMaxPoints; ++i) m.addItem (i, i == 1 ? juce::String ("1, in the middle") : juce::String (i) + ", spread evenly", true, false);
}

void ForsakenEditor::pickPoints (int r)
{
    if (r == 20) { stage.setPlaces (events); return; }
    std::vector<float> at; for (int i = 0; i < r; ++i) at.push_back ((float) (i + 1) / (float) (r + 1));
    stage.setPlaces (at);
}

void ForsakenEditor::tick()
{
    stage.update();
    if (stage.haveView)
    {
        const auto& v = stage.view;
        const bool changed = sound.poll (v.memVersion);
        bool captured = false;
        if (lastCaptures >= 0 && v.captures != lastCaptures) { sound.captured(); captured = true; }
        lastCaptures = v.captures;
        if (changed || captured) readSound();
        if (captured) stage.live = ! stage.hasSound();
        set.poll (changed, sound.hasSound());
        const juce::String c = v.cancelled && ! v.tapped && juce::roundToInt (typed.getParam (pRearm)) == raReleased ? "Release" : "Cancel", pl = v.playing || v.playEnding ? "Stop" : "Play";
        if (cancelPill->getButtonText() != c) cancelPill->setButtonText (c);
        if (playPill->getButtonText() != pl) playPill->setButtonText (pl);
    }
    chip.repaint();
    if (msgTicks > 0) --msgTicks;
}

void ForsakenEditor::footer (juce::String& left, juce::String& right)
{
    left = juce::String (kEndingNames[juce::jlimit (0, kNumEndings - 1, juce::roundToInt (typed.getParam (pEnding)))]) + "   .   " + juce::String (stage.points()) + (stage.points() == 1 ? " exit" : " exits");
    right = sk::gm::layout (proc.getTotalNumOutputChannels()) + "   .   1.5 ms latency";
}

void ForsakenEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    const auto& v = stage.view;
    if (v.recording) { s = "Recording... (it stops when it goes quiet)"; return; }
    if (v.armed) { s = "Armed: play the sound on the track"; return; }
    if (v.cancelled && ! v.playing && ! v.playEnding)
    {
        const int r = stage.view.tapped ? (int) raEnding : juce::roundToInt (typed.getParam (pRearm));
        s = r == raReleased ? "Cut. Silent until released" : r == raNextSound ? "Cut. Waiting for the next sound" : "Cut. Back after the ending";
        return;
    }
    if (! stage.hasSound()) { s = "Passing the track through until you cancel it"; return; }
    std::vector<float> prm ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = typed.getParam (i);
    const int want = juce::roundToInt (prm[pVariations]), fit = variationsThatFit (prm.data(), stage.seconds());
    s = set.busy() ? juce::String ("Making the endings...") : juce::String (set.takeCount()) + (set.takeCount() == 1 ? " file ready" : " files ready");
    if (fit < want) s << "   .   only " << fit << " of " << want << " variations fit";
}
