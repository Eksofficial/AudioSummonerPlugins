#include "ThrongEditor.h"
#include <algorithm>
#include <cmath>

using namespace thr;

namespace
{
    const juce::Colour kGold (0xffe0b45e), kGoldDark (0xff6b5230), kBlue (0xff8fb7e8), kCream (0xfff6ead8);

    void throngPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff17120f);
        P.panel = juce::Colour (0xff211914);
        P.line = juce::Colour (0xff4a3a2c);
        P.ink = kCream;
        P.dim = juce::Colour (0xffa8957c);
        P.accent = kGold;
        P.accent2 = juce::Colour (0xffd98a5b);
        P.glow = juce::Colour (0xffffe3a8);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    // the mark beside the title: three small heads in a row
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        const auto m = r.getCentre();
        for (float dx : { -7.0f, 0.0f, 7.0f })
        {
            g.fillEllipse (m.x + dx - 2.5f, m.y - 5.0f + (dx == 0.0f ? -1.5f : 0.0f), 5.0f, 5.0f);
            g.fillRoundedRectangle (m.x + dx - 4.0f, m.y + 1.0f + (dx == 0.0f ? -1.5f : 0.0f), 8.0f, 5.0f, 2.0f);
        }
    }

    const char* const kAbout =
        "Throng turns any voice, mostly speech, into a group of people.\n\n"
        "Group adds people one after another, from your voice alone up to sixteen. Each person gets a character of their own: a timing (a few ms in a choir, a few tens of ms in a crowd), a tuning that drifts slowly, the size of their voice, a breath, a tone and a place in the room. Variety is how far apart those are. Style chooses the kind of group: Choir (the same words, tight and sustained, with a small vibrato), Chant (rhythmic, a little looser) and Crowd (speech, loose in time, with a murmur of people a beat behind).\n\n"
        "Before the voice is copied it is cleaned: a de-esser and a plosive softener (De-ess), so that sixteen people do not hiss and pop sixteen times. The group stays as loud as your voice however large it is, and it follows your voice's own dynamics; Lead Voice is how much of your own voice stays in the centre.\n\n"
        "Harmony gives some of the people a fixed interval from your voice (octaves, fifths, a major or a minor chord). Nothing tracks your pitch, so it works on speech; the blue people are the ones singing a harmony. Spread puts them along the front of a stereo field, or all round you on a 5.1 or 7.1 track (the voice is taken from the centre). Room is the space they stand in: a hall, a chapel or open air. Crowd Seed (in the gear) is who the people are: a new number is a new crowd.\n\n"
        "It adds about 64 ms of latency, which your host compensates.";
}

juce::AudioProcessorEditor* ThrongTraits::createEditor (sk::SkProcessorBase& p)
{
    throngPalette();
    return sk::rite::makeEditor<ThrongEditor> (static_cast<ThrongProcessor&> (p));
}

//==============================================================================
ThrongStage::ThrongStage (ThrongProcessor& p) : Stage (p), typed (p) {}

void ThrongStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    else if (! haveView)
    {   // no audio has run yet: show where the people will stand
        const double group = param (pGroup) * 0.01, nM = 1.0 + group * (double) (kN - 1);
        const int harm = juce::roundToInt (param (pHarmony));
        view.slots = 2; view.group = param (pGroup);
        for (int k = 0; k < kN; ++k)
        {
            view.ang[(size_t) k] = (float) ((vdc (k + 1) * 2.0 - 1.0) * 70.0 * param (pSpread) * 0.01);
            view.dist[(size_t) k] = 0.55f + 0.45f * (float) std::fmod ((double) k * 0.7548776662 + 0.2, 1.0);
            view.weight[(size_t) k] = (float) std::clamp (nM - (double) k, 0.0, 1.0);
            view.semis[(size_t) k] = (harm != 0 && k > 0 && std::fmod ((double) k * 0.6180339887, 1.0) < param (pHarmAmt) * 0.01) ? 7.0f : 0.0f;
        }
        drawView = true;
    }
    for (int k = 0; k < kN; ++k)
        lvSm[(size_t) k] += ((haveView ? view.level[(size_t) k] : 0.0f) - lvSm[(size_t) k]) * 0.35f;
}

void ThrongStage::drawPerson (juce::Graphics& g, juce::Point<float> foot, float scale, float weight, float level, int semis, int index)
{
    using namespace sk::rite;
    const auto& P = sk::rite::cardOrPal();
    const bool harm = semis != 0;
    const auto base = harm ? kBlue : kGold;
    const float hr = 6.2f * scale, sw = 12.5f * scale, sh = 15.0f * scale;
    const juce::Point<float> head { foot.x, foot.y - sh - hr * 1.15f };
    const float a = 0.10f + 0.55f * weight + 0.35f * juce::jlimit (0.0f, 1.0f, level);
    if (level > 0.05f && weight > 0.3f) glow (g, head, 18.0f * scale, base, 0.22f * level);
    juce::Path body;
    body.addRoundedRectangle (foot.x - sw, foot.y - sh, sw * 2.0f, sh, 4.0f * scale);
    g.setColour ((weight > 0.5f ? base.withMultipliedBrightness (0.55f) : P.line).withAlpha (0.35f + 0.5f * weight));
    g.fillPath (body);
    g.setColour (base.withAlpha (juce::jlimit (0.15f, 1.0f, a)));
    g.fillEllipse (head.x - hr, head.y - hr, hr * 2.0f, hr * 2.0f);
    g.drawRoundedRectangle (foot.x - sw, foot.y - sh, sw * 2.0f, sh, 4.0f * scale, 1.0f);
    if (harm && weight > 0.5f)
    {
        g.setFont (mono (8.0f)); g.setColour (kBlue.withAlpha (0.9f));
        g.drawText ((semis > 0 ? "+" : "") + juce::String (semis), juce::Rectangle<float> (foot.x - 14.0f, foot.y - sh * 0.8f, 28.0f, 10.0f), juce::Justification::centred, false);
    }
    juce::ignoreUnused (index);
}

void ThrongStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = sk::rite::cardOrPal();
    const juce::Rectangle<float> plate (22.0f, 16.0f, 476.0f, 208.0f);

    g.setColour (sk::lightmode::on() ? P.bg : juce::Colour (0xff120d0a)); grimoire::fillBox (g, plate, 5.0f);
    g.saveState();
    juce::Path clip; clip = grimoire::boxPath (plate, 5.0f);
    g.reduceClipRegion (clip);

    // a vault of light over the loft
    glow (g, { plate.getCentreX(), plate.getY() + 20.0f }, 240.0f, kGold, 0.07f);

    const bool hv = haveView || drawView;
    const bool surround = haveView && view.slots > 2;
    const float range = surround ? 180.0f : 75.0f;
    // far people first, so the near ones stand in front
    std::array<int, kN> order;
    for (int k = 0; k < kN; ++k) order[(size_t) k] = k;
    std::sort (order.begin(), order.end(), [&] (int a, int b) { return (hv ? view.dist[(size_t) a] : 0.8f) > (hv ? view.dist[(size_t) b] : 0.8f); });
    for (int k : order)
    {
        const float ang = hv ? view.ang[(size_t) k] : 0.0f, dist = hv ? view.dist[(size_t) k] : 0.8f;
        const float depth = juce::jlimit (0.0f, 1.0f, (dist - 0.55f) / 0.45f);
        const float x = plate.getCentreX() + juce::jlimit (-1.0f, 1.0f, ang / range) * 205.0f;
        const float y = plate.getBottom() - 40.0f - depth * 92.0f;
        const float scale = 1.45f - 0.6f * depth;
        float w = hv ? view.weight[(size_t) k] : 0.0f;
        if (surround && std::abs (ang) > 90.0f) w *= 0.7f;                      // behind you: a little dimmer
        drawPerson (g, { x, y }, scale, w, lvSm[(size_t) k], hv ? juce::roundToInt (view.semis[(size_t) k]) : 0, k);
    }

    g.restoreState();
    g.setColour (P.line.withAlpha (0.9f)); grimoire::drawBox (g, plate, 5.0f, 1.2f);

    // captions in small type
    g.setFont (mono (8.5f)); g.setColour (P.dim);
    const int people = hv ? juce::jlimit (1, kN, 1 + (int) std::floor (view.group * 0.01f * (float) (kN - 1) + 0.5f)) : 1;
    const int st = juce::roundToInt (param (pStyle)), hm = juce::roundToInt (param (pHarmony));
    g.drawText (juce::String (people) + (people == 1 ? " PERSON" : " PEOPLE") + "   .   " + juce::String (kStyleNames[juce::jlimit (0, 2, st)]).toUpperCase(),
                juce::Rectangle<float> (plate.getX() + 10.0f, plate.getY() + 7.0f, 260.0f, 10.0f), juce::Justification::centredLeft, false);
    if (haveView)
    {
        // the cleaning before the copies: how far the de-esser and the plosive softener are turned down right now
        const float x0 = plate.getRight() - 150.0f, y0 = plate.getY() + 8.0f;
        auto bar = [&] (const char* name, float v, float yy)
        {
            g.setColour (P.dim); g.drawText (name, juce::Rectangle<float> (x0, yy, 36.0f, 9.0f), juce::Justification::centredLeft, false);
            g.setColour (P.line); g.fillRect (x0 + 38.0f, yy + 2.0f, 100.0f, 5.0f);
            g.setColour (P.accent2); g.fillRect (x0 + 38.0f, yy + 2.0f, 100.0f * juce::jlimit (0.0f, 1.0f, v * 1.6f), 5.0f);
        };
        bar ("ESS", view.sibCut, y0); bar ("POP", view.plosiveCut, y0 + 11.0f);
    }

    // under the plate everything stands on the window itself (paper in Light)
    const auto& Q = sk::rite::pal();
    g.setColour (Q.dim);
    g.setFont (mono (8.0f));
    g.drawFittedText ("Your voice is cleaned (s and p softened), copied to " + juce::String (people) + (people == 1 ? " person" : " people") + ", and each one is a little different: when they speak, how they are tuned, how big their voice is."
                      + (hm != 0 ? juce::String ("  The blue ones sing ") + juce::String (kHarmonyNames[juce::jlimit (0, 4, hm)]).toLowerCase() + "." : juce::String()),
                      juce::Rectangle<int> (30, 236, 460, 26), juce::Justification::topLeft, 2);
    g.setColour (Q.line);
    g.drawLine (30.0f, 316.0f, 498.0f, 316.0f, 0.8f);
    {   // a small legend
        g.setFont (mono (8.5f));
        float x = 32.0f; const float y = 276.0f;
        auto key = [&] (juce::Colour c, const juce::String& text)
        {
            g.setColour (c); g.fillEllipse (x, y + 2.0f, 8.0f, 8.0f);
            g.setColour (Q.dim); g.drawText (text, juce::Rectangle<float> (x + 14.0f, y, 150.0f, 12.0f), juce::Justification::centredLeft, false);
            x += 14.0f + g.getCurrentFont().getStringWidthFloat (text) + 18.0f;
        };
        key (kGold, "A PERSON"); key (kBlue, "SINGS A HARMONY");
        g.setColour (Q.dim.withAlpha (0.8f));
        g.drawText (surround ? "ALL ROUND YOU" : "ACROSS THE FRONT", juce::Rectangle<float> (250.0f, y, 248.0f, 12.0f), juce::Justification::centredRight, false);
    }
}

//==============================================================================
ThrongEditor::ThrongEditor (ThrongProcessor& p)
    : Editor (p, []
      {
          sk::rite::Spec s { "Throng", kAbout, drawMark };
          s.sub = "one voice becomes a crowd";
          return s;
      }()), typed (p), stage (p)
{
    setStage (stage);
    sk::rite::dialsOnCard() = true;
    enableLightMode (throngPalette);   // the Light mode row, first in the settings

    auto place = [this] (int param, const char* label, float cx, float cy) { auto* n = node (param, label, 0.0f); n->setBounds ((int) (20.0f + cx - 42.0f), (int) (70.0f + cy - 42.0f), 84, 84); };
    place (pGroup,   "Group",    46.0f, 372.0f);
    place (pVariety, "Variety", 118.0f, 372.0f);
    place (pSpread,  "Spread",  190.0f, 372.0f);
    place (pHarmAmt, "Harmony", 262.0f, 372.0f);
    place (pRoom,    "Room",    334.0f, 372.0f);
    place (pDeEss,   "De-ess",  406.0f, 372.0f);
    place (pLead,    "Lead",    478.0f, 372.0f);

    styleButton = button ("STYLE", [this] { cycle (pStyle, 3); });
    harmonyButton = button ("HARMONY", [this] { cycle (pHarmony, 5); });
    claimMain (pStyle);
    claimMain (pHarmony);
    relabel();

    setting (pSpace, "Space");
    setting (pSeed, "Crowd seed");
    setting (pOutput, "Output");
}

void ThrongEditor::cycle (int param, int count)
{
    const int v = (juce::roundToInt (typed.getParam (param)) + 1) % count;
    typed.setParamFromUi (param, (float) v);
    relabel();
}

void ThrongEditor::relabel()
{
    if (styleButton != nullptr) styleButton->setButtonText ("STYLE: " + juce::String (kStyleNames[juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pStyle)))]));
    if (harmonyButton != nullptr) harmonyButton->setButtonText ("HARMONY: " + juce::String (kHarmonyNames[juce::jlimit (0, 4, juce::roundToInt (typed.getParam (pHarmony)))]));
}

void ThrongEditor::tick() { relabel(); }

void ThrongEditor::footer (juce::String& left, juce::String& right)
{
    left = "GROUP " + juce::String (juce::roundToInt (typed.getParam (pGroup))) + " %   .   VARIETY " + juce::String (juce::roundToInt (typed.getParam (pVariety))) + " %";
    right = "LATENCY 64 MS";
}

void ThrongEditor::status (juce::String& s)
{
    const auto& v = stage.view;
    if (! stage.haveView) { s = "Put it on a voice: dialogue, a shout, a line of speech"; return; }
    if (v.slots > 2) { s = juce::String (v.slots == 8 ? "7.1" : "5.1") + " track: the voice is taken from the centre, the people stand all round you"; return; }
    s = "Group turns your voice into people. Variety makes them strangers. Harmony gives some of them a chord";
}
