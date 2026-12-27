#include "CabalLook.h"
#include "CabalSparks.h"
#include "CabalEditor.h"
#include "CabalModules.h"
#include "CabalFonts.h"
#include "GrimoireFonts.h"
#include "SkMotion.h"
#include <map>
#include <unordered_map>
#include <tuple>

namespace cnc::ui
{
    //========================================================================== tokens
    static const Theme* now = &kDark;
    const Theme& T() { return *now; }
    const Theme& Scr() { return now == &kLight ? kSlate : kDark; }
    void setLight (bool l) { now = l ? &kLight : &kDark; }
    static juce::File lightFile() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AudioSummoner").getChildFile ("light-mode.txt"); }
    bool savedLight() { return lightFile().loadFileAsString().contains ("light=1"); }
    void saveLight (bool l) { const auto f = lightFile(); f.getParentDirectory().createDirectory(); f.replaceWithText (l ? "light=1\n" : "light=0\n"); }
    static juce::File openFile() { return lightFile().getSiblingFile ("cabal-window.txt"); }
    int savedOpen() { const auto s = openFile().loadFileAsString(); return s.contains ("open=") ? juce::jlimit (-1, 2, s.fromFirstOccurrenceOf ("open=", false, false).getIntValue()) : -1; }
    void saveOpen (int m) { const auto f = openFile(); f.getParentDirectory().createDirectory(); f.replaceWithText ("open=" + Str (m) + "\n"); }
    static float lumOf (Col c) { auto f = [] (float x) { return x <= 0.03928f ? x / 12.92f : std::pow ((x + 0.055f) / 1.055f, 2.4f); }; return 0.2126f * f (c.getFloatRed()) + 0.7152f * f (c.getFloatGreen()) + 0.0722f * f (c.getFloatBlue()); }
    Col inkOn (Col fill) { return lumOf (fill) > 0.18f ? col (0x0c0d0e) : col (0xfbf8ef); }
    static int famOf (int s) { return familyOf (s); }
    Col srcCol (int s, bool page)
    {
        const Theme& t = page ? T() : kDark; if (s >= mPlant1) return col (&t == &kLight ? 0x3f8a3a : 0x86d26a); if (s >= mLayer1 && s < mMacro1) return col (t.slot[s - mLayer1]); return col (t.fam[famOf (s)]);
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
        if (s < mFlyAngle) return "Gesture " + Str (s - mGest1 + 1);
        if (s >= mPlant1) return "Plant " + Str (s - mPlant1 + 1);
        static const char* const fl[] = { "Flight angle", "Flight distance", "Flight speed", "Flight closeness" }; return fl[juce::jmin (3, s - mFlyAngle)];
    }
    Str srcShort (int s)
    {
        static const char* const pl[] = { "", "VEL", "KEY", "AT", "SLD", "MW" };
        if (s <= mWheel) return pl[juce::jmax (0, s)];
        if (s < mLfo1) return "ENV" + Str (s - mEnv1 + 1);
        if (s < mRnd1) return "LFO" + Str (s - mLfo1 + 1);
        if (s < mSeq1) return "RND" + Str (s - mRnd1 + 1);
        if (s < mLayer1) return "SEQ" + Str (s - mSeq1 + 1);
        if (s < mMacro1) return "L" + Str (s - mLayer1 + 1);
        if (s < mGest1) return "M" + Str (s - mMacro1 + 1);
        if (s < mFlyAngle) return "G" + Str (s - mGest1 + 1);
        if (s >= mPlant1) return "PL" + Str (s - mPlant1 + 1);
        static const char* const fl[] = { "ANG", "DIST", "SPD", "NEAR" }; return fl[juce::jmin (3, s - mFlyAngle)];
    }
    // Everything kept between frames that holds a JUCE picture or face lives here and goes when JUCE shuts down. As function statics they went when
    // Windows unloaded the plugin, under its loader lock, where releasing Direct2D can hang: the host then stayed in the background after it closed.
    // Words are laid out once and kept: the same few hundred are drawn again in every frame.
    struct Word { Str s; float h, kern, w, tall; const void* face; int just; bool operator== (const Word& o) const { return h == o.h && w == o.w && tall == o.tall && kern == o.kern && face == o.face && just == o.just && s == o.s; } };
    struct WordHash { size_t operator() (const Word& k) const { size_t x = k.s.hash(); auto mix = [&x] (float v) { x = x * 1000003u + (size_t) (std::int64_t) (v * 64); }; mix (k.h); mix (k.w); mix (k.tall); mix (k.kern); return x * 31 + (size_t) k.just + ((size_t) k.face >> 4); } };
    static Word word (const Str& s, const juce::Font& f, float w, float h, int j) { return { s, f.getHeight(), f.getExtraKerningFactor(), w, h, f.getTypefacePtr().get(), j }; }
    namespace
    {
        struct Kept : juce::DeletedAtShutdown
        {
            juce::Typeface::Ptr sans[3], mono, fell, serif, book, bookItalic;
            std::unordered_map<Word, float, WordHash> known; std::unordered_map<Word, juce::GlyphArrangement, WordHash> laid;
            std::map<std::tuple<std::uint32_t, int, int, bool>, std::array<juce::Image, 4>> rims; std::map<std::tuple<int, int, int, int, int, std::uint32_t, std::uint32_t, bool>, juce::Image> stamps; std::map<std::pair<std::uint32_t, int>, juce::Image> halos;
            static inline Kept* one = nullptr;      // a bare pointer: nothing to destroy at unload
            static Kept& get() { if (one == nullptr) one = new Kept(); return *one; }
            ~Kept() override { one = nullptr; }
        };
        const juce::Typeface::Ptr& lazyFace (juce::Typeface::Ptr& f, const char* data, int size) { if (f == nullptr) f = juce::Typeface::createSystemTypefaceFor (data, (size_t) size); return f; }
    }
    static juce::Font book (float px)
    {
        return juce::Font (juce::FontOptions (lazyFace (Kept::get().book, CabalFonts::CormorantGaramondSemiBold_ttf, CabalFonts::CormorantGaramondSemiBold_ttfSize)).withPointHeight (px));
    }
    juce::Font plex (float px, int w)
    {
        if (engraved && grimoire()) return book (juce::jmax (11.0f, px) * 1.14f);
        using namespace CabalFonts;
        const int i = juce::jlimit (0, 2, w); const char* const data[3] = { IBMPlexSansCondensedRegular_ttf, IBMPlexSansCondensedMedium_ttf, IBMPlexSansCondensedSemiBold_ttf }; const int size[3] = { IBMPlexSansCondensedRegular_ttfSize, IBMPlexSansCondensedMedium_ttfSize, IBMPlexSansCondensedSemiBold_ttfSize };
        return juce::Font (juce::FontOptions (lazyFace (Kept::get().sans[i], data[i], size[i])).withPointHeight (juce::jmax (11.0f, px)));      // nothing smaller than 11
    }
    juce::Font mono (float px) { if (engraved && grimoire()) return book (px * 1.2f); return juce::Font (juce::FontOptions (lazyFace (Kept::get().mono, CabalFonts::IBMPlexMonoMedium_ttf, CabalFonts::IBMPlexMonoMedium_ttfSize)).withPointHeight (px)).withExtraKerningFactor (-0.03f); }
    juce::Font fell (float px) { if (engraved && grimoire()) return book (px * 1.12f); return juce::Font (juce::FontOptions (lazyFace (Kept::get().fell, GrimoireFonts::IMFellEnglishSC_ttf, GrimoireFonts::IMFellEnglishSC_ttfSize)).withPointHeight (px)); }

    juce::Font fellItalic (float px)
    {
        if (engraved && grimoire()) return juce::Font (juce::FontOptions (lazyFace (Kept::get().bookItalic, CabalFonts::CormorantGaramondMediumItalic_ttf, CabalFonts::CormorantGaramondMediumItalic_ttfSize)).withPointHeight (px * 1.1f));
        static juce::Typeface::Ptr f; if (f == nullptr) f = juce::Typeface::createSystemTypefaceFor (GrimoireFonts::IMFellEnglishItalic_ttf, (size_t) GrimoireFonts::IMFellEnglishItalic_ttfSize);
        return juce::Font (juce::FontOptions (f).withPointHeight (px));
    }
    juce::Font serif (float px)                                                             // the number inside a dial, as in every Rite
    {
        return juce::Font (juce::FontOptions (lazyFace (Kept::get().serif, GrimoireFonts::SpectralMedium_ttf, GrimoireFonts::SpectralMedium_ttfSize)).withPointHeight (px));
    }
    juce::Font named (const Str& s, float room, float px) { auto f = fell (px).withExtraKerningFactor (0.13f); while (px > 8.5f && juce::GlyphArrangement::getStringWidth (f, s) > room - 2) { px -= 0.25f; f = fell (px).withExtraKerningFactor (0.02f); } return f; }      // the old-style lettering of a control's name, as large as fits
    //========================================================================== drawing
    void (*textCheck) (const char*, const Str&, float, float) = nullptr;
    bool (*textHook) (G&, const Str&, R, const juce::Font&, Col, Just) = nullptr;
    float wide (const Str& s, const juce::Font& f) { auto& known = Kept::get().known; if (known.size() > 4000) known.clear(); const auto k = word (s, f, 0, 0, 0); if (const auto i = known.find (k); i != known.end()) return i->second; return known[k] = juce::GlyphArrangement::getStringWidth (f, s); }
    void snug (const Str& s, const juce::Font& f, float box) { if (textCheck != nullptr && s.isNotEmpty()) if (const float n = wide (s, f); n + 8 > box) textCheck ("TIGHT", s, n, box); }
    void text (G& g, const Str& s, R r, const juce::Font& f, Col c, Just j) { if (s.isEmpty() || (textHook != nullptr && textHook (g, s, r, f, c, j))) return; if (textCheck != nullptr) if (const float n = wide (s, f); n > r.getWidth() + 0.6f) textCheck ("CUT", s, n, r.getWidth()); 
        if (! g.clipRegionIntersects (r.getSmallestIntegerContainer())) return; auto& laid = Kept::get().laid; if (laid.size() > 2500) laid.clear(); const auto k = word (s, f, r.getWidth(), r.getHeight(), j.getFlags()); auto i = laid.find (k);
        if (i == laid.end()) { juce::GlyphArrangement a; a.addCurtailedLineOfText (f, s, 0, 0, r.getWidth(), true); a.justifyGlyphs (0, a.getNumGlyphs(), 0, 0, r.getWidth(), r.getHeight(), j); i = laid.emplace (k, std::move (a)).first; } g.setFont (f); g.setColour (c); i->second.draw (g, juce::AffineTransform::translation (r.getX(), r.getY()));
    }
    juce::Path tile (R r, float c) { juce::Path p; p.addRoundedRectangle (r, c); return p; }
    //========================================================================== surfaces
    // The family's own material (Rite 2.0: Trim, Tank): flat slate, one thin line round it, round corners; parchment in the light theme. What is chosen is a lit outline.
    static bool day() { return &T() == &kLight; }
    static float pixels (G& g) { return g.getInternalContext().getPhysicalPixelScaleFactor(); }
    // A display's rim: its corners are pictures made once, its sides plain bars. At other scales than 1, 2, 3 it is drawn in full.
    static bool rim (G& g, R r, float cr, Col around)
    {
        const float z = pixels (g); const int S = (int) std::ceil (cr) + 4; auto even = [] (float v) { return std::abs (v - std::round (v)) < 1.0e-3f; }; if (! even (z) || z < 0.9f || ! even (r.getX()) || ! even (r.getY()) || ! even (r.getWidth()) || ! even (r.getHeight()) || r.getWidth() < (float) (2 * S) || r.getHeight() < (float) (2 * S)) return false;
        auto& made = Kept::get().rims; if (made.size() > 60) made.clear(); const int Z = juce::roundToInt (z); auto& m = made[{ around.getARGB(), juce::roundToInt (cr * 8), Z, day() }]; const float w = (float) S;
        if (m[0].isNull()) for (int i = 0; i < 4; ++i) { m[(size_t) i] = juce::Image (juce::Image::ARGB, S * Z, S * Z, true); G q (m[(size_t) i]); q.addTransform (juce::AffineTransform::translation (i & 1 ? w - 96 : 0.0f, i & 2 ? w - 96 : 0.0f).scaled (z)); face (q, R (0, 0, 96, 96), Face::glass, cr, {}, around, -1); }
        for (int i = 0; i < 4; ++i) { const P2 c (i & 1 ? r.getRight() - w : r.getX(), i & 2 ? r.getBottom() - w : r.getY()); if (g.clipRegionIntersects (R (c.x, c.y, w, w).toNearestInt())) { g.setOpacity (1); g.drawImageTransformed (m[(size_t) i], juce::AffineTransform::scale (1 / z).translated (c.x, c.y)); } }
        const float W = r.getWidth() - 2 * w, H = r.getHeight() - 2 * w; auto bars = [&] (float from, float to) { const float t = to - from; g.fillRect (R (r.getX() + w, r.getY() + from, W, t)); g.fillRect (R (r.getX() + w, r.getBottom() - to, W, t)); g.fillRect (R (r.getX() + from, r.getY() + w, t, H)); g.fillRect (R (r.getRight() - to, r.getY() + w, t, H)); };
        g.setColour (juce::Colours::black.withAlpha (0.35f)); bars (0.6f, 2.2f); g.setColour (col (day() ? T().line2 : T().panelLine)); bars (0, 0.75f); return true;
    }
    // A small panel, tray or button: one picture for each size and colour. The soft edge of a large panel: four corners and four bars.
    juce::Path cut (R r, float c)
    {
        c = juce::jmin (c, r.getHeight() * 0.5f, r.getWidth() * 0.5f); juce::Path p; p.startNewSubPath (r.getX() + c, r.getY()); p.lineTo (r.getRight() - c, r.getY()); p.lineTo (r.getRight(), r.getY() + c); p.lineTo (r.getRight(), r.getBottom() - c);
        p.lineTo (r.getRight() - c, r.getBottom()); p.lineTo (r.getX() + c, r.getBottom()); p.lineTo (r.getX(), r.getBottom() - c); p.lineTo (r.getX(), r.getY() + c); p.closeSubPath(); return p;
    }
    void hollowDiamond (G& g, P2 c, float r, Col k)
    {
        juce::Path p; p.addQuadrilateral (c.x, c.y - r, c.x + r, c.y, c.x, c.y + r, c.x - r, c.y); g.setColour (col (T().bg)); g.fillPath (p); g.setColour (k); g.strokePath (p, juce::PathStrokeType (1.0f)); g.fillEllipse (R (2.4f, 2.4f).withCentre (c));
    }
    void gilt (G& g, R r, float cr, float inset, float arm, float alpha)
    {
        const float ri = juce::jmax (3.0f, cr - inset); const Col k = col (T().gold, alpha);
        if (grimoire())
        {
            g.setColour (col (T().gold, 0.22f)); g.strokePath (cut (r.reduced (juce::jmin (inset, 5.0f) + 0.5f), 7), juce::PathStrokeType (1.0f));
            for (float y : { r.getY() + 0.5f, r.getBottom() - 0.5f }) hollowDiamond (g, { r.getCentreX(), y }, 4.5f, col (T().gold, 0.8f));
            return;
        }
        for (int c = 0; c < 4; ++c)
        {
            const float sx = c & 1 ? -1.0f : 1.0f, sy = c & 2 ? -1.0f : 1.0f, ax = (c & 1 ? r.getRight() : r.getX()) + sx * inset, ay = (c & 2 ? r.getBottom() : r.getY()) + sy * inset;
            juce::Path p; p.startNewSubPath (ax, ay + sy * (ri + arm)); p.lineTo (ax, ay + sy * ri); p.quadraticTo (ax, ay, ax + sx * ri, ay); p.lineTo (ax + sx * (ri + arm), ay);
            g.setColour (k); g.strokePath (p, juce::PathStrokeType (1.5f)); const float m = ri * 0.29f + 2.6f; diamond (g, { ax + sx * m, ay + sy * m }, 2.8f, k, k);
        }
    }
    void diamondRule (G& g, float x0, float x1, float y, float alpha)
    {
        const float mid = (x0 + x1) * 0.5f; const Col k = col (T().gold, alpha); g.setColour (k); g.fillRect (R (x0, y - 0.5f, mid - 8 - x0, 1)); g.fillRect (R (mid + 8, y - 0.5f, x1 - mid - 8, 1)); diamond (g, { mid, y }, 3.6f, k, k);
    }
    void star4 (G& g, P2 c, float r, Col col_)
    {
        const float k = r * 0.24f; juce::Path p; p.startNewSubPath (c.x, c.y - r); for (auto v : { P2 (k, -k), P2 (r, 0), P2 (k, k), P2 (0, r), P2 (-k, k), P2 (-r, 0), P2 (-k, -k) }) p.lineTo (c.x + v.x, c.y + v.y); p.closeSubPath(); g.setColour (col_); g.fillPath (p);
    }
    void seal (G& g, P2 c, float rad)
    {
        const bool dk = &T() == &kDark; const Col grey = col (dk ? 0x6d625c : 0x3a2f2a), orange = col (0xdd6030); const float k = rad / 427.0f, tau = 6.2831853f;
        auto at = [&] (float rr, float a) { return P2 (c.x + std::cos (a) * rr * k, c.y + std::sin (a) * rr * k); };
        g.setColour (col (dk ? 0x130f10 : 0xfbf6ec)); g.fillEllipse (R (2 * rad + 3, 2 * rad + 3).withCentre (c));
        g.setColour (grey); g.drawEllipse (R (2 * rad, 2 * rad).withCentre (c), 1.5f); g.drawEllipse (R (684 * k, 684 * k).withCentre (c), 1.1f);
        for (int i = 0; i < 18; ++i) { const float a = 0.2f + 0.349f * (float) i + 0.05f * std::sin (7.3f * (float) i); g.drawLine ({ at (342, a), at (427, a) }, 1.0f); }
        juce::Path star; for (int i = 0; i <= 5; ++i) { const auto v = at (235, -tau / 4 + (float) ((i * 2) % 5) * tau / 5); if (i == 0) star.startNewSubPath (v); else star.lineTo (v); }
        g.setColour (orange.withAlpha (0.9f)); g.strokePath (star, juce::PathStrokeType (juce::jmax (1.2f, rad * 0.05f)));
        juce::Path wave; for (int i = 0; i <= 120; ++i) { const float a = (float) i / 120 * tau; const auto v = at (282 + 9 * std::sin (3 * a + 1.1f) + 6 * std::sin (7 * a), a); if (i == 0) wave.startNewSubPath (v); else wave.lineTo (v); }
        g.setColour (orange); g.strokePath (wave, juce::PathStrokeType (juce::jmax (1.0f, rad * 0.045f)));
        const float er = juce::jmax (1.0f, rad * 0.05f);
        for (int i = 0; i < 7; ++i) { const float a = -tau / 4 + (float) i * tau / 7 + 0.45f; const auto p = at (284, a); for (float s : { -1.0f, 1.0f }) g.fillEllipse (R (2 * er, 2 * er).withCentre ({ p.x - s * std::sin (a) * rad * 0.062f, p.y + s * std::cos (a) * rad * 0.062f })); }
    }
    static bool stamp (G& g, R r, Face f, float cr, Col body, Col around)
    {
        const float z = pixels (g); const int Z = juce::roundToInt (z); auto even = [] (float v) { return std::abs (v - std::round (v)) < 1.0e-3f; }; if (! even (z) || Z < 1 || ! even (r.getX()) || ! even (r.getY()) || ! even (r.getWidth()) || ! even (r.getHeight()) || r.getWidth() * r.getHeight() > 20000 || r.isEmpty()) return false;
        auto& made = Kept::get().stamps; if (made.size() > 160) made.clear();
        const int w = juce::roundToInt (r.getWidth()), hh = juce::roundToInt (r.getHeight()); auto& m = made[{ w, hh, Z, (int) f, juce::roundToInt (cr * 8), body.getARGB(), around.getARGB(), day() }];
        if (m.isNull()) { m = juce::Image (juce::Image::ARGB, (w + 10) * Z, (hh + 11) * Z, true); G q (m); q.addTransform (juce::AffineTransform::translation (4, 4).scaled (z)); face (q, r.withZeroOrigin(), f, cr, body, around, -1); }
        g.setOpacity (1); g.drawImageTransformed (m, juce::AffineTransform::scale (1 / z).translated (r.getX() - 4, r.getY() - 4)); return true;
    }
    void face (G& g, R r, Face f, float cr, Col body, Col around, int rings)                // rings below 0: draw it in full, never from a kept picture
    {
        if (f == Face::glass && rings >= 0 && rim (g, r, cr, around)) return;
        if (f == Face::plate && (rings > 0 || rings == -2)) return;
        if (f != Face::glass && rings == 0 && stamp (g, r, f, cr, body, around)) return;
        g.setOpacity (1); const bool d = day(); const auto black = [] (float a) { return juce::Colours::black.withAlpha (a); };
        if (f == Face::glass)                                                               // round the display off, shade its rim, and a line round it
        {
            cr = juce::jmin (cr, r.getHeight() * 0.5f); juce::Path p; p.setUsingNonZeroWinding (false); p.addRectangle (r.expanded (0.3f)); p.addRoundedRectangle (r, cr); g.setColour (around); g.fillPath (p); g.setColour (black (0.35f)); g.drawRoundedRectangle (r.reduced (1.4f), cr, 1.6f);
            g.setColour (col (d ? T().line2 : T().panelLine)); g.drawRoundedRectangle (r.reduced (0.2f), cr, 1.1f); return;
        }
        // a toy: an ink edge all round, and cards and keys stand on a hard shadow of the same ink
        const bool stands = f == Face::plate || f == Face::key; const float lift = stands ? (f == Face::plate ? 3.5f : 2.5f) : 0.0f; const R q = r.withTrimmedBottom (lift);
        cr = juce::jmin (q.getHeight() * 0.5f, f == Face::plate ? 12.0f : 8.0f);
        const Col fill = f == Face::tray || f == Face::down ? (d ? body.darker (0.12f) : body.darker (0.04f)) : body;
        const bool big = f == Face::plate && r.getWidth() > 220 && r.getHeight() > 90;
        if (! d)      // the grimoire: near-black panels with cut corners and a double gold frame
        {
            const float cc = juce::jmin (q.getHeight() * 0.3f, f == Face::plate ? 10.0f : 6.0f); const auto path = cut (q.reduced (0.5f), cc);
            if (f == Face::plate) { g.setColour (black (0.3f)); g.fillPath (cut (q.expanded (1).translated (0, 2), cc + 1)); }
            g.setColour (f == Face::plate && body == col (T().panel) ? col (T().panel, 0.96f) : fill); g.fillPath (path);
            g.setColour (col (T().gold, f == Face::plate ? 0.55f : f == Face::key ? 0.6f : 0.32f)); g.strokePath (path, juce::PathStrokeType (1.0f));
            if (big) gilt (g, q, cr, 4, 0);
            return;
        }
        if (stands) { g.setColour (inkEdge()); g.fillRoundedRectangle (r.withTrimmedTop (lift), cr); }
        g.setColour (fill); g.fillRoundedRectangle (q, cr); g.setColour (inkEdge (stands ? 1.0f : 0.75f)); g.drawRoundedRectangle (q.reduced (0.8f), cr, stands ? 1.8f : 1.4f);
        if (big) gilt (g, q, cr, 5, 11);
    }
    Col inkEdge (float alpha) { return col (day() ? 0x2b2018u : 0x060405u, alpha); }
    static float pill (R r) { return juce::jmin (r.getHeight() * 0.5f, kBtn); }
    Col keyFill (bool hot, bool down) { return col (day() ? (down ? 0xeadfc2u : hot ? 0xffffffu : 0xfdf9efu) : (down ? 0x0c0e0du : hot ? 0x23261fu : 0x141614u)); }
    Col quietInk() { return day() ? col (T().muted) : col (T().muted).interpolatedWith (col (T().text), 0.25f); }      // a segment or tab that is not chosen
    // the one toy key: its shadow, its face (which goes down onto the shadow when pressed) and its ink edge. Gives the face, for what is written on it
    static R toy (G& g, R r, Col fill, bool down, float alpha = 1)
    {
        const float lift = r.getHeight() < 19 ? 1.6f : 2.6f, sink = down ? lift - 0.8f : 0.0f, cr = juce::jmin (r.getHeight() * 0.5f, 8.0f); const R q = r.withTrimmedBottom (lift).translated (0, sink);
        if (! day()) { const auto p = cut (q.reduced (0.5f), juce::jmin (q.getHeight() * 0.3f, 6.0f)); g.setColour (fill); g.fillPath (p); g.setColour (col (T().gold, 0.65f * alpha)); g.strokePath (p, juce::PathStrokeType (1.0f)); return q; }
        g.setColour (inkEdge (alpha)); g.fillRoundedRectangle (r.withTrimmedTop (lift), cr); g.setColour (fill); g.fillRoundedRectangle (q, cr); g.setColour (inkEdge (alpha)); g.drawRoundedRectangle (q.reduced (0.7f), cr, 1.5f); return q;
    }
    void flatKey (G& g, R r, bool hot, bool down, float alpha) { toy (g, r, keyFill (hot, down).withMultipliedAlpha (alpha), down, alpha); }
    void chosen (G& g, R r, Col c) { g.setColour (c.withAlpha (day() ? 0.16f : 0.15f)); g.fillRoundedRectangle (r, pill (r)); g.setColour (c.withAlpha (0.9f)); g.drawRoundedRectangle (r.reduced (0.6f), pill (r), 1.2f); }
    void flatOn (G& g, R r, Col c, bool hot, bool down)
    {
        g.setColour (day() ? col (down ? T().tabClosed : T().panel) : keyFill (false, down)); g.fillRoundedRectangle (r, pill (r)); chosen (g, r, c); if (hot) { g.setColour (c.withAlpha (0.10f)); g.fillRoundedRectangle (r, pill (r)); }
    }
    static bool plain (Col c) { return c.isTransparent() || c.getSaturation() < 0.15f || (day() && c.getPerceivedBrightness() < 0.2f); }      // a neutral: the accent stands in for it
    Col tabCol (const Panel& p, int i) { if (! juce::isPositiveAndBelow (i, (int) p.tabs.size())) return col (T().accent); const auto& t = p.tabs[(size_t) i]; const Col c = t.source > 0 ? srcCol (t.source) : t.colour; return plain (c) || c == col (T().accent) ? tabAccent (p.h, p.h.page) : c; }      // plain ember: the tab's own colour
    Col tinted (std::uint32_t v) { Col c = col (v); if (&T() == &kLight) while (lumOf (c) > 0.2f) c = c.darker (0.06f); return c; }
    Col engineAccent (const Host& h, int l) { const int e = Host::isInput (l) ? (int) kEngines : h.engineOf (l); return e < kEngines ? tinted (kEngineTint[e]) : col (T().accent); }
    Col tabAccent (const Host& h, int page) { return page == 0 ? engineAccent (h, h.layer) : page == kMain ? col (T().accent) : tinted (kPageTint[page]); }
    Col accentOf (const juce::Component& c, const Host& h) { if (auto* p = c.findParentComponentOfClass<Panel>()) return tabCol (*p, p->cur); return tabAccent (h, h.page); }
    Col litCol (Col fill, const juce::Component* in) { if (fill != col (T().sel)) return fill; const auto* p = in != nullptr ? in->findParentComponentOfClass<Panel>() : nullptr; return p != nullptr ? tabCol (*p, p->cur) : col (T().accent); }      // a chosen thing takes the colour of the section it is in
    Col litInk (Col) { return day() ? col (T().text) : col (0xfbf5ec); }
    void corners (G& g, R r, float c, Col k) { face (g, r, Face::glass, c, {}, k); }
    //========================================================================== small curves as light
    void Glim::take (const juce::Path& path)                                                // the line as 160 points, evenly spaced along it
    {
        n = 0; const float all = path.getLength(); if (all < 2) return; juce::PathFlatteningIterator i (path, {}, 0.4f); float done = 0, next = 0; const float step = all / 159.0f; while (i.next() && n < 160) { const P2 a (i.x1, i.y1), b (i.x2, i.y2); const float l = a.getDistanceFrom (b); if (l < 1.0e-4f) continue; while (next <= done + l + 0.01f && n < 160) { p[(size_t) n++] = a + (b - a) * juce::jlimit (0.0f, 1.0f, (next - done) / l); next += step; } done += l; }
    }
    void Glim::curve (Host& h, G& g, R whole, R r, Col c, float base, float rest, const P2* at, int points, bool ends, const std::function<void (G&)>& still)
    {
        const auto& t = of (c); L.owner (&h); std::uint64_t k = T().inset ^ (mark << 24); auto mix = [&k] (float f) { std::uint32_t u; std::memcpy (&u, &f, 4); k = (k ^ u) * 1099511628211ull; }; for (int i = 0; i < n; i += 3) mix (p[(size_t) i].y + p[(size_t) i].x * 7); mix (rest);
        if (L.begin (g, whole, h.beat, k, still, 0.40f, 0.5f))
        {
            const float dt = L.dt(), fall = std::exp (-dt * 3.2f); for (auto& x : heat) x *= fall; flash *= std::exp (-dt * 3.5f); const bool on = points > 0;
            if (on && n > 1)                                                               // the newest note's point heats the line it runs over; a jump back is a new note or a new turn
            {
                const float x = at[0].x, from = was; was = x; auto warm = [&] (float a, float b) { for (int i = 0; i < n; ++i) if (p[(size_t) i].x >= a - 1 && p[(size_t) i].x <= b + 1) heat[(size_t) i] = 1; }; if (sways) { if (from >= 0) warm (juce::jmin (from, x), juce::jmax (from, x)); } else if (from < 0) flash = 1; else if (x >= from - 0.5f) { if (x - from < r.getWidth() * 0.45f) warm (from, x); } else if (ends) { warm (from, r.getRight()); warm (r.getX(), x); } else { flash = 1; warm (r.getX(), x); }
            } else was = -1;
            if (n > 1)
            {
                std::array<P2, 160> o; std::array<float, 160> s; for (int i = 0; i < n; ++i) { o[(size_t) i] = { p[(size_t) i].x, base }; s[(size_t) i] = rest + 0.55f * heat[(size_t) i] + 0.35f * flash; } L.ribbon (p.data(), o.data(), n, t.deep, 0.035f * rest + 0.06f * flash, 0.004f);
                for (int i = 1; i < n; ++i) if (heat[(size_t) i] > 0.04f && i % 2 == 0) L.streak (p[(size_t) i].x, p[(size_t) i].y, base, t.main, 0.11f * heat[(size_t) i], 0, 1.6f); L.poly (p.data(), s.data(), n, t.main, 1.7f); for (int i = 0; i < n; ++i) s[(size_t) i] = 0.9f * heat[(size_t) i] * heat[(size_t) i] + 0.35f * flash; L.poly (p.data(), s.data(), n, t.hot, 1.2f);
            }
            for (int i = points; --i >= 0;) { L.point (at[i], i == 0 ? 5.0f : 3.0f, t.main, i == 0 ? 0.8f : 0.35f); L.point (at[i], i == 0 ? 2.0f : 1.4f, t.hot, i == 0 ? 1.6f : 0.7f); }
        }
        L.show (g);
    }
    //========================================================================== traces as light
    int trace (P2* o, const float* y, int n, R r, float lo, float hi) { for (int i = 0; i < n; ++i) o[i] = { r.getX() + r.getWidth() * (float) i / (float) juce::jmax (1, n - 1), r.getBottom() - juce::jlimit (0.0f, 1.0f, (y[i] - lo) / (hi - lo)) * r.getHeight() }; return n; }
    void glow (Light& L, const P2* p, int n, const Tint& t, float base, float s, float fill, float w)
    {
        if (n < 2) return; std::array<P2, 320> o; n = juce::jmin (n, (int) o.size()); if (fill > 0) { for (int i = 0; i < n; ++i) o[(size_t) i] = { p[i].x, base }; L.ribbon (p, o.data(), n, t.deep, fill, fill * 0.12f); }
        L.poly (p, n, t.main, s, w); L.poly (p, n, t.hot, s * 0.35f, w * 0.6f);
    }
    void spark (Light& L, P2 p, const Tint& t, float s) { L.point (p, 5, t.main, 0.8f * s); L.point (p, 2, t.hot, 1.5f * s); }
    std::uint64_t stir (std::uint64_t k, float v) { std::uint32_t u; std::memcpy (&u, &v, 4); return (k ^ u) * 1099511628211ull; }
    Display& lightBox (Display& d, KeyOf key, std::function<void (G&, R)> still, std::function<void (Light&, R)> strokes, std::function<void (G&, R)> words, float trail, float after)
    {
        struct Lit { Light L; std::uint64_t seen = 0; }; auto S = std::make_shared<Lit>(); auto* h = &d.h; S->L.owner (h); d.lit = true; auto* dp = &d;
        d.draw = [S, h, dp, key, still, strokes, words, trail, after] (G& g, R r)
        {
            const auto k = key ? key() : 0; S->seen = k; if (S->L.begin (g, r, h->beat, k * 31 + T().inset, [&] (G& q) { plate (q, r, dp->grid); if (still) still (q, r); }, trail, after)) strokes (S->L, r); S->L.show (g); if (words) words (g, r);
        };
        d.liveWhen = [S, key] { return S->L.busy() || (key && key() != S->seen); }; return d;      // a changed setting is drawn at once, and an afterglow to its end
    }
    juce::StringArray wrapped (const Str& s, const juce::Font& f, float w)
    {
        juce::StringArray in, out; in.addTokens (s, " ", ""); Str line; for (const auto& q : in) { const Str next = line.isEmpty() ? q : line + " " + q; if (line.isNotEmpty() && wide (next, f) > w) { out.add (line); line = q; } else line = next; } if (line.isNotEmpty()) out.add (line); return out;
    }
    float headLine (G& g, R r, const Str& name, const Str& live, Col k)
    {
        const auto f = mono (11), n = plex (11.5f, 1); const R q (r.getX() + 10, r.getY() + 5, r.getWidth() - 20, 15); const float w = live.isEmpty() ? 0.0f : juce::jmin (q.getWidth(), wide (live, f) + 1); if (w > 0) text (g, live, q.withLeft (q.getRight() - w), f, k, Just::centredRight); if (name.isNotEmpty() && q.getWidth() - w > 24) text (g, name, q.withTrimmedRight (w > 0 ? w + 8 : 0), n, col (Scr().text2)); return q.getBottom();
    }
    void plate (G& g, R r, bool grid)
    {
        g.setColour (col (T().inset)); g.fillRect (r);
        if (grid) { g.setColour (juce::Colours::white.withAlpha (0.04f)); for (int i = 1; i < 8; ++i) g.fillRect (R (std::round (r.getX() + r.getWidth() * (float) i / 8), r.getY(), 0.7f, r.getHeight())); for (int i = 1; i < 4; ++i) g.fillRect (R (r.getX(), std::round (r.getY() + r.getHeight() * (float) i / 4), r.getWidth(), 0.7f)); }
    }
    void halo (G& g, P2 p, float r, Col c, float s)
    {
        s *= c.getFloatAlpha(); if (s < 0.02f) return; const float z = juce::jmax (0.5f, g.getInternalContext().getPhysicalPixelScaleFactor()); const int n = juce::jmax (2, juce::roundToInt (r * z)); const auto rgb = c.getARGB() & 0xffffffu;
        auto& made = Kept::get().halos; if (made.size() > 400) made.clear(); auto& i = made[{ rgb, n }];      // one image for each colour and size: no gradient is worked out in a frame
        if (i.isNull()) { i = juce::Image (juce::Image::ARGB, 2 * n, 2 * n, true); juce::Graphics q (i); const float m = (float) n; const Col k (rgb | 0xff000000u); juce::ColourGradient f (k.withAlpha (0.55f), m, m, k.withAlpha (0.0f), 2 * m, m, true); f.addColour (0.45, k.withAlpha (0.20f)); q.setGradientFill (f); q.fillEllipse (0, 0, 2 * m, 2 * m); }
        g.setOpacity (juce::jmin (1.0f, s)); g.drawImageTransformed (i, juce::AffineTransform::scale (1 / z).translated ((std::round (p.x * z) - (float) n) / z, (std::round (p.y * z) - (float) n) / z));
    }
    void meterRow (G& g, R r, float level, Col c, int n, Col off)
    {
        const float w = r.getWidth() / (float) n; for (int i = 0; i < n; ++i) { const bool on = level * (float) n > (float) i + 0.35f; g.setColour (on ? c : off); g.fillRect (R (r.getX() + w * (float) i, r.getY(), w - 1, r.getHeight())); }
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
    void axisHz (G& g, R r, float lo, float hi) { for (float f : { 100.0f, 1000.0f, 10000.0f }) if (f > lo * 1.2f && f < hi * 0.9f) text (g, f >= 1000 ? Str ((int) (f / 1000)) + "k" : Str ((int) f), R (juce::jmin (r.getRight() - 28, r.getX() + r.getWidth() * hzX (f, lo, hi) - 12), r.getBottom() - 14, 24, 12), mono (9.5f), col (Scr().muted), Just::centred); }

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
    float Host::moved (int c) const { const auto& q = control (c); return sounding ? valueOf (q, normOf (q, get (c)) + v.live[(size_t) c]) : get (c); }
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
        if (! routable (dest)) { status = destName (dest) + " cannot be moved by a modulator."; return false; } int free = -1; for (int i = kRows; --i >= 0;) if (! st().row[(size_t) i].used()) free = i; if (free < 0) { status = "All 64 matrix rows are in use."; return false; }
        edit ([&] (State& s) { auto& r = s.row[(size_t) free]; r = Row {}; r.source = (std::int16_t) source; r.dest = (std::int16_t) dest; r.on = true; r.both = md::twoSided (source, s); int l = -1; if (dest < pFilters && dest % kLayerP < kDials) l = dest / kLayerP; else if (dest >= sLayers && dest < sFilters && (dest - sLayers) % kLayerS >= sOpt && (dest - sLayers) % kLayerS < sOpt + kOpts) l = (dest - sLayers) / kLayerS; if (l >= 0) r.engine = (std::int8_t) s.get (layerS (l, sEngine)); });
        change (pRows + free, amount); row = free; lastSrc = source; touched = dest; status = srcName (source) + " now moves " + destName (dest) + " by " + show (amount, "%", 0, true) + "."; remake(); return true;
    }
    void Host::setEngine (int l, int e)
    {
        if (e == engineOf (l)) return;
        edit ([&] (State& s) { s.set (layerS (l, sEngine), (float) e); for (int i = 0; i < kOpts; ++i) s.set (layerS (l, sOpt + i), 0); });
        if (e < kEngines) for (int d = 0; d < kDials; ++d) { const auto& i = dialInfo (e, d, 0); change (layerP (l, d), unwarp (i.def, i.lo, i.hi, i.centre)); }
        status = e < kEngines ? "Layer " + Str (l + 1) + " is now " + names::engine[e] + "." : "Layer " + Str (l + 1) + " is empty."; if (e < kEngines) audition(); remake();
    }
    int Host::newTie (int a, int b, int kind)
    {
        int t = -1; for (int i = kTies; --i >= 0;) { if (! st().tie[(size_t) i].used()) t = i; else if (st().tie[(size_t) i].from == a && st().tie[(size_t) i].to == b) { tie = i; remake(); return i; } }
        if (t < 0 || a == b) { status = "All 16 ties are in use."; return -1; }
        edit ([&] (State& s) { auto& x = s.tie[(size_t) t]; x.from = (std::int8_t) a; x.to = (std::int8_t) b; x.kind = (std::int8_t) kind; for (int k = 0; k < kTieS; ++k) s.set (tieS (t, k), control (tieS (t, k)).def); });
        born[(size_t) t] = nowMs(); for (int k : { yAmount, yTone }) change (tieP (t, k), control (tieP (t, k)).def); setTieKind (t, kind); change (tieP (t, yOn), 1); look (layer, t);
        status = "Tie " + Str (t + 1) + ": " + nodeName (a) + " to " + nodeName (b) + "."; return t;
    }
    void Host::setTieKind (int t, int kind)
    {
        change (tieP (t, yThresh), tieDialDefault (kind, 0));
        edit ([&] (State& s) { s.tie[(size_t) t].kind = (std::int8_t) kind; s.set (tieS (t, zDial4), tieDialDefault (kind, 1)); s.set (tieS (t, zOwn), kTieOwnDef[kind]); }); remake();
    }
    void Host::cutTie (int t) { cutTieWas = st().tie[(size_t) t]; cutAt = nowMs(); change (tieP (t, yOn), 0); edit ([&] (State& s) { s.tie[(size_t) t] = Tie {}; }); for (int i = 0; i < kTies; ++i) if (st().tie[(size_t) i].used()) { look (layer, i); return; } remake(); }

    bool Host::moves() { return sk::motion::on(); }
    // ---- a modulator dragged from a tab, a cell or a button onto a control
    static Ctl* ctlUnder (juce::Component* c) { for (; c != nullptr; c = c->getParentComponent()) if (auto* q = dynamic_cast<Ctl*> (c); q != nullptr && dynamic_cast<Panel*> (c) == nullptr) return q; return nullptr; }
    void Host::dragSource (juce::Component& by, const juce::MouseEvent& e, int s)
    {
        if (s <= 0 || (dragSrc == 0 && e.getDistanceFromDragStart() <= 5)) return; const auto spot = [this] { return R (100, 40).withCentre (dragAt.translated (36, 0)).expanded (4).toNearestInt(); };
        if (dragSrc == 0) root->repaint();      // the first step of a drag: all the places it can go light up
        if (dragSrc > 0) root->repaint (spot()); dragSrc = s; dragFrom = &by; dragMinus = e.mods.isAltDown(); dragAt = root->getLocalPoint (&by, e.position); auto* over = ctlUnder (root->getComponentAt (dragAt.toInt())); int d = over != nullptr && over != &by ? over->dropAt (over->getLocalPoint (root, dragAt)) : -1; const int fixed_ = d; if (d >= 0 && ! routable (d)) d = -1;
        if (over != dragOver.getComponent()) { root->repaint(); dragOver = over; dragHeld = 0; } dragDest = d; root->repaint (spot()); status = d >= 0 ? "Let go: " + srcName (s) + " will move " + destName (d) + (dragMinus ? " downwards." : ". Hold Alt for the other way.") : fixed_ >= 0 ? destName (fixed_) + " cannot be moved by a modulator." : srcName (s) + ": let go over a dial, a slider or a tie. Hold it over a tab or a page to open that.";
    }
    bool Host::dropSource (juce::Component&, const juce::MouseEvent& e)
    {
        if (dragSrc == 0) return false; const int s = dragSrc, d = dragDest; dragSrc = 0; dragDest = -1; dragOver = nullptr; dragFrom = nullptr; root->repaint(); if (d < 0) { status = "Nothing there takes a modulator."; return true; }
        for (int i = 0; i < kRows; ++i) if (const auto& r = st().row[(size_t) i]; r.used() && r.source == s && r.dest == d) { row = i; status = srcName (s) + " already moves " + destName (d) + ". Alt-drag the dial for its depth."; return true; } connect (s, d, e.mods.isAltDown() ? -35.0f : 35.0f); return true;
    }
    void Host::learn (int c)
    {
        bool took = false; edit ([&] (State& s) { for (auto& l : s.learn) if (l.dest >= 0 && l.cc < 0) l = State::Learn {}; for (auto& l : s.learn) if (l.dest < 0) { l = State::Learn {}; l.dest = (std::int16_t) c; took = true; break; } });      // one waits at a time
        status = took ? "Move a controller: it will move " + destName (c) + "." : "All 32 controllers are in use. Remove one on Forces."; remake();
    }

    //========================================================================== controls
    void Ctl::typeIn (R area, const Str& now_, std::function<Str (const Str&)> take)
    {
        box = std::make_unique<juce::TextEditor>(); box->setBounds (area.toNearestInt().expanded (0, 1).getIntersection (getLocalBounds())); box->setFont (plex (12, 1)); box->setJustification (Just::centred); box->setIndents (2, 1); box->setText (now_, false); addAndMakeVisible (*box); box->selectAll(); box->grabKeyboardFocus();
        auto close = [this] (bool back) { juce::Component::SafePointer<Ctl> s (this); juce::MessageManager::callAsync ([s, back] { if (s) { s->box.reset(); if (back && s->getWantsKeyboardFocus()) s->grabKeyboardFocus(); s->repaint(); } }); };
        box->onReturnKey = [this, close, take] { const Str wrong = take (box->getText()); if (wrong.isEmpty()) { close (true); return; } for (int id : { (int) juce::TextEditor::outlineColourId, (int) juce::TextEditor::focusedOutlineColourId }) box->setColour (id, col (T().mute)); box->repaint(); h.status = wrong; };
        box->onEscapeKey = [close] { close (true); }; box->onFocusLost = [close] { close (false); };
    }
    void Ctl::ctlMenu (int c, std::function<void (juce::PopupMenu&)> more)
    {
        static float held = 0; static bool full = false; juce::PopupMenu m; const auto& p = control (c); m.addSectionHeader (h.destName (c)); if (more) more (m); else m.addItem ("Back to default", [this, c] { h.change (c, control (c).def); h.remake(); });
        if (routable (c)) m.addItem ("Draw its movement on the timeline", [this, c]      // the first lane nothing uses yet, sent to this dial and opened under MAIN's timeline
        {
            int at = -1; for (int i = 0; i < 4 && at < 0; ++i) if (h.rowsFrom (mGest1 + i) == 0 && h.st().gesture.lane[(size_t) i].n == 0) at = i;
            if (at < 0) { h.status = "All four lanes are in use: clear one first, under View, Lanes."; return; }
            if (! h.connect (mGest1 + at, c)) return; h.p.desk.lane = 3 + at; h.goTo (6); h.remake(); h.status = "Draw on Lane " + Str (at + 1) + ": it moves " + h.destName (c) + ".";
        });
        m.addItem ("Copy the value", [this, c] { held = normOf (control (c), h.get (c)); full = true; }); m.addItem ("Paste the value", full, false, [this, c] { h.change (c, valueOf (control (c), held)); h.remake(); });
        const int cc = h.learnt (c); m.addSeparator(); m.addItem (cc == -1 ? Str ("MIDI learn: waiting for a controller") : cc >= 0 ? "MIDI learn: controller " + Str (cc) + ", learn again" : Str ("MIDI learn"), [this, c] { h.edit ([c] (State& s) { for (auto& l : s.learn) if (l.dest == c) l = State::Learn {}; }); h.learn (c); }); if (cc > -2) m.addItem ("Forget the controller", [this, c] { h.edit ([c] (State& s) { for (auto& l : s.learn) if (l.dest == c) l = State::Learn {}; }); h.remake(); });
        if (vary::groupOf (c) >= 0) { const bool all = h.st().lockedGroup (vary::groupOf (c)); m.addItem (all ? Str ("Lock while randomising: ") + vary::kGroupName[vary::groupOf (c)] + " are locked" : Str ("Lock while randomising"), ! all, all || h.st().locked (c), [this, c] { h.edit ([c] (State& s) { s.lock (c, ! s.locked (c)); }); h.status = h.destName (c) + (h.st().locked (c) ? " stays as it is when you randomise." : " may be randomised again."); h.remake(); }); }
        if (c < kNumParams) if (auto* ed = findParentComponentOfClass<juce::AudioProcessorEditor>()) if (auto* hc = ed->getHostContext()) if (auto cm = hc->getContextMenuForParameter (h.p.apvts.getParameter (p.id))) m.addSubMenu ("Host", cm->getEquivalentPopupMenu());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withDeletionCheck (*this).withParentComponent (h.root).withMousePosition());      // the actions use this control: they are dropped if the window goes away
    }
    void Ctl::ring (G& g, R r, float c) { if (key && hasKeyboardFocus (false)) { g.setColour (col (T().value)); g.strokePath (tile (r.reduced (0.6f), c), juce::PathStrokeType (1.2f)); } else if (hot) { g.setColour (col (T().line2)); g.strokePath (tile (r.reduced (0.6f), c), juce::PathStrokeType (1)); } }

    ValueCtl::ValueCtl (Host& x, int control_, const Str& l, Col k, const DialInfo* d) : Ctl (x), c (control_), label (l), colour (k), di (d) { setWantsKeyboardFocus (true); setTitle (l); setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
    float ValueCtl::norm() const { return normOf (control (c), h.get (c)); }
    void ValueCtl::setNorm (float n) { h.p.setValue (c, juce::jlimit (lo, hi, valueOf (control (c), n))); }
    bool ValueCtl::twoSided() const { return di ? di->lo < 0 && di->hi > 0 : control (c).lo < 0 && control (c).hi > 0; }
    float ValueCtl::zero() const { if (const float bottom = di ? di->lo : control (c).lo; bottom <= -59.95f && Str (di ? di->unit : control (c).unit) == "dB") return 0; return ! twoSided() ? 0.0f : di ? unwarp (0, di->lo, di->hi, di->centre) : normOf (control (c), 0); }
    Str ValueCtl::shown() const
    {
        if (fmt) return fmt (own()); if (di) { if (const char* w = legionWord (di, own())) return w; return show (own(), di->unit, di->decimals, twoSided()); } const auto& p = control (c);
        if (p.kind == 2) return p.choices[juce::jlimit (0, p.numChoices - 1, h.geti (c))]; if (p.kind == 1) return h.on (c) ? "On" : "Off"; return show (h.get (c), p.unit, p.decimals, twoSided());
    }
    void ValueCtl::tick() { const float n = norm(), l = h.sounding ? h.v.live[(size_t) c] : 0; const int n_ = h.rowsOf (c), r = n_ == 0 ? 0 : n_ * 1000 + juce::roundToInt (h.get (pModAmount)); if (std::abs (n - wasN) > 1e-6f || std::abs (l - wasL) > 0.002f || r != wasRows || wasTouched != (h.touched == c)) { wasTouched = h.touched == c; wasN = n; wasL = l; wasRows = r; repaint(); } }
    void ValueCtl::mouseEnter (const juce::MouseEvent& e) { Ctl::mouseEnter (e); Str s = h.destName (c) + ": " + shown(); int k = 0; for (const auto& r : h.st().row) if (r.used() && r.dest == c) s << (k++ == 0 ? ", moved by " : " and ") << srcName (r.source); if (const int cc = h.learnt (c); cc >= 0) s << ", controller " << cc; h.status = s + (! routable (c) || (enabled && ! enabled()) ? "." : k > 0 ? ". Alt-drag changes how far it is moved." : ". Drop a modulator here to move it, with Alt the other way."); }
    void ValueCtl::mouseDown (const juce::MouseEvent& e)
    {
        ++clicks; if (e.mods.isPopupMenu()) { menu(); return; } if (! alive()) return; if (wake) wake(); h.touched = c; moved = false; depthRow = -1;
        if (e.mods.isAltDown()) { for (int i = 0; i < kRows; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used() && r.dest == c && (depthRow < 0 || r.source == h.lastSrc)) depthRow = i; if (depthRow < 0) { h.status = "Nothing moves " + h.destName (c) + " yet. Drag a modulator onto it first."; return; } }      // Alt: the depth of the modulator used last
        dragging = true; lastAt = e.position; from = depthRow < 0 ? norm() : h.get (pRows + depthRow); h.p.begin (depthRow < 0 ? c : pRows + depthRow);
    }
    void ValueCtl::mouseDrag (const juce::MouseEvent& e)
    {
        if (! dragging) return; if (e.getDistanceFromDragStart() > 2) moved = true; if (! moved) { lastAt = e.position; return; } const float d = dragStep (e, lastAt);      // step by step, so Shift can be pressed or let go mid-drag without a jump
        if (depthRow >= 0) { from = juce::jlimit (-100.0f, 100.0f, from + d * 200 / dragPx); h.p.setValue (pRows + depthRow, from); h.status = srcName (h.st().row[(size_t) depthRow].source) + " moves " + h.destName (c) + " by " + show (h.get (pRows + depthRow), "%", 0, true) + "."; repaint(); return; }
        from = juce::jlimit (0.0f, 1.0f, from + d / dragPx); setNorm (from); h.status = h.destName (c) + ": " + shown(); repaint();
    }
    void ValueCtl::mouseUp (const juce::MouseEvent& e)
    {
        if (! dragging) return; dragging = false; h.p.end (depthRow < 0 ? c : pRows + depthRow); if (moved || depthRow >= 0 || e.getNumberOfClicks() != 1 || ! clickTypes() || ! valueArea().contains (e.position)) return;
        juce::Component::SafePointer<ValueCtl> s (this); const int n = clicks; juce::Timer::callAfterDelay (260, [s, n] { if (s && s->clicks == n) s->type(); });      // a second click means the default, not typing
    }
    void ValueCtl::reset() { h.change (c, di ? valueOf (control (c), unwarp (di->def, di->lo, di->hi, di->centre)) : control (c).def); repaint(); }
    void ValueCtl::mouseDoubleClick (const juce::MouseEvent& e) { if (alive() && ! e.mods.isPopupMenu()) { box.reset(); reset(); h.status = h.destName (c) + ": " + shown() + ", the default."; } }
    void ValueCtl::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        if (! alive() || w.deltaY == 0) return; if (wake) wake(); h.touched = c; const auto& p = control (c); float d = w.deltaY > 0 ? 1.0f : -1.0f; if (w.isSmooth) { wheelSum += w.deltaY * 12; if (std::abs (wheelSum) < 1) return; d = std::trunc (wheelSum); wheelSum -= d; } h.p.begin (c); if (p.step >= 1) h.p.setValue (c, juce::jlimit (lo, hi, h.get (c) + d)); else setNorm (norm() + d * (e.mods.isShiftDown() ? 0.001f : 0.01f)); h.p.end (c); h.status = h.destName (c) + ": " + shown(); repaint();
    }
    bool ValueCtl::keyPressed (const juce::KeyPress& k)
    {
        if (! alive()) return false; const auto& p = control (c); const float d = k.isKeyCode (juce::KeyPress::upKey) || k.isKeyCode (juce::KeyPress::rightKey) ? 1.0f : k.isKeyCode (juce::KeyPress::downKey) || k.isKeyCode (juce::KeyPress::leftKey) ? -1.0f : 0.0f;
        if (d != 0) { h.touched = c; h.change (c, p.step >= 1 ? juce::jlimit (lo, hi, h.get (c) + d) : juce::jlimit (lo, hi, valueOf (p, norm() + d * (k.getModifiers().isShiftDown() ? 0.001f : 0.01f)))); h.status = h.destName (c) + ": " + shown(); repaint(); return true; }
        if (k.isKeyCode (juce::KeyPress::returnKey)) { type(); return true; } if (k.isKeyCode (juce::KeyPress::deleteKey) || k.isKeyCode (juce::KeyPress::backspaceKey)) { reset(); return true; } return false;
    }
    void ValueCtl::type()
    {
        typeIn (valueArea(), shown(), [this] (const Str& s) -> Str
        {
            float v = 0; const auto& p = control (c); const char* u = di ? di->unit : p.unit; const float a = di ? di->lo : juce::jmax (lo, p.lo), b = di ? di->hi : juce::jmin (hi, p.hi); const int dec = di ? di->decimals : p.decimals;
            if (p.kind == 2) for (int i = 0; i < p.numChoices; ++i) if (Str (p.choices[i]).startsWithIgnoreCase (s.trim())) { h.change (c, (float) i); return {}; }
            if (! readValue (s, u, v) || v < a - 1e-4f || v > b + 1e-4f) return "Not understood, or out of range: " + show (a, u, dec, false) + " to " + show (b, u, dec, false) + "."; h.change (c, di ? valueOf (p, unwarp (v, di->lo, di->hi, di->centre)) : v); return {};
        });
    }
    void ValueCtl::menu()
    {
        ctlMenu (c, [this] (juce::PopupMenu& m)
        {
            juce::PopupMenu add; m.addItem ("Type a value", alive(), false, [this] { type(); }); m.addItem ("Back to default", alive(), false, [this] { reset(); });
            auto group = [&] (const char* n, int a, int b) { juce::PopupMenu s; for (int i = a; i < b; ++i) s.addItem (srcName (i), [this, i] { h.connect (i, c); }); add.addSubMenu (n, s); };
            add.addItem ("Find a source...", [this] { juce::StringArray all; for (int i = mVel; i < kSources; ++i) all.add (srcName (i)); juce::Component::SafePointer<ValueCtl> me (this); openFinder (h, *this, "Move it with", all, -1, [me] (int v) { if (me) me->h.connect (mVel + v, me->c); }); }); group ("Played", mVel, mEnv1); group ("Envelopes", mEnv1, mLfo1); group ("LFOs", mLfo1, mRnd1); group ("Random and steps", mRnd1, mLayer1); group ("Layers", mLayer1, mMacro1); group ("Macros", mMacro1, mGest1); group ("Gesture", mGest1, mFlyAngle); group ("Flight", mFlyAngle, mPlant1); group ("Plant", mPlant1, kSources);
            m.addSeparator(); if (routable (c)) m.addSubMenu ("Move it with", add);
            for (int i = 0; i < kRows; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used() && r.dest == c) { juce::PopupMenu z; for (int a : { 100, 75, 50, 25, 10, -10, -25, -50, -75, -100 }) z.addItem ((a > 0 ? "+" : "") + Str (a) + " %", true, juce::roundToInt (h.get (pRows + i)) == a, [this, i, a] { h.change (pRows + i, (float) a); }); z.addSeparator(); z.addItem ("Remove", [this, i] { h.edit ([i] (State& s) { s.row[(size_t) i] = Row {}; }); h.change (pRows + i, 0); h.remake(); }); m.addSubMenu ("Moved by " + srcName (r.source) + ", " + show (h.get (pRows + i), "%", 0, true), z); }
            m.addSeparator();
        });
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
    R Knob::valueArea() const { return side ? R (2 * rad + 20, 8 + rad, (float) getWidth() - 2 * rad - 20, 15) : inside() ? R (2 * rad - 4, 16).withCentre (mid()) : R (0, 8 + 2 * rad + 21, (float) getWidth(), 15); }
    void Knob::tick()
    {
        const float n = norm(); auto &y = h.glide[(size_t) c]; auto &at = h.glideAt[(size_t) c]; const bool fresh = h.beat - at > 3 || at == 0; at = h.beat; if (fresh || dragging || ! Host::moves() || std::abs (n - y) < 0.004f) { if (y != n) { y = n; repaint(); } } else { y += (n - y) * 0.26f; repaint(); }      // 110 ms at 30 a second
        ValueCtl::tick();
        if (trail == nullptr) trail = std::make_shared<Comet>(); if (trail->push (y)) repaint();
    }
    float dragStep (const juce::MouseEvent& e, P2& last)
    {
        const float dx = e.position.x - last.x, dy = last.y - e.position.y; last = e.position;
        return (std::abs (dx) > std::abs (dy) ? dx : dy) * (e.mods.isShiftDown() || e.mods.isCommandDown() ? 0.1f : 1.0f);
    }
    Str fitValue (const Str& v, float room, float& px)
    {
        px = 11.5f; while (px > 9.5f && wide (v, mono (px)) > room) px -= 0.25f; if (wide (v, mono (px)) <= room) return v;
        Str s = v.replace ("-inf dB", "-inf").replace (" beats", " b").replace (" kHz", "k").replace (" %", "%").replace (" ms", "ms").replace (" dB", "dB").replace (" Hz", "Hz").replace (" st", "st").replace (" s", "s").replace (" ct", "ct");
        if (s.containsChar ('.')) { const int dot = s.indexOfChar ('.'); int end = dot + 1; while (end < s.length() && juce::CharacterFunctions::isDigit (s[end])) ++end; Str digits = s.substring (dot + 1, end); while (digits.endsWithChar ('0')) digits = digits.dropLastCharacters (1); s = s.substring (0, dot) + (digits.isEmpty() ? Str() : "." + digits) + s.substring (end); }
        px = 11.5f; while (px > 9 && wide (s, mono (px)) > room) px -= 0.25f; return s;
    }
    void ringDial (G& g, P2 m, float rad, float n, float z, Col colour, bool ok, bool hot, bool busy, bool in, bool)
    {
        const Theme& t = T(); const bool dark = &t == &kDark; const float al = ok ? 1.0f : dimmed(), q = in ? rad + 3 : rad - 1, wd = juce::jlimit (2.6f, 5.5f, rad * 0.17f);
        const Col k = (busy ? col (t.accent) : plain (colour) ? col (t.accent) : colour).withMultipliedAlpha (al);
        const float cap = juce::jmax (4.0f, q - wd * 0.5f - 1.6f), drop = juce::jlimit (1.6f, 3.5f, rad * 0.14f);
        if (dark)
        {
            const float rw = rad > 24 ? 3.6f : 2.8f, fr = juce::jmax (4.0f, q - rw * 0.5f - 2.2f);
            arc (g, m, q, 0, 1, rw, col (0x3a3233, al)); if (const float a = juce::jmin (n, z), b = juce::jmax (n, z); b - a > 0.002f) arc (g, m, q, a, b, rw, hot || busy ? k.brighter (0.15f) : k);
            if (rad >= 18) { g.setColour (col (0x6a5e57, 0.8f * al)); for (int i = 0; i <= 10; ++i) { const float at = (float) i / 10; g.drawLine ({ onRing (m, q + rw * 0.5f + 1.2f, at), onRing (m, q + rw * 0.5f + 3.4f, at) }, 1.0f); } }
            g.setColour (col (hot || busy ? 0x2c2627u : 0x221e1fu)); g.fillEllipse (R (2 * fr, 2 * fr).withCentre (m)); g.setColour (col (0x4a4142, al)); g.drawEllipse (R (2 * fr, 2 * fr).withCentre (m), 1.2f);
            if (rad >= 22) { juce::Path p; for (int i = 0; i <= 5; ++i) { const float a = 6.2831853f * (float) ((i * 2) % 5) / 5; const P2 v (m.x + 0.78f * fr * std::sin (a), m.y - 0.78f * fr * std::cos (a)); if (i == 0) p.startNewSubPath (v); else p.lineTo (v); } g.setColour (k.withMultipliedAlpha (0.28f)); g.strokePath (p, juce::PathStrokeType (1.0f)); }
            g.setColour (col (0xe8dfcd, al)); g.drawLine ({ onRing (m, fr * 0.68f, n), onRing (m, fr * 0.95f, n) }, 2.2f);
            const float dr = rad > 18 ? 3.2f : 2.4f; g.setColour (k); g.fillEllipse (R (2 * dr, 2 * dr).withCentre (onRing (m, q, n)));
            return;
        }
        arc (g, m, q, 0, 1, wd, col (0xe0d3b4u, al));
        if (const float a = juce::jmin (n, z), b = juce::jmax (n, z); b - a > 0.002f) arc (g, m, q, a, b, wd, hot || busy ? k.brighter (0.15f) : k);
        g.setColour (inkEdge (al)); g.fillEllipse (R (2 * cap, 2 * cap).withCentre (m.translated (0, drop)));
        g.setColour (col (dark ? (hot || busy ? 0x45363au : 0x382c2fu) : (hot || busy ? 0xffffffu : 0xfdf9efu))); g.fillEllipse (R (2 * cap, 2 * cap).withCentre (m));
        g.setColour (inkEdge (al)); g.drawEllipse (R (2 * cap - 1.6f, 2 * cap - 1.6f).withCentre (m), rad < 12 ? 1.4f : 2.0f);
        const float s = juce::jlimit (3.4f, 8.5f, rad * 0.24f); const P2 b = onRing (m, cap - s * 0.62f - 1.4f, n);      // the dot on the cap shows where it stands
        g.setColour (col (dark ? 0xfdf8f2u : 0xffffffu, al)); g.fillEllipse (R (s, s).withCentre (b)); g.setColour (inkEdge (al)); g.drawEllipse (R (s, s).withCentre (b), 1.3f);
    }
    void Ring::paint (G& g)
    {
        const P2 m = mid(); g.setOpacity (1); ringDial (g, m, rad, toN (get()), lo < 0 ? toN (0) : 0.0f, colour ? colour() : accentOf (*this, h), true, hot, dragging, true, true); if (key && hasKeyboardFocus (false)) { g.setColour (col (T().value)); g.drawEllipse (R (2 * rad + 17, 2 * rad + 17).withCentre (m), 1.2f); }
        const auto u = label.toUpperCase(); text (g, u, R (0, 2 * rad + 29, (float) getWidth(), 15), named (u, (float) getWidth(), 11.5f), dragging ? accentOf (*this, h) : col (hot ? T().text : T().text2), Just::centred); if (box != nullptr || (resting (shown()) && ! hot && ! dragging)) return;
        float px = 11.5f; const auto v = fitValue (shown(), 2 * rad - 15, px); text (g, v, R (2 * rad + 6, 16).withCentre (m), mono (juce::jmin (px, 11.0f)), dragging ? accentOf (*this, h) : col (T().text), Just::centred);
    }
    void Ring::type() { typeIn (valueArea(), shown(), [this] (const Str& s) -> Str { float v = 0; if (! readValue (s, unit, v) || v < lo - 1.0e-4f || v > hi + 1.0e-4f) return "Not understood, or out of range: " + show (lo, unit, dec, false) + " to " + show (hi, unit, dec, false) + "."; put (v); return {}; }); }
    void Ring::mouseDown (const juce::MouseEvent& e)
    {
        ++clicks; from = toN (get()); lastAt = e.position; if (! e.mods.isPopupMenu()) { dragging = true; repaint(); return; }
        juce::PopupMenu m; juce::Component::SafePointer<Ring> s (this); m.addSectionHeader (label); m.addItem ("Type a value", [s] { if (s) s->type(); }); m.addItem ("Back to default", [s] { if (s) s->put (s->def); }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withParentComponent (h.root).withMousePosition());
    }
    void Ring::mouseDrag (const juce::MouseEvent& e) { if (e.mods.isPopupMenu()) return; if (e.getDistanceFromDragStart() < 2) { lastAt = e.position; return; } from = juce::jlimit (0.0f, 1.0f, from + dragStep (e, lastAt) / 300); put (toV (from)); }
    void Ring::mouseUp (const juce::MouseEvent&) { dragging = false; repaint(); }      // its number stands in the ring, where it is grabbed: type with Enter or the right-click menu
    bool Ring::keyPressed (const juce::KeyPress& k)
    {
        using K = juce::KeyPress; if (k.isKeyCode (K::returnKey)) { type(); return true; } if (k.isKeyCode (K::deleteKey)) { put (def); return true; } const float d = k.isKeyCode (K::upKey) || k.isKeyCode (K::rightKey) ? 1.0f : k.isKeyCode (K::downKey) || k.isKeyCode (K::leftKey) ? -1.0f : 0.0f; if (d == 0) return false; put (toV (juce::jlimit (0.0f, 1.0f, toN (get()) + d * 0.01f))); return true;
    }
    void Knob::paint (G& g)                                                                 // the family's sigil dial: a ring, its value lit along it with a bright point, the number in the middle; modulators ring it outside
    {
        const P2 m = mid(); const bool ok = alive(), busy = ok && (dragging || h.touched == c), in = inside(); g.setOpacity (1); const float al = ok ? 1.0f : dimmed(), n = dragging || h.beat - h.glideAt[(size_t) c] > 3 ? norm() : h.glide[(size_t) c], q = in ? rad + 3 : rad - 1; const Theme& t = T();
        int mods = 0; for (int i = 0; i < kRows; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used() && r.dest == c && r.on) ++mods;
        ringDial (g, m, rad, n, twoSided() ? zero() : 0.0f, colour, ok, hot, busy, in, mods == 0); if (trail != nullptr) trail->draw (g, m, q, busy || plain (colour) ? col (t.accent) : colour);
        int at_ = 0; for (int i = 0; i < kRows && at_ < 2; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used() && r.dest == c && r.on)
        {
            const float a = h.rowDepth (i), lo = juce::jlimit (0.0f, 1.0f, r.both ? n - std::abs (a) : juce::jmin (n, n + a)), hi = juce::jlimit (0.0f, 1.0f, r.both ? n + std::abs (a) : juce::jmax (n, n + a)); const float d = q + 4.2f + 3.0f * (float) at_; const Col s = srcCol (r.source); arc (g, m, d, lo, hi, 1.7f, s);
            const float at = h.sounding ? juce::jlimit (lo, hi, n + h.v.rowOut[(size_t) i]) : n; const P2 b = onRing (m, d, at); if (h.sounding) halo (g, b, 6, s, 0.6f); g.setColour (s); g.fillEllipse (R (4.4f, 4.4f).withCentre (b)); ++at_;
        }
        if (key && hasKeyboardFocus (false)) { g.setColour (col (t.value)); g.drawEllipse (R (2 * q + 11, 2 * q + 11).withCentre (m), 1.2f); }
        if (h.learnt (c) == -1) { g.setColour (col (t.solo)); g.drawEllipse (R (2 * q + 15, 2 * q + 15).withCentre (m), 1.6f); }      // waiting for a controller
        const Just j = side ? Just::centredLeft : Just::centred; const Col name = busy ? accentOf (*this, h) : col (hot ? t.text : t.text2, al), num = busy ? accentOf (*this, h) : col (t.text, al);
        if (side) text (g, label, valueArea().translated (0, -16), plex (12, 1), name, j); else text (g, label.toUpperCase(), R (0, in ? 2 * rad + 29 : 8 + 2 * rad + 6, (float) getWidth(), 15), named (label.toUpperCase(), (float) getWidth(), 11.5f), name, j);
        if (box != nullptr || label.isEmpty() || (resting (shown()) && ! hot && ! busy)) return; if (! in) { text (g, shown(), valueArea(), mono (11), num, j); return; }
        float px = 11.0f; const auto v = fitValue (shown(), 2 * rad - 15, px); text (g, v, R (2 * q, 18).withCentre (m), serif (juce::jmin (px, 11.0f) + 0.5f), num, Just::centred);
    }
    void Slim::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); const bool busy = dragging || h.touched == c; const Theme& t = T(); face (g, r.reduced (0.5f, 0.5f), Face::tray, 4, col (t.tabClosed)); ring (g, r, 4); const float n = norm(), x = r.getX() + 8, w = r.getWidth() - 16, y = r.getBottom() - 5; const auto v = shown(); const float vw = wide (v, mono (11)) + 1; const Col k = busy ? col (t.accentText) : col (t.text);
        g.setColour (col (t.line2, 0.7f)); g.fillRect (R (x, y, w, 1.6f)); g.setColour (k); g.fillRect (R (x, y - 0.4f, w * n, 2.4f)); for (int i = 0, m = 0; i < kRows && m < 3; ++i) if (const auto& q = h.st().row[(size_t) i]; q.used() && q.dest == c && q.on) { const float at = juce::jlimit (0.0f, 1.0f, n + (h.sounding ? h.v.rowOut[(size_t) i] : 0.0f)); g.setColour (srcCol (q.source)); g.fillEllipse (R (5, 5).withCentre ({ x + w * at, y + 0.8f })); ++m; }
        const R l (x, r.getY() + 3, w, 17); const auto f = plex (12, 1); g.setFont (f); g.setColour (k); if (box == nullptr && (! resting (v) || hot || busy)) text (g, v, l.withLeft (l.getRight() - vw), mono (11), k, Just::centredRight); if (wide (label, f) <= w - vw - 5) text (g, label, l.withTrimmedRight (vw + 5), f, k); else g.drawFittedText (label, l.withTrimmedRight (vw + 5).toNearestInt(), Just::centredLeft, 1, 0.75f);
    }
    // where the modulators have this control right now, as a short line along the foot of a small field
    static void liveLine (G& g, Host& h, int c, R r, float n)
    {
        if (! h.sounding) return; const float at = n + h.v.live[(size_t) c]; int k = -1; for (int i = 0; i < kRows; ++i) if (const auto& q = h.st().row[(size_t) i]; q.used() && q.dest == c && q.on) k = i;
        if (k < 0) return; const float x = r.getX() + 6, w = r.getWidth() - 12, a = juce::jlimit (0.0f, 1.0f, n), b = juce::jlimit (0.0f, 1.0f, at); g.setColour (srcCol (h.st().row[(size_t) k].source));
        g.fillRect (R (x + w * juce::jmin (a, b), r.getBottom() - 2.5f, juce::jmax (2.0f, w * std::abs (b - a)), 1.6f)); g.fillEllipse (R (4, 4).withCentre ({ x + w * b, r.getBottom() - 1.7f }));
    }
    void Quiet::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); const float al = alive() ? 1.0f : dimmed(); if (box == nullptr && (! resting (shown()) || hot || dragging)) text (g, shown(), r.withHeight (17).translated (0, 1), mono (11.5f), h.touched == c && alive() ? accentOf (*this, h) : col (T().text, al), Just::centred); text (g, label, r.withTrimmedTop (18).withHeight (13), plex (11.5f), col (T().muted, al), Just::centred);
        liveLine (g, h, c, r, norm()); const int n = h.rowsOf (c); if (n > 0) { for (int i = 0, k = 0; i < kRows && k < 4; ++i) if (h.st().row[(size_t) i].used() && h.st().row[(size_t) i].dest == c) { g.setColour (srcCol (h.st().row[(size_t) i].source)); g.fillEllipse (r.getRight() - 9, 4 + 5.0f * (float) k++, 3.2f, 3.2f); } }
        if (key && hasKeyboardFocus (false)) ring (g, r);
    }
    void Num::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); face (g, r.reduced (0.5f, 0.5f), Face::tray, 4, col (T().tabClosed)); ring (g, r); liveLine (g, h, c, r, norm()); const auto v = shown(); const float vw = wide (v, mono (11)) + 1; if (label.isNotEmpty()) text (g, label, r.withTrimmedLeft (7).withTrimmedRight (vw + 9), plex (11.5f), col (T().text2)); if (box == nullptr && (! resting (v) || hot || dragging)) text (g, v, r.withTrimmedRight (7).withLeft (r.getRight() - 7 - vw), mono (11), h.touched == c ? col (T().accentText) : col (T().text), Just::centredRight);
    }
    void Slider::mouseDown (const juce::MouseEvent& e) { ValueCtl::mouseDown (e); if (! dragging || e.x > getWidth() - (number ? 46 : 0)) return; dragPx = (float) juce::jmax (30, getWidth() - (number ? 58 : 12)); }
    void Slider::mouseDrag (const juce::MouseEvent& e) { ValueCtl::mouseDrag (e); }
    void diamond (G& g, P2 c, float r, Col fill, Col edge) { juce::Path p; p.addQuadrilateral (c.x, c.y - r, c.x + r, c.y, c.x, c.y + r, c.x - r, c.y); g.setColour (fill); g.fillPath (p); g.setColour (edge); g.strokePath (p, juce::PathStrokeType (1.0f)); }
    void sliderTrack (G& g, R r, float n, float zero, Col colour, bool hot, float alpha)      // a rounded track with an ink edge, its value in colour, a round cap to hold
    {
        const bool dk = &T() == &kDark; const float y = r.getCentreY(), x = r.getX() + r.getWidth() * n; const R box (r.getX() - 4, y - 4.0f, r.getWidth() + 8, 8);
        if (dk)
        {
            g.setColour (col (0x3a3233, alpha)); g.fillRoundedRectangle (R (r.getX() - 4, y - 1.5f, r.getWidth() + 8, 3), 1.5f);
            const float lo_ = r.getX() + r.getWidth() * juce::jmin (n, zero), hi_ = r.getX() + r.getWidth() * juce::jmax (n, zero); g.setColour (colour.withMultipliedAlpha (alpha)); if (hi_ - lo_ > 0.5f) g.fillRoundedRectangle (R (lo_, y - 1.5f, hi_ - lo_, 3), 1.5f);
            if (r.getHeight() >= 17) { g.setColour (col (0x6a5e57, 0.7f * alpha)); for (int i = 0; i <= 10; ++i) g.fillRect (R (r.getX() + r.getWidth() * (float) i / 10 - 0.5f, y - 8.5f, 1, 3)); }
            diamond (g, { x, y }, hot ? 8.0f : 7.0f, colour.withMultipliedAlpha (alpha), col (0x151115, alpha));
            return;
        }
        g.setColour (col (0xe0d3b4u, alpha)); g.fillRoundedRectangle (box, 4);
        const float a = r.getX() + r.getWidth() * juce::jmin (n, zero), b = r.getX() + r.getWidth() * juce::jmax (n, zero); g.setColour (colour.withMultipliedAlpha (alpha)); if (b - a > 0.5f) g.fillRoundedRectangle (R (a - 2, box.getY() + 1, b - a + 4, box.getHeight() - 2), 3);
        g.setColour (inkEdge (alpha)); g.drawRoundedRectangle (box.reduced (0.5f), 4, 1.3f);
        const float s = hot ? 7.2f : 6.4f; g.setColour (inkEdge (alpha)); g.fillEllipse (R (2 * s, 2 * s).withCentre ({ x, y + 1.8f }));
        g.setColour (col (dk ? 0xfdf8f2u : 0xffffffu, alpha)); g.fillEllipse (R (2 * s, 2 * s).withCentre ({ x, y })); g.setColour (inkEdge (alpha)); g.drawEllipse (R (2 * s - 1, 2 * s - 1).withCentre ({ x, y }), 1.6f);
    }
    // the family's small capitals on a key; where the word cannot fit at a readable size, the narrow face takes over
    static juce::Font keyFont (const Str& s, float room, float px) { auto f = fell (px * 1.16f); float q = px * 1.16f; while (q > 11.5f && wide (s, f) > room) { q -= 0.5f; f = fell (q); } return wide (s, f) > room ? plex (px, 1) : f; }
    void Slider::paint (G& g)
    {
        auto r = getLocalBounds().toFloat(); if (number) { const auto at = r.removeFromRight (46); if (! resting (shown()) || hot || dragging) text (g, shown(), at, mono (11), col (T().text), Just::centredRight); r.removeFromRight (4); } r = r.reduced (7, 0);
        sliderTrack (g, r, norm(), zero(), h.touched == this->c ? accentOf (*this, h) : colour, hot || dragging, alive() ? 1.0f : dimmed()); if (key && hasKeyboardFocus (false)) ring (g, getLocalBounds().toFloat());
    }

    void Button::tick() { const bool n = on && on(); if (n != was) { was = n; repaint(); } }
    void Button::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); const bool o = on && on(), ok = ! enabled || enabled(); const Col full = dashed ? fill : litCol (fill, this), ink = grimoire() && (primary || (o && ! dashed)) ? col (0x17121d, ok ? 1.0f : 0.6f) : primary ? col (0x1a0e08, ok ? 1.0f : 0.6f) : o ? (dashed ? inkOn (full) : inkOn (full)) : col (hot ? T().text : T().text2, ok ? 1.0f : dimmed());
        const bool down = ok && isMouseButtonDown(), over = ok && hot; const R q = r.reduced (1, 1);
        R top = q; if (primary) { const Col a = col (grimoire() ? T().text : T().accent); top = toy (g, q, (down ? a.darker (0.12f) : over ? a.brighter (0.14f) : a).withAlpha (ok ? 1.0f : 0.55f), down); }
        else if (dashed) { const auto p = tile (r.reduced (0.5f), kBtn); g.setColour (o ? fill : col (T().panel)); g.fillPath (p); g.setColour (col (T().muted)); juce::Path d; const float l[] = { 4, 3 }; juce::PathStrokeType (1).createDashedStroke (d, p, l, 2); g.fillPath (d); }
        else if (o) { const Col lit_ = grimoire() ? col (T().text) : full; top = toy (g, q, over ? lit_.brighter (0.12f) : lit_, down); }
        else if (flat) { if (over) top = toy (g, q, keyFill (false, down), down); }                              // a heading that can be clicked: no fill until the mouse is on it
        else top = toy (g, q, keyFill (over, down).withMultipliedAlpha (ok ? 1.0f : 0.55f), down, ok ? 1.0f : 0.55f);
        if (onCard && ! o && ! day()) { g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillPath (tile (q, kBtn)); }      // a layer's card is as light as a key: one step lighter there
        if (ok && key) ring (g, r, kBtn); if (icon) icon (g, dashed ? r : top, ink); else { const auto f = keyFont (label, r.getWidth() - 8, px); snug (label, f, r.getWidth()); text (g, label, (dashed ? r : top).reduced (3, 0), f, dashed && ! o ? col (T().text) : ink, Just::centred); }
    }
    void Button::mouseDown (const juce::MouseEvent& e) { if (source > 0) h.dragSrc = 0; Ctl::mouseDown (e); repaint(); }
    void Button::mouseDrag (const juce::MouseEvent& e) { h.dragSource (*this, e, source); }
    void Button::mouseUp (const juce::MouseEvent& e) { repaint(); if (h.dropSource (*this, e) || e.mods.isPopupMenu()) return; if (getLocalBounds().contains (e.getPosition()) && (! enabled || enabled()) && go) { go(); repaint(); } }
    bool Button::keyPressed (const juce::KeyPress& k) { if (! k.isKeyCode (juce::KeyPress::returnKey) || ! go || (enabled && ! enabled())) return false; go(); repaint(); return true; }
    std::unique_ptr<juce::AccessibilityHandler> Button::createAccessibilityHandler() { return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::button, juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { if (go) go(); })); }
    void Lamp::paint (G& g)
    {
        const auto m = getLocalBounds().toFloat().getCentre(); const bool o = get(); if (o) { if (&T() == &kDark) halo (g, m, 10, colour, 0.7f); diamond (g, m, 6.0f, colour, colour); } else diamond (g, m, 5.5f, col (T().panel), col (T().muted));
        if (hot || (key && hasKeyboardFocus (false))) diamond (g, m, 7.5f, juce::Colours::transparentBlack, col (key ? T().value : T().muted, 0.8f));
    }

    void Menu::paint (G& g)
    {
        auto r = getLocalBounds().toFloat(); flatKey (g, r.reduced (0.5f, 0.5f), hot); if (key) ring (g, r, kBtn); r = r.withTrimmedLeft (8);
        const Col k = col (hot ? T().text : T().text2); auto tri = [&] (float x, float d) { juce::Path a; const float y = r.getCentreY(); a.startNewSubPath (x - 2 * d, y - 3.6f); a.lineTo (x + 1.6f * d, y); a.lineTo (x - 2 * d, y + 3.6f); g.setColour (k); g.strokePath (a, juce::PathStrokeType (1.3f)); };
        if (arrows) { const auto a = r.removeFromRight (32); tri (a.getX() + 9, -1); tri (a.getX() + 22, 1); } else r.removeFromRight (4); const auto d = r.removeFromRight (12).getCentre(); juce::Path t; t.addTriangle (d.x - 3.4f, d.y - 2, d.x + 3.4f, d.y - 2, d.x, d.y + 2.4f); g.setColour (col (T().muted)); g.fillPath (t);
        if (textCheck != nullptr) for (const auto& s : items) if (const float n = wide (prefix + s, plex (12, 1)); n > r.getWidth() + 0.6f) textCheck ("MENU", prefix + s, n, r.getWidth()); text (g, prefix + items[get()], r, plex (12, 1), colour);
    }
    void Menu::step (int d) { const int n = items.size(); if (n > 0) { set (juce::jlimit (0, n - 1, get() + d)); h.remake(); repaint(); } }
    void Menu::open()
    {
        if (items.size() >= 10) { juce::Component::SafePointer<Menu> me (this); openFinder (h, *this, getTitle().isNotEmpty() ? getTitle() : Str ("Find"), items, get(), [me] (int v) { if (me) { me->set (v); me->h.remake(); me->repaint(); } }); return; }
        juce::PopupMenu m; size_t k = 0; int col0 = 0; for (int i = 0; i < items.size(); ++i) { if (k < heads.size() && heads[k].first == i) { if (col0 > 0 && items.size() > 24) m.addColumnBreak(); m.addSectionHeader (heads[k].second); ++k; ++col0; } m.addItem (i + 1, items[i], true, i == get()); }
        juce::Component::SafePointer<Menu> s (this); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withParentComponent (h.root).withMinimumWidth (getWidth()), [s] (int r) { if (s && r > 0) { s->set (r - 1); s->h.remake(); s->repaint(); } });
    }
    void Menu::mouseUp (const juce::MouseEvent& e) { if (e.mods.isPopupMenu() || ! getLocalBounds().contains (e.getPosition())) return; const int x = getWidth() - e.x; if (arrows && x < 16) step (1); else if (arrows && x < 32) step (-1); else open(); }
    void Menu::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) { if (w.deltaY != 0) step (w.deltaY > 0 ? -1 : 1); }
    bool Menu::keyPressed (const juce::KeyPress& k) { if (k.isKeyCode (juce::KeyPress::upKey)) { step (-1); return true; } if (k.isKeyCode (juce::KeyPress::downKey)) { step (1); return true; } if (k.isKeyCode (juce::KeyPress::returnKey)) { open(); return true; } return false; }
    std::unique_ptr<juce::AccessibilityHandler> Menu::createAccessibilityHandler() { return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::comboBox, juce::AccessibilityActions().addAction (juce::AccessibilityActionType::showMenu, [this] { open(); })); }

    float Seg::edge (int i) const
    {
        if (edges.empty()) { const int n = juce::jmax (1, items.size()); const float W = (float) getWidth(); std::vector<float> w; float sum = 0; bool fits = true; for (const auto& s : items) { w.push_back (wide (s, plex (12, 1))); sum += w.back(); fits = fits && w.back() + 12 <= W / (float) n; } const float extra = (W - sum) / (float) n; float x = 0; for (int k = 0; k < items.size(); ++k) { edges.push_back (std::round (x)); x += fits ? W / (float) n : w[(size_t) k] + extra; } edges.push_back (W); } return edges[(size_t) juce::jlimit (0, (int) edges.size() - 1, i)];
    }
    void Seg::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); flatKey (g, r.reduced (0.5f, 0.5f), false); const int n = items.size(), c = get(); const Col lit = litCol (col (T().sel), this);
        for (int i = 0; i < n; ++i) { const R q = cell (i); const auto f = keyFont (items[i], q.getWidth() - 6, 12); snug (items[i], f, q.getWidth()); if (i == over && i != c) flatKey (g, q.reduced (1, 1), true); if (i == c) { g.setColour (lit); g.fillRoundedRectangle (q.reduced (2.0f, 2.0f).withTrimmedBottom (2.0f), 6); } text (g, items[i], q.expanded (1, 0), f, i == c ? inkOn (lit) : i == over ? col (T().text) : quietInk(), Just::centred); }
        if (key && hasKeyboardFocus (false)) ring (g, r, kBtn);
    }
    bool Seg::keyPressed (const juce::KeyPress& k) { const int d = k.isKeyCode (juce::KeyPress::rightKey) ? 1 : k.isKeyCode (juce::KeyPress::leftKey) ? -1 : 0; if (d == 0) return false; set (juce::jlimit (0, items.size() - 1, get() + d)); h.remake(); repaint(); return true; }

    void CurveBox::paint (G& g)
    {
        const auto r = area(); const bool has = ! drawn || drawn(); const auto c = get(); const float s = hot || grab >= 0 || bendAt >= 0 ? 1.0f : 0.7f;
        {
            glim.take (has && c.n > 0 ? (shape ? shape (c, r) : pathOf (c, r)) : path ? path (r) : juce::Path()); P2 at[8]; const int m = h.sounding && points ? points (r, at) : 0; const float base = centre ? r.getCentreY() : r.getBottom(); const auto all = getLocalBounds().toFloat(); if (behindKey) glim.mark = (std::uint64_t) (std::int64_t) (behindKey() * 1024);
            glim.curve (h, g, all, r, colour, base, s * (h.sounding ? 0.26f : 0.30f), at, m, ends, [&] (G& q) { plate (q, all, ! behind); if (centre) { q.setColour (col (Scr().line2, 0.7f)); q.fillRect (R (r.getX(), base, r.getWidth(), 0.8f)); } if (behind) behind (q, r); });
        }
        if (under) under (g, r);
        if (has && c.n > 0) for (int i = 0; i < c.n; ++i) { const P2 q (r.getX() + c.p[(size_t) i].x * r.getWidth(), r.getBottom() - c.p[(size_t) i].y * r.getHeight()); g.setColour (i == grab ? colour : col (T().inset)); g.fillEllipse (R (7, 7).withCentre (q)); g.setColour (colour.withAlpha (s)); g.drawEllipse (R (7, 7).withCentre (q), 1.5f); }
        if (over) over (g, r); const auto all = getLocalBounds().toFloat(); if (head.isNotEmpty() || says) headLine (g, all, name ? name() : head, says ? says() : Str(), saysCol); corners (g, all, 5, col (T().panel)); if (key) ring (g, all, 5);
    }
    void CurveBox::mouseDown (const juce::MouseEvent& e)
    {
        inHead = onHead && e.y < kHead && ! e.mods.isPopupMenu(); if (inHead) return;
        grab = bendAt = -1; if (e.mods.isPopupMenu()) { if (! clear || (drawn && ! drawn()) || get().n < 2) return; juce::PopupMenu m; juce::Component::SafePointer<CurveBox> s (this); { const auto r = area(); const auto c = get(); for (int i = 1; i < c.n - 1; ++i) if (e.position.getDistanceFrom ({ r.getX() + c.p[(size_t) i].x * r.getWidth(), r.getBottom() - c.p[(size_t) i].y * r.getHeight() }) < 9) m.addItem ("Remove this point", [s, i] { if (! s) return; auto q = s->get(); if (i >= q.n - 1) return; for (int k = i; k + 1 < q.n; ++k) q.p[(size_t) k] = q.p[(size_t) k + 1]; --q.n; s->set (q); s->repaint(); }); } m.addItem (clearName, [s] { if (s) { s->clear(); s->h.remake(); } }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withParentComponent (h.root)); return; } if (drawn && ! drawn()) { if (handles) handles (e, 0); return; } const auto r = area(); const auto c = get(); float best = 10; for (int i = 0; i < c.n; ++i) { const float d = e.position.getDistanceFrom ({ r.getX() + c.p[(size_t) i].x * r.getWidth(), r.getBottom() - c.p[(size_t) i].y * r.getHeight() }); if (d < best) { best = d; grab = i; } }
        if (grab < 0) { const float x = (e.position.x - r.getX()) / r.getWidth(); for (int i = 0; i + 1 < c.n; ++i) if (x >= c.p[(size_t) i].x && x < c.p[(size_t) i + 1].x) { bendAt = i; bend0 = c.p[(size_t) i].bend; } } repaint();
    }
    void CurveBox::mouseDrag (const juce::MouseEvent& e)
    {
        if (inHead) return;
        if (e.mods.isPopupMenu()) return; if (drawn && ! drawn()) { if (handles && handles (e, 1)) repaint(); return; }
        auto c = get(); const auto r = area(); float x = juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX()) / r.getWidth()), y = juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight());
        if (grab >= 0 && grab < c.n) { auto& p = c.p[(size_t) grab]; if (e.mods.isShiftDown()) { x = std::round (x * 16) / 16; y = std::round (y * 8) / 8; } if (grab > 0 && (grab < c.n - 1 || freeEnd)) p.x = juce::jlimit (c.p[(size_t) grab - 1].x + 0.001f, grab < c.n - 1 ? c.p[(size_t) grab + 1].x - 0.001f : 1.0f, x); p.y = y; set (c); h.status = Str (juce::roundToInt (p.x * 100)) + " % across, " + Str (juce::roundToInt (p.y * 100)) + " % up."; }
        else if (bendAt >= 0) { auto& p = c.p[(size_t) bendAt]; const float up = c.p[(size_t) bendAt + 1].y >= p.y ? 1.0f : -1.0f; p.bend = juce::jlimit (-1.0f, 1.0f, bend0 - up * (float) e.getDistanceFromDragStartY() / 90); set (c); }
        repaint();
    }
    void CurveBox::mouseDoubleClick (const juce::MouseEvent& e)
    {
        if (onHead && e.y < kHead) return;
        if (e.mods.isPopupMenu()) return; bendAt = -1; auto c = get(); const auto r = area(); if ((c.n < 2 || (drawn && ! drawn())) && first) { c = first(); set (c); h.remake(); for (int i = 0; i < c.n; ++i) if (e.position.getDistanceFrom ({ r.getX() + c.p[(size_t) i].x * r.getWidth(), r.getBottom() - c.p[(size_t) i].y * r.getHeight() }) < 9) return; }      // the shape becomes a drawn one, and the point goes where the click was if (c.n < 2) { c.n = 2; c.p[0] = { 0, centre ? 0.5f : 0, 0 }; c.p[1] = { 1, centre ? 0.5f : 1, 0 }; set (c); repaint(); return; }
        for (int i = 1; i < c.n - 1; ++i) if (e.position.getDistanceFrom ({ r.getX() + c.p[(size_t) i].x * r.getWidth(), r.getBottom() - c.p[(size_t) i].y * r.getHeight() }) < 9) { for (int k = i; k + 1 < c.n; ++k) c.p[(size_t) k] = c.p[(size_t) k + 1]; --c.n; grab = -1; set (c); repaint(); return; }
        if (c.n >= cap) { h.status = "This curve is full: " + Str (cap) + " points."; return; } const float x = juce::jlimit (0.002f, 0.998f, (e.position.x - r.getX()) / r.getWidth()), y = juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight()); int at = 1; while (at < (freeEnd ? c.n : c.n - 1) && c.p[(size_t) at].x < x) ++at; for (int k = c.n; k > at; --k) c.p[(size_t) k] = c.p[(size_t) k - 1]; c.p[(size_t) at] = { x, y, 0 }; ++c.n; grab = at; set (c); repaint();
    }

    //========================================================================== panel
    struct TabHead : Ctl
    {
        TabHead (Host& x, Panel& q, int n) : Ctl (x), p (q), i (n) { setWantsKeyboardFocus (n == q.cur); setTitle (q.tabs[(size_t) n].name); if (p.tabs[(size_t) n].source > 0) tip = "Drag " + p.tabs[(size_t) n].name + " onto a dial to make it move that dial; hold Alt to move it the other way. A dot: in use."; }
        Panel& p; int i; bool was = false;
        void tick() override { const auto& t = p.tabs[(size_t) i]; const bool u = t.used && t.used(); if (u != was) { was = u; repaint(); } }
        void paint (G& g) override
        {
            const auto& t = p.tabs[(size_t) i]; const bool o = p.cur == i; const auto r = getLocalBounds().toFloat(), z = r.reduced (1, 2); const Str& nm = t.brief.isNotEmpty() ? t.brief : t.name; const Col lit = tabCol (p, i); if (o) { g.setColour (lit); g.fillRect (R (r.getCentreX() - 14, r.getBottom() - 3, 28, 2)); } else if (hot) { g.setColour (col (T().line2)); g.fillRect (R (r.getCentreX() - 14, r.getBottom() - 3, 28, 1)); }
            if (h.dragSrc > 0 && h.dragOver == this && ! o && h.dragFrom != this) { g.setColour (srcCol (h.dragSrc)); g.fillRect (R (z.getX() + 3, z.getBottom() - 2, (z.getWidth() - 6) * juce::jmin (1.0f, (float) h.dragHeld / 15), 2)); }
            snug (nm, fell (13), r.getWidth() + 4); text (g, nm, r.translated (0, 0.5f), fell (13), o ? (day() ? col (T().text) : lit) : hot ? col (T().text) : quietInk(), Just::centred); if (was) { g.setColour (o ? (day() ? col (T().text) : lit) : t.source > 0 ? srcCol (t.source) : t.colour); g.fillEllipse (R (3.6f, 3.6f).withCentre ({ r.getRight() - 4.5f, r.getY() + 6 })); } if (key && hasKeyboardFocus (false)) ring (g, z, kBtn);
        }
        void mouseDown (const juce::MouseEvent&) override { h.dragSrc = 0; }
        void mouseDrag (const juce::MouseEvent& e) override { h.dragSource (*this, e, p.tabs[(size_t) i].source); }
        void heldOver() override { for (auto* c = h.dragFrom.getComponent(); c != nullptr; c = c->getParentComponent()) if (c == &p) return; juce::Component::SafePointer<Panel> q (&p); const int n = i; juce::MessageManager::callAsync ([q, n] { if (q) q->open (n); }); }      // not in the panel it comes from: opening would end the drag
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (h.dropSource (*this, e)) return;
            if (e.mods.isPopupMenu()) return;
            if (getLocalBounds().contains (e.getPosition())) { juce::Component::SafePointer<Panel> q (&p); const int n = i; juce::MessageManager::callAsync ([q, n] { if (q) q->open (n); }); }
        }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { static double last = 0; if (h.nowMs() - last < 120) return; last = h.nowMs(); juce::Component::SafePointer<Panel> q (&p); const int n = juce::jlimit (0, (int) p.tabs.size() - 1, p.cur + (w.deltaY > 0 ? -1 : 1)); juce::MessageManager::callAsync ([q, n] { if (q) q->open (n); }); }
        bool keyPressed (const juce::KeyPress& k) override { const int d = k.isKeyCode (juce::KeyPress::rightKey) ? 1 : k.isKeyCode (juce::KeyPress::leftKey) ? -1 : 0; if (d == 0) return false; juce::Component::SafePointer<Panel> q (&p); const int n = juce::jlimit (0, (int) p.tabs.size() - 1, p.cur + d); juce::MessageManager::callAsync ([q, n] { if (q) q->open (n); }); return true; }
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::radioButton, juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { juce::Component::SafePointer<Panel> q (&p); const int n = i; juce::MessageManager::callAsync ([q, n] { if (q) q->open (n); }); })); }
    };
    R Panel::tray() const { const float w = trayW > 0 ? trayW : (float) getWidth() - 2 * pad; float sum = 4; for (const auto& t : tabs) sum += wide (t.brief.isNotEmpty() ? t.brief : t.name, fell (13)) + 18; return { pad, trayY, juce::jmin (w, sum), trayH }; }
    R Panel::tabRect (int i) const                                                          // as wide as its word; when all do not fit, each gives up the same room
    {
        const auto all = tray(); float sum = 0, x = 0; std::vector<float> w; for (const auto& t : tabs) { w.push_back (wide (t.brief.isNotEmpty() ? t.brief : t.name, fell (13))); sum += w.back(); } const float room = (all.getWidth() - 4 - sum) / (float) juce::jmax (1, (int) tabs.size()); for (int k = 0; k < i; ++k) x += w[(size_t) k] + room; return { all.getX() + 2 + x, all.getY(), w[(size_t) i] + room, all.getHeight() };
    }
    void Panel::make()
    {
        int hadHead = -1, hadKid = -1; bool byKey = false; for (int i = 0; i < heads.size(); ++i) if (heads[i]->hasKeyboardFocus (true)) { hadHead = i; byKey = heads[i]->key; } for (int i = 0; i < (int) kids.size(); ++i) if (kids[(size_t) i]->hasKeyboardFocus (true)) { hadKid = i; byKey = kids[(size_t) i]->key; } const size_t many = kids.size();
        if (retab) tabs = retab(); cur = juce::jlimit (0, juce::jmax (0, (int) tabs.size() - 1), cur); heads.clear(); kids.clear(); if (tabs.size() > 1) for (int i = 0; i < (int) tabs.size(); ++i) { auto* t = heads.add (new TabHead (h, *this, i)); t->setBounds (tabRect (i).toNearestInt()); addAndMakeVisible (t); } build (*this, cur); for (auto* t : heads) t->tick(); for (auto& k : kids) k->tick(); repaint();
        Ctl* f = hadHead >= 0 && cur < heads.size() ? heads[cur] : hadKid >= 0 && kids.size() == many ? kids[(size_t) hadKid].get() : nullptr; if (f != nullptr && f->isShowing()) { f->grabKeyboardFocus(); f->key = byKey; }      // a rebuilt panel keeps the keyboard where it was
    }
    void Panel::open (int t)
    {
        if (t == cur) return; if (isShowing() && Host::moves() && tabs.size() > 1) { const float s = juce::jmin (2.0f, juce::Component::getApproximateScaleFactorForComponent (this)); old = {}; old = createComponentSnapshot (getLocalBounds().withTrimmedTop ((int) foot() + 2), true, s); oldAt = h.nowMs(); oldCur = cur; } cur = t; if (onTab) onTab (t); make();
    }
    void Panel::paintOverChildren (G& g)                                                     // the tab just left fades over the new one
    {
        {
            const Col k = ! frame.isTransparent() ? frame : marks && ! tabs.empty() ? tabs[(size_t) juce::jlimit (0, (int) tabs.size() - 1, cur)].colour : juce::Colours::transparentBlack;
            if (! k.isTransparent())
            {
                const auto r = getLocalBounds().toFloat(); const R in = r.reduced (5.5f); if (! frame.isTransparent()) { g.setColour (k.withAlpha (0.8f)); g.drawRoundedRectangle (r.reduced (0.8f), 14, 1.3f); }
                if (frame.isTransparent()) { g.setColour (k.withAlpha (0.9f)); g.fillRect (R (in.getX(), r.getY(), 28, 2)); }      // a marked panel: one short rule in its colour
            }
        }
        if (old.isNull()) return; const float f = juce::jlimit (0.0f, 1.0f, (float) (h.nowMs() - oldAt) / 90); if (f < 1) { g.setOpacity (1 - f); g.drawImage (old, getLocalBounds().withTrimmedTop ((int) foot() + 2).toFloat()); g.setOpacity (1); }
    }
    void Panel::grow (float at, float by) { for (auto& k : kids) { auto r = k->getBounds(); if ((float) r.getY() >= at) k->setBounds (r.translated (0, juce::roundToInt (by))); else if ((float) r.getBottom() > at) k->setBounds (r.withHeight (r.getHeight() + juce::roundToInt (by))); } }
    void Panel::tick() { if (! old.isNull()) { if (h.nowMs() - oldAt > 90) old = {}; repaint(); } for (auto* t : heads) t->tick(); for (auto& k : kids) k->tick(); }
    void Page::paint (G& g)
    {
        if (back) back (g); for (auto& c : parts) if (auto* q = dynamic_cast<Panel*> (c.get()); q != nullptr && q->isVisible() && ! q->bare) { const auto r = q->getBounds(); const auto o = r.expanded (12); const int e = 14; if (g.clipRegionIntersects (o.withHeight (e)) || g.clipRegionIntersects (o.withTop (o.getBottom() - e)) || g.clipRegionIntersects (o.withWidth (e)) || g.clipRegionIntersects (o.withLeft (o.getRight() - e))) face (g, r.toFloat(), Face::plate, 8, col (T().panel), {}, 1); }
    }
    void Panel::parentHierarchyChanged() { setOpaque (! bare && dynamic_cast<Page*> (getParentComponent()) != nullptr); }
    void Panel::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); auto all = [&] (G& q) { if (! frame.isTransparent()) { q.setColour (col (T().panel).darker (0.04f)); q.fillRoundedRectangle (r.reduced (0.8f), 14); } else if (! bare) face (q, r, Face::plate, 8, col (T().panel)); if (tabs.size() > 1) { q.setColour (col (T().panelLine, 0.9f)); q.fillRect (R (tray().getX(), tray().getBottom() - 1, tray().getWidth(), 1)); } }; if (! isOpaque()) { all (g); return; }
        const float z = pixels (g); const auto t = tray(); const auto at = (h.root != nullptr ? h.root->getLocalPoint (this, P2()) : P2()) * z; const P2 in (at.x - std::floor (at.x + 0.001f), at.y - std::floor (at.y + 0.001f)); const std::uint64_t k = stir (stir (stir (stir (stir (stir (stir (T().panel, z), t.getWidth()), t.getX()), r.getWidth()), r.getHeight()), in.x), in.y) + (tabs.size() > 1 ? 1 : 0);      // on a page: one picture of the panel and what is behind its corners, made when it changes
        if (ground.isNull() || k != groundKey) { groundKey = k; ground = juce::Image (juce::Image::RGB, juce::jmax (1, (int) std::ceil (r.getWidth() * z + in.x - 0.001f)), juce::jmax (1, (int) std::ceil (r.getHeight() * z + in.y - 0.001f)), false); G q (ground); q.addTransform (juce::AffineTransform::scale (z).translated (in.x, in.y)); q.fillAll (col (T().bg)); face (q, r, Face::plate, 8, col (T().panel), {}, 1); all (q); }
        g.setOpacity (1); g.drawImageTransformed (ground, juce::AffineTransform::translation (-in.x, -in.y).scaled (1 / z));      // set on whole pixels
    }
    Knob& Panel::dial (int c, float cx, float cy, float r, const Str& label, Col k, const DialInfo* d) { const float w = juce::jmax (68.0f, 2 * r + 34); auto& q = add<Knob> (R (cx - w / 2, cy - r - 8, w, 2 * r + 46), c, label, k, d); q.rad = r; return q; }
    Knob& Panel::sideDial (int c, float x, float cy, float r, float w, const Str& label, Col k) { auto& q = add<Knob> (R (x, cy - r - 8, w, 2 * r + 16), c, label, k, nullptr); q.rad = r; q.side = true; return q; }
    void Panel::quiet (R r, std::vector<std::pair<int, Str>> l, Col k) { const float w = r.getWidth() / (float) l.size(); for (size_t i = 0; i < l.size(); ++i) { auto& q = add<Quiet> (R (r.getX() + w * (float) i, r.getY(), w, 34), l[i].first, l[i].second, k); q.last = i + 1 == l.size(); } }
    Menu& Panel::menu (R r, int c, juce::StringArray i) { auto& m = menu (r, std::move (i), [this, c] { return h.geti (c); }, [this, c] (int v) { h.touched = c; h.change (c, (float) v); }); m.ctl = c; return m; }
    Menu& Panel::menu (R r, juce::StringArray i, std::function<int()> a, std::function<void (int)> b) { return add<Menu> (r.withHeight (21), std::move (i), std::move (a), std::move (b)); }
    Seg& Panel::seg (R r, int c, juce::StringArray i) { auto& m = seg (r, std::move (i), [this, c] { return h.geti (c); }, [this, c] (int v) { h.change (c, (float) v); }); m.ctl = c; return m; }
    Seg& Panel::seg (R r, juce::StringArray i, std::function<int()> a, std::function<void (int)> b) { return add<Seg> (r.withHeight (21), std::move (i), std::move (a), std::move (b)); }
    Button& Panel::button (R r, const Str& s, std::function<void()> f) { return add<Button> (r.getHeight() > 1 ? r : r.withHeight (22), s, std::move (f)); }
    Button& Panel::toggle (R r, const Str& s, int c) { auto& b = button (r, s, [this, c] { h.change (c, h.on (c) ? 0.0f : 1.0f); h.remake(); }); b.on = [this, c] { return h.on (c); }; b.ctl = c; return b; }
    Lamp& Panel::lamp (float x, float y, int c, Col k) { auto& l = lamp (x, y, [this, c] { return h.on (c); }, [this, c] (bool o) { h.change (c, o ? 1.0f : 0.0f); }, k); l.ctl = c; return l; }
    Lamp& Panel::lamp (float x, float y, std::function<bool()> a, std::function<void (bool)> b, Col k) { return add<Lamp> (R (18, 18).withCentre ({ x, y }), std::move (a), std::move (b), k); }
    Display& Panel::display (R r, std::function<void (G&, R)> f, bool live) { auto& d = add<Display> (r, std::move (f), live); if (! tabs.empty()) d.glow = tabs[(size_t) juce::jlimit (0, (int) tabs.size() - 1, cur)].colour; return d; }
    Note& Panel::note (R r, const Str& s, Col k, float px, Just j, int w) { return add<Note> (r, s, px, k, j, w); }
    juce::StringArray list (const char* const* n, int k) { juce::StringArray a; for (int i = 0; i < k; ++i) a.add (n[i]); return a; }

    //========================================================================== a modulator's picture
    static void shade (G& g, const juce::Path& p, R r, Col k) { g.setGradientFill (juce::ColourGradient (k.withMultipliedAlpha (0.34f), 0, r.getY(), k.withMultipliedAlpha (0.03f), 0, r.getBottom(), false)); g.fillPath (p); }
    static plant::Set plantSet (Host& h) { return { h.get (glob (uPlantSense)) * 0.01f, h.get (glob (uPlantSmooth)) * 0.01f, (std::uint32_t) h.get (glob (uPlantSeed)) }; }
    void drawSource (G& g, R r, Host& h, int s, Col k, bool live)
    {
        const State& st = h.st(); juce::Path p; const float now_ = h.v.mod[(size_t) s]; const Col core = k.interpolatedWith (juce::Colours::white.withAlpha (k.getFloatAlpha()), 0.25f); auto lit = [&] (const juce::Path& a) { g.setColour (k.withMultipliedAlpha (0.20f)); g.strokePath (a, juce::PathStrokeType (3.8f)); g.setColour (core); g.strokePath (a, juce::PathStrokeType (1.3f)); }; auto dot = [&] (P2 a) { halo (g, a, 7, k, 0.8f); g.setColour (col (Scr().value)); g.fillEllipse (R (3.6f, 3.6f).withCentre (a)); };
        if (s <= mWheel || (s >= mLayer1 && s < mGest1))
        {
            const float v = s >= mMacro1 && s < mGest1 ? h.get (pMacros + s - mMacro1) * 0.01f : live && h.sounding ? now_ : 0.0f, u = md::twoSided (s, st) ? 0.5f * (v + 1) : v, y = r.getBottom() - juce::jlimit (0.0f, 1.0f, u) * r.getHeight(); g.setGradientFill (juce::ColourGradient (k.withMultipliedAlpha (0.42f), 0, y, k.withMultipliedAlpha (0.06f), 0, r.getBottom() + 1, false)); g.fillRect (R (r.getX(), y, r.getWidth(), r.getBottom() - y)); const float yl = juce::jmin (y, r.getBottom() - 1.4f); g.setColour (k.withMultipliedAlpha (0.20f)); g.fillRect (R (r.getX(), yl - 1.2f, r.getWidth(), 3.8f).getIntersection (r)); g.setColour (core); g.fillRect (R (r.getX(), yl, r.getWidth(), 1.3f)); return;
        }
        if (s >= mPlant1)                                                                       // the Plant: the next stretch of its own time, what it will do
        {
            const plant::Set set = plantSet (h); juce::Path q; const int n = 48; for (int i = 0; i < n; ++i) { const float u = (float) i / (float) (n - 1), v = plant::at (set, s - mPlant1, u * 8.0); const P2 at (r.getX() + u * r.getWidth(), r.getBottom() - v * r.getHeight()); if (i == 0) q.startNewSubPath (at); else q.lineTo (at); }
            lit (q); if (live && h.sounding) { g.setColour (core); g.fillEllipse (R (3.4f, 3.4f).withCentre ({ r.getRight() - 1.7f, r.getBottom() - juce::jlimit (0.0f, 1.0f, now_) * r.getHeight() })); } return;
        }
        if (s >= mFlyAngle)                                                                     // the flight: where the sound has just been, the newest at the right. At rest a calm line
        {
            const auto& past = h.flown[(size_t) juce::jmin (3, s - mFlyAngle)]; const int n = h.sounding ? h.flownMany : 0; const bool both = md::twoSided (s, st); auto yOf = [&] (float v) { return r.getBottom() - 1 - (r.getHeight() - 2) * juce::jlimit (0.0f, 1.0f, both ? 0.5f * (v + 1) : v); }; const float zero = yOf (0);
            if (n < 2) { g.setColour (k.withMultipliedAlpha (0.4f)); g.fillRect (R (r.getX(), zero - 0.6f, r.getWidth(), 1.2f)); return; }
            float last = 0; for (int i = 0; i < n; ++i) { const float v = past[(size_t) ((h.flownAt - n + 1 + i + Host::kFlown) % Host::kFlown)], x = r.getRight() - r.getWidth() * (float) (n - 1 - i) / (Host::kFlown - 1), y = yOf (v); if (i == 0 || (both && std::abs (v - last) > 1)) p.startNewSubPath (x, y); else p.lineTo (x, y); last = v; g.setColour (k.withMultipliedAlpha (0.22f)); g.fillRect (R (x - r.getWidth() / (Host::kFlown - 1), juce::jmin (y, zero), r.getWidth() / (Host::kFlown - 1), std::abs (y - zero)).getIntersection (r)); }      // past the back the angle jumps from one side to the other: no line there
            lit (p); if (live) dot ({ r.getRight() - 1, yOf (last) }); return;
        }
        if (s < mLfo1) { const int e = s - mEnv1; if (st.env[(size_t) e].n >= 2) p = pathOf (st.env[(size_t) e], r); else p = EnvPic (envOf (h, e, h.layer), r).path(); }
        else if (s < mRnd1) { const int n = s - mLfo1; const float d = h.get (lfoP (n, oDepth)) * 0.01f; float y[64]; for (int i = 0; i < 64; ++i) y[i] = d * md::lfoShape (h.geti (lfoS (n, hShape)), std::fmod (i / 63.0 * 0.9999 + st.get (lfoS (n, hPhase)) / 360.0, 1.0), st.lfo[(size_t) n]); curvePath (p, y, 64, r.reduced (0, 1), -1, 1); }
        else if (s < mSeq1) { float y[80]; for (int i = 0; i < 80; ++i) y[i] = md::randomAt (st, s - mRnd1, i / 10.0, 0); curvePath (p, y, 80, r.reduced (0, 1), -1, 1); }
        else if (s < mLayer1)
        {
            const int n = s - mSeq1, N = juce::jlimit (1, 64, h.geti (seqS (n, qSteps))), M = juce::jmin (N, 16); const bool both = h.on (seqS (n, qBoth)); const float w = r.getWidth() / (float) M; for (int i = 0; i < M; ++i) { const float v = st.seq[(size_t) n][(size_t) i].value, a = both ? r.getCentreY() : r.getBottom(), y = a - v * r.getHeight() * (both ? 0.5f : 1.0f); const bool on = live && h.sounding && h.v.seqStep[(size_t) n] == i; const R c (r.getX() + w * (float) i, juce::jmin (y, a - 0.8f), w - 1, juce::jmax (0.8f, std::abs (a - y))); g.setColour (k.withMultipliedAlpha (on ? 0.75f : 0.26f)); g.fillRect (c); g.setColour (on ? core : k); g.fillRect (R (c.getX(), y < a ? c.getY() : c.getBottom() - 1.2f, c.getWidth(), 1.2f)); } return;
        }
        else { const auto& c = st.gesture.lane[(size_t) (s - mGest1)]; if (c.n > 0) p = pathOf (c, r); else { g.setColour (k.withMultipliedAlpha (0.4f)); g.fillRect (R (r.getX(), r.getBottom() - 1.2f, r.getWidth(), 1.2f)); return; } }
        auto q = p; q.lineTo (r.getRight(), r.getBottom()); q.lineTo (r.getX(), r.getBottom()); q.closeSubPath(); shade (g, q, r, k); lit (p);
        if (! live || ! h.sounding) return;
        if (s < mLfo1) { const int e = s - mEnv1; const auto& c = h.v.env[(size_t) e][0]; if (h.v.cursors > 0 && c.y > 0.001f) { const P2 d = st.env[(size_t) e].n >= 2 ? P2 (r.getX() + c.x * r.getWidth(), r.getBottom() - c.y * r.getHeight()) : EnvPic (envOf (h, e, h.layer), r).dot (c); dot (d); } }
        else if (s < mRnd1) { const auto& c = h.v.lfo[(size_t) (s - mLfo1)][0]; const float d = h.get (lfoP (s - mLfo1, oDepth)) * 0.01f; if (h.v.cursors > 0) { const double ph = std::fmod (c.x - st.get (lfoS (s - mLfo1, hPhase)) / 360.0 + 1.0, 1.0); dot ({ r.getX() + (float) ph * r.getWidth(), r.getCentreY() - c.y * d * (r.getHeight() - 2) * 0.5f }); } }
        else if (s < mSeq1) dot ({ r.getRight() - 2, r.getCentreY() - now_ * r.getHeight() * 0.5f });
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
        g.setColour (col (Scr().gold, 0.45f)); g.drawEllipse (b, 0.8f); g.setColour (col (Scr().line)); g.fillRect (R (m.x - s, m.y, 2 * s, 0.7f)); g.fillRect (R (m.x, m.y - s, 0.7f, 2 * s)); const P2 at (m.x + x * s, m.y - y * s);
        for (int l = 0; l < kLayers; ++l) { float lx, ly; padLayer (l, lx, ly); const P2 q (m.x + lx * s, m.y - ly * s); const bool on = h.engineOf (l) < kEngines; const float a = juce::jlimit (0.0f, 1.0f, gains[l] * 0.5f); const Col k = slotCol (l, on ? 1.0f : 0.35f); if (on) { g.setColour (k.withMultipliedAlpha (0.12f + 0.6f * a)); g.drawLine ({ at, q }, 0.6f + 1.6f * a); halo (g, q, 17, k, a); } g.setColour (col (T().inset)); g.fillEllipse (R (19, 19).withCentre (q)); g.setColour (k); g.drawEllipse (R (19, 19).withCentre (q), 1.6f); text (g, Str (l + 1), R (20, 16).withCentre (q), plex (12, 2), col (Scr().text, on ? 1.0f : 0.5f), Just::centred);
            if (nm && on) { const float ox = lx > 0.3f ? 14.0f : lx < -0.3f ? -74.0f : -30.0f, oy = std::abs (lx) <= 0.3f ? (ly > 0 ? -26.0f : 12.0f) : -7.0f; text (g, h.layerName (l), R (q.x + ox, q.y + oy, 60, 14), plex (11), col (Scr().text2), lx > 0.3f ? Just::centredLeft : lx < -0.3f ? Just::centredRight : Just::centred); } }
        if (h.st().nPath > 1) { juce::Path p; for (int i = 0; i <= 120; ++i) { float a, c; padPath (h.st(), (float) i / 120.0f, a, c); const P2 q (m.x + a * s, m.y - c * s); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); } g.setColour (col (Scr().trace, 0.6f)); g.strokePath (p, juce::PathStrokeType (1.2f)); }
        halo (g, at, 14, col (Scr().value), 0.8f); g.setColour (col (Scr().value)); g.fillEllipse (R (8, 8).withCentre (at));
    }

    //========================================================================== the foot of every page
    static void keyboard (G& g, R r, Host& h, int lo, int hi)
    {
        auto isB = [] (int n) { n %= 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }; int whites = 0; for (int n = lo; n <= hi; ++n) whites += ! isB (n); const float w = r.getWidth() / (float) whites; float x = r.getX(); std::vector<std::pair<R, int>> blacks;
        for (int n = lo; n <= hi; ++n)
        {
            const int lit = h.sounding ? h.v.keyLit[(size_t) n] : 0; const Col lc = lit > 0 ? slotCol (lit - 1) : Col(); if (isB (n)) { blacks.push_back ({ R (x - w * 0.31f, r.getY(), w * 0.62f, r.getHeight() * 0.62f), n }); continue; }
            const R k (x, r.getY(), w - 1, r.getHeight()); g.setGradientFill (juce::ColourGradient (lit ? lc : col (0xd9cdb2), 0, r.getY(), lit ? lc.brighter (0.15f) : col (0xefe5cf), 0, r.getBottom(), false)); g.fillRect (k); if (n % 12 == 0 && w > 13) text (g, noteName (n), k.withTrimmedTop (r.getHeight() - 14), plex (10), col (0x3a2c2a), Just::centred); x += w;
        }
        for (auto& [k, n] : blacks) { const int lit = h.sounding ? h.v.keyLit[(size_t) n] : 0; g.setColour (col (&T() == &kLight ? 0x2a2f36u : 0x0c0d0eu)); g.fillRect (k); g.setColour (lit ? slotCol (lit - 1) : col (0x23262c)); g.fillRect (k.reduced (1.2f, 0).withTrimmedBottom (4)); }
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
        for (int i = 0; i < 4; ++i) { const float x = 12 + 72.0f * (float) (i % 2), y = top + (H - top - 8) / 2 * (float) (i / 2); p.toggle (R (x, y, 68, (H - top - 8) / 2 - 4), box[i].n, box[i].c); }
        auto held = std::make_shared<int> (-1); const R kr (166, top, p.pad > 8 ? 896.0f : 920.0f, H - top - 8); auto& d = p.display (kr, [&h] (G& g, R r) { keyboard (g, r, h, 24, 96); }); d.grid = false; d.tip = "Click to play.";
        d.mouse = [&h, held, kr] (const juce::MouseEvent& e, int what) { if (what > 2) return; const int n = what == 2 ? -1 : keyAt (e.position, kr.withZeroOrigin(), 24, 96); if (n == *held) return; if (*held >= 0) h.p.keys.noteOff (1, *held, 0); *held = n; if (n >= 0) h.p.keys.noteOn (1, n, 0.8f); };
        p.note (R (1094, top - 1, 150, 14), "Notes go to", col (T().muted), 11); p.seg (R (1092, top + 14, 166, 21), glob (uNotesTo), list (names::notesTo));
        for (int l = 0; l < kLayers; ++l) { const int c = layerS (l, sRouteNotes); auto& b = p.button (R (1100 + 19.0f * (float) l, top + 42, 17, 18), Str (l + 1), [&h, c] { h.change (c, h.on (c) ? 0.0f : 1.0f); }); b.on = [&h, c] { return h.on (c); }; b.fill = slotPage (l); b.px = 11; b.tip = "Layer " + Str (l + 1) + " takes notes."; }
    }
    void openKeys (Host& h)
    {
        const int H = h.root != nullptr ? h.root->getHeight() : 820; sheet (h, R (8, (float) H - 130, 1264, 106), { { "Keys", col (T().accent) } }, [] (Panel& p, int) { keysTab (p, 8); }, 0);
    }
    std::unique_ptr<Display> sourceCell (Host& h, int s, bool quiet)      // one modulator: drag it onto a dial, or click it for a list (in FORCES: for its own tab)
    {
        struct Cell : Display { using Display::Display; int s = 0; void tick() override { if (! h.sounding || ((h.beat + s) & 1) == 0) Display::tick(); }      // 15 a second
            void mouseDown (const juce::MouseEvent&) override { h.dragSrc = 0; } void mouseDrag (const juce::MouseEvent& e) override { h.dragSource (*this, e, s); }
            void mouseUp (const juce::MouseEvent& e) override { if (h.dropSource (*this, e) || ! getLocalBounds().contains (e.getPosition())) return; auto* H = &h; const int q = s; h.lastSrc = q; if (h.page == 3) { forcesShowSource (h, q); return; } pickDest (h, *this, [H, q] (int d) { H->connect (q, d); }); } };
        auto c = std::make_unique<Cell> (h, [&h, s, quiet] (G& g, R q) { const int used = h.rowsFrom (s); const Col k = srcCol (s, false).withMultipliedAlpha (used ? 1.0f : 0.5f); if (quiet && used == 0) { g.setColour (col (T().panel)); g.fillRect (q); g.setColour (col (T().line2)); g.drawRect (q, 1.0f); cnc::ui::text (g, srcShort (s), q, fell (wide (srcShort (s), fell (12.0f)) > q.getWidth() - 2 ? 10.5f : 12.0f), col (T().muted), Just::centred); return; } if (q.getHeight() < 28) { g.setColour (k); g.fillRect (q.withTrimmedTop (q.getHeight() - 3)); const float count_ = quiet && used > 1 && wide (srcShort (s), fell (11.0f)) <= q.getWidth() - 10 ? 8.0f : 0.0f; text (g, srcShort (s), q.withTrimmedBottom (2).withTrimmedRight (count_), fell (wide (srcShort (s), fell (13.5f)) > q.getWidth() - 2 - count_ ? 11.0f : 13.5f), col (used ? Scr().text : Scr().muted), Just::centred); if (used > 1 && (count_ > 0 || ! quiet)) text (g, Str (used), q.withTrimmedRight (3).withTrimmedBottom (2), plex (10, 1), srcCol (s, false), Just::centredRight); return; } g.setColour (k); g.fillRect (q.withHeight (2)); text (g, srcShort (s), R (q.getX() + 2, q.getY() + 3, q.getWidth() - 3, 12), plex (10, 1), col (used ? Scr().text : Scr().muted)); if (used > 1) text (g, Str (used), R (q.getX(), q.getY() + 3, q.getWidth() - 1, 12), plex (10, 1), k, Just::centredRight); drawSource (g, q.withTrimmedTop (q.getHeight() < 40 ? 15.0f : 19.0f).reduced (3, q.getHeight() < 40 ? 2.0f : 3.0f), h, s, k, true); });
        c->s = s; c->grid = false; c->tip = "Drag " + srcName (s) + " onto a dial to move it, with Alt the other way, or click it for a list." + (h.rowsFrom (s) == 0 ? Str() : " It moves " + Str (h.rowsFrom (s)) + (h.rowsFrom (s) == 1 ? " control now." : " controls now."));
        return c;
    }
    std::vector<int> stripSources() { std::vector<int> o; for (int s = 1; s < kSources; ++s) if (! (s >= mMacro1 && s < mGest1)) o.push_back (s); return o; }
    static void modStrip (Panel& p)
    {
        Host& h = p.h; const auto all = stripSources(); const size_t row = (all.size() + 1) / 2; const float one = ((float) p.getWidth() - 4) / (float) row, tall = ((float) p.getHeight() - 33) / 2;      // two rows, so that the names are readable
        for (size_t i = 0; i < all.size(); ++i) { auto c = sourceCell (h, all[i]); c->setBounds (R (2 + one * (float) (i % row), 30 + tall * (float) (i / row), one - 2, tall - 2).toNearestInt()); p.addAndMakeVisible (*c); p.kids.push_back (std::move (c)); }
    }
    Panel& footBar (Page& pg, R r, int openTab, bool six)
    {
        const Col a = col (T().accent), sq = col (T().fam[famSeq]); std::vector<Panel::Tab> t; if (! six) t = { { "Modulators", a }, { "Macros", a }, { "Keyboard", a } };
        else t = { { "Macros", a }, { "Keyboard", a }, { "Chord", sq, 0, [&pg] { return pg.h.on (glob (uChordOn)); } }, { "Arp", sq, 0, [&pg] { return pg.h.on (glob (uArpOn)); } }, { "Stutter", sq, 0, [&pg] { return pg.h.on (glob (uStutOn)); } }, { "Voicing", a } };
        auto& p = pg.panel (r, t, [six, sq] (Panel& p, int tab)
        {
            Host& h = p.h; if (! six) { if (tab == 0) modStrip (p); else if (tab == 1) macros (p, 60, 22); else keysTab (p, 35); return; }
            const Col m = col (T().muted); auto cap = [&] (float x, float y, const char* s, float w) { p.note (R (x, y, w, 14), s, m, 11); };
            switch (tab)
            {
                case 0: { const float x0 = p.tray().getRight() + 12, w = ((float) p.getWidth() - 10 - x0 + 6) / 8; for (int m = 0; m < 8; ++m) { const auto& nm = h.st().macroName[(size_t) m]; auto& k = p.add<Knob> (R (x0 + w * (float) m, 3, w - 6, 38), pMacros + m, nm[0] ? Str (nm.data()) : Str (control (pMacros + m).name).fromLastOccurrenceOf (" ", false, false), col (T().accent)); k.side = true; k.rad = 11; k.dragPx = 240; } break; }
                case 1: keysTab (p, 38); break;
                case 2: p.lamp (17, 47, glob (uChordOn), sq); p.note (R (30, 39, 96, 16), "Chord player", col (T().text), 12, Just::centredLeft, 1); cap (134, 41, "Key", 34); p.menu (R (168, 37, 118, 21), glob (uKey), list (names::key)); cap (134, 72, "Mode", 34); p.menu (R (168, 68, 118, 21), glob (uMode), list (names::mode)).arrows = false; cap (298, 41, "Chord", 44); p.menu (R (342, 37, 140, 21), glob (uChord), list (names::chord)); cap (298, 72, "Voicing", 44); p.menu (R (342, 68, 140, 21), glob (uVoicing), list (names::voicing));
                    p.display (R (496, 34, 316, 60), [&h] (G& g, R r) { int o[7]; const int k = 60 + h.geti (glob (uKey)), n = ply::chordOf (h.st(), k, o); text (g, "The key " + noteName (k) + " plays", R (r.getX() + 8, r.getY() + 3, 100, 14), plex (11), col (Scr().muted)); keyboard (g, r.withTrimmedTop (18).reduced (5, 3), h, 48, 95); for (int i = 0; i < n; ++i) text (g, noteName (o[i]), R (r.getX() + 108 + 28.0f * (float) i, r.getY() + 3, 28, 14), plex (12, 1), col (Scr().fam[famSeq])); }).grid = false;
                    p.sideDial (glob (uStrum), 824, 64, 19, 106, "Strum", sq); p.sideDial (glob (uChordSpread), 932, 64, 19, 106, "Spread", sq); p.sideDial (glob (uTilt), 1040, 64, 19, 106, "Tilt", sq); p.sideDial (glob (uHuman), 1148, 64, 19, 106, "Human", sq); break;
                case 3: p.lamp (17, 47, glob (uArpOn), sq); p.note (R (30, 39, 96, 16), "Arpeggiator", col (T().text), 12, Just::centredLeft, 1); cap (134, 41, "Order", 34); p.menu (R (168, 37, 150, 21), glob (uArpOrder), list (names::order)); cap (134, 72, "Rate", 34); p.menu (R (168, 68, 66, 21), glob (uArpRate), list (names::rate)).arrows = false; p.seg (R (240, 68, 78, 21), glob (uArpFeel), { "S", "T", "D" });
                    p.display (R (330, 35, 330, 58), [&h] (G& g, R r) { const auto& pt = h.st().pattern[(size_t) h.geti (glob (uPattern))]; const int n = juce::jlimit (1, 64, h.geti (glob (uArpSteps))); const float w = r.getWidth() / (float) n; for (int i = 0; i < n; ++i) { const auto& s = pt.step[(size_t) i]; const bool nowS = h.sounding && h.v.arpStep == i; if (s.rest) { g.setColour (col (Scr().muted)); g.fillRect (R (r.getX() + w * ((float) i + 0.3f), r.getCentreY(), w * 0.4f, 1)); continue; } const float v = (float) s.velocity / 127.0f; g.setColour (nowS ? col (Scr().value) : col (Scr().fam[famSeq], s.note >= 0 ? 0.9f : 0.5f)); const float y = r.getBottom() - 4 - v * (r.getHeight() - 10); g.fillRect (R (r.getX() + w * (float) i + 1, y, juce::jmax (1.0f, (w - 2) * juce::jmin (1.0f, (float) s.length / 100.0f)), r.getBottom() - 4 - y)); } });
                    p.sideDial (glob (uArpSteps), 676, 64, 19, 120, "Steps", sq); p.sideDial (glob (uArpOct), 800, 64, 19, 120, "Octaves", sq); p.sideDial (glob (uArpGate), 924, 64, 19, 120, "Gate", sq); p.sideDial (glob (uArpSwing), 1048, 64, 19, 120, "Swing", sq); p.toggle (R (1180, 37, 72, 22), "Latch", glob (uLatch)); p.toggle (R (1180, 67, 72, 22), "Retrig", glob (uRetrig)); break;
                case 4: p.lamp (17, 47, glob (uStutOn), sq); p.note (R (30, 39, 96, 16), "Stutter", col (T().text), 12, Just::centredLeft, 1); { auto& k = p.add<Num> (R (134, 37, 120, 21), glob (uStutKey), "Hold key", sq); k.fmt = [] (float v) { return noteName (juce::roundToInt (v)); }; } p.add<Num> (R (134, 68, 120, 21), glob (uStutBars), "Bars", sq); p.menu (R (262, 37, 120, 21), glob (uStutGrid), list (names::rate)).prefix = "Grid "; p.toggle (R (262, 68, 120, 21), "Next beat", glob (uStutNext));
                    p.display (R (394, 34, 330, 60), [&h] (G& g, R r) { static const char* const ln[] = { "Repeat", "Reverse", "Tape stop", "Freeze", "Silence" }; for (int l = 0; l < 5; ++l) { const float y = r.getY() + r.getHeight() * (float) l / 5; text (g, ln[l], R (r.getX() + 4, y, 50, r.getHeight() / 5), plex (10), col (Scr().muted)); } const auto& s = h.st(); const float x0 = r.getX() + 52, w = (r.getWidth() - 54) / juce::jmax ((double) 1.0f, (float) h.geti (glob (uStutBars)) * 4 / md::rateBeats (h.geti (glob (uStutGrid)))); for (int i = 0; i < s.nStutter; ++i) { const auto& b = s.stutter[(size_t) i]; g.setColour (col (Scr().fam[famSeq], 0.8f)); g.fillRect (R (x0 + w * b.start, r.getY() + r.getHeight() * b.lane / 5 + 2, juce::jmax (2.0f, w * b.len - 1), r.getHeight() / 5 - 4)); } if (h.v.stutPos >= 0 && h.sounding) { g.setColour (col (Scr().value)); g.fillRect (R (x0 + h.v.stutPos * (r.getWidth() - 54), r.getY(), 1.2f, r.getHeight())); } }).grid = false;
                    p.sideDial (glob (uStutTone), 740, 64, 19, 124, "Tone", sq); p.sideDial (glob (uStutFade), 868, 64, 19, 124, "Fade", sq); p.sideDial (glob (uStutStop), 996, 64, 19, 124, "Stop", sq); p.sideDial (glob (uStutMix), 1124, 64, 19, 124, "Mix", sq); break;
                default: { cap (14, 41, "Play", 56); p.seg (R (72, 37, 220, 21), glob (uPoly), list (names::poly)); cap (14, 72, "When full", 56); p.seg (R (72, 68, 220, 21), glob (uSteal), list (names::steal)); p.add<Num> (R (302, 37, 104, 21), glob (uVoices), "Voices", col (T().value)); p.add<Num> (R (302, 68, 104, 21), glob (uBendUp), "Bend", col (T().value)); cap (418, 41, "Same note", 100); p.menu (R (416, 68, 160, 21), glob (uSameNote), list (names::same));
                    p.display (R (588, 35, 116, 58), [&h] (G& g, R r) { const int n = juce::jlimit (1, 32, h.geti (glob (uVoices))), v = h.sounding ? h.v.voices : 0; text (g, Str (v) + " of " + Str (n) + " sound", R (r.getX() + 8, r.getY() + 3, r.getWidth() - 12, 14), plex (11), col (Scr().muted)); const float w = (r.getWidth() - 16) / 16; for (int i = 0; i < n; ++i) { const R c (r.getX() + 8 + w * (float) (i % 16), r.getY() + 21 + 16.0f * (float) (i / 16), w - 3, 13); g.setColour (i < v ? col (Scr().trace) : col (Scr().line)); g.fillRect (c); } }).grid = false;
                    { const int c[] = { glob (uGlide), glob (uDrift), glob (uAnalog), glob (uSpread), glob (uRoom), glob (uWidth), glob (uA4) }; const char* const n[] = { "Glide", "Drift", "Analog", "Spread", "Room", "Width", "Tuning" }; for (int i = 0; i < 7; ++i) p.dial (c[i], 750 + 76 * i, 45, 12, n[i], col (T().value)); } }
            }
                    if (tab > 0) for (auto& k : p.kids) k->setTopLeftPosition (12 + juce::roundToInt ((float) (k->getX() - 8) * 0.976f), k->getY() + 4);      // laid out for 1264 across
        }); p.cur = openTab; if (six) { p.pad = 10; p.trayY = 9; p.trayH = 26; }
        if (! six) { auto place = [&p] (int t) { p.setBounds (t == 0 ? juce::Rectangle<int> (8, 720, 1264, 78) : juce::Rectangle<int> (8, 678, 1264, 120)); p.toFront (false); }; p.onTab = place; place (openTab); }
        return p;
    }
}

//============================================================================== presets of one source or one effect
namespace cnc::ui
{
    namespace
    {
        const char* const kModuleFx[kFx] = { "Drive", "Chorus", "Transient", "EQ", "Compressor", "Tape stop", "Delay", "Grain", "Afterimage", "Reverb" };
        int factoryCount (int engine, int fx) { return fx >= 0 ? modules::kEach : modules::count (engine); }
        juce::StringArray moduleNames (int engine, int fx)      // the factory presets, then the player's own
        {
            juce::StringArray a; for (int i = 0; i < factoryCount (engine, fx); ++i) a.add (fx >= 0 ? modules::effect (fx, i).name : modules::source (engine, i).name);
            for (const auto& f : CabalProcessor::moduleFiles (engine, fx)) a.add (f.getFileNameWithoutExtension()); return a;
        }
        Str& moduleShown (Host& h, int layer, int fx) { return fx >= 0 ? h.p.desk.fxPreset[(size_t) fx] : h.p.desk.srcPreset[(size_t) layer]; }
        void loadModule (Host& h, int layer, int fx, int index)
        {
            const int e = fx >= 0 ? 0 : h.engineOf (layer); if (fx < 0 && e >= kEngines) return; const auto all = moduleNames (e, fx); if (! juce::isPositiveAndBelow (index, all.size())) return;
            h.p.applyModule (e, fx, index, fx >= 0 ? -1 : layer); moduleShown (h, layer, fx) = all[index]; if (fx < 0) h.p.desk.srcEngine[(size_t) layer] = e;
            h.status = all[index] + (index < factoryCount (e, fx) ? ". " + Str (fx >= 0 ? modules::effect (fx, index).about : modules::source (e, index).about) + "." : "."); h.audition(); h.remake();
        }
        struct ModuleName : Ctl      // the name of a preset to be saved
        {
            ModuleName (Host& x, int layer_, int fx_) : Ctl (x), layer (layer_), fx (fx_) { setTitle ("Name"); setWantsKeyboardFocus (true); } int layer, fx; Str name; bool asked = false;
            void tick() override { if (! asked && isShowing()) { asked = true; edit(); } }
            void paint (G& g) override { const auto r = getLocalBounds().toFloat(); g.setColour (col (T().inset)); g.fillRoundedRectangle (r, 7); ring (g, r, 7); if (box == nullptr) text (g, name.isEmpty() ? Str ("Click to type a name") : name, r.reduced (9, 0), plex (12), col (Scr().text)); }
            void mouseUp (const juce::MouseEvent&) override { edit(); }
            void edit() { typeIn (getLocalBounds().toFloat(), name, [this] (const Str& s) -> Str { name = s.trim(); return save(); }); if (box != nullptr) { box->setTextToShowWhenEmpty ("Type a name", col (Scr().muted)); box->onTextChange = [this] { if (box != nullptr) name = box->getText().trim(); }; } }
            Str save() { if (name.isEmpty()) return "Type a name."; if (! h.p.saveModule (name, layer, fx)) return "This could not be saved."; moduleShown (h, layer, fx) = name; if (fx < 0) h.p.desk.srcEngine[(size_t) layer] = h.engineOf (layer); h.status = name + " is saved."; h.remake(); closeSheet (h); return {}; }
        };
        void saveModuleSheet (Host& h, int layer, int fx)
        {
            sheet (h, R (390, 200, 500, 88), { { "Save as preset", col (T().accent) } }, [layer, fx] (Panel& p, int)
            {
                Host& H = p.h; sheetHead (p, "Save", fx >= 0 ? "This effect as it is now, under a name of your own." : "This layer's source as it is now, under a name of your own."); auto* n = &p.add<ModuleName> (R (12, 46, 380, 28), layer, fx); auto& b = p.button (R (400, 46, 88, 28), "Save", [n, &H] { if (const Str why = n->save(); why.isNotEmpty()) { H.status = why; n->edit(); } }); b.primary = true;
            }, 0);
        }
    }
    void moduleMenu (Host& h, juce::Component& at, int layer, int fx)
    {
        const int e = fx >= 0 ? 0 : h.engineOf (layer); if (fx < 0 && e >= kEngines) { h.status = "This layer has no engine yet."; return; }
        const auto all = moduleNames (e, fx); juce::PopupMenu m; Host* H = &h; juce::Component::SafePointer<juce::Component> root (h.root);
        m.addSectionHeader (fx >= 0 ? Str (kModuleFx[fx]) + " presets" : Str (kEngineName[e]) + " presets");
        const int factory = factoryCount (e, fx); const bool families = fx < 0 && e == eLegion; juce::PopupMenu family; Str heading; bool here = false;      // Legion: a submenu for each family of models
        const auto closeFamily = [&] { if (heading.isNotEmpty()) m.addSubMenu (heading, family, true, juce::Image(), here); family = {}; heading = {}; here = false; };
        for (int i = 0; i < all.size(); ++i)
        {
            if (i == factory) { closeFamily(); m.addSectionHeader ("Your own"); }
            const bool on = moduleShown (h, layer, fx) == all[i]; Str label = all[i]; const bool grouped = families && i < factory;
            if (grouped)
            {
                const int model = modules::legionModel (i); const Str group (kModelGroup[modelGroup (model)].name), name (kModel[model].name);
                if (group != heading) { closeFamily(); heading = group; }
                if (! label.containsIgnoreCase (name)) label << "  (" << name << ")"; here = here || on;
            }
            (grouped ? family : m).addItem (label, true, on, [H, root, layer, fx, i] { if (root != nullptr) loadModule (*H, layer, fx, i); });
        }
        closeFamily();
        m.addSeparator(); m.addItem ("Save as preset...", [H, root, layer, fx] { if (root != nullptr) saveModuleSheet (*H, layer, fx); });
        if (fx >= 0) m.addItem ("Open in Crypt", [H, root] { if (root != nullptr) H->goTo (2); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&at).withParentComponent (h.root));
    }
    void stepModule (Host& h, int layer, int fx, int by)
    {
        const int e = fx >= 0 ? 0 : h.engineOf (layer); if (fx < 0 && e >= kEngines) return; const auto all = moduleNames (e, fx); int at = all.indexOf (moduleShown (h, layer, fx));
        if (fx < 0 && h.p.desk.srcEngine[(size_t) layer] != e) at = -1;
        at = at < 0 ? (by > 0 ? 0 : all.size() - 1) : (at + by + all.size()) % all.size(); loadModule (h, layer, fx, at);
    }
    Str ModulePill::words() const
    {
        const int e = fx >= 0 ? 0 : h.engineOf (layer); if (fx < 0 && e >= kEngines) return "No source";
        const auto& n = moduleShown (h, layer, fx); return n.isEmpty() || (fx < 0 && h.p.desk.srcEngine[(size_t) layer] != e) ? Str ("Presets") : n;
    }
    void ModulePill::tick() { const auto n = words(); if (n != was) { was = n; repaint(); } }
    void ModulePill::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); flatKey (g, r.reduced (1), hot); if (key) ring (g, r, kBtn);
        for (int side = 0; side < 2; ++side) { const float x = side == 0 ? 11.0f : r.getWidth() - 11, d = side == 0 ? -3.0f : 3.0f, y = r.getCentreY(); juce::Path p; p.startNewSubPath (x - d * 0.5f, y - 4); p.lineTo (x + d * 0.6f, y); p.lineTo (x - d * 0.5f, y + 4); g.setColour (col (hot ? T().text : T().muted)); g.strokePath (p, juce::PathStrokeType (1.4f)); }
        text (g, words(), r.reduced (20, 0), plex (11.5f, 1), col (T().text), Just::centred);
    }
    void ModulePill::mouseUp (const juce::MouseEvent& e)
    {
        if (! getLocalBounds().contains (e.getPosition())) return; if (e.x < 22) stepModule (h, layer, fx, -1); else if (e.x > getWidth() - 22) stepModule (h, layer, fx, 1); else moduleMenu (h, *this, layer, fx);
    }
    bool ModulePill::keyPressed (const juce::KeyPress& k)
    {
        if (k.isKeyCode (juce::KeyPress::leftKey) || k.isKeyCode (juce::KeyPress::rightKey)) { stepModule (h, layer, fx, k.isKeyCode (juce::KeyPress::leftKey) ? -1 : 1); return true; }
        if (k.isKeyCode (juce::KeyPress::returnKey)) { moduleMenu (h, *this, layer, fx); return true; }
        return false;
    }
}

//============================================================================== the large toy
namespace cnc::ui
{
    BigToy::BigToy (Host& x, int layer, int fx_) : Ctl (x), l (layer), fx (fx_) { setTitle (fx_ >= 0 ? "Toy of the effect" : "Toy of layer " + Str (layer + 1)); setMouseCursor (juce::MouseCursor::DraggingHandCursor); tip = words(); }
    toys::Grab BigToy::grabbed() const { return fx >= 0 ? toys::grabFx (fx) : toys::grab (h.engineOf (l)); }
    R BigToy::box() const { const float W = (float) getWidth(), H = (float) getHeight() - (corner ? 18.0f : 24.0f), s = juce::jmin (W / 1.05f, H); return R (s * 1.05f, s).withCentre ({ W * 0.5f, (corner ? 1.0f : 6.0f) + H * 0.5f }); }
    Str BigToy::words() const      // "Pull the ribbon: Frame, Morph": the dials by the names they have now, which change with a layer's model
    {
        const auto g = grabbed(); if (g.hint == nullptr) return {}; const Str all (g.hint); const int e = fx >= 0 ? -1 : h.engineOf (l); if (e < 0 || e >= kEngines || g.dialX < 0 || g.dialY < 0 || g.dialX >= kDials || g.dialY >= kDials) return all;
        return all.upToFirstOccurrenceOf (": ", true, false) + dialInfo (e, g.dialX, h.mode (l)).name + ", " + dialInfo (e, g.dialY, h.mode (l)).name;
    }
    void BigToy::tick()
    {
        {   // the pad is shown only when something is routed to one of the two dials
            const auto g = grabbed(); std::array<float, 4> now {}; bool routed = false; float at_[2] = { 0.5f, 0.5f }, to[2] = { 0.5f, 0.5f };
            for (int k = 0; k < 2; ++k)
            {
                const int d = k == 0 ? g.dialX : g.dialY; if (d < 0 || d >= (fx >= 0 ? juce::jmin (6, kFxDials[fx]) : 6)) continue; const int c = fx >= 0 ? fxP (fx, d) : layerP (l, d);
                for (const auto& row : h.st().row) routed = routed || (row.used() && row.dest == c);
                at_[k] = normOf (control (c), h.get (c)); to[k] = juce::jlimit (0.0f, 1.0f, at_[k] + (h.sounding ? h.v.live[(size_t) c] : 0.0f));
            }
            if (routed) now = { at_[0], at_[1], to[0], to[1] }; if (now != ghost) { ghost = now; repaint(); }
        }
        const int w = juce::roundToInt (box().getWidth() * 1.5f), hh = juce::roundToInt (box().getHeight() * 1.5f); if (w > 0 && hh > 0 && (fx >= 0 ? toy.updateFx (h, fx, w, hh) : toy.update (h, l, w, hh))) repaint(); }
    void BigToy::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); g.setColour (col (T().inset)); g.fillRoundedRectangle (r, 12); toy.draw (g, box());
        // where the two dials are set (solid), and where modulation is pushing them right now (ring)
        if (const auto g_ = grabbed(); (g_.dialX >= 0 || g_.dialY >= 0) && ghost != std::array<float, 4> {})
        {
            const float side = corner ? 38.0f : 56.0f; const R pad (r.getRight() - side - 8, r.getBottom() - side - (corner ? 22.0f : 28.0f), side, side); g.setColour (col (Scr().inset, 0.8f)); g.fillRoundedRectangle (pad, 6); g.setColour (col (Scr().line2)); g.drawRoundedRectangle (pad, 6, 1); const R in = pad.reduced (6);
            auto at_ = [&] (float x, float y) { return P2 (in.getX() + in.getWidth() * x, in.getBottom() - in.getHeight() * y); }; const P2 set_ = at_ (ghost[0], ghost[1]), now_ = at_ (ghost[2], ghost[3]);
            g.setColour (col (Scr().value, 0.5f)); g.drawLine ({ set_, now_ }, 1.0f); g.setColour (col (Scr().text)); g.fillEllipse (R (6, 6).withCentre (set_));
            if (set_.getDistanceFrom (now_) > 1.5f) { g.setColour (col (Scr().value)); g.drawEllipse (R (8, 8).withCentre (now_), 1.6f); }
        }
        const Str hint = words(); if (hint.isEmpty()) return; if (tip != hint) tip = hint;
        const float px = corner ? 10.5f : 11.5f; g.setColour (col (Scr().muted)); g.setFont (plex (px)); g.drawFittedText (hint, r.withTrimmedTop (r.getHeight() - (corner ? 17.0f : 20.0f)).translated (0, corner ? -3.0f : -4.0f).reduced (4, 0).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
    void BigToy::mouseDown (const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu()) return; const auto g = grabbed(); auto at = [this] (int d) { return d < 0 || d >= (fx >= 0 ? juce::jmin (6, kFxDials[fx]) : 6) ? -1 : fx >= 0 ? fxP (fx, d) : layerP (l, d); };
        cx = at (g.dialX); cy = at (g.dialY); lastAt = e.position; for (int c : { cx, cy }) if (c >= 0) h.p.begin (c);
    }
    void BigToy::mouseDrag (const juce::MouseEvent& e)
    {
        const float f = e.mods.isShiftDown() ? 0.1f : 1.0f, dx = (e.position.x - lastAt.x) * f / 240, dy = (lastAt.y - e.position.y) * f / 240; lastAt = e.position;
        auto move = [this] (int c, float d) { if (c >= 0 && d != 0) h.p.setValue (c, valueOf (control (c), normOf (control (c), h.get (c)) + d)); };
        move (cx, dx); move (cy, dy);
        const int engine = fx >= 0 ? -1 : h.engineOf (l);
        auto value = [this, engine] (int c)      // as the dial itself writes it
        {
            const int k = c - layerP (l, 0); if (engine >= 0 && engine < kEngines && k >= 0 && k < kDials) { const auto& i = dialInfo (engine, k, h.mode (l)); const float v = warp (normOf (control (c), h.get (c)), i.lo, i.hi, i.centre); if (const char* w = legionWord (&i, v)) return Str (w); return show (v, i.unit, i.decimals, i.lo < 0 && i.hi > 0); }
            const auto& p = control (c); return show (h.get (c), p.unit, p.decimals, p.lo < 0);
        };
        Str both; for (int c : { cx, cy }) if (c >= 0) both << (both.isEmpty() ? "" : ",   ") << h.destName (c) << ": " << value (c);
        if (both.isNotEmpty()) h.status = both;
    }
    void BigToy::mouseUp (const juce::MouseEvent&) { for (int c : { cx, cy }) if (c >= 0) h.p.end (c); cx = cy = -1; }
    void pickAlgorithm (Host& h, int l, int algorithm)
    {
        h.change (layerS (l, sOpt), (float) algorithm);
        if (h.get (layerP (l, 2)) < 0.0005f && h.get (layerP (l, 3)) < 0.0005f) { h.change (layerP (l, 2), 0.5f); h.change (layerP (l, 3), 0.5f); }      // Level 3 and Level 4 to 50 %
    }
}
