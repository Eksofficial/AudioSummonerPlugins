#include "ConclaveLook.h"
#include "ConclaveFonts.h"
#include "GrimoireFonts.h"

namespace cnc::ui
{
    //========================================================================== tokens
    static const Theme* now = &kDark;
    const Theme& T() { return *now; }
    void setLight (bool l) { now = l ? &kLight : &kDark; }
    static int famOf (int s) { return s >= mGest1 ? (int) famMacro : familyOf (s); }        // the gesture has no colour of its own in the tokens yet
    Col srcCol (int s, bool page)
    {
        const Theme& t = page ? T() : kDark; if (s >= mLayer1 && s < mMacro1) return col (t.slot[s - mLayer1]); return col (t.fam[famOf (s)]);
    }
    Str srcName (int s)
    {
        static const char* const pl[] = { "None", "Velocity", "Key", "Pressure", "Slide", "Mod wheel" };
        if (s <= mWheel) return pl[juce::jmax (0, s)];
        if (s < mLfo1) return "Env " + Str (s - mEnv1 + 1);
        if (s < mRnd1) return "LFO " + Str (s - mLfo1 + 1);
        if (s < mSeq1) return "Random " + Str (s - mRnd1 + 1);
        if (s < mLayer1) return "Steps " + Str (s - mSeq1 + 1);
        if (s < mMacro1) return "Layer " + Str (s - mLayer1 + 1);
        if (s < mGest1) return "Macro " + Str (s - mMacro1 + 1);
        return "Gesture " + Str (s - mGest1 + 1);
    }
    Str srcShort (int s)
    {
        static const char* const pl[] = { "", "VEL", "KEY", "AT", "SLD", "MW" };
        if (s <= mWheel) return pl[juce::jmax (0, s)];
        if (s < mLfo1) return "ENV " + Str (s - mEnv1 + 1);
        if (s < mRnd1) return "LFO " + Str (s - mLfo1 + 1);
        if (s < mSeq1) return "RND " + Str (s - mRnd1 + 1);
        if (s < mLayer1) return "SEQ " + Str (s - mSeq1 + 1);
        if (s < mMacro1) return "L" + Str (s - mLayer1 + 1);
        if (s < mGest1) return "M" + Str (s - mMacro1 + 1);
        return "G" + Str (s - mGest1 + 1);
    }
    juce::Font plex (float px, int w)
    {
        using namespace ConclaveFonts;
        static const juce::Typeface::Ptr f[3] = { juce::Typeface::createSystemTypefaceFor (IBMPlexSansCondensedRegular_ttf, (size_t) IBMPlexSansCondensedRegular_ttfSize),
                                                  juce::Typeface::createSystemTypefaceFor (IBMPlexSansCondensedMedium_ttf, (size_t) IBMPlexSansCondensedMedium_ttfSize),
                                                  juce::Typeface::createSystemTypefaceFor (IBMPlexSansCondensedSemiBold_ttf, (size_t) IBMPlexSansCondensedSemiBold_ttfSize) };
        return juce::Font (juce::FontOptions (f[juce::jlimit (0, 2, w)]).withPointHeight (px));
    }
    juce::Font fell (float px)
    {
        static const juce::Typeface::Ptr f = juce::Typeface::createSystemTypefaceFor (GrimoireFonts::IMFellEnglishSC_ttf, (size_t) GrimoireFonts::IMFellEnglishSC_ttfSize);
        return juce::Font (juce::FontOptions (f).withPointHeight (px));
    }

    //========================================================================== drawing
    void text (G& g, const Str& s, R r, const juce::Font& f, Col c, Just j) { if (s.isEmpty()) return; g.setFont (f); g.setColour (c); g.drawText (s, r, j, true); }
    juce::Path cut (R r, float c)
    {
        juce::Path p; p.startNewSubPath (r.getX() + c, r.getY()); p.lineTo (r.getRight() - c, r.getY()); p.lineTo (r.getRight(), r.getY() + c); p.lineTo (r.getRight(), r.getBottom() - c); p.lineTo (r.getRight() - c, r.getBottom());
        p.lineTo (r.getX() + c, r.getBottom()); p.lineTo (r.getX(), r.getBottom() - c); p.lineTo (r.getX(), r.getY() + c); p.closeSubPath(); return p;
    }
    void plate (G& g, R r, bool grid)
    {
        g.setColour (col (T().inset)); g.fillRect (r);
        if (grid) { g.setColour (juce::Colours::white.withAlpha (0.055f)); for (int i = 1; i < 8; ++i) g.fillRect (R (std::round (r.getX() + r.getWidth() * (float) i / 8), r.getY(), 0.7f, r.getHeight())); for (int i = 1; i < 4; ++i) g.fillRect (R (r.getX(), std::round (r.getY() + r.getHeight() * (float) i / 4), r.getWidth(), 0.7f)); }
        g.setColour (col (kDark.line, 0.7f)); g.drawRect (r, 0.7f);
    }
    void halo (G& g, P2 p, float r, Col c, float s)
    {
        if (s < 0.02f) return; juce::ColourGradient q (c.withAlpha (0.55f * s), p.x, p.y, c.withAlpha (0.0f), p.x + r, p.y, true); q.addColour (0.45, c.withAlpha (0.20f * s)); g.setGradientFill (q); g.fillEllipse (R (2 * r, 2 * r).withCentre (p));
    }
    void meterRow (G& g, R r, float level, Col c, int n)
    {
        const float w = r.getWidth() / (float) n; for (int i = 0; i < n; ++i) { const bool on = level * (float) n > (float) i + 0.35f; g.setColour (on ? c : col (kDark.line, 0.75f)); g.fillRect (R (r.getX() + w * (float) i, r.getY(), w - 1, r.getHeight())); }
    }
    void tieIcon (G& g, int kind, R r, Col c)
    {
        juce::Path p; const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight(); auto X = [&] (float a) { return x + a * w; }; auto Y = [&] (float a) { return y + a * h; };
        switch (kind)
        {
            case tStrike: p.startNewSubPath (X (0.12f), Y (0.92f)); p.lineTo (X (0.66f), Y (0.32f)); p.startNewSubPath (X (0.38f), Y (0.12f)); p.lineTo (X (0.9f), Y (0.6f)); break;
            case tExcite: for (int k = 0; k < 2; ++k) { const float o = k == 0 ? 0.3f : 0.7f; p.startNewSubPath (X (0), Y (o + 0.08f)); p.cubicTo (X (0.25f), Y (o - 0.3f), X (0.45f), Y (o + 0.05f), X (0.5f), Y (o)); p.cubicTo (X (0.6f), Y (o - 0.02f), X (0.75f), Y (o + 0.3f), X (1), Y (o - 0.08f)); } break;
            case tVocode: p.startNewSubPath (X (0), Y (0.5f)); p.quadraticTo (X (0.5f), Y (-0.1f), X (1), Y (0.5f)); p.quadraticTo (X (0.5f), Y (1.1f), X (0), Y (0.5f)); p.startNewSubPath (X (0.25f), Y (0.5f)); p.lineTo (X (0.75f), Y (0.5f)); break;
            case tFM: p.startNewSubPath (X (0), Y (0.85f)); p.lineTo (X (0.25f), Y (0.15f)); p.lineTo (X (0.5f), Y (0.85f)); p.lineTo (X (0.75f), Y (0.15f)); p.lineTo (X (1), Y (0.85f)); break;
            case tRing: p.addEllipse (X (0), Y (0.18f), w * 0.64f, h * 0.64f); p.addEllipse (X (0.36f), Y (0.18f), w * 0.64f, h * 0.64f); break;
            default: p.addTriangle (X (0.05f), Y (0.15f), X (0.95f), Y (0.15f), X (0.5f), Y (0.9f)); break;
        }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    void curvePath (juce::Path& p, const float* y, int n, R r, float lo, float hi, bool start)
    {
        for (int i = 0; i < n; ++i) { const float v = juce::jlimit (0.0f, 1.0f, (y[i] - lo) / (hi - lo)); const P2 q (r.getX() + r.getWidth() * (float) i / (float) juce::jmax (1, n - 1), r.getBottom() - v * r.getHeight()); if (i == 0 && start) p.startNewSubPath (q); else p.lineTo (q); }
    }
    void axisHz (G& g, R r, float lo, float hi) { for (float f : { 100.0f, 1000.0f, 10000.0f }) if (f > lo * 1.2f && f < hi * 0.9f) text (g, f >= 1000 ? Str ((int) (f / 1000)) + "k" : Str ((int) f), R (r.getX() + r.getWidth() * hzX (f, lo, hi) - 16, r.getBottom() - 14, 32, 12), plex (10), col (kDark.muted), Just::centred); }

    //========================================================================== envelopes
    EnvPic::EnvPic (const EnvSet& s, R q) : e (s), r (q)
    {
        auto w = [] (float t, float least) { return t <= 0 ? 0.0f : juce::jmax (least, std::pow (t, 0.45f)); };
        const float a[6] = { w (e.delay, 0.05f), w (e.attack, 0.02f), w (e.hold, 0.05f), w (e.decay, 0.1f), 0, w (e.release, 0.1f) }; float s6 = 0; for (float v : a) s6 += v; const float hold = 0.22f * s6; x[0] = 0; float at = 0;
        for (int i = 0; i < 6; ++i) { at += (i == 4 ? hold : a[i]) / (s6 + hold); x[(size_t) i + 1] = at; }
    }
    float EnvPic::y (float s) const
    {
        const int k = juce::jlimit (0, 5, (int) s); const float f = s >= 6 ? 1.0f : s - (float) k;
        switch (k) { case 0: return 0; case 1: return md::bend (f, e.curve); case 2: return 1; case 3: return 1 + (e.sustain - 1) * md::bend (f, e.curve); case 4: return e.sustain; default: return e.sustain * (1 - md::bend (f, e.curve)); }
    }
    P2 EnvPic::at (float s) const { const int k = juce::jlimit (0, 5, (int) s); const float f = s - (float) k, a = x[(size_t) k] + (x[(size_t) k + 1] - x[(size_t) k]) * f; return { r.getX() + a * r.getWidth(), r.getBottom() - y (s) * r.getHeight() }; }
    juce::Path EnvPic::path() const { juce::Path p; p.startNewSubPath (r.getX(), r.getBottom()); for (int k = 0; k < 6; ++k) if (x[(size_t) k + 1] > x[(size_t) k]) for (int i = 0; i <= 20; ++i) p.lineTo (at ((float) k + juce::jmin (0.9999f, (float) i / 20))); p.lineTo (r.getRight(), r.getBottom()); return p; }
    P2 EnvPic::dot (const View::Cursor& c) const { const int k = juce::jlimit (0, 5, (int) c.x); const float f = juce::jlimit (0.0f, 1.0f, k == 4 ? 0.5f : c.x - (float) k); return { r.getX() + (x[(size_t) k] + (x[(size_t) k + 1] - x[(size_t) k]) * f) * r.getWidth(), r.getBottom() - juce::jlimit (0.0f, 1.0f, c.y) * r.getHeight() }; }
    EnvSet envOf (Host& h, int e, int l)
    {
        auto get = [&h] (int c) { return h.get (c); }; const State& s = h.st(); if (e == 0) return ampEnvSet (get, l, s, h.p.tempo());
        return md::envSet (get, envP (e, nDelay), envP (e, nA), envP (e, nHold), envP (e, nD), envP (e, nS), envP (e, nR), envP (e, nCurve), envP (e, nVel), envS (e, 0), envS (e, 1), s.env[(size_t) e], h.p.tempo());
    }

    //========================================================================== values
    float normOf (const sk::ParamInfo& p, float v) { return ModVoice::toNorm (p, v); }
    float valueOf (const sk::ParamInfo& p, float n) { return ModVoice::fromNorm (p, juce::jlimit (0.0f, 1.0f, n)); }
    Str noteName (int n) { return Str (names::key[((n % 12) + 12) % 12]) + Str (n / 12 - 1); }
    static Str num (float v, int d) { auto s = Str (v, juce::jmax (0, d)); if (d <= 0) s = Str (juce::roundToInt (v)); return s == "-0" || s == "-0.0" ? s.substring (1) : s; }
    Str show (float v, const char* u, int d, bool sign)
    {
        const Str un (u); const Str pre = sign && v > 0 ? "+" : "";
        if (un == "Hz" && v >= 1000) return num (v / 1000, v >= 10000 ? 1 : 2) + " kHz";
        if (un == "Hz") return num (v, v < 10 ? 2 : v < 100 ? 1 : 0) + " Hz";
        if (un == "s" && v < 1) return num (v * 1000, v < 0.01f ? 1 : 0) + " ms";
        if (un == "s") return num (v, 2) + " s";
        if (un == "dB" && v <= -59.95f) return "-inf dB";
        if (un.isEmpty()) return pre + num (v, d);
        return pre + num (v, d) + " " + un;
    }
    bool readValue (const Str& in, const char* unit, float& out)
    {
        auto s = in.trim().toLowerCase().replaceCharacter (',', '.'); if (s.isEmpty()) return false; const Str u (unit);
        if (s.containsOnly ("abcdefg#-0123456789") && s[0] >= 'a' && s[0] <= 'g' && s.length() >= 2)
        {
            static const int k[] = { 9, 11, 0, 2, 4, 5, 7 }; int n = k[s[0] - 'a'], i = 1; if (s[i] == '#') { ++n; ++i; } else if (s[i] == 'b' && s.length() > i + 1) { --n; ++i; }
            const auto rest = s.substring (i); if (! rest.containsOnly ("-0123456789") || rest.isEmpty()) return false; n += 12 * (rest.getIntValue() + 1); out = u == "Hz" ? 440.0f * std::exp2 ((float) (n - 69) / 12) : (float) n; return true;
        }
        float mul = 1; auto tail = s.trimCharactersAtStart ("+-0123456789./ "); s = s.substring (0, s.length() - tail.length()).trim(); if (s.isEmpty()) return false; tail = tail.trim();
        if (tail == "l" || tail == "left") mul = -1; else if (tail == "k" || tail == "khz") mul = 1000; else if (tail == "ms" && u == "s") mul = 0.001f; else if (tail == "s" && u == "ms") mul = 1000; else if (tail.isNotEmpty() && tail != "r" && tail != "c" && tail != u.toLowerCase() && tail != "db" && tail != "%" && tail != "hz" && tail != "st" && tail != "ct" && tail != "x" && tail != "deg" && tail != "v") return false;
        if (s.containsChar ('/')) { const float a = s.upToFirstOccurrenceOf ("/", false, false).getFloatValue(), b = s.fromFirstOccurrenceOf ("/", false, false).getFloatValue(); if (b <= 0) return false; out = a / b * (u == "beats" ? 4.0f : 1.0f); return true; }
        if (! s.containsAnyOf ("0123456789")) return false; out = s.getFloatValue() * mul; return std::isfinite (out);
    }

    //========================================================================== host
    Str Host::destName (int d) const
    {
        if (d < 0) return "";
        const Str n (control (d).name);
        if (d < pFilters)
        {
            const int l = d / kLayerP, k = d % kLayerP; if (k < kDials && engineOf (l) < kEngines) return Str (l + 1) + " " + layerName (l) + " " + dialInfo (engineOf (l), k, mode (l)).name;
            return Str (l + 1) + " " + layerName (l) + " " + n.fromFirstOccurrenceOf (" ", false, false);
        }
        return n;
    }
    bool Host::connect (int source, int dest, float amount)
    {
        int free = -1; for (int i = kRows; --i >= 0;) if (! st().row[(size_t) i].used()) free = i; if (free < 0) { status = "All 64 matrix rows are in use."; return false; }
        edit ([&] (State& s) { auto& r = s.row[(size_t) free]; r = Row {}; r.source = (std::int16_t) source; r.dest = (std::int16_t) dest; r.on = true; r.both = md::twoSided (source, s); int l = -1; if (dest < pFilters && dest % kLayerP < kDials) l = dest / kLayerP; else if (dest >= sLayers && dest < sFilters && (dest - sLayers) % kLayerS >= sOpt && (dest - sLayers) % kLayerS < sOpt + kOpts) l = (dest - sLayers) / kLayerS; if (l >= 0) r.engine = (std::int8_t) s.get (layerS (l, sEngine)); });
        change (pRows + free, amount); row = free; lastSrc = source; status = srcName (source) + " now moves " + destName (dest) + " by " + show (amount, "%", 0, true) + "."; remake(); return true;
    }
    void Host::setEngine (int l, int e)
    {
        if (e == engineOf (l)) return;
        edit ([&] (State& s) { s.set (layerS (l, sEngine), (float) e); for (int i = 0; i < kOpts; ++i) s.set (layerS (l, sOpt + i), 0); });
        if (e < kEngines) for (int d = 0; d < kDials; ++d) { const auto& i = dialInfo (e, d, 0); change (layerP (l, d), unwarp (i.def, i.lo, i.hi, i.centre)); }
        status = e < kEngines ? "Layer " + Str (l + 1) + " is now " + names::engine[e] + "." : "Layer " + Str (l + 1) + " is empty."; remake();
    }
    int Host::newTie (int a, int b, int kind)
    {
        int t = -1; for (int i = kTies; --i >= 0;) { if (! st().tie[(size_t) i].used()) t = i; else if (st().tie[(size_t) i].from == a && st().tie[(size_t) i].to == b) { tie = i; remake(); return i; } }
        if (t < 0 || a == b) { status = "All 16 ties are in use."; return -1; }
        edit ([&] (State& s) { auto& x = s.tie[(size_t) t]; x.from = (std::int8_t) a; x.to = (std::int8_t) b; x.kind = (std::int8_t) kind; for (int k = 0; k < kTieS; ++k) s.set (tieS (t, k), control (tieS (t, k)).def); });
        for (int k : { yAmount, yTone }) change (tieP (t, k), control (tieP (t, k)).def); setTieKind (t, kind); change (tieP (t, yOn), 1); look (layer, t);
        status = "Tie " + Str (t + 1) + ": " + Str (a + 1) + " " + layerName (a) + " to " + Str (b + 1) + " " + layerName (b) + "."; return t;
    }
    void Host::setTieKind (int t, int kind)
    {
        change (tieP (t, yThresh), tieDialDefault (kind, 0));
        edit ([&] (State& s) { s.tie[(size_t) t].kind = (std::int8_t) kind; s.set (tieS (t, zDial4), tieDialDefault (kind, 1)); s.set (tieS (t, zOwn), kTieOwnDef[kind]); }); remake();
    }
    void Host::cutTie (int t) { change (tieP (t, yOn), 0); edit ([&] (State& s) { s.tie[(size_t) t] = Tie {}; }); for (int i = 0; i < kTies; ++i) if (st().tie[(size_t) i].used()) { look (layer, i); return; } remake(); }

    //========================================================================== controls
    void Ctl::ring (G& g, R r, float c) { if (key && hasKeyboardFocus (false)) { g.setColour (col (T().value)); g.strokePath (cut (r.reduced (0.6f), c), juce::PathStrokeType (1.2f)); } else if (hot) { g.setColour (col (T().accent, 0.75f)); g.strokePath (cut (r.reduced (0.6f), c), juce::PathStrokeType (1)); } }

    ValueCtl::ValueCtl (Host& x, int control_, const Str& l, Col k, const DialInfo* d) : Ctl (x), c (control_), label (l), colour (k), di (d) { setWantsKeyboardFocus (true); setTitle (l); setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
    float ValueCtl::norm() const { return normOf (control (c), h.get (c)); }
    void ValueCtl::setNorm (float n) { h.p.setValue (c, juce::jlimit (lo, hi, valueOf (control (c), n))); }
    bool ValueCtl::twoSided() const { return di ? di->lo < 0 && di->hi > 0 : control (c).lo < 0 && control (c).hi > 0; }
    float ValueCtl::zero() const { return ! twoSided() ? 0.0f : di ? unwarp (0, di->lo, di->hi, di->centre) : normOf (control (c), 0); }
    Str ValueCtl::shown() const
    {
        if (fmt) return fmt (own()); if (di) return show (own(), di->unit, di->decimals, twoSided()); const auto& p = control (c);
        if (p.kind == 2) return p.choices[juce::jlimit (0, p.numChoices - 1, h.geti (c))]; if (p.kind == 1) return h.on (c) ? "On" : "Off"; return show (h.get (c), p.unit, p.decimals, twoSided());
    }
    void ValueCtl::tick() { const float n = norm(), l = h.sounding ? h.v.live[(size_t) c] : 0; const int r = h.rowsOf (c); if (std::abs (n - wasN) > 1e-6f || std::abs (l - wasL) > 0.002f || r != wasRows) { wasN = n; wasL = l; wasRows = r; repaint(); } }
    void ValueCtl::mouseEnter (const juce::MouseEvent& e) { Ctl::mouseEnter (e); Str s = h.destName (c) + ": " + shown(); int k = 0; for (const auto& r : h.st().row) if (r.used() && r.dest == c) s << (k++ == 0 ? ", moved by " : " and ") << srcName (r.source); h.status = s + "."; }
    void ValueCtl::mouseDown (const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu()) { menu(); return; } if (! alive()) return; from = norm(); dragging = true; moved = false; h.p.begin (c);
    }
    void ValueCtl::mouseDrag (const juce::MouseEvent& e)
    {
        if (! dragging) return; const float fine = e.mods.isShiftDown() ? 0.1f : 1.0f; if (e.getDistanceFromDragStart() > 2) moved = true; if (! moved) return;
        setNorm (juce::jlimit (0.0f, 1.0f, from + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) * fine / dragPx)); h.status = h.destName (c) + ": " + shown(); repaint();
    }
    void ValueCtl::mouseUp (const juce::MouseEvent& e) { if (! dragging) return; dragging = false; h.p.end (c); if (! moved && e.getNumberOfClicks() == 1 && valueArea().contains (e.position)) type(); }
    void ValueCtl::reset() { h.change (c, di ? valueOf (control (c), unwarp (di->def, di->lo, di->hi, di->centre)) : control (c).def); repaint(); }
    void ValueCtl::mouseDoubleClick (const juce::MouseEvent&) { if (alive()) { box.reset(); reset(); } }
    void ValueCtl::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        if (! alive() || w.deltaY == 0) return; const auto& p = control (c); const float d = (w.deltaY > 0 ? 1.0f : -1.0f) * (w.isReversed ? -1.0f : 1.0f); h.p.begin (c); if (p.step >= 1) h.p.setValue (c, juce::jlimit (lo, hi, h.get (c) + d)); else setNorm (norm() + d * (e.mods.isShiftDown() ? 0.001f : 0.01f)); h.p.end (c); h.status = h.destName (c) + ": " + shown(); repaint();
    }
    bool ValueCtl::keyPressed (const juce::KeyPress& k)
    {
        if (! alive()) return false; const auto& p = control (c); const float d = k.isKeyCode (juce::KeyPress::upKey) || k.isKeyCode (juce::KeyPress::rightKey) ? 1.0f : k.isKeyCode (juce::KeyPress::downKey) || k.isKeyCode (juce::KeyPress::leftKey) ? -1.0f : 0.0f;
        if (d != 0) { h.change (c, p.step >= 1 ? h.get (c) + d : valueOf (p, norm() + d * (k.getModifiers().isShiftDown() ? 0.001f : 0.01f))); repaint(); return true; }
        if (k.isKeyCode (juce::KeyPress::returnKey)) { type(); return true; } if (k.isKeyCode (juce::KeyPress::deleteKey) || k.isKeyCode (juce::KeyPress::backspaceKey)) { reset(); return true; } return false;
    }
    void ValueCtl::type()
    {
        box = std::make_unique<juce::TextEditor>(); auto r = valueArea().toNearestInt().expanded (0, 1).getIntersection (getLocalBounds()); box->setBounds (r); box->setFont (plex (12, 1)); box->setJustification (Just::centred); box->setText (shown(), false); box->setIndents (2, 1); addAndMakeVisible (*box); box->selectAll(); box->grabKeyboardFocus();
        auto close = [this] { juce::Component::SafePointer<ValueCtl> s (this); juce::MessageManager::callAsync ([s] { if (s) { s->box.reset(); s->repaint(); } }); };
        box->onReturnKey = [this, close]
        {
            float v = 0; const char* u = di ? di->unit : control (c).unit; const auto& p = control (c);
            if (readValue (box->getText(), u, v) && (di == nullptr || (v >= di->lo - 1e-4f && v <= di->hi + 1e-4f)) && (di != nullptr || (v >= p.lo - 1e-4f && v <= p.hi + 1e-4f))) { h.change (c, di ? valueOf (p, unwarp (v, di->lo, di->hi, di->centre)) : v); close(); }
            else { box->setColour (juce::TextEditor::outlineColourId, col (T().mute)); box->setColour (juce::TextEditor::focusedOutlineColourId, col (T().mute)); box->repaint(); h.status = "Not understood, or out of range: " + (di ? show (di->lo, u, di->decimals, false) + " to " + show (di->hi, u, di->decimals, false) : show (p.lo, u, p.decimals, false) + " to " + show (p.hi, u, p.decimals, false)) + "."; }
        };
        box->onEscapeKey = close; box->onFocusLost = close;
    }
    void ValueCtl::menu()
    {
        juce::PopupMenu m, add; m.addItem ("Type a value", [this] { type(); }); m.addItem ("Back to default", [this] { reset(); });
        auto group = [&] (const char* n, int a, int b) { juce::PopupMenu s; for (int i = a; i < b; ++i) s.addItem (srcName (i), [this, i] { h.connect (i, c); }); add.addSubMenu (n, s); };
        group ("Played", mVel, mEnv1); group ("Envelopes", mEnv1, mLfo1); group ("LFOs", mLfo1, mRnd1); group ("Random and steps", mRnd1, mLayer1); group ("Layers", mLayer1, mMacro1); group ("Macros", mMacro1, mGest1); group ("Gesture", mGest1, kSources);
        m.addSeparator(); m.addSubMenu ("Move it with", add);
        for (int i = 0; i < kRows; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used() && r.dest == c) m.addItem ("Remove " + srcName (r.source) + " (" + show (h.get (pRows + i), "%", 0, true) + ")", [this, i] { h.edit ([i] (State& s) { s.row[(size_t) i] = Row {}; }); h.change (pRows + i, 0); h.remake(); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withParentComponent (h.root));
    }
    std::unique_ptr<juce::AccessibilityHandler> ValueCtl::createAccessibilityHandler()
    {
        struct V : juce::AccessibilityValueInterface
        {
            explicit V (ValueCtl& q) : k (q) {} ValueCtl& k; bool isReadOnly() const override { return false; } double getCurrentValue() const override { return k.own(); } juce::String getCurrentValueAsString() const override { return k.shown(); }
            void setValue (double v) override { k.h.change (k.c, k.di ? valueOf (control (k.c), unwarp ((float) v, k.di->lo, k.di->hi, k.di->centre)) : (float) v); } void setValueAsString (const juce::String& s) override { float v; if (readValue (s, "", v)) setValue (v); }
            AccessibleValueRange getRange() const override { const double a = k.di ? k.di->lo : control (k.c).lo, b = k.di ? k.di->hi : control (k.c).hi; return { { a, b }, (b - a) * 0.01 }; }
        };
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::slider, juce::AccessibilityActions(), juce::AccessibilityHandler::Interfaces { std::make_unique<V> (*this) });
    }

    static constexpr float kPi = 3.14159265f, kA0 = -0.75f * kPi, kA1 = 1.5f * kPi;
    static void arc (G& g, P2 m, float r, float a, float b, float w, Col c) { juce::Path p; p.addCentredArc (m.x, m.y, r, r, 0, kA0 + kA1 * a, kA0 + kA1 * b, true); g.setColour (c); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::butt)); }
    static P2 onRing (P2 m, float r, float n) { const float a = kA0 + kA1 * n; return { m.x + r * std::sin (a), m.y - r * std::cos (a) }; }
    R Knob::valueArea() const { return { 0, 8 + 2 * rad + 21, (float) getWidth(), 15 }; }
    void Knob::paint (G& g)
    {
        const P2 m ((float) getWidth() * 0.5f, 8 + rad); const bool ok = alive(); g.setOpacity (1); const float al = ok ? 1.0f : 0.42f, n = norm(); const bool dark = &T() == &kDark;
        arc (g, m, rad, 0, 1, 2.4f, col (T().line, al)); const float z = zero(); if (std::abs (n - z) > 0.002f) arc (g, m, rad, juce::jmin (n, z), juce::jmax (n, z), 2.4f, colour.withMultipliedAlpha (al));
        { const float q = rad * 0.74f; juce::ColourGradient cap (col (dark ? 0x3d2f45 : 0xfffaf0), m.x - q * 0.4f, m.y - q * 0.7f, col (dark ? 0x1d141f : 0xe6dac0), m.x + q * 0.3f, m.y + q, false); g.setGradientFill (cap); g.fillEllipse (R (2 * q, 2 * q).withCentre (m)); g.setColour (col (dark ? 0x4b3a55 : T().panelLine, al)); g.drawEllipse (R (2 * q, 2 * q).withCentre (m), 0.9f); }
        const float lv = juce::jlimit (0.0f, 1.0f, n + (h.sounding ? h.v.live[(size_t) c] : 0.0f)); int k = 0;
        for (int i = 0; i < kRows && k < 2; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used() && r.dest == c && r.on)
        {
            const float a = h.get (pRows + i) * 0.01f, lo = juce::jlimit (0.0f, 1.0f, r.both ? n - std::abs (a) : juce::jmin (n, n + a)), hi = juce::jlimit (0.0f, 1.0f, r.both ? n + std::abs (a) : juce::jmax (n, n + a)); const float q = rad + 3.4f + 2.6f * (float) k; const Col s = srcCol (r.source); arc (g, m, q, lo, hi, 1.5f, s);
            const float at = h.sounding ? juce::jlimit (lo, hi, n + h.v.rowOut[(size_t) i]) : n; g.setColour (s); g.fillEllipse (R (3.4f, 3.4f).withCentre (onRing (m, q, at))); ++k;
        }
        { const P2 a = onRing (m, rad * 0.34f, n), b = onRing (m, rad * 0.62f, n); g.setColour (col (T().text, al)); g.drawLine ({ a, b }, 1.7f); }
        const P2 b = onRing (m, rad, lv); if (ok) halo (g, b, 7, col (T().value), hot || dragging ? 0.9f : 0.45f); g.setColour (col (T().value, al)); g.fillEllipse (R (4.8f, 4.8f).withCentre (b));
        if (key && hasKeyboardFocus (false)) { g.setColour (col (T().value)); g.drawEllipse (R (2 * rad + 10, 2 * rad + 10).withCentre (m), 1.2f); } else if (hot && ok) { g.setColour (col (T().accent, 0.55f)); g.drawEllipse (R (rad * 1.48f, rad * 1.48f).withCentre (m), 1.2f); }
        text (g, label, R (-6, 8 + 2 * rad + 6, (float) getWidth() + 12, 15), plex (12), col (T().text, al), Just::centred); if (box == nullptr) text (g, shown(), valueArea().expanded (6, 0), plex (12, 1), colour.withMultipliedAlpha (al), Just::centred);
    }
    void Quiet::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); const float al = alive() ? 1.0f : 0.42f; if (box == nullptr) text (g, shown(), r.withHeight (17).translated (0, 1), plex (13, 1), hot && alive() ? colour : col (T().text, al), Just::centred); text (g, label, r.withTrimmedTop (18).withHeight (13), plex (11), col (T().muted, al), Just::centred);
        const int n = h.rowsOf (c); if (n > 0) { for (int i = 0, k = 0; i < kRows && k < 4; ++i) if (h.st().row[(size_t) i].used() && h.st().row[(size_t) i].dest == c) { g.setColour (srcCol (h.st().row[(size_t) i].source)); g.fillEllipse (r.getRight() - 9, 4 + 5.0f * (float) k++, 3.2f, 3.2f); } }
        if (! last) { g.setColour (col (T().line)); g.fillRect (r.getRight() - 1, 4.0f, 1.0f, r.getHeight() - 8); } if (key && hasKeyboardFocus (false)) ring (g, r);
    }
    void Num::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); g.setColour (col (&T() == &kLight ? T().tabClosed : T().inset)); g.fillPath (cut (r.reduced (0.5f), 3)); g.setColour (col (T().line)); g.strokePath (cut (r.reduced (0.5f), 3), juce::PathStrokeType (1)); ring (g, r); text (g, label, r.withTrimmedLeft (6), plex (11), col (T().muted)); if (box == nullptr) text (g, shown(), r.withTrimmedRight (6), plex (12, 1), colour, Just::centredRight);
    }
    void Slider::mouseDown (const juce::MouseEvent& e) { ValueCtl::mouseDown (e); if (! dragging || e.x > getWidth() - (number ? 46 : 0)) return; dragPx = (float) juce::jmax (30, getWidth() - (number ? 58 : 12)); }
    void Slider::mouseDrag (const juce::MouseEvent& e) { ValueCtl::mouseDrag (e); }
    void Slider::paint (G& g)
    {
        auto r = getLocalBounds().toFloat(); if (number) { text (g, shown(), r.removeFromRight (46), plex (12, 1), colour, Just::centredRight); r.removeFromRight (4); } r = r.reduced (6, 0); const float y = r.getCentreY(), n = norm(), z = zero(); const R tr (r.getX(), y - 1.7f, r.getWidth(), 3.4f); g.setColour (col (T().inset)); g.fillRect (tr); g.setColour (col (T().line)); g.drawRect (tr.expanded (0.5f), 0.7f);
        const float a = r.getX() + r.getWidth() * juce::jmin (n, z), b = r.getX() + r.getWidth() * juce::jmax (n, z); g.setColour (colour); g.fillRect (R (a, y - 1.7f, b - a, 3.4f)); const float x = r.getX() + r.getWidth() * n, q = 5.4f; juce::Path p; p.addQuadrilateral (x, y - q, x + q, y, x, y + q, x - q, y); g.setColour (col (T().panel)); g.fillPath (p); g.setColour (hot ? col (T().accent) : col (T().value)); g.strokePath (p, juce::PathStrokeType (1.5f));
    }

    void Button::tick() { const bool n = on && on(); if (n != was) { was = n; repaint(); } }
    void Button::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); const bool o = on && on(), ok = ! enabled || enabled(); const auto p = cut (r.reduced (0.5f), 3); const Col ink = o ? col (0x140d17) : col (hot ? T().text : T().text2, ok ? 1.0f : 0.42f);
        if (o) { g.setColour (fill); g.fillPath (p); } else { g.setColour (col (dashed ? T().panel : T().tabClosed)); g.fillPath (p); g.setColour (dashed ? col (T().accent, 0.7f) : col (T().line2, ok ? 1.0f : 0.5f)); if (dashed) { juce::Path d; const float l[] = { 4, 3 }; juce::PathStrokeType (1).createDashedStroke (d, p, l, 2); g.fillPath (d); } else g.strokePath (p, juce::PathStrokeType (1)); }
        if (ok) ring (g, r); if (icon) icon (g, r, ink); else text (g, label, r.reduced (3, 0), plex (px, 1), dashed && ! o ? col (T().accentText) : ink, Just::centred);
    }
    void Button::mouseUp (const juce::MouseEvent& e) { if (getLocalBounds().contains (e.getPosition()) && (! enabled || enabled()) && go) { go(); repaint(); } }
    bool Button::keyPressed (const juce::KeyPress& k) { if (! k.isKeyCode (juce::KeyPress::returnKey) || ! go || (enabled && ! enabled())) return false; go(); repaint(); return true; }
    std::unique_ptr<juce::AccessibilityHandler> Button::createAccessibilityHandler() { return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::button, juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { if (go) go(); })); }
    void Lamp::paint (G& g)
    {
        const auto m = getLocalBounds().toFloat().getCentre(); const bool o = get(); if (o) { halo (g, m, 9, colour, 0.8f); g.setColour (colour); g.fillEllipse (R (9.2f, 9.2f).withCentre (m)); g.setColour (juce::Colours::white.withAlpha (0.55f)); g.fillEllipse (R (3, 3).withCentre (m.translated (-1.4f, -1.6f))); }
        else { g.setColour (col (kDark.inset)); g.fillEllipse (R (9.2f, 9.2f).withCentre (m)); g.setColour (col (T().line2)); g.drawEllipse (R (9.2f, 9.2f).withCentre (m), 1); } if (hot || (key && hasKeyboardFocus (false))) { g.setColour (col (key ? T().value : T().accent, 0.8f)); g.drawEllipse (R (12.5f, 12.5f).withCentre (m), 1); }
    }

    void Menu::paint (G& g)
    {
        auto r = getLocalBounds().toFloat(); const auto p = cut (r.reduced (0.5f), 3); g.setColour (col (T() .inset == kLight.inset && &T() == &kLight ? T().tabClosed : T().inset)); g.fillPath (p); g.setColour (col (T().line)); g.strokePath (p, juce::PathStrokeType (1)); ring (g, r); r = r.withTrimmedLeft (8);
        const Col k = col (hot ? T().text : T().text2); auto tri = [&] (float x, float d) { juce::Path a; const float y = r.getCentreY(); a.startNewSubPath (x - 2 * d, y - 3.6f); a.lineTo (x + 1.6f * d, y); a.lineTo (x - 2 * d, y + 3.6f); g.setColour (k); g.strokePath (a, juce::PathStrokeType (1.3f)); };
        if (arrows) { const auto a = r.removeFromRight (32); tri (a.getX() + 9, -1); tri (a.getX() + 22, 1); } else r.removeFromRight (4); const auto d = r.removeFromRight (12).getCentre(); juce::Path t; t.addTriangle (d.x - 3.4f, d.y - 2, d.x + 3.4f, d.y - 2, d.x, d.y + 2.4f); g.setColour (col (T().muted)); g.fillPath (t);
        text (g, prefix + items[get()], r, plex (12, 1), colour);
    }
    void Menu::step (int d) { const int n = items.size(); if (n > 0) { set (juce::jlimit (0, n - 1, get() + d)); h.remake(); repaint(); } }
    void Menu::open()
    {
        juce::PopupMenu m; size_t k = 0; int col0 = 0; for (int i = 0; i < items.size(); ++i) { if (k < heads.size() && heads[k].first == i) { if (col0 > 0 && items.size() > 24) m.addColumnBreak(); m.addSectionHeader (heads[k].second); ++k; ++col0; } m.addItem (i + 1, items[i], true, i == get()); }
        juce::Component::SafePointer<Menu> s (this); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withParentComponent (h.root).withMinimumWidth (getWidth()), [s] (int r) { if (s && r > 0) { s->set (r - 1); s->h.remake(); s->repaint(); } });
    }
    void Menu::mouseUp (const juce::MouseEvent& e) { if (! getLocalBounds().contains (e.getPosition())) return; const int x = getWidth() - e.x; if (arrows && x < 16) step (1); else if (arrows && x < 32) step (-1); else open(); }
    void Menu::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) { if (w.deltaY != 0) step (w.deltaY > 0 ? -1 : 1); }
    bool Menu::keyPressed (const juce::KeyPress& k) { if (k.isKeyCode (juce::KeyPress::upKey)) { step (-1); return true; } if (k.isKeyCode (juce::KeyPress::downKey)) { step (1); return true; } if (k.isKeyCode (juce::KeyPress::returnKey)) { open(); return true; } return false; }
    std::unique_ptr<juce::AccessibilityHandler> Menu::createAccessibilityHandler() { return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::comboBox, juce::AccessibilityActions().addAction (juce::AccessibilityActionType::showMenu, [this] { open(); })); }

    void Seg::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); g.setColour (col (&T() == &kLight ? T().tabClosed : T().inset)); g.fillPath (cut (r.reduced (0.5f), 3)); g.setColour (col (T().line)); g.strokePath (cut (r.reduced (0.5f), 3), juce::PathStrokeType (1)); const int n = items.size(), c = get(); const float w = r.getWidth() / (float) n;
        for (int i = 0; i < n; ++i) { const R q (r.getX() + w * (float) i, r.getY(), w, r.getHeight()); if (i == c) { g.setColour (fill); g.fillPath (cut (q.reduced (1), 2.5f)); } text (g, items[i], q, plex (12, 1), i == c ? (&T() == &kDark ? col (0x140d17) : col (0xfbf7ec)) : col (i == over ? T().text : T().text2), Just::centred); }
        if (key && hasKeyboardFocus (false)) ring (g, r);
    }
    bool Seg::keyPressed (const juce::KeyPress& k) { const int d = k.isKeyCode (juce::KeyPress::rightKey) ? 1 : k.isKeyCode (juce::KeyPress::leftKey) ? -1 : 0; if (d == 0) return false; set (juce::jlimit (0, items.size() - 1, get() + d)); h.remake(); repaint(); return true; }

    void CurveBox::paint (G& g)
    {
        plate (g, getLocalBounds().toFloat()); const auto r = area(); if (under) under (g, r); const bool has = ! drawn || drawn(); const auto c = get(); const float s = hot || grab >= 0 || bendAt >= 0 ? 1.0f : 0.55f;
        if (centre) { g.setColour (col (kDark.line2, 0.8f)); g.fillRect (R (r.getX(), r.getCentreY(), r.getWidth(), 0.8f)); }
        if (has && c.n > 0)
        {
            auto p = pathOf (c, r); if (fill) { auto q = p; const float y = centre ? r.getCentreY() : r.getBottom(); q.lineTo (r.getRight(), y); q.lineTo (r.getX(), y); q.closeSubPath(); g.setColour (colour.withAlpha (0.16f * s)); g.fillPath (q); } g.setColour (colour.withAlpha (s)); g.strokePath (p, juce::PathStrokeType (2));
            for (int i = 0; i < c.n; ++i) { const P2 q (r.getX() + c.p[(size_t) i].x * r.getWidth(), r.getBottom() - c.p[(size_t) i].y * r.getHeight()); g.setColour (i == grab ? colour : col (kDark.inset)); g.fillEllipse (R (7, 7).withCentre (q)); g.setColour (colour.withAlpha (s)); g.drawEllipse (R (7, 7).withCentre (q), 1.5f); }
        }
        if (over) over (g, r); ring (g, getLocalBounds().toFloat(), 1);
    }
    void CurveBox::mouseDown (const juce::MouseEvent& e)
    {
        grab = bendAt = -1; if (e.mods.isPopupMenu() && clear && get().n > 1) { juce::PopupMenu m; juce::Component::SafePointer<CurveBox> s (this); m.addItem (clearName, [s] { if (s) { s->clear(); s->h.remake(); } }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withParentComponent (h.root)); return; } if (drawn && ! drawn()) return; const auto r = area(); const auto c = get(); float best = 10; for (int i = 0; i < c.n; ++i) { const float d = e.position.getDistanceFrom ({ r.getX() + c.p[(size_t) i].x * r.getWidth(), r.getBottom() - c.p[(size_t) i].y * r.getHeight() }); if (d < best) { best = d; grab = i; } }
        if (grab < 0) { const float x = (e.position.x - r.getX()) / r.getWidth(); for (int i = 0; i + 1 < c.n; ++i) if (x >= c.p[(size_t) i].x && x < c.p[(size_t) i + 1].x) { bendAt = i; bend0 = c.p[(size_t) i].bend; } } repaint();
    }
    void CurveBox::mouseDrag (const juce::MouseEvent& e)
    {
        auto c = get(); const auto r = area(); float x = juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX()) / r.getWidth()), y = juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight());
        if (grab >= 0 && grab < c.n) { auto& p = c.p[(size_t) grab]; if (e.mods.isShiftDown()) { x = std::round (x * 16) / 16; y = std::round (y * 8) / 8; } if (grab > 0 && grab < c.n - 1) p.x = juce::jlimit (c.p[(size_t) grab - 1].x + 0.001f, c.p[(size_t) grab + 1].x - 0.001f, x); p.y = y; set (c); h.status = Str (juce::roundToInt (p.x * 100)) + " % across, " + Str (juce::roundToInt (p.y * 100)) + " % up."; }
        else if (bendAt >= 0) { auto& p = c.p[(size_t) bendAt]; const float up = c.p[(size_t) bendAt + 1].y >= p.y ? 1.0f : -1.0f; p.bend = juce::jlimit (-1.0f, 1.0f, bend0 - up * (float) e.getDistanceFromDragStartY() / 90); set (c); }
        repaint();
    }
    void CurveBox::mouseDoubleClick (const juce::MouseEvent& e)
    {
        auto c = get(); const auto r = area(); if (c.n < 2 && first) { set (first()); h.remake(); return; } if (c.n < 2) { c.n = 2; c.p[0] = { 0, centre ? 0.5f : 0, 0 }; c.p[1] = { 1, centre ? 0.5f : 1, 0 }; set (c); repaint(); return; }
        for (int i = 1; i < c.n - 1; ++i) if (e.position.getDistanceFrom ({ r.getX() + c.p[(size_t) i].x * r.getWidth(), r.getBottom() - c.p[(size_t) i].y * r.getHeight() }) < 9) { for (int k = i; k + 1 < c.n; ++k) c.p[(size_t) k] = c.p[(size_t) k + 1]; --c.n; set (c); repaint(); return; }
        if (c.n >= cap) { h.status = "This curve is full: " + Str (cap) + " points."; return; } const float x = juce::jlimit (0.002f, 0.998f, (e.position.x - r.getX()) / r.getWidth()), y = juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight()); int at = 1; while (at < c.n - 1 && c.p[(size_t) at].x < x) ++at; for (int k = c.n; k > at; --k) c.p[(size_t) k] = c.p[(size_t) k - 1]; c.p[(size_t) at] = { x, y, 0 }; ++c.n; set (c); repaint();
    }

    //========================================================================== panel
    struct TabHead : Ctl
    {
        TabHead (Host& x, Panel& q, int n) : Ctl (x), p (q), i (n) { setWantsKeyboardFocus (true); setTitle (q.tabs[(size_t) n].name); if (p.tabs[(size_t) n].source > 0) tip = "Drag " + p.tabs[(size_t) n].name + " onto a dial to make it move that dial. A dot marks a tab that is in use."; }
        Panel& p; int i; bool was = false;
        void tick() override { const auto& t = p.tabs[(size_t) i]; const bool u = t.used && t.used(); if (u != was) { was = u; repaint(); } }
        void paint (G& g) override
        {
            const auto& t = p.tabs[(size_t) i]; const bool o = p.cur == i; auto r = getLocalBounds().toFloat(); if (! o) r.removeFromTop (3); const float c = 5; juce::Path q; q.startNewSubPath (r.getX() + 0.5f, r.getBottom()); q.lineTo (r.getX() + 0.5f, r.getY() + c); q.lineTo (r.getX() + c, r.getY() + 0.5f); q.lineTo (r.getRight() - c, r.getY() + 0.5f); q.lineTo (r.getRight() - 0.5f, r.getY() + c); q.lineTo (r.getRight() - 0.5f, r.getBottom());
            g.setColour (col (o ? T().panel : T().tabClosed)); g.fillPath (q); g.setColour (col (o ? T().panelLine : T().line)); g.strokePath (q, juce::PathStrokeType (1)); if (o) { g.setColour (t.colour); g.fillRect (R (r.getX() + c, r.getY(), r.getWidth() - 2 * c, 2)); }
            text (g, t.name, r.reduced (4, 0).withTrimmedRight (was ? 8.0f : 0.0f), plex (12, o ? 2 : 1), col (o ? T().text : hot ? T().text2 : T().muted), Just::centred); if (was) { g.setColour (t.source > 0 ? srcCol (t.source) : t.colour); g.fillEllipse (R (5.2f, 5.2f).withCentre ({ r.getRight() - 9, r.getCentreY() })); } if (key && hasKeyboardFocus (false)) ring (g, r);
        }
        void mouseDown (const juce::MouseEvent&) override { h.dragSrc = 0; }
        void mouseDrag (const juce::MouseEvent& e) override { const int s = p.tabs[(size_t) i].source; if (s > 0 && e.getDistanceFromDragStart() > 5) { h.dragSrc = s; h.dragAt = h.root->getLocalPoint (this, e.position); h.root->repaint(); } }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (h.dragSrc > 0) { const int s = h.dragSrc; h.dragSrc = 0; h.root->repaint(); for (auto* c = h.root->getComponentAt (h.root->getLocalPoint (this, e.position).toInt()); c != nullptr; c = c->getParentComponent()) if (auto* v = dynamic_cast<ValueCtl*> (c)) { h.connect (s, v->c); return; } return; }
            if (getLocalBounds().contains (e.getPosition())) { juce::Component::SafePointer<Panel> q (&p); const int n = i; juce::MessageManager::callAsync ([q, n] { if (q) q->open (n); }); }
        }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { juce::Component::SafePointer<Panel> q (&p); const int n = juce::jlimit (0, (int) p.tabs.size() - 1, p.cur + (w.deltaY > 0 ? -1 : 1)); juce::MessageManager::callAsync ([q, n] { if (q) q->open (n); }); }
        bool keyPressed (const juce::KeyPress& k) override { const int d = k.isKeyCode (juce::KeyPress::rightKey) ? 1 : k.isKeyCode (juce::KeyPress::leftKey) ? -1 : 0; if (d == 0) return false; juce::Component::SafePointer<Panel> q (&p); const int n = juce::jlimit (0, (int) p.tabs.size() - 1, p.cur + d); juce::MessageManager::callAsync ([q, n] { if (q) q->open (n); }); return true; }
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::radioButton, juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { juce::Component::SafePointer<Panel> q (&p); const int n = i; juce::MessageManager::callAsync ([q, n] { if (q) q->open (n); }); })); }
    };
    R Panel::tabRect (int i) const
    {
        const float w = (float) getWidth(); float sum = 0, x = 0; auto wd = [&] (int k) { return k < (int) widths.size() ? widths[(size_t) k] : 1.0f; }; for (int k = 0; k < (int) tabs.size(); ++k) sum += wd (k); const float gap = 3, one = (w - gap * (float) ((int) tabs.size() - 1)) / sum; for (int k = 0; k < i; ++k) x += wd (k) * one + gap; return { x, 0, wd (i) * one, 28 };
    }
    void Panel::make()
    {
        if (retab) tabs = retab(); cur = juce::jlimit (0, juce::jmax (0, (int) tabs.size() - 1), cur); heads.clear(); kids.clear(); if (tabs.size() > 1) for (int i = 0; i < (int) tabs.size(); ++i) { auto* t = heads.add (new TabHead (h, *this, i)); t->setBounds (tabRect (i).toNearestInt()); addAndMakeVisible (t); } build (*this, cur); for (auto* t : heads) t->tick(); for (auto& k : kids) k->tick(); repaint();
    }
    void Panel::tick() { for (auto* t : heads) t->tick(); for (auto& k : kids) k->tick(); }
    void Panel::paint (G& g)
    {
        auto r = getLocalBounds().toFloat(); if (tabs.size() > 1) r.removeFromTop (27); r = r.reduced (0.5f); const float c = 5; juce::Path p; const bool l = tabs.size() > 1 && cur == 0, rr = tabs.size() > 1 && cur == (int) tabs.size() - 1; p.startNewSubPath (r.getX() + (l ? 0 : c), r.getY()); p.lineTo (r.getRight() - (rr ? 0 : c), r.getY()); p.lineTo (r.getRight(), r.getY() + (rr ? 0 : c)); p.lineTo (r.getRight(), r.getBottom() - c); p.lineTo (r.getRight() - c, r.getBottom()); p.lineTo (r.getX() + c, r.getBottom()); p.lineTo (r.getX(), r.getBottom() - c); p.lineTo (r.getX(), r.getY() + (l ? 0 : c)); p.closeSubPath();
        g.setColour (col (T().panel)); g.fillPath (p); g.setColour (col (T().panelLine)); g.strokePath (p, juce::PathStrokeType (1)); g.setColour (col (T().gold, 0.55f)); for (float x : { r.getX() + 4, r.getRight() - 4 }) { const float d = x < r.getCentreX() ? 5.0f : -5.0f; g.drawLine (x, r.getBottom() - 9, x + d, r.getBottom() - 4, 0.8f); }
    }
    Knob& Panel::dial (int c, float cx, float cy, float r, const Str& label, Col k, const DialInfo* d) { const float w = juce::jmax (68.0f, 2 * r + 34); auto& q = add<Knob> (R (cx - w / 2, cy - r - 8, w, 2 * r + 46), c, label, k, d); q.rad = r; return q; }
    void Panel::quiet (R r, std::vector<std::pair<int, Str>> l, Col k) { const float w = r.getWidth() / (float) l.size(); for (size_t i = 0; i < l.size(); ++i) { auto& q = add<Quiet> (R (r.getX() + w * (float) i, r.getY(), w, 34), l[i].first, l[i].second, k); q.last = i + 1 == l.size(); } }
    Menu& Panel::menu (R r, int c, juce::StringArray i) { return menu (r, std::move (i), [this, c] { return h.geti (c); }, [this, c] (int v) { h.change (c, (float) v); }); }
    Menu& Panel::menu (R r, juce::StringArray i, std::function<int()> a, std::function<void (int)> b) { return add<Menu> (r.withHeight (21), std::move (i), std::move (a), std::move (b)); }
    Seg& Panel::seg (R r, int c, juce::StringArray i) { return seg (r, std::move (i), [this, c] { return h.geti (c); }, [this, c] (int v) { h.change (c, (float) v); }); }
    Seg& Panel::seg (R r, juce::StringArray i, std::function<int()> a, std::function<void (int)> b) { return add<Seg> (r.withHeight (21), std::move (i), std::move (a), std::move (b)); }
    Button& Panel::button (R r, const Str& s, std::function<void()> f) { return add<Button> (r.getHeight() > 1 ? r : r.withHeight (22), s, std::move (f)); }
    Button& Panel::toggle (R r, const Str& s, int c) { auto& b = button (r, s, [this, c] { h.change (c, h.on (c) ? 0.0f : 1.0f); h.remake(); }); b.on = [this, c] { return h.on (c); }; return b; }
    Lamp& Panel::lamp (float x, float y, int c, Col k) { return lamp (x, y, [this, c] { return h.on (c); }, [this, c] (bool o) { h.change (c, o ? 1.0f : 0.0f); }, k); }
    Lamp& Panel::lamp (float x, float y, std::function<bool()> a, std::function<void (bool)> b, Col k) { return add<Lamp> (R (18, 18).withCentre ({ x, y }), std::move (a), std::move (b), k); }
    Display& Panel::display (R r, std::function<void (G&, R)> f, bool live) { return add<Display> (r, std::move (f), live); }
    Note& Panel::note (R r, const Str& s, Col k, float px, Just j, int w) { return add<Note> (r, s, px, k, j, w); }
    juce::StringArray list (const char* const* n, int k) { juce::StringArray a; for (int i = 0; i < k; ++i) a.add (n[i]); return a; }

    //========================================================================== a modulator's picture
    void drawSource (G& g, R r, Host& h, int s, Col k, bool live)
    {
        const State& st = h.st(); juce::Path p; const float now_ = h.v.mod[(size_t) s];
        if (s <= mWheel || (s >= mLayer1 && s < mGest1))
        {
            const float v = s >= mMacro1 && s < mGest1 ? h.get (pMacros + s - mMacro1) * 0.01f : live && h.sounding ? now_ : 0.0f, u = md::twoSided (s, st) ? 0.5f * (v + 1) : v, y = r.getBottom() - juce::jlimit (0.0f, 1.0f, u) * r.getHeight(); g.setColour (k.withMultipliedAlpha (0.35f)); g.fillRect (R (r.getX(), y, r.getWidth(), r.getBottom() - y)); g.setColour (k); g.fillRect (R (r.getX(), juce::jmin (y, r.getBottom() - 1.4f), r.getWidth(), 1.4f)); return;
        }
        if (s < mLfo1) { const int e = s - mEnv1; if (st.env[(size_t) e].n >= 2) p = pathOf (st.env[(size_t) e], r); else p = EnvPic (envOf (h, e, h.layer), r).path(); }
        else if (s < mRnd1) { const int n = s - mLfo1; const float d = h.get (lfoP (n, oDepth)) * 0.01f; float y[64]; for (int i = 0; i < 64; ++i) y[i] = d * md::lfoShape (h.geti (lfoS (n, hShape)), std::fmod (i / 63.0 * 0.9999 + st.get (lfoS (n, hPhase)) / 360.0, 1.0), st.lfo[(size_t) n]); curvePath (p, y, 64, r.reduced (0, 1), -1, 1); }
        else if (s < mSeq1) { float y[80]; for (int i = 0; i < 80; ++i) y[i] = md::randomAt (st, s - mRnd1, i / 10.0, 0); curvePath (p, y, 80, r.reduced (0, 1), -1, 1); }
        else if (s < mLayer1)
        {
            const int n = s - mSeq1, N = juce::jlimit (1, 64, h.geti (seqS (n, qSteps))), M = juce::jmin (N, 16); const bool both = h.on (seqS (n, qBoth)); const float w = r.getWidth() / (float) M; for (int i = 0; i < M; ++i) { const float v = st.seq[(size_t) n][(size_t) i].value, a = both ? r.getCentreY() : r.getBottom(), y = a - v * r.getHeight() * (both ? 0.5f : 1.0f); g.setColour (k.withMultipliedAlpha (live && h.v.seqStep[(size_t) n] == i ? 1.0f : 0.7f)); g.fillRect (R (r.getX() + w * (float) i, juce::jmin (y, a - 0.8f), w - 1, juce::jmax (0.8f, std::abs (a - y)))); } return;
        }
        else { const auto& c = st.gesture.lane[(size_t) (s - mGest1)]; if (c.n > 0) p = pathOf (c, r); else { g.setColour (k.withMultipliedAlpha (0.4f)); g.fillRect (R (r.getX(), r.getBottom() - 1.2f, r.getWidth(), 1.2f)); return; } }
        auto q = p; q.lineTo (r.getRight(), r.getBottom()); q.lineTo (r.getX(), r.getBottom()); q.closeSubPath(); g.setColour (k.withMultipliedAlpha (0.18f)); g.fillPath (q); g.setColour (k); g.strokePath (p, juce::PathStrokeType (1.4f));
        if (! live || ! h.sounding) return;
        if (s < mLfo1) { const int e = s - mEnv1; const auto& c = h.v.env[(size_t) e][0]; if (h.v.cursors > 0 && c.y > 0.001f) { const P2 d = st.env[(size_t) e].n >= 2 ? P2 (r.getX() + c.x * r.getWidth(), r.getBottom() - c.y * r.getHeight()) : EnvPic (envOf (h, e, h.layer), r).dot (c); g.setColour (col (kDark.value)); g.fillEllipse (R (4, 4).withCentre (d)); } }
        else if (s < mRnd1) { const auto& c = h.v.lfo[(size_t) (s - mLfo1)][0]; const float d = h.get (lfoP (s - mLfo1, oDepth)) * 0.01f; if (h.v.cursors > 0) { const double ph = std::fmod (c.x - st.get (lfoS (s - mLfo1, hPhase)) / 360.0 + 1.0, 1.0); g.setColour (col (kDark.value)); g.fillEllipse (R (4, 4).withCentre ({ r.getX() + (float) ph * r.getWidth(), r.getCentreY() - c.y * d * (r.getHeight() - 2) * 0.5f })); } }
        else if (s < mSeq1) { g.setColour (col (kDark.value)); g.fillRect (R (r.getRight() - 3, r.getCentreY() - now_ * r.getHeight() * 0.5f - 1, 3, 2)); }
    }

    //========================================================================== the mix pad
    static R padBox (R r) { const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f - (r.getWidth() < r.getHeight() * 1.3f ? 56.0f : 34.0f); return R (2 * s, 2 * s).withCentre (r.getCentre()); }
    void padMouse (Host& h, const juce::MouseEvent& e, int what, R r)
    {
        const auto b = padBox (r); if (what == 0) { h.p.begin (pPadX); h.p.begin (pPadY); } if (what <= 1) { float x = (e.position.x - b.getCentreX()) / (b.getWidth() / 2), y = -(e.position.y - b.getCentreY()) / (b.getHeight() / 2); h.p.setValue (pPadX, juce::jlimit (-1.0f, 1.0f, x)); h.p.setValue (pPadY, juce::jlimit (-1.0f, 1.0f, y)); h.status = "Mix pad " + Str (h.get (pPadX), 2) + ", " + Str (h.get (pPadY), 2); }
        if (what == 2) { h.p.end (pPadX); h.p.end (pPadY); } if (what == 3) { h.change (pPadX, 0); h.change (pPadY, 0); }
    }
    void drawPad (G& g, R r, Host& h, bool nm)
    {
        const auto b = padBox (r); const P2 m = b.getCentre(); const float s = b.getWidth() / 2; float gains[kLayers]; const float x = h.sounding ? h.v.padX : h.get (pPadX), y = h.sounding ? h.v.padY : h.get (pPadY); padLevels (x, y, h.get (pCloseness) * 0.01f, h.get (pPadDepth) * 0.01f, h.get (pPadFloor), gains);
        g.setColour (col (kDark.gold, 0.45f)); g.drawEllipse (b, 0.8f); g.setColour (col (kDark.line)); g.fillRect (R (m.x - s, m.y, 2 * s, 0.7f)); g.fillRect (R (m.x, m.y - s, 0.7f, 2 * s)); const P2 at (m.x + x * s, m.y - y * s);
        for (int l = 0; l < kLayers; ++l) { float lx, ly; padLayer (l, lx, ly); const P2 q (m.x + lx * s, m.y - ly * s); const bool on = h.engineOf (l) < kEngines; const float a = juce::jlimit (0.0f, 1.0f, gains[l] * 0.5f); const Col k = slotCol (l, on ? 1.0f : 0.35f); if (on) { g.setColour (k.withMultipliedAlpha (0.12f + 0.6f * a)); g.drawLine ({ at, q }, 0.6f + 1.6f * a); halo (g, q, 17, k, a); } g.setColour (col (kDark.inset)); g.fillEllipse (R (19, 19).withCentre (q)); g.setColour (k); g.drawEllipse (R (19, 19).withCentre (q), 1.6f); text (g, Str (l + 1), R (20, 16).withCentre (q), plex (12, 2), col (kDark.text, on ? 1.0f : 0.5f), Just::centred);
            if (nm && on) { const float ox = lx > 0.3f ? 14.0f : lx < -0.3f ? -74.0f : -30.0f, oy = std::abs (lx) <= 0.3f ? (ly > 0 ? -26.0f : 12.0f) : -7.0f; text (g, h.layerName (l), R (q.x + ox, q.y + oy, 60, 14), plex (11), col (kDark.text2), lx > 0.3f ? Just::centredLeft : lx < -0.3f ? Just::centredRight : Just::centred); } }
        if (h.st().nPath > 1) { juce::Path p; for (int i = 0; i <= 120; ++i) { float a, c; padPath (h.st(), (float) i / 120.0f, a, c); const P2 q (m.x + a * s, m.y - c * s); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); } g.setColour (col (kDark.accent, 0.6f)); g.strokePath (p, juce::PathStrokeType (1.2f)); }
        halo (g, at, 14, col (kDark.value), 0.8f); g.setColour (col (kDark.value)); g.fillEllipse (R (8, 8).withCentre (at));
    }

    //========================================================================== the foot of every page
    static void keyboard (G& g, R r, Host& h, int lo, int hi)
    {
        auto isB = [] (int n) { n %= 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }; int whites = 0; for (int n = lo; n <= hi; ++n) whites += ! isB (n); const float w = r.getWidth() / (float) whites; float x = r.getX(); std::vector<std::pair<R, int>> blacks;
        for (int n = lo; n <= hi; ++n)
        {
            const int lit = h.sounding ? h.v.keyLit[(size_t) n] : 0; const Col lc = lit > 0 ? slotCol (lit - 1) : Col(); if (isB (n)) { blacks.push_back ({ R (x - w * 0.31f, r.getY(), w * 0.62f, r.getHeight() * 0.62f), n }); continue; }
            const R k (x, r.getY(), w - 1, r.getHeight()); g.setGradientFill (juce::ColourGradient (lit ? lc : col (0xd9cdb2), 0, r.getY(), lit ? lc.brighter (0.15f) : col (0xefe5cf), 0, r.getBottom(), false)); g.fillRect (k); if (n % 12 == 0) text (g, noteName (n), k.withTrimmedTop (r.getHeight() - 14), plex (10), col (0x3a2c2a), Just::centred); x += w;
        }
        for (auto& [k, n] : blacks) { const int lit = h.sounding ? h.v.keyLit[(size_t) n] : 0; g.setColour (col (0x0c0810)); g.fillRect (k); g.setColour (lit ? slotCol (lit - 1) : col (0x2a202c)); g.fillRect (k.reduced (1.2f, 0).withTrimmedBottom (4)); }
    }
    static int keyAt (P2 p, R r, int lo, int hi)
    {
        auto isB = [] (int n) { n %= 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }; int whites = 0; for (int n = lo; n <= hi; ++n) whites += ! isB (n); const float w = r.getWidth() / (float) whites; float x = r.getX(); int hit = -1;
        for (int n = lo; n <= hi; ++n) { if (isB (n)) { if (R (x - w * 0.31f, r.getY(), w * 0.62f, r.getHeight() * 0.62f).contains (p)) return n; } else { if (R (x, r.getY(), w, r.getHeight()).contains (p)) hit = n; x += w; } } return hit;
    }
    static void macros (Panel& p, float y, float r) { Host& h = p.h; for (int m = 0; m < 8; ++m) { const auto& nm = h.st().macroName[(size_t) m]; const Str n = nm[0] ? Str (nm.data()) : Str (control (pMacros + m).name).fromLastOccurrenceOf (" ", false, false); p.dial (pMacros + m, 79.0f + 158.0f * (float) m, y, r, n, col (T().value)); } }
    static void keysTab (Panel& p, float top)
    {
        Host& h = p.h; const float H = (float) p.getHeight();
        static const struct { const char* n; int c; } box[4] = { { "Chord", glob (uChordOn) }, { "Arp", glob (uArpOn) }, { "Steps", glob (uStepOn) }, { "Stutter", glob (uStutOn) } };
        for (int i = 0; i < 4; ++i) { const float x = 12 + 72.0f * (float) (i % 2), y = top + (H - top - 8) / 2 * (float) (i / 2); auto& b = p.toggle (R (x, y, 68, (H - top - 8) / 2 - 4), box[i].n, box[i].c); b.fill = col (T().fam[famSeq]); }
        auto held = std::make_shared<int> (-1); const R kr (166, top, 920, H - top - 8); auto& d = p.display (kr, [&h] (G& g, R r) { keyboard (g, r, h, 24, 96); }); d.grid = false; d.tip = "Click to play.";
        d.mouse = [&h, held, kr] (const juce::MouseEvent& e, int what) { if (what > 2) return; const int n = what == 2 ? -1 : keyAt (e.position, kr.withZeroOrigin(), 24, 96); if (n == *held) return; if (*held >= 0) h.p.keys.noteOff (1, *held, 0); *held = n; if (n >= 0) h.p.keys.noteOn (1, n, 0.8f); };
        p.note (R (1094, top - 1, 150, 14), "Notes go to", col (T().muted), 11); p.seg (R (1092, top + 14, 166, 21), glob (uNotesTo), list (names::notesTo));
        for (int l = 0; l < kLayers; ++l) { const int c = layerS (l, sRouteNotes); auto& b = p.button (R (1100 + 19.0f * (float) l, top + 42, 17, 18), Str (l + 1), [&h, c] { h.change (c, h.on (c) ? 0.0f : 1.0f); }); b.on = [&h, c] { return h.on (c); }; b.fill = slotPage (l); b.px = 11; b.tip = "Layer " + Str (l + 1) + " takes notes."; }
    }
    static void modStrip (Panel& p)
    {
        Host& h = p.h; const int n = 31; const float w = (float) p.getWidth() - 4, one = w / (float) n; int i = 0;
        for (int s = 1; s < kSources; ++s)
        {
            if (s >= mMacro1 && s < mGest1) continue; const R r (2 + one * (float) i++, 30, one - 2, (float) p.getHeight() - 33);
            struct Cell : Display { using Display::Display; int s = 0; void mouseDown (const juce::MouseEvent&) override { h.dragSrc = 0; } void mouseDrag (const juce::MouseEvent& e) override { if (e.getDistanceFromDragStart() > 5) { h.dragSrc = s; h.dragAt = h.root->getLocalPoint (this, e.position); h.root->repaint(); } }
                void mouseUp (const juce::MouseEvent& e) override { if (h.dragSrc == 0) return; const int q = h.dragSrc; h.dragSrc = 0; h.root->repaint(); for (auto* c = h.root->getComponentAt (h.root->getLocalPoint (this, e.position).toInt()); c != nullptr; c = c->getParentComponent()) if (auto* v = dynamic_cast<ValueCtl*> (c)) { h.connect (q, v->c); return; } } };
            auto& c = p.add<Cell> (r, [&h, s] (G& g, R q) { const int used = h.rowsFrom (s); const Col k = srcCol (s, false).withMultipliedAlpha (used ? 1.0f : 0.5f); g.setColour (k); g.fillRect (q.withHeight (2)); text (g, srcShort (s), R (q.getX() + 3, q.getY() + 4, q.getWidth() - 4, 12), plex (10, 1), col (used ? kDark.text : kDark.muted)); if (used) text (g, Str (used), R (q.getX(), q.getY() + 4, q.getWidth() - 3, 12), plex (10, 1), k, Just::centredRight); drawSource (g, q.withTrimmedTop (19).reduced (3, 3), h, s, k, true); }); c.s = s; c.grid = false; c.tip = "Drag " + srcName (s) + " onto a dial to make it move that dial.";
        }
    }
    Panel& footBar (Page& pg, R r, int openTab, bool six)
    {
        const Col a = col (T().accent), sq = col (T().fam[famSeq]); std::vector<Panel::Tab> t; if (! six) t = { { "Modulators", a }, { "Macros", a }, { "Keyboard", a } };
        else t = { { "Macros", a }, { "Keyboard", a }, { "Chord", sq, 0, [&pg] { return pg.h.on (glob (uChordOn)); } }, { "Arp", sq, 0, [&pg] { return pg.h.on (glob (uArpOn)); } }, { "Stutter", sq, 0, [&pg] { return pg.h.on (glob (uStutOn)); } }, { "Voicing", a } };
        auto& p = pg.panel (r, t, [six, sq] (Panel& p, int tab)
        {
            Host& h = p.h; if (! six) { if (tab == 0) modStrip (p); else if (tab == 1) macros (p, 60, 22); else keysTab (p, 35); return; }
            const Col m = col (T().muted); auto cap = [&] (float x, float y, const char* s) { p.note (R (x, y, 160, 14), s, m, 11); };
            switch (tab)
            {
                case 0: macros (p, 70, 27); break;
                case 1: keysTab (p, 36); break;
                case 2: p.lamp (17, 48, glob (uChordOn), sq); p.note (R (30, 40, 130, 16), "Chord player", col (T().text), 12, Just::centredLeft, 1); cap (176, 40, "Key"); p.menu (R (176, 56, 150, 21), glob (uKey), list (names::key)); cap (336, 40, "Mode"); p.menu (R (336, 56, 150, 21), glob (uMode), list (names::mode)); cap (176, 90, "Chord"); p.menu (R (176, 106, 150, 21), glob (uChord), list (names::chord)); cap (336, 90, "Voicing"); p.menu (R (336, 106, 150, 21), glob (uVoicing), list (names::voicing));
                    p.display (R (506, 40, 370, 96), [&h] (G& g, R r) { int o[7]; const int k = 60 + h.geti (glob (uKey)), n = ply::chordOf (h.st(), k, o); text (g, "The key " + noteName (k) + " plays", R (r.getX() + 8, r.getY() + 5, 200, 14), plex (11), col (kDark.muted)); keyboard (g, r.withTrimmedTop (24).reduced (6, 4), h, 48, 95); for (int i = 0; i < n; ++i) text (g, noteName (o[i]), R (r.getX() + 130 + 34.0f * (float) i, r.getY() + 5, 34, 14), plex (12, 1), col (kDark.fam[famSeq])); }).grid = false;
                    p.dial (glob (uStrum), 932, 70, 24, "Strum", sq); p.dial (glob (uChordSpread), 1020, 70, 24, "Spread", sq); p.dial (glob (uTilt), 1108, 70, 24, "Tilt", sq); p.dial (glob (uHuman), 1196, 70, 24, "Human", sq); break;
                case 3: p.lamp (17, 48, glob (uArpOn), sq); p.note (R (30, 40, 130, 16), "Arpeggiator", col (T().text), 12, Just::centredLeft, 1); cap (176, 40, "Order"); p.menu (R (176, 56, 150, 21), glob (uArpOrder), list (names::order)); cap (176, 90, "Rate"); p.menu (R (176, 106, 66, 21), glob (uArpRate), list (names::rate)).arrows = false; p.seg (R (248, 106, 78, 21), glob (uArpFeel), { "S", "T", "D" }).fill = sq;
                    p.display (R (342, 41, 478, 88), [&h] (G& g, R r) { const auto& pt = h.st().pattern[(size_t) h.geti (glob (uPattern))]; const int n = juce::jlimit (1, 64, h.geti (glob (uArpSteps))); const float w = r.getWidth() / (float) n; for (int i = 0; i < n; ++i) { const auto& s = pt.step[(size_t) i]; const bool nowS = h.sounding && h.v.arpStep == i; if (s.rest) { g.setColour (col (kDark.muted)); g.fillRect (R (r.getX() + w * ((float) i + 0.3f), r.getCentreY(), w * 0.4f, 1)); continue; } const float v = (float) s.velocity / 127.0f; g.setColour (nowS ? col (kDark.value) : col (kDark.fam[famSeq], s.note >= 0 ? 0.9f : 0.5f)); const float y = r.getBottom() - 4 - v * (r.getHeight() - 10); g.fillRect (R (r.getX() + w * (float) i + 1, y, juce::jmax (1.0f, (w - 2) * juce::jmin (1.0f, (float) s.length / 100.0f)), r.getBottom() - 4 - y)); } });
                    p.dial (glob (uArpSteps), 868, 70, 24, "Steps", sq); p.dial (glob (uArpOct), 950, 70, 24, "Octaves", sq); p.dial (glob (uArpGate), 1032, 70, 24, "Gate", sq); p.dial (glob (uArpSwing), 1114, 70, 24, "Swing", sq); p.toggle (R (1182, 56, 70, 22), "Latch", glob (uLatch)); p.toggle (R (1182, 84, 70, 22), "Retrig", glob (uRetrig)); break;
                case 4: p.lamp (17, 48, glob (uStutOn), sq); p.note (R (30, 40, 130, 16), "Stutter", col (T().text), 12, Just::centredLeft, 1); { cap (176, 40, "Key"); auto& k = p.add<Quiet> (R (176, 54, 104, 34), glob (uStutKey), "hold to stutter", sq); k.fmt = [] (float v) { return noteName (juce::roundToInt (v)); }; k.last = true; } cap (288, 40, "Grid"); p.menu (R (288, 56, 104, 21), glob (uStutGrid), list (names::rate)); { auto& k = p.add<Quiet> (R (176, 98, 104, 34), glob (uStutBars), "bars", sq); k.last = true; } p.toggle (R (288, 106, 104, 22), "Next beat", glob (uStutNext));
                    p.display (R (418, 39, 476, 92), [&h] (G& g, R r) { static const char* const ln[] = { "Repeat", "Reverse", "Tape stop", "Freeze", "Silence" }; for (int l = 0; l < 5; ++l) { const float y = r.getY() + r.getHeight() * (float) l / 5; text (g, ln[l], R (r.getX() + 4, y, 50, r.getHeight() / 5), plex (10), col (kDark.muted)); } const auto& s = h.st(); const float x0 = r.getX() + 52, w = (r.getWidth() - 54) / juce::jmax ((double) 1.0f, (float) h.geti (glob (uStutBars)) * 4 / md::rateBeats (h.geti (glob (uStutGrid)))); for (int i = 0; i < s.nStutter; ++i) { const auto& b = s.stutter[(size_t) i]; g.setColour (col (kDark.fam[famSeq], 0.8f)); g.fillRect (R (x0 + w * b.start, r.getY() + r.getHeight() * b.lane / 5 + 2, juce::jmax (2.0f, w * b.len - 1), r.getHeight() / 5 - 4)); } if (h.v.stutPos >= 0 && h.sounding) { g.setColour (col (kDark.value)); g.fillRect (R (x0 + h.v.stutPos * (r.getWidth() - 54), r.getY(), 1.2f, r.getHeight())); } }).grid = false;
                    p.dial (glob (uStutTone), 1010, 70, 21, "Tone", sq); p.dial (glob (uStutFade), 1076, 70, 21, "Fade", sq); p.dial (glob (uStutStop), 1142, 70, 21, "Stop", sq); p.dial (glob (uStutMix), 1208, 70, 21, "Mix", sq); break;
                default: { cap (14, 40, "Play"); p.seg (R (14, 56, 250, 21), glob (uPoly), list (names::poly)); cap (14, 90, "When full, stop"); p.seg (R (14, 106, 250, 21), glob (uSteal), list (names::steal)); p.quiet (R (284, 52, 220, 34), { { glob (uVoices), "Voices" }, { glob (uBendUp), "Bend range" } }, col (T().value)); cap (290, 90, "Same note"); p.menu (R (290, 106, 212, 21), glob (uSameNote), list (names::same));
                    p.display (R (530, 41, 250, 88), [&h] (G& g, R r) { const int n = juce::jlimit (1, 32, h.geti (glob (uVoices))), v = h.sounding ? h.v.voices : 0; text (g, Str (v) + " of " + Str (n) + " voices sound", R (r.getX() + 8, r.getY() + 5, 220, 14), plex (11), col (kDark.muted)); const float w = (r.getWidth() - 16) / 16; for (int i = 0; i < n; ++i) { const R c (r.getX() + 8 + w * (float) (i % 16), r.getY() + 28 + 26.0f * (float) (i / 16), w - 3, 20); g.setColour (i < v ? col (kDark.accent) : col (kDark.line)); g.fillRect (c); } }).grid = false;
                    p.dial (glob (uGlide), 846, 70, 24, "Glide", col (T().value)); p.dial (glob (uDrift), 942, 70, 24, "Drift", col (T().value)); p.dial (glob (uSpread), 1038, 70, 24, "Spread", col (T().value)); p.dial (glob (uA4), 1134, 70, 24, "Tuning", col (T().value)); }
            }
        }); p.cur = openTab;
        if (! six) { auto place = [&p] (int t) { p.setBounds (t == 0 ? juce::Rectangle<int> (8, 720, 1264, 78) : juce::Rectangle<int> (8, 678, 1264, 120)); p.toFront (false); }; p.onTab = place; place (openTab); }
        return p;
    }
}
