#include "ColosseumEditor.h"

using namespace col;
using namespace col::ui;

namespace
{
    void colosseumPalette()
    {
        // Classic: warm stone, bone, sand
        skc::classic() = { juce::Colour (0xff13110d), juce::Colour (0xff1c1913), juce::Colour (0xff181510), juce::Colour (0xff383022),
                           juce::Colour (0xff4a3f2c), juce::Colour (0xfff0e7d3), juce::Colour (0xffa59a84), juce::Colour (0xffe2b45a),
                           juce::Colour (0xffc9bda4), juce::Colour (0xffb8813a), juce::Colour (0xff38301c), juce::Colour (0xfffff0c8),
                           juce::Colour (0xfff0c878), juce::Colour (0xff1c1913), juce::Colour (0xff463a1e) };
        // Grimoire: arena sand, with sky blue (what is still in the air) as the second colour
        skc::grimoireAccent() = { juce::Colour (0xffe2b45a), juce::Colour (0xfff6d58c), juce::Colour (0xff86b4c8), juce::Colour (0xff231a08) };
    }
    juce::Font disp (float h) { return grimoire::on() ? grimoire::display (h) : skc::title (h * 0.82f); }
    juce::String jstr (const std::string& s) { return juce::String::fromUTF8 (s.c_str(), (int) s.size()); }

    // one colour for each kind of sound: the body, what flies, what lands, what follows
    juce::Colour laneColour (int l)
    {
        juce::Colour c;
        switch (l)
        {
            case lCloth: case lFeet: case lVoice: c = juce::Colour (0xffd8c39a); break;
            case lCharge: case lCast: case lProj: case lWhoosh: c = juce::Colour (0xff86b4c8); break;
            case lImpact: case lSpell: c = juce::Colour (0xfff08a4b); break;
            default: c = juce::Colour (0xffa9b07a); break;
        }
        return sk::lightmode::on() ? c.darker (0.55f) : c;
    }

    // the dark strip a row, a list or a bar stands in
    juce::Colour well() { return sk::lightmode::on() ? skc::line.withAlpha (0.22f) : skc::mapBg.withAlpha (0.65f); }

    // (a screen reader says the control's name: the kit's rows and dials draw it but do not give it to their slider)
    void nameSlider (juce::Component& c, const juce::String& n) { for (auto* k : c.getChildren()) if (auto* s = dynamic_cast<juce::Slider*> (k)) s->setTitle (n); }

    void setParam (ColosseumProcessor& p, int i, float v) { p.setParamFromUi (i, v); }

    //==========================================================================
    // a flat key: one of a set, or a switch
    class Key : public juce::Button
    {
    public:
        Key (const juce::String& t, const juce::String& tip, float size = 12.0f) : juce::Button (t), font (size) { setTooltip (tip); setTitle (t); setWantsKeyboardFocus (false); }
        std::function<bool()> isOn, isDim;
        juce::Colour lit; int icon = 0;          // 1 = play, 2 = cross
        bool isLit() const { return isOn && isOn(); }
        void sync() { const bool o = isLit(), d = isDim && isDim(); if (o != getToggleState()) setToggleState (o, juce::dontSendNotification); if (d != wasDim) { wasDim = d; repaint(); } }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const bool o = isLit(), d = isDim && isDim();
            const auto r = getLocalBounds().toFloat().reduced (0.5f);
            const auto hot = lit.isTransparent() ? skc::brass : lit;
            g.setColour (o ? hot.withMultipliedAlpha (d ? 0.35f : 1.0f) : over ? skc::panel.interpolatedWith (skc::brass, down ? 0.30f : 0.16f) : sk::lightmode::on() ? skc::panel.brighter (0.25f) : skc::panel.darker (0.12f));
            grimoire::fillBox (g, r, 4.0f);
            if (! o) { g.setColour (skc::line.withMultipliedAlpha (d ? 0.4f : 0.9f)); grimoire::drawBox (g, r, 4.0f, 1.0f); }
            const auto ink = o ? (sk::lightmode::on() ? juce::Colour (0xfffbf5e6) : juce::Colour (0xff1a1409)) : skc::text.withMultipliedAlpha (d ? 0.42f : over ? 1.0f : 0.86f);
            g.setColour (ink);
            if (icon == 1) { juce::Path p; const float c = r.getCentreX(), m = r.getCentreY(); p.addTriangle (c - 3.0f, m - 4.0f, c - 3.0f, m + 4.0f, c + 4.0f, m); g.fillPath (p); return; }
            g.setFont (getHeight() < 18 ? skc::sans (font, true) : disp (font));
            g.drawFittedText (getButtonText(), getLocalBounds().reduced (3, 0), juce::Justification::centred, 1, 0.75f);
        }
    private:
        float font; bool wasDim = false;
    };

    //==========================================================================
    // a control as one filled bar: its name on the left, its value on the right (drag anywhere on it; double-click puts it back)
    class Bar : public juce::Slider
    {
    public:
        Bar (ColosseumProcessor& p, int param, const juce::String& n) : info (p.info (param)), label (n), att (*p.state->getParameter (p.info (param).id), *this, nullptr)
        {
            setSliderStyle (juce::Slider::LinearBar); setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0); setSliderSnapsToMousePosition (false);
            setDoubleClickReturnValue (true, info.def); setTitle (info.name); setTooltip (p.paramHelp (param)); setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
            sk::help::setTipTitle (*this, juce::String (info.name));
        }
        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced (0.5f); const float x = (float) valueToProportionOfLength (getValue()), z = info.lo < 0.0f ? (float) valueToProportionOfLength (0.0) : 0.0f;
            const bool hot = isMouseOverOrDragging();
            g.setColour (well()); grimoire::fillBox (g, r, 3.0f);
            const float a = r.getX() + juce::jmin (x, z) * r.getWidth(), b = r.getX() + juce::jmax (x, z) * r.getWidth();
            g.setColour (skc::brass.withAlpha (hot ? 0.36f : 0.24f)); g.fillRect (a, r.getY() + 1.0f, juce::jmax (0.0f, b - a), r.getHeight() - 2.0f);
            g.setColour (skc::brass); g.fillRect (juce::jlimit (r.getX() + 1.0f, r.getRight() - 3.0f, r.getX() + x * r.getWidth() - 1.0f), r.getY() + 2.0f, 2.0f, r.getHeight() - 4.0f);
            g.setColour (hot ? skc::brass.withAlpha (0.7f) : skc::line); grimoire::drawBox (g, r, 3.0f, 1.0f);
            g.setFont (skc::sans (11.0f)); g.setColour (skc::text); g.drawText (label, getLocalBounds().withTrimmedLeft (8), juce::Justification::centredLeft, false);
            const double v = getValue(); g.drawText ((info.signedDisplay && v > 0.0 ? "+" : "") + juce::String (v, info.decimals) + " " + info.unit, getLocalBounds().withTrimmedRight (8), juce::Justification::centredRight, false);
        }
        void mouseEnter (const juce::MouseEvent& e) override { juce::Slider::mouseEnter (e); repaint(); }
        void mouseExit (const juce::MouseEvent& e) override { juce::Slider::mouseExit (e); repaint(); }
    private:
        const sk::ParamInfo& info; juce::String label; juce::SliderParameterAttachment att;
    };

    // one container's row: its name and keys on the left, its sounds in time on the right
    class LaneRow : public juce::Component, public juce::FileDragAndDropTarget, public juce::TooltipClient
    {
    public:
        static constexpr int kHead = 178;
        LaneRow (Model& mo, int l) : m (mo), lane (l), listen ("Listen", "Plays one of this container's files, the next one each time."), mute ("M", ColosseumTraits::help (pMute + l), 10.0f), lock ("L", ColosseumTraits::help (pLock + l), 10.0f)
        {
            const juce::String n = kLane[l].name;
            setTitle (n); setName (n);
            listen.icon = 1; listen.setTitle ("Listen to " + n); mute.setTitle ("Mute " + n); lock.setTitle ("Lock " + n);
            listen.isDim = [this] { return ! playable(); };
            listen.onClick = [this] { audition(); };
            mute.isOn = [this] { return m.on (pMute + lane); }; mute.lit = juce::Colour (0xffd9694a); mute.onClick = [this] { setParam (m.proc, pMute + lane, m.on (pMute + lane) ? 0.0f : 1.0f); };
            lock.isOn = [this] { return m.on (pLock + lane); }; lock.onClick = [this] { setParam (m.proc, pLock + lane, m.on (pLock + lane) ? 0.0f : 1.0f); };
            for (auto* k : { &listen, &mute, &lock }) addAndMakeVisible (*k);
        }
        void resized() override
        {
            const int h = getHeight(), s = juce::jmin (17, h - 2), y = (h - s) / 2;
            lock.setBounds (kHead - 24, y, 19, s); mute.setBounds (kHead - 45, y, 19, s); listen.setBounds (kHead - 66, y, 19, s);
        }
        void sync() { listen.sync(); mute.sync(); lock.sync(); }

        double xToSec (double x) const { return (x - kHead) / juce::jmax (1, getWidth() - kHead - 6) * m.total; }
        float secToX (double s) const { return (float) (kHead + s / m.total * (getWidth() - kHead - 6)); }

        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat(); const bool chosen = m.lane == lane, uses = m.plan->uses[lane], quiet = m.on (pMute + lane);
            const auto tint = laneColour (lane);
            if (over) { g.setColour (skc::brass.withAlpha (0.30f)); grimoire::fillBox (g, r.reduced (1.0f, 0.5f), 4.0f); }
            else if (chosen) { g.setColour (skc::brass.withAlpha (0.13f)); grimoire::fillBox (g, r.reduced (1.0f, 0.5f), 4.0f); }
            g.setColour (tint.withMultipliedAlpha (uses ? 1.0f : 0.35f)); g.fillRoundedRectangle (4.0f, 4.0f, 3.0f, r.getHeight() - 8.0f, 1.5f);
            int ready = 0, loading = 0, wrong = 0; for (const auto& e : m.files[(size_t) lane]) { if (e.status == Status::ready) ++ready; else if (e.status == Status::loading) ++loading; else ++wrong; }
            g.setFont (skc::sans (11.5f, chosen)); g.setColour (uses || chosen ? skc::text : skc::dim.withMultipliedAlpha (0.75f));
            g.drawFittedText (kLane[lane].name, 12, 0, 78, getHeight(), juce::Justification::centredLeft, 1, 0.8f);
            g.setFont (skc::sans (10.5f)); g.setColour (wrong > 0 ? juce::Colour (0xffe4765a) : ready > 0 ? skc::brass : skc::dim);
            g.drawText (loading > 0 ? "..." : juce::String (ready) + (wrong > 0 ? "!" : ""), 84, 0, 24, getHeight(), juce::Justification::centredRight, false);

            // the time side
            const float x0 = (float) kHead, y0 = 1.5f, h = r.getHeight() - 3.0f;
            g.setColour (well()); grimoire::fillBox (g, x0, y0, r.getWidth() - x0 - 2.0f, h, 3.0f);
            juce::Graphics::ScopedSaveState clip (g); g.reduceClipRegion (juce::Rectangle<float> (x0, y0, r.getWidth() - x0 - 2.0f, h).toNearestInt());
            for (int k = 0; k < m.plan->n; ++k) if (m.plan->ev[k].lane == lane) block (g, m.plan->ev[k], tint, y0, h, k == hovered);
            // the hits
            for (int k = 0; k < m.plan->nHits; ++k) { g.setColour (skc::brass.withAlpha (k == 0 ? 0.95f : 0.45f)); g.fillRect (secToX (m.plan->hitTime + m.plan->hit[k]) - 0.75f, 0.0f, 1.5f, r.getHeight()); }
            juce::String hint;
            if (over) hint = "Drop to add to " + juce::String (kLane[lane].name);
            else if (loading > 0 && ready == 0) hint = "Loading " + juce::String (loading) + (loading == 1 ? " file..." : " files...");
            else if (m.plan->perLane[lane] == 0) hint = ! uses ? "Not part of this action" : quiet ? "Muted" : wrong > 0 ? "Its files are missing or unreadable: it is skipped" : "Empty, so it is skipped: drop files here";
            if (hint.isNotEmpty())
            {
                g.setColour (over ? skc::text : skc::dim.withMultipliedAlpha (uses ? 0.95f : 0.55f)); g.setFont (skc::sans (10.5f, over));
                // (clear of the first hit's line)
                const float hx = secToX (m.plan->hitTime) + 8.0f; const float room = r.getWidth() - 8.0f - hx, before = hx - 20.0f - x0;
                const auto area = room > 215.0f || room > before ? juce::Rectangle<float> (hx, y0, room, h) : juce::Rectangle<float> (x0 + 8.0f, y0, before, h);
                g.drawFittedText (hint, area.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
            }
        }

        void mouseMove (const juce::MouseEvent& e) override { const int b = blockAt (e.position); if (b != hovered) { hovered = b; repaint(); } setMouseCursor (b >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); }
        void mouseExit (const juce::MouseEvent&) override { if (hovered >= 0) { hovered = -1; repaint(); } }
        void mouseDown (const juce::MouseEvent& e) override
        {
            m.choose (lane);
            if (e.mods.isPopupMenu()) { menu(); return; }
            if (blockAt (e.position) < 0) return;
            start = m.param (pOff + lane); moving = m.dragging = true;
            par()->beginChangeGesture();
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! moving) return;
            const double ms = e.getDistanceFromDragStartX() / (double) juce::jmax (1, getWidth() - kHead - 6) * m.total * 1000.0 * (e.mods.isShiftDown() ? 0.2 : 1.0);
            const float v = (float) juce::jlimit (-1000, 1000, juce::roundToInt (start + ms));
            par()->setValueNotifyingHost (par()->convertTo0to1 (v));
            m.say (juce::String (kLane[lane].name) + ": " + (v > 0 ? "+" : "") + juce::String ((int) v) + " ms (double-click puts it back)", false);
        }
        void mouseUp (const juce::MouseEvent&) override { if (moving) { moving = m.dragging = false; par()->endChangeGesture(); } }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (blockAt (e.position) >= 0) { setParam (m.proc, pOff + lane, 0.0f); m.say (juce::String (kLane[lane].name) + " is back at the action's own time.", false); } }

        juce::String getTooltip() override
        {
            const int b = hovered;
            if (b >= 0 && b < m.plan->n && m.plan->ev[b].lane == lane)
            {
                const auto& e = m.plan->ev[b]; const double at = (m.plan->hitTime + e.t) * 1000.0;
                return (e.stand ? juce::String ("A synthesised stand-in") : fileOf (e)) + "\nat " + juce::String (juce::roundToInt (at)) + " ms, " + juce::String (12.0 * std::log2 (e.ratio), 1) + " st. Drag it to move this layer in time.";
            }
            return juce::String (kLane[lane].name) + ": " + kLane[lane].what + " Drop as many files as you like onto this row.";
        }

        // ---- files dropped from the desktop or the DAW ----
        bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
        void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); }
        void fileDragExit (const juce::StringArray&) override { over = false; repaint(); }
        void filesDropped (const juce::StringArray& f, int, int) override { over = false; m.choose (lane); m.drop (lane, f); repaint(); }

        void audition()
        {
            if (m.bank == nullptr) return;
            const int n = (int) m.bank->pool (lane, m.on (pStand)).size();
            if (n < 1) { m.say (juce::String (kLane[lane].name) + " is empty: drop some files on it first.", true); return; }
            m.proc.postEvent (Dsp::evAudition, (float) lane, (float) (next++ % n));
        }
    private:
        juce::RangedAudioParameter* par() { return m.proc.state->getParameter (params()[pOff + lane].id); }
        bool playable() const { return m.bank != nullptr && ! m.bank->pool (lane, m.on (pStand)).empty(); }
        juce::String fileOf (const Event& e) const { for (const auto& f : m.files[(size_t) lane]) if (f.sample.get() == e.s) return jstr (f.name); return {}; }
        int blockAt (juce::Point<float> p) const
        {
            if (p.x < kHead) return -1;
            int best = -1; float near = 1.0e9f;
            for (int k = 0; k < m.plan->n; ++k) if (m.plan->ev[k].lane == lane)
            {
                const auto& e = m.plan->ev[k]; const float a = secToX (m.plan->hitTime + e.begin) - 3.0f, b = juce::jmax (a + 9.0f, secToX (m.plan->hitTime + e.end) + 2.0f);
                if (p.x >= a && p.x <= b) { const float d = std::abs (p.x - secToX (m.plan->hitTime + e.t)); if (d < near) { near = d; best = k; } }
            }
            return best;
        }
        void block (juce::Graphics& g, const Event& e, juce::Colour tint, float y0, float h, bool hot)
        {
            const float a = secToX (m.plan->hitTime + e.begin), b = juce::jmax (a + 3.0f, secToX (m.plan->hitTime + e.end));
            const juce::Rectangle<float> r (a, y0 + 1.0f, b - a, h - 2.0f);
            g.setColour (tint.withAlpha (hot ? 0.34f : 0.17f)); grimoire::fillBox (g, r, 2.5f);
            if (e.stand)
            {
                juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (r.toNearestInt()); g.setColour (tint.withAlpha (0.28f));
                for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 6.0f) g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 1.0f);
            }
            // the file's own shape, where it will be heard
            const double sec = 1.0 / (e.s->rate * e.ratio), len = juce::jmax (1.0, e.s->end - e.s->start), loud = juce::jlimit (0.25, 1.0, std::sqrt (e.gain * e.s->peakAbs) * 1.15);
            juce::Path p; const float mid = r.getCentreY(); const int cols = juce::jmax (2, (int) (r.getWidth() / 1.5f)); std::vector<float> top ((size_t) cols);
            for (int c = 0; c < cols; ++c)
            {
                const double t = e.begin + (e.end - e.begin) * (c + 0.5) / cols, u = (e.at + (t - e.t) / sec - e.s->start) / len;
                const int q = juce::jlimit (0, 63, (int) (u * 64.0));
                const double f = juce::jmin (1.0, e.fadeIn > 0.0 ? (t - e.begin) / e.fadeIn : 1.0, (e.end - t) / juce::jmax (0.001, e.fadeOut));
                top[(size_t) c] = (float) (0.5 * r.getHeight() * loud * std::sqrt ((double) e.s->shape[(size_t) q]) * juce::jlimit (0.0, 1.0, f));
            }
            p.startNewSubPath (r.getX(), mid);
            for (int c = 0; c < cols; ++c) p.lineTo (r.getX() + (c + 0.5f) * r.getWidth() / cols, mid - juce::jmax (0.4f, top[(size_t) c]));
            p.lineTo (r.getRight(), mid);
            for (int c = cols; --c >= 0;) p.lineTo (r.getX() + (c + 0.5f) * r.getWidth() / cols, mid + juce::jmax (0.4f, top[(size_t) c]));
            p.closeSubPath(); g.setColour (tint.withAlpha (hot ? 1.0f : 0.85f)); g.fillPath (p);
        }
        void menu()
        {
            juce::PopupMenu p; p.addItem (1, "Put its timing back", std::abs (m.param (pOff + lane)) > 0.5f); p.addItem (2, "Listen to only this layer"); p.addItem (3, "Hear every layer again"); p.addSeparator(); p.addItem (4, "Empty this container", ! m.files[(size_t) lane].empty());
            p.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe = juce::Component::SafePointer<LaneRow> (this)] (int c)
            {
                if (safe == nullptr || c == 0) return; auto& mo = safe->m;
                if (c == 1) setParam (mo.proc, pOff + safe->lane, 0.0f);
                if (c == 2 || c == 3) for (int l = 0; l < kLanes; ++l) { const float want = c == 2 && l != safe->lane ? 1.0f : 0.0f; if (mo.param (pMute + l) != want) setParam (mo.proc, pMute + l, want); }
                if (c == 4) { mo.proc.clearLane (safe->lane); mo.refresh(); mo.say (juce::String (kLane[safe->lane].name) + " is empty now (Undo brings the files back).", false); }
            });
        }
        Model& m; int lane; Key listen, mute, lock; bool over = false, moving = false; int hovered = -1, next = 0; float start = 0;
    };

    //==========================================================================
    // the ruler, the rows and the line that runs along while it plays
    class Timeline : public juce::Component, private juce::Timer
    {
    public:
        explicit Timeline (Model& mo) : m (mo), head (*this)
        {
            for (int l = 0; l < kLanes; ++l) { rows.push_back (std::make_unique<LaneRow> (m, l)); addAndMakeVisible (*rows.back()); }
            addAndMakeVisible (head); head.setInterceptsMouseClicks (false, false); startTimerHz (30);
        }
        void resized() override { const float h = (getHeight() - 22 - 4) / (float) kLanes; for (int l = 0; l < kLanes; ++l) rows[(size_t) l]->setBounds (4, juce::roundToInt (22 + l * h), getWidth() - 8, juce::roundToInt (22 + (l + 1) * h) - juce::roundToInt (22 + l * h)); head.setBounds (getLocalBounds()); }
        void paint (juce::Graphics& g) override
        {
            skc::softPanel (g, getLocalBounds().toFloat(), 8.0f, false, false);
            // seconds or frames along the top, counted from the trigger
            const auto& r = *rows[0]; const bool frames = (int) m.param (pHitMode) == 1; const double fps = kFps[juce::jlimit (0, 8, (int) m.param (pFps))];
            const double unit = frames ? 1.0 / fps : 0.001, px = (getWidth() - 14.0 - LaneRow::kHead) / m.total * unit;
            double step = 1; for (double c : { 1.0, 2.0, 5.0, 10.0, 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0 }) { step = c; if (c * px >= 46.0) break; }
            g.setFont (skc::sans (10.0f));
            const float hx = 4.0f + r.secToX (m.plan->hitTime);
            for (double k = 0; k * unit <= m.total; k += step)
            {
                const float x = 4.0f + r.secToX (k * unit); g.setColour (skc::line); g.fillRect (x, 15.0f, 1.0f, 6.0f);
                if (std::abs (x - hx) < 34.0f || x > getWidth() - 20.0f) continue;
                g.setColour (skc::dim); g.drawText (juce::String ((int) k), (int) x - 22, 3, 44, 12, juce::Justification::centred, false);
            }
            g.setColour (skc::dim); g.drawText (frames ? "frames" : "ms", 4 + LaneRow::kHead - 56, 3, 44, 12, juce::Justification::centredRight, false);
            g.setColour (skc::brass); juce::Path p; p.addTriangle (hx - 4.5f, 15.0f, hx + 4.5f, 15.0f, hx, 21.0f); g.fillPath (p);
            g.setFont (skc::sans (10.5f, true)); g.drawText ("HIT", (int) hx - 20, 2, 40, 13, juce::Justification::centred, false);
            g.setFont (disp (13.0f)); g.setColour (skc::dim); g.drawText ("CONTAINERS", 16, 3, 100, 16, juce::Justification::centredLeft, false);
        }
        void sync() { for (auto& r : rows) r->sync(); }
    private:
        struct Head : public juce::Component
        {
            explicit Head (Timeline& t) : owner (t) {}
            void paint (juce::Graphics& g) override { if (x >= 0.0f) { g.setColour (skc::text.withAlpha (0.9f)); g.fillRect (x, 20.0f, 1.5f, (float) getHeight() - 24.0f); } }
            Timeline& owner; float x = -1.0f;
        };
        void timerCallback() override
        {
            m.haveView = m.proc.copyView (m.view);
            float x = -1.0f;
            if (m.haveView && m.view.busy && m.view.since >= 0.0 && m.view.since <= m.plan->length && m.view.action == (int) m.param (pAction)) x = 4.0f + rows[0]->secToX (m.view.since);
            if (x != head.x) { const float a = head.x; head.x = x; for (float q : { a, x }) if (q >= 0.0f) head.repaint ((int) q - 2, 0, 6, getHeight()); }
        }
        Model& m; std::vector<std::unique_ptr<LaneRow>> rows; Head head;
    };

    //==========================================================================
    // the chosen container: its files and how they are played
    class Inspector : public juce::Component, public juce::FileDragAndDropTarget, private juce::ListBoxModel
    {
    public:
        explicit Inspector (Model& mo) : m (mo), add ("Add files", "Chooses files for this container. You can also drag any number of them onto it."), clear ("Clear", "Empties this container (Undo brings the files back)."), more ("Sets", "Saves every container's list of files, loads one, or looks for files that have moved.")
        {
            list.setModel (this); list.setRowHeight (17); list.setMultipleSelectionEnabled (false); list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
            list.setTitle ("Files in the container"); list.getViewport()->setScrollBarThickness (6); list.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, skc::brass.withAlpha (0.45f));
            addAndMakeVisible (list); for (auto* k : { &add, &clear, &more }) addAndMakeVisible (*k);
            add.onClick = [this] { browse(); };
            clear.isDim = [this] { return m.files[(size_t) m.lane].empty(); };
            clear.onClick = [this] { if (m.files[(size_t) m.lane].empty()) return; m.proc.clearLane (m.lane); m.refresh(); m.say (juce::String (kLane[m.lane].name) + " is empty now (Undo brings the files back).", false); };
            more.onClick = [this] { menu(); };
            build();
        }
        void build()
        {
            rows.clear(); const int l = m.lane;
            const std::pair<int, const char*> p[5] = { { pLev + l, "Level" }, { pPitch + l, "Pitch" }, { pOff + l, "Timing" }, { pPitRnd + l, "Rand. pitch" }, { pVolRnd + l, "Rand. level" } };
            for (const auto& q : p) { rows.push_back (std::make_unique<Bar> (m.proc, q.first, q.second)); addAndMakeVisible (*rows.back()); }
            resized(); sk::motion::decorateSliders (*this); refresh();
        }
        void refresh() { list.updateContent(); list.repaint(); clear.sync(); repaint(); }
        void resized() override
        {
            const int w = getWidth(), rowH = 22; int y = getHeight() - 6 - rowH * (int) rows.size();
            for (size_t i = 0; i < rows.size(); ++i) rows[i]->setBounds (10, y + rowH * (int) i, w - 20, rowH - 1);
            y -= 27; add.setBounds (10, y, 82, 21); clear.setBounds (96, y, 50, 21); more.setBounds (150, y, w - 160, 21);
            list.setBounds (8, 24, w - 16, y - 24 - 4);
        }
        void paint (juce::Graphics& g) override
        {
            skc::softPanel (g, getLocalBounds().toFloat(), 8.0f, false, false);
            g.setColour (laneColour (m.lane)); g.setFont (disp (14.0f)); g.drawText (juce::String (kLane[m.lane].name).toUpperCase(), 12, 4, 140, 18, juce::Justification::centredLeft, false);
            const int n = (int) m.files[(size_t) m.lane].size();
            g.setColour (skc::dim); g.setFont (skc::sans (10.5f)); g.drawText (juce::String (n) + (n == 1 ? " file" : " files"), getWidth() - 72, 5, 60, 16, juce::Justification::centredRight, false);
            g.setColour (over ? skc::brass.withAlpha (0.25f) : well()); grimoire::fillBox (g, list.getBounds().toFloat(), 4.0f);
            if (n == 0)
            {
                g.setColour (skc::dim); g.setFont (skc::sans (11.0f));
                g.drawFittedText (what() + "\n\nDrag files here, many at once.", list.getBounds().reduced (8, 4), juce::Justification::centred, 6, 0.85f);
            }
        }
        bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
        void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); }
        void fileDragExit (const juce::StringArray&) override { over = false; repaint(); }
        void filesDropped (const juce::StringArray& f, int, int) override { over = false; m.drop (m.lane, f); repaint(); }
    private:
        juce::String what() const { const juce::String w = kLane[m.lane].what; return w.substring (0, 1).toUpperCase() + w.substring (1); }
        const std::vector<FileEntry>& files() const { return m.files[(size_t) m.lane]; }
        int getNumRows() override { return (int) files().size(); }
        juce::String getNameForRow (int r) override { return r >= 0 && r < getNumRows() ? jstr (files()[(size_t) r].name) : juce::String(); }
        juce::String getTooltipForRow (int r) override
        {
            if (r < 0 || r >= getNumRows()) return {};
            const auto& e = files()[(size_t) r];
            return jstr (e.path) + (e.note.empty() ? juce::String() : "\n" + jstr (e.note)) + "\nClick to listen; the cross takes it out.";
        }
        void paintListBoxItem (int r, juce::Graphics& g, int w, int h, bool sel) override
        {
            if (r < 0 || r >= getNumRows()) return;
            const auto& e = files()[(size_t) r]; const bool hot = list.isMouseOver (true) && list.getRowContainingPosition (list.getMouseXYRelative().x, list.getMouseXYRelative().y) == r;
            if (sel || hot) { g.setColour (skc::brass.withAlpha (hot ? 0.20f : 0.12f)); grimoire::fillBox (g, 1.0f, 0.5f, w - 2.0f, h - 1.0f, 3.0f); }
            const bool bad = e.status == Status::missing || e.status == Status::failed;
            g.setColour (bad ? juce::Colour (0xffe4765a) : e.status == Status::loading ? skc::dim : skc::text); g.setFont (skc::sans (11.0f));
            const juce::String tail = e.status == Status::loading ? "loading" : e.status == Status::missing ? "missing" : e.status == Status::failed ? "unreadable" : ! e.note.empty() ? "note" : "";
            const int tw = tail.isEmpty() ? 0 : 56;
            g.drawText (jstr (e.name), 6, 0, w - 24 - tw, h, juce::Justification::centredLeft, true);
            if (tw > 0) { g.setFont (skc::sans (10.0f)); g.setColour (bad ? juce::Colour (0xffe4765a) : skc::dim); g.drawText (tail, w - 18 - tw, 0, tw - 2, h, juce::Justification::centredRight, false); }
            g.setColour (skc::dim.withMultipliedAlpha (hot ? 1.0f : 0.6f)); const float c = w - 9.0f, y = h * 0.5f; g.drawLine (c - 3, y - 3, c + 3, y + 3, 1.3f); g.drawLine (c - 3, y + 3, c + 3, y - 3, 1.3f);
        }
        void take (int r) { if (r < 0 || r >= getNumRows()) return; const auto e = files()[(size_t) r]; m.proc.removeFile (m.lane, e.id); m.refresh(); m.say (jstr (e.name) + " taken out (Undo brings it back).", false); }
        void listBoxItemClicked (int r, const juce::MouseEvent& e) override
        {
            if (r < 0 || r >= getNumRows()) return;
            if (e.x > list.getVisibleRowWidth() - 18) { take (r); return; }
            play (r);
        }
        void play (int r)
        {
            const auto& e = files()[(size_t) r];
            if (e.sample == nullptr || m.bank == nullptr) { m.say (jstr (e.name) + ": " + (e.status == Status::loading ? juce::String ("still loading.") : jstr (e.note)), e.status != Status::loading); return; }
            const auto& b = m.bank->files[(size_t) m.lane];
            for (size_t i = 0; i < b.size(); ++i) if (b[i] == e.sample) { m.proc.postEvent (Dsp::evAudition, (float) m.lane, (float) i); return; }
        }
        void deleteKeyPressed (int r) override { take (r); }
        void returnKeyPressed (int r) override { if (r >= 0 && r < getNumRows()) play (r); }
        void browse()
        {
            chooser = std::make_unique<juce::FileChooser> ("Files for " + juce::String (kLane[m.lane].name), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems, [safe = juce::Component::SafePointer<Inspector> (this), l = m.lane] (const juce::FileChooser& fc)
            { if (safe == nullptr) return; juce::StringArray f; for (const auto& x : fc.getResults()) f.add (x.getFullPathName()); if (! f.isEmpty()) safe->m.drop (l, f); });
        }
        void menu()
        {
            int missing = 0, all = 0; for (const auto& l : m.files) for (const auto& e : l) { ++all; missing += e.status == Status::missing ? 1 : 0; }
            juce::PopupMenu p; p.addItem (1, "Save the containers as a set...", all > 0); p.addItem (2, "Load a set..."); p.addSeparator(); p.addItem (3, missing > 0 ? "Find " + juce::String (missing) + " missing files in a folder..." : juce::String ("No files are missing"), missing > 0);
            p.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&more), [safe = juce::Component::SafePointer<Inspector> (this)] (int r)
            {
                if (safe == nullptr || r == 0) return;
                using B = juce::FileBrowserComponent;
                safe->chooser = std::make_unique<juce::FileChooser> (r == 1 ? "Save the containers" : r == 2 ? "Load a set" : "Where are the files now?", juce::File(), r == 3 ? "" : "*.colosseum");
                const int flags = r == 1 ? B::saveMode | B::canSelectFiles | B::warnAboutOverwriting : r == 2 ? B::openMode | B::canSelectFiles : B::openMode | B::canSelectDirectories;
                safe->chooser->launchAsync (flags, [safe, r] (const juce::FileChooser& fc)
                {
                    const auto f = fc.getResult(); if (safe == nullptr || f == juce::File()) return; auto& mo = safe->m;
                    if (r == 1) { const auto to = f.withFileExtension ("colosseum"); mo.say (mo.proc.saveSet (to) ? "Saved " + to.getFileName() + " (the list of files, not the sounds)." : "Could not write " + to.getFileName() + ".", false); }
                    if (r == 2) { const bool ok = mo.proc.loadSet (f); mo.say (ok ? "Loaded " + f.getFileName() + " (Undo brings the old containers back)." : f.getFileName() + " is not a Colosseum set.", ! ok); mo.refresh(); }
                    if (r == 3) { mo.proc.findMissing (f); mo.say ("Searching " + f.getFileName() + "...", false); }
                });
            });
        }
        Model& m; juce::ListBox list; Key add, clear, more; std::vector<std::unique_ptr<Bar>> rows; std::unique_ptr<juce::FileChooser> chooser; bool over = false;
    };

    //==========================================================================
    class ActionPage : public juce::Component
    {
    public:
        explicit ActionPage (Model& mo) : m (mo), timeline (mo), inspector (mo), mode (mo.proc, pHitMode, 3), fps (mo.proc, pFps, 9), frame (mo.proc, pHitFrame, "Hit Frame"), time (mo.proc, pHitTime, "Hit Time")
        {
            static const char* const fam[3] = { "MELEE", "MOVEMENT", "SPELLS" };
            for (int f = 0; f < 3; ++f)
            {
                auto k = std::make_unique<Key> (fam[f], "Shows this family's actions and goes to the one you used last.", 13.0f);
                k->isOn = [this, f] { return (int) familyOf (action()) == f; }; k->onClick = [this, f] { if ((int) familyOf (action()) != f) setParam (m.proc, pAction, (float) last[f]); };
                addAndMakeVisible (*k); families.push_back (std::move (k));
            }
            for (int a = 0; a < kActions; ++a)
            {
                auto k = std::make_unique<Key> (kActionNames[a], ColosseumTraits::help (pAction), 13.0f);
                k->isOn = [this, a] { return action() == a; }; k->onClick = [this, a] { setParam (m.proc, pAction, (float) a); }; addChildComponent (*k); actions.push_back (std::move (k));
            }
            for (int c = 0; c < kCharacters; ++c) { auto k = std::make_unique<Key> (kCharacterNames[c], ColosseumTraits::help (pChar), 13.0f); k->isOn = [this, c] { return (int) m.param (pChar) == c; }; k->onClick = [this, c] { setParam (m.proc, pChar, (float) c); }; addAndMakeVisible (*k); who.push_back (std::move (k)); }
            for (int w = 0; w < kWeapons; ++w) { auto k = std::make_unique<Key> (kWeaponNames[w], ColosseumTraits::help (pWeapon), 13.0f); k->isOn = [this, w] { return (int) m.param (pWeapon) == w; }; k->isDim = [this] { return familyOf (action()) != fMelee; }; k->onClick = [this, w] { setParam (m.proc, pWeapon, (float) w); }; addAndMakeVisible (*k); with.push_back (std::move (k)); }
            addAndMakeVisible (timeline); addAndMakeVisible (inspector);
            for (const auto& q : { std::pair<int, const char*> { pWeight, "Weight" }, { pSpeed, "Speed" }, { pAggro, "Aggression" }, { pDist, "Distance" }, { pArmour, "Armour" } }) { knobs.push_back (std::make_unique<sk::ui::Knob> (m.proc, q.first, q.second)); addAndMakeVisible (*knobs.back()); nameSlider (*knobs.back(), q.second); }
            addAndMakeVisible (mode); addChildComponent (fps); addChildComponent (frame); addChildComponent (time); nameSlider (frame, "Hit Frame"); nameSlider (time, "Hit Time");
            sync();
        }
        void resized() override
        {
            int x = 0; for (auto& f : families) { f->setBounds (x, 0, 82, 27); x += 86; }
            for (int f = 0; f < 3; ++f)
            {
                int n = 0; for (int a = 0; a < kActions; ++a) n += (int) familyOf (a) == f ? 1 : 0;
                const int x0 = 270, w = (getWidth() - x0 + 4) / n; int i = 0;
                for (int a = 0; a < kActions; ++a) if ((int) familyOf (a) == f) actions[(size_t) a]->setBounds (x0 + w * i++, 0, w - 4, 27);
            }
            for (size_t i = 0; i < who.size(); ++i) who[i]->setBounds (46 + (int) i * 72, 33, 68, 24);
            for (size_t i = 0; i < with.size(); ++i) with[i]->setBounds (430 + (int) i * 86, 33, 82, 24);
            timeline.setBounds (0, 64, 640, 262); inspector.setBounds (648, 64, 212, 262);
            for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (8 + (int) i * 92, 334, 88, 94);
            mode.setBounds (570, 340, 278, 22); frame.setBounds (490, 366, 358, 21); time.setBounds (490, 366, 358, 21); fps.setBounds (490, 389, 358, 19);
        }
        void paint (juce::Graphics& g) override
        {
            g.setFont (disp (13.0f)); g.setColour (skc::dim); g.drawText ("WHO", 2, 33, 42, 24, juce::Justification::centredLeft, false); g.drawText ("WITH", 380, 33, 44, 24, juce::Justification::centredRight, false);
            skc::softPanel (g, { 0.0f, 332.0f, 472.0f, 98.0f }, 8.0f, false, false); skc::softPanel (g, { 480.0f, 332.0f, 380.0f, 98.0f }, 8.0f, false, false);
            g.setColour (skc::brass); g.setFont (disp (14.0f)); g.drawText ("THE HIT", 492, 341, 76, 20, juce::Justification::centredLeft, false);
            const auto& p = *m.plan; const int md = (int) m.param (pHitMode); const double f = kFps[juce::jlimit (0, 8, (int) m.param (pFps))];
            juce::String t = "It lands " + (md == 1 ? juce::String (p.hitTime * 1000.0, 1) : juce::String (juce::roundToInt (p.hitTime * 1000.0))) + " ms after the trigger";
            if (md == 1) t << ", on frame " << (int) m.param (pHitFrame) << "."; else t << " (frame " << juce::String (p.hitTime * f, 1) << " at " << kFpsNames[juce::jlimit (0, 8, (int) m.param (pFps))] << " fps).";
            juce::String s;
            if (md == 0) s = "The wind-up takes the time it needs. Choose Frame or Time to pin the hit.";
            else if (p.squeeze < 0.995) s = "The wind-up wants " + juce::String (juce::roundToInt (p.windUp * 1000.0)) + " ms: it is squeezed to " + juce::String (juce::roundToInt (p.squeeze * 100.0)) + " %.";
            g.setFont (skc::sans (11.0f)); g.setColour (skc::text);
            if (md == 0) { g.drawText (t, 492, 370, 356, 16, juce::Justification::centredLeft, true); g.setColour (skc::dim); g.drawFittedText (s, 492, 388, 356, 34, juce::Justification::topLeft, 2, 0.9f); }
            else { g.setColour (p.squeeze < 0.995 ? skc::brass : skc::dim); g.drawFittedText (s.isNotEmpty() ? s : t, 492, 410, 356, 15, juce::Justification::centredLeft, 1, 0.85f); }
        }
        void sync()
        {
            const int a = action(), f = (int) familyOf (a); last[f] = a;
            for (int k = 0; k < kActions; ++k) { actions[(size_t) k]->setVisible ((int) familyOf (k) == f); actions[(size_t) k]->sync(); }
            for (auto* v : { &families, &who, &with }) for (auto& k : *v) { k->sync(); k->repaint(); }
            const int md = (int) m.param (pHitMode); frame.setVisible (md == 1); fps.setVisible (md == 1); time.setVisible (md == 2);
            timeline.sync(); repaint();
        }
        Inspector& files() { return inspector; }
    private:
        int action() const { return juce::jlimit (0, (int) kActions - 1, (int) m.param (pAction)); }
        Model& m; Timeline timeline; Inspector inspector; sk::ui::ChoiceGrid mode, fps; sk::ui::Row frame, time;
        std::vector<std::unique_ptr<Key>> families, actions, who, with; std::vector<std::unique_ptr<sk::ui::Knob>> knobs; int last[3] = { aLight, aRun, aQuick };
    };

    //==========================================================================
    class FinishPage : public juce::Component
    {
    public:
        FinishPage (Model& mo, std::function<void()> go) : m (mo), start (std::move (go)), layers ("One file for each layer too", "Also writes every layer alone. They have the length of the mix and add up to it exactly."), mono ("Mono files", "Mono files for sounds the game places in 3D. Off: stereo."), run ("EXPORT", "Writes the files. They stay in the export folder until you delete them.") , show ("Show the folder", "Opens the folder the files are written to.")
        {
            auto row = [this] (int p, const char* n, int x, int y, int w) { rows.push_back (std::make_unique<sk::ui::Row> (m.proc, p, n)); rows.back()->setBounds (x, y, w, 24); addAndMakeVisible (*rows.back()); nameSlider (*rows.back(), n); };
            const std::pair<int, const char*> mix[] = { { pMake, "Make Room" }, { pSub, "Sub" }, { pRoom, "Room" }, { pWidth, "Width" }, { pLevel, "Output" }, { pCeil, "Ceiling" }, { m.proc.lfeParam(), "LFE Send" } };
            int y = 40; for (const auto& q : mix) { row (q.first, q.second, 14, y, 246); y += 32; }
            row (pGap, "Gap (0 = Auto)", 300, 40, 260); row (pCount, "Hits, steps (0 = Auto)", 300, 72, 260);
            const std::pair<int, const char*> sw[] = { { pVary, "New take every play" }, { pMatch, "Match file levels" }, { pCut, "A new note cuts the last" }, { pKeys, "MIDI keys pick the action" }, { pStand, "Stand-ins for empty containers" }, { m.proc.lockParam(), "Lock Randomness (same each render)" } };
            y = 116; for (const auto& q : sw) { toggles.push_back (std::make_unique<sk::ui::ToggleRow> (m.proc, q.first, q.second)); toggles.back()->setBounds (300, y, 260, 24); addAndMakeVisible (*toggles.back()); y += 32; }
            count.setSliderStyle (juce::Slider::LinearHorizontal); count.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0); count.setRange (1, 64, 1); count.setTitle ("Variations"); count.setTooltip ("How many different takes to write. The first is the one on the timeline.");
            count.setValue (number(), juce::dontSendNotification); count.onValueChange = [this] { m.proc.state->state.setProperty ("exCount", (int) count.getValue(), nullptr); repaint(); }; addAndMakeVisible (count);
            layers.isOn = [this] { return (bool) m.proc.state->state.getProperty ("exLayers", false); }; layers.onClick = [this] { m.proc.state->state.setProperty ("exLayers", ! layers.isLit(), nullptr); layers.sync(); repaint(); };
            mono.isOn = [this] { return (bool) m.proc.state->state.getProperty ("exMono", false); }; mono.onClick = [this] { m.proc.state->state.setProperty ("exMono", ! mono.isLit(), nullptr); mono.sync(); repaint(); };
            run.onClick = [this] { start(); }; show.onClick = [] { auto f = sk::render::renderFolder ("Colosseum"); f.createDirectory(); f.revealToUser(); };
            for (auto* k : { &layers, &mono, &run, &show }) addAndMakeVisible (*k);
            sk::motion::decorateSliders (*this);
        }
        int number() const { return juce::jlimit (1, 64, (int) m.proc.state->state.getProperty ("exCount", 10)); }
        void resized() override { count.setBounds (600, 62, 246, 18); layers.setBounds (600, 92, 246, 24); mono.setBounds (600, 122, 246, 24); run.setBounds (600, 362, 120, 30); show.setBounds (726, 362, 120, 30); }
        void sync() { layers.sync(); mono.sync(); rows[6]->setDimmed (m.proc.getOutputMode() < 2, "5.1 / 7.1 only"); if ((int) count.getValue() != number()) count.setValue (number(), juce::dontSendNotification); repaint(); }
        void paint (juce::Graphics& g) override
        {
            const std::pair<const char*, juce::Rectangle<float>> cards[3] = { { "THE MIX", { 0, 0, 276, 432 } }, { "THE PERFORMANCE", { 286, 0, 290, 432 } }, { "THE EXPORT", { 586, 0, 274, 432 } } };
            for (const auto& c : cards) { skc::softPanel (g, c.second, 8.0f, false, false); g.setColour (skc::brass); g.setFont (disp (15.0f)); g.drawText (c.first, c.second.withTrimmedLeft (14).withHeight (34).toNearestInt(), juce::Justification::centredLeft, false); }
            auto note = [&g] (const juce::String& t, int x, int y, int w, int h) { g.setColour (skc::dim); g.setFont (skc::sans (11.0f)); g.drawFittedText (t, x, y, w, h, juce::Justification::topLeft, 8, 0.9f); };
            note ("Make Room dips the voice, the whoosh and the Foley for a moment under each hit and leaves the lows to the impact.\n\nThe Sub is the only sound Colosseum adds to yours; at 0 it adds nothing.", 14, 274, 248, 130);
            note ("The Gap is the time between hits or steps, the flight of a projectile, or how long a channel holds.\n\nWith MIDI keys on, notes 36 (C1) to 52 play the seventeen actions in order.", 300, 318, 262, 100);
            const int n = number(); g.setColour (skc::text); g.setFont (skc::sans (12.0f)); g.drawText ("Variations", 600, 40, 120, 20, juce::Justification::centredLeft, false); g.setColour (skc::brass); g.drawText (juce::String (n), 746, 40, 100, 20, juce::Justification::centredRight, false);
            float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = m.param (i);
            juce::String s; const juce::String base (render::baseName (v));
            s << "Names\n" << base << "_01.wav" << (n > 1 ? " to _" + juce::String (n).paddedLeft ('0', 2) : juce::String()) << "\n"; if (layers.isLit()) s << base << "_01_Impact.wav ...\n";
            const double sr = m.proc.engineSampleRate() > 1000.0 ? m.proc.engineSampleRate() : 48000.0;
            s << "\n24-bit WAV at " << juce::String (sr / 1000.0, 1) << " kHz. The hit is " << juce::String (m.plan->hitTime * 1000.0, 1) << " ms into every file.\n\n";
            if (m.bank != nullptr && m.plan->n > 0)
            {
                const auto f = render::freshVariations (v, *m.bank, *m.plan);
                if (f.lane >= 0) s << (f.variations >= n ? "No file is used twice." : "A file comes back after " + juce::String (f.variations) + (f.variations == 1 ? " variation: " : " variations: ") + kLane[f.lane].name + " has the fewest (this action plays " + juce::String (m.plan->asked[f.lane]) + " of it each time). Pitch and level still differ.");
                s << "\nLocked layers stay the same in every one.";
            }
            else s << "Nothing to export yet: the containers this action uses are empty.";
            note (s, 600, 158, 248, 196);
            note ("Then drag the files out from the button at the foot of the window.", 600, 398, 248, 28);
        }
    private:
        Model& m; std::function<void()> start; std::vector<std::unique_ptr<sk::ui::Row>> rows; std::vector<std::unique_ptr<sk::ui::ToggleRow>> toggles; juce::Slider count; Key layers, mono, run, show;
    };

    //==========================================================================
    class Chip : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Chip (std::shared_ptr<Out> o, std::function<bool()> b) : out (std::move (o)), busy (std::move (b)) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); setTitle ("Drag out the exported files"); setTooltip ("Drag this into your DAW or a folder: every file of the last export goes at once. Right-click to save copies or open the folder."); }
        juce::StringArray files() const { const std::lock_guard<std::mutex> g (out->m); return out->files; }
        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced (0.5f); const int n = files().size(); const bool b = busy();
            g.setColour (n > 0 && isMouseOver() ? skc::panel.interpolatedWith (skc::brass, 0.2f) : skc::panel.darker (0.15f)); grimoire::fillBox (g, r, 5.0f);
            if (b) { g.setColour (skc::brass.withAlpha (0.35f)); grimoire::fillBox (g, r.withWidth (r.getWidth() * (float) juce::jlimit (0.03, 1.0, out->progress.load())), 5.0f); }
            g.setColour (n > 0 ? skc::brass : skc::line); grimoire::drawBox (g, r, 5.0f, 1.0f);
            g.setColour (n > 0 || b ? skc::text : skc::dim); g.setFont (skc::sans (11.0f, n > 0)); g.drawFittedText (b ? "Exporting " + juce::String (juce::roundToInt (out->progress.load() * 100.0)) + " %" : n > 0 ? "Drag out " + juce::String (n) + (n == 1 ? " file" : " files") : juce::String ("Nothing exported"), getLocalBounds().reduced (6, 0), juce::Justification::centred, 1, 0.8f);
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) menu(); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5) return;
            juce::StringArray l; for (const auto& f : files()) if (juce::File (f).existsAsFile()) l.add (f);
            if (l.isEmpty()) return;
            dragging = true; juce::DragAndDropContainer::performExternalDragDropOfFiles (l, false, this, [safe = juce::Component::SafePointer<Chip> (this)] { if (safe != nullptr) safe->dragging = false; });
        }
    private:
        void menu()
        {
            const auto l = files(); juce::PopupMenu p; p.addItem (1, "Save copies in a folder...", ! l.isEmpty()); p.addItem (2, "Show the files", ! l.isEmpty());
            p.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<Chip> (this), l] (int r)
            {
                if (safe == nullptr || r == 0) return;
                if (r == 2) { juce::File (l[0]).revealToUser(); return; }
                safe->chooser = std::make_unique<juce::FileChooser> ("Where should the copies go?");
                // (a file that is already there is never written over: the copy gets a number)
                safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [l] (const juce::FileChooser& fc) { const auto d = fc.getResult(); if (d.isDirectory()) for (const auto& f : l) { const juce::File s (f); s.copyFileTo (d.getNonexistentChildFile (s.getFileNameWithoutExtension(), ".wav", false)); } });
            });
        }
        std::shared_ptr<Out> out; std::function<bool()> busy; std::unique_ptr<juce::FileChooser> chooser; bool dragging = false;
    };

    class Foot : public juce::Component
    {
    public:
        Foot (Model& mo, std::shared_ptr<Out> o, std::function<void()> exp, std::function<bool()> busy)
            : m (mo), play ("PLAY", "Plays the action (so does any MIDI note, or the space bar). With \"New take every play\" on, each play is a new take.", 16.0f), reroll ("REROLL", "A new take for every layer that is not locked, and plays it. Undo brings the last take back.", 14.0f), again ("AGAIN", "Plays the take on the timeline once more, unchanged.", 13.0f), stop ("STOP", "Stops everything with a short fade.", 13.0f), save ("EXPORT", "Writes the variations chosen on the second page as WAV files.", 14.0f), chip (std::move (o), std::move (busy))
        {
            play.isOn = [] { return true; };
            play.onClick = [this] { if (ready()) m.proc.postEvent (Dsp::evPlay, 1.0f); }; play.setTriggeredOnMouseDown (true);
            reroll.onClick = [this] { if (ready()) m.proc.rerollTakes(); }; again.onClick = [this] { if (ready()) m.proc.postEvent (Dsp::evAgain); }; stop.onClick = [this] { m.proc.postEvent (Dsp::evStop); }; save.onClick = std::move (exp);
            seed.setJustificationType (juce::Justification::centred); seed.setEditable (true); seed.setTitle ("Seed"); seed.setFont (skc::sans (12.0f));
            seed.setTooltip ("The seed: the same seed, files and settings always give the same takes. Click to type one."); seed.onTextChange = [this] { m.proc.typeSeed (seed.getText().retainCharacters ("0123456789").getLargeIntValue() > 0x3fffffff ? 0x3fffffff : seed.getText().retainCharacters ("0123456789").getIntValue()); };
            for (juce::Component* c : std::initializer_list<juce::Component*> { &play, &reroll, &again, &stop, &seed, &save, &chip }) addAndMakeVisible (c);
        }
        void resized() override { play.setBounds (0, 4, 84, 32); reroll.setBounds (89, 4, 74, 32); again.setBounds (168, 4, 58, 32); stop.setBounds (231, 4, 50, 32); seed.setBounds (288, 17, 78, 19); save.setBounds (560, 4, 74, 32); chip.setBounds (640, 4, 118, 32); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::dim); g.setFont (skc::sans (10.0f)); g.drawText ("SEED", 288, 4, 78, 12, juce::Justification::centred, false);
            g.setColour (skc::line); grimoire::drawBox (g, seed.getBounds().toFloat().reduced (0.5f), 3.0f, 1.0f);
            g.setColour (bad ? juce::Colour (0xfff08a6a) : skc::text); g.setFont (skc::sans (11.0f)); g.drawFittedText (message.isNotEmpty() ? message : idle(), 374, 2, 180, 36, juce::Justification::centredLeft, 3, 0.85f);
        }
        void say (const juce::String& t, bool wrong) { message = t; bad = wrong; left = 80; repaint(); }
        void sync()
        {
            if (left > 0 && --left == 0) { message = {}; bad = false; repaint(); }
            seed.setColour (juce::Label::textColourId, skc::text); seed.setColour (juce::Label::textWhenEditingColourId, skc::text);
            const auto t = juce::String (m.proc.shownSeed()); if (! seed.isBeingEdited() && seed.getText() != t) seed.setText (t, juce::dontSendNotification);
            const auto i = idle(); if (i != lastIdle) { lastIdle = i; repaint(); } if (chipBusy) chip.repaint();
        }
        bool chipBusy = false; void chipChanged() { chip.repaint(); }
    private:
        bool ready()
        {
            if (m.plan->n > 0) return true;
            int all = 0; for (const auto& l : m.files) all += (int) l.size();
            say (all == 0 ? "Every container is empty. Drop sounds onto the rows, or turn on Stand-ins (second page)." : "The containers this action uses are empty or muted.", true); return false;
        }
        juce::String idle() const
        {
            int loading = 0, missing = 0, failed = 0, all = 0; for (const auto& l : m.files) for (const auto& e : l) { ++all; loading += e.status == Status::loading; missing += e.status == Status::missing; failed += e.status == Status::failed; }
            if (loading > 0) return "Loading " + juce::String (loading) + (loading == 1 ? " file..." : " files...");
            if (missing > 0) return juce::String (missing) + (missing == 1 ? " file is missing" : " files are missing") + ": Sets, then Find, looks for them in a folder.";
            if (failed > 0) return juce::String (failed) + (failed == 1 ? " file" : " files") + " could not be read (marked in the list).";
            if (all == 0) return m.on (pStand) ? "These are stand-ins. Drop your own sounds onto the rows." : "Drop your sounds onto the rows. One or two filled rows are enough to start.";
            return juce::String (m.plan->n) + (m.plan->n == 1 ? " sound, " : " sounds, ") + juce::String (m.plan->length, 2) + " s";
        }
        Model& m; Key play, reroll, again, stop; juce::Label seed; Key save; Chip chip; juce::String message, lastIdle; bool bad = false; int left = 0;
    };
}

//==============================================================================
void Model::drop (int l, const juce::StringArray& f)
{
    const auto d = proc.addFiles (l, f); juce::StringArray t;
    t.add (d.added > 0 ? juce::String (d.added) + (d.added == 1 ? " file" : " files") + " added to " + kLane[l].name : "Nothing added to " + juce::String (kLane[l].name));
    if (d.duplicates > 0) t.add (juce::String (d.duplicates) + " already in it");
    if (d.notAudio > 0) t.add (d.notAudio == 1 ? d.firstBad + " is not a sound file" : juce::String (d.notAudio) + " are not sound files (" + d.firstBad + ")");
    if (d.overLimit > 0) t.add (juce::String (d.overLimit) + " left out: a container holds " + juce::String (kMaxFiles));
    if (d.folders > 0 && d.added == 0 && d.duplicates == 0 && d.notAudio == 0) t.add ("no sound files directly in that folder");
    say (t.joinIntoString (", ") + ".", d.notAudio + d.overLimit > 0 || (d.added == 0 && d.duplicates == 0));
    refresh();
}

//==============================================================================
juce::AudioProcessorEditor* ColosseumTraits::createEditor (sk::SkProcessorBase& p)
{
    colosseumPalette();
    skc::useSoftSkin();
    skc::softBackTint = true;
    skc::softBackColour = juce::Colour (0xff3a2c12);
    return sk::ui::makeEditor<ColosseumEditor> (static_cast<ColosseumProcessor&> (p));
}

static sk::ui::EditorSpec colosseumSpec()
{
    sk::ui::EditorSpec s { "Colos", "seum", "one action, every sound on its moment", "COLOSSEUM", "ACTION MAKER", { "THE ACTION", "FINISH AND EXPORT" }, sk::ui::Emblem::swords, 2, "BOOK I", 1 };
    s.widePage = true; s.minScale = 0.85f; return s;
}

ColosseumEditor::ColosseumEditor (ColosseumProcessor& p) : Editor (p, colosseumSpec()), typed (p), model (p)
{
    model.files = p.library().snapshot(); model.bank = p.library().current();
    for (int l = 0; l < kLanes; ++l) if (! model.files[(size_t) l].empty()) { model.lane = l; break; }
    auto a = std::make_unique<ActionPage> (model); auto b = std::make_unique<FinishPage> (model, [this] { startExport(); });
    auto f = std::make_unique<Foot> (model, out, [this] { startExport(); }, [this] { return renderer.busy(); });
    auto* A = a.get(); auto* F = f.get();
    model.say = [F] (const juce::String& t, bool bad) { F->say (t, bad); };
    model.choose = [this, A] (int l) { if (l != model.lane) { model.lane = l; A->files().build(); A->repaint(); } };
    model.refresh = [this] { update (true); };
    host.addAndMakeVisible (*a); host.addChildComponent (*b); strip.addAndMakeVisible (*f);
    a->setBounds (0, 0, 860, 432); b->setBounds (0, 0, 860, 432); f->setBounds (0, 0, 760, 40);
    pageA = std::move (a); pageB = std::move (b); foot = std::move (f);
    setHost (host); setStrip (strip);
    onTab = [this] (int i) { pageA->setVisible (i == 0); pageB->setVisible (i == 1); };
    enableLightMode();
    update (true);
    finish();
    for (auto* k : getChildren())
        if (auto* ab = dynamic_cast<sk::ui::ArrowButton*> (k))
        {
            if (ab->getName() == "Undo") { undoBtn = ab; ab->onClick = [this] { undoStep (true); }; ab->setTooltip ("Undo (Ctrl/Cmd + Z): the last change to the controls, the containers or the take."); }
            if (ab->getName() == "Redo") { redoBtn = ab; ab->onClick = [this] { undoStep (false); }; ab->setTooltip ("Redo (Ctrl/Cmd + Shift + Z)."); }
        }
}

ColosseumEditor::~ColosseumEditor() { renderer.stop(); typed.flushGestures(); }

void ColosseumEditor::undoStep (bool back) { typed.step (back); update (true); }

bool ColosseumEditor::keyPressed (const juce::KeyPress& k)
{
    const auto m = k.getModifiers(); const int c = k.getKeyCode();
    if (m.isCommandDown() && (c == 'Z' || c == 'z')) { undoStep (! m.isShiftDown()); return true; }
    if (m.isCommandDown() && (c == 'Y' || c == 'y')) { undoStep (false); return true; }
    if (c == juce::KeyPress::spaceKey && ! m.isAnyModifierKeyDown() && model.plan->n > 0) { typed.postEvent (Dsp::evPlay, 1.0f); return true; }
    return false;
}

void ColosseumEditor::tick()
{
    // this window has its own Undo (ColosseumProcessor::step): the kit's, which would also collect automation, is kept empty
    typed.undoStack.clear(); typed.redoStack.clear();
    if (! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) typed.flushGestures();
    if (undoBtn != nullptr) undoBtn->setEnabled (typed.canUndo());
    if (redoBtn != nullptr) redoBtn->setEnabled (typed.canRedo());
    if (const auto s = typed.loaderMessage(); s.isNotEmpty()) model.say (s, false);
    if (const int n = out->finished.load(); n != seenDone)
    {
        seenDone = n; juce::String e; int c = 0; { const std::lock_guard<std::mutex> g (out->m); e = out->error; c = out->files.size(); }
        model.say (e.isNotEmpty() ? e : juce::String (c) + (c == 1 ? " file is" : " files are") + " ready: drag them out from the button on the right.", e.isNotEmpty());
        static_cast<Foot&> (*foot).chipChanged();
    }
    static_cast<Foot&> (*foot).chipBusy = renderer.busy();
    update (false);
    static_cast<Foot&> (*foot).sync();
}

// the containers, the settings or the take changed: build the plan again and draw it
void ColosseumEditor::update (bool force)
{
    auto& lib = typed.library(); const unsigned rev = lib.revision(); const auto bank = lib.current();
    double sum = 0.0; for (int i = 0; i < kNumParams; ++i) sum += typed.getParam (i) * (1.0 + 0.618 * i);
    const auto takes = typed.takes(); bool same = true; for (int l = 0; l < kLanes; ++l) same = same && takes.seed[l] == seenTakes.seed[l] && takes.take[l] == seenTakes.take[l];
    const std::uint32_t serial = bank != nullptr ? bank->serial : 0;
    if (! force && rev == seenRev && serial == seenBank && sum == seenSum && same) return;
    const bool filesChanged = force || rev != seenRev;
    seenRev = rev; seenBank = serial; seenSum = sum; seenTakes = takes;
    if (filesChanged) model.files = lib.snapshot();
    model.bank = bank;
    float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = typed.getParam (i);
    static const Bank none; buildPlan (v, bank != nullptr ? *bank : none, takes, *model.plan);
    if (! model.dragging)
    {
        // a round length that holds the whole action, so a new take does not rescale the picture every time
        const double want = juce::jmax (0.6, model.plan->hitTime + 0.35, model.plan->length * 1.02);
        if (want > model.total || want < model.total * 0.72) { const double q = want < 2.0 ? 0.25 : want < 6.0 ? 0.5 : 1.0; model.total = std::ceil (want / q) * q; }
    }
    auto& A = static_cast<ActionPage&> (*pageA); A.sync(); if (filesChanged) A.files().refresh();
    static_cast<FinishPage&> (*pageB).sync();
}

void ColosseumEditor::startExport()
{
    if (renderer.busy()) { model.say ("An export is still running.", false); return; }
    if (const int n = typed.library().numLoading(); n > 0) { model.say ("Wait a moment: " + juce::String (n) + " files are still loading.", true); return; }
    if (model.plan->n == 0) { model.say ("Nothing to export: the containers this action uses are empty or muted.", true); return; }
    auto job = std::make_shared<render::Job>();
    for (int i = 0; i < kNumParams; ++i) job->v[i] = typed.getParam (i);
    job->bank = typed.library().current(); job->takes = typed.takes();
    auto& st = typed.state->state;
    job->count = juce::jlimit (1, 64, (int) st.getProperty ("exCount", 10)); job->layers = (bool) st.getProperty ("exLayers", false); job->mono = (bool) st.getProperty ("exMono", false);
    job->rate = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
    out->progress = 0.0;
    // every export has a folder of its own; nothing is ever written over or deleted
    const auto dir = sk::render::renderFolder ("Colosseum").getNonexistentChildFile (juce::String (render::baseName (job->v)) + juce::Time::getCurrentTime().formatted (" %Y-%m-%d %H.%M.%S"), "", true);
    renderer.request ([job, dir, o = out] (juce::File& f, const std::atomic<bool>& cancel)
    {
        juce::StringArray made; juce::String error;
        if (! dir.createDirectory()) error = "Could not make the export folder " + dir.getFullPathName() + ".";
        const bool ok = error.isEmpty() && render::run (*job, [&] (const render::File& x)
        {
            const auto to = dir.getChildFile (juce::String (x.name) + ".wav"); const auto b = render::wavBytes (x, job->rate);
            if (! to.replaceWithData (b.data(), b.size())) { error = "Could not write " + to.getFileName() + " (is the disk full?)."; return false; }
            made.add (to.getFullPathName()); return true;
        }, &cancel, [o] (double p) { o->progress = p; });
        if (cancel.load()) return false;
        { const std::lock_guard<std::mutex> g (o->m); if (ok) o->files = made; o->error = error; }
        ++o->finished; f = dir; return ok;
    });
    model.say ("Exporting " + juce::String (job->count) + (job->count == 1 ? " variation..." : " variations..."), false);
}
