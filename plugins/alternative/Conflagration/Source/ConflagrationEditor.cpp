#include "ConflagrationEditor.h"
#include "ConflagrationArt.h"
#include "ConflagrationDocs.h"
#include "ConflagrationLayout.h"
#include "ConflagrationStarters.h"
#include "SkPresetPanel.h"
#include <algorithm>
#include <thread>
#include <cmath>

using namespace cfl;
using sk::rite::pal;
using sk::gm::book;
using sk::gm::italic;
using sk::rite::kPi;

namespace
{
    constexpr float kPJackR = 4.2f, kCardW = lay::kCardW, kHead = lay::kHead, kJackR = 6.5f, kDialR = 15.0f;
    const juce::Colour kNegative (0xff7d8cff);                                    // a signal below zero: cool blue; above zero: warm

    const char* tagline (const std::string& t)
    {
        static const std::map<std::string, const char*> m =
        {
            { "input", "the track" }, { "out", "the world" }, { "return", "one sample late" }, { "filter", "closes the throat" }, { "drive", "heat" },
            { "tide", "slow movement" }, { "hound", "follows the sound" }, { "bones", "dice and chaos" }, { "relics", "your hands" },
            { "candle", "burns down" }, { "morse", "sends a word" }, { "beads", "a rosary rhythm" }, { "vigil", "ducks on a key" },
            { "offering", "a mix and a tithe" }, { "static", "noise and crackle" }, { "stair", "climbs forever" }, { "echo", "a tape, if you wish" },
            { "nave", "7.1 from any sound" }, { "gutter", "the tape stops" }, { "noise", "air over your sound" }, { "tone", "a note over it" }, { "seize", "holds the beat" }, { "reverb", "a dark room" }, { "pitch", "moves the pitch" }, { "siren", "a test tone" }, { "runes", "eight steps" }, { "sigil", "a drawn wave" }, { "ember", "two envelopes" }, { "bell", "divides the pulse" }, { "shroud", "a clean VCA" }, { "gathering", "the mix" }, { "altar", "EQ and squeeze" }, { "scythe", "cuts the peaks" }, { "scorch", "three fires" }, { "labyrinth", "echo into reverb" }, { "mimic", "repeats in zones" }, { "canticle", "echo that sings" }, { "crypt", "a hiding place" }, { "sunder", "splits the sound" }, { "atten", "turns it down" }, { "invert", "turns it over" }
        };
        auto it = m.find (t); return it == m.end() ? "" : it->second;
    }

    juce::String titleOf (const std::string& type)
    {
        auto m = makeModule (type);
        return m ? juce::String (m->title()) : juce::String (type);
    }

    juce::Colour sigCol (Sig t)
    {
        switch (t)
        {
            case Sig::Audio:   return juce::Colour (0xffff5a3c);   // flame
            case Sig::Control: return juce::Colour (0xffe8b84e);   // gold (warm above zero, blue below)
            case Sig::Gate:    return juce::Colour (0xffa98bff);   // arcane violet
            default:           return juce::Colour (0xffbfeaff);   // starlight
        }
    }

    juce::String signed2 (float v) { return (v >= 0.0f ? "+" : "-") + juce::String (std::abs (v), 2); }

    // the grimoire look with Conflagration's fire. The patch lies on a dark table in both looks; the cards on it take the paper in Light.
    void conflagrationPalette() { cfl::skin::setTheme(); sk::rite::grimoirePalette (juce::Colour (0xffb01f38), juce::Colour (0xffe8304a)); }
    const sk::rite::Palette& table() { return sk::rite::screenPal(); }
    juce::Colour well() { return juce::Colour (sk::gm::screenTheme().well); }
    // a signal's colour on a card: the pale ones a shade deeper on paper
    juce::Colour onCard (juce::Colour c) { return sk::gm::day() ? sk::gm::deeper (c) : c; }

    // the mark beside the title: a fuse with a spark
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const auto m = r.getCentre().translated (0.0f, 1.0f); const float s = r.getWidth() * 0.52f;
        juce::Path t; t.addTriangle (m.x, m.y - s * 0.82f, m.x + s * 0.9f, m.y + s * 0.66f, m.x - s * 0.9f, m.y + s * 0.66f);
        g.setColour (c); g.strokePath (t, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved));
    }

    // ---- the families: a tint, a grain and a word for every kind of module (sources, control, shapers, time and space, mix and output)
    enum class Fam { Source, Control, Shape, Time, Mix };
    Fam familyOf (const std::string& t)
    {
        static const std::map<std::string, Fam> m =
        {
            { "input", Fam::Source }, { "siren", Fam::Source }, { "static", Fam::Source }, { "stair", Fam::Source },
            { "tide", Fam::Control }, { "hound", Fam::Control }, { "bones", Fam::Control }, { "relics", Fam::Control }, { "ember", Fam::Control }, { "sigil", Fam::Control },
            { "candle", Fam::Control }, { "morse", Fam::Control }, { "beads", Fam::Control }, { "bell", Fam::Control }, { "runes", Fam::Control }, { "atten", Fam::Control }, { "invert", Fam::Control },
            { "filter", Fam::Shape }, { "drive", Fam::Shape }, { "vigil", Fam::Shape }, { "altar", Fam::Shape }, { "scythe", Fam::Shape }, { "scorch", Fam::Shape }, { "sunder", Fam::Shape }, { "shroud", Fam::Shape },
            { "echo", Fam::Time }, { "reverb", Fam::Time }, { "pitch", Fam::Time }, { "labyrinth", Fam::Time }, { "mimic", Fam::Time }, { "canticle", Fam::Time }, { "gutter", Fam::Time }, { "noise", Fam::Time }, { "tone", Fam::Time }, { "seize", Fam::Time }, { "crypt", Fam::Time },
            { "out", Fam::Mix }, { "nave", Fam::Mix }, { "offering", Fam::Mix }, { "return", Fam::Mix }, { "gathering", Fam::Mix }
        };
        auto it = m.find (t); return it == m.end() ? Fam::Shape : it->second;
    }
    juce::Colour famColour (Fam f)
    {
        switch (f)
        {
            case Fam::Source:  return juce::Colour (0xffe0a93b);   // brass
            case Fam::Control: return juce::Colour (0xff8f94ff);   // periwinkle
            case Fam::Shape:   return juce::Colour (0xffe8643a);   // ember
            case Fam::Time:    return juce::Colour (0xff52b8a6);   // verdigris
            default:           return juce::Colour (0xffd9cdb6);   // bone
        }
    }
    // what a dial says: the module's own units where it has them ("1.2k", "375ms"), else a percentage
    juce::String dialText (const cfl::Module* m, const ParamDef& pd, int k, float shown)
    {
        if (pd.names != nullptr && pd.nNames > 0) return juce::String (pd.names[stepOf (shown, pd.nNames)]);
        const auto vt = m != nullptr ? m->valueText (k, shown) : std::string();
        return vt.empty() ? juce::String (juce::roundToInt (shown * 100.0f)) + "%" : juce::String (vt);
    }

    const char* const kAbout =
        "Strike the match and the fire climbs by itself: it starts on the next bar line and lands on a bar line, as many bars later as you choose. Then your patch drops back, burns out to silence or stays lit.\n\n"
        "Fire: turn it up and a flame runs along the fuses toward the Out. Every card it reaches goes wild, and your dials stay as you set them. Automate Fire in your host to build up to a drop: back at 0, the patch is as it was. Right-click a card to keep the fire off it. Mix sets how much of the patch you hear against your own sound.\n\n"
        "Kindle: light it and drag a dial to where the fire should take it. The dial stays as you set it. Double-click for the usual place; right-click a dial for its curve, to swap rest and hot, or to keep the fire off it. Mix and Output can be sent somewhere too.\n\n"
        "Under the match, Drive picks what moves the fire: Sequencer (strike, from the next bar), Gate (hold a length), LFO, Follower or Macro (the dial alone). Timing sets when each card catches; Gutter stops the tape, Seize repeats the beat.\n\n"
        "Conflagration is a patch rack. Modules are cards; fuses join them. Burn a fuse by dragging from a jack to a jack. The sound goes along the fuses that glow; a module with no road to an Out does nothing and its fuses are dark.\n\n"
        "Four kinds of fuse: audio (flame red, a solid line, a round jack), control (gold when it is above zero and blue below, dashed, a diamond), gate (violet, dotted, a square) and clock (pale, dot and dash, a ringed jack). Audio can feed a control jack (it is followed), a gate can feed a control jack and a clock can feed a gate jack. A loop needs a Return in it.\n\n"
        "Control signals run both ways, below and above zero. A small bar by each control jack shows the signal now (up is above zero, down is below), and a badge on the fuse says the number. Every fuse has an amount from -1 to 1: scroll over a fuse to change it, or set it in the matrix. A negative amount turns the signal over.\n\n"
        "The window opens on the rack: the fire as one dial, then the effects in order. Set a dial in its middle and drag its outer ring to where the fire should take it. The + slot adds an effect, Noise and Tone lay a sound over your track, and a card moves by dragging its name; click the name to swap the effect. The die on a card or on the Fire tile rolls settings and keeps the cards; S solos; right-click a card to lock it or save its settings, and a dial to hand it to your host. The knobs on the star are Fire, Mix, Output and, at the sides, where the fire takes Mix and Output. Patch view shows the same patch with its cables.\n\nIn the patch view, Add a card opens the sidebar: drag a card into the patch. Under More: the matrix of every fuse and its amount, and Slots, which gives the dial you touched last to one of the 16 host Slots, which your host can automate (also from Puppeteer). The presets are the starter patches. Hover anything to read what it does.";
}

//==============================================================================
// the family's look for menus, message boxes and buttons
ConflagrationLnf::ConflagrationLnf() { refresh(); }

juce::Font ConflagrationLnf::getPopupMenuFont() { return book (15.0f); }

void ConflagrationLnf::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    const auto& P = pal();
    g.fillAll (P.panel);
    g.setGradientFill (juce::ColourGradient (P.glow.withAlpha (0.08f), (float) w * 0.5f, 0.0f, P.bg.withAlpha (0.0f), (float) w * 0.5f, (float) h, true));
    g.fillRect (0, 0, w, h);
    g.setColour (sk::gm::gold (0.8f)); g.drawRect (0, 0, w, h, 1); g.setColour (sk::gm::gold (0.25f)); g.drawRect (3, 3, w - 6, h - 6, 1);
    
}

void ConflagrationLnf::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                                          const juce::String& text, const juce::String& shortcutKeyText, const juce::Drawable*, const juce::Colour* textColour)
{
    const auto& P = pal();
    if (isSeparator)
    {
        g.setColour (P.line); g.fillRect (area.getX() + 10, area.getCentreY(), area.getWidth() - 20, 1);
        return;
    }
    auto r = area.reduced (3, 1);
    if (isHighlighted && isActive)
    {
        g.setColour (P.accent.withAlpha (0.20f)); g.fillRect (r);
        g.setColour (P.accent); g.fillRect (r.getX(), r.getY(), 2, r.getHeight());
    }
    const auto col = (textColour != nullptr ? *textColour : (isHighlighted && isActive ? P.ink : P.accent2.withAlpha (0.92f))).withMultipliedAlpha (isActive ? 1.0f : 0.4f);
    g.setColour (col);
    g.setFont (getPopupMenuFont());
    auto tr = r.reduced (12, 0);
    if (isTicked) { g.setColour (P.accent); juce::Path d; d.addTriangle ((float) r.getX() + 4.5f, (float) r.getCentreY(), (float) r.getX() + 8.0f, (float) r.getCentreY() - 3.5f, (float) r.getX() + 11.5f, (float) r.getCentreY()); d.addTriangle ((float) r.getX() + 4.5f, (float) r.getCentreY(), (float) r.getX() + 8.0f, (float) r.getCentreY() + 3.5f, (float) r.getX() + 11.5f, (float) r.getCentreY()); g.fillPath (d); g.setColour (col); }
    if (hasSubMenu) { juce::Path t; t.addTriangle ((float) r.getRight() - 12.0f, (float) r.getCentreY() - 4.0f, (float) r.getRight() - 12.0f, (float) r.getCentreY() + 4.0f, (float) r.getRight() - 7.0f, (float) r.getCentreY()); g.fillPath (t); tr.removeFromRight (12); }
    if (shortcutKeyText.isNotEmpty()) { g.setColour (P.dim); g.setFont (italic (13.0f)); g.drawText (shortcutKeyText, tr, juce::Justification::centredRight, true); g.setColour (col); g.setFont (getPopupMenuFont()); }
    g.drawText (text, tr, juce::Justification::centredLeft, true);
}

void ConflagrationLnf::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& sectionName)
{
    const auto& P = pal();
    g.setColour (P.accent); g.setFont (italic (14.0f));
    g.drawText (sectionName, area.reduced (12, 0), juce::Justification::centredLeft, true);
    g.setColour (P.line); g.fillRect (area.getX() + 10, area.getBottom() - 2, area.getWidth() - 20, 1);
}

void ConflagrationLnf::getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight, int& idealWidth, int& idealHeight)
{
    if (isSeparator) { idealWidth = 50; idealHeight = 9; return; }
    juce::ignoreUnused (standardMenuItemHeight);
    idealWidth = juce::roundToInt (getPopupMenuFont().getStringWidthFloat (text)) + 44;
    idealHeight = 27;
}

void ConflagrationLnf::drawAlertBox (juce::Graphics& g, juce::AlertWindow& alert, const juce::Rectangle<int>& textArea, juce::TextLayout& layout)
{
    const auto& P = pal();
    const auto b = alert.getLocalBounds().toFloat();
    g.fillAll (P.panel);
    g.setGradientFill (juce::ColourGradient (P.glow.withAlpha (0.09f), b.getCentreX(), 0.0f, P.bg.withAlpha (0.0f), b.getCentreX(), b.getHeight(), true));
    g.fillRect (b);
    g.setColour (sk::gm::gold (0.85f)); g.drawRect (b, 1.0f); g.setColour (sk::gm::gold (0.25f)); g.drawRect (b.reduced (4.0f), 1.0f);
    
    g.setColour (P.ink);
    layout.draw (g, textArea.toFloat());
}

juce::Font ConflagrationLnf::getAlertWindowTitleFont() { return book (22.0f); }
juce::Font ConflagrationLnf::getAlertWindowMessageFont() { return book (15.5f); }
juce::Font ConflagrationLnf::getAlertWindowFont() { return book (14.5f); }
juce::Font ConflagrationLnf::getTextButtonFont (juce::TextButton&, int) { return book (15.0f); }

void ConflagrationLnf::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool isHighlighted, bool isDown)
{
    const auto& P = pal();
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    juce::ignoreUnused (P); sk::gm::key (g, r.withTrimmedBottom (1.5f), false, isHighlighted, isDown);
}

void ConflagrationLnf::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool isHighlighted, bool)
{
    const auto& P = pal();
    g.setColour (isHighlighted ? P.ink : P.accent2); g.setFont (getTextButtonFont (b, b.getHeight()));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
}

void ConflagrationLnf::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&) { g.setColour (pal().bg); g.fillRect (0, 0, w, h); }

void ConflagrationLnf::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    g.setColour (e.hasKeyboardFocus (true) ? pal().accent : pal().line); g.drawRect (0, 0, w, h, 1);
}

//==============================================================================
PatchCanvas::PatchCanvas (cfl::Graph& g, ConflagrationLnf& look) : graph (g), lnf (look)
{
    setWantsKeyboardFocus (true);
    setTitle ("Conflagration patch");
    setDescription ("A canvas of modules joined by fuses. Add a card opens a sidebar, and the matrix under More lists and edits the fuses, for use without a mouse.");
    refreshInfo();
    startTimerHz (30);
}

PatchCanvas::~PatchCanvas() { stopTimer(); rollStop = true; levelStop = true; if (roller.joinable()) roller.join(); if (leveller.joinable()) leveller.join(); }

// every cord is a damped spring (about 1.6 swings a second, gone in two or three seconds); the bend goes to the audio thread
void PatchCanvas::stepRopes()
{
    const float dt = 1.0f / 120.0f;
    std::set<int> live;
    for (const auto& f : graph.allFuses()) live.insert (f.tm * 32 + f.tp);
    for (auto it = ropes.begin(); it != ropes.end();)
    {
        const int key = it->first, tm = key / 32, tp = key % 32;
        auto& r = it->second;
        if (live.count (key) == 0) { graph.setBend (tm, tp, 0.0f); if (heldRope == key) heldRope = -1; it = ropes.erase (it); continue; }
        for (int s = 0; s < 4; ++s)
        {
            if (r.held) { const float nx = r.x + (r.target - r.x) * 0.5f; r.v = (nx - r.x) / dt; r.x = nx; }
            else
            {
                r.v += (-101.0f * r.x - 2.4f * r.v) * dt;
                r.x += r.v * dt;
                r.x = juce::jlimit (-kMaxSway, kMaxSway, r.x);
            }
        }
        if (! r.held && std::abs (r.x) < 0.05f && std::abs (r.v) < 0.5f) { r.x = r.v = 0.0f; graph.setBend (tm, tp, 0.0f); it = ropes.erase (it); continue; }
        graph.setBend (tm, tp, r.x / kMaxSway);
        ++it;
    }
}

void PatchCanvas::timerCallback()
{
    stepRopes();
    stepLevel();
    graph.collect();
    refreshInfo();
    repaint();
}

void PatchCanvas::refreshInfo()
{
    const int v = graph.patchVersion();
    if (v == infoVersion && ! infos.empty()) return;
    infoVersion = v;
    infos.clear();
    for (int id : graph.ids())
        if (auto* m = graph.get (id)) infos[id] = { m->type(), m->title(), m->params() };
    z.erase (std::remove_if (z.begin(), z.end(), [this] (int id) { return infos.find (id) == infos.end(); }), z.end());
    for (auto& kv : infos) if (std::find (z.begin(), z.end(), kv.first) == z.end()) z.push_back (kv.first);
    if (selected >= 0 && infos.find (selected) == infos.end()) selected = -1;
    if (lastM >= 0 && infos.find (lastM) == infos.end()) lastM = lastK = -1;
}

juce::String PatchCanvas::statusText() const
{
    if (juce::Time::getMillisecondCounterHiRes() < toastUntil) return toast;
    if (kindle) return "Kindle: drag a dial to set where the fire takes it   .   double-click: the usual place   .   right-click: curve, swap, stays put";
    if (graph.moduleCount() == 0) return "An empty patch: choose Add a card and drag one in, or pick a preset for a starter patch";
    if (graph.fire() > 0.0f && graph.fireSteps() == 0) return "Nothing in this patch can burn: add a Filter and a Drive between your sound and the Out";
    for (int id : graph.ids()) if (graph.isLive (id) && std::strcmp (graph.get (id)->type(), "input") == 0 && graph.levelOut (id, 0) < 1.0e-4f)
        return "Waiting for your track: press play, or pick a preset under Plays by itself";
    return "Drag from a jack to a jack to burn a fuse   .   scroll over a fuse for its amount   .   hover for what things do";
}

//==============================================================================
// geometry
lay::Dims PatchCanvas::dimsOf (int id) const
{
    auto* in = info (id);
    return { (int) graph.insOf (id).size(), (int) graph.outsOf (id).size(), in != nullptr ? (int) in->params.size() : 0, graph.isCollapsed (id) };
}

float PatchCanvas::cardHeight (int id) const
{
    auto* in = info (id); if (in == nullptr) return 100.0f;
    return lay::cardH (in->type, dimsOf (id));
}

juce::Rectangle<float> PatchCanvas::cardRect (int id) const
{
    float x, y; graph.getPos (id, x, y);
    auto* in = info (id);
    return { x, y, in != nullptr ? lay::cardW (in->type) : kCardW, cardHeight (id) };
}

juce::Point<float> PatchCanvas::paramJackPos (int id, int k) const
{
    float x, y; graph.getPos (id, x, y); auto* in = info (id);
    const auto j = lay::dialJack ({ x, y }, in != nullptr ? in->type : std::string(), dimsOf (id), k);
    return { j.x, j.y };
}

juce::Point<float> PatchCanvas::jackPos (int id, int port, bool isOut) const
{
    if (! isOut && port >= kParamBase) return paramJackPos (id, port - kParamBase);
    float x, y; graph.getPos (id, x, y); auto* in = info (id);
    const auto j = lay::jack ({ x, y }, in != nullptr ? in->type : std::string(), port, isOut, dimsOf (id));
    return { j.x, j.y };
}

juce::Point<float> PatchCanvas::knobPos (int id, int k) const
{
    float x, y; graph.getPos (id, x, y); auto* in = info (id);
    const auto j = lay::knob ({ x, y }, in != nullptr ? in->type : std::string(), dimsOf (id), k);
    return { j.x, j.y };
}

// a fuse leaves an output to the right and enters an input from the left; one that has to turn back loops wide so it stays in sight
void PatchCanvas::bezier (juce::Point<float> a, juce::Point<float> b, juce::Point<float>& c1, juce::Point<float>& c2, float sway)
{
    const float dx = b.x - a.x;
    if (dx < 30.0f)
    {
        const float k = 90.0f + std::abs (dx) * 0.3f, sag = 60.0f + std::abs (dx) * 0.08f;
        c1 = { a.x + k, a.y + sag }; c2 = { b.x - k, b.y + sag };
    }
    else
    {
        const float k = dx * 0.42f, sag = dx < 140.0f ? dx * 0.16f : 22.0f + std::min (dx, 400.0f) * 0.1f;
        c1 = { a.x + k, a.y + sag }; c2 = { b.x - k, b.y + sag };
    }
    if (sway != 0.0f)                                                // both handles move, so the middle moves three quarters of that
    {
        const float dx2 = b.x - a.x, dy2 = b.y - a.y, len = std::max (1.0f, std::sqrt (dx2 * dx2 + dy2 * dy2));
        const juce::Point<float> n (-dy2 / len, dx2 / len);
        c1 += n * (sway / 0.75f); c2 += n * (sway / 0.75f);
    }
}

juce::Point<float> PatchCanvas::bezierAt (juce::Point<float> a, juce::Point<float> c1, juce::Point<float> c2, juce::Point<float> b, float t)
{
    const float u = 1.0f - t;
    return { u * u * u * a.x + 3 * u * u * t * c1.x + 3 * u * t * t * c2.x + t * t * t * b.x,
             u * u * u * a.y + 3 * u * u * t * c1.y + 3 * u * t * t * c2.y + t * t * t * b.y };
}

PatchCanvas::JackHit PatchCanvas::hitJack (juce::Point<float> w) const
{
    for (auto it = z.rbegin(); it != z.rend(); ++it)
    {
        const int id = *it;
        if (auto* in = info (id); in != nullptr && ! graph.isCollapsed (id))
            for (int k = 0; k < (int) in->params.size(); ++k) if (paramJackPos (id, k).getDistanceFrom (w) < kPJackR + 3.5f) return { id, kParamBase + k, false };
        for (int i = 0; i < (int) graph.insOf (id).size(); ++i)  if (jackPos (id, i, false).getDistanceFrom (w) < kJackR + 5.0f) return { id, i, false };
        for (int o = 0; o < (int) graph.outsOf (id).size(); ++o) if (jackPos (id, o, true).getDistanceFrom (w) < kJackR + 5.0f) return { id, o, true };
    }
    return {};
}

bool PatchCanvas::hitKnob (juce::Point<float> w, int& m, int& k) const
{
    for (auto it = z.rbegin(); it != z.rend(); ++it)
    {
        auto* in = info (*it); if (in == nullptr || graph.isCollapsed (*it)) continue;
        for (int i = 0; i < (int) in->params.size(); ++i)
            if (knobPos (*it, i).getDistanceFrom (w) < kDialR * lay::dialScale (in->type) + 4.0f) { m = *it; k = i; return true; }
    }
    return false;
}

int PatchCanvas::hitCard (juce::Point<float> w, bool& inHeader) const
{
    for (auto it = z.rbegin(); it != z.rend(); ++it)
    {
        const auto r = cardRect (*it);
        if (r.contains (w)) { auto* in = info (*it); inHeader = w.y < r.getY() + (in != nullptr ? lay::headH (in->type) : kHead); return *it; }
    }
    return -1;
}

int PatchCanvas::hitFuse (juce::Point<float> w) const
{
    int best = -1; float bd = 9.0f / view.s;
    const auto& fs = graph.allFuses();
    for (int i = 0; i < (int) fs.size(); ++i)
    {
        const auto& f = fs[(size_t) i];
        const auto a = jackPos (f.fm, f.fp, true), b = jackPos (f.tm, f.tp, false);
        juce::Point<float> c1, c2; bezier (a, b, c1, c2, swayOf (f.tm, f.tp));
        for (int s = 0; s <= 40; ++s)
        {
            const float d = bezierAt (a, c1, c2, b, (float) s / 40.0f).getDistanceFrom (w);
            if (d < bd) { bd = d; best = i; }
        }
    }
    return best;
}

//==============================================================================
// drawing
juce::Colour PatchCanvas::sigColour (Sig t) { return sigCol (t); }

void PatchCanvas::drawJack (juce::Graphics& g, juce::Point<float> c, Sig t, bool used, int state, bool hot, float sc) const
{
    const float R = kJackR * sc;
    const auto& P = pal();
    const auto col = onCard (sigColour (t));
    const float a = state == 2 ? 0.3f : 1.0f;
    if (used || state == 1 || hot) sk::rite::glow (g, c, R * (state == 1 ? 3.2f : 2.6f), state == 1 ? P.glow : col, state == 1 ? 0.8f : (hot ? 0.7f : 0.45f));
    juce::Path shape;
    switch (t)
    {
        case Sig::Control: shape.addRectangle (-R * 0.78f, -R * 0.78f, R * 1.56f, R * 1.56f); shape.applyTransform (juce::AffineTransform::rotation (kPi / 4.0f)); break;
        case Sig::Gate:    shape.addRectangle (-R * 0.85f, -R * 0.85f, R * 1.7f, R * 1.7f); break;
        default:           shape.addEllipse (-R, -R, R * 2.0f, R * 2.0f); break;
    }
    shape.applyTransform (juce::AffineTransform::translation (c.x, c.y));
    g.setColour (used ? col.withAlpha (a) : P.bg);
    g.fillPath (shape);
    g.setColour (col.withAlpha (a));
    g.strokePath (shape, juce::PathStrokeType (1.8f));
    if (t == Sig::Clock) { g.setColour (used ? P.bg : col.withAlpha (a)); g.fillEllipse (c.x - 2.2f, c.y - 2.2f, 4.4f, 4.4f); }
}

// a small bar by a control jack: up and warm above zero, down and blue below
void PatchCanvas::drawSignalBar (juce::Graphics& g, juce::Point<float> jack, bool isOut, float v) const
{
    const auto& P = pal();
    const float bx = jack.x + (isOut ? 11.0f : -15.0f), h = 7.0f;
    g.setColour (P.line); g.fillRect (bx, jack.y - h, 4.0f, h * 2.0f);
    g.setColour (P.dim.withAlpha (0.7f)); g.fillRect (bx - 1.0f, jack.y - 0.5f, 6.0f, 1.0f);
    const float m = juce::jlimit (-1.0f, 1.0f, v);
    if (std::abs (m) > 0.01f)
    {
        g.setColour (onCard (m >= 0.0f ? sigColour (Sig::Control) : kNegative));
        if (m >= 0.0f) g.fillRect (bx, jack.y - h * m, 4.0f, h * m); else g.fillRect (bx, jack.y, 4.0f, -h * m);
    }
}

// A fuse is a thread of light: a soft glow, a bright core, comets of light running along it and embers lifting off it.
// A control fuse is warm above zero and blue below it, brighter the bigger the signal.
void PatchCanvas::drawCord (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b, Sig t, float value, float energy, bool live, bool hot, double now, int seed, float sway) const
{
    const auto& P = table();
    juce::Point<float> c1, c2; bezier (a, b, c1, c2, sway);
    juce::Path path; path.startNewSubPath (a); path.cubicTo (c1, c2, b);
    auto col = sigColour (t);
    // the energy in the thread is what is really running through it: a quiet or silent signal is a faint thread with no light moving on it
    float strength = live ? 0.12f + 0.88f * energy : 1.0f;
    if (t == Sig::Control && live) col = value >= 0.0f ? col : kNegative;
    const float boost = hot ? 1.6f : 1.0f, on = (live ? 1.0f : 0.32f) * strength;

    g.setColour (col.withAlpha (0.07f * on * boost)); g.strokePath (path, juce::PathStrokeType (13.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col.withAlpha (0.14f * on * boost)); g.strokePath (path, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const auto core = col.interpolatedWith (P.accent2, live ? 0.4f : 0.0f).withAlpha (live ? 0.95f * (0.6f + 0.4f * strength) : 0.5f);
    g.setColour (core);
    if (t == Sig::Audio) g.strokePath (path, juce::PathStrokeType (2.3f * (hot ? 1.3f : 1.0f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    else
    {
        const float control[2] = { 7.0f, 4.5f }, gate[2] = { 1.0f, 5.5f }, clock[4] = { 9.0f, 4.0f, 1.5f, 4.0f };
        juce::Path dashed;
        juce::PathStrokeType stroke (2.1f * (hot ? 1.3f : 1.0f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        stroke.createDashedStroke (dashed, path, t == Sig::Control ? control : t == Sig::Gate ? gate : clock, t == Sig::Clock ? 4 : 2);
        g.fillPath (dashed);
    }
    if (! live || energy < 0.03f) return;

    const float len = a.getDistanceFrom (b) + 80.0f;
    const int comets = len > 260.0f ? 4 : 3;
    for (int i = 0; i < comets; ++i)
    {
        const float speed = (0.12f + 0.12f * energy) + 0.03f * (float) (seed % 3);
        const float head = (float) std::fmod (now * speed + (double) i / (double) comets + 0.17 * (double) seed, 1.0);
        for (int k = 0; k < 9; ++k)
        {
            const float tt = head - 0.012f * (float) k;
            if (tt < 0.0f) break;
            const auto p = bezierAt (a, c1, c2, b, tt);
            const float f = 1.0f - (float) k / 9.0f;
            g.setColour (P.accent2.interpolatedWith (col, 1.0f - f).withAlpha (0.85f * f * f * strength));
            const float r = 1.0f + 2.6f * f;
            g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
        }
        sk::rite::glow (g, bezierAt (a, c1, c2, b, head), 9.0f, col, 0.55f * strength);
    }
    for (int k = 0; k < 6; ++k)
    {
        const float life = (float) std::fmod (now * 0.42 + 0.19 * (double) k + 0.31 * (double) seed, 1.0);
        const float u = (float) std::fmod (0.137 * (double) (k + 1) * (double) (seed + 3) + 0.21 * (double) k, 1.0);
        auto p = bezierAt (a, c1, c2, b, u);
        p.y -= life * 24.0f; p.x += std::sin (life * 7.0f + (float) k * 2.1f) * 4.0f;
        const float fade = std::sin (life * kPi);
        g.setColour ((k & 1 ? P.accent2 : col).withAlpha (0.8f * fade * strength));
        const float r = 0.8f + 1.3f * fade;
        g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
    }
}

// a dial, as the Rite dials are drawn (docs/design-system): ticks, a track, a lit arc with a glowing tip, the value inside, the name under
void PatchCanvas::drawDial (juce::Graphics& g, juce::Point<float> c, float norm, const juce::String& value, const juce::String& label, bool hot, bool lit, bool choice, float tick, float curNorm, bool patched) const
{
    const auto& P = pal();
    const float R = kDialR, from = -kPi * 0.75f, to = kPi * 0.75f;
    const auto face = juce::Rectangle<float> (R * 2.0f - 3.0f, R * 2.0f - 3.0f).withCentre (c);
    g.setColour (juce::Colour (sk::gm::theme().panel).withAlpha (0.85f)); g.fillEllipse (face);
    if (lit || hot) sk::rite::glow (g, c, R * 1.7f, P.glow, 0.28f);
    auto arc = [&] (float r, float a0, float a1, juce::Colour col, float w)
    {
        juce::Path p; p.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a1, true);
        g.setColour (col); g.strokePath (p, juce::PathStrokeType (w));
    };
    arc (R, from, to, P.line.withAlpha (0.75f), 1.6f);
    const float va = from + (to - from) * norm;
    if (norm > 0.003f) arc (R, from, va, dialTint, 2.6f);
    {   // the outer ring: where the dial really is now (what the sound hears), when a patched signal, a Slot or the fire has moved it
        const float now = juce::jlimit (0.0f, 1.0f, curNorm), ca = from + (to - from) * now;
        if (patched || std::abs (now - norm) > 0.004f)
        {
            const auto live = onCard (sigCol (Sig::Control));
            arc (R + 4.0f, std::min (va, ca), std::max (va, ca), live, 2.0f);
            sk::gm::diamond (g, sk::rite::onCircle (c, R + 4.0f, ca), 3.6f, live);
        }
    }
    sk::gm::diamond (g, sk::rite::onCircle (c, R, va), 3.6f, P.ink);
    const float kk = sk::motion::on() ? sk::motion::intensity() : 0.0f, hop = -3.0f * kk * tick;     // the value hops when it changes (SkAnim ValueTick)
    if (choice && tick > 0.0f && kk > 0.0f)                                           // a choice pulses a ring instead of sliding
    {
        const float rr = R + 2.0f + (1.0f - tick) * 9.0f;
        g.setColour (P.glow.withAlpha (0.55f * tick)); g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.4f);
    }
    g.setColour (P.ink); g.setFont (book (value.length() > 3 ? 11.0f : 12.5f));
    g.drawFittedText (value, juce::Rectangle<float> (c.x - 12.5f, c.y - 9.0f + hop, 25.0f, 17.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
    drawDialName (g, c, label, hot);
}

void PatchCanvas::drawDialName (juce::Graphics& g, juce::Point<float> c, const juce::String& label, bool hot) const
{
    g.setColour (hot ? pal().accent : pal().ink.withAlpha (0.92f)); g.setFont (book (14.0f));
    g.drawFittedText (label, juce::Rectangle<float> (c.x - 23.0f, c.y + kDialR + 3.0f, 46.0f, 17.0f).toNearestInt(), juce::Justification::centred, 1, 0.72f);
}


// the tiny scope in a card's head: what the module's first output is doing now (the Out shows what it sends). Audio is a wave, a control signal a
// line about its zero (warm above, cool below), a gate or a clock a stepped pulse.
void PatchCanvas::drawScope (juce::Graphics& g, int id, juce::Rectangle<float> b)
{
    const auto& P = table();
    const auto& outs = graph.outsOf (id);
    const bool isOutModule = outs.empty();
    const Sig t = isOutModule ? Sig::Audio : outs[0].type;
    const bool live = graph.isLive (id);
    g.setColour (well()); g.fillRoundedRectangle (b, 3.0f);
    g.setColour (sk::gm::gold (0.3f)); g.drawRoundedRectangle (b, 3.0f, 0.9f);
    const bool pulse = (t == Sig::Gate || t == Sig::Clock);
    const float mid = b.getCentreY(), half = b.getHeight() * 0.5f - 3.0f;
    const auto inner = b.reduced (3.0f, 3.0f);
    g.setColour (P.line.withAlpha (0.8f));
    if (pulse) g.drawHorizontalLine ((int) (b.getBottom() - 4.0f), inner.getX(), inner.getRight());
    else g.drawHorizontalLine ((int) mid, inner.getX(), inner.getRight());
    if (! live) return;

    const int n = std::max (8, (int) inner.getWidth());
    const bool fast = (t == Sig::Audio);
    auto& buf = scopeBuf;
    const int total = fast ? 1024 : 128;
    graph.scopeCopy (id, fast, buf.data(), total);
    int start = 0, span = fast ? 220 : 96;
    float gain = 1.0f;
    if (fast)
    {
        // a steady picture: begin at a rising zero crossing (judged on a few samples either side, so noise does not move it), and show about two cycles
        std::vector<int> cross;
        for (int i = 4; i < total - 4 && cross.size() < 3; ++i)
        {
            const float before = 0.25f * (buf[(size_t) i - 4] + buf[(size_t) i - 3] + buf[(size_t) i - 2] + buf[(size_t) i - 1]), after = 0.25f * (buf[(size_t) i] + buf[(size_t) i + 1] + buf[(size_t) i + 2] + buf[(size_t) i + 3]);
            if (before < -0.002f && after >= 0.0f && buf[(size_t) i - 1] < 0.0f && buf[(size_t) i] >= 0.0f) cross.push_back (i);
        }
        if (cross.size() >= 2) { span = juce::jlimit (48, 640, (int) std::lround (2.2 * (cross[1] - cross[0]))); start = cross[0]; }
        else if (! cross.empty()) { start = cross[0]; span = 240; }
        else start = 0;
        start = std::min (start, total - span - 1);
        float pk = 0.0f; for (int i = 0; i < span; ++i) pk = std::max (pk, std::abs (buf[(size_t) (start + i)]));
        float& sg = scopeGain[id];                                                    // the size follows the sound slowly, so the wave does not breathe
        const float target = pk > 0.0005f ? std::min (6.0f, 0.9f / pk) : 1.0f;
        if (sg <= 0.0f) sg = target; else sg += (target - sg) * (target < sg ? 0.5f : 0.04f);
        gain = sg;
    }
    else start = total - span;
    juce::Path p;
    for (int i = 0; i < n; ++i)
    {
        const float pos = (float) i / (float) std::max (1, n - 1) * (float) (span - 1);
        const int i0 = (int) pos; const float fr = pos - (float) i0;
        const float v0 = buf[(size_t) (start + i0)], v1 = buf[(size_t) std::min (start + i0 + 1, total - 1)], v = v0 + (v1 - v0) * fr;
        const float x = inner.getX() + (float) i;
        const float y = pulse ? b.getBottom() - 4.0f - juce::jlimit (0.0f, 1.0f, v) * (b.getHeight() - 9.0f)
                              : mid - juce::jlimit (-1.0f, 1.0f, v * gain) * half;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (inner.toNearestInt());
    auto stroke = [&] (juce::Colour c)
    {
        g.setColour (c.withAlpha (0.35f)); g.strokePath (p, juce::PathStrokeType (3.0f));
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (1.2f));
    };
    if (t == Sig::Control)
    {
        { juce::Graphics::ScopedSaveState s2 (g); g.reduceClipRegion (juce::Rectangle<int> ((int) b.getX(), (int) b.getY(), (int) b.getWidth(), (int) mid - (int) b.getY())); stroke (sigCol (Sig::Control)); }
        { juce::Graphics::ScopedSaveState s2 (g); g.reduceClipRegion (juce::Rectangle<int> ((int) b.getX(), (int) mid, (int) b.getWidth(), (int) b.getBottom() - (int) mid)); stroke (kNegative); }
    }
    else stroke (sigCol (t));
}

// a two-way dial is a switch: a small pill with a bead that sits to one side
void PatchCanvas::drawToggle (juce::Graphics& g, juce::Point<float> c, bool on, const juce::String& word, const juce::String& label, bool hot, float tick) const
{
    const auto& P = pal();
    const juce::Rectangle<float> key (c.x - 19.0f, c.y - 10.0f, 38.0f, 20.0f);
    if (hot || tick > 0.0f) sk::rite::glow (g, c, 24.0f, P.glow, (hot ? 0.16f : 0.0f) + 0.3f * tick);
    sk::gm::key (g, key, on, hot);
    g.setColour (sk::gm::keyInk (on)); g.setFont (book (13.0f));
    g.drawFittedText (word, key.reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.65f);
    drawDialName (g, c, label, hot);
}

// the two tiny cards: a small title, a jack each side, one dial
void PatchCanvas::drawCompact (juce::Graphics& g, int id)
{
    auto* in = info (id); auto* m = graph.get (id);
    const auto& P = pal(); const auto r = cardRect (id);
    const auto tint = onCard (famColour (familyOf (in->type))); dialTint = tint;
    drawPlate (g, id, r, 7.0f);
    sk::gm::diamond (g, { r.getX() + 14.0f, r.getY() + 13.0f }, 4.2f, graph.isLive (id) ? tint : P.line);
    g.setColour (P.ink); g.setFont (book (15.5f));
    g.drawText (juce::String (in->title), (int) r.getX() + 24, (int) r.getY() + 3, (int) r.getWidth() - 44, 19, juce::Justification::centredLeft, true);
    if (isLocked (id)) drawLock (g, { r.getRight() - 10.0f, r.getY() + 25.0f });
    for (int k = 0; k < (int) in->params.size(); ++k)
    {
        const auto& pd = in->params[(size_t) k]; const float v = m->base (k), cur = m->param (k);
        const bool choice = pd.names != nullptr && pd.nNames > 0;
        bool patched = false; for (const auto& f : graph.allFuses()) if (f.tm == id && f.tp == kParamBase + k) { patched = true; break; }
        const float shown = patched ? cur : v;
        const juce::String txt = dialText (m, pd, k, shown);
        const auto c = knobPos (id, k);
        juce::Graphics::ScopedSaveState keep (g);
        g.addTransform (juce::AffineTransform::scale (lay::kCompDial, lay::kCompDial, c.x, c.y));
        if (choice && pd.nNames == 2) drawToggle (g, c, v > 0.5f, txt, "", id == lastM && k == lastK, 0.0f);
        else if (kindle) drawDial (g, c, v, drag == Drag::kindle && dragM == id && dragK == k ? dialText (m, pd, k, m->hotShown (k) < 0.0f ? v : m->hotShown (k)) : txt, "", false, false, choice, 0.0f, v, false);
        else drawDial (g, c, v, txt, "", drag == Drag::knob && dragM == id && dragK == k, id == lastM && k == lastK, choice, 0.0f, cur, patched);
        if (kindle) drawKindle (g, id, k, c);
    }
}

// a small padlock: the card stays when you Roll
void PatchCanvas::drawLock (juce::Graphics& g, juce::Point<float> at) const
{
    const auto& P = pal();
    g.setColour (P.accent2);
    g.fillRoundedRectangle (at.x - 4.0f, at.y, 8.0f, 6.5f, 1.2f);
    juce::Path sh; sh.addArc (at.x - 2.6f, at.y - 4.6f, 5.2f, 6.0f, -1.5708f * 2.0f, 0.0f, true);
    g.strokePath (sh, juce::PathStrokeType (1.3f));
    g.setColour (P.bg); g.fillEllipse (at.x - 0.8f, at.y + 1.8f, 1.6f, 1.6f);
}

// a card's plate: cut corners and a gold line; the chosen card has a bright one, a burning card glows from its head down
void PatchCanvas::drawPlate (juce::Graphics& g, int id, juce::Rectangle<float> r, float c) const
{
    const float heat = graph.isOff (id) ? 0.0f : graph.heatOf (id);
    const juce::Colour ember (0xffff6a24);
    sk::gm::panel (g, r, c, pal().panel, id == selected ? 1.0f : 0.6f, 0.18f, id == selected ? pal().ink.withAlpha (0.7f) : juce::Colour());
    if (heat <= 0.01f) return;
    const float beat = 0.88f + 0.12f * (float) std::sin (juce::Time::getMillisecondCounterHiRes() * 0.011 + id);
    g.setGradientFill (juce::ColourGradient (ember.withAlpha (0.42f * heat * beat), r.getX(), r.getY(), ember.withAlpha (0.10f * heat), r.getX(), r.getBottom(), false));
    g.fillPath (sk::gm::cut (r, c));
    g.setColour (ember.withAlpha (0.25f * heat * beat)); g.strokePath (sk::gm::cut (r.expanded (1.5f), c), juce::PathStrokeType (3.5f));
    g.setColour (juce::Colour (0xffffb066).withAlpha (0.4f + 0.6f * heat)); g.strokePath (sk::gm::cut (r.reduced (0.5f), c), juce::PathStrokeType (1.4f));
}

void PatchCanvas::drawCard (juce::Graphics& g, int id)
{
    auto* in = info (id); auto* m = graph.get (id);
    if (in == nullptr || m == nullptr) return;
    if (lay::compact (in->type)) { drawCompact (g, id); return; }
    const auto& P = pal();
    const auto r = cardRect (id);
    const auto raw = famColour (familyOf (in->type)), tint = onCard (raw); dialTint = tint;
    const bool off = graph.isOff (id), coll = graph.isCollapsed (id);
    const float heat = off ? 0.0f : graph.heatOf (id);
    if (heat > 0.01f)                                                                 // the fire has reached this card: flames stand on its head
    {
        sk::rite::glow (g, { r.getCentreX(), r.getY() + 4.0f }, r.getWidth() * 0.6f, juce::Colour (0xffff6a24), 0.26f * heat);
        cfl::FlameSheet::get().draw (g, { r.getX() + 2.0f, r.getY() + 7.0f - 74.0f * (0.45f + 0.55f * heat), r.getWidth() - 4.0f, 74.0f * (0.45f + 0.55f * heat) }, id, 0.35f + 0.65f * heat);
    }
    drawPlate (g, id, r, 10.0f);
    sk::gm::diamond (g, { r.getX() + 17.0f, r.getY() + 17.0f }, 5.2f, graph.isLive (id) ? tint : P.line);
    g.setColour (P.ink); g.setFont (book (20.0f));
    g.drawFittedText (juce::String (in->title), (int) r.getX() + 29, (int) r.getY() + 5, (int) r.getWidth() - 98, 23, juce::Justification::centredLeft, 1, 0.7f);
    g.setColour (heat > 0.01f ? (sk::gm::day() ? P.accent : juce::Colour (0xffffc27a)) : P.dim); g.setFont (italic (13.0f));
    g.drawFittedText (heat > 0.01f ? "burning" : tagline (in->type), (int) r.getX() + 29, (int) r.getY() + 25, (int) r.getWidth() - 44, 15, juce::Justification::centredLeft, 1, 0.75f);
    if (isLocked (id)) drawLock (g, { r.getRight() - 18.0f, r.getY() + 31.0f });

    if (! coll) drawScreen (g, id, { r.getX() + 10.0f, r.getY() + kHead, r.getWidth() - 20.0f, lay::kScreen - 6.0f }, raw);

    const auto& ins = graph.insOf (id); const auto& outs = graph.outsOf (id);
    {                                                                                 // the strip of jacks: INPUTS on the left, OUTPUTS on the right
        const int rows = lay::stripRows (dimsOf (id));
        if (rows > 0)
        {
            const float top = r.getBottom() - lay::kPad - (float) rows * lay::kStripRow;
            g.setColour (sk::gm::gold (0.28f)); g.drawLine (r.getX() + 10.0f, top + 1.0f, r.getRight() - 10.0f, top + 1.0f, 0.9f);
            g.setFont (book (13.0f)); g.setColour (P.ink.withAlpha (0.85f));
            auto word = [&] (juce::Point<float> c, const juce::String& n)            // (a control jack is a diamond: its name needs no "CV")
            {
                const auto w = n.endsWith (" CV") ? n.dropLastCharacters (3) : n;
                g.drawFittedText (w, juce::Rectangle<float> (c.x - 17.0f, c.y - 22.0f, 34.0f, 15.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
            };
            for (int i = 0; i < (int) ins.size(); ++i) word (jackPos (id, i, false), ins[(size_t) i].name);
            for (int o = 0; o < (int) outs.size(); ++o) word (jackPos (id, o, true), outs[(size_t) o].name);
        }
    }
    if (! coll)
    {
        for (int k = 0; k < (int) in->params.size(); ++k)
        {
            const auto& pd = in->params[(size_t) k];
            const float v = m->base (k);
            const bool choice = pd.names != nullptr && pd.nNames > 0;
            bool patched = false;
            for (const auto& f : graph.allFuses()) if (f.tm == id && f.tp == kParamBase + k) { patched = true; break; }
            const float cur = m->param (k);                                                  // where the dial is now: set value plus what is patched in, after the glide
            const float shown = patched ? cur : v;                                           // the number says what the sound hears
            const juce::String txt = dialText (m, pd, k, shown);
            auto& tk = ticks[id * 16 + k];
            const double nowMs = juce::Time::getMillisecondCounterHiRes() * 0.001;
            if (txt != tk.text) { if (tk.text.isNotEmpty()) tk.at = nowMs; tk.text = txt; }
            const float tick = (float) juce::jlimit (0.0, 1.0, 1.0 - (nowMs - tk.at) / (choice ? 0.55 : 0.2));
            if (choice && pd.nNames == 2) drawToggle (g, knobPos (id, k), v > 0.5f, txt, pd.name, id == lastM && k == lastK, tick);
            else if (kindle)                                                          // (the outer ring shows the way to hot, not where the dial is now)
            {
                const bool held = drag == Drag::kindle && dragM == id && dragK == k;
                drawDial (g, knobPos (id, k), v, held && m->hotShown (k) >= 0.0f ? dialText (m, pd, k, m->hotShown (k)) : txt, pd.name, held, false, choice, 0.0f, v, false);
            }
            else drawDial (g, knobPos (id, k), v, txt, pd.name, drag == Drag::knob && dragM == id && dragK == k, id == lastM && k == lastK, choice, tick, cur, patched);
            if (kindle) drawKindle (g, id, k, knobPos (id, k));
        }
        if (in->type == "morse")
        {
            g.setColour (P.ink); g.setFont (italic (14.0f));
            const auto wr = widgetRect (id);
            g.drawText ("\"" + juce::String (m->getText()) + "\"", (int) r.getX() + 12, (int) wr.getY(), (int) r.getWidth() - 24, 16, juce::Justification::centredLeft, true);
        }
        drawWidget (g, id);
    }
    if (off) { g.setColour (P.panel.withAlpha (0.55f)); g.fillPath (sk::gm::cut (r.reduced (1.0f), 9.0f)); }
    drawButtons (g, id, r);
}

// the four small buttons in a card's head: help, collapse, power and remove
juce::Rectangle<float> PatchCanvas::buttonRect (juce::Rectangle<float> r, int i)
{
    return { r.getRight() - 68.0f + (float) i * 15.0f, r.getY() + 10.0f, 13.0f, 13.0f };
}

int PatchCanvas::hitButton (juce::Point<float> w, int& id) const
{
    for (auto it = z.rbegin(); it != z.rend(); ++it)
    {
        auto* in = info (*it); if (in == nullptr || lay::compact (in->type)) continue;
        const auto r = cardRect (*it);
        if (! r.contains (w)) continue;
        for (int i = 0; i < 4; ++i) if (buttonRect (r, i).expanded (2.0f).contains (w)) { id = *it; return i; }
        return -1;
    }
    return -1;
}

void PatchCanvas::drawButtons (juce::Graphics& g, int id, juce::Rectangle<float> r)
{
    const auto& P = pal();
    const bool off = graph.isOff (id), coll = graph.isCollapsed (id), live = graph.isLive (id);
    for (int i = 0; i < 4; ++i)
    {
        const auto b = buttonRect (r, i);
        const bool hot = hoverBtn.id == id && hoverBtn.i == i;
        const bool lit = i == 2 && ! off && live;
        if (hot) { g.setColour (P.accent.withAlpha (0.22f)); g.fillEllipse (b.expanded (1.5f)); }
        g.setColour (hot ? P.ink : lit ? P.accent : P.dim.withAlpha (i == 2 ? 0.7f : 1.0f));
        const auto c = b.getCentre();
        if (i == 0) { g.setFont (book (15.0f)); g.drawText ("?", b.expanded (2.0f), juce::Justification::centred, false); }
        else if (i == 1) { g.drawLine (c.x - 3.0f, c.y, c.x + 3.0f, c.y, 1.3f); if (coll) g.drawLine (c.x, c.y - 3.0f, c.x, c.y + 3.0f, 1.3f); }
        else if (i == 2)
        {
            juce::Path p; p.addCentredArc (c.x, c.y + 0.5f, 3.2f, 3.2f, 0.0f, 0.6f, juce::MathConstants<float>::twoPi - 0.6f, true);
            g.strokePath (p, juce::PathStrokeType (1.2f)); g.drawLine (c.x, c.y - 4.0f, c.x, c.y - 0.5f, 1.2f);
        }
        else { g.drawLine (c.x - 2.8f, c.y - 2.8f, c.x + 2.8f, c.y + 2.8f, 1.2f); g.drawLine (c.x + 2.8f, c.y - 2.8f, c.x - 2.8f, c.y + 2.8f, 1.2f); }
    }
}

// the screen under a card's head: what the module is doing now. A Filter draws its response curve, a Drive its transfer curve; the rest the scope.
void PatchCanvas::drawScreen (juce::Graphics& g, int id, juce::Rectangle<float> b, juce::Colour tint)
{
    const auto& P = table();
    auto* in = info (id); auto* m = graph.get (id);
    bool curve = false;
    if (in != nullptr && m != nullptr && in->type == "filter" && stepOf (m->param (2), 4) < 2) curve = true;
    if (in != nullptr && m != nullptr && in->type == "drive") curve = true;
    if (! curve) { drawScope (g, id, b); return; }

    g.setColour (well()); g.fillRoundedRectangle (b, 3.0f);
    g.setColour (sk::gm::gold (0.3f)); g.drawRoundedRectangle (b, 3.0f, 0.9f);
    const auto inner = b.reduced (3.0f, 3.0f);
    juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (inner.toNearestInt());
    juce::Path p, fill;
    if (in->type == "filter")
    {
        const double fc = FilterModule::cutoffHz (m->param (0), 0.0), res = m->param (1);
        const int ty = stepOf (m->param (2), 4), md = stepOf (m->param (3), 4);
        const double q = ty == 0 ? 0.7 + res * 7.3 : 0.6 + res * 5.0;
        for (float db : { -24.0f, -12.0f, 0.0f, 12.0f }) { g.setColour (P.line.withAlpha (db == 0.0f ? 0.8f : 0.35f)); g.drawHorizontalLine ((int) (inner.getBottom() - (db + 36.0f) / 56.0f * inner.getHeight()), inner.getX(), inner.getRight()); }
        const int n = std::max (16, (int) inner.getWidth());
        for (int i = 0; i < n; ++i)
        {
            const double f = 20.0 * std::pow (1000.0, (double) i / (double) (n - 1)), x = f / fc, x2 = x * x;
            const double den = std::sqrt ((1.0 - x2) * (1.0 - x2) + (x / q) * (x / q));
            double mag = md == 0 ? 1.0 / den : md == 1 ? x2 / den : md == 2 ? (x / q) / den : std::abs (1.0 - x2) / den;
            if (ty == 1) mag = mag * mag;                                                   // the ladder is a 24 dB filter
            const float db = juce::jlimit (-36.0f, 20.0f, (float) (20.0 * std::log10 (std::max (mag, 1.0e-4))));
            const float px = inner.getX() + (float) i, py = inner.getBottom() - (db + 36.0f) / 56.0f * inner.getHeight();
            if (i == 0) { p.startNewSubPath (px, py); fill.startNewSubPath (px, inner.getBottom()); fill.lineTo (px, py); } else { p.lineTo (px, py); fill.lineTo (px, py); }
        }
        fill.lineTo (inner.getRight(), inner.getBottom()); fill.closeSubPath();
        const float cx = inner.getX() + (float) (std::log10 (fc / 20.0) / 3.0) * inner.getWidth();
        g.setColour (tint.withAlpha (0.14f)); g.fillPath (fill);
        g.setColour (P.accent2.withAlpha (0.35f)); g.drawVerticalLine ((int) cx, inner.getY(), inner.getBottom());
    }
    else
    {
        const double amt = std::clamp ((double) m->param (0), 0.0, 1.0), gn = 1.0 + amt * 30.0, comp = 0.5 / std::tanh (0.5 * gn);
        g.setColour (P.line.withAlpha (0.6f));
        g.drawHorizontalLine ((int) inner.getCentreY(), inner.getX(), inner.getRight()); g.drawVerticalLine ((int) inner.getCentreX(), inner.getY(), inner.getBottom());
        g.setColour (P.line.withAlpha (0.45f)); g.drawLine (inner.getX(), inner.getBottom(), inner.getRight(), inner.getY(), 1.0f);
        const int n = std::max (16, (int) inner.getWidth());
        for (int i = 0; i < n; ++i)
        {
            const double x = -1.0 + 2.0 * (double) i / (double) (n - 1), y = juce::jlimit (-1.0, 1.0, std::tanh (x * gn) * comp * 2.0);
            const float px = inner.getX() + (float) i, py = inner.getCentreY() - (float) y * inner.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
        }
    }
    g.setColour (tint.withAlpha (0.35f)); g.strokePath (p, juce::PathStrokeType (3.0f));
    g.setColour (tint); g.strokePath (p, juce::PathStrokeType (1.3f));
}

// what a module is, what its jacks are for and what every dial does
void PatchCanvas::showHelp (int id)
{
    auto* in = info (id); if (in == nullptr) return;
    juce::String text = juce::String (blurbOf (in->type)) + "\n";
    const auto& ins = graph.insOf (id); const auto& outs = graph.outsOf (id);
    if (! ins.empty()) { text << "\nInputs: "; for (size_t i = 0; i < ins.size(); ++i) text << (i ? ", " : "") << ins[i].name << " (" << sigName (ins[i].type) << ")"; }
    if (! outs.empty()) { text << "\nOutputs: "; for (size_t i = 0; i < outs.size(); ++i) text << (i ? ", " : "") << outs[i].name << " (" << sigName (outs[i].type) << ")"; }
    text << "\n";
    for (int k = 0; k < (int) in->params.size(); ++k) text << "\n" << juce::String (in->params[(size_t) k].name) << ": " << juce::String (paramHelp (in->type, k));
    auto* w = new juce::AlertWindow (juce::String (in->title), text, juce::MessageBoxIconType::NoIcon);
    w->setLookAndFeel (&lnf);
    w->addButton ("Close", 1, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, nullptr, true);
}

// a dragged card snaps to the edges and middles of the others (and shows the line), else to an 8-unit grid; Alt moves it freely
void PatchCanvas::snapCard (int id, float& x, float& y, bool free)
{
    guides.clear();
    if (free) return;
    const auto me = cardRect (id).withPosition (x, y);
    const float th = 6.0f / std::max (0.2f, view.s);
    float bdx = th + 1.0f, bdy = th + 1.0f; juce::Line<float> gx, gy; bool hx = false, hy = false;
    for (int o : z)
    {
        if (o == id) continue;
        const auto r = cardRect (o);
        const float mx[5] = { me.getX(), me.getX(), me.getRight(), me.getRight(), me.getCentreX() }, tx[5] = { r.getX(), r.getRight(), r.getX(), r.getRight(), r.getCentreX() };
        const float my[5] = { me.getY(), me.getY(), me.getBottom(), me.getBottom(), me.getCentreY() }, ty[5] = { r.getY(), r.getBottom(), r.getY(), r.getBottom(), r.getCentreY() };
        for (int q = 0; q < 5; ++q)
        {
            const float dx = tx[q] - mx[q], dy = ty[q] - my[q];
            if (std::abs (dx) < std::abs (bdx) && std::abs (dx) <= th) { bdx = dx; hx = true; gx = { tx[q], std::min (me.getY(), r.getY()) - 8.0f, tx[q], std::max (me.getBottom(), r.getBottom()) + 8.0f }; }
            if (std::abs (dy) < std::abs (bdy) && std::abs (dy) <= th) { bdy = dy; hy = true; gy = { std::min (me.getX(), r.getX()) - 8.0f, ty[q], std::max (me.getRight(), r.getRight()) + 8.0f, ty[q] }; }
        }
    }
    if (hx) { x += bdx; guides.push_back (gx); } else x = std::round (x / 8.0f) * 8.0f;
    if (hy) { y += bdy; guides.push_back (gy); } else y = std::round (y / 8.0f) * 8.0f;
}

void PatchCanvas::tidy()
{
    if (graph.moduleCount() == 0) return;
    graph.mark();
    cfl::autolay::place (graph, 3, 6000);
    fit();
    say ("Tidied: no card over another, no cord across a card. Ctrl+Z takes it back.");
}

//==============================================================================
// Runes' grid and Sigil's curve, drawn on the card
juce::Rectangle<float> PatchCanvas::widgetRect (int id) const
{
    const auto r = cardRect (id); auto* in = info (id); const float h = in != nullptr ? widgetHeight (in->type) : 0.0f;
    const float strip = (float) lay::stripRows (dimsOf (id)) * lay::kStripRow + lay::kPad;
    return { r.getX() + 10.0f, r.getBottom() - strip - h + 2.0f, r.getWidth() - 20.0f, h - 6.0f };
}

bool PatchCanvas::hitWidget (juce::Point<float> w, int& id) const
{
    for (auto it = z.rbegin(); it != z.rend(); ++it)
    {
        auto* in = info (*it); if (in == nullptr || graph.isCollapsed (*it) || (in->type != "runes" && in->type != "sigil")) continue;
        if (widgetRect (*it).contains (w)) { id = *it; return true; }
    }
    return false;
}

void PatchCanvas::drawWidget (juce::Graphics& g, int id)
{
    auto* in = info (id); if (in == nullptr) return;
    const auto& P = pal(); const auto b = widgetRect (id);
    if (in->type == "out")                                                           // two meters: what leaves the plugin, left and right
    {
        auto* om = dynamic_cast<OutModule*> (graph.get (id)); if (om == nullptr) return;
        const float lv[2] = { om->meterL(), om->meterR() };
        g.setFont (book (9.5f));
        for (int c = 0; c < 2; ++c)
        {
            const float v = juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (std::max (lv[c], 1.0e-4f)) + 54.0f) / 54.0f);
            float& sm = cordLevel[100000 + id * 8 + c]; sm += (v - sm) * 0.4f;
            const juce::Rectangle<float> bar (b.getX() + 14.0f, b.getY() + 1.0f + (float) c * 8.0f, b.getWidth() - 14.0f, 6.0f);
            g.setColour (P.dim); g.drawText (c == 0 ? "L" : "R", juce::Rectangle<float> (b.getX(), bar.getY() - 4.0f, 12.0f, 14.0f), juce::Justification::centred, false);
            g.setColour (well()); g.fillRoundedRectangle (bar, 2.0f);
            g.setColour (sm > 0.92f ? juce::Colour (0xffff5a3c) : table().ink.withAlpha (0.5f + 0.5f * sm)); g.fillRoundedRectangle (bar.withWidth (std::max (2.0f, bar.getWidth() * sm)), 2.0f);
            g.setColour (P.line); g.drawRoundedRectangle (bar, 2.0f, 0.8f);
        }
        return;
    }
    if (in->type == "nave")                                                          // the eight channels as lamps: L R C LFE Ls Rs Lb Rb
    {
        auto* nm = dynamic_cast<NaveModule*> (graph.get (id)); if (nm == nullptr) return;
        static const char* const names[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lb", "Rb" };
        const float cw = b.getWidth() / 8.0f;
        g.setFont (book (12.5f));
        for (int k = 0; k < 8; ++k)
        {
            const float lv = juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (std::max (nm->level (k), 1.0e-4f)) + 54.0f) / 54.0f);
            float& sm = cordLevel[100000 + id * 8 + k]; sm += (lv - sm) * 0.35f;
            const juce::Rectangle<float> cell (b.getX() + (float) k * cw + 2.0f, b.getY(), cw - 4.0f, 12.0f);
            g.setColour (well()); g.fillRoundedRectangle (cell, 2.0f);
            g.setColour (table().ink.withAlpha (0.25f + 0.75f * sm)); g.fillRoundedRectangle (cell.reduced (1.0f, 1.0f).withWidth (std::max (2.0f, (cell.getWidth() - 2.0f) * sm)), 1.5f);
            if (sm > 0.2f) sk::rite::glow (g, cell.getCentre(), 7.0f, P.glow, 0.4f * sm);
            g.setColour (P.dim); g.drawText (names[k], cell.translated (0.0f, 13.0f), juce::Justification::centred, false);
        }
        return;
    }
    if (in->type == "runes")
    {
        auto* rm = dynamic_cast<RunesModule*> (graph.get (id)); if (rm == nullptr) return;
        const float cw = b.getWidth() / 8.0f, ch = b.getHeight() / 4.0f; const int cur = rm->currentStep(), len = rm->lengthNow();
        for (int c = 0; c < 4; ++c)
            for (int s = 0; s < 8; ++s)
            {
                const juce::Rectangle<float> cell (b.getX() + (float) s * cw + 1.0f, b.getY() + (float) c * ch + 1.0f, cw - 2.0f, ch - 2.0f);
                const bool on = rm->gateAt (c, s), live = s < len;
                g.setColour (well().withAlpha (live ? 1.0f : 0.5f)); g.fillRoundedRectangle (cell, 1.5f);
                const float v = rm->stepValueAt (c, s), bh = std::max (2.0f, v * (cell.getHeight() - 1.0f));
                g.setColour ((on ? sigCol (Sig::Gate) : P.line).withAlpha (live ? (on ? 0.9f : 0.55f) : 0.25f));
                g.fillRoundedRectangle (cell.getX(), cell.getBottom() - bh, cell.getWidth(), bh, 1.2f);
                if (on) { g.setColour (table().ink.withAlpha (live ? 0.9f : 0.3f)); g.drawRoundedRectangle (cell, 1.5f, 1.0f); }
                if (rm->glideAt (c, s)) { g.setColour (P.glow); g.fillEllipse (cell.getX() + 1.5f, cell.getY() + 1.5f, 3.0f, 3.0f); }
            }
        if (cur >= 0 && cur < 8 && graph.isLive (id))
        {
            const juce::Rectangle<float> col (b.getX() + (float) cur * cw, b.getY(), cw, b.getHeight());
            g.setColour (table().ink.withAlpha (0.18f)); g.fillRect (col); g.setColour (table().ink.withAlpha (0.8f)); g.drawRect (col, 1.0f);
        }
    }
    else if (in->type == "sigil")
    {
        auto* sm = dynamic_cast<SigilModule*> (graph.get (id)); if (sm == nullptr) return;
        g.setColour (well()); g.fillRoundedRectangle (b, 2.0f); g.setColour (P.line); g.drawRoundedRectangle (b, 2.0f, 1.0f);
        g.setColour (P.line.withAlpha (0.8f)); g.drawHorizontalLine ((int) b.getCentreY(), b.getX() + 2, b.getRight() - 2);
        juce::Path p, fill; const int n = SigilModule::kPts;
        for (int i = 0; i < n; ++i)
        {
            const float x = b.getX() + 2.0f + (b.getWidth() - 4.0f) * (float) i / (float) (n - 1), y = b.getBottom() - 3.0f - sm->point (i) * (b.getHeight() - 6.0f);
            if (i == 0) { p.startNewSubPath (x, y); fill.startNewSubPath (x, b.getBottom() - 3.0f); fill.lineTo (x, y); } else { p.lineTo (x, y); fill.lineTo (x, y); }
        }
        fill.lineTo (b.getRight() - 2.0f, b.getBottom() - 3.0f); fill.closeSubPath();
        g.setColour (sigCol (Sig::Control).withAlpha (0.14f)); g.fillPath (fill);
        g.setColour (sigCol (Sig::Control).withAlpha (0.35f)); g.strokePath (p, juce::PathStrokeType (3.0f));
        g.setColour (sigCol (Sig::Control)); g.strokePath (p, juce::PathStrokeType (1.3f));
        if (graph.isLive (id))
        {
            const float px = b.getX() + 2.0f + (b.getWidth() - 4.0f) * sm->phaseNow();
            g.setColour (table().ink.withAlpha (0.85f)); g.drawVerticalLine ((int) px, b.getY() + 1.0f, b.getBottom() - 1.0f);
        }
    }
}

void PatchCanvas::widgetDown (int id, juce::Point<float> w, bool right)
{
    auto* in = info (id); if (in == nullptr) return;
    graph.mark(); drag = Drag::widget; dragM = id; wMoved = false; wLast = -1; wCh = wStep = -1;
    const auto b = widgetRect (id);
    if (in->type == "runes")
    {
        auto* rm = dynamic_cast<RunesModule*> (graph.get (id)); if (rm == nullptr) return;
        wStep = std::clamp ((int) ((w.x - b.getX()) / (b.getWidth() / 8.0f)), 0, 7); wCh = std::clamp ((int) ((w.y - b.getY()) / (b.getHeight() / 4.0f)), 0, 3);
        if (right) { rm->setGlideAt (wCh, wStep, ! rm->glideAt (wCh, wStep)); drag = Drag::none; }
    }
    else widgetDrag (w);
}

void PatchCanvas::widgetDrag (juce::Point<float> w)
{
    auto* in = info (dragM); if (in == nullptr) return;
    const auto b = widgetRect (dragM);
    if (in->type == "runes")
    {
        auto* rm = dynamic_cast<RunesModule*> (graph.get (dragM)); if (rm == nullptr || wCh < 0) return;
        const float ch = b.getHeight() / 4.0f, top = b.getY() + (float) wCh * ch;
        if (! wMoved && std::abs (w.y - dragWorld0.y) > 3.0f) wMoved = true;
        if (wMoved) rm->setStepValue (wCh, wStep, 1.0f - (w.y - top - 1.0f) / (ch - 2.0f));
    }
    else if (auto* sm = dynamic_cast<SigilModule*> (graph.get (dragM)))
    {
        const int n = SigilModule::kPts;
        const int idx = std::clamp ((int) std::lround ((w.x - b.getX() - 2.0f) / (b.getWidth() - 4.0f) * (float) (n - 1)), 0, n - 1);
        const float v = std::clamp (1.0f - (w.y - b.getY() - 3.0f) / (b.getHeight() - 6.0f), 0.0f, 1.0f);
        if (wLast < 0) wLast = idx;
        const int a = std::min (wLast, idx), z2 = std::max (wLast, idx);
        const float v0 = wCh < 0 ? v : (float) wCh / 1000.0f;                       // the value at the last point, for filling in between
        for (int i = a; i <= z2; ++i) sm->setPoint (i, z2 == a ? v : (i == idx ? v : v0 + (v - v0) * (float) std::abs (i - wLast) / (float) std::max (1, std::abs (idx - wLast))));
        wLast = idx; wCh = (int) std::lround (v * 1000.0f);
        sm->touch (v, true);
    }
}

void PatchCanvas::widgetUp()
{
    auto* in = info (dragM);
    if (in != nullptr && in->type == "runes")
    {
        if (auto* rm = dynamic_cast<RunesModule*> (graph.get (dragM))) if (! wMoved && wCh >= 0) rm->setGateAt (wCh, wStep, ! rm->gateAt (wCh, wStep));
    }
    else if (auto* sm = dynamic_cast<SigilModule*> (graph.get (dragM))) sm->touch (0.5f, false);
    wCh = wStep = wLast = -1; wMoved = false;
}

// the flame on its way along a fuse: a ball of fire between two cards on the road, and a hot thread behind it
void PatchCanvas::drawFireOn (juce::Graphics& g, int from, int to, juce::Point<float> a, juce::Point<float> b, float sway) const
{
    const double at = graph.fire(), c0 = graph.catchesAt (from), c1 = graph.catchesAt (to);
    if (at <= 0.0 || c0 < 0.0 || at < c0) return;
    const double land = c1 >= 0.0 ? c1 : 1.0;
    const float t = land > c0 ? (float) juce::jlimit (0.0, 1.0, (at - c0) / (land - c0)) : 1.0f;
    juce::Point<float> p1, p2; bezier (a, b, p1, p2, sway);
    juce::Path done; done.startNewSubPath (a);
    const int n = std::max (1, (int) (28.0f * t)); for (int i = 1; i <= n; ++i) done.lineTo (bezierAt (a, p1, p2, b, t * (float) i / (float) n));
    g.setColour (juce::Colour (0xffff6a24).withAlpha (0.35f)); g.strokePath (done, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xffffc27a)); g.strokePath (done, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (t <= 0.0f || t >= 1.0f) return;
    const auto p = bezierAt (a, p1, p2, b, t);
    sk::rite::glow (g, p, 26.0f, juce::Colour (0xffff6a24), 0.9f); sk::rite::glow (g, p, 13.0f, juce::Colour (0xffffe2a8), 1.0f);
    cfl::FlameSheet::get().draw (g, { p.x - 18.0f, p.y - 34.0f, 36.0f, 36.0f }, from + 3, 0.95f);
}

void PatchCanvas::paint (juce::Graphics& g)
{
    const auto& P = table();
    sk::gm::panel (g, getLocalBounds().toFloat().reduced (2.0f), 12.0f, juce::Colour (sk::gm::screenTheme().panel).darker (0.12f), 0.66f, 0.2f, {}, false);
    g.setColour (sk::gm::gold (0.16f));
    for (int gy = 26; gy < getHeight() - 14; gy += 32) for (int gx = 26; gx < getWidth() - 14; gx += 32) g.fillRect ((float) gx, (float) gy, 1.2f, 1.2f);

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (getLocalBounds().reduced (7));
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;

    g.saveState();
    g.addTransform (juce::AffineTransform::scale (view.s).translated (view.x, view.y));

    for (int id : z) drawCard (g, id);
    for (const auto& l : guides) { g.setColour (P.accent2.withAlpha (0.6f)); g.drawLine (l, 1.0f / std::max (0.3f, view.s)); }

    const auto& fs = graph.allFuses();
    for (int i = 0; i < (int) fs.size(); ++i)
    {
        const auto& f = fs[(size_t) i];
        const Sig t = graph.outsOf (f.fm)[(size_t) f.fp].type;
        const auto a = jackPos (f.fm, f.fp, true), b = jackPos (f.tm, f.tp, false);
        const float value = t == Sig::Control ? graph.peekIn (f.tm, f.tp) : 0.0f;
        float& sm = cordLevel[f.tm * 32 + f.tp];                                        // what is really running through it, smoothed a little
        const float raw = graph.levelOut (f.fm, f.fp) * std::abs (graph.amount (f.tm, f.tp));
        sm += (raw - sm) * (raw > sm ? 0.6f : 0.15f);
        const float energy = t == Sig::Audio ? juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (std::max (sm, 1.0e-4f)) + 54.0f) / 54.0f) : std::sqrt (juce::jlimit (0.0f, 1.0f, sm));
        drawCord (g, a, b, t, value, energy, graph.isLive (f.fm), i == hoverFuse, now, f.fm * 7 + f.tm * 3 + f.fp, swayOf (f.tm, f.tp));
        drawFireOn (g, f.fm, f.tm, a, b, swayOf (f.tm, f.tp));
        if (t == Sig::Control && graph.isLive (f.fm) && view.s > 0.55f)                // the number, on the fuse
        {
            juce::Point<float> c1, c2; bezier (a, b, c1, c2, swayOf (f.tm, f.tp));
            const auto mid = bezierAt (a, c1, c2, b, 0.5f);
            const float amt = graph.amount (f.tm, f.tp);
            const juce::String txt = amt != 1.0f ? "x" + signed2 (amt) + "  " + signed2 (value) : signed2 (value);
            g.setFont (book (13.0f));
            const float tw = g.getCurrentFont().getStringWidthFloat (txt) + 10.0f;
            const juce::Rectangle<float> badge (mid.x - tw * 0.5f, mid.y - 8.0f, tw, 16.0f);
            g.setColour (P.bg.withAlpha (0.88f)); g.fillRoundedRectangle (badge, 3.0f);
            g.setColour ((value >= 0.0f ? sigColour (Sig::Control) : kNegative).withAlpha (0.9f)); g.drawRoundedRectangle (badge, 3.0f, 1.0f);
            g.drawText (txt, badge, juce::Justification::centred, false);
        }
    }
    for (int id : z)
    {
        const auto& ins = graph.insOf (id); const auto& outs = graph.outsOf (id);
        for (int i = 0; i < (int) ins.size(); ++i)
        {
            bool used = false; for (const auto& f : fs) if (f.tm == id && f.tp == i) used = true;
            int state = 0;
            if (drag == Drag::fuse) state = (fuseFrom.isOut && fuseFrom.m != id) ? 1 : 2;
            const auto c = jackPos (id, i, false);
            drawJack (g, c, ins[(size_t) i].type, used, state, hoverJack.m == id && hoverJack.port == i && ! hoverJack.isOut);
            if (ins[(size_t) i].type == Sig::Control && used) drawSignalBar (g, c, false, graph.peekIn (id, i));
        }
        for (int o = 0; o < (int) outs.size(); ++o)
        {
            bool used = false; for (const auto& f : fs) if (f.fm == id && f.fp == o) used = true;
            int state = 0;
            if (drag == Drag::fuse) state = (! fuseFrom.isOut && fuseFrom.m != id) ? 1 : 2;
            const auto c = jackPos (id, o, true);
            drawJack (g, c, outs[(size_t) o].type, used, state, hoverJack.m == id && hoverJack.port == o && hoverJack.isOut);
            if (outs[(size_t) o].type == Sig::Control && graph.isLive (id)) drawSignalBar (g, c, true, graph.peekOut (id, o));
        }
        if (auto* in = info (id))                                                         // a small jack by every dial: anything can be patched into it
            for (int k = 0; k < (int) in->params.size(); ++k)
            {
                bool used = false; for (const auto& f : fs) if (f.tm == id && f.tp == kParamBase + k) used = true;
                int state = 0;
                if (drag == Drag::fuse) state = (fuseFrom.isOut && fuseFrom.m != id) ? 1 : 2;
                if (graph.isCollapsed (id)) { if (used && k == 0) drawJack (g, paramJackPos (id, k), Sig::Control, true, 0, false, 0.62f); continue; }
                if (view.s < 0.5f && ! used && state == 0) continue;
                drawJack (g, paramJackPos (id, k), Sig::Control, used, state, hoverJack.m == id && hoverJack.port == kParamBase + k && ! hoverJack.isOut, 0.62f);
            }
    }
    if (drag == Drag::fuse)
    {
        const auto w = toWorld (mouseNow);
        const auto from = jackPos (fuseFrom.m, fuseFrom.port, fuseFrom.isOut);
        if (fuseFrom.isOut) drawCord (g, from, w, fuseType, 0.0f, 0.7f, true, true, now, 5); else drawCord (g, w, from, fuseType, 0.0f, 0.7f, true, true, now, 5);
    }
    g.restoreState();
    if (kindle) drawChips (g);

    if (graph.moduleCount() == 0)
    {
        g.setColour (P.dim); g.setFont (italic (19.0f));
        g.drawText ("An empty patch. Choose Add a card and drag a module in, or pick a preset for a starter.", getLocalBounds(), juce::Justification::centred);
    }
}

//==============================================================================
// the words under the mouse
// what is under a jack: what it is for, what is influencing it now, and what to do to change that
juce::String PatchCanvas::jackTooltip (const JackHit& jh) const
{
    auto* in = info (jh.m); auto* mod = graph.get (jh.m);
    if (in == nullptr || mod == nullptr) return {};
    const bool dial = ! jh.isOut && jh.port >= kParamBase;
    const Sig type = jh.isOut ? graph.outsOf (jh.m)[(size_t) jh.port].type : graph.inType (jh.m, jh.port);
    juce::String s = portName (jh.m, jh.port, jh.isOut) + (jh.isOut ? "  (output)" : dial ? "  (dial input)" : "  (input)") + "\n" + sigWords (type);
    if (! dial)
    {
        const std::string id = jh.isOut ? graph.outsOf (jh.m)[(size_t) jh.port].id : graph.insOf (jh.m)[(size_t) jh.port].id;
        const auto help = portHelp (in->type, id);
        if (! help.empty()) s << "\n" << help;
    }
    else s << "\nThe signal is added to the dial: at an amount of +1.00 it sweeps the whole dial; the dial's own setting stays where you put it.";
    auto listDials = [&]
    {
        juce::String d; for (size_t k = 0; k < in->params.size(); ++k) d << (k ? ", " : "") << in->params[k].name;
        return d;
    };
    if (! jh.isOut)
    {
        bool fed = false;
        for (const auto& f : graph.allFuses())
            if (f.tm == jh.m && f.tp == jh.port)
            {
                fed = true;
                s << "\n\nInfluenced by " << portName (f.fm, f.fp, true) << " (" << sigName (graph.outsOf (f.fm)[(size_t) f.fp].type) << "), amount " << signed2 (graph.amount (f.tm, f.tp))
                  << ", arriving now " << signed2 (graph.peekIn (jh.m, jh.port))
                  << "\nTo change it: turn the dials of " << info (f.fm)->title << " (" << juce::String (listDialsOf (f.fm)) << "), scroll over the cable for its amount, or right-click the cable to remove it.";
            }
        if (! fed) s << "\n\nNothing is patched here, so it is not being influenced."
                     << "\nTo change that: drag a cable from any output onto it (audio, control, gate and clock all work). Drag from here to take a cable off.";
    }
    else
    {
        int n = 0;
        for (const auto& f : graph.allFuses())
            if (f.fm == jh.m && f.fp == jh.port) { s << (n++ ? "\n   and " : "\n\nGoes to ") << portName (f.tm, f.tp, false) << (f.tp >= kParamBase ? "" : ""); }
        if (n == 0) s << "\n\nNot patched anywhere yet: drag from here to an input or to a dial.";
        s << "\n\nRunning now: " << (type == Sig::Audio ? juce::String (juce::roundToInt (juce::jlimit (-90.0f, 6.0f, 20.0f * std::log10 (std::max (graph.levelOut (jh.m, jh.port), 1.0e-4f))))) + " dB peak"
                                                           : signed2 (graph.peekOut (jh.m, jh.port)));
        juce::StringArray fedBy;
        for (const auto& f : graph.allFuses()) if (f.tm == jh.m) fedBy.add (portName (f.fm, f.fp, true));
        s << "\nShaped by the dials of " << in->title << " (" << listDials() << ")" << (fedBy.isEmpty() ? "." : " and by what is patched in: " + fedBy.joinIntoString (", ") + ".");
        if (! graph.isLive (jh.m)) s << "\nThis module has no road to an Out: it is doing nothing yet.";
    }
    return s;
}

juce::String PatchCanvas::getTooltip()
{
    const auto w = toWorld (getMouseXYRelative().toFloat());
    const auto jh = hitJack (w);
    if (jh.m >= 0) return jackTooltip (jh);
    { int bid = -1; const int bi = hitButton (w, bid);
      if (bi >= 0) { static const char* const tips[4] = { "Help: what this module is and what each dial does", "Collapse the card to its head and jacks (or open it again)", "Power: switch the module off. Its audio passes through, everything else stops", "Remove the module (Ctrl+Z brings it back)" };
                     return bi == 2 && graph.isOff (bid) ? "Power: the module is off. Click to switch it on" : juce::String (tips[bi]); } }
    int km, kk;
    if (hitKnob (w, km, kk))
    {
        auto* in = info (km); auto* m = graph.get (km);
        if (in == nullptr || m == nullptr) return {};
        const auto& pd = in->params[(size_t) kk];
        const float v = m->base (kk);
        const auto vt = pd.names != nullptr ? std::string() : m->valueText (kk, v);
        const juce::String val = pd.names != nullptr ? juce::String (pd.names[stepOf (v, pd.nNames)]) : (vt.empty() ? juce::String() : juce::String (vt) + "  (") + juce::String (juce::roundToInt (v * 100.0f)) + " %" + (vt.empty() ? "" : ")");
        return juce::String (in->title) + " . " + pd.name + "   " + val + "\n" + paramHelp (in->type, kk) + "\n" + fireWords (km, kk)
             + (kindle ? "\nDrag to set where the fire takes it, double-click for the usual place, right-click for more." : "\nDrag to turn, double-click to reset, right-click for the fire.");
    }
    const int fi = hitFuse (w);
    if (fi >= 0)
    {
        const auto f = graph.allFuses()[(size_t) fi];
        const Sig t = graph.outsOf (f.fm)[(size_t) f.fp].type;
        juce::String s = portName (f.fm, f.fp, true) + "  ->  " + portName (f.tm, f.tp, false) + "\n" + sigWords (t);
        if (t == Sig::Audio || t == Sig::Control) s << "\nAmount " << signed2 (graph.amount (f.tm, f.tp)) << " (scroll over the fuse to change it; below 0 it turns the signal over)";
        if (t != Sig::Clock) s << "\nSwing " << juce::roundToInt (graph.swing (f.tm, f.tp) * 100.0f) << " % (drag the cord and let go: the swing moves the amount; Alt + scroll sets it)";
        if (t == Sig::Control) s << "\nArriving now " << signed2 (graph.peekIn (f.tm, f.tp));
        return s + "\nRight-click for Swing or to remove.";
    }
    bool header = false;
    const int cid = hitCard (w, header);
    if (cid >= 0 && info (cid) != nullptr) return juce::String (info (cid)->title) + "\n" + blurbOf (info (cid)->type) + (graph.isLive (cid) ? "" : "\nNo road to an Out: it is doing nothing.");
    return {};
}

//==============================================================================
// the mouse
void PatchCanvas::mouseMove (const juce::MouseEvent& e)
{
    const auto w = toWorld (e.position);
    const auto jh = hitJack (w);
    const int hf = jh.m < 0 ? hitFuse (w) : -1;
    BtnHit bh; bh.i = hitButton (w, bh.id); if (bh.i < 0) bh.id = -1;
    if (jh.m != hoverJack.m || jh.port != hoverJack.port || jh.isOut != hoverJack.isOut || hf != hoverFuse || bh.id != hoverBtn.id || bh.i != hoverBtn.i) { hoverJack = jh; hoverFuse = hf; hoverBtn = bh; repaint(); }
}

void PatchCanvas::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    mouseNow = e.position; dragScreen0 = e.position; didDrag = false;
    const auto w = toWorld (e.position);
    const auto jh = hitJack (w);
    if (jh.m < 0 && ! e.mods.isPopupMenu())
    {
        int bid = -1; const int bi = hitButton (w, bid);
        if (bi >= 0)
        {
            selected = bid;
            if (bi == 0) showHelp (bid);
            else if (bi == 1) graph.setCollapsed (bid, ! graph.isCollapsed (bid));
            else if (bi == 2) { graph.setOff (bid, ! graph.isOff (bid)); say (graph.isOff (bid) ? "Off: its audio passes through, the rest stops." : "On."); }
            else { graph.remove (bid); locks.erase (bid); selected = -1; say ("Module removed. Ctrl+Z brings it back."); }
            repaint(); return;
        }
    }
    if (jh.m >= 0 && ! e.mods.isPopupMenu())
    {
        fuseFrom = jh;
        fuseType = jh.isOut ? graph.outsOf (jh.m)[(size_t) jh.port].type : graph.inType (jh.m, jh.port);
        if (! jh.isOut)
        {
            for (const auto& f : graph.allFuses())
                if (f.tm == jh.m && f.tp == jh.port) { fuseFrom = { f.fm, f.fp, true }; fuseType = graph.outsOf (f.fm)[(size_t) f.fp].type; graph.disconnect (jh.m, jh.port); break; }
        }
        drag = Drag::fuse; return;
    }
    int km, kk;
    if (kindle)
        for (int i = 0; i < 2; ++i)
            if (chipRect (i).contains (e.position))
            {
                if (e.mods.isPopupMenu()) { if (i == 0) graph.setMixHot (-1.0f); else graph.setOutHot (cfl::Graph::kNoHot); repaint(); return; }
                const float now = i == 0 ? graph.mixHot() : graph.outHot();
                chip = i; drag = Drag::chip;
                dragVal0 = now > cfl::Graph::kNoHot ? now : restOf == nullptr ? 0.0f : i == 0 ? restOf (cfl::pMix) * 0.01f : restOf (cfl::pLevel);
                return;
            }
    if (hitKnob (w, km, kk) && e.mods.isPopupMenu()) { dialMenu (km, kk, e.getScreenPosition()); return; }
    if (kindle && hitKnob (w, km, kk))
    {
        lastM = km; lastK = kk;
        auto* mm = graph.get (km);
        if (auto* in = info (km); in != nullptr && in->params[(size_t) kk].names != nullptr && in->params[(size_t) kk].nNames == 2)       // a switch: the fire flips it, or not
        {
            if (graph.hotPlace (km, kk) >= 0.0f) graph.usualHot (km, kk); else graph.setHotPlace (km, kk, mm->base (kk) > 0.5f ? 0.25f : 0.75f);
            relevel(); repaint(); return;
        }
        drag = Drag::kindle; dragM = km; dragK = kk; dragVal0 = mm->hotShown (kk) >= 0.0f ? mm->hotShown (kk) : mm->base (kk); return;
    }
    if (hitKnob (w, km, kk) && ! e.mods.isPopupMenu())
    {
        if (auto* in = info (km); in != nullptr && in->params[(size_t) kk].names != nullptr && in->params[(size_t) kk].nNames == 2)       // a switch: a click flips it
        {
            graph.mark(); auto* mm = graph.get (km); mm->setParam (kk, mm->base (kk) > 0.5f ? 0.25f : 0.75f); lastM = km; lastK = kk; repaint(); return;
        }
        graph.mark(); drag = Drag::knob; dragM = km; dragK = kk; dragVal0 = graph.get (km)->base (kk); lastM = km; lastK = kk; return;
    }
    int wid = -1;
    if (hitWidget (w, wid)) { selected = wid; z.erase (std::remove (z.begin(), z.end(), wid), z.end()); z.push_back (wid); dragWorld0 = w; widgetDown (wid, w, e.mods.isPopupMenu()); return; }
    bool header = false;
    const int cid = hitCard (w, header);
    if (cid >= 0)
    {
        selected = cid;
        z.erase (std::remove (z.begin(), z.end(), cid), z.end()); z.push_back (cid);
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m; m.setLookAndFeel (&lnf); m.addItem (3, "Duplicate  (Ctrl+D)"); m.addItem (4, "Copy card  (Ctrl+C)"); m.addItem (5, isLocked (cid) ? "Unlock  (L)" : "Lock: keep it when you Roll  (L)"); m.addItem (6, graph.isOff (cid) ? "Power on" : "Power off  (its audio passes through)"); m.addItem (7, graph.isCollapsed (cid) ? "Expand" : "Collapse"); m.addItem (8, "Let the fire burn this card", true, ! graph.isFireproof (cid)); m.addSeparator(); m.addItem (1, "Remove this module"); if (info (cid)->type == "morse") m.addItem (2, "Edit the text...");
            juce::Component::SafePointer<PatchCanvas> self (this);
            m.showMenuAsync (menuOptions().withTargetScreenArea (juce::Rectangle<int> (e.getScreenX(), e.getScreenY(), 1, 1)),
                             [self, cid] (int r) { if (self == nullptr) return; if (r == 1) { self->graph.remove (cid); self->say ("Module removed."); } else if (r == 2) self->editText (cid); else if (r == 3) { self->selected = cid; self->duplicateSelected(); } else if (r == 4) { self->selected = cid; self->copySelected(); } else if (r == 5) self->toggleLock (cid); else if (r == 8) { const bool on = ! self->graph.isFireproof (cid); self->graph.setFireproof (cid, on); self->say (on ? "The fire passes over this card." : "The fire burns this card."); } else if (r == 6) self->graph.setOff (cid, ! self->graph.isOff (cid)); else if (r == 7) self->graph.setCollapsed (cid, ! self->graph.isCollapsed (cid)); self->repaint(); });
            return;
        }
        if (header) { graph.mark(); drag = Drag::card; dragM = cid; float x, y; graph.getPos (cid, x, y); cardAt0 = { x, y }; dragWorld0 = w; }
        return;
    }
    const int fi = hitFuse (w);
    if (fi >= 0 && e.mods.isPopupMenu()) { swingMenu (fi, e.position); return; }
    if (fi >= 0)                                             // grab the cord: it follows the mouse, and springs back when let go
    {
        const auto f = graph.allFuses()[(size_t) fi];
        const auto a = jackPos (f.fm, f.fp, true), b = jackPos (f.tm, f.tp, false);
        juce::Point<float> c1, c2; bezier (a, b, c1, c2);
        const float dx = b.x - a.x, dy = b.y - a.y, len = std::max (1.0f, std::sqrt (dx * dx + dy * dy));
        ropeNormal = { -dy / len, dx / len }; ropeMid = bezierAt (a, c1, c2, b, 0.5f);
        heldRope = f.tm * 32 + f.tp; ropes[heldRope].held = true; ropes[heldRope].target = ropes[heldRope].x;
        selected = -1; drag = Drag::rope;
        if (graph.swing (f.tm, f.tp) == 0.0f) say ("Swing is off on this cord: right-click it to set Swing, then swing it to move the signal.");
        else say ("Swing " + juce::String (juce::roundToInt (graph.swing (f.tm, f.tp) * 100.0f)) + " %: let go and listen.");
        return;
    }
    selected = -1;
    if (e.mods.isPopupMenu() && juce::SystemClipboard::getTextFromClipboard().startsWith ("CFLM1"))
    {
        juce::PopupMenu m; m.setLookAndFeel (&lnf); m.addItem (1, "Paste card here  (Ctrl+V)");
        juce::Component::SafePointer<PatchCanvas> self (this);
        m.showMenuAsync (menuOptions().withTargetScreenArea (juce::Rectangle<int> (e.getScreenX(), e.getScreenY(), 1, 1)), [self] (int r) { if (self != nullptr && r == 1) self->pasteCard (true); });
        return;
    }
    drag = Drag::pan; viewAt0 = { view.x, view.y };
}

void PatchCanvas::mouseDrag (const juce::MouseEvent& e)
{
    mouseNow = e.position;
    if (e.getDistanceFromDragStart() > 2) didDrag = true;
    switch (drag)
    {
        case Drag::pan:  view.x = viewAt0.x + (e.position.x - dragScreen0.x); view.y = viewAt0.y + (e.position.y - dragScreen0.y); break;
        case Drag::card: { const auto w = toWorld (e.position); float nx = cardAt0.x + w.x - dragWorld0.x, ny = cardAt0.y + w.y - dragWorld0.y; snapCard (dragM, nx, ny, e.mods.isAltDown()); graph.setPos (dragM, nx, ny); break; }
        case Drag::knob:
            if (auto* m = graph.get (dragM))
            {
                float v = dragVal0 + (dragScreen0.y - e.position.y) / 150.0f;
                if (auto* in = info (dragM); in != nullptr && in->params[(size_t) dragK].names != nullptr)        // a row of steps: it snaps
                    { const int n = in->params[(size_t) dragK].nNames; v = stepValue (stepOf (juce::jlimit (0.0f, 1.0f, v), n), n); }
                m->setParam (dragK, v);
            }
            break;
        case Drag::kindle:
            if (didDrag && graph.get (dragM) != nullptr)
            {
                float v = juce::jlimit (0.0f, 1.0f, dragVal0 + (dragScreen0.y - e.position.y) / 150.0f);
                if (auto* in = info (dragM); in != nullptr && in->params[(size_t) dragK].names != nullptr)
                    { const int n = in->params[(size_t) dragK].nNames; v = stepValue (stepOf (v, n), n); }
                graph.setHotPlace (dragM, dragK, v);
            }
            break;
        case Drag::chip:
            if (didDrag)
            {
                const float by = (dragScreen0.y - e.position.y) / 150.0f;
                if (chip == 0) graph.setMixHot (juce::jlimit (0.0f, 1.0f, dragVal0 + by)); else graph.setOutHot (juce::jlimit (-24.0f, 12.0f, dragVal0 + by * 36.0f));
            }
            break;
        case Drag::widget: widgetDrag (toWorld (e.position)); break;
        case Drag::rope:
            if (auto it = ropes.find (heldRope); it != ropes.end())
            {
                const auto w = toWorld (e.position);
                it->second.target = juce::jlimit (-kMaxSway, kMaxSway, (w.x - ropeMid.x) * ropeNormal.x + (w.y - ropeMid.y) * ropeNormal.y);
            }
            break;
        default: break;
    }
    repaint();
}

void PatchCanvas::mouseUp (const juce::MouseEvent& e)
{
    if (drag == Drag::fuse)
    {
        const auto w = toWorld (e.position);
        const auto jh = hitJack (w);
        const auto from = fuseFrom;
        drag = Drag::none;
        if (jh.m >= 0 && jh.isOut != from.isOut) tryConnect (from, jh);
        else if (jh.m >= 0) say ("Drop on a jack of the opposite kind: outputs go to inputs.");
        else if (didDrag) dropMenu (e.position, from);
    }
    if (drag == Drag::widget) widgetUp();
    if (drag == Drag::kindle && didDrag) relevel();
    guides.clear();
    if (drag == Drag::rope) { if (auto it = ropes.find (heldRope); it != ropes.end()) it->second.held = false; heldRope = -1; }
    drag = Drag::none;
    repaint();
}

void PatchCanvas::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto w = toWorld (e.position);
    int km, kk;
    if (kindle)
        for (int i = 0; i < 2; ++i)
            if (chipRect (i).contains (e.position)) { if (i == 0) graph.setMixHot (-1.0f); else graph.setOutHot (cfl::Graph::kNoHot); repaint(); return; }
    if (kindle && hitKnob (w, km, kk)) { graph.usualHot (km, kk); relevel(); repaint(); return; }
    if (hitKnob (w, km, kk))
    {
        auto* in = info (km); if (in != nullptr) { graph.mark(); graph.get (km)->setParam (kk, in->params[(size_t) kk].def); }
        return;
    }
    bool header = false;
    const int cid = hitCard (w, header);
    if (cid >= 0) { if (info (cid)->type == "morse") editText (cid); return; }
    const int fi = hitFuse (w);
    if (fi >= 0) { const auto f = graph.allFuses()[(size_t) fi]; graph.disconnect (f.tm, f.tp); say ("Fuse removed."); }
}

//==============================================================================
// Kindle
void PatchCanvas::setKindle (bool on)
{
    if (kindle == on) return;
    kindle = on; drag = Drag::none;
    if (on) say ("Kindle: drag a dial to set where the fire takes it. The dial itself stays as it is.");
    if (kindleChanged) kindleChanged();
    repaint();
}

// the way from where a dial is set to where the fire takes it, outside the dial; a pin where the fire may not move it
void PatchCanvas::drawKindle (juce::Graphics& g, int id, int k, juce::Point<float> c) const
{
    auto* m = graph.get (id);
    auto* in = info (id);
    if (m == nullptr || in == nullptr) return;
    const float R = kDialR + 4.0f, from = -kPi * 0.75f, span = kPi * 1.5f, dim = graph.isFireproof (id) || graph.isOff (id) ? 0.35f : 1.0f;
    const juce::Colour ember = juce::Colour (0xffff7a2e).withAlpha (dim);
    if (graph.staysPut (id, k)) { g.setColour (pal().ink.withAlpha (0.8f * dim)); g.fillRect (c.x + kDialR - 1.0f, c.y - kDialR - 2.0f, 6.0f, 6.0f); return; }
    const float to = m->hotShown (k);
    if (to < 0.0f) return;
    const auto& pd = in->params[(size_t) k];
    if (pd.names != nullptr && pd.nNames == 2) { sk::gm::diamond (g, { c.x + 22.0f, c.y - 9.0f }, 4.0f, ember); return; }
    const float a = from + span * m->base (k), b = from + span * to;
    juce::Path p; p.addCentredArc (c.x, c.y, R, R, 0.0f, std::min (a, b), std::max (a, b), true);
    g.setColour (ember); g.strokePath (p, juce::PathStrokeType (3.0f));
    sk::gm::diamond (g, sk::rite::onCircle (c, R, b), 4.2f, juce::Colour (0xffffe6b4).withAlpha (dim));
    if (const int cv = graph.hotCurve (id, k); cv != 0) { g.setColour (ember); g.setFont (italic (11.0f)); g.drawText (cv == 1 ? "late" : "early", juce::Rectangle<float> (c.x + 8.0f, c.y + 8.0f, 30.0f, 11.0f), juce::Justification::centred, false); }
}

void PatchCanvas::drawChips (juce::Graphics& g) const
{
    const auto& P = table();
    for (int i = 0; i < 2; ++i)
    {
        const auto r = chipRect (i);
        const float hot = i == 0 ? graph.mixHot() : graph.outHot();
        const bool on = hot > cfl::Graph::kNoHot;
        g.setColour (P.bg.withAlpha (0.94f)); g.fillPath (sk::gm::cut (r, 5.0f));
        g.setColour (on ? juce::Colour (0xffff7a2e) : sk::gm::gold (0.5f)); g.strokePath (sk::gm::cut (r, 5.0f), juce::PathStrokeType (1.2f));
        const float rest = restOf != nullptr ? restOf (i == 0 ? cfl::pMix : cfl::pLevel) : 0.0f;
        const juce::String was = i == 0 ? juce::String (juce::roundToInt (rest)) + " %" : juce::String (rest, 1) + " dB";
        const juce::String now = ! on ? juce::String() : i == 0 ? juce::String (juce::roundToInt (hot * 100.0f)) + " %" : juce::String (hot, 1) + " dB";
        g.setColour (P.ink); g.setFont (book (15.0f));
        g.drawText (juce::String (i == 0 ? "Mix " : "Output ") + was + (on ? "  ->  " + now : juce::String ("   (drag to kindle)")), r.reduced (10.0f, 0.0f), juce::Justification::centredLeft, true);
    }
}

// what the fire does with a dial, in words
juce::String PatchCanvas::fireWords (int id, int k) const
{
    auto* m = graph.get (id); auto* in = info (id);
    if (m == nullptr || in == nullptr) return {};
    if (graph.staysPut (id, k)) return "Fire: stays put.";
    const float to = m->hotShown (k);
    if (to < 0.0f) return "Fire: leaves it alone.";
    const auto& pd = in->params[(size_t) k];
    const juce::String val = pd.names != nullptr ? juce::String (pd.names[stepOf (to, pd.nNames)]) : [&] { const auto t = m->valueText (k, to); return t.empty() ? juce::String (juce::roundToInt (to * 100.0f)) + " %" : juce::String (t); } ();
    static const char* const curves[3] = { "", ", late", ", early" };
    return "Fire: to " + val + curves[juce::jlimit (0, 2, graph.hotCurve (id, k))] + (graph.hotPlace (id, k) >= 0.0f ? " (set in this patch)." : " (the usual place).");
}

void PatchCanvas::dialMenu (int id, int k, juce::Point<int> screen)
{
    auto* in = info (id); auto* m = graph.get (id);
    if (in == nullptr || m == nullptr) return;
    const auto& pd = in->params[(size_t) k];
    const int cv = graph.hotCurve (id, k);
    const bool hot = m->hotShown (k) >= 0.0f, stays = graph.staysPut (id, k), own = graph.hotPlace (id, k) >= 0.0f || stays || cv != 0;
    juce::PopupMenu menu; menu.setLookAndFeel (&lnf);
    menu.addSectionHeader (juce::String (in->title) + " . " + pd.name);
    if (! kindle && isVisible()) menu.addItem (7, "Kindle: set where the fire takes it");
    menu.addItem (1, "Curve: even", hot && pd.names == nullptr, cv == 0);
    menu.addItem (2, "Curve: late (holds back, then rushes)", hot, cv == 1);
    menu.addItem (3, "Curve: early (rushes, then settles)", hot, cv == 2);
    menu.addItem (4, "Swap rest and hot", hot && pd.names == nullptr);
    menu.addSeparator();
    menu.addItem (5, "Stays put: the fire leaves it", true, stays);
    menu.addItem (6, "Back to the usual", own);
    lastM = id; lastK = k;                                   // (More, Slots gives this one too)
    juce::PopupMenu hostMenu;
    for (int q = 0; q < kSlots; ++q)
    {
        juce::String label = "Slot " + juce::String (q + 1);
        if (graph.slotModule (q) >= 0 && info (graph.slotModule (q)) != nullptr) label += "   (now " + juce::String (info (graph.slotModule (q))->title) + " . " + info (graph.slotModule (q))->params[(size_t) graph.slotParam (q)].name + ")";
        hostMenu.addItem (200 + q, label, true, graph.slotModule (q) == id && graph.slotParam (q) == k);
    }
    menu.addSeparator(); menu.addSubMenu ("Automate from your host", hostMenu);
    juce::Component::SafePointer<PatchCanvas> self (this);
    const std::string type = in->type;
    menu.showMenuAsync (menuOptions().withTargetScreenArea (juce::Rectangle<int> (screen.x, screen.y, 1, 1)), [self, id, k, type, stays] (int r)
    {
        if (self == nullptr || r <= 0 || self->info (id) == nullptr || self->info (id)->type != type) return;
        auto& gr = self->graph;
        if (r >= 200) { gr.assignSlot (r - 200, id, k); self->say ("Slot " + juce::String (r - 199) + " now moves that dial. Automate it in your host."); self->repaint(); return; }
        if (r == 7) self->setKindle (true);
        else if (r <= 3) gr.setHotCurve (id, k, r - 1);
        else if (r == 4) gr.swapHot (id, k);
        else if (r == 5) gr.setStaysPut (id, k, ! stays);
        else if (r == 6) gr.usualHot (id, k);
        if (r != 7) self->relevel();
        self->repaint();
    });
}

void PatchCanvas::stepLevel()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (levelling)
    {
        if (! levelDone) return;
        leveller.join(); levelling = false;
        if (graph.saveText() != levelText) { if (++levelTries < 3) levelAt = now + 700.0; return; }     // changed meanwhile: again (but not for ever, under automation)
        if (levelResult != cfl::Graph::Trim {}) { levelResult[0] = graph.getTrim()[0]; graph.setTrim (levelResult); }   // at rest the patch stays exactly as loud as it was
        return;
    }
    if (levelAt <= 0.0 || now < levelAt) return;
    levelAt = 0.0; levelText = graph.saveText(); levelDone = false; levelling = true;
    leveller = std::thread ([this, text = levelText] { levelResult = cfl::level::measure (text, &levelStop); levelDone = true; });
}

// right-click on a fuse: how much a swing of the cord moves its signal, or take the fuse out
void PatchCanvas::swingMenu (int fi, juce::Point<float> screen)
{
    const auto f = graph.allFuses()[(size_t) fi];
    const int cur = juce::roundToInt (graph.swing (f.tm, f.tp) * 100.0f);
    juce::PopupMenu m; m.setLookAndFeel (&lnf);
    m.addSectionHeader ("Swing (drag the cord and let go)");
    const int steps[5] = { 0, 25, 50, 75, 100 };
    for (int i = 0; i < 5; ++i) m.addItem (10 + i, steps[i] == 0 ? juce::String ("Off") : juce::String (steps[i]) + " %", true, std::abs (cur - steps[i]) < 3);
    m.addSeparator(); m.addItem (1, "Remove this fuse");
    juce::Component::SafePointer<PatchCanvas> self (this);
    const auto pos = localPointToGlobal (screen.roundToInt());
    m.showMenuAsync (menuOptions().withTargetScreenArea (juce::Rectangle<int> (pos.x, pos.y, 1, 1)), [self, f, steps] (int r)
    {
        if (self == nullptr) return;
        if (r == 1) { self->graph.disconnect (f.tm, f.tp); self->say ("Fuse removed."); }
        else if (r >= 10 && r < 15) { self->graph.mark(); self->graph.setSwing (f.tm, f.tp, (float) steps[r - 10] / 100.0f); self->say (r == 10 ? "Swing off." : "Swing " + juce::String (steps[r - 10]) + " %: drag the cord and let go."); }
    });
}

void PatchCanvas::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& d)
{
    const int fi = e.mods.isCommandDown() ? -1 : hitFuse (toWorld (e.position));
    if (fi >= 0 && e.mods.isAltDown())                       // Alt over a fuse: its Swing, 0 to 1
    {
        const auto f = graph.allFuses()[(size_t) fi];
        const float nv = std::round ((graph.swing (f.tm, f.tp) + (d.deltaY > 0.0f ? 0.05f : d.deltaY < 0.0f ? -0.05f : 0.0f)) * 20.0f) / 20.0f;
        graph.mark ("swg" + std::to_string (f.tm * 32 + f.tp)); graph.setSwing (f.tm, f.tp, nv);
        say ("Swing " + juce::String (juce::roundToInt (graph.swing (f.tm, f.tp) * 100.0f)) + " %");
        return;
    }
    if (fi >= 0)                                             // over a fuse: its amount, -1 to 1 in steps of 0.05
    {
        const auto f = graph.allFuses()[(size_t) fi];
        const float step = e.mods.isShiftDown() ? 0.01f : 0.05f, cur = graph.amount (f.tm, f.tp);
        const float nv = std::round ((cur + (d.deltaY > 0.0f ? step : (d.deltaY < 0.0f ? -step : 0.0f))) / step) * step;
        graph.mark ("amt" + std::to_string (f.tm * 8 + f.tp)); graph.setAmount (f.tm, f.tp, nv);
        say ("Amount " + signed2 (graph.amount (f.tm, f.tp)) + (graph.amount (f.tm, f.tp) < 0.0f ? "  (the signal is turned over)" : ""));
        return;
    }
    const float s2 = juce::jlimit (0.2f, 2.0f, view.s * std::exp (d.deltaY * 1.2f));
    view.x = e.position.x - (e.position.x - view.x) * (s2 / view.s);
    view.y = e.position.y - (e.position.y - view.y) * (s2 / view.s);
    view.s = s2;
    repaint();
}

bool PatchCanvas::keyPressed (const juce::KeyPress& k)
{
    const auto cmd = juce::ModifierKeys::commandModifier, shift = juce::ModifierKeys::shiftModifier;
    if (k == juce::KeyPress ('z', cmd, 0)) { undo(); return true; }
    if (k == juce::KeyPress ('z', cmd | shift, 0) || k == juce::KeyPress ('y', cmd, 0)) { redo(); return true; }
    if (k == juce::KeyPress ('d', cmd, 0)) { duplicateSelected(); return true; }
    if (k == juce::KeyPress ('c', cmd, 0)) { copySelected(); return true; }
    if (k == juce::KeyPress ('v', cmd, 0)) { pasteCard (true); return true; }
    if (k == juce::KeyPress ('r', cmd, 0)) { rollAgain(); return true; }
    if (k.getTextCharacter() == 'l' && selected >= 0) { toggleLock (selected); return true; }
    if ((k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) && selected >= 0) { graph.remove (selected); selected = -1; say ("Module removed."); return true; }
    return false;
}

//==============================================================================
// actions
juce::String PatchCanvas::portName (int id, int port, bool isOut) const
{
    auto* in = info (id); if (in == nullptr) return {};
    if (! isOut && port >= kParamBase)
    {
        const int k = port - kParamBase;
        return k < (int) in->params.size() ? juce::String (in->title) + " . dial " + in->params[(size_t) k].name : juce::String();
    }
    const auto& list = isOut ? graph.outsOf (id) : graph.insOf (id);
    if (port < 0 || port >= (int) list.size()) return {};
    return juce::String (in->title) + " . " + list[(size_t) port].name;
}

void PatchCanvas::tryConnect (const JackHit& a, const JackHit& b)
{
    const JackHit& out = a.isOut ? a : b; const JackHit& inp = a.isOut ? b : a;
    const auto r = graph.connect (out.m, out.port, inp.m, inp.port);
    if (! r.ok) { say (juce::String (r.why).substring (0, 1).toUpperCase() + juce::String (r.why).substring (1) + ". Try the lit jacks."); return; }
    const auto ft = graph.outsOf (out.m)[(size_t) out.port].type, tt = graph.inType (inp.m, inp.port);
    if (inp.port >= kParamBase) say ("Patched into a dial: the signal moves it. Scroll the cable to set how much.");
    else if (ft == Sig::Audio && tt == Sig::Control) say ("Audio into a control jack: it moves it at audio rate.");
    else if (ft != Sig::Audio && tt == Sig::Audio) say ("A control, gate or clock signal into an audio jack: you will hear it as a signal.");
}

int PatchCanvas::addModuleAt (const std::string& type, juce::Point<float> world)
{
    auto m = makeModule (type);
    if (! m) return -1;
    const int id = graph.add (std::move (m));
    if (id < 0) { say ("The patch is full: 32 modules at most."); return -1; }
    graph.setPos (id, world.x, world.y);
    selected = id;
    return id;
}

juce::PopupMenu::Options PatchCanvas::menuOptions() const
{
    // menus draw inside the plugin window (in its own scale), not as separate system windows
    return juce::PopupMenu::Options().withParentComponent (findParentComponentOfClass<sk::rite::Editor>());
}

void PatchCanvas::addAtMiddle (const std::string& type)
{
    const auto centre = toWorld ({ (float) getWidth() * 0.5f - kCardW * 0.5f * view.s, (float) getHeight() * 0.35f });
    const float off = (float) (graph.moduleCount() % 5) * 14.0f;
    addModuleAt (type, { centre.x + off, centre.y + off });
}

void PatchCanvas::dropModule (const std::string& type, juce::Point<int> localPos)
{
    const auto w = toWorld (localPos.toFloat());
    addModuleAt (type, { w.x - kCardW * 0.5f, w.y - kHead * 0.5f });
}

void PatchCanvas::dropMenu (juce::Point<float> screen, const JackHit& from)
{
    struct Item { std::string type; int port; };
    std::vector<Item> items; juce::PopupMenu m; m.setLookAndFeel (&lnf); m.addSectionHeader ("Add and connect");
    const Sig t = fuseType;
    for (const auto& type : moduleTypes())
    {
        auto tmp = makeModule (type); if (! tmp) continue;
        const auto list = from.isOut ? tmp->ins() : tmp->outs();
        int best = -1;
        for (int p = 0; p < (int) list.size(); ++p) { if (list[(size_t) p].type == t) { best = p; break; } if (best < 0) best = p; }     // the same kind of jack if there is one
        if (best >= 0) { items.push_back ({ type, best }); m.addItem ((int) items.size(), juce::String (tmp->title()) + " . " + list[(size_t) best].name); }
    }
    if (items.empty()) { say ("Nothing fits there."); return; }
    const auto world = toWorld (screen);
    juce::Component::SafePointer<PatchCanvas> self (this);
    m.showMenuAsync (menuOptions().withTargetScreenArea (juce::Rectangle<int> ((int) (getScreenX() + screen.x), (int) (getScreenY() + screen.y), 1, 1)),
                     [self, items, from, world] (int r)
                     {
                         if (self == nullptr || r <= 0 || r > (int) items.size()) return;
                         const auto& it = items[(size_t) r - 1];
                         const int id = self->addModuleAt (it.type, world);
                         if (id < 0) return;
                         self->tryConnect (from, { id, it.port, ! from.isOut });
                     });
}

void PatchCanvas::copyPatch() { juce::SystemClipboard::copyTextToClipboard (graph.saveText()); say ("The patch is on the clipboard."); }

void PatchCanvas::pastePatch()
{
    const auto text = juce::SystemClipboard::getTextFromClipboard().toStdString();
    if (graph.loadText (text, makeModule)) { refreshInfo(); fit(); say ("Patch pasted."); }
    else say ("The clipboard does not hold a Conflagration patch.");
}

void PatchCanvas::undo() { if (graph.undo (makeModule)) { refreshInfo(); say ("Undone."); } else say ("Nothing to undo."); repaint(); }
void PatchCanvas::redo() { if (graph.redo (makeModule)) { refreshInfo(); say ("Redone."); } else say ("Nothing to redo."); repaint(); }

void PatchCanvas::duplicateSelected()
{
    if (selected < 0 || graph.get (selected) == nullptr) { say ("Click a card first."); return; }
    const int id = graph.duplicate (selected, makeModule);
    if (id < 0) { say ("The patch is full: 32 modules at most."); return; }
    selected = id; refreshInfo(); say ("Duplicated.");
}

void PatchCanvas::copySelected()
{
    if (selected < 0 || graph.get (selected) == nullptr) { say ("Click a card first."); return; }
    juce::SystemClipboard::copyTextToClipboard (graph.cardText (selected)); say ("The card is on the clipboard: Ctrl+V pastes it, here or in another patch.");
}

void PatchCanvas::pasteCard (bool atMouse)
{
    const auto text = juce::SystemClipboard::getTextFromClipboard().toStdString();
    if (text.rfind ("CFLM1", 0) != 0) { say ("The clipboard does not hold a card. Right-click a card and choose Copy card."); return; }
    const auto w = toWorld (atMouse && isMouseOver() ? getMouseXYRelative().toFloat() : juce::Point<float> ((float) getWidth() * 0.5f, (float) getHeight() * 0.4f));
    float x = 0, y = 0; { std::istringstream in (text); std::string l; std::getline (in, l); std::getline (in, l); std::istringstream ls (l); std::string t, ty; int id; ls >> t >> id >> ty >> x >> y; }
    const int id = graph.pasteCard (text, makeModule, w.x - kCardW * 0.5f - x, w.y - kHead * 0.5f - y);
    if (id < 0) { say ("The patch is full, or that card is from a newer version."); return; }
    selected = id; refreshInfo(); say ("Pasted.");
}

bool PatchCanvas::loadPatchText (const std::string& text)
{
    locks.clear();
    if (! graph.loadText (text, makeModule)) return false;
    refreshInfo(); fit(); return true;
}

//==============================================================================
// Roll and Breed
void PatchCanvas::toggleLock (int id)
{
    if (info (id) == nullptr) return;
    if (isLocked (id)) { locks.erase (id); say ("Unlocked."); }
    else { locks[id] = info (id)->type; say (juce::String (info (id)->title) + " is locked: Roll keeps it, with its dials and any cables between locked cards."); }
    repaint();
}

void PatchCanvas::applyRolled (const cfl::gen::Report& r, const juce::String& what)
{
    rolling = false;
    if (! r.ok) { say ("Could not make a patch that sounds (" + juce::String (r.note) + "). Try again."); return; }
    if (! graph.loadText (r.text, makeModule)) { say ("The patch would not load."); return; }
    refreshInfo(); selected = -1; fit();
    say (what + "  seed " + juce::String ((juce::int64) r.seed) + (r.tries > 1 ? "  (" + juce::String (r.tries) + " tries to find one that sounds)" : "") + ".  Ctrl+R rolls again, Ctrl+Z takes it back.");
}

void PatchCanvas::roll (cfl::gen::Style style, int size, unsigned seed)
{
    if (rolling.exchange (true)) { say ("Still rolling..."); return; }
    rollStyle = style; rollSize = size;
    if (seed == 0) seed = 1u + (unsigned) juce::Random::getSystemRandom().nextInt (999999);
    cfl::gen::Options o; o.seed = seed; o.style = style; o.size = size;
    for (const auto& kv : locks) if (isLocked (kv.first)) o.locked.insert (kv.first);
    const std::string live = graph.saveText();
    say (style == cfl::gen::Style::Fx ? juce::String ("Rolling effects for your sound...") : juce::String ("Rolling a ") + cfl::gen::styleName (style) + " patch...");
    juce::Component::SafePointer<PatchCanvas> self (this);
    if (roller.joinable()) roller.join();
    roller = std::thread ([this, self, live, o, style]
    {
        const auto r = cfl::gen::roll (live, o, 10, &rollStop);
        juce::MessageManager::callAsync ([self, r, style] { if (self != nullptr) self->applyRolled (r, style == cfl::gen::Style::Fx ? juce::String ("Rolled effects for your sound") : juce::String ("Rolled a ") + cfl::gen::styleName (style) + " patch"); });
    });
}

void PatchCanvas::breedWith (int presetIndex, const std::string& otherText)
{
    if (rolling.exchange (true)) { say ("Still rolling..."); return; }
    const std::string live = graph.saveText();
    const unsigned seed = 1u + (unsigned) juce::Random::getSystemRandom().nextInt (999999);
    say ("Breeding...");
    juce::Component::SafePointer<PatchCanvas> self (this);
    if (roller.joinable()) roller.join();
    roller = std::thread ([this, self, live, presetIndex, otherText, seed]
    {
        std::string other = otherText;
        if (presetIndex >= 0)
        {
            auto gp = std::make_unique<cfl::Graph>(); gp->prepare (48000.0);
            cfl::loadStarterRaw (*gp, presetIndex); other = gp->saveText();
        }
        const auto r = cfl::gen::breed (live, other, seed, 10, &rollStop);
        juce::MessageManager::callAsync ([self, r] { if (self != nullptr) self->applyRolled (r, "Bred a new patch from the two"); });
    });
}

void PatchCanvas::clearPatch() { locks.clear(); graph.removeAll(); say ("Patch cleared."); }

void PatchCanvas::slotMenu (juce::Component* anchor)
{
    juce::PopupMenu m; m.setLookAndFeel (&lnf);
    if (lastM < 0 || info (lastM) == nullptr) m.addSectionHeader ("Turn a dial first, then choose a Slot");
    else m.addSectionHeader ("Give " + juce::String (info (lastM)->title) + " . " + info (lastM)->params[(size_t) lastK].name + " to:");
    for (int s = 0; s < kSlots; ++s)
    {
        juce::String label = "Slot " + juce::String (s + 1);
        if (graph.slotModule (s) >= 0 && info (graph.slotModule (s)) != nullptr)
            label += "   (now " + juce::String (info (graph.slotModule (s))->title) + " . " + info (graph.slotModule (s))->params[(size_t) graph.slotParam (s)].name + ")";
        m.addItem (s + 1, label, lastM >= 0);
    }
    m.addSeparator(); m.addItem (100, "Clear every Slot");
    juce::Component::SafePointer<PatchCanvas> self (this);
    m.showMenuAsync (menuOptions().withTargetComponent (anchor), [self] (int r)
    {
        if (self == nullptr || r <= 0) return;
        if (r == 100) { self->graph.clearSlots(); self->say ("Slots cleared."); return; }
        self->graph.assignSlot (r - 1, self->lastM, self->lastK);
        self->say ("Slot " + juce::String (r) + " now moves that dial. Automate it in your host.");
    });
}

void PatchCanvas::editText (int id)
{
    auto* m = graph.get (id); if (m == nullptr) return;
    auto* w = new juce::AlertWindow ("Morse", "Type the word or words to send. Letters and numbers are sent; a space is a word gap.", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&lnf);
    w->addTextEditor ("text", juce::String (m->getText()));
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    struct Done : juce::ModalComponentManager::Callback
    {
        std::function<void (int)> f;
        void modalStateFinished (int r) override { if (f) f (r); }
    };
    juce::Component::SafePointer<PatchCanvas> self (this);
    auto* cb = new Done();
    cb->f = [self, w, id] (int r)
    {
        if (self == nullptr || r != 1) return;
        if (auto* mod = self->graph.get (id)) { self->graph.mark(); mod->setText (w->getTextEditorContents ("text").toStdString()); }
    };
    if (auto* ed = findParentComponentOfClass<sk::rite::Editor>()) { ed->addAndMakeVisible (w); w->setCentrePosition (ed->getLocalBounds().getCentre()); }
    w->enterModalState (true, cb, true);
}

void PatchCanvas::fit()
{
    refreshInfo();
    if (infos.empty()) { view = ViewT(); return; }
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (auto& kv : infos) { const auto r = cardRect (kv.first); x0 = std::min (x0, r.getX()); y0 = std::min (y0, r.getY()); x1 = std::max (x1, r.getRight()); y1 = std::max (y1, r.getBottom()); }
    const float top = 44.0f;                                                // room for the 'Enter key' button while the copy is unlicensed
    const float availW = (float) getWidth() - 50.0f, availH = (float) getHeight() - 50.0f - top;
    const float s = juce::jlimit (0.2f, 1.2f, std::min (availW / std::max (1.0f, x1 - x0), availH / std::max (1.0f, y1 - y0)));
    view.s = s;
    view.x = ((float) getWidth() - (x1 - x0) * s) * 0.5f - x0 * s;
    view.y = top + (((float) getHeight() - top) - (y1 - y0) * s) * 0.5f - y0 * s;
    repaint();
}

//==============================================================================
// the sidebar
Sidebar::Sidebar() { setTitle ("Modules"); setDescription ("Every module: drag one into the patch, or click it to add it."); }

int Sidebar::cardAt (juce::Point<int> p) const
{
    if (p.y < 34) return -1;
    const int i = (p.y - 34 + scroll) / kCard;
    return i >= 0 && i < (int) moduleDocs().size() ? i : -1;
}

void Sidebar::paint (juce::Graphics& g)
{
    const auto& P = pal();
    const auto b = getLocalBounds().toFloat();
    sk::gm::panel (g, b.reduced (2.0f), 10.0f, juce::Colour (sk::gm::theme().panel), 0.66f, 0.2f, {}, false);
    g.setColour (P.dim); g.setFont (italic (16.0f));
    g.drawText ("Drag a card into the patch", 14, 8, getWidth() - 28, 20, juce::Justification::centredLeft, false);
    g.setColour (sk::gm::gold (0.4f)); g.fillRect (12, 30, getWidth() - 24, 1);
    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (juce::Rectangle<int> (1, 32, getWidth() - 2, getHeight() - 34));
    const auto& docs = moduleDocs();
    for (int i = 0; i < (int) docs.size(); ++i)
    {
        const int y = 34 + i * kCard - scroll;
        if (y + kCard < 32 || y > getHeight()) continue;
        const juce::Rectangle<float> card (8.0f, (float) y + 2.0f, (float) getWidth() - 16.0f, (float) kCard - 5.0f);
        sk::gm::panel (g, card, 7.0f, P.panel, i == hover ? 1.0f : 0.45f, 0.0f, {}, false);
        if (sk::gm::day()) { g.setColour (well()); g.fillRoundedRectangle (card.getX() + 5.0f, card.getY() + 5.0f, 72.0f, card.getHeight() - 10.0f, 4.0f); }
        drawModuleArt (g, docs[(size_t) i].type, { card.getX() + 5.0f, card.getY() + 5.0f, 72.0f, card.getHeight() - 10.0f });
        g.setColour (P.ink); g.setFont (book (18.5f));
        g.drawText (titleOf (docs[(size_t) i].type), (int) card.getX() + 86, (int) card.getY() + 5, (int) card.getWidth() - 92, 20, juce::Justification::centredLeft, false);
        g.setColour (P.dim); g.setFont (book (13.5f));
        g.drawFittedText (docs[(size_t) i].blurb, juce::Rectangle<int> ((int) card.getX() + 86, (int) card.getY() + 27, (int) card.getWidth() - 92, (int) card.getHeight() - 31), juce::Justification::topLeft, 4, 0.9f);
    }
    // a slim scroll bar
    const int total = (int) docs.size() * kCard, view = getHeight() - 34;
    if (total > view)
    {
        const float th = (float) view * (float) view / (float) total, ty = 34.0f + (float) scroll / (float) (total - view) * ((float) view - th);
        g.setColour (P.accent.withAlpha (0.5f)); g.fillRoundedRectangle ((float) getWidth() - 5.0f, ty, 2.5f, th, 1.2f);
    }
}

void Sidebar::mouseMove (const juce::MouseEvent& e) { const int c = cardAt (e.getPosition()); if (c != hover) { hover = c; repaint(); } }

void Sidebar::mouseDown (const juce::MouseEvent& e) { down = cardAt (e.getPosition()); dragging = false; }

void Sidebar::mouseDrag (const juce::MouseEvent& e)
{
    if (down < 0) return;
    if (! dragging && e.getDistanceFromDragStart() > 5) dragging = true;
    if (dragging && onDrag) onDrag (moduleDocs()[(size_t) down].type, e.getScreenPosition());
}

void Sidebar::mouseUp (const juce::MouseEvent& e)
{
    if (down >= 0)
    {
        const std::string type = moduleDocs()[(size_t) down].type;
        if (dragging) { if (onDrop) onDrop (type, e.getScreenPosition()); }
        else if (onPick) onPick (type);
    }
    down = -1; dragging = false;
}

void Sidebar::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& d)
{
    const int total = (int) moduleDocs().size() * kCard, view = getHeight() - 34;
    scroll = juce::jlimit (0, std::max (0, total - view), scroll - juce::roundToInt (d.deltaY * 260.0f));
    repaint();
}

void DragGhost::paint (juce::Graphics& g)
{
    const auto& P = pal();
    const auto b = getLocalBounds().toFloat().reduced (2.0f);
    sk::gm::panel (g, b, 7.0f, P.panel, 1.0f, 0.0f, {}, false);
    if (sk::gm::day()) { g.setColour (well()); g.fillRoundedRectangle (b.getX() + 5.0f, b.getY() + 5.0f, 64.0f, b.getHeight() - 10.0f, 4.0f); }
    drawModuleArt (g, type, { b.getX() + 5.0f, b.getY() + 5.0f, 64.0f, b.getHeight() - 10.0f });
    g.setColour (P.ink); g.setFont (book (17.0f));
    g.drawText (titleOf (type), (int) b.getX() + 76, (int) b.getY(), (int) b.getWidth() - 80, (int) b.getHeight(), juce::Justification::centredLeft, false);
}

//==============================================================================
// the fuse matrix
MatrixPanel::MatrixPanel (cfl::Graph& g, ConflagrationLnf& look) : graph (g), lnf (look)
{
    setWantsKeyboardFocus (true);
    setTitle ("Fuse matrix");
    setDescription ("Every output against every input. Arrow keys move, Enter makes or removes a fuse, plus and minus change its amount, zero sets it to one.");
}

void MatrixPanel::rebuild()
{
    outs.clear(); ins.clear(); titles.clear();
    for (int id : graph.ids())
    {
        if (auto* m = graph.get (id)) titles[id] = m->title();
        for (int o = 0; o < (int) graph.outsOf (id).size(); ++o) outs.push_back ({ id, o });
        for (int i = 0; i < (int) graph.insOf (id).size(); ++i) ins.push_back ({ id, i });
        for (const auto& f : graph.allFuses()) if (f.tm == id && f.tp >= kParamBase) ins.push_back ({ id, f.tp });         // a column for each dial that has something patched into it
    }
    version = graph.patchVersion();
    curRow = juce::jlimit (0, std::max (0, (int) outs.size() - 1), curRow);
    curCol = juce::jlimit (0, std::max (0, (int) ins.size() - 1), curCol);
}

juce::Rectangle<int> MatrixPanel::gridArea() const { return { kRowHead, kTop + kColHead, getWidth() - kRowHead - 14, getHeight() - kTop - kColHead - kBottom }; }

bool MatrixPanel::cellAt (juce::Point<int> p, int& row, int& col) const
{
    const auto a = gridArea();
    if (! a.contains (p)) return false;
    col = (p.x - a.getX() + scrollX) / kCell; row = (p.y - a.getY() + scrollY) / kCell;
    return row >= 0 && row < (int) outs.size() && col >= 0 && col < (int) ins.size();
}

void MatrixPanel::toggle (int row, int col)
{
    const auto o = outs[(size_t) row], in = ins[(size_t) col];
    bool has = false; for (const auto& f : graph.allFuses()) if (f.tm == in.m && f.tp == in.p && f.fm == o.m && f.fp == o.p) has = true;
    if (has) graph.disconnect (in.m, in.p); else graph.connect (o.m, o.p, in.m, in.p);
}

void MatrixPanel::setAmount (int row, int col, float a)
{
    const auto o = outs[(size_t) row], in = ins[(size_t) col];
    for (const auto& f : graph.allFuses()) if (f.tm == in.m && f.tp == in.p && f.fm == o.m && f.fp == o.p) { graph.mark ("amt" + std::to_string (in.m * 8 + in.p)); graph.setAmount (in.m, in.p, std::round (a * 100.0f) / 100.0f); return; }
}

void MatrixPanel::paint (juce::Graphics& g)
{
    if (version != graph.patchVersion()) rebuild();
    const auto& P = pal();
    const auto b = getLocalBounds().toFloat();
    sk::gm::panel (g, b.reduced (2.0f), 12.0f, juce::Colour (sk::gm::theme().panel), 0.7f, 0.2f, {}, false);
    g.setColour (P.ink); g.setFont (book (21.0f));
    g.drawText ("The fuses", 20, 10, 120, 26, juce::Justification::centredLeft, false);
    g.setColour (P.dim); g.setFont (italic (14.5f));
    g.drawText ("Outputs down the side, inputs along the top. A dot is a fuse, its size the amount; a ring with a minus is a negative amount.", 140, 13, getWidth() - 200, 22, juce::Justification::centredLeft, true);
    const auto cr = closeRect().toFloat();
    g.setColour (P.line); g.drawEllipse (cr.reduced (1.0f), 1.2f); g.setColour (P.accent2);
    g.drawLine (cr.getX() + 8, cr.getY() + 8, cr.getRight() - 8, cr.getBottom() - 8, 1.5f); g.drawLine (cr.getRight() - 8, cr.getY() + 8, cr.getX() + 8, cr.getBottom() - 8, 1.5f);

    const auto a = gridArea();
    std::map<std::pair<int, int>, int> fuseAt;                                   // (target module, input) -> output row
    for (const auto& f : graph.allFuses())
        for (int r = 0; r < (int) outs.size(); ++r) if (outs[(size_t) r].m == f.fm && outs[(size_t) r].p == f.fp) fuseAt[{ f.tm, f.tp }] = r;

    juce::Graphics::ScopedSaveState ss (g);
    // the labels
    {
        juce::Graphics::ScopedSaveState s2 (g);
        g.reduceClipRegion (juce::Rectangle<int> (0, a.getY(), kRowHead, a.getHeight()));
        for (int r = 0; r < (int) outs.size(); ++r)
        {
            const int y = a.getY() + r * kCell - scrollY;
            if (y + kCell < a.getY() || y > a.getBottom()) continue;
            const auto t = graph.outsOf (outs[(size_t) r].m)[(size_t) outs[(size_t) r].p].type;
            g.setColour (r == hoverRow || r == curRow ? P.glow.withAlpha (0.14f) : juce::Colours::transparentBlack); g.fillRect (8, y, kRowHead - 12, kCell);
            g.setColour (onCard (sigCol (t))); g.fillEllipse (14.0f, (float) y + 7.0f, 8.0f, 8.0f);
            g.setColour (r == curRow ? P.ink : P.dim); g.setFont (book (13.5f));
            g.drawText ((juce::String (titles[outs[(size_t) r].m]) + ", " + graph.outsOf (outs[(size_t) r].m)[(size_t) outs[(size_t) r].p].name), 28, y, kRowHead - 34, kCell, juce::Justification::centredLeft, true);
        }
    }
    {
        juce::Graphics::ScopedSaveState s2 (g);
        g.reduceClipRegion (juce::Rectangle<int> (a.getX(), kTop, a.getWidth(), kColHead));
        for (int c = 0; c < (int) ins.size(); ++c)
        {
            const int x = a.getX() + c * kCell - scrollX;
            if (x + kCell < a.getX() || x > a.getRight()) continue;
            const auto t = graph.inType (ins[(size_t) c].m, ins[(size_t) c].p);
            g.setColour (c == hoverCol || c == curCol ? P.glow.withAlpha (0.14f) : juce::Colours::transparentBlack); g.fillRect (x, kTop + 4, kCell, kColHead - 6);
            g.setColour (onCard (sigCol (t))); g.fillEllipse ((float) x + 7.0f, (float) kTop + (float) kColHead - 16.0f, 8.0f, 8.0f);
            juce::Graphics::ScopedSaveState s3 (g);
            g.addTransform (juce::AffineTransform::rotation (-kPi * 0.5f, (float) x + (float) kCell * 0.5f, (float) kTop + (float) kColHead - 20.0f));
            g.setColour (c == curCol ? P.ink : P.dim); g.setFont (book (13.5f));
            g.drawText ((juce::String (titles[ins[(size_t) c].m]) + ", " + juce::String (graph.inName (ins[(size_t) c].m, ins[(size_t) c].p))),
                        (int) ((float) x + (float) kCell * 0.5f), (int) ((float) kTop + (float) kColHead - 20.0f - (float) kCell * 0.5f), kColHead - 26, kCell, juce::Justification::centredLeft, true);
        }
    }
    // the grid
    {
        juce::Graphics::ScopedSaveState s2 (g);
        g.reduceClipRegion (a);
        for (int r = 0; r < (int) outs.size(); ++r)
            for (int c = 0; c < (int) ins.size(); ++c)
            {
                const int x = a.getX() + c * kCell - scrollX, y = a.getY() + r * kCell - scrollY;
                if (x + kCell < a.getX() || x > a.getRight() || y + kCell < a.getY() || y > a.getBottom()) continue;
                const auto o = outs[(size_t) r], in = ins[(size_t) c];
                const auto ot = graph.outsOf (o.m)[(size_t) o.p].type, it = graph.inType (in.m, in.p);
                const bool ok = o.m != in.m && compatible (ot, it);
                const juce::Rectangle<float> cell ((float) x, (float) y, (float) kCell, (float) kCell);
                g.setColour (P.line.withAlpha (r == hoverRow || c == hoverCol ? 0.7f : 0.3f)); g.drawRect (cell, 1.0f);
                if (r == curRow && c == curCol) { g.setColour (P.accent); g.drawRect (cell.reduced (1.0f), 1.5f); }
                auto fit = fuseAt.find ({ in.m, in.p });
                const bool fused = fit != fuseAt.end() && fit->second == r;
                if (fused)
                {
                    const float amt = graph.amount (in.m, in.p);
                    const bool live = graph.isLive (o.m);
                    const float rad = 3.5f + 5.5f * std::abs (amt);
                    auto col = onCard (sigCol (ot));
                    if (ot == Sig::Control) { const float v = graph.peekIn (in.m, in.p); col = (v >= 0.0f ? onCard (sigCol (Sig::Control)) : juce::Colour (0xff7d8cff)); }
                    if (live) sk::rite::glow (g, cell.getCentre(), rad * 2.4f, col, 0.5f);
                    if (amt >= 0.0f) { g.setColour (col.withAlpha (live ? 1.0f : 0.5f)); g.fillEllipse (cell.getCentreX() - rad, cell.getCentreY() - rad, rad * 2.0f, rad * 2.0f); }
                    else
                    {
                        g.setColour (juce::Colour (0xff7d8cff).withAlpha (live ? 1.0f : 0.5f)); g.drawEllipse (cell.getCentreX() - rad, cell.getCentreY() - rad, rad * 2.0f, rad * 2.0f, 1.8f);
                        g.drawLine (cell.getCentreX() - rad * 0.55f, cell.getCentreY(), cell.getCentreX() + rad * 0.55f, cell.getCentreY(), 1.8f);
                    }
                }
                else if (ok) { g.setColour (P.dim.withAlpha (0.25f)); g.drawEllipse (cell.getCentreX() - 2.5f, cell.getCentreY() - 2.5f, 5.0f, 5.0f, 1.0f); }
                else { g.setColour (P.line.withAlpha (0.5f)); g.fillRect (cell.getCentreX() - 1.0f, cell.getCentreY() - 1.0f, 2.0f, 2.0f); }
            }
    }
    // the line under the grid: what the cell under the pointer (or the cursor) is
    const int rr = hoverRow >= 0 ? hoverRow : curRow, cc = hoverCol >= 0 ? hoverCol : curCol;
    juce::String note = outs.empty() || ins.empty() ? "No modules yet." : "";
    if (rr >= 0 && rr < (int) outs.size() && cc >= 0 && cc < (int) ins.size())
    {
        const auto o = outs[(size_t) rr], in = ins[(size_t) cc];
        const auto ot = graph.outsOf (o.m)[(size_t) o.p].type, it = graph.inType (in.m, in.p);
        note = juce::String (titles[o.m]) + ", " + graph.outsOf (o.m)[(size_t) o.p].name + "   ->   " + titles[in.m] + ", " + juce::String (graph.inName (in.m, in.p)) + "      ";
        bool fused = false;
        for (const auto& f : graph.allFuses()) if (f.tm == in.m && f.tp == in.p && f.fm == o.m && f.fp == o.p) fused = true;
        if (fused) note << "amount " << signed2 (graph.amount (in.m, in.p)) << (ot == Sig::Control ? "      now " + signed2 (graph.peekIn (in.m, in.p)) : juce::String())
                        << "      (drag up or down, or scroll, to change it; Backspace removes it)";
        else if (o.m == in.m) note << "a module cannot feed itself";
        else if (! compatible (ot, it)) note << "a " << sigName (ot) << " fuse cannot feed a " << sigName (it) << " jack";
        else note << "click to burn a fuse";
    }
    g.setColour (P.dim); g.setFont (book (14.5f));
    g.drawText (note, 18, getHeight() - kBottom + 4, getWidth() - 36, 20, juce::Justification::centredLeft, true);
}

void MatrixPanel::mouseMove (const juce::MouseEvent& e)
{
    int r = -1, c = -1; cellAt (e.getPosition(), r, c);
    if (r != hoverRow || c != hoverCol) { hoverRow = r; hoverCol = c; repaint(); }
}

void MatrixPanel::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    if (closeRect().contains (e.getPosition())) { if (onClose) onClose(); return; }
    int r, c;
    if (! cellAt (e.getPosition(), r, c)) return;
    curRow = r; curCol = c;
    const auto o = outs[(size_t) r], in = ins[(size_t) c];
    bool fused = false; for (const auto& f : graph.allFuses()) if (f.tm == in.m && f.tp == in.p && f.fm == o.m && f.fp == o.p) fused = true;
    if (e.mods.isPopupMenu()) { if (fused) { graph.mark(); graph.setAmount (in.m, in.p, 1.0f); } repaint(); return; }
    if (fused) { dragging = true; dragAmount0 = graph.amount (in.m, in.p); dragFrom = e.getPosition(); }
    else if (o.m != in.m && compatible (graph.outsOf (o.m)[(size_t) o.p].type, graph.inType (in.m, in.p))) toggle (r, c);
    repaint();
}

void MatrixPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging) setAmount (curRow, curCol, juce::jlimit (-1.0f, 1.0f, dragAmount0 + (float) (dragFrom.y - e.y) / 60.0f));
    repaint();
}

void MatrixPanel::mouseUp (const juce::MouseEvent&) { dragging = false; }

void MatrixPanel::mouseDoubleClick (const juce::MouseEvent& e)
{
    int r, c;
    if (cellAt (e.getPosition(), r, c)) { const auto o = outs[(size_t) r], in = ins[(size_t) c]; for (const auto& f : graph.allFuses()) if (f.tm == in.m && f.tp == in.p && f.fm == o.m && f.fp == o.p) { graph.disconnect (in.m, in.p); break; } }
    repaint();
}

void MatrixPanel::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& d)
{
    int r, c;
    if (cellAt (e.getPosition(), r, c))
    {
        const auto o = outs[(size_t) r], in = ins[(size_t) c];
        for (const auto& f : graph.allFuses()) if (f.tm == in.m && f.tp == in.p && f.fm == o.m && f.fp == o.p)
        { graph.mark ("amt" + std::to_string (in.m * 8 + in.p)); graph.setAmount (in.m, in.p, juce::jlimit (-1.0f, 1.0f, std::round ((graph.amount (in.m, in.p) + (d.deltaY > 0 ? 0.05f : -0.05f)) * 20.0f) / 20.0f)); repaint(); return; }
    }
    const auto a = gridArea();
    if (e.mods.isShiftDown()) scrollX = juce::jlimit (0, std::max (0, (int) ins.size() * kCell - a.getWidth()), scrollX - juce::roundToInt (d.deltaY * 160.0f));
    else scrollY = juce::jlimit (0, std::max (0, (int) outs.size() * kCell - a.getHeight()), scrollY - juce::roundToInt (d.deltaY * 160.0f));
    repaint();
}

bool MatrixPanel::keyPressed (const juce::KeyPress& k)
{
    const auto cmd = juce::ModifierKeys::commandModifier, shift = juce::ModifierKeys::shiftModifier;
    if (k == juce::KeyPress ('z', cmd, 0)) { graph.undo (makeModule); repaint(); return true; }
    if (k == juce::KeyPress ('z', cmd | shift, 0) || k == juce::KeyPress ('y', cmd, 0)) { graph.redo (makeModule); repaint(); return true; }
    if (outs.empty() || ins.empty()) return false;
    if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    if (k == juce::KeyPress::upKey) curRow = std::max (0, curRow - 1);
    else if (k == juce::KeyPress::downKey) curRow = std::min ((int) outs.size() - 1, curRow + 1);
    else if (k == juce::KeyPress::leftKey) curCol = std::max (0, curCol - 1);
    else if (k == juce::KeyPress::rightKey) curCol = std::min ((int) ins.size() - 1, curCol + 1);
    else if (k == juce::KeyPress::returnKey || k == juce::KeyPress::spaceKey) toggle (curRow, curCol);
    else if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { const auto in = ins[(size_t) curCol]; const auto o = outs[(size_t) curRow]; for (const auto& f : graph.allFuses()) if (f.tm == in.m && f.tp == in.p && f.fm == o.m && f.fp == o.p) { graph.disconnect (in.m, in.p); break; } }
    else if (k.getTextCharacter() == '+' || k.getTextCharacter() == '=' || k.getTextCharacter() == '-' || k.getTextCharacter() == '0')
    {
        const auto in = ins[(size_t) curCol]; const auto o = outs[(size_t) curRow];
        const float cur = graph.amount (in.m, in.p);
        setAmount (curRow, curCol, k.getTextCharacter() == '0' ? 1.0f : juce::jlimit (-1.0f, 1.0f, cur + (k.getTextCharacter() == '-' ? -0.1f : 0.1f)));
        juce::ignoreUnused (o);
    }
    else return false;
    // keep the cursor in view
    const auto a = gridArea();
    if (curCol * kCell < scrollX) scrollX = curCol * kCell; else if ((curCol + 1) * kCell > scrollX + a.getWidth()) scrollX = (curCol + 1) * kCell - a.getWidth();
    if (curRow * kCell < scrollY) scrollY = curRow * kCell; else if ((curRow + 1) * kCell > scrollY + a.getHeight()) scrollY = (curRow + 1) * kCell - a.getHeight();
    repaint();
    return true;
}

//==============================================================================
ConflagrationEditor::ConflagrationEditor (ConflagrationProcessor& p)
    : sk::rite::Editor (p, { "Conflagration", kAbout, drawMark, 1360, 860, {}, {}, false, 0, "a fire you patch", false, 0, { 962, 14, 310, 30 } }), typed (p), canvas (p.engineForUi().graph(), lnf), sidebar(), matrix (p.engineForUi().graph(), lnf)
{
    addAndMakeVisible (canvas);
    canvas.toBack();
    addChildComponent (sidebar);
    addChildComponent (matrix);
    addChildComponent (ghost);

    sidebar.onPick = [this] (const std::string& t) { canvas.addAtMiddle (t); };
    sidebar.onDrag = [this] (const std::string& t, juce::Point<int> s) { showGhost (t, s); };
    sidebar.onDrop = [this] (const std::string& t, juce::Point<int> s) { endDrag (t, s); };
    matrix.onClose = [this] { matrix.setVisible (false); canvas.grabKeyboardFocus(); };

    // the header's keys: what is used all the time; the rest is under More
    addB = button ("Add a card", [this]
    {
        if (viewNow == 2) { rackView->openPicker(); addB->setToggleState (false, juce::dontSendNotification); return; } if (viewNow != 0) showView (0); sidebarOpen = ! sidebarOpen; sidebar.setVisible (sidebarOpen); addB->setToggleState (sidebarOpen, juce::dontSendNotification); resized(); if (sidebarOpen) canvas.fit();
    });
    addB->setTooltip ("A sidebar with a picture of every card: drag one into the patch, or click it");
    rollB = button ("Roll", [this] { rollMenu(); });
    rollB->setTooltip ("Build a new patch from a seed in a style, or breed this one with a preset. Lock cards (L) to keep them. Ctrl+R rolls again");
    undoB = button ("Undo", [this] { canvas.undo(); }); undoB->setTooltip ("Take back the last change (Ctrl+Z, or Cmd+Z)");
    redoB = button ("Redo", [this] { canvas.redo(); }); redoB->setTooltip ("Put back what was taken back (Ctrl+Shift+Z, or Ctrl+Y)");
    fitB = button ("Fit", [this] { canvas.fit(); }); fitB->setTooltip ("Fit the whole patch in the window");
    kindleB = button ("Kindle", [this] { canvas.setKindle (! canvas.kindling()); });
    kindleB->setTooltip ("Set where the fire takes each dial, and Mix and Output: drag them while this is lit. The dials themselves stay as they are.");
    canvas.kindleChanged = [this] { kindleB->setToggleState (canvas.kindling(), juce::dontSendNotification); };
    canvas.restOf = [this] (int i) { return typed.state->getRawParameterValue (cfl::kParams[i].id)->load(); };
    moreB = button ("More", [this] { moreMenu(); });
    moreB->setTooltip ("Tidy the cards, the matrix of every fuse, the Slots for your host, and your own presets");
    lookB = button (sk::lightmode::on() ? "Dark" : "Light", [this]
    {
        sk::lightmode::set (! sk::lightmode::on()); conflagrationPalette(); refreshLight(); lookB->setButtonText (sk::lightmode::on() ? "Dark" : "Light");
    });
    lookB->setTooltip ("The window on dark slate or on paper. It is kept for every Audio Summoner plugin that has both.");

    for (int q : { cfl::pFire, cfl::pMix, cfl::pStrike, cfl::pLength, cfl::pThen, cfl::pMode, cfl::pBack, cfl::pRepeat, cfl::pTails, cfl::pRate, cfl::pShape, cfl::pReach, cfl::pSens, cfl::pAttack, cfl::pRelease }) claimMain (q);
    match = std::make_unique<MatchStrip> (p); match->note = [this] { return canvas.statusText(); }; addAndMakeVisible (*match);
    viewHost.kindling = [this] { return canvas.kindling(); };
    viewHost.edited = [this] { canvas.fireEdited(); };
    viewHost.close = [this] { showView ((int) proc.state->state.getProperty ("cflView", 2)); };
    viewHost.fireValue = [this] { auto* q = proc.state->getParameter ("fire"); return q != nullptr ? q->getValue() : 0.0f; };
    viewHost.setFireValue = [this] (float v) { if (auto* q = proc.state->getParameter ("fire")) q->setValueNotifyingHost (v); };
    viewHost.fireGesture = [this] (bool begin) { if (auto* q = proc.state->getParameter ("fire")) { if (begin) q->beginChangeGesture(); else q->endChangeGesture(); } };
    viewHost.value = [this] (const char* id) { auto* q = proc.state->getParameter (id); return q != nullptr ? q->getValue() : 0.0f; };
    viewHost.setValue = [this] (const char* id, float v) { if (auto* q = proc.state->getParameter (id)) q->setValueNotifyingHost (v); };
    viewHost.gesture = [this] (const char* id, bool begin) { if (auto* q = proc.state->getParameter (id)) { if (begin) q->beginChangeGesture(); else q->endChangeGesture(); } };
    viewHost.real = [this] (const char* id) { auto* q = proc.state->getParameter (id); return q != nullptr ? q->convertFrom0to1 (q->getValue()) : 0.0f; };
    viewHost.usual = [this] (const char* id) { auto* q = proc.state->getParameter (id); return q != nullptr ? static_cast<juce::AudioProcessorParameter*> (q)->getDefaultValue() : 0.0f; };
    viewHost.dialMenu = [this] (int id, int k, juce::Point<int> s) { canvas.openDialMenu (id, k, s); };
    viewHost.isLocked = [this] (int id) { return canvas.isLocked (id); };
    viewHost.toggleLock = [this] (int id) { canvas.refreshNow(); canvas.toggleLock (id); };
    viewHost.cardFolder = [this] { return proc.userPresetFolder().getChildFile ("Cards"); };
    viewHost.askName = [this] (const juce::String& title, std::function<void (juce::String)> done)
    {
        auto* w = new juce::AlertWindow (title, "Name it. It is kept for this effect, whichever project you open.", juce::MessageBoxIconType::NoIcon, this);
        w->setLookAndFeel (&lnf); w->addTextEditor ("name", {});
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        struct Done : juce::ModalComponentManager::Callback { std::function<void (int)> f; void modalStateFinished (int r) override { if (f) f (r); } };
        auto* cb = new Done(); cb->f = [w, done] (int r) { if (r == 1) done (w->getTextEditorContents ("name")); };
        w->enterModalState (true, cb, true);
    };
    timingView = std::make_unique<TimingPanel> (p.engineForUi().graph(), viewHost);
    rackView = std::make_unique<RackPanel> (p.engineForUi().graph(), viewHost);
    addChildComponent (*timingView); addChildComponent (*rackView);
    match->showView = [this] (int v) { showView (v == viewNow ? 0 : v); };
    match->viewNow = [this] { return viewNow; };
    showView ((int) proc.state->state.getProperty ("cflView", 2));      // the rack, unless this session was left in the patch
    setting (cfl::pLevel, "Output");
    settingButton ("Copy the patch", [this] { canvas.copyPatch(); });
    settingButton ("Paste a patch", [this] { canvas.pastePatch(); });
    settingButton ("Clear the patch", [this] { canvas.clearPatch(); });
    resized();
    canvas.fit();
}

ConflagrationEditor::~ConflagrationEditor() = default;

void ConflagrationEditor::resized()
{
    stageR = { 20, 66, W - 40, H - 66 - 44 - 166 };                                   // the patch; the strip stands under it
    sk::rite::Editor::resized();
    int x = 332;
    const std::pair<sk::rite::RiteButton*, int> keys[] = { { addB, 104 }, { rollB, 66 }, { undoB, 66 }, { redoB, 66 }, { fitB, 54 }, { kindleB, 72 }, { moreB, 66 }, { lookB, 66 } };
    for (const auto& k : keys) if (k.first != nullptr) { k.first->setBounds (x, 14, k.second, 31); x += k.second + 8; }
    auto r = stageR;
    if (match != nullptr) match->setBounds (stageR.getX(), stageR.getBottom() + 7, stageR.getWidth(), 158);
    if (sidebarOpen) { sidebar.setBounds (r.removeFromLeft (300)); r.removeFromLeft (6); }
    canvas.setBounds (r);
    matrix.setBounds (stageR);
    if (timingView != nullptr) timingView->setBounds (stageR);
    if (rackView != nullptr) rackView->setBounds (stageR);
}

void ConflagrationEditor::showView (int v)
{
    viewNow = v = juce::jlimit (0, 2, v);
    if (v != 1) proc.state->state.setProperty ("cflView", v, nullptr);
    if (v != 0) { matrix.setVisible (false); canvas.setKindle (false); }
    if (fitB != nullptr) fitB->setEnabled (v == 0);
    if (kindleB != nullptr) kindleB->setEnabled (v == 0);
    canvas.setVisible (v == 0); sidebar.setVisible (v == 0 && sidebarOpen);
    timingView->setVisible (v == 1); rackView->setVisible (v == 2);
    match->repaint();
}

void ConflagrationEditor::showMatrix (bool show)
{
    if (show && viewNow != 0) showView (0);
    matrix.setVisible (show);
    if (show) { matrix.toFront (false); matrix.grabKeyboardFocus(); }
}

void ConflagrationEditor::moreMenu()
{
    juce::PopupMenu m; m.setLookAndFeel (&lnf);
    m.addItem (1, "Tidy the cards"); m.addItem (2, "The fuses, as a matrix"); m.addItem (3, "Slots: automate a dial in your host...");
    m.addSeparator(); m.addItem (4, "My presets...");
    juce::Component::SafePointer<ConflagrationEditor> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (this).withTargetComponent (moreB), [self] (int r)
    {
        if (self == nullptr) return;
        if (r == 1) self->canvas.tidy(); else if (r == 2) self->showMatrix (true); else if (r == 3) self->canvas.slotMenu (self->moreB); else if (r == 4) self->myPresetsMenu();
    });
}

juce::File ConflagrationEditor::userDir() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Audio Summoner").getChildFile ("Conflagration").getChildFile ("Presets");
}

void ConflagrationEditor::savePresetDialog()
{
    auto* w = new juce::AlertWindow ("Save a preset", "Name this patch. It is kept in your presets folder, whichever project you open.", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&lnf);
    w->addTextEditor ("name", "My patch");
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    struct Done : juce::ModalComponentManager::Callback
    {
        std::function<void (int)> f;
        void modalStateFinished (int r) override { if (f) f (r); }
    };
    juce::Component::SafePointer<ConflagrationEditor> self (this);
    auto* cb = new Done();
    cb->f = [self, w] (int r)
    {
        if (self == nullptr || r != 1) return;
        auto name = w->getTextEditorContents ("name").trim();
        name = juce::File::createLegalFileName (name);
        if (name.isEmpty()) { self->canvas.notify ("Give it a name."); return; }
        auto dir = self->userDir(); dir.createDirectory();
        const auto f = dir.getChildFile (name + ".cflpatch");
        if (f.replaceWithText (juce::String (self->canvas.patchText()))) self->canvas.notify ("Saved: " + name + ". It is under More, My presets.");
        else self->canvas.notify ("Could not save to " + dir.getFullPathName());
    };
    addAndMakeVisible (w); w->setCentrePosition (getLocalBounds().getCentre());
    w->enterModalState (true, cb, true);
}

void ConflagrationEditor::myPresetsMenu()
{
    juce::PopupMenu m; m.setLookAndFeel (&lnf);
    auto files = userDir().findChildFiles (juce::File::findFiles, false, "*.cflpatch");
    files.sort();
    if (files.isEmpty()) m.addSectionHeader ("No presets of your own yet");
    else m.addSectionHeader ("Your presets");
    for (int i = 0; i < files.size(); ++i) m.addItem (100 + i, files[i].getFileNameWithoutExtension());
    if (! files.isEmpty())
    {
        juce::PopupMenu del; del.setLookAndFeel (&lnf);
        for (int i = 0; i < files.size(); ++i) del.addItem (1000 + i, files[i].getFileNameWithoutExtension());
        m.addSeparator(); m.addSubMenu ("Delete a preset", del);
    }
    m.addSeparator(); m.addItem (1, "Save this patch as..."); m.addItem (2, "Show the folder");
    juce::Component::SafePointer<ConflagrationEditor> self (this);
    sk::presetPanel::show (m, *moreB,
                     [self, files] (int r)
                     {
                         if (self == nullptr || r <= 0) return;
                         if (r == 1) self->savePresetDialog();
                         else if (r == 2) { self->userDir().createDirectory(); self->userDir().revealToUser(); }
                         else if (r >= 1000 && r - 1000 < files.size()) { const auto n = files[r - 1000].getFileNameWithoutExtension(); files[r - 1000].deleteFile(); self->canvas.notify ("Deleted: " + n); }
                         else if (r >= 100 && r - 100 < files.size())
                         {
                             if (self->canvas.loadPatchText (files[r - 100].loadFileAsString().toStdString())) self->canvas.notify ("Loaded: " + files[r - 100].getFileNameWithoutExtension());
                             else self->canvas.notify ("That file is not a Conflagration patch.");
                         }
                     }, &lnf);
}

void ConflagrationEditor::rollMenu()
{
    using cfl::gen::Style;
    juce::PopupMenu m; m.setLookAndFeel (&lnf);
    m.addSectionHeader ("Roll a new patch");
    m.addItem (10 + (int) Style::Fx, juce::String (cfl::gen::styleName (Style::Fx)) + ": effects for the track" + (canvas.rollStyle == Style::Fx ? "   (last)" : ""));
    m.addSectionHeader ("Plays by itself");
    for (int i = 0; i < cfl::gen::kStyles; ++i) if (i != (int) Style::Fx) m.addItem (10 + i, juce::String (cfl::gen::styleName ((Style) i)) + (i == (int) canvas.rollStyle ? "   (last)" : ""));
    m.addSeparator();
    m.addItem (20, "Roll again  (Ctrl+R)");
    m.addItem (21, "Roll from a seed...");
    juce::PopupMenu sz; sz.setLookAndFeel (&lnf);
    sz.addItem (30, "Small  (about 5 cards)", true, canvas.rollSize <= 6); sz.addItem (31, "Medium  (about 9)", true, canvas.rollSize > 6 && canvas.rollSize <= 11); sz.addItem (32, "Large  (about 14)", true, canvas.rollSize > 11);
    m.addSubMenu ("Size", sz);
    m.addSeparator();
    juce::PopupMenu pre; pre.setLookAndFeel (&lnf);
    const auto& st = cfl::starters();
    for (int i = 0; i < (int) st.size(); ++i) pre.addItem (1000 + i, st[(size_t) i].name);
    auto files = userDir().findChildFiles (juce::File::findFiles, false, "*.cflpatch"); files.sort();
    juce::PopupMenu mine; mine.setLookAndFeel (&lnf);
    for (int i = 0; i < files.size(); ++i) mine.addItem (2000 + i, files[i].getFileNameWithoutExtension());
    m.addSectionHeader ("Breed this patch with");
    m.addSubMenu ("a preset", pre); m.addSubMenu ("one of my presets", mine, files.size() > 0);
    m.addSeparator();
    m.addItem (40, canvas.lockCount() > 0 ? "Unlock all cards  (" + juce::String (canvas.lockCount()) + " locked)" : juce::String ("Locking: select a card and press L"), canvas.lockCount() > 0);
    juce::Component::SafePointer<ConflagrationEditor> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (this).withTargetComponent (rollB),
                     [self, files] (int r)
                     {
                         if (self == nullptr || r <= 0) return;
                         auto& c = self->canvas;
                         if (r >= 10 && r < 10 + cfl::gen::kStyles) c.roll ((cfl::gen::Style) (r - 10), c.rollSize, 0);
                         else if (r == 20) c.rollAgain();
                         else if (r == 21) self->seedDialog();
                         else if (r == 30) c.rollSize = 5; else if (r == 31) c.rollSize = 9; else if (r == 32) c.rollSize = 14;
                         else if (r == 40) c.unlockAll();
                         else if (r >= 1000 && r < 2000) c.breedWith (r - 1000, {});
                         else if (r >= 2000 && r - 2000 < files.size()) c.breedWith (-1, files[r - 2000].loadFileAsString().toStdString());
                         if (r >= 30 && r <= 32) c.notify ("Size set. Roll to use it.");
                     });
}

void ConflagrationEditor::seedDialog()
{
    auto* w = new juce::AlertWindow ("Roll from a seed", "The same seed, style and size always give the same patch. A number from 1 up.", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("seed", juce::String ((int) 1));
    w->addButton ("Roll", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    struct Done : juce::ModalComponentManager::Callback
    {
        std::function<void (int)> f;
        void modalStateFinished (int r) override { if (f) f (r); }
    };
    juce::Component::SafePointer<ConflagrationEditor> self (this);
    auto* cb = new Done();
    cb->f = [self, w] (int r)
    {
        if (self == nullptr || r != 1) return;
        const auto n = w->getTextEditorContents ("seed").getIntValue();
        self->canvas.roll (self->canvas.rollStyle, self->canvas.rollSize, (unsigned) std::max (1, n));
    };
    addAndMakeVisible (w); w->setCentrePosition (getLocalBounds().getCentre());
    w->enterModalState (true, cb, true);
}

void ConflagrationEditor::tick()
{
    if (undoB != nullptr) undoB->setEnabled (canvas.canUndo());
    if (redoB != nullptr) redoB->setEnabled (canvas.canRedo());
    if (const int at = typed.getPresetIndex(); at != shownPreset)                  // a preset was chosen: say what it is
    {
        const auto& all = cfl::starters();
        if (shownPreset != -2 && at >= 0 && at < (int) all.size()) { canvas.notify (juce::String (all[(size_t) at].name) + ": " + all[(size_t) at].about); canvas.fit(); }
        shownPreset = at;
    }
}

void ConflagrationEditor::showGhost (const std::string& type, juce::Point<int> screen)
{
    ghost.type = type;
    ghost.setSize (280, 56);
    ghost.setCentrePosition (getLocalPoint (nullptr, screen));
    ghost.setVisible (true); ghost.toFront (false); ghost.repaint();
}

void ConflagrationEditor::endDrag (const std::string& type, juce::Point<int> screen)
{
    ghost.setVisible (false);
    const auto local = canvas.getLocalPoint (nullptr, screen);
    if (canvas.getLocalBounds().contains (local)) canvas.dropModule (type, local);
}

// the window itself: flat and nearly black, the name in thin grey sans
void ConflagrationEditor::paint (juce::Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    sk::gm::ground (g, getWidth(), getHeight(), 2, [w, h] (juce::Graphics& q) { cfl::skin::ground (q, w, h); });
    drawMark (g, juce::Rectangle<float> (22.0f, 22.0f).withCentre ({ 33.0f, 31.0f }), cfl::skin::bone (0.8f));
    brand::mark (brand::logo, { 16.0f, 10.0f, 38.0f, 42.0f });
    brand::mark (brand::name, {});
    brand::mark (brand::versionTag, {});
    g.setColour (cfl::skin::bone (0.85f)); g.setFont (sk::gm::book (19.0f).withExtraKerningFactor (0.16f));
    g.drawText ("CONFLAGRATION", juce::Rectangle<float> (54.0f, 16.0f, 300.0f, 30.0f), juce::Justification::centredLeft, false);
    juce::String left, right; footer (left, right);
    sk::gm::footer (g, w, h - 20.0f, right);
}

void ConflagrationEditor::status (juce::String&) {}                                     // (the strip says it)

void ConflagrationEditor::footer (juce::String& left, juce::String& right)
{
    left = juce::String (canvas.moduleCount()) + " modules   .   " + juce::String (canvas.fuseCount()) + " fuses";
    right = juce::String (canvas.moduleCount()) + " cards, " + juce::String (canvas.fuseCount()) + " fuses" + (canvas.latency() > 0 ? "   .   latency " + juce::String (canvas.latency()) + " samples" : juce::String());
    right = sk::gm::tidy (right);
}

//==============================================================================
juce::AudioProcessorEditor* ConflagrationTraits::createEditor (sk::SkProcessorBase& p)
{
    cfl::skin::setFaces(); conflagrationPalette();
    return sk::rite::makeEditor<ConflagrationEditor> (static_cast<ConflagrationProcessor&> (p));
}
