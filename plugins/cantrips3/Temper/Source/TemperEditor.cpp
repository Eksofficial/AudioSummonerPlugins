#include "TemperEditor.h"
#include <algorithm>
#include <cmath>

using namespace tpr;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    const juce::Colour kGold (0xffb9a56b), kEmber (0xffe07a3a), kHot (0xfff6c27a), kSteel (0xff7fa6b8);

    void temperPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff0b0b09);
        P.panel = juce::Colour (0xff15160f);
        P.line = juce::Colour (0xff4b4730);
        P.ink = juce::Colour (0xfff0e3c4);
        P.dim = juce::Colour (0xffa39a7c);
        P.accent = juce::Colour (0xff77ad88);
        P.accent2 = juce::Colour (0xfff0e3c4);
        P.glow = juce::Colour (0xff8fd0a4);
    }

    // the little mark beside the title: an anvil
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path p;
        const float x0 = r.getX(), x1 = r.getRight(), y0 = r.getY() + 2.0f, y1 = r.getBottom() - 1.0f, cx = r.getCentreX();
        p.startNewSubPath (x0, y0 + 2.0f); p.lineTo (x0 + 5.0f, y0); p.lineTo (x1, y0); p.lineTo (x1, y0 + 4.0f);
        p.lineTo (cx + 4.0f, y0 + 4.0f); p.lineTo (cx + 3.0f, y1 - 5.0f); p.lineTo (cx + 7.0f, y1 - 5.0f); p.lineTo (cx + 7.0f, y1);
        p.lineTo (cx - 7.0f, y1); p.lineTo (cx - 7.0f, y1 - 5.0f); p.lineTo (cx - 3.0f, y1 - 5.0f); p.lineTo (cx - 4.0f, y0 + 4.0f);
        p.lineTo (x0 + 6.0f, y0 + 4.0f); p.closeSubPath();
        g.strokePath (p, juce::PathStrokeType (1.4f));
    }

    const char* const kAbout =
        "Temper is a three-band transient shaper. It splits the sound into Low, Mid and High (the crossovers are in the gear) and gives each band two dials: Attack and Sustain.\n\n"
        "How it works: for every band it compares the band's level now with its own slower average. When the level is rising faster than the average, that is an attack; when it is falling away faster, that is a sustain. "
        "Attack lifts or softens the first, Sustain lifts or shortens the second. Because it only looks at how a sound moves against itself, there is no threshold: a quiet hit and a loud one are shaped alike. "
        "Attack Time is how long a sound counts as attacking (short is the click, long takes in the body of a hit); Sustain Time is how long a decay counts as sustain. Below the Floor nothing is shaped, so a boosted sustain does not raise the noise.\n\n"
        "Level is each band's gain after shaping. SOLO under a column plays only that band (you can solo more than one). DELTA plays only what the shaper changes, which is silent when everything is flat: the quickest way to hear what a setting does. "
        "STEREO is Linked (both channels get the same gain), Dual (each channel on its own) or Mid-Side (the middle and the sides are shaped separately). MATCH keeps the output as loud as the input. Mix and Output are in the gear.\n\n"
        "Export: ARM INPUT and play something on the track (or drop a file on the card). The chip at the bottom then holds mono files to drag into your DAW or game project; EXPORT on the card picks what: Stem bands (the shaped Low, Mid and High, which add up to the plugin's sound), Stem parts (the Transient, Body and Sustain of the sound before shaping) or Variations (the shaped sound several times, each with small seeded changes to every band's Attack, Sustain and Level: Variations says how many, Variance how far they stray; NEW SEEDS in the gear gives a different set).\n\n"
        "HIT REPORT (on the card) shows the kept sound's attack time, crest factor and tail length, and per band how sharp its attack is and how far its tail falls from its body: a quick way to compare the assets of a set. SET AS TEMPLATE keeps those numbers; load another sound and MATCH sets the six Attack and Sustain dials so its attack and tail come closer to the template's (it renders the sound through the shaper about a hundred times, a few seconds): the way to make a set of hits feel alike. A and B keep two complete settings to flip between. The footer shows loudness (LUFS) and crest factor in and out.\n\n"
        "With every dial flat the sound passes untouched. On the card: the anvil throws sparks on every attack and glows while one is lifted, and the bar under a column shows the gain being applied now.";
}

juce::AudioProcessorEditor* TemperTraits::createEditor (sk::SkProcessorBase& p)
{
    temperPalette();
    return sk::rite::makeEditor<TemperEditor> (static_cast<TemperProcessor&> (p));
}

//==============================================================================
static constexpr float kArtX = 218.0f, kArtY = 12.0f, kArtS = 0.5f;   // the anvil at the top of the card (stage coordinates, scaled)
static constexpr float kCardW = 520.0f, kCardH = 420.0f;

TemperStage::TemperStage (TemperProcessor& p) : Stage (p), typed (p), ab (p) {}

void TemperStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void TemperStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    auto flip = [this] (int i) { setParam (i, param (i) > 0.5f ? 0.0f : 1.0f); };
    if (showReport && panelRect().contains (p))   // the hit report covers the card: its own buttons, and nothing else is hit
    {
        if (setTemplRect().contains (p) && onSetTemplate) onSetTemplate();
        else if (doMatchRect().contains (p) && onMatch) onMatch();
        else if (clearRect().contains (p) && onClearTemplate) onClearTemplate();
        return;
    }
    if (reportRect().contains (p)) { showReport = ! showReport; return; }
    for (int s = 0; s < 2; ++s) if (abRect (s).contains (p)) { ab.select (s); return; }
    if (deltaRect().contains (p)) { flip (pDelta); return; }
    if (matchRect().contains (p)) { flip (pMatch); return; }
    if (stemsRect().contains (p)) { setParam (pExport, (float) ((juce::roundToInt (param (pExport)) + 1) % 3)); return; }
    if (stereoRect().contains (p)) { setParam (pStereo, (float) ((juce::roundToInt (param (pStereo)) + 1) % 3)); return; }
    for (int b = 0; b < kBands; ++b)
        if (soloRect (b).contains (p)) { flip (bandParam (b, fSolo)); return; }
}

void TemperStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    if (! haveView) return;
    float act = 0.0f;
    for (int b = 0; b < kBands; ++b)
    {
        gainSm[(size_t) b] += (view.gain[(size_t) b] - gainSm[(size_t) b]) * 0.4f;
        attackSm[(size_t) b] += (view.attack[(size_t) b] - attackSm[(size_t) b]) * 0.5f;
        sustainSm[(size_t) b] += (view.sustain[(size_t) b] - sustainSm[(size_t) b]) * 0.5f;
        levelSm[(size_t) b] += (view.level[(size_t) b] - levelSm[(size_t) b]) * 0.4f;
        act = std::max (act, std::max (0.0f, gainSm[(size_t) b]) / 12.0f);
    }
    heat += (std::min (1.0f, act) - heat) * 0.2f;

    // an attack throws sparks off the anvil
    if (lastHits < 0) lastHits = view.hits;
    if (view.hits != lastHits)
    {
        lastHits = view.hits;
        const int n = 6 + (int) (18.0f * view.hitStrength);
        for (int i = 0; i < n; ++i)
        {
            auto& s = sparks[(size_t) nextSpark]; nextSpark = (nextSpark + 1) % (int) sparks.size();
            const float a = (rnd() - 0.5f) * 2.6f, sp = 50.0f + 150.0f * rnd() * (0.4f + view.hitStrength);
            s.x = kArtX + art::faceX * kArtS + (rnd() - 0.5f) * 24.0f; s.y = kArtY + art::faceY * kArtS - 2.0f;
            s.vx = std::sin (a) * sp; s.vy = -std::cos (a) * sp * 0.9f;
            s.max = s.life = 0.35f + 0.7f * rnd();
        }
    }
    for (auto& s : sparks)
        if (s.life > 0.0f) { s.life -= dt; s.x += s.vx * dt; s.y += s.vy * dt; s.vy += 320.0f * dt; s.vx *= 0.99f; }
}

void TemperStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    if (! built)
    {
        built = true;
        card = sk::card::makeCard ((int) kCardW, (int) kCardH, pal().bg, kGold);
        anvil = sk::card::stipple ((int) art::W, (int) art::H, art::makeDots());
    }
    const auto& P = pal();
    const juce::Point<float> face (kArtX + art::faceX * kArtS, kArtY + art::faceY * kArtS + 4.0f);

    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));
    glow (g, { face.x, face.y + 40.0f }, 110.0f, P.glow, 0.05f);
    if (heat > 0.01f) glow (g, face, 70.0f, kEmber, 0.08f + 0.5f * heat);
    g.drawImageTransformed (anvil, juce::AffineTransform::scale (kArtS * 0.5f).translated (kArtX, kArtY));
    if (heat > 0.01f) glow (g, { face.x, face.y - 2.0f }, 36.0f, kHot, 0.25f * heat);
    for (const auto& s : sparks)
    {
        if (s.life <= 0.0f) continue;
        const float u = s.life / s.max;
        g.setColour (kHot.interpolatedWith (kEmber, 1.0f - u).withAlpha (std::min (1.0f, u * 1.6f)));
        g.drawLine (s.x, s.y, s.x - s.vx * 0.03f, s.y - s.vy * 0.03f, 1.3f);
    }

    // the switches on the card
    auto pill = [&] (juce::Rectangle<float> r, const juce::String& text, bool on)
    {
        g.setColour (P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (on ? P.accent : kGold.withAlpha (0.55f)); g.drawRoundedRectangle (r, 3.0f, on ? 1.6f : 1.0f);
        g.setColour (on ? P.ink : P.dim); g.setFont (cinzel (8.5f).withExtraKerningFactor (0.1f));
        g.drawText (text.toUpperCase(), r, juce::Justification::centred, false);
    };
    pill (deltaRect(), "Delta listen", param (pDelta) > 0.5f);
    pill (stereoRect(), juce::String ("Stereo: ") + kStereoNames[juce::jlimit (0, 2, juce::roundToInt (param (pStereo)))], false);
    pill (stemsRect(), juce::String ("Export: ") + kExportNames[juce::jlimit (0, 2, juce::roundToInt (param (pExport)))], false);
    pill (reportRect(), "Hit report", showReport);
    pill (matchRect(), "Match level", param (pMatch) > 0.5f);
    for (int s = 0; s < 2; ++s) pill (abRect (s), juce::String (s == 0 ? "A" : "B") + (ab.filled (s) && ab.active() != s ? " ." : ""), ab.active() == s);

    // the three columns
    for (int b = 0; b < kBands; ++b)
    {
        const float cx = columnX (b);
        // the header and the crossover between this column and the next
        g.setColour (P.ink); g.setFont (cinzel (11.0f).withExtraKerningFactor (0.2f));
        g.drawText (juce::String (kBandNames[b]).toUpperCase(), juce::Rectangle<float> (cx - 60.0f, 142.0f, 120.0f, 14.0f), juce::Justification::centred, false);
        if (b < kBands - 1)
        {
            const float hz = param (b == 0 ? pXLow : pXHigh);
            g.setColour (P.dim.withAlpha (0.8f)); g.setFont (cinzel (8.0f).withExtraKerningFactor (0.1f));
            g.drawText (hz < 1000.0f ? juce::String (juce::roundToInt (hz)) + " HZ" : juce::String (hz * 0.001f, 1) + " KHZ", juce::Rectangle<float> (cx + 60.0f, 142.0f, 40.0f, 14.0f), juce::Justification::centred, false);
            g.setColour (P.line.withAlpha (0.8f)); g.drawLine (cx + 80.0f, 160.0f, cx + 80.0f, 392.0f, 0.8f);
        }
        // the gain being applied now: a bar from the middle, embers up, steel down
        const float gdb = haveView ? gainSm[(size_t) b] : 0.0f, bx = cx - 52.0f, bw = 104.0f, by = 344.0f;
        g.setColour (P.line.withAlpha (0.8f)); g.fillRect (bx, by, bw, 5.0f);
        g.setColour (P.dim.withAlpha (0.7f)); g.fillRect (bx + bw * 0.5f - 0.5f, by - 2.0f, 1.0f, 9.0f);
        const float len = juce::jlimit (-1.0f, 1.0f, gdb / 15.0f) * bw * 0.5f;
        g.setColour ((gdb >= 0.0f ? kEmber : kSteel).withAlpha (0.9f));
        if (len >= 0.0f) g.fillRect (bx + bw * 0.5f, by, len, 5.0f); else g.fillRect (bx + bw * 0.5f + len, by, -len, 5.0f);
        g.setColour (P.dim); g.setFont (mono (9.0f));
        g.drawText ((gdb >= 0.0f ? "+" : "") + juce::String (gdb, 1) + " dB", juce::Rectangle<float> (bx, by + 7.0f, bw, 12.0f), juce::Justification::centred, false);
        // two lamps: attacking, falling away
        const float la = haveView ? attackSm[(size_t) b] : 0.0f, ls = haveView ? sustainSm[(size_t) b] : 0.0f;
        glow (g, { cx - 52.0f, by - 12.0f }, 9.0f, kEmber, 0.7f * la); g.setColour (kEmber.withAlpha (0.25f + 0.75f * la)); g.fillEllipse (cx - 55.0f, by - 15.0f, 6.0f, 6.0f);
        glow (g, { cx + 52.0f, by - 12.0f }, 9.0f, kSteel, 0.7f * ls); g.setColour (kSteel.withAlpha (0.25f + 0.75f * ls)); g.fillEllipse (cx + 49.0f, by - 15.0f, 6.0f, 6.0f);
        // the solo switch
        pill (soloRect (b), "Solo", param (bandParam (b, fSolo)) > 0.5f);
    }
    if (showReport) drawReport (g);
    if (dropping)
    {
        g.setColour (P.accent.withAlpha (0.18f)); g.fillRect (12.0f, 12.0f, kCardW - 24.0f, kCardH - 24.0f);
        g.setColour (P.accent); g.drawRect (12.0f, 12.0f, kCardW - 24.0f, kCardH - 24.0f, 2.0f);
    }
}

void TemperStage::drawReport (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto r = panelRect();
    g.setColour (P.bg.withAlpha (0.96f)); g.fillRect (r);
    g.setColour (kGold.withAlpha (0.8f)); g.drawRect (r, 1.4f);
    g.setColour (P.ink); g.setFont (cinzel (12.0f).withExtraKerningFactor (0.2f));
    g.drawText ("HIT REPORT", juce::Rectangle<float> (r.getX() + 14.0f, r.getY() + 8.0f, 200.0f, 16.0f), juce::Justification::centredLeft, false);
    g.setColour (P.dim); g.setFont (mono (9.5f));
    g.drawText (soundName.isNotEmpty() ? soundName : juce::String ("no sound: ARM INPUT or drop one on the card"), juce::Rectangle<float> (r.getX() + 150.0f, r.getY() + 8.0f, r.getWidth() - 164.0f, 16.0f), juce::Justification::centredRight, false);
    if (! report.valid)
    {
        g.setColour (P.dim); g.setFont (cinzel (10.0f));
        g.drawText ("Keep a sound (ARM INPUT, or drop a file on the card) and its report appears here.", r.reduced (20.0f), juce::Justification::centred, false);
        return;
    }
    const float x0 = r.getX() + 16.0f, c1 = r.getX() + 200.0f, c2 = r.getX() + 300.0f, y0 = r.getY() + 36.0f, rh = 19.0f;
    g.setColour (P.line); g.fillRect (x0, y0 + rh - 2.0f, r.getWidth() - 32.0f, 1.0f);
    g.setColour (P.accent); g.setFont (cinzel (9.0f).withExtraKerningFactor (0.15f));
    g.drawText ("THIS SOUND", juce::Rectangle<float> (c1 - 20.0f, y0, 90.0f, rh), juce::Justification::centredRight, false);
    g.drawText (templ.valid ? "TEMPLATE" : "NO TEMPLATE", juce::Rectangle<float> (c2 - 20.0f, y0, 100.0f, rh), juce::Justification::centredRight, false);
    int row = 1;
    auto line = [&] (const juce::String& label, const juce::String& a, const juce::String& b, bool sub = false)
    {
        const float y = y0 + (float) row * rh + 2.0f; ++row;
        g.setColour (sub ? P.dim : P.ink); g.setFont (cinzel (sub ? 9.0f : 9.5f).withExtraKerningFactor (0.1f));
        g.drawText (label.toUpperCase(), juce::Rectangle<float> (x0, y, 170.0f, rh), juce::Justification::centredLeft, false);
        g.setFont (mono (10.0f)); g.setColour (P.ink);
        g.drawText (a, juce::Rectangle<float> (c1 - 20.0f, y, 90.0f, rh), juce::Justification::centredRight, false);
        g.setColour (P.accent2.withAlpha (0.8f));
        g.drawText (b, juce::Rectangle<float> (c2 - 20.0f, y, 100.0f, rh), juce::Justification::centredRight, false);
    };
    auto num = [] (double v, int d, const char* unit) { return juce::String (v, d) + " " + unit; };
    line ("Length", num (report.durationS, 2, "s"), "");
    line ("Attack time (10 to 90 %)", num (report.attackMs, 1, "ms"), templ.valid ? num (templ.attackMs, 1, "ms") : juce::String());
    line ("Crest factor", num (report.crestDb, 1, "dB"), templ.valid ? num (templ.crestDb, 1, "dB") : juce::String());
    line ("Tail (peak to -40 dB)", num (report.tailMs, 0, "ms"), templ.valid ? num (templ.tailMs, 0, "ms") : juce::String());
    for (int b = 0; b < kBands; ++b)
    {
        line (juce::String (kBandNames[b]) + " attack sharpness", num (report.attackDb[(size_t) b], 1, "dB"), templ.valid ? num (templ.attackDb[(size_t) b], 1, "dB") : juce::String(), true);
        line (juce::String (kBandNames[b]) + " tail against body", num (report.sustainDb[(size_t) b], 1, "dB"), templ.valid ? num (templ.sustainDb[(size_t) b], 1, "dB") : juce::String(), true);
    }
    auto button = [&] (juce::Rectangle<float> b, const juce::String& text, bool on)
    {
        g.setColour (P.bg); g.fillRoundedRectangle (b, 3.0f);
        g.setColour (on ? P.accent : kGold.withAlpha (0.6f)); g.drawRoundedRectangle (b, 3.0f, 1.2f);
        g.setColour (on ? P.ink : P.dim); g.setFont (cinzel (8.5f).withExtraKerningFactor (0.1f)); g.drawText (text.toUpperCase(), b, juce::Justification::centred, false);
    };
    button (setTemplRect(), "Set as template", true);
    button (doMatchRect(), matchProgress >= 0.0 ? juce::String (juce::roundToInt (matchProgress * 100.0)) + " %" : juce::String ("Match"), templ.valid);
    button (clearRect(), "Clear template", false);
    g.setColour (P.dim); g.setFont (mono (9.0f));
    g.drawFittedText (matchText.isNotEmpty() ? matchText : juce::String ("Set a sound as the template, load another and press MATCH: the six dials are set to bring its attack and tail toward the template's."),
                      juce::Rectangle<int> ((int) r.getX() + 14, (int) setTemplRect().getBottom() + 2, (int) r.getWidth() - 28, 14), juce::Justification::centredLeft, 2, 0.9f);
}

void TemperEditor::MatchJob::run()
{
    const auto res = tpr::matchToTemplate (templ, audio, sr, params, [this] (double f) { progress = f; return ! threadShouldExit(); });
    if (threadShouldExit()) return;
    juce::MessageManager::callAsync ([safe = owner, res]
    {
        if (auto* e = safe.getComponent())
        {
            if (res.ok)
            {
                for (int d = 0; d < 6; ++d)
                    if (auto* prm = e->typed.state->getParameter (e->typed.info (bandParam (d / 2, d % 2 == 0 ? fAttack : fSustain)).id))
                    {
                        const auto& in = e->typed.info (bandParam (d / 2, d % 2 == 0 ? fAttack : fSustain));
                        prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jlimit (in.lo, in.hi, res.dials[(size_t) d]))); prm->endChangeGesture();
                    }
                e->stage.matchText = "Matched: the distance to the template went from " + juce::String (res.costBefore, 1) + " to " + juce::String (res.costAfter, 1) + ". The dials are set; they are ordinary dials, so adjust them or save a preset.";
            }
            else e->stage.matchText = "Could not match (the sound or the template has no clear hit).";
            e->stage.matchProgress = -1.0;
        }
    });
}

//==============================================================================
TemperEditor::TemperEditor (TemperProcessor& p)
    : Editor (p, { "Temper", kAbout, drawMark }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Temper", [] (const sk::rite::TakeSet<TemperProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<TemperProcessor>::Out& out)
      {
          // the sound, at the plugin's rate
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int srcLen = juce::jmin ((int) s.meta[2], (int) s.audio.size());
          const int len = juce::jmax (1, (int) (srcLen / ratio));
          std::vector<float> rs ((size_t) len);
          sk::resampleSinc (s.audio.data(), srcLen, ratio, rs.data(), len);

          const int mode = juce::jlimit (0, 2, juce::roundToInt (s.params[(size_t) pExport]));
          const float gain = (float) sk::dbToLin (s.params[(size_t) pOutput]);
          const float ceil = (float) sk::dbToLin (s.params[(size_t) pCeiling]);
          auto finish = [&] (std::vector<float>& v, size_t end)
          {
              v.resize (end);
              const size_t fade = juce::jmin (end, (size_t) (0.01 * s.rate));
              for (size_t i = 0; i < fade; ++i) v[end - 1 - i] *= (float) i / (float) fade;
          };

          if (mode == exVars)
          {
              // the shaped sound, several times, each with small seeded changes to the shaping (the plugin's own output: limiter and all)
              const int count = juce::jlimit (2, 8, juce::roundToInt (s.params[(size_t) pVarCount]));
              for (int k = 0; k < count; ++k)
              {
                  const auto q = tpr::jitterParams (s.params, s.seed, k, s.params[(size_t) pVariance] * 0.01);
                  auto d = std::make_unique<Dsp>();
                  d->prepare (s.rate);
                  d->setParams (q.data());
                  const int lat = d->getLatencySamples();
                  const int N = len + lat + (int) (3.0 * s.rate);
                  std::vector<float> v; v.reserve ((size_t) (len + (int) (s.rate * 2)));
                  double o[8]; int quiet = 0;
                  for (int i = 0; i < N; ++i)
                  {
                      if ((i & 1023) == 0 && cancel.load()) return false;
                      const double x = i < len ? (double) rs[(size_t) i] : 0.0;
                      d->process (x, x, o);
                      if (i < lat) continue;
                      v.push_back ((float) o[0]);
                      if (i >= len + lat) { quiet = std::abs (o[0]) < 1.0e-5 ? quiet + 1 : 0; if (quiet > (int) (0.3 * s.rate)) break; }
                  }
                  size_t end = v.size(); while (end > 1 && std::abs (v[end - 1]) < 1.0e-4f) --end;
                  end = juce::jmin (v.size(), end + (size_t) (0.02 * s.rate));
                  finish (v, end);
                  out.labels.push_back ("Var " + juce::String (k + 1)); out.L.push_back (std::move (v));
              }
              return true;
          }

          // run a private engine in stem mode: the three shaped bands, or the three parts of the sound
          const bool parts = mode == exParts;
          auto d = std::make_unique<Dsp>();
          d->prepare (s.rate);
          d->setStemMode (true);
          d->setParams (s.params.data());
          const int lat = d->stemLatency(), base = parts ? 3 : 0;
          const int N = len + lat + (int) (4.0 * s.rate);
          std::array<std::vector<float>, 3> st;
          for (auto& v : st) v.reserve ((size_t) (len + (int) (s.rate * 2)));
          double o[8]; int quiet = 0;
          for (int i = 0; i < N; ++i)
          {
              if ((i & 1023) == 0 && cancel.load()) return false;
              const double x = i < len ? (double) rs[(size_t) i] : 0.0;
              d->process (x, x, o);
              if (i < lat) continue;
              double pk = 0.0;
              for (int k = 0; k < 3; ++k) { const double v = d->stem (base + k, 0); st[(size_t) k].push_back ((float) v); pk = juce::jmax (pk, std::abs (v)); }
              if (i >= len + lat) { quiet = pk < 1.0e-5 ? quiet + 1 : 0; if (quiet > (int) (0.3 * s.rate)) break; }
          }
          // trim the silent end together, then fade it; apply Output; keep the three in step and under the Ceiling
          size_t end = 0;
          for (auto& v : st) { size_t e = v.size(); while (e > 1 && std::abs (v[e - 1]) < 1.0e-4f) --e; end = juce::jmax (end, e); }
          end = juce::jmin (st[0].size(), end + (size_t) (0.02 * s.rate));
          float pk = 1.0e-9f;
          for (auto& v : st) { v.resize (end); for (auto& x : v) { x *= gain; pk = juce::jmax (pk, std::abs (x)); } }
          const float scale = pk > ceil ? ceil / pk : 1.0f;
          for (auto& v : st) { for (auto& x : v) x *= scale; finish (v, end); }
          static const char* const names[2][3] = { { "Low", "Mid", "High" }, { "Transient", "Body", "Sustain" } };
          for (int k = 0; k < 3; ++k) { out.labels.push_back (names[parts ? 1 : 0][k]); out.L.push_back (std::move (st[(size_t) k])); }
          return end > 1;
      })
{
    setStage (stage);

    // the dials: in each column Attack and Sustain side by side, Level under them
    for (int b = 0; b < kBands; ++b)
    {
        const float cx = TemperStage::columnX (b);
        auto place = [&] (int field, const char* label, float x, float y)
        {
            auto* n = node (bandParam (b, field), label, 0.0f);
            n->setBounds ((int) (20.0f + x - 42.0f), (int) (70.0f + y), 84, 84);
            dials[(size_t) b][(size_t) field] = n;
        };
        place (fAttack, "Attack", cx - 34.0f, 156.0f);
        place (fSustain, "Sustain", cx + 34.0f, 156.0f);
        place (fLevel, "Level", cx, 238.0f);
    }

    armButton = button ("ARM INPUT", [this] { typed.sendCommand (0); });
    armButton->setTooltip ("Arm, then play something on the track: it is recorded as your sound, and the chip below gives you its stems. Click again to cancel.");
    button ("RESET", [this] { resetShaping(); })->setTooltip ("Set every Attack, Sustain and Level back to 0.");

    chip.readyText = "DRAG BAND STEMS";
    chip.busyText = "RENDERING STEMS...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return sound.seconds() > 0.0f && set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the files into your DAW or game project: the three stems (Low, Mid, High or Transient, Body, Sustain) or the variations (EXPORT on the card). Mono files. Right-click to save a copy.");
    setDragSet (chip);

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        msg = sound.load (f, err) ? "Bound: " + f.getFileNameWithoutExtension() : err;
        msgTicks = 30;
    };
    stage.onSetTemplate = [this] { saveTemplate(); };
    stage.onMatch = [this] { startMatch(); };
    stage.onClearTemplate = [this] { typed.state->state.removeProperty ("template", nullptr); stage.templ = {}; stage.matchText = "Template cleared."; };
    {   // the template saved with the session
        const auto t = juce::StringArray::fromTokens (typed.state->state.getProperty ("template", "").toString(), ",", "");
        if (t.size() == 5 + 3 * kBands)
        {
            auto& tp = stage.templ; tp.valid = true;
            tp.durationS = t[0].getDoubleValue(); tp.attackMs = t[1].getDoubleValue(); tp.crestDb = t[2].getDoubleValue(); tp.tailMs = t[3].getDoubleValue(); tp.peakDb = t[4].getDoubleValue();
            for (int b = 0; b < kBands; ++b) { tp.attackDb[(size_t) b] = t[5 + b].getDoubleValue(); tp.sustainDb[(size_t) b] = t[5 + kBands + b].getDoubleValue(); tp.levelDb[(size_t) b] = t[5 + 2 * kBands + b].getDoubleValue(); }
        }
    }

    setting (pXLow, "Low crossover");
    setting (pXHigh, "High crossover");
    setting (pAtkTime, "Attack time");
    setting (pSusTime, "Sustain time");
    setting (pFloor, "Floor");
    setting (pStereo, "Stereo");
    setting (pDelta, "Delta listen");
    setting (pMatch, "Match level");
    setting (pMix, "Mix");
    setting (pExport, "Export");
    setting (pVarCount, "Variations");
    setting (pVariance, "Variance");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    settingsPage();
    outputSettings();
    settingButton ("NEW SEEDS", [this] { typed.reroll(); msg = "New seeds: the variations will come out differently."; msgTicks = 30; });
    settingButton ("LOAD FILE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); });
    settingButton ("FORGET SOUND", [this] { sound.forget(); });
}

void TemperEditor::resetShaping()
{
    for (int b = 0; b < kBands; ++b)
        for (int f = 0; f < 3; ++f)
            if (auto* prm = typed.state->getParameter (typed.info (bandParam (b, f)).id))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (prm->getDefaultValue());
                prm->endChangeGesture();
            }
}

TemperEditor::~TemperEditor() { if (match != nullptr) match->stopThread (3000); }

void TemperEditor::refreshReport()
{
    std::vector<float> audio, meta;
    stage.soundName = sound.hasSound() ? sound.soundName() : juce::String();
    if (! typed.readMemory (audio, meta) || meta.size() < 5 || meta[2] <= 0.0f) { stage.report = {}; return; }
    const int n = juce::jmin ((int) meta[2], (int) audio.size());
    stage.report = tpr::analyze (audio.data(), n, meta[0] > 1000.0f ? (double) meta[0] : 48000.0,
                                 typed.getParam (pXLow), typed.getParam (pXHigh), typed.getParam (pAtkTime), typed.getParam (pSusTime));
}

void TemperEditor::saveTemplate()
{
    const auto& r = stage.report;
    if (! r.valid) { stage.matchText = "There is no sound to take as the template."; return; }
    juce::StringArray t;
    t.add (juce::String (r.durationS, 4)); t.add (juce::String (r.attackMs, 4)); t.add (juce::String (r.crestDb, 4)); t.add (juce::String (r.tailMs, 4)); t.add (juce::String (r.peakDb, 4));
    for (int b = 0; b < kBands; ++b) t.add (juce::String (r.attackDb[(size_t) b], 4));
    for (int b = 0; b < kBands; ++b) t.add (juce::String (r.sustainDb[(size_t) b], 4));
    for (int b = 0; b < kBands; ++b) t.add (juce::String (r.levelDb[(size_t) b], 4));
    typed.state->state.setProperty ("template", t.joinIntoString (","), nullptr);
    stage.templ = r;
    stage.matchText = "Template set from " + (stage.soundName.isNotEmpty() ? stage.soundName : juce::String ("this sound")) + ". Load another sound and press MATCH.";
}

void TemperEditor::startMatch()
{
    if (match != nullptr && match->isThreadRunning()) { match->signalThreadShouldExit(); stage.matchText = "Stopping..."; return; }
    if (! stage.templ.valid) { stage.matchText = "Set a template first (a sound, then SET AS TEMPLATE)."; return; }
    std::vector<float> audio, meta;
    if (! typed.readMemory (audio, meta) || meta.size() < 5 || meta[2] <= 0.0f) { stage.matchText = "There is no sound to match."; return; }
    match = std::make_unique<MatchJob> (*this);
    match->templ = stage.templ;
    audio.resize ((size_t) juce::jmin ((int) meta[2], (int) audio.size()));
    match->audio = std::move (audio); match->sr = meta[0] > 1000.0f ? (double) meta[0] : 48000.0;
    match->params.resize ((size_t) typed.numParams());
    for (int i = 0; i < typed.numParams(); ++i) match->params[(size_t) i] = typed.getParam (i);
    stage.matchText = "Matching...";
    stage.matchProgress = 0.0;
    match->startThread();
}

void TemperEditor::footer (juce::String& left, juce::String& right)
{
    if (! stage.haveView) { left = "IN"; right = "OUT"; return; }
    const auto& v = stage.view;
    left = "IN " + juce::String (v.inLufs, 1) + " LUFS   CREST " + juce::String (v.inCrest, 1) + " dB";
    right = "OUT " + juce::String (v.outLufs, 1) + " LUFS   CREST " + juce::String (v.outCrest, 1) + " dB";
}

void TemperEditor::tick()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        const bool changed = sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
        if (changed || lastMemVersion < 0) { refreshReport(); lastMemVersion = v.memVersion; }
        if (match != nullptr && match->isThreadRunning()) stage.matchProgress = match->progress.load();
        armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));
        for (int b = 0; b < kBands; ++b) { dials[(size_t) b][fAttack]->lit = v.attack[(size_t) b]; dials[(size_t) b][fSustain]->lit = v.sustain[(size_t) b]; dials[(size_t) b][fAttack]->repaint(); dials[(size_t) b][fSustain]->repaint(); }
    }
    { const int m = juce::roundToInt (typed.getParam (pExport)); chip.readyText = m == exParts ? "DRAG PART STEMS" : (m == exVars ? "DRAG VARIATIONS" : "DRAG BAND STEMS"); }
    if (msgTicks > 0) --msgTicks;
}

void TemperEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    if (typed.getParam (pDelta) > 0.5f) { s = "Delta: you hear only what the shaper changes"; return; }
    if (! sound.hasSound()) { s = stage.view.recording ? juce::String ("recording...") : (stage.view.armed ? juce::String ("armed: play something on the track") : juce::String ("ARM INPUT or drop a sound for stems")); return; }
    s = sound.soundName() + " " + juce::String (sound.seconds(), 1) + " s, " + (set.busy() ? "rendering stems..." : "stems ready");
}
