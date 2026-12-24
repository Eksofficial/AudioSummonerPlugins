#include "ConclaveLook.h"
#include "ConclaveFonts.h"
#include "GrimoireFonts.h"
#include "SkMotion.h"
#include <map>
#include <tuple>

namespace cnc::ui
{
    //========================================================================== tokens
    static const Theme* now = &kDark;
    const Theme& T() { return *now; }
    void setLight (bool l) { now = l ? &kLight : &kDark; }
    static juce::File lightFile() { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AudioSummoner").getChildFile ("light-mode.txt"); }
    bool savedLight() { return lightFile().loadFileAsString().contains ("light=1"); }
    void saveLight (bool l) { const auto f = lightFile(); f.getParentDirectory().createDirectory(); f.replaceWithText (l ? "light=1\n" : "light=0\n"); }
    static juce::File openFile() { return lightFile().getSiblingFile ("conclave-window.txt"); }
    int savedOpen() { const auto s = openFile().loadFileAsString(); return s.contains ("open=") ? juce::jlimit (-1, 2, s.fromFirstOccurrenceOf ("open=", false, false).getIntValue()) : -1; }
    void saveOpen (int m) { const auto f = openFile(); f.getParentDirectory().createDirectory(); f.replaceWithText ("open=" + Str (m) + "\n"); }
    static float lumOf (Col c) { auto f = [] (float x) { return x <= 0.03928f ? x / 12.92f : std::pow ((x + 0.055f) / 1.055f, 2.4f); }; return 0.2126f * f (c.getFloatRed()) + 0.7152f * f (c.getFloatGreen()) + 0.0722f * f (c.getFloatBlue()); }
    Col inkOn (Col fill) { return lumOf (fill) > 0.18f ? col (0x0c0d0e) : col (0xfbf8ef); }
    static int famOf (int s) { return familyOf (s); }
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
        if (s < mFlyAngle) return "Gesture " + Str (s - mGest1 + 1);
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
        static const char* const fl[] = { "ANG", "DIST", "SPD", "NEAR" }; return fl[juce::jmin (3, s - mFlyAngle)];
    }
    juce::Font plex (float px, int w)
    {
        using namespace ConclaveFonts;
        static const juce::Typeface::Ptr f[3] = { juce::Typeface::createSystemTypefaceFor (IBMPlexSansCondensedRegular_ttf, (size_t) IBMPlexSansCondensedRegular_ttfSize),
                                                  juce::Typeface::createSystemTypefaceFor (IBMPlexSansCondensedMedium_ttf, (size_t) IBMPlexSansCondensedMedium_ttfSize),
                                                  juce::Typeface::createSystemTypefaceFor (IBMPlexSansCondensedSemiBold_ttf, (size_t) IBMPlexSansCondensedSemiBold_ttfSize) };
        return juce::Font (juce::FontOptions (f[juce::jlimit (0, 2, w)]).withPointHeight (px));
    }
    juce::Font mono (float px)
    {
        static const juce::Typeface::Ptr f = juce::Typeface::createSystemTypefaceFor (ConclaveFonts::IBMPlexMonoMedium_ttf, (size_t) ConclaveFonts::IBMPlexMonoMedium_ttfSize);
        return juce::Font (juce::FontOptions (f).withPointHeight (px)).withExtraKerningFactor (-0.03f);
    }
    juce::Font fell (float px)
    {
        static const juce::Typeface::Ptr f = juce::Typeface::createSystemTypefaceFor (GrimoireFonts::IMFellEnglishSC_ttf, (size_t) GrimoireFonts::IMFellEnglishSC_ttfSize);
        return juce::Font (juce::FontOptions (f).withPointHeight (px));
    }

    //========================================================================== drawing
    void (*textCheck) (const char*, const Str&, float, float) = nullptr;
    bool (*textHook) (G&, const Str&, R, const juce::Font&, Col, Just) = nullptr;
    float wide (const Str& s, const juce::Font& f) { return juce::GlyphArrangement::getStringWidth (f, s); }
    void snug (const Str& s, const juce::Font& f, float box) { if (textCheck != nullptr && s.isNotEmpty()) if (const float n = wide (s, f); n + 8 > box) textCheck ("TIGHT", s, n, box); }
    void text (G& g, const Str& s, R r, const juce::Font& f, Col c, Just j) { if (s.isEmpty() || (textHook != nullptr && textHook (g, s, r, f, c, j))) return; if (textCheck != nullptr) if (const float n = wide (s, f); n > r.getWidth() + 0.6f) textCheck ("CUT", s, n, r.getWidth()); g.setFont (f); g.setColour (c); g.drawText (s, r, j, true); }
    juce::Path tile (R r, float c) { juce::Path p; p.addRoundedRectangle (r, c); return p; }
    //========================================================================== surfaces
    static float boxAt (float x, float y, float w, float h, float c) { const float a = std::abs (x) - w + c, b = std::abs (y) - h + c; return std::sqrt (juce::jmax (a, 0.0f) * juce::jmax (a, 0.0f) + juce::jmax (b, 0.0f) * juce::jmax (b, 0.0f)) + juce::jmin (0.0f, juce::jmax (a, b)) - c; }      // how far outside a round-cornered box; w, h: half of it
    static float soft (float d, float s) { const float t = juce::jlimit (0.0f, 1.0f, 0.5f - d / (2 * s)); return t * t * (3 - 2 * t); }                      // a shadow's edge, s wide each way
    struct Ink { float r = 0, g = 0, b = 0, a = 0; void lay (Col c, float k) { k *= c.getFloatAlpha(); if (k <= 0) return; k = juce::jmin (1.0f, k); r += (c.getFloatRed() - r) * k; g += (c.getFloatGreen() - g) * k; b += (c.getFloatBlue() - b) * k; a += (1 - a) * k; } };      // premultiplied: each layer over what is there
    void face (G& g, R r, Face f, float cr, Col body, Col around, int rings)
    {
        const float z = juce::jmax (0.5f, g.getInternalContext().getPhysicalPixelScaleFactor()), m = f == Face::plate ? 12.0f : f == Face::cap ? 12.0f : 2.0f; const int w = juce::jmax (1, juce::roundToInt ((r.getWidth() + 2 * m) * z)), hh = juce::jmax (1, juce::roundToInt ((r.getHeight() + 2 * m) * z)); const bool day = &T() == &kLight;
        using Id = std::tuple<int, int, int, int, std::uint32_t, std::uint32_t, int, bool>; struct Made { juce::Image all; std::array<juce::Image, 4> part; juce::Rectangle<int> mid; bool hollow = false; }; static std::map<Id, Made> made; static size_t bytes = 0; const Id id { (int) f, w, hh, juce::roundToInt (cr * 8), body.getARGB(), around.getARGB(), rings, day }; if (bytes > 96u << 20) { made.clear(); bytes = 0; } auto& im = made[id];
        if (im.all.isNull())
        {
            im.all = juce::Image (juce::Image::ARGB, w, hh, true, juce::SoftwareImageType()); bytes += (size_t) (w * hh) * 4; juce::Image::BitmapData D (im.all, juce::Image::BitmapData::writeOnly); const Col black (0xff000000u), white (0xffffffffu), dusk (day ? 0xff4a4230u : 0xff000000u); const float W = r.getWidth() / 2, H = r.getHeight() / 2;
            const float keep = f == Face::glass ? 8.0f : cr + 4; const int x0 = (int) std::ceil ((m + keep) * z), x1 = (int) ((m + 2 * W - keep) * z), y0 = (int) std::ceil ((m + keep) * z), y1 = (int) ((m + 2 * H - keep) * z); const bool hollow = f != Face::cap && f != Face::key && 2 * W >= 90 && 2 * H >= 70; im.hollow = hollow; if (hollow) im.mid = { x0, y0 + 1, x1 - x0, y1 - y0 - 1 };      // the middle is never drawn from here
            for (int j = 0; j < hh; ++j) for (int i = 0; i < w; ++i)
            {
                if (hollow && i == x0 && j > y0 && j < y1 && x1 > x0) i = x1;
                const float x = ((float) i + 0.5f) / z - m - W, y = ((float) j + 0.5f) / z - m - H; Ink k;
                if (f == Face::cap)
                {
                    const float q = cr, d = std::sqrt (x * x + y * y) + 1.0e-4f, nx = x / d, ny = y / d, facing = -(0.6f * nx + 0.8f * ny); auto in = [z] (float e) { return juce::jlimit (0.0f, 1.0f, 0.5f - e * z); };      // the light comes from (-0.6, -0.8)
                    for (int s = 0; s < rings; ++s) { const float e = std::abs (d - (q + 4.4f + 2.8f * (float) s)) - 1.2f; k.lay (day ? dusk : black, (day ? 0.24f : 0.60f) * in (e) * (0.75f + 0.25f * facing)); k.lay (white, (day ? 0.75f : 0.13f) * in (std::abs (d - (q + 5.9f + 2.8f * (float) s)) - 0.35f) * juce::jmax (0.0f, -facing)); }
                    const float well = q + 2.3f; k.lay (white, (day ? 0.95f : 0.17f) * in (std::abs (d - well - 0.5f) - 0.5f) * juce::jmax (0.0f, -facing)); k.lay (day ? dusk : black, (day ? 0.40f : 0.75f) * in (d - well) * (0.72f + 0.28f * facing));      // the well it stands in
                    { const float a = x - 2.0f, b = y - 3.6f, e = std::sqrt (a * a + b * b) - q; k.lay (day ? dusk : black, (day ? 0.42f : 0.62f) * soft (e, 4.2f)); }
                    const float wall = juce::jmax (2.2f, q * 0.15f), top = q - wall; { const int teeth = 2 * juce::roundToInt (q * 1.15f); const float ang = std::atan2 (y, x), rib = 0.5f + 0.5f * std::cos (ang * (float) teeth), u = 0.5f + 0.5f * facing, on = in (d - q); Col side = col (T().capLow).interpolatedWith (col (T().cap), 0.15f + 0.85f * u); k.lay (side, on); if (q > 9) k.lay (black, on * (0.10f + 0.34f * rib) * juce::jlimit (0.0f, 1.0f, (q - 0.4f - d) * 1.4f) ); k.lay (white, on * (day ? 0.20f : 0.22f) * (1 - rib) * u * u); }      // the knurled side
                    { const float on = in (d - top), u = juce::jlimit (0.0f, 1.0f, 0.5f - (0.6f * x + 0.8f * y) / (2 * top)), turn = 2 * (nx * -0.6f + ny * -0.8f) * (nx * -0.6f + ny * -0.8f) - 1; k.lay (col (T().capLow).interpolatedWith (col (T().cap), 0.25f + 0.75f * u), on); k.lay (white, on * (day ? 0.055f : 0.045f) * juce::jmax (0.0f, turn) * juce::jmin (1.0f, d / top)); k.lay (white, (day ? 0.34f : 0.30f) * in (std::abs (d - top + 0.45f) - 0.4f) * juce::jmax (0.0f, facing)); k.lay (black, 0.55f * in (std::abs (d - top + 0.3f) - 0.4f) * juce::jmax (0.0f, -facing)); }      // the top: turned metal, its edge catching the light
                }
                else
                {
                    const float d = boxAt (x, y, W, H, cr); if (d < -14 && f == Face::glass) continue; const float e = 0.35f, nx = boxAt (x + e, y, W, H, cr) - boxAt (x - e, y, W, H, cr), ny = boxAt (x, y + e, W, H, cr) - boxAt (x, y - e, W, H, cr), nn = juce::jmax (1.0e-4f, std::sqrt (nx * nx + ny * ny)), facing = -(0.6f * nx + 0.8f * ny) / nn, in = juce::jlimit (0.0f, 1.0f, 0.5f - d * z); auto line = [z] (float at, float half) { return juce::jlimit (0.0f, 1.0f, 0.5f - (std::abs (at) - half) * z); };
                    if (f == Face::plate || f == Face::key)
                    {
                        const bool big = f == Face::plate; const float up = 0.5f - y / (2 * H);
                        if (big && rings == 0) {} else if (big) { k.lay (dusk, (day ? 0.20f : 0.70f) * soft (boxAt (x - 2, y - 4, W, H, cr), 7)); k.lay (dusk, (day ? 0.20f : 0.55f) * soft (boxAt (x - 0.6f, y - 1.2f, W, H, cr), 1.6f)); if (day) k.lay (white, 0.65f * soft (boxAt (x + 2, y + 2, W, H, cr), 4) * (d > 0 ? 1.0f : 0.0f) * juce::jmax (0.0f, facing)); }
                        else k.lay (dusk, (day ? 0.55f : 0.85f) * soft (boxAt (x - 0.4f, y - 1.1f, W, H, cr), 1.3f));
                        k.lay (body, in); if (! big) { k.lay (white, in * (body.getPerceivedBrightness() > 0.7f ? 0.30f : 0.07f) * juce::jmax (0.0f, up)); k.lay (black, in * (day ? 0.05f : 0.16f) * juce::jmax (0.0f, 1 - up) * (1 - up)); }
                        const float hi = body.getPerceivedBrightness() > 0.5f ? 0.95f : big ? 0.17f : 0.26f; k.lay (white, hi * in * line (d + 0.75f, 0.45f) * juce::jmax (0.0f, facing)); k.lay (black, (day ? 0.16f : 0.45f) * in * line (d + 0.55f, 0.5f) * juce::jmax (0.0f, -facing)); if (day) k.lay (col (T().panelLine), 0.75f * line (d, 0.35f));
                    }
                    else if (f == Face::glass)
                    {
                        k.lay (around, 1 - in); const float s = boxAt (x - 1.5f, y - 2.5f, W, H, cr); k.lay (black, in * 0.80f * juce::jlimit (0.0f, 1.0f, 1 + s / 7) * juce::jlimit (0.0f, 1.0f, 1 + s / 7)); k.lay (black, in * 0.55f * line (d + 0.6f, 0.6f)); k.lay (white, in * 0.05f * line (d + 2.2f, 0.5f) * juce::jmax (0.0f, facing)); k.lay (white, (day ? 1.0f : 0.20f) * line (d - 0.3f, 0.5f) * juce::jmax (0.0f, -facing)); k.lay (dusk, (day ? 0.40f : 0.80f) * line (d - 0.3f, 0.5f) * juce::jmax (0.0f, facing));      // sunk, with a lit lower lip
                    }
                    else                                                                    // tray and down: a recess
                    {
                        const bool low = f == Face::down; k.lay (body, in); const float s = boxAt (x - 1.1f, y - 2.0f, W, H, cr), t = juce::jlimit (0.0f, 1.0f, 1 + s / (low ? 4.5f : 3.5f)); k.lay (day && ! low ? dusk : black, in * (low ? 0.50f : day ? 0.34f : 0.62f) * t * t); k.lay (day ? dusk : black, (day ? 0.34f : 0.70f) * line (d + 0.35f, 0.4f) * juce::jmax (0.15f, facing)); k.lay (white, (day ? 1.0f : 0.15f) * line (d - 0.45f, 0.45f) * juce::jmax (0.0f, -facing));
                    }
                }
                auto b8 = [] (float v) { return (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (v * 255)); }; const auto a8 = b8 (k.a); reinterpret_cast<juce::PixelARGB*> (D.getPixelPointer (i, j))->setARGB (a8, juce::jmin (a8, b8 (k.r)), juce::jmin (a8, b8 (k.g)), juce::jmin (a8, b8 (k.b)));
            }
        }
        g.setOpacity (1); auto put = [&] (const juce::Image& k, int x, int y) { if (g.clipRegionIntersects ((R ((float) x, (float) y, (float) k.getWidth(), (float) k.getHeight()) / z + P2 (r.getX() - m, r.getY() - m)).getSmallestIntegerContainer())) g.drawImageTransformed (k, juce::AffineTransform::translation ((float) x, (float) y).scaled (1 / z).translated (r.getX() - m, r.getY() - m)); }; if (! im.hollow) { put (im.all, 0, 0); return; }
        const auto q = im.mid; if (im.part[0].isNull()) { const juce::Rectangle<int> p[4] { { 0, 0, w, q.getY() }, { 0, q.getBottom(), w, hh - q.getBottom() }, { 0, q.getY(), q.getX(), q.getHeight() }, { q.getRight(), q.getY(), w - q.getRight(), q.getHeight() } }; for (int i = 0; i < 4; ++i) im.part[(size_t) i] = im.all.getClippedImage (p[i]); }
        if (f != Face::glass && ! (f == Face::plate && rings > 0)) { g.setColour (body); g.fillRect (R ((float) q.getX(), (float) q.getY(), (float) q.getWidth(), (float) q.getHeight()) .expanded (1) / z + P2 (r.getX() - m, r.getY() - m)); }
        put (im.part[0], 0, 0); put (im.part[1], 0, q.getBottom()); put (im.part[2], 0, q.getY()); put (im.part[3], q.getRight(), q.getY());      // four strips, and a plain fill between them: no clip with a hole in it, which is slow
    }
    void cap (G& g, P2 c, float q, int rings, float strength) { const R r = R (2 * q, 2 * q).withCentre (c); if (strength > 0.99f) { face (g, r, Face::cap, q, {}, {}, rings); return; } g.beginTransparencyLayer (strength); face (g, r, Face::cap, q, {}, {}, rings); g.endTransparencyLayer(); }
    void corners (G& g, R r, float c, Col k) { face (g, r, Face::glass, c, {}, k); }
    //========================================================================== small curves as light
    void Glim::take (const juce::Path& path)                                                // the line as 160 points, evenly spaced along it
    {
        n = 0; const float all = path.getLength(); if (all < 2) return; juce::PathFlatteningIterator i (path, {}, 0.4f); float done = 0, next = 0; const float step = all / 159.0f; while (i.next() && n < 160) { const P2 a (i.x1, i.y1), b (i.x2, i.y2); const float l = a.getDistanceFrom (b); if (l < 1.0e-4f) continue; while (next <= done + l + 0.01f && n < 160) { p[(size_t) n++] = a + (b - a) * juce::jlimit (0.0f, 1.0f, (next - done) / l); next += step; } done += l; }
    }
    void Glim::curve (Host& h, G& g, R whole, R r, Col c, float base, float rest, const P2* at, int points, bool ends, const std::function<void (G&)>& still)
    {
        const auto& t = of (c); L.owner (&h); std::uint64_t k = T().inset; auto mix = [&k] (float f) { std::uint32_t u; std::memcpy (&u, &f, 4); k = (k ^ u) * 1099511628211ull; }; for (int i = 0; i < n; i += 3) mix (p[(size_t) i].y + p[(size_t) i].x * 7); mix (rest);
        if (L.begin (g, whole, h.beat, k, still, 0.40f, 0.5f))
        {
            const float dt = L.dt(), fall = std::exp (-dt * 3.2f); for (auto& x : heat) x *= fall; flash *= std::exp (-dt * 3.5f); const bool on = points > 0;
            if (on && n > 1)                                                               // the newest note's point heats the line it runs over; a jump back is a new note or a new turn
            {
                const float x = at[0].x, from = was; was = x; auto warm = [&] (float a, float b) { for (int i = 0; i < n; ++i) if (p[(size_t) i].x >= a - 1 && p[(size_t) i].x <= b + 1) heat[(size_t) i] = 1; }; if (from < 0) flash = 1; else if (x >= from - 0.5f) { if (x - from < r.getWidth() * 0.45f) warm (from, x); } else if (ends) { warm (from, r.getRight()); warm (r.getX(), x); } else { flash = 1; warm (r.getX(), x); }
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
    float headLine (G& g, R r, const Str& name, const Str& live, Col k)
    {
        const auto f = mono (11), n = plex (11.5f, 1); const R q (r.getX() + 10, r.getY() + 5, r.getWidth() - 20, 15); const float w = live.isEmpty() ? 0.0f : juce::jmin (q.getWidth(), wide (live, f) + 1); if (w > 0) text (g, live, q.withLeft (q.getRight() - w), f, k, Just::centredRight); if (name.isNotEmpty() && q.getWidth() - w > 24) text (g, name, q.withTrimmedRight (w > 0 ? w + 8 : 0), n, col (kDark.text2)); return q.getBottom();
    }
    void plate (G& g, R r, bool grid)
    {
        g.setColour (col (T().inset)); g.fillRect (r);
        if (grid) { g.setColour (juce::Colours::white.withAlpha (0.04f)); for (int i = 1; i < 8; ++i) g.fillRect (R (std::round (r.getX() + r.getWidth() * (float) i / 8), r.getY(), 0.7f, r.getHeight())); for (int i = 1; i < 4; ++i) g.fillRect (R (r.getX(), std::round (r.getY() + r.getHeight() * (float) i / 4), r.getWidth(), 0.7f)); }
    }
    void halo (G& g, P2 p, float r, Col c, float s)
    {
        s *= c.getFloatAlpha(); if (s < 0.02f) return; const float z = juce::jmax (0.5f, g.getInternalContext().getPhysicalPixelScaleFactor()); const int n = juce::jmax (2, juce::roundToInt (r * z)); const auto rgb = c.getARGB() & 0xffffffu;
        static std::map<std::pair<std::uint32_t, int>, juce::Image> made; if (made.size() > 400) made.clear(); auto& i = made[{ rgb, n }];      // one image for each colour and size: no gradient is worked out in a frame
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
    void axisHz (G& g, R r, float lo, float hi) { for (float f : { 100.0f, 1000.0f, 10000.0f }) if (f > lo * 1.2f && f < hi * 0.9f) text (g, f >= 1000 ? Str ((int) (f / 1000)) + "k" : Str ((int) f), R (juce::jmin (r.getRight() - 28, r.getX() + r.getWidth() * hzX (f, lo, hi) - 12), r.getBottom() - 14, 24, 12), mono (9.5f), col (kDark.muted), Just::centred); }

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
        int free = -1; for (int i = kRows; --i >= 0;) if (! st().row[(size_t) i].used()) free = i; if (free < 0) { status = "All 64 matrix rows are in use."; return false; }
        edit ([&] (State& s) { auto& r = s.row[(size_t) free]; r = Row {}; r.source = (std::int16_t) source; r.dest = (std::int16_t) dest; r.on = true; r.both = md::twoSided (source, s); int l = -1; if (dest < pFilters && dest % kLayerP < kDials) l = dest / kLayerP; else if (dest >= sLayers && dest < sFilters && (dest - sLayers) % kLayerS >= sOpt && (dest - sLayers) % kLayerS < sOpt + kOpts) l = (dest - sLayers) / kLayerS; if (l >= 0) r.engine = (std::int8_t) s.get (layerS (l, sEngine)); });
        change (pRows + free, amount); row = free; lastSrc = source; touched = dest; status = srcName (source) + " now moves " + destName (dest) + " by " + show (amount, "%", 0, true) + "."; remake(); return true;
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
        if (dragSrc > 0) root->repaint (spot()); dragSrc = s; dragFrom = &by; dragMinus = e.mods.isAltDown(); dragAt = root->getLocalPoint (&by, e.position); auto* over = ctlUnder (root->getComponentAt (dragAt.toInt())); const int d = over != nullptr && over != &by ? over->dropAt (over->getLocalPoint (root, dragAt)) : -1;
        if (over != dragOver.getComponent()) { root->repaint(); dragOver = over; dragHeld = 0; } dragDest = d; root->repaint (spot()); status = d >= 0 ? "Let go: " + srcName (s) + " will move " + destName (d) + (dragMinus ? " downwards." : ". Hold Alt for the other way.") : srcName (s) + ": let go over a dial, a slider or a tie. Hold it over a tab or a page to open that.";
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
        m.addItem ("Copy the value", [this, c] { held = normOf (control (c), h.get (c)); full = true; }); m.addItem ("Paste the value", full, false, [this, c] { h.change (c, valueOf (control (c), held)); h.remake(); });
        const int cc = h.learnt (c); m.addSeparator(); m.addItem (cc == -1 ? Str ("MIDI learn: waiting for a controller") : cc >= 0 ? "MIDI learn: controller " + Str (cc) + ", learn again" : Str ("MIDI learn"), [this, c] { h.edit ([c] (State& s) { for (auto& l : s.learn) if (l.dest == c) l = State::Learn {}; }); h.learn (c); }); if (cc > -2) m.addItem ("Forget the controller", [this, c] { h.edit ([c] (State& s) { for (auto& l : s.learn) if (l.dest == c) l = State::Learn {}; }); h.remake(); });
        if (vary::groupOf (c) >= 0) { const bool all = h.st().lockedGroup (vary::groupOf (c)); m.addItem (all ? Str ("Lock while randomising: ") + vary::kGroupName[vary::groupOf (c)] + " are locked" : Str ("Lock while randomising"), ! all, all || h.st().locked (c), [this, c] { h.edit ([c] (State& s) { s.lock (c, ! s.locked (c)); }); h.status = h.destName (c) + (h.st().locked (c) ? " stays as it is when you randomise." : " may be randomised again."); h.remake(); }); }
        if (c < kNumParams) if (auto* ed = findParentComponentOfClass<juce::AudioProcessorEditor>()) if (auto* hc = ed->getHostContext()) if (auto cm = hc->getContextMenuForParameter (h.p.apvts.getParameter (p.id))) m.addSubMenu ("Host", cm->getEquivalentPopupMenu());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withParentComponent (h.root).withMousePosition());
    }
    void Ctl::ring (G& g, R r, float c) { if (key && hasKeyboardFocus (false)) { g.setColour (col (T().value)); g.strokePath (tile (r.reduced (0.6f), c), juce::PathStrokeType (1.2f)); } else if (hot) { g.setColour (col (T().line2)); g.strokePath (tile (r.reduced (0.6f), c), juce::PathStrokeType (1)); } }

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
    void ValueCtl::tick() { const float n = norm(), l = h.sounding ? h.v.live[(size_t) c] : 0; const int r = h.rowsOf (c); if (std::abs (n - wasN) > 1e-6f || std::abs (l - wasL) > 0.002f || r != wasRows || wasTouched != (h.touched == c)) { wasTouched = h.touched == c; wasN = n; wasL = l; wasRows = r; repaint(); } }
    void ValueCtl::mouseEnter (const juce::MouseEvent& e) { Ctl::mouseEnter (e); Str s = h.destName (c) + ": " + shown(); int k = 0; for (const auto& r : h.st().row) if (r.used() && r.dest == c) s << (k++ == 0 ? ", moved by " : " and ") << srcName (r.source); if (const int cc = h.learnt (c); cc >= 0) s << ", controller " << cc; h.status = s + "."; }
    void ValueCtl::mouseDown (const juce::MouseEvent& e)
    {
        ++clicks; if (e.mods.isPopupMenu()) { menu(); return; } if (! alive()) return; h.touched = c; moved = false; depthRow = -1;
        if (e.mods.isAltDown()) { for (int i = 0; i < kRows; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used() && r.dest == c && (depthRow < 0 || r.source == h.lastSrc)) depthRow = i; if (depthRow < 0) { h.status = "Nothing moves " + h.destName (c) + " yet. Drag a modulator onto it first."; return; } }      // Alt: the depth of the modulator used last
        dragging = true; from = depthRow < 0 ? norm() : h.get (pRows + depthRow); h.p.begin (depthRow < 0 ? c : pRows + depthRow);
    }
    void ValueCtl::mouseDrag (const juce::MouseEvent& e)
    {
        if (! dragging) return; const float fine = e.mods.isShiftDown() ? 0.1f : 1.0f; if (e.getDistanceFromDragStart() > 2) moved = true; if (! moved) return; const float d = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) * fine;
        if (depthRow >= 0) { h.p.setValue (pRows + depthRow, juce::jlimit (-100.0f, 100.0f, from + d / 0.95f)); h.status = srcName (h.st().row[(size_t) depthRow].source) + " moves " + h.destName (c) + " by " + show (h.get (pRows + depthRow), "%", 0, true) + "."; repaint(); return; }
        setNorm (juce::jlimit (0.0f, 1.0f, from + d / dragPx)); h.status = h.destName (c) + ": " + shown(); repaint();
    }
    void ValueCtl::mouseUp (const juce::MouseEvent& e)
    {
        if (! dragging) return; dragging = false; h.p.end (depthRow < 0 ? c : pRows + depthRow); if (moved || depthRow >= 0 || e.getNumberOfClicks() != 1 || ! valueArea().contains (e.position)) return;
        juce::Component::SafePointer<ValueCtl> s (this); const int n = clicks; juce::Timer::callAfterDelay (260, [s, n] { if (s && s->clicks == n) s->type(); });      // a second click means the default, not typing
    }
    void ValueCtl::reset() { h.change (c, di ? valueOf (control (c), unwarp (di->def, di->lo, di->hi, di->centre)) : control (c).def); repaint(); }
    void ValueCtl::mouseDoubleClick (const juce::MouseEvent& e) { if (alive() && ! e.mods.isPopupMenu()) { box.reset(); reset(); h.status = h.destName (c) + ": " + shown() + ", the default."; } }
    void ValueCtl::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        if (! alive() || w.deltaY == 0) return; h.touched = c; const auto& p = control (c); float d = w.deltaY > 0 ? 1.0f : -1.0f; if (w.isSmooth) { wheelSum += w.deltaY * 12; if (std::abs (wheelSum) < 1) return; d = std::trunc (wheelSum); wheelSum -= d; } h.p.begin (c); if (p.step >= 1) h.p.setValue (c, juce::jlimit (lo, hi, h.get (c) + d)); else setNorm (norm() + d * (e.mods.isShiftDown() ? 0.001f : 0.01f)); h.p.end (c); h.status = h.destName (c) + ": " + shown(); repaint();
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
            group ("Played", mVel, mEnv1); group ("Envelopes", mEnv1, mLfo1); group ("LFOs", mLfo1, mRnd1); group ("Random and steps", mRnd1, mLayer1); group ("Layers", mLayer1, mMacro1); group ("Macros", mMacro1, mGest1); group ("Gesture", mGest1, mFlyAngle); group ("Flight", mFlyAngle, kSources);
            m.addSeparator(); m.addSubMenu ("Move it with", add);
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
    R Knob::valueArea() const { return side ? R (2 * rad + 20, 8 + rad, (float) getWidth() - 2 * rad - 20, 15) : R (0, 8 + 2 * rad + 21, (float) getWidth(), 15); }
    void Knob::tick()
    {
        const float n = norm(); auto &y = h.glide[(size_t) c]; auto &at = h.glideAt[(size_t) c]; const bool fresh = h.beat - at > 3 || at == 0; at = h.beat; if (fresh || dragging || ! Host::moves() || std::abs (n - y) < 0.004f) { if (y != n) { y = n; repaint(); } } else { y += (n - y) * 0.26f; repaint(); }      // 110 ms at 30 a second
        ValueCtl::tick();
    }
    void Knob::paint (G& g)                                                                 // a solid cap and one bold pointer; outside it a thin ring for each modulator, only when there is one
    {
        const P2 m = mid(); const bool ok = alive(), busy = ok && (dragging || h.touched == c); g.setOpacity (1); const float al = ok ? 1.0f : dimmed(), n = dragging || h.beat - h.glideAt[(size_t) c] > 3 ? norm() : h.glide[(size_t) c], q = rad - 1; const Theme& t = T(); const Col ivory = col (kDark.text, al), lit_ = col (kDark.accent);
        { int grooves = 0; for (int i = 0; i < kRows && grooves < 2; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used() && r.dest == c && r.on) ++grooves; cap (g, m, q, grooves, al); if (busy || hot) { g.setColour (busy ? col (t.accent) : col (t.muted)); g.drawEllipse (R (2 * q + 1.4f, 2 * q + 1.4f).withCentre (m), busy ? 1.8f : 1.1f); } }
        if (twoSided() && label.isNotEmpty()) { const float z = zero(); g.setColour (col (t.muted, 0.8f * al)); g.drawLine ({ onRing (m, rad + 1.5f, z), onRing (m, rad + 4, z) }, 1.2f); }      // where zero is
        int k = 0; for (int i = 0; i < kRows && k < 2; ++i) if (const auto& r = h.st().row[(size_t) i]; r.used() && r.dest == c && r.on)
        {
            const float a = h.get (pRows + i) * 0.01f, lo = juce::jlimit (0.0f, 1.0f, r.both ? n - std::abs (a) : juce::jmin (n, n + a)), hi = juce::jlimit (0.0f, 1.0f, r.both ? n + std::abs (a) : juce::jmax (n, n + a)); const float d = rad + 3.4f + 2.8f * (float) k; const Col s = srcCol (r.source); arc (g, m, d, lo, hi, 1.8f, s);
            const float at = h.sounding ? juce::jlimit (lo, hi, n + h.v.rowOut[(size_t) i]) : n; const P2 b = onRing (m, d, at); if (h.sounding) halo (g, b, 6, s, 0.6f); g.setColour (s); g.fillEllipse (R (5, 5).withCentre (b)); ++k;
        }
        {
            const P2 a = onRing (m, q * 0.26f, n), b = onRing (m, q * 0.74f, n); const float wd = juce::jmax (2.2f, rad * 0.125f); auto cut = [&] (float x, float y, float width, Col k) { juce::Path p; p.startNewSubPath (a.translated (x, y)); p.lineTo (b.translated (x, y)); g.setColour (k); g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); };
            cut (0.5f, 0.7f, wd + 1.2f, juce::Colours::white.withAlpha (0.16f * al)); cut (0, -0.1f, wd + 1.2f, juce::Colours::black.withAlpha (0.85f * al)); if (busy) cut (0, 0, wd + 2.6f, lit_.withAlpha (0.28f)); cut (0, 0, wd - 0.3f, busy ? lit_ : ivory);      // cut into the cap, with a light inlay
        }
        if (key && hasKeyboardFocus (false)) { g.setColour (col (t.value)); g.drawEllipse (R (2 * rad + 10, 2 * rad + 10).withCentre (m), 1.2f); }
        if (h.learnt (c) == -1) { g.setColour (col (t.solo)); g.drawEllipse (R (2 * rad + 14, 2 * rad + 14).withCentre (m), 1.6f); }      // waiting for a controller
        const Just j = side ? Just::centredLeft : Just::centred; text (g, label, side ? valueArea().translated (0, -16) : R (0, 8 + 2 * rad + 6, (float) getWidth(), 15), plex (12, 1), busy ? col (t.accentText) : col (t.text, al), j); if (box == nullptr && label.isNotEmpty()) text (g, shown(), valueArea(), mono (11), busy ? col (t.accentText) : col (t.text2, al), j);
    }
    void Slim::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); const bool busy = dragging || h.touched == c; const Theme& t = T(); face (g, r.reduced (0.5f, 0.5f), Face::tray, 4, col (t.tabClosed)); ring (g, r, 4); const float n = norm(), x = r.getX() + 8, w = r.getWidth() - 16, y = r.getBottom() - 5; const auto v = shown(); const float vw = wide (v, mono (11)) + 1; const Col k = busy ? col (t.accentText) : col (t.text);
        g.setColour (col (t.line2, 0.7f)); g.fillRect (R (x, y, w, 1.6f)); g.setColour (k); g.fillRect (R (x, y - 0.4f, w * n, 2.4f)); for (int i = 0, m = 0; i < kRows && m < 3; ++i) if (const auto& q = h.st().row[(size_t) i]; q.used() && q.dest == c && q.on) { const float at = juce::jlimit (0.0f, 1.0f, n + (h.sounding ? h.v.rowOut[(size_t) i] : 0.0f)); g.setColour (srcCol (q.source)); g.fillEllipse (R (5, 5).withCentre ({ x + w * at, y + 0.8f })); ++m; }
        const R l (x, r.getY() + 3, w, 17); const auto f = plex (12, 1); g.setFont (f); g.setColour (k); if (box == nullptr) text (g, v, l.withLeft (l.getRight() - vw), mono (11), k, Just::centredRight); if (wide (label, f) <= w - vw - 5) text (g, label, l.withTrimmedRight (vw + 5), f, k); else g.drawFittedText (label, l.withTrimmedRight (vw + 5).toNearestInt(), Just::centredLeft, 1, 0.75f);
    }
    void Quiet::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); const float al = alive() ? 1.0f : dimmed(); if (box == nullptr) text (g, shown(), r.withHeight (17).translated (0, 1), mono (11.5f), h.touched == c && alive() ? col (T().accentText) : col (T().text, al), Just::centred); text (g, label, r.withTrimmedTop (18).withHeight (13), plex (11.5f), col (T().muted, al), Just::centred);
        const int n = h.rowsOf (c); if (n > 0) { for (int i = 0, k = 0; i < kRows && k < 4; ++i) if (h.st().row[(size_t) i].used() && h.st().row[(size_t) i].dest == c) { g.setColour (srcCol (h.st().row[(size_t) i].source)); g.fillEllipse (r.getRight() - 9, 4 + 5.0f * (float) k++, 3.2f, 3.2f); } }
        if (key && hasKeyboardFocus (false)) ring (g, r);
    }
    void Num::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); face (g, r.reduced (0.5f, 0.5f), Face::tray, 4, col (T().tabClosed)); ring (g, r); const auto v = shown(); const float vw = wide (v, mono (11)) + 1; if (label.isNotEmpty()) text (g, label, r.withTrimmedLeft (7).withTrimmedRight (vw + 9), plex (11.5f), col (T().text2)); if (box == nullptr) text (g, v, r.withTrimmedRight (7).withLeft (r.getRight() - 7 - vw), mono (11), h.touched == c ? col (T().accentText) : col (T().text), Just::centredRight);
    }
    void Slider::mouseDown (const juce::MouseEvent& e) { ValueCtl::mouseDown (e); if (! dragging || e.x > getWidth() - (number ? 46 : 0)) return; dragPx = (float) juce::jmax (30, getWidth() - (number ? 58 : 12)); }
    void Slider::mouseDrag (const juce::MouseEvent& e) { ValueCtl::mouseDrag (e); }
    void Slider::paint (G& g)
    {
        auto r = getLocalBounds().toFloat(); if (number) { text (g, shown(), r.removeFromRight (46), mono (11), col (T().text), Just::centredRight); r.removeFromRight (4); } r = r.reduced (6, 0); const float y = r.getCentreY(), n = norm(), z = zero(); const R tr (r.getX(), y - 1.7f, r.getWidth(), 3.4f); face (g, tr.expanded (2, 0.6f), Face::tray, 2.3f, col (T().tabClosed).darker (0.25f));
        const float a = r.getX() + r.getWidth() * juce::jmin (n, z), b = r.getX() + r.getWidth() * juce::jmax (n, z); g.setColour (colour); g.fillRect (R (a, y - 1.2f, b - a, 2.4f)); const float x = r.getX() + r.getWidth() * n, q = hot || dragging ? 5.0f : 4.2f; cap (g, { x, y }, q + 1.6f, 0); g.setColour (h.touched == this->c ? col (kDark.accent) : col (kDark.text)); g.fillEllipse (R (3, 3).withCentre ({ x, y }));
    }

    void Button::tick() { const bool n = on && on(); if (n != was) { was = n; repaint(); } }
    void Button::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); const bool o = on && on(), ok = ! enabled || enabled(); const auto p = tile (r.reduced (dashed ? 0.5f : 0.0f), 4); const Col full = dashed ? fill : col (T().key).overlaidWith (fill), ink = o ? inkOn (full) : col (hot ? T().text : T().text2, ok ? 1.0f : dimmed());
        const bool down = ok && isMouseButtonDown(); const R q = r.reduced (1, 1).withTrimmedBottom (1.5f);      // it travels: the shadow under it goes, and what stands on it moves
        if (dashed) { g.setColour (o ? fill : col (T().panel)); g.fillPath (p); g.setColour (col (T().muted)); juce::Path d; const float l[] = { 4, 3 }; juce::PathStrokeType (1).createDashedStroke (d, p, l, 2); g.fillPath (d); } else if (down) face (g, q.translated (0, 0.8f), Face::down, 4, o ? full : col (T().tabClosed)); else if (o) face (g, q, Face::key, 4, full); else if (flat) { if (hot) { g.setColour (col (T().line2, 0.5f)); g.fillPath (tile (q, 4)); } } else face (g, q, Face::key, 4, col (T().key, ok ? 1.0f : 0.55f)); if (down) g.addTransform (juce::AffineTransform::translation (0, 1));
        if (ok) ring (g, r); if (icon) icon (g, dashed ? r : q, ink); else { snug (label, plex (px, 1), r.getWidth()); text (g, label, (dashed ? r : q).reduced (3, 0), plex (px, 1), dashed && ! o ? col (T().text) : ink, Just::centred); }
    }
    void Button::mouseDown (const juce::MouseEvent& e) { if (source > 0) h.dragSrc = 0; Ctl::mouseDown (e); repaint(); }
    void Button::mouseDrag (const juce::MouseEvent& e) { h.dragSource (*this, e, source); }
    void Button::mouseUp (const juce::MouseEvent& e) { repaint(); if (h.dropSource (*this, e) || e.mods.isPopupMenu()) return; if (getLocalBounds().contains (e.getPosition()) && (! enabled || enabled()) && go) { go(); repaint(); } }
    bool Button::keyPressed (const juce::KeyPress& k) { if (! k.isKeyCode (juce::KeyPress::returnKey) || ! go || (enabled && ! enabled())) return false; go(); repaint(); return true; }
    std::unique_ptr<juce::AccessibilityHandler> Button::createAccessibilityHandler() { return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::button, juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, [this] { if (go) go(); })); }
    void Lamp::paint (G& g)
    {
        const auto m = getLocalBounds().toFloat().getCentre(); const bool o = get(); face (g, R (12, 12).withCentre (m), Face::tray, 6, col (T().tabClosed)); if (o) { if (&T() == &kDark) halo (g, m, 9, colour, 0.6f); g.setColour (colour); g.fillEllipse (R (8, 8).withCentre (m)); g.setColour (juce::Colours::white.withAlpha (0.55f)); g.fillEllipse (R (3, 3).withCentre (m.translated (-1.4f, -1.6f))); }
        else { g.setColour (col (T().muted)); g.drawEllipse (R (7, 7).withCentre (m), 1.1f); } if (hot || (key && hasKeyboardFocus (false))) { g.setColour (col (key ? T().value : T().muted, 0.8f)); g.drawEllipse (R (12.5f, 12.5f).withCentre (m), 1); }
    }

    void Menu::paint (G& g)
    {
        auto r = getLocalBounds().toFloat(); face (g, r.reduced (0.5f, 0.5f), Face::tray, 4, col (T().tabClosed)); ring (g, r); r = r.withTrimmedLeft (8);
        const Col k = col (hot ? T().text : T().text2); auto tri = [&] (float x, float d) { juce::Path a; const float y = r.getCentreY(); a.startNewSubPath (x - 2 * d, y - 3.6f); a.lineTo (x + 1.6f * d, y); a.lineTo (x - 2 * d, y + 3.6f); g.setColour (k); g.strokePath (a, juce::PathStrokeType (1.3f)); };
        if (arrows) { const auto a = r.removeFromRight (32); tri (a.getX() + 9, -1); tri (a.getX() + 22, 1); } else r.removeFromRight (4); const auto d = r.removeFromRight (12).getCentre(); juce::Path t; t.addTriangle (d.x - 3.4f, d.y - 2, d.x + 3.4f, d.y - 2, d.x, d.y + 2.4f); g.setColour (col (T().muted)); g.fillPath (t);
        if (textCheck != nullptr) for (const auto& s : items) if (const float n = wide (prefix + s, plex (12, 1)); n > r.getWidth() + 0.6f) textCheck ("MENU", prefix + s, n, r.getWidth()); text (g, prefix + items[get()], r, plex (12, 1), colour);
    }
    void Menu::step (int d) { const int n = items.size(); if (n > 0) { set (juce::jlimit (0, n - 1, get() + d)); h.remake(); repaint(); } }
    void Menu::open()
    {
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
        const auto r = getLocalBounds().toFloat(); face (g, r.reduced (0.5f, 0.5f), Face::tray, 4, col (T().tabClosed)); const int n = items.size(), c = get();
        for (int i = 0; i < n; ++i) { const R q = cell (i); snug (items[i], plex (12, 1), q.getWidth()); if (i == c) face (g, q.reduced (2.5f, 2.5f), Face::key, 3, col (T().sel)); text (g, items[i], q.expanded (1, 0), plex (12, 1), i == c ? inkOn (col (T().sel)) : col (i == over ? T().text : T().text2), Just::centred); }
        if (key && hasKeyboardFocus (false)) ring (g, r);
    }
    bool Seg::keyPressed (const juce::KeyPress& k) { const int d = k.isKeyCode (juce::KeyPress::rightKey) ? 1 : k.isKeyCode (juce::KeyPress::leftKey) ? -1 : 0; if (d == 0) return false; set (juce::jlimit (0, items.size() - 1, get() + d)); h.remake(); repaint(); return true; }

    void CurveBox::paint (G& g)
    {
        const auto r = area(); const bool has = ! drawn || drawn(); const auto c = get(); const float s = hot || grab >= 0 || bendAt >= 0 ? 1.0f : 0.7f; const bool light = path || points;
        if (light)
        {
            glim.take (has && c.n > 0 ? pathOf (c, r) : path ? path (r) : juce::Path()); P2 at[8]; const int m = h.sounding && points ? points (r, at) : 0; const float base = centre ? r.getCentreY() : r.getBottom(); const auto all = getLocalBounds().toFloat();
            glim.curve (h, g, all, r, colour, base, s * (h.sounding ? 0.26f : 0.30f), at, m, ends, [&] (G& q) { plate (q, all); if (centre) { q.setColour (col (kDark.line2, 0.7f)); q.fillRect (R (r.getX(), base, r.getWidth(), 0.8f)); } });
        }
        else plate (g, getLocalBounds().toFloat()); if (under) under (g, r);
        if (centre && ! light) { g.setColour (col (kDark.line2, 0.8f)); g.fillRect (R (r.getX(), r.getCentreY(), r.getWidth(), 0.8f)); }
        if (has && c.n > 0)
        {
            if (! light) { auto p = pathOf (c, r); if (fill) { auto q = p; const float y = centre ? r.getCentreY() : r.getBottom(); q.lineTo (r.getRight(), y); q.lineTo (r.getX(), y); q.closeSubPath(); g.setColour (colour.withAlpha (0.16f * s)); g.fillPath (q); } g.setColour (colour.withAlpha (s)); g.strokePath (p, juce::PathStrokeType (2)); }
            for (int i = 0; i < c.n; ++i) { const P2 q (r.getX() + c.p[(size_t) i].x * r.getWidth(), r.getBottom() - c.p[(size_t) i].y * r.getHeight()); g.setColour (i == grab ? colour : col (T().inset)); g.fillEllipse (R (7, 7).withCentre (q)); g.setColour (colour.withAlpha (s)); g.drawEllipse (R (7, 7).withCentre (q), 1.5f); }
        }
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
        if (grab >= 0 && grab < c.n) { auto& p = c.p[(size_t) grab]; if (e.mods.isShiftDown()) { x = std::round (x * 16) / 16; y = std::round (y * 8) / 8; } if (grab > 0 && grab < c.n - 1) p.x = juce::jlimit (c.p[(size_t) grab - 1].x + 0.001f, c.p[(size_t) grab + 1].x - 0.001f, x); p.y = y; set (c); h.status = Str (juce::roundToInt (p.x * 100)) + " % across, " + Str (juce::roundToInt (p.y * 100)) + " % up."; }
        else if (bendAt >= 0) { auto& p = c.p[(size_t) bendAt]; const float up = c.p[(size_t) bendAt + 1].y >= p.y ? 1.0f : -1.0f; p.bend = juce::jlimit (-1.0f, 1.0f, bend0 - up * (float) e.getDistanceFromDragStartY() / 90); set (c); }
        repaint();
    }
    void CurveBox::mouseDoubleClick (const juce::MouseEvent& e)
    {
        if (onHead && e.y < kHead) return;
        if (e.mods.isPopupMenu()) return; bendAt = -1; auto c = get(); const auto r = area(); if ((c.n < 2 || (drawn && ! drawn())) && first) { c = first(); set (c); h.remake(); for (int i = 0; i < c.n; ++i) if (e.position.getDistanceFrom ({ r.getX() + c.p[(size_t) i].x * r.getWidth(), r.getBottom() - c.p[(size_t) i].y * r.getHeight() }) < 9) return; }      // the shape becomes a drawn one, and the point goes where the click was if (c.n < 2) { c.n = 2; c.p[0] = { 0, centre ? 0.5f : 0, 0 }; c.p[1] = { 1, centre ? 0.5f : 1, 0 }; set (c); repaint(); return; }
        for (int i = 1; i < c.n - 1; ++i) if (e.position.getDistanceFrom ({ r.getX() + c.p[(size_t) i].x * r.getWidth(), r.getBottom() - c.p[(size_t) i].y * r.getHeight() }) < 9) { for (int k = i; k + 1 < c.n; ++k) c.p[(size_t) k] = c.p[(size_t) k + 1]; --c.n; grab = -1; set (c); repaint(); return; }
        if (c.n >= cap) { h.status = "This curve is full: " + Str (cap) + " points."; return; } const float x = juce::jlimit (0.002f, 0.998f, (e.position.x - r.getX()) / r.getWidth()), y = juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight()); int at = 1; while (at < c.n - 1 && c.p[(size_t) at].x < x) ++at; for (int k = c.n; k > at; --k) c.p[(size_t) k] = c.p[(size_t) k - 1]; c.p[(size_t) at] = { x, y, 0 }; ++c.n; grab = at; set (c); repaint();
    }

    //========================================================================== panel
    struct TabHead : Ctl
    {
        TabHead (Host& x, Panel& q, int n) : Ctl (x), p (q), i (n) { setWantsKeyboardFocus (n == q.cur); setTitle (q.tabs[(size_t) n].name); if (p.tabs[(size_t) n].source > 0) tip = "Drag " + p.tabs[(size_t) n].name + " onto a dial to make it move that dial. A dot marks a tab that is in use."; }
        Panel& p; int i; bool was = false;
        void tick() override { const auto& t = p.tabs[(size_t) i]; const bool u = t.used && t.used(); if (u != was) { was = u; repaint(); } }
        void paint (G& g) override
        {
            const auto& t = p.tabs[(size_t) i]; const bool o = p.cur == i; const auto r = getLocalBounds().toFloat(), z = r.reduced (1, 2); const Str& nm = t.brief.isNotEmpty() ? t.brief : t.name; if (o) face (g, z.reduced (1, 0.5f), Face::key, 3.5f, col (T().sel));
            if (h.dragSrc > 0 && h.dragOver == this && ! o && h.dragFrom != this) { g.setColour (srcCol (h.dragSrc)); g.fillRect (R (z.getX() + 3, z.getBottom() - 2, (z.getWidth() - 6) * juce::jmin (1.0f, (float) h.dragHeld / 15), 2)); }
            snug (nm, plex (12, 1), r.getWidth() + 4); text (g, nm, r, plex (12, 1), o ? inkOn (col (T().sel)) : col (hot ? T().text : T().text2), Just::centred); if (was) { g.setColour (o ? inkOn (col (T().sel)) : t.source > 0 ? srcCol (t.source) : t.colour); g.fillEllipse (R (3.6f, 3.6f).withCentre ({ r.getRight() - 4.5f, r.getY() + 6 })); } if (key && hasKeyboardFocus (false)) ring (g, z);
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
    R Panel::tray() const { const float w = trayW > 0 ? trayW : (float) getWidth() - 2 * pad; float sum = 4; for (const auto& t : tabs) sum += wide (t.brief.isNotEmpty() ? t.brief : t.name, plex (12, 1)) + 18; return { pad, trayY, juce::jmin (w, sum), trayH }; }
    R Panel::tabRect (int i) const                                                          // as wide as its word; when all do not fit, each gives up the same room
    {
        const auto all = tray(); float sum = 0, x = 0; std::vector<float> w; for (const auto& t : tabs) { w.push_back (wide (t.brief.isNotEmpty() ? t.brief : t.name, plex (12, 1))); sum += w.back(); } const float room = (all.getWidth() - 4 - sum) / (float) juce::jmax (1, (int) tabs.size()); for (int k = 0; k < i; ++k) x += w[(size_t) k] + room; return { all.getX() + 2 + x, all.getY(), w[(size_t) i] + room, all.getHeight() };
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
        if (old.isNull()) return; const float f = juce::jlimit (0.0f, 1.0f, (float) (h.nowMs() - oldAt) / 90); if (f < 1) { g.setOpacity (1 - f); g.drawImage (old, getLocalBounds().withTrimmedTop ((int) foot() + 2).toFloat()); g.setOpacity (1); }
    }
    void Panel::grow (float at, float by) { for (auto& k : kids) { auto r = k->getBounds(); if ((float) r.getY() >= at) k->setBounds (r.translated (0, juce::roundToInt (by))); else if ((float) r.getBottom() > at) k->setBounds (r.withHeight (r.getHeight() + juce::roundToInt (by))); } }
    void Panel::tick() { if (! old.isNull()) { if (h.nowMs() - oldAt > 90) old = {}; repaint(); } for (auto* t : heads) t->tick(); for (auto& k : kids) k->tick(); }
    void Page::paint (G& g)
    {
        if (back) back (g); for (auto& c : parts) if (auto* q = dynamic_cast<Panel*> (c.get()); q != nullptr && q->isVisible() && ! q->bare) { const auto r = q->getBounds(); const auto o = r.expanded (12); const int e = 14; if (g.clipRegionIntersects (o.withHeight (e)) || g.clipRegionIntersects (o.withTop (o.getBottom() - e)) || g.clipRegionIntersects (o.withWidth (e)) || g.clipRegionIntersects (o.withLeft (o.getRight() - e))) face (g, r.toFloat(), Face::plate, 8, col (T().panel), {}, 1); }
    }
    void Panel::paint (G& g)
    {
        const auto r = getLocalBounds().toFloat(); if (! bare) face (g, r, Face::plate, 8, col (T().panel));
        if (tabs.size() > 1) face (g, tray(), Face::tray, 5, col (T().tabClosed));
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
        if (s >= mFlyAngle)                                                                     // the flight: where the sound has just been, the newest at the right. At rest a calm line
        {
            const auto& past = h.flown[(size_t) juce::jmin (3, s - mFlyAngle)]; const int n = h.sounding ? h.flownMany : 0; const bool both = md::twoSided (s, st); auto yOf = [&] (float v) { return r.getBottom() - 1 - (r.getHeight() - 2) * juce::jlimit (0.0f, 1.0f, both ? 0.5f * (v + 1) : v); }; const float zero = yOf (0);
            if (n < 2) { g.setColour (k.withMultipliedAlpha (0.4f)); g.fillRect (R (r.getX(), zero - 0.6f, r.getWidth(), 1.2f)); return; }
            float last = 0; for (int i = 0; i < n; ++i) { const float v = past[(size_t) ((h.flownAt - n + 1 + i + Host::kFlown) % Host::kFlown)], x = r.getRight() - r.getWidth() * (float) (n - 1 - i) / (Host::kFlown - 1), y = yOf (v); if (i == 0 || (both && std::abs (v - last) > 1)) p.startNewSubPath (x, y); else p.lineTo (x, y); last = v; g.setColour (k.withMultipliedAlpha (0.22f)); g.fillRect (R (x - r.getWidth() / (Host::kFlown - 1), juce::jmin (y, zero), r.getWidth() / (Host::kFlown - 1), std::abs (y - zero)).getIntersection (r)); }      // past the back the angle jumps from one side to the other: no line there
            g.setColour (k); g.strokePath (p, juce::PathStrokeType (1.4f)); if (live) { g.setColour (col (kDark.value)); g.fillEllipse (R (4, 4).withCentre ({ r.getRight() - 1, yOf (last) })); } return;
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
        for (int l = 0; l < kLayers; ++l) { float lx, ly; padLayer (l, lx, ly); const P2 q (m.x + lx * s, m.y - ly * s); const bool on = h.engineOf (l) < kEngines; const float a = juce::jlimit (0.0f, 1.0f, gains[l] * 0.5f); const Col k = slotCol (l, on ? 1.0f : 0.35f); if (on) { g.setColour (k.withMultipliedAlpha (0.12f + 0.6f * a)); g.drawLine ({ at, q }, 0.6f + 1.6f * a); halo (g, q, 17, k, a); } g.setColour (col (T().inset)); g.fillEllipse (R (19, 19).withCentre (q)); g.setColour (k); g.drawEllipse (R (19, 19).withCentre (q), 1.6f); text (g, Str (l + 1), R (20, 16).withCentre (q), plex (12, 2), col (kDark.text, on ? 1.0f : 0.5f), Just::centred);
            if (nm && on) { const float ox = lx > 0.3f ? 14.0f : lx < -0.3f ? -74.0f : -30.0f, oy = std::abs (lx) <= 0.3f ? (ly > 0 ? -26.0f : 12.0f) : -7.0f; text (g, h.layerName (l), R (q.x + ox, q.y + oy, 60, 14), plex (11), col (kDark.text2), lx > 0.3f ? Just::centredLeft : lx < -0.3f ? Just::centredRight : Just::centred); } }
        if (h.st().nPath > 1) { juce::Path p; for (int i = 0; i <= 120; ++i) { float a, c; padPath (h.st(), (float) i / 120.0f, a, c); const P2 q (m.x + a * s, m.y - c * s); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); } g.setColour (col (kDark.trace, 0.6f)); g.strokePath (p, juce::PathStrokeType (1.2f)); }
        halo (g, at, 14, col (kDark.value), 0.8f); g.setColour (col (kDark.value)); g.fillEllipse (R (8, 8).withCentre (at));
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
        for (int i = 0; i < 4; ++i) { const float x = 12 + 72.0f * (float) (i % 2), y = top + (H - top - 8) / 2 * (float) (i / 2); p.toggle (R (x, y, 68, (H - top - 8) / 2 - 4), box[i].n, box[i].c); }
        auto held = std::make_shared<int> (-1); const R kr (166, top, p.pad > 8 ? 896.0f : 920.0f, H - top - 8); auto& d = p.display (kr, [&h] (G& g, R r) { keyboard (g, r, h, 24, 96); }); d.grid = false; d.tip = "Click to play.";
        d.mouse = [&h, held, kr] (const juce::MouseEvent& e, int what) { if (what > 2) return; const int n = what == 2 ? -1 : keyAt (e.position, kr.withZeroOrigin(), 24, 96); if (n == *held) return; if (*held >= 0) h.p.keys.noteOff (1, *held, 0); *held = n; if (n >= 0) h.p.keys.noteOn (1, n, 0.8f); };
        p.note (R (1094, top - 1, 150, 14), "Notes go to", col (T().muted), 11); p.seg (R (1092, top + 14, 166, 21), glob (uNotesTo), list (names::notesTo));
        for (int l = 0; l < kLayers; ++l) { const int c = layerS (l, sRouteNotes); auto& b = p.button (R (1100 + 19.0f * (float) l, top + 42, 17, 18), Str (l + 1), [&h, c] { h.change (c, h.on (c) ? 0.0f : 1.0f); }); b.on = [&h, c] { return h.on (c); }; b.fill = slotPage (l); b.px = 11; b.tip = "Layer " + Str (l + 1) + " takes notes."; }
    }
    static void modStrip (Panel& p)
    {
        Host& h = p.h; const int n = kSources - 1 - 8; const float w = (float) p.getWidth() - 4, one = w / (float) n; int i = 0;
        for (int s = 1; s < kSources; ++s)
        {
            if (s >= mMacro1 && s < mGest1) continue; const R r (2 + one * (float) i++, 30, one - 2, (float) p.getHeight() - 33);
            struct Cell : Display { using Display::Display; int s = 0; void tick() override { if (! h.sounding || ((h.beat + s) & 1) == 0) Display::tick(); }      // 15 a second
                 void mouseDown (const juce::MouseEvent&) override { h.dragSrc = 0; } void mouseDrag (const juce::MouseEvent& e) override { h.dragSource (*this, e, s); }
                void mouseUp (const juce::MouseEvent& e) override { if (h.dropSource (*this, e) || ! getLocalBounds().contains (e.getPosition())) return; auto* H = &h; const int q = s; h.lastSrc = q; pickDest (h, *this, [H, q] (int d) { H->connect (q, d); }); } };
            auto& c = p.add<Cell> (r, [&h, s] (G& g, R q) { const int used = h.rowsFrom (s); const Col k = srcCol (s, false).withMultipliedAlpha (used ? 1.0f : 0.5f); g.setColour (k); g.fillRect (q.withHeight (2)); text (g, srcShort (s), R (q.getX() + 2, q.getY() + 4, q.getWidth() - 3, 12), plex (10, 1), col (used ? kDark.text : kDark.muted)); if (used > 1) text (g, Str (used), R (q.getX(), q.getY() + 4, q.getWidth() - 1, 12), plex (10, 1), k, Just::centredRight); drawSource (g, q.withTrimmedTop (19).reduced (3, 3), h, s, k, true); }); c.s = s; c.grid = false; c.tip = "Drag " + srcName (s) + " onto a dial to make it move that dial, or click it for a list." + (h.rowsFrom (s) == 0 ? Str() : " It moves " + Str (h.rowsFrom (s)) + (h.rowsFrom (s) == 1 ? " control now." : " controls now."));
        }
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
                case 0: { const float x0 = p.tray().getRight() + 12, w = ((float) p.getWidth() - 10 - x0 + 6) / 8; for (int m = 0; m < 8; ++m) { const auto& nm = h.st().macroName[(size_t) m]; p.add<Slim> (R (x0 + w * (float) m, 7, w - 6, 30), pMacros + m, nm[0] ? Str (nm.data()) : Str (control (pMacros + m).name).fromLastOccurrenceOf (" ", false, false), col (T().value)).dragPx = 150; } break; }
                case 1: keysTab (p, 38); break;
                case 2: p.lamp (17, 47, glob (uChordOn), sq); p.note (R (30, 39, 96, 16), "Chord player", col (T().text), 12, Just::centredLeft, 1); cap (134, 41, "Key", 34); p.menu (R (168, 37, 118, 21), glob (uKey), list (names::key)); cap (134, 72, "Mode", 34); p.menu (R (168, 68, 118, 21), glob (uMode), list (names::mode)).arrows = false; cap (298, 41, "Chord", 44); p.menu (R (342, 37, 140, 21), glob (uChord), list (names::chord)); cap (298, 72, "Voicing", 44); p.menu (R (342, 68, 140, 21), glob (uVoicing), list (names::voicing));
                    p.display (R (496, 34, 316, 60), [&h] (G& g, R r) { int o[7]; const int k = 60 + h.geti (glob (uKey)), n = ply::chordOf (h.st(), k, o); text (g, "The key " + noteName (k) + " plays", R (r.getX() + 8, r.getY() + 3, 100, 14), plex (11), col (kDark.muted)); keyboard (g, r.withTrimmedTop (18).reduced (5, 3), h, 48, 95); for (int i = 0; i < n; ++i) text (g, noteName (o[i]), R (r.getX() + 108 + 28.0f * (float) i, r.getY() + 3, 28, 14), plex (12, 1), col (kDark.fam[famSeq])); }).grid = false;
                    p.sideDial (glob (uStrum), 824, 64, 19, 106, "Strum", sq); p.sideDial (glob (uChordSpread), 932, 64, 19, 106, "Spread", sq); p.sideDial (glob (uTilt), 1040, 64, 19, 106, "Tilt", sq); p.sideDial (glob (uHuman), 1148, 64, 19, 106, "Human", sq); break;
                case 3: p.lamp (17, 47, glob (uArpOn), sq); p.note (R (30, 39, 96, 16), "Arpeggiator", col (T().text), 12, Just::centredLeft, 1); cap (134, 41, "Order", 34); p.menu (R (168, 37, 150, 21), glob (uArpOrder), list (names::order)); cap (134, 72, "Rate", 34); p.menu (R (168, 68, 66, 21), glob (uArpRate), list (names::rate)).arrows = false; p.seg (R (240, 68, 78, 21), glob (uArpFeel), { "S", "T", "D" });
                    p.display (R (330, 35, 330, 58), [&h] (G& g, R r) { const auto& pt = h.st().pattern[(size_t) h.geti (glob (uPattern))]; const int n = juce::jlimit (1, 64, h.geti (glob (uArpSteps))); const float w = r.getWidth() / (float) n; for (int i = 0; i < n; ++i) { const auto& s = pt.step[(size_t) i]; const bool nowS = h.sounding && h.v.arpStep == i; if (s.rest) { g.setColour (col (kDark.muted)); g.fillRect (R (r.getX() + w * ((float) i + 0.3f), r.getCentreY(), w * 0.4f, 1)); continue; } const float v = (float) s.velocity / 127.0f; g.setColour (nowS ? col (kDark.value) : col (kDark.fam[famSeq], s.note >= 0 ? 0.9f : 0.5f)); const float y = r.getBottom() - 4 - v * (r.getHeight() - 10); g.fillRect (R (r.getX() + w * (float) i + 1, y, juce::jmax (1.0f, (w - 2) * juce::jmin (1.0f, (float) s.length / 100.0f)), r.getBottom() - 4 - y)); } });
                    p.sideDial (glob (uArpSteps), 676, 64, 19, 120, "Steps", sq); p.sideDial (glob (uArpOct), 800, 64, 19, 120, "Octaves", sq); p.sideDial (glob (uArpGate), 924, 64, 19, 120, "Gate", sq); p.sideDial (glob (uArpSwing), 1048, 64, 19, 120, "Swing", sq); p.toggle (R (1180, 37, 72, 22), "Latch", glob (uLatch)); p.toggle (R (1180, 67, 72, 22), "Retrig", glob (uRetrig)); break;
                case 4: p.lamp (17, 47, glob (uStutOn), sq); p.note (R (30, 39, 96, 16), "Stutter", col (T().text), 12, Just::centredLeft, 1); { auto& k = p.add<Num> (R (134, 37, 120, 21), glob (uStutKey), "Hold key", sq); k.fmt = [] (float v) { return noteName (juce::roundToInt (v)); }; } p.add<Num> (R (134, 68, 120, 21), glob (uStutBars), "Bars", sq); p.menu (R (262, 37, 120, 21), glob (uStutGrid), list (names::rate)).prefix = "Grid "; p.toggle (R (262, 68, 120, 21), "Next beat", glob (uStutNext));
                    p.display (R (394, 34, 330, 60), [&h] (G& g, R r) { static const char* const ln[] = { "Repeat", "Reverse", "Tape stop", "Freeze", "Silence" }; for (int l = 0; l < 5; ++l) { const float y = r.getY() + r.getHeight() * (float) l / 5; text (g, ln[l], R (r.getX() + 4, y, 50, r.getHeight() / 5), plex (10), col (kDark.muted)); } const auto& s = h.st(); const float x0 = r.getX() + 52, w = (r.getWidth() - 54) / juce::jmax ((double) 1.0f, (float) h.geti (glob (uStutBars)) * 4 / md::rateBeats (h.geti (glob (uStutGrid)))); for (int i = 0; i < s.nStutter; ++i) { const auto& b = s.stutter[(size_t) i]; g.setColour (col (kDark.fam[famSeq], 0.8f)); g.fillRect (R (x0 + w * b.start, r.getY() + r.getHeight() * b.lane / 5 + 2, juce::jmax (2.0f, w * b.len - 1), r.getHeight() / 5 - 4)); } if (h.v.stutPos >= 0 && h.sounding) { g.setColour (col (kDark.value)); g.fillRect (R (x0 + h.v.stutPos * (r.getWidth() - 54), r.getY(), 1.2f, r.getHeight())); } }).grid = false;
                    p.sideDial (glob (uStutTone), 740, 64, 19, 124, "Tone", sq); p.sideDial (glob (uStutFade), 868, 64, 19, 124, "Fade", sq); p.sideDial (glob (uStutStop), 996, 64, 19, 124, "Stop", sq); p.sideDial (glob (uStutMix), 1124, 64, 19, 124, "Mix", sq); break;
                default: { cap (14, 41, "Play", 56); p.seg (R (72, 37, 220, 21), glob (uPoly), list (names::poly)); cap (14, 72, "When full", 56); p.seg (R (72, 68, 220, 21), glob (uSteal), list (names::steal)); p.add<Num> (R (302, 37, 104, 21), glob (uVoices), "Voices", col (T().value)); p.add<Num> (R (302, 68, 104, 21), glob (uBendUp), "Bend", col (T().value)); cap (418, 41, "Same note", 100); p.menu (R (416, 68, 160, 21), glob (uSameNote), list (names::same));
                    p.display (R (588, 35, 180, 58), [&h] (G& g, R r) { const int n = juce::jlimit (1, 32, h.geti (glob (uVoices))), v = h.sounding ? h.v.voices : 0; text (g, Str (v) + " of " + Str (n) + " voices sound", R (r.getX() + 8, r.getY() + 3, 168, 14), plex (11), col (kDark.muted)); const float w = (r.getWidth() - 16) / 16; for (int i = 0; i < n; ++i) { const R c (r.getX() + 8 + w * (float) (i % 16), r.getY() + 21 + 16.0f * (float) (i / 16), w - 3, 13); g.setColour (i < v ? col (kDark.trace) : col (kDark.line)); g.fillRect (c); } }).grid = false;
                    p.sideDial (glob (uGlide), 780, 64, 19, 97, "Glide", col (T().value)); p.sideDial (glob (uDrift), 876, 64, 19, 97, "Drift", col (T().value)); p.sideDial (glob (uAnalog), 974, 64, 19, 97, "Analog", col (T().value)); p.sideDial (glob (uSpread), 1072, 64, 19, 97, "Spread", col (T().value)); p.sideDial (glob (uA4), 1168, 64, 19, 97, "Tuning", col (T().value)); }
            }
                    if (tab > 0) for (auto& k : p.kids) k->setTopLeftPosition (12 + juce::roundToInt ((float) (k->getX() - 8) * 0.976f), k->getY() + 4);      // laid out for 1264 across
        }); p.cur = openTab; if (six) { p.pad = 10; p.trayY = 9; p.trayH = 26; }
        if (! six) { auto place = [&p] (int t) { p.setBounds (t == 0 ? juce::Rectangle<int> (8, 720, 1264, 78) : juce::Rectangle<int> (8, 678, 1264, 120)); p.toFront (false); }; p.onTab = place; place (openTab); }
        return p;
    }
}
