#include "PlateEditor.h"
#include "PlateRender.h"
#include "SkRender.h"
#include <algorithm>
#include <cmath>

using namespace plt;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void platePalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff181b22);
        P.line = juce::Colour (0xff3a4150);
        P.ink = juce::Colour (0xffeef1f6);
        P.dim = juce::Colour (0xff9aa3b4);
        P.accent = juce::Colour (0xffb7a27a);
        P.accent2 = juce::Colour (0xfff3e6c4);
        P.glow = juce::Colour (0xffd8c28e);
    }

    // the little mark beside the title: three overlapping plates
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        for (int i = 0; i < 3; ++i)
        {
            juce::Path p;
            const float y = r.getY() + (float) i * r.getHeight() * 0.28f;
            p.addCentredArc (r.getCentreX(), y + r.getHeight() * 0.45f, r.getWidth() * 0.5f, r.getHeight() * 0.42f, 0.0f, -0.5f * kPi, 0.5f * kPi, true);
            g.strokePath (p, juce::PathStrokeType (1.6f));
        }
    }

    const char* const kAbout =
        "Plate makes the sounds of what a character wears and carries: plate armour, chainmail, leather, robes, a coin purse, chains, keys and buckles, a satchel of bottles and tools.\n\n"
        "It is built from small events. Movement (a walk, a sneak, a run, a fight, idle shifting, or a ride) makes a pulse at the Pace. Each pulse shakes loose a few contacts: a ping of the gear itself, "
        "with its own set of ringing tones, spread over a moment by Looseness. Under them a rustle layer (cloth swish, leather rub, mail shimmer, chain slide) swells with each movement, "
        "and old or leather gear adds creaks.\n\n"
        "Effort is how hard the body moves, Weight how heavy the gear is (heavy is lower and rings longer), Wear how old and rusted it is (duller, damped, creaking), Rustle the level of the layer under the contacts. "
        "Stagger makes timing, force and pitch human; Width spreads the sound across the body, and the feet alternate left and right.\n\n"
        "It moves by itself while the song plays, or when Move is on, or once per Step. With Input Hits every hit on the track is a movement, which is how you play it to a character's footsteps. "
        "Click the figure to make one movement. The same Seed and settings always make the same sound."
        "\n\nThe chip under the circle drags the sound out as files: Variations of them, Length seconds each, every one with its own seed (the same seed always makes the same file). They are rendered in the background a moment after you stop changing a setting.";
}

namespace
{
    using ExportSnap = sk::rite::ExportSet<PlateProcessor>::Snapshot;
    using ExportOut = sk::rite::ExportSet<PlateProcessor>::Out;

    PlateProcessor* gProc = nullptr;   // (the open editor's processor: the render thread reads your sounds from it)

    // the render thread: every variation, with its own seed
    bool exportJob (const ExportSnap& snap, const std::atomic<bool>& cancel, ExportOut& out)
    {
        const int n = juce::jlimit (1, 10, (int) std::lround (snap.params[(size_t) pVariations]));
        const int seed = juce::jlimit (1, 9999, (int) std::lround (snap.params[(size_t) pSeed]));
        const juce::String what = juce::String (kGears[juce::jlimit (0, kNumGears - 1, (int) std::lround (snap.params[(size_t) pGear]))]) + " "
                           + kMoves[juce::jlimit (0, kNumMoves - 1, (int) std::lround (snap.params[(size_t) pMove]))];
        out.rate = snap.rate;
        std::vector<float> memA, memM;
        if (gProc != nullptr) gProc->readMemory (memA, memM);
        for (int k = 0; k < n; ++k)
        {
            std::vector<float> L, R;
            if (! plt::renderVariation (snap.params, snap.rate, k, cancel, L, R, memA, memM)) return false;
            out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
            out.labels.push_back (what + " - seed " + juce::String (plt::variationSeed (seed, k)));
        }
        return true;
    }
}

juce::AudioProcessorEditor* PlateTraits::createEditor (sk::SkProcessorBase& p)
{
    platePalette();
    return sk::rite::makeEditor<PlateEditor> (static_cast<PlateProcessor&> (p));
}

//==============================================================================
PlateStage::PlateStage (PlateProcessor& p) : Stage (p), typed (p) {}

void PlateStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pEffort, param (pEffort) + w.deltaY * 25.0f);
}

void PlateStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    actSm += (view.act - actSm) * 0.25f;
    for (auto& f : flash) f = juce::jmax (0.0f, f - dt * 2.4f);
    for (auto& r : ripples) if (r.age >= 0.0f) { r.age += dt; if (r.age > 0.9f) r.age = -1.0f; }
    if (! haveView) return;
    if (lastPulses >= 0 && view.pulses != lastPulses)
    {
        auto& r = ripples[(size_t) rippleAt];
        rippleAt = (rippleAt + 1) % (int) ripples.size();
        r.age = 0.0f; r.side = (float) view.side; r.strength = juce::jlimit (0.2f, 1.0f, view.strength);
        for (int i = 0; i < kPlates; ++i)
        {
            const float a = kTwoPi * (float) i / (float) kPlates;
            const float s = std::sin (a);                        // + right side, - left side
            const float near = r.side > 0 ? s : -s;
            if (near > -0.1f) flash[(size_t) i] = juce::jmax (flash[(size_t) i], r.strength * juce::jlimit (0.2f, 1.0f, 0.4f + near));
        }
    }
    lastPulses = view.pulses;
}

void PlateStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();
    const float t = (float) time;
    const float R = 92.0f;

    // the rustle: a breathing halo
    glow (g, c, 80.0f + 30.0f * actSm, P.glow, 0.04f + 0.2f * actSm);
    for (int i = 0; i < 3; ++i)
    {
        const float rr = R + 12.0f + 7.0f * (float) i + 3.0f * actSm * std::sin (t * (3.0f + (float) i) + (float) i * 2.0f);
        g.setColour (P.accent.withAlpha ((0.06f + 0.22f * actSm) * (1.0f - 0.25f * (float) i)));
        g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 0.9f);
    }

    // ripples from each movement, toward the side that moved
    for (auto& r : ripples)
    {
        if (r.age < 0.0f) continue;
        const float u = r.age / 0.9f;
        const auto o = juce::Point<float> (c.x + r.side * 38.0f, c.y + 46.0f);
        const float rr = 8.0f + 100.0f * u;
        g.setColour (P.accent2.withAlpha ((1.0f - u) * 0.45f * r.strength));
        g.drawEllipse (o.x - rr, o.y - rr, rr * 2.0f, rr * 2.0f, 1.2f);
    }

    // the ring of plates
    for (int i = 0; i < kPlates; ++i)
    {
        const float a0 = kTwoPi * (float) i / (float) kPlates, a1 = kTwoPi * ((float) i + 0.82f) / (float) kPlates;
        const float f = flash[(size_t) i];
        arc (g, c, R, a0, a1, P.line.withAlpha (0.9f).interpolatedWith (P.accent2, f), 5.0f + 3.0f * f);
        if (f > 0.05f) glow (g, onCircle (c, R, 0.5f * (a0 + a1)), 14.0f, P.glow, 0.45f * f);
    }

    // ringing contacts: sparks drifting round the ring (their count is how many pings are alive)
    if (haveView)
    {
        const int n = juce::jmin (36, view.active);
        for (int i = 0; i < n; ++i)
        {
            const float a = std::fmod ((float) i * 2.399f + t * 0.35f * (i % 2 ? 1.0f : -1.0f), kTwoPi);
            const float rr = R - 14.0f - 10.0f * std::fmod ((float) i * 0.37f, 1.0f);
            const auto q = onCircle (c, rr, a);
            g.setColour (P.accent2.withAlpha (0.35f + 0.5f * std::fmod ((float) i * 0.61f + t, 1.0f)));
            g.fillEllipse (q.x - 1.5f, q.y - 1.5f, 3.0f, 3.0f);
        }
    }

    // the two feet
    for (int sd = -1; sd <= 1; sd += 2)
    {
        const bool lit = haveView && view.side == sd && view.age < 0.35f;
        const auto q = juce::Point<float> (c.x + (float) sd * 38.0f, c.y + 46.0f);
        glow (g, q, 18.0f, P.glow, lit ? 0.5f : 0.1f);
        g.setColour (lit ? P.accent2 : P.dim);
        g.fillEllipse (q.x - 5.0f, q.y - 8.0f, 10.0f, 16.0f);
    }

    // the gear and how it moves
    {
        const int gr = juce::jlimit (0, kNumGears - 1, juce::roundToInt (param (pGear)));
        const int mv = juce::jlimit (0, kNumMoves - 1, juce::roundToInt (param (pMove)));
        g.setColour (P.ink);
        g.setFont (cinzel (15.0f).withExtraKerningFactor (0.08f));
        g.drawText (juce::String (kGears[gr]).toUpperCase(), juce::Rectangle<float> (c.x - 90.0f, c.y - 30.0f, 180.0f, 20.0f), juce::Justification::centred, false);
        g.setColour (P.accent);
        g.setFont (cinzel (9.5f).withExtraKerningFactor (0.3f));
        g.drawText (juce::String (kMoves[mv]).toUpperCase(), juce::Rectangle<float> (c.x - 90.0f, c.y - 8.0f, 180.0f, 13.0f), juce::Justification::centred, false);
        g.setColour (P.dim);
        g.setFont (mono (9.0f));
        g.drawText (juce::String (juce::roundToInt (param (pPace))) + " / MIN", juce::Rectangle<float> (c.x - 90.0f, c.y + 8.0f, 180.0f, 12.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
PlateEditor::PlateEditor (PlateProcessor& p)
    : Editor (p, { "Plate", kAbout, drawMark }), typed (p), stage (p), exportSet (p, "Plate", exportJob)
{
    setStage (stage);

    static const struct { int param; const char* label; } dials[9] = {
        { pPace, "Pace" }, { pEffort, "Effort" }, { pLoose, "Looseness" }, { pWeight, "Weight" }, { pWear, "Wear" },
        { pRustle, "Rustle" }, { pStagger, "Stagger" }, { pWidth, "Width" }, { pDry, "Dry" } };
    for (int i = 0; i < 9; ++i) nodes9[(size_t) i] = node (dials[i].param, dials[i].label, 40.0f * (float) i);

    button ("STEP", [this] { typed.sendCommand (cmdStep); })->setTooltip ("Make one movement (click the figure too).");
    button ("NEXT GEAR", [this] { nextGear(); })->setTooltip ("Change what is worn or carried.");

    gProc = &p;
    setting (pGear, "Gear");
    setting (pMove, "Movement");
    setting (pTrigger, "Trigger");
    setting (pSensitivity, "Sensitivity");
    setting (pMoveOn, "Move");
    setting (pSeed, "Seed");
    setting (pVariations, "Variations");
    setting (pLength, "Length");
    setting (pSamples, "Your sounds");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
    settingButton ("LOAD CONTACTS...", [this] { loadBank (0); })->setTooltip ("Up to four recordings of the gear's hits: clinks, thuds, clanks. They replace the built-in contact sound.");
    settingButton ("LOAD RUSTLE...", [this] { loadBank (1); })->setTooltip ("Up to four recordings of cloth, mail or leather moving. Grains of them replace the built-in rustle.");
    settingButton ("LOAD CREAKS...", [this] { loadBank (2); })->setTooltip ("Up to four recordings of a creak or squeak. They replace the built-in creak.");
    settingButton ("CLEAR MY SOUNDS", [this] { clearSounds(); })->setTooltip ("Go back to the built-in sound for everything.");

    dragChip.readyText = "DRAG VARIATIONS";
    dragChip.busyText = "RENDERING...";
    dragChip.files = [this] { return exportSet.files(); };
    dragChip.busy = [this] { return exportSet.busy(); };
    dragChip.onDragged = [this] (const std::vector<juce::File>& f) { exportSet.keep (f); };
    dragChip.setTooltip ("Drag every variation (a WAV of Length seconds each, every one with its own seed) into your DAW or game project. Right-click to save copies.");
    setDragSet (dragChip);
}

PlateEditor::~PlateEditor() { gProc = nullptr; }

void PlateEditor::loadBank (int bank)
{
    chooser = std::make_unique<juce::FileChooser> ("Choose up to four sounds", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                          [this, bank] (const juce::FileChooser& fc)
                          {
                              const auto files = fc.getResults();
                              for (int i = 0; i < files.size() && i < kBankCount; ++i)
                              {
                                  juce::String err;
                                  sk::render::loadFileToSlot (typed, files[i], kBankFirst[bank] + i, Dsp::kSampleSeconds, err);
                              }
                              if (files.size() > 0) exportSet.renderNow();
                          });
}

void PlateEditor::clearSounds()
{
    for (int s = 0; s < kSampleSlots; ++s) sk::render::setMemorySlot (typed, s, {}, 48000.0, 0.0f);
    exportSet.renderNow();
}

void PlateEditor::nextGear()
{
    if (auto* prm = typed.state->getParameter (typed.info (pGear).id))
    {
        const int n = (juce::roundToInt (typed.getParam (pGear)) + 1) % kNumGears;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) n));
        prm->endChangeGesture();
    }
}

void PlateEditor::tick()
{
    exportSet.poll();
    if (stage.haveView)
    {
        nodes9[1]->lit = stage.view.act;
        nodes9[5]->lit = stage.view.act * typed.getParam (pRustle) * 0.01f;
        for (auto* n : { nodes9[1], nodes9[5] }) n->repaint();
    }
}

void PlateEditor::status (juce::String& s)
{
    if (! stage.haveView) { s = "Put it on a track and play, or click the figure"; return; }
    const int t = juce::roundToInt (typed.getParam (pTrigger));
    if (t == tHits) s = "Every hit on the track is a movement";
    else if (typed.getParam (pMoveOn) > 0.5f) s = "Moving: " + juce::String (stage.view.pulses) + " movements";
    else s = "Moves while the song plays, or press STEP";
}
