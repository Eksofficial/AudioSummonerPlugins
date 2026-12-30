// Sanctum 2: a card in the middle of the window. The plates, knobs, needles and lamps are the first Sanctum's rendered images
// (SanctumArt.h, Assets/); its controls stand where the dial has turned them, and work by hand.

#include "Sanctum2Editor.h"
#include "Sanctum2Assets.h"
#include <cmath>
#include <algorithm>
#include <map>

using namespace snc;
using namespace snc::ui;

juce::String snc::ui::formatValue (const sk::ParamInfo& info, float v)
{
    if (info.kind == 2 && info.choices != nullptr) return info.choices[juce::jlimit (0, info.numChoices - 1, juce::roundToInt (v))];
    if (info.kind == 1) return v > 0.5f ? "On" : "Off";
    const juce::String unit (info.unit);
    if (unit == "Hz")
    {
        if (v >= 1000.0f) return juce::String (v / 1000.0f, v >= 9950.0f ? 0 : 1) + " kHz";
        return juce::String (juce::roundToInt (v)) + " Hz";
    }
    if (unit == ":1") return juce::String (v, v >= 10.0f ? 0 : 1) + ":1";
    juce::String s = juce::String (v, info.decimals);
    if (info.signedDisplay && v > 0.0f) s = "+" + s;
    return unit.isEmpty() ? s : s + " " + unit;
}

const juce::Image& snc::ui::asset (const char* name)
{
    static std::map<std::string, juce::Image> cache;
    auto it = cache.find (name);
    if (it == cache.end())
    {
        int size = 0;
        const char* data = Sanctum2Assets::getNamedResource (name, size);
        juce::Image img = data != nullptr ? juce::ImageFileFormat::loadFrom (data, (size_t) size) : juce::Image();
        jassert (img.isValid());   // a name in SanctumArt.h with no file in Assets/
        it = cache.emplace (name, img).first;
    }
    return it->second;
}

namespace
{
    int paramIndex (const char* id)
    {
        static std::map<std::string, int> m;
        if (m.empty()) for (int i = 0; i < kNumParams; ++i) m[kParams[i].id] = i;
        const auto it = m.find (id);
        return it == m.end() ? -1 : it->second;
    }

    // each card's In switch, by the card's parameter prefix
    const char* const kPrefix[kNumModules] = { "", "vl", "eq", "hs", "cp", "br", "un", "rv", "lm", "vg", "se", "st", "ch", "ec",
                                               "gd", "sh", "cv", "sc", "sr", "wg", "ab", "pg", "fl" };

    // "needle_130_png" -> "needle_130_shadow_png"
    std::string withSuffix (const char* img, const char* suffix)
    {
        std::string s (img);
        return s.substr (0, s.size() - 4) + suffix + "_png";
    }

    std::vector<std::string> split (const char* list)
    {
        std::vector<std::string> out;
        if (list == nullptr) return out;
        juce::StringArray a; a.addTokens (list, ",", "");
        for (auto& t : a) out.push_back (t.toStdString());
        return out;
    }

    // a lit lamp image, drawn over the plate's dark lens: its size follows the lens (the images are made for a lens of radius 2.75 pt)
    void drawLamp (juce::Graphics& g, const juce::Image& img, float cx, float cy, float r, float b)
    {
        if (b <= 0.01f || ! img.isValid()) return;
        const float s = (float) img.getWidth() * 0.5f * (r / 2.75f);
        g.setOpacity (juce::jlimit (0.0f, 1.0f, b));
        g.drawImage (img, { cx - s * 0.5f, cy - s * 0.5f, s, s });
        g.setOpacity (1.0f);
    }
}

//==============================================================================
Part::Part (Card& c, Sanctum2Processor& p, const art::Ctl& ct, int prm) : ctl (ct), param (prm), card (c), proc (p)
{
    rp = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (proc.info (param).id));
    if (ctl.img != nullptr && ctl.kind != art::eye)
    {
        strip = asset (ctl.img);
        fw = ctl.frame > 0 ? ctl.frame : juce::jmax (1, strip.getWidth());
        frames = juce::jmax (1, strip.getHeight() / fw);
    }
    if (ctl.kind == art::button && ctl.lit != nullptr) lit = asset (ctl.lit);
    const float size = ctl.kind == art::eye ? ctl.r * 2.0f : (float) fw * 0.5f;
    if (ctl.kind == art::slider)   // the whole track, so the cap can travel along it
        setBounds (juce::Rectangle<float> ({ ctl.x, ctl.y }, { ctl.x + ctl.dx, ctl.y + ctl.dy }).expanded (size * 0.5f).getSmallestIntegerContainer());
    else
        setBounds (juce::Rectangle<float> (ctl.x - size * 0.5f, ctl.y - size * 0.5f, size, size).getSmallestIntegerContainer());
    setMouseCursor (ctl.kind == art::knob ? juce::MouseCursor::UpDownResizeCursor
                    : ctl.kind == art::slider ? (std::abs (ctl.dy) > std::abs (ctl.dx) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::LeftRightResizeCursor)
                    : juce::MouseCursor::PointingHandCursor);
    const auto& info = proc.info (param);
    juce::String tip = juce::String (info.name);
    if (const char* h = snc::help (param)) if (*h != 0) tip << "\n" << h;
    setTooltip (tip);
}

juce::Point<float> Part::capAt (float norm) const
{
    return juce::Point<float> (ctl.x + ctl.dx * norm, ctl.y + ctl.dy * norm) - getPosition().toFloat();
}

bool Part::hitTest (int x, int y)
{
    const auto c = ctl.kind == art::slider ? capAt (shownNorm()) : getLocalBounds().toFloat().getCentre();
    return juce::Point<float> ((float) x, (float) y).getDistanceFrom (c) <= juce::jmax (8.0f, ctl.r);
}

// where the control stands: your own setting with the dial on top of it, as far as the control goes
float Part::shownNorm() const
{
    const auto& i = proc.info (param);
    return rp != nullptr ? rp->convertTo0to1 (juce::jlimit (i.lo, i.hi, card.effective (param))) : 0.0f;
}

int Part::frameNow() const
{
    const float v = card.effective (param);
    switch (ctl.kind)
    {
        case art::knob:   return juce::jlimit (0, frames - 1, juce::roundToInt (shownNorm() * (float) (frames - 1)));
        case art::slider: return juce::roundToInt (shownNorm() * 1000.0f);   // a position, not a frame
        case art::sel:
        {
            const int i = juce::roundToInt (v);
            if (juce::isPositiveAndBelow (i, (int) ctl.choiceFrames.size())) return juce::jlimit (0, frames - 1, ctl.choiceFrames[(size_t) i]);
            return juce::jlimit (0, frames - 1, i);
        }
        case art::toggle: case art::button: return v > 0.5f ? juce::jmin (1, frames - 1) : 0;
        default: return juce::roundToInt (v);
    }
}

void Part::paint (juce::Graphics& g)
{
    if (ctl.kind == art::eye || ! strip.isValid()) return;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    const int f = frameNow();
    lastFrame = f;
    if (ctl.kind == art::slider)
    {
        const auto c = capAt ((float) f / 1000.0f);
        const float s = (float) fw * 0.5f;
        g.drawImage (strip, juce::Rectangle<float> (c.x - s * 0.5f, c.y - s * 0.5f, s, s));
        return;
    }
    g.drawImage (strip, 0, 0, getWidth(), getHeight(), 0, f * fw, fw, fw);
    if (ctl.kind == art::button && proc.getParam (param) > 0.5f)
        drawLamp (g, lit, (float) getWidth() * 0.5f, (float) getHeight() * 0.5f, 3.2f, 0.9f);
}

void Part::refresh()
{
    if (ctl.kind != art::eye && frameNow() != lastFrame) repaint();
}

juce::String Part::valueText() const { return formatValue (proc.info (param), card.effective (param)); }

void Part::gesture (bool begin)
{
    if (rp == nullptr) return;
    if (begin) rp->beginChangeGesture(); else rp->endChangeGesture();
}

void Part::set (float plain)
{
    if (rp != nullptr) rp->setValueNotifyingHost (rp->convertTo0to1 (plain));
}

void Part::mouseEnter (const juce::MouseEvent&) { if (ctl.kind != art::eye) card.showValue (this); }
void Part::mouseExit (const juce::MouseEvent&)  { if (! dragging) card.showValue (nullptr); }

void Part::mouseDown (const juce::MouseEvent& e)
{
    moved = false;
    if (rp == nullptr) return;
    const auto& info = proc.info (param);
    if (e.mods.isPopupMenu() && info.kind == 2)
    {
        juce::PopupMenu m;
        const int cur = juce::roundToInt (proc.getParam (param));
        for (int i = 0; i < info.numChoices; ++i) m.addItem (i + 1, info.choices[i], true, i == cur);
        juce::Component::SafePointer<Part> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
        {
            if (safe != nullptr && r > 0) safe->proc.setParamFromUi (safe->param, (float) (r - 1));
        });
        return;
    }
    startNorm = rp->getValue();
    startY = e.position.y;
    startX = e.position.x;
    if (ctl.kind == art::knob || ctl.kind == art::sel || ctl.kind == art::slider) { dragging = true; gesture (true); card.showValue (this); }
}

void Part::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging || rp == nullptr) return;
    const float dy = startY - e.position.y;
    if (std::abs (dy) > 2.0f || std::abs (e.position.x - startX) > 2.0f) moved = true;
    if (ctl.kind == art::slider)
    {
        // the cap follows the hand along its track (Shift: finer)
        const float len2 = juce::jmax (1.0f, ctl.dx * ctl.dx + ctl.dy * ctl.dy);
        const float along = ((e.position.x - startX) * ctl.dx + (e.position.y - startY) * ctl.dy) / len2;
        rp->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, startNorm + along * (e.mods.isShiftDown() ? 0.25f : 1.0f)));
    }
    else if (ctl.kind == art::knob)
    {
        const float range = e.mods.isShiftDown() ? 800.0f : 200.0f;
        rp->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, startNorm + dy / range));
    }
    else
    {
        const auto& info = proc.info (param);
        const int start = juce::roundToInt (rp->convertFrom0to1 (startNorm));
        set ((float) juce::jlimit (0, info.numChoices - 1, start + juce::roundToInt (dy / 16.0f)));
    }
    refresh();
    card.showValue (this);
    card.repaint();
}

void Part::mouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    const auto& info = proc.info (param);
    if (dragging)
    {
        if (! moved && ctl.kind == art::sel) set ((float) ((juce::roundToInt (proc.getParam (param)) + 1) % juce::jmax (1, info.numChoices)));
        gesture (false);
        dragging = false;
    }
    else if (! e.mouseWasDraggedSinceMouseDown())
    {
        if (ctl.kind == art::eye) proc.setParamFromUi (param, (float) ((juce::roundToInt (proc.getParam (param)) + 1) % juce::jmax (1, info.numChoices)));
        else proc.setParamFromUi (param, proc.getParam (param) > 0.5f ? 0.0f : 1.0f);
    }
    refresh();
    card.repaint();
    if (! isMouseOver()) card.showValue (nullptr);
}

void Part::mouseDoubleClick (const juce::MouseEvent&)
{
    if (rp == nullptr || (ctl.kind != art::knob && ctl.kind != art::slider)) return;
    rp->beginChangeGesture();
    rp->setValueNotifyingHost (rp->getDefaultValue());
    rp->endChangeGesture();
    refresh();
}

void Part::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (rp == nullptr || (ctl.kind != art::knob && ctl.kind != art::sel && ctl.kind != art::slider)) return;
    const float d = (w.isReversed ? -1.0f : 1.0f) * w.deltaY;
    if (std::abs (d) < 1.0e-4f) return;
    if (ctl.kind == art::knob || ctl.kind == art::slider) proc.setParamFromUi (param, rp->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, rp->getValue() + (d > 0 ? 0.02f : -0.02f))));
    else
    {
        const auto& info = proc.info (param);
        proc.setParamFromUi (param, (float) juce::jlimit (0, info.numChoices - 1, juce::roundToInt (proc.getParam (param)) + (d > 0 ? 1 : -1)));
    }
    refresh();
    card.showValue (this);
}

//==============================================================================
Card::Card (Sanctum2Processor& p) : proc (p)
{
    setSize (kW, kH);
    build (mUndertow);
}

void Card::build (int module)
{
    shown = nullptr;
    parts.clear();
    meter.clear();
    spin.clear();
    for (int i = 0; i < kNumParams; ++i) eff[(size_t) i] = proc.getParam (i);
    id = module;
    panel = art::panel (module);
    plate = panel != nullptr ? asset (panel->plate) : juce::Image();
    inParam = module != mEmpty ? paramIndex ((juce::String (kPrefix[module]) + "_in").toRawUTF8()) : -1;
    if (panel != nullptr)
    {
        for (auto& c : panel->ctls)
        {
            const int n = c.kind == art::grid ? c.n * c.rows : (c.kind == art::ladder && c.each ? c.n : 1);
            meter.emplace_back ((size_t) n, 0.0f);
            spin.push_back (0.0f);
            if (c.param == nullptr) continue;
            const int prm = paramIndex (c.param);
            if (prm < 0) { jassertfalse; continue; }
            auto part = std::make_unique<Part> (*this, proc, c, prm);
            addAndMakeVisible (*part);
            parts.push_back (std::move (part));
        }
    }
    lastIn = isIn();
    repaint();
}

bool Card::isIn() const { return inParam < 0 || proc.getParam (inParam) > 0.5f; }

float Card::reading (const art::Ctl& c, int i, const snc::Dsp::View& v) const
{
    float x = 0.0f;
    switch (c.src)
    {
        case art::mod:   x = v.mod[id][juce::jlimit (0, 3, c.k + (c.each ? i : 0))]; break;
        case art::lufs:  x = v.lufs; break;
        case art::level: x = 20.0f * std::log10 (juce::jmax (1.0e-6f, juce::jmax (v.peak[0], v.peak[1]))); break;
        case art::cut:   x = v.cut[juce::jlimit (0, an::Absolve::NB - 1, c.n > 1 ? i % c.n : c.k)]; break;
        default: return 0.0f;
    }
    if (c.each) return x < -1.5f ? 0.0f : 0.35f + 0.65f * (0.5f + 0.5f * juce::jlimit (-1.0f, 1.0f, x));   // Choir: a voice on, and where its sweep is
    if (c.curve == 1) return juce::jlimit (0.0f, 1.0f, std::log1p (juce::jmax (0.0f, x)) / std::log1p (juce::jmax (1.0e-3f, c.hi)));
    return juce::jlimit (0.0f, 1.0f, (x - c.lo) / juce::jmax (1.0e-6f, c.hi - c.lo));
}

juce::Rectangle<int> Card::meterArea (const art::Ctl& c) const
{
    switch (c.kind)
    {
        case art::needle:
        {
            const float r = (float) asset (withSuffix (c.img, "_glass").c_str()).getWidth() * 0.25f + 4.0f;
            return juce::Rectangle<float> (c.x - r, c.y - r, 2.0f * r, 2.0f * r).getSmallestIntegerContainer();
        }
        case art::ladder: case art::grid:
        {
            const float pad = c.r * 3.2f + 2.0f;
            const float x1 = c.x + c.dx * (float) (c.n - 1), y1 = c.y + c.dy * (float) ((c.kind == art::grid ? c.rows : c.n) - 1);
            return juce::Rectangle<float> (juce::Point<float> (c.x, c.y), juce::Point<float> (x1, y1)).expanded (pad).getSmallestIntegerContainer();
        }
        case art::flame:   return juce::Rectangle<float> (c.x - 22.0f, c.y - 40.0f, 44.0f, 52.0f).getSmallestIntegerContainer();
        case art::dial:
            if (c.n <= 1) { const float r = (float) c.frame * 0.25f + 1.0f; return juce::Rectangle<float> (c.x - r, c.y - r, 2.0f * r, 2.0f * r).getSmallestIntegerContainer(); }
            [[fallthrough]];
        case art::spin:
        {
            const auto& im = asset (c.img);
            const float w = (float) im.getWidth() * 0.5f, h = (float) im.getHeight() / (float) juce::jmax (1, c.n) * 0.5f;
            return juce::Rectangle<float> (c.x - w * 0.5f, c.y - h * 0.5f, w, h).expanded (1.0f).getSmallestIntegerContainer();
        }
        case art::glow:
        {
            const auto& im = asset (c.img);
            const float w = (float) im.getWidth() * 0.5f, h = (float) im.getHeight() * 0.5f;
            return juce::Rectangle<float> (c.x - w * 0.5f, c.y - h * 0.5f, w, h).expanded (1.0f).getSmallestIntegerContainer();
        }
        case art::overlay: case art::eye: return getLocalBounds();
        default:
        {
            const float pad = juce::jmax (c.r, 2.75f) * 3.2f + 2.0f;
            return juce::Rectangle<float> (c.x - pad, c.y - pad, 2.0f * pad, 2.0f * pad).getSmallestIntegerContainer();
        }
    }
}

void Card::tick (const snc::Dsp::View& v, int module, float dial, bool playing)
{
    if (module != id) build (module);
    {
        // the card's controls as the engine has them
        const auto rg = moduleRange (id);
        for (int i = rg.first; i <= rg.last && i >= 0; ++i) eff[(size_t) i] = proc.getParam (i);
        if (rg.twist >= 0) eff[(size_t) rg.twist] = proc.getParam (rg.twist);
        law (id, dial, eff.data());
        works = playing;
    }
    t += 1.0f / 30.0f;
    const bool in = isIn();
    if (in != lastIn) { lastIn = in; repaint(); }
    for (auto& p : parts) p->refresh();
    if (panel == nullptr) return;
    const bool flag = id == mFlagellant;
    for (size_t i = 0; i < panel->ctls.size(); ++i)
    {
        const auto& c = panel->ctls[i];
        if (c.src == art::none && c.kind != art::eye) continue;
        bool changed = false;
        auto& m = meter[i];
        for (size_t j = 0; j < m.size(); ++j)
        {
            const float target = in && works ? reading (c, (int) j, v) : 0.0f;
            const float k = (c.kind == art::needle || c.kind == art::dial) ? (target > m[j] ? 0.45f : 0.15f) : (target > m[j] ? 0.6f : 0.25f);   // a needle's weight; a lamp's filament
            const float nv = m[j] + k * (target - m[j]);
            if (std::abs (nv - m[j]) > 0.002f) changed = true;
            m[j] = nv;
        }
        if (c.kind == art::eye) changed = proc.getParam (paramIndex (c.param)) > 0.5f;   // the eye's glow breathes
        if (c.kind == art::flame || (flag && c.kind == art::needle)) changed = true;     // the candle flickers, the needle trembles
        if (c.flicker && m[0] > 0.01f) changed = true;
        if (c.kind == art::spin && in && works)                                                  // the reels turn, faster when it's loud
        {
            const int n = juce::jmax (1, c.n);
            spin[i] = std::fmod (spin[i] + 0.35f + 0.9f * m[0], (float) n);
            changed = true;
        }
        if (changed) repaint (meterArea (c));
    }
}

void Card::drawMeter (juce::Graphics& g, const art::Ctl& c, size_t i)
{
    const auto& m = meter[i];
    switch (c.kind)
    {
        case art::needle:
        {
            float deg = c.a0 + (c.a1 - c.a0) * m[0];
            if (id == mFlagellant) deg += (0.35f + 2.0f * meter[i][0]) * (std::sin (t * 41.0f) * 0.6f + std::sin (t * 23.0f) * 0.4f);   // a nervous needle
            const float ang = juce::degreesToRadians (deg);
            const auto& nd = asset (c.img);
            const auto& sh = asset (withSuffix (c.img, "_shadow").c_str());
            const auto& cap = asset (withSuffix (c.img, "_cap").c_str());
            const auto& gl = asset (withSuffix (c.img, "_glass").c_str());
            auto tf = [&] (const juce::Image& im, float dx, float dy)
            {
                return juce::AffineTransform::translation (-(float) im.getWidth() * 0.5f, -c.pivot).scaled (0.5f).rotated (ang).translated (c.x + dx, c.y + dy);
            };
            g.drawImageTransformed (sh, tf (sh, 1.6f, 2.0f));
            g.drawImageTransformed (nd, tf (nd, 0.0f, 0.0f));
            const float cw = (float) cap.getWidth() * 0.5f, gw = (float) gl.getWidth() * 0.5f;
            g.drawImage (cap, { c.x - cw * 0.5f, c.y - cw * 0.5f, cw, cw });
            g.drawImage (gl, { c.x - gw * 0.5f, c.y - gw * 0.5f, gw, gw });
            break;
        }
        case art::lamp:
        {
            const auto lit = split (c.lit);
            if (! lit.empty()) drawLamp (g, asset (lit[0].c_str()), c.x, c.y, c.r, m[0]);
            break;
        }
        case art::ladder:
        {
            const auto lit = split (c.lit);
            for (int j = 0; j < c.n; ++j)
            {
                const int pos = c.invert ? c.n - 1 - j : j;
                const float b = c.each ? m[(size_t) j] : juce::jlimit (0.0f, 1.0f, m[0] * (float) c.n - (float) pos);
                drawLamp (g, asset (lit[(size_t) juce::jmin (j, (int) lit.size() - 1)].c_str()), c.x + c.dx * (float) j, c.y + c.dy * (float) j, c.r, b);
            }
            break;
        }
        case art::grid:
        {
            const auto lit = split (c.lit);
            for (int col = 0; col < c.n; ++col)
                for (int row = 0; row < c.rows; ++row)
                {
                    const float b = juce::jlimit (0.0f, 1.0f, m[(size_t) col] * (float) c.rows - (float) (c.rows - 1 - row));
                    drawLamp (g, asset (lit[(size_t) juce::jmin (row, (int) lit.size() - 1)].c_str()), c.x + c.dx * (float) col, c.y + c.dy * (float) row, c.r, b);
                }
            break;
        }
        case art::flame:
        {
            const float lv = 0.55f + 0.45f * m[0];
            const float fl = 1.0f + 0.07f * std::sin (t * 13.1f) + 0.05f * std::sin (t * 7.3f + 1.0f) + 0.03f * std::sin (t * 29.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff8a2e).withAlpha (0.22f * lv * fl), c.x, c.y - 8.0f,
                                                     juce::Colour (0x00ff8a2e), c.x + 22.0f, c.y - 8.0f, true));
            g.fillEllipse (c.x - 22.0f, c.y - 30.0f, 44.0f, 44.0f);
            const auto& im = asset (c.img);
            const float w = (float) im.getWidth() * 0.5f, h = (float) im.getHeight() * 0.5f * fl;
            const float sway = 0.05f * std::sin (t * 3.7f) + 0.03f * std::sin (t * 9.1f);
            g.setOpacity (juce::jlimit (0.0f, 1.0f, lv));
            g.drawImageTransformed (im, juce::AffineTransform::translation (-(float) im.getWidth() * 0.5f, -(float) im.getHeight())
                                            .scaled (0.5f, 0.5f * fl).rotated (sway).translated (c.x, c.y + 6.0f));
            g.setOpacity (1.0f);
            juce::ignoreUnused (w, h);
            break;
        }
        case art::dial:
        {
            // a rendered needle behind its glass: one frame per position, the light fixed
            const auto& im = asset (c.img);
            const int fw = c.n > 1 ? im.getWidth() : juce::jmax (1, c.frame), n = c.n > 1 ? c.n : juce::jmax (1, im.getHeight() / fw);
            const int fh = c.n > 1 ? im.getHeight() / n : fw;
            float pos = m[0] * (float) (n - 1);
            if (c.flicker) pos += (0.25f + 1.2f * m[0]) * (std::sin (t * 41.0f) * 0.6f + std::sin (t * 23.0f) * 0.4f);   // it trembles under load
            const int f = juce::jlimit (0, n - 1, juce::roundToInt (pos));
            const float sw = (float) fw * 0.5f, sh = (float) fh * 0.5f;     // any moving hero: one rendered frame per position
            g.drawImage (im, juce::roundToInt (c.x - sw * 0.5f), juce::roundToInt (c.y - sh * 0.5f), juce::roundToInt (sw), juce::roundToInt (sh), 0, f * fh, fw, fh);
            break;
        }
        case art::spin:
        {
            const auto& im = asset (c.img);
            const int n = juce::jmax (1, c.n), fh = im.getHeight() / n, fw = im.getWidth();
            const int f = juce::jlimit (0, n - 1, (int) spin[i]);
            const float w = (float) fw * 0.5f, h = (float) fh * 0.5f;
            g.drawImage (im, juce::roundToInt (c.x - w * 0.5f), juce::roundToInt (c.y - h * 0.5f), juce::roundToInt (w), juce::roundToInt (h), 0, f * fh, fw, fh);
            break;
        }
        case art::glow:
        {
            // the plate as rendered with this lamp or flame lit, faded in by the reading
            float b = m[0];
            if (c.flicker) b *= 0.86f + 0.08f * std::sin (t * 13.1f + c.x) + 0.04f * std::sin (t * 7.3f + c.y) + 0.02f * std::sin (t * 29.0f);
            if (b <= 0.01f) break;
            const auto& im = asset (c.img);
            const float w = (float) im.getWidth() * 0.5f, h = (float) im.getHeight() * 0.5f;
            g.setOpacity (juce::jlimit (0.0f, 1.0f, b));
            g.drawImage (im, { c.x - w * 0.5f, c.y - h * 0.5f, w, h });
            g.setOpacity (1.0f);
            break;
        }
        case art::overlay:
            g.setOpacity (juce::jlimit (0.0f, 1.0f, 0.2f + 0.8f * m[0]));   // Flagellant's soot: Guilt blackens the plate
            g.drawImage (asset (c.img), getLocalBounds().toFloat());
            g.setOpacity (1.0f);
            break;
        case art::eye:
            if (proc.getParam (paramIndex (c.param)) > 0.5f)
            {
                g.setOpacity (0.65f + 0.35f * std::sin (t * 2.2f));   // Heresy on: the eye wakes
                g.drawImage (asset (c.img), getLocalBounds().toFloat());
                g.setOpacity (1.0f);
            }
            break;
        default: break;
    }
}

void Card::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (plate, r);
    if (panel != nullptr)
        for (size_t i = 0; i < panel->ctls.size(); ++i) drawMeter (g, panel->ctls[i], i);
}

void Card::paintOverChildren (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    if (! isIn()) { g.setColour (juce::Colours::black.withAlpha (0.38f)); g.fillRect (r); }   // a card switched out dims
    if (shown != nullptr)
    {
        // the value, on a small dark plaque above the control
        const auto b = shown->getBounds().toFloat();
        g.setFont (serif (14.0f));
        const juce::String txt = shown->valueText();
        const float w = juce::jmax (48.0f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), txt) + 16.0f);
        auto pl = juce::Rectangle<float> (b.getCentreX() - w * 0.5f, b.getY() - 23.0f, w, 20.0f);
        pl = pl.withX (juce::jlimit (3.0f, r.getRight() - w - 3.0f, pl.getX())).withY (juce::jmax (3.0f, pl.getY()));
        g.setColour (juce::Colours::black.withAlpha (0.82f));
        g.fillRoundedRectangle (pl, 3.0f);
        g.setColour (c::gold.withAlpha (0.55f));
        g.drawRoundedRectangle (pl, 3.0f, 0.7f);
        g.setColour (juce::Colour (0xfff7d2aa));
        g.drawText (txt, pl, juce::Justification::centred, false);
    }
}

void Card::mouseUp (const juce::MouseEvent& e)
{
    if (onName && (e.mods.isPopupMenu() || nameArea.contains (e.getPosition()))) onName();
}
