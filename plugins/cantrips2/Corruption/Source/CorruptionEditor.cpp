#include "CorruptionEditor.h"
#include <algorithm>
#include <cmath>

using namespace cor;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void corruptionPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff1b1122);
        P.line = juce::Colour (0xff3d2d48);
        P.ink = juce::Colour (0xfff0e6dc);
        P.dim = juce::Colour (0xff9d8aa3);
        P.accent = juce::Colour (0xffe0452e);
        P.accent2 = juce::Colour (0xfff2e6d0);
        P.glow = juce::Colour (0xffff6a45);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    // the little eclipse beside the title
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        g.fillEllipse (r);
        g.setColour (sk::rite::pal().bg);
        g.fillEllipse (r.translated (r.getWidth() * 0.32f, -r.getHeight() * 0.1f));
    }

    const char* const kAbout =
        "Corruption takes any sound from clean to cursed in five stages. Turn the dial by dragging up and down on the eclipse (or with the wheel), "
        "and the sound passes Wither (tape wow, a sagging pitch), Whisper (a ghost voice made of its own spectrum), Rot (it crumbles), "
        "Hunger (something vast answers from below: a many-throated growl two octaves down, in a black room) and Void (the eclipse gates it, a backwards swell, a vast cavern).\n\n"
        "The dials on the ring set how hard each stage hits when the dial reaches it; Clean Bleed keeps some of the clean sound at the end.\n\n"
        "It works live on the track, and you can also drop a sound file on the eclipse to hear it through the corruption (PLAY SOUND in the settings plays it again). "
        "In the background it renders the sound at every stage (Clean, I to V), level-matched, and the dial's own setting: drag them out of the chip "
        "into your DAW or your game's project, and crossfade them with a game variable.";
}

juce::AudioProcessorEditor* CorruptionTraits::createEditor (sk::SkProcessorBase& p)
{
    corruptionPalette();
    return sk::rite::makeEditor<CorruptionEditor> (static_cast<CorruptionProcessor&> (p));
}

//==============================================================================
CorruptionStage::CorruptionStage (CorruptionProcessor& p) : Stage (p), typed (p)
{
    juce::Random rnd (31);
    for (int i = 0; i < 30; ++i) dust.push_back ({ rnd.nextFloat() * kTwoPi, 96.0f + rnd.nextFloat() * 36.0f, (0.15f + rnd.nextFloat() * 0.4f) * (rnd.nextBool() ? 1.0f : -1.0f), rnd.nextFloat() * kTwoPi });
}

bool CorruptionStage::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void CorruptionStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void CorruptionStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    const float k = 0.2f;
    sSm += (view.s / (float) kStages - sSm) * k;
    levelSm += (view.level - levelSm) * 0.35f;
    for (size_t i = 0; i < wSm.size(); ++i)
    {
        wSm[i] += (view.w[i] - wSm[i]) * 0.2f;
        actSm[i] += (view.act[i] - actSm[i]) * 0.35f;
    }
    static juce::Random rnd (17);
    const auto c = centre();

    // rot: crumbs fall from the corona
    if (wSm[2] > 0.04f && rnd.nextFloat() < 0.25f + 0.7f * wSm[2] * (0.4f + actSm[2]))
    {
        const float a = rnd.nextFloat() * kTwoPi;
        const auto p = sk::rite::onCircle (c, 80.0f, a);
        crumbs.push_back ({ p.x, p.y, (rnd.nextFloat() - 0.5f) * 0.6f, 0.2f + rnd.nextFloat() * 0.5f, 1.0f });
    }
    for (auto& cr : crumbs) { cr.x += cr.vx; cr.y += cr.vy; cr.vy += 0.12f; cr.life -= dt * 0.8f; }
    crumbs.erase (std::remove_if (crumbs.begin(), crumbs.end(), [] (const Crumb& cr) { return cr.life <= 0.0f; }), crumbs.end());
    if (crumbs.size() > 120) crumbs.erase (crumbs.begin(), crumbs.begin() + 20);

    // void: ripples out of the dark
    ripT += dt;
    if (wSm[4] > 0.05f && ripT > 1.9f - 1.0f * wSm[4]) { ripT = 0.0f; ripples.push_back ({ 62.0f, 0.5f * wSm[4] }); }
    for (auto& r : ripples) { r.r += 1.7f; r.a *= 0.985f; }
    ripples.erase (std::remove_if (ripples.begin(), ripples.end(), [] (const Ripple& r) { return r.r > 188.0f || r.a < 0.01f; }), ripples.end());

    for (auto& d : dust) d.a += d.speed * dt * (0.4f + 0.8f * wSm[1]);
}

void CorruptionStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = cardOrPal();   // (light mode: the stage sits on a dark card)
    const auto c = centre();
    const float t = (float) time;
    const float cn = juce::jlimit (0.0f, 1.0f, sSm);   // 0..1
    const float Re = 62.0f;
    const auto bone = P.accent2;
    const auto sick = juce::Colour (0xff9a7a4a);

    // the deep behind everything: the void's ripples
    for (const auto& r : ripples)
    {
        g.setColour (P.accent2.withAlpha (r.a * (1.0f - r.r / 190.0f)));
        g.drawEllipse (c.x - r.r, c.y - r.r, r.r * 2.0f, r.r * 2.0f, 1.0f);
    }

    // hunger: things drawn inward in spirals
    if (wSm[3] > 0.03f)
    {
        for (int i = 0; i < 36; ++i)
        {
            const float u = std::fmod (t * (0.12f + 0.08f * (float) (i % 5)) + (float) i * 0.173f, 1.0f);
            const float r = 142.0f * (1.0f - u) + 24.0f * u;
            const float a = (float) i * 0.7f + u * 5.0f * (1.0f + wSm[3]);
            const auto p = onCircle (c, r, a);
            const float al = wSm[3] * (0.2f + 0.8f * actSm[3]) * std::sin (u * kPi);
            g.setColour (P.accent.withAlpha (juce::jlimit (0.0f, 1.0f, al)));
            g.fillEllipse (p.x - 1.4f, p.y - 1.4f, 2.8f, 2.8f);
        }
    }

    // the sun, and the dark disc that eats it
    const float e = juce::jlimit (0.0f, 1.0f, cn / 0.84f);
    const float ease = e * e * (3.0f - 2.0f * e);
    const auto sunCol = bone.interpolatedWith (sick, juce::jlimit (0.0f, 1.0f, wSm[0] * 0.8f));
    glow (g, c, Re * 2.4f, P.glow, (0.30f - 0.2f * ease) + 0.25f * levelSm);
    g.setGradientFill (juce::ColourGradient (sunCol, c.x - Re * 0.3f, c.y - Re * 0.3f, sunCol.darker (0.55f), c.x + Re, c.y + Re, true));
    g.fillEllipse (c.x - Re, c.y - Re, Re * 2.0f, Re * 2.0f);
    const float dx = -Re * 2.35f * (1.0f - ease) + (cn > 0.84f ? 2.0f * std::sin (t * 2.0f) * (cn - 0.84f) * 6.0f : 0.0f);
    const float dy = -Re * 0.35f * (1.0f - ease);
    const juce::Point<float> dc (c.x + dx, c.y + dy);
    const float discA = juce::jlimit (0.0f, 1.0f, ease * 3.0f);   // it fades in as it comes: waiting beside the nodes it would read as a stray black circle
    g.setColour (juce::Colour (0xff050307).withAlpha (discA));
    g.fillEllipse (dc.x - Re * 1.03f, dc.y - Re * 1.03f, Re * 2.06f, Re * 2.06f);
    g.setColour (P.accent.withAlpha ((0.35f + 0.5f * ease) * discA));
    g.drawEllipse (dc.x - Re * 1.03f, dc.y - Re * 1.03f, Re * 2.06f, Re * 2.06f, 1.2f);

    // the corona: the logo's wavy ring, turned into a thing that breathes with the sound
    {
        const float Rc = Re * 1.2f;
        const float calm = 1.0f - wSm[0] * 0.5f;
        const float A = (1.5f + 13.0f * levelSm) * calm + 9.0f * wSm[3] + 16.0f * wSm[4] + 3.0f * cn;
        juce::Path ring;
        const int N = 220;
        for (int i = 0; i <= N; ++i)
        {
            const float a = kTwoPi * (float) i / (float) N;
            const float w = std::sin (a * 7.0f + t * 1.3f) * 0.5f + std::sin (a * 13.0f - t * 2.1f) * 0.3f + std::sin (a * 23.0f + t * 3.7f) * 0.2f;
            const float spike = wSm[4] > 0.05f ? std::pow (std::abs (std::sin (a * 9.0f + t * 0.7f)), 6.0f) * 22.0f * wSm[4] : 0.0f;
            const auto p = onCircle (c, Rc + A * w + spike, a);
            if (i == 0) ring.startNewSubPath (p); else ring.lineTo (p);
        }
        ring.closeSubPath();
        const auto col = bone.interpolatedWith (P.accent, juce::jlimit (0.0f, 1.0f, cn * 1.4f)).interpolatedWith (sick, wSm[0] * 0.4f);
        g.setColour (col.withAlpha (0.18f + 0.12f * levelSm));
        g.strokePath (ring, juce::PathStrokeType (5.0f));
        g.setColour (col.withAlpha (0.55f + 0.4f * ease));
        g.strokePath (ring, juce::PathStrokeType (1.5f));
    }

    // whisper: breath orbiting the sun
    if (wSm[1] > 0.03f)
        for (const auto& d : dust)
        {
            const auto p = onCircle (c, d.r + 6.0f * std::sin (t * 0.8f + d.ph), d.a);
            const float al = wSm[1] * (0.25f + 0.75f * actSm[1]) * (0.5f + 0.5f * std::sin (t * 2.0f + d.ph));
            glow (g, p, 6.0f, bone, al * 0.5f);
            g.setColour (bone.withAlpha (juce::jlimit (0.0f, 1.0f, al)));
            g.fillEllipse (p.x - 1.2f, p.y - 1.2f, 2.4f, 2.4f);
        }

    // rot: crumbs
    for (const auto& cr : crumbs)
    {
        g.setColour (P.accent.withAlpha (0.8f * cr.life));
        g.fillRect (cr.x - 1.2f, cr.y - 1.2f, 2.4f, 2.4f);
    }

    // the path through the five stages, lit as the dial passes them
    {
        const float R = 164.0f;
        arc (g, c, R, 0.0f, kTwoPi, P.line.withAlpha (0.55f), 1.0f);
        arc (g, c, R, 0.0f, kTwoPi * cn, P.accent.withAlpha (0.35f), 5.0f);
        arc (g, c, R, 0.0f, kTwoPi * cn, P.accent, 1.8f);
        const auto tip = onCircle (c, R, kTwoPi * cn);
        glow (g, tip, 12.0f, P.glow, 0.8f);
        g.setColour (P.accent2);
        g.fillEllipse (tip.x - 3.0f, tip.y - 3.0f, 6.0f, 6.0f);
        for (int k = 0; k <= kStages; ++k)
        {
            const float a = kTwoPi * (float) k / (float) kStages;
            const auto p = onCircle (c, R, a);
            const bool passed = cn * (float) kStages >= (float) k - 0.01f;
            g.setColour (passed ? P.accent2 : P.line);
            g.fillEllipse (p.x - 2.0f, p.y - 2.0f, 4.0f, 4.0f);
        }
    }

    // a lighthouse tick on the outer ring that sweeps once per play
    if (view.playing)
    {
        const float a = std::fmod (t * 0.9f, 1.0f) * kTwoPi;
        glow (g, onCircle (c, kRing + 22.0f, a), 10.0f, P.glow, 0.7f);
    }

    // recording ring
    if (view.recording)
        arc (g, c, Re + 16.0f, 0.0f, kTwoPi * juce::jlimit (0.02f, 1.0f, view.recProgress), P.accent2, 2.5f);
    else if (view.armed)
    {
        const float a = 0.4f + 0.4f * std::sin (t * 4.0f);
        g.setColour (P.accent.withAlpha (a));
        g.drawEllipse (c.x - Re - 16.0f, c.y - Re - 16.0f, (Re + 16.0f) * 2.0f, (Re + 16.0f) * 2.0f, 1.6f);
    }

    // readout under the sun
    g.setColour (P.ink);
    g.setFont (cinzel (20.0f).withExtraKerningFactor (0.08f));
    g.drawText (juce::String (juce::roundToInt (param (pCorruption))) + " %", juce::Rectangle<float> (c.x - 60.0f, c.y + 78.0f, 120.0f, 24.0f), juce::Justification::centred, false);
    const int stageNow = juce::jlimit (0, kStages, juce::roundToInt (cn * (float) kStages));
    g.setColour (P.accent);
    g.setFont (cinzel (10.5f).withExtraKerningFactor (0.3f));
    g.drawText (juce::String (kStageNames[stageNow]).toUpperCase(), juce::Rectangle<float> (c.x - 80.0f, c.y + 100.0f, 160.0f, 14.0f), juce::Justification::centred, false);
    if (dropping)
    {
        g.setColour (P.accent.withAlpha (0.18f));
        g.fillEllipse (c.x - 150.0f, c.y - 150.0f, 300.0f, 300.0f);
        g.setColour (P.accent2);
        g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP TO FEED THE ECLIPSE", juce::Rectangle<float> (c.x - 150.0f, c.y - 10.0f, 300.0f, 20.0f), juce::Justification::centred, false);
    }
}

void CorruptionStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    const auto c = centre();
    if (std::hypot (p.x - c.x, p.y - c.y) < 135.0f)
    {
        dragging = true;
        startY = p.y;
        dragBegin (pCorruption);
    }
}

void CorruptionStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&)
{
    if (dragging) dragSet (dragStartValue - (p.y - startY) / 2.6f);
}

void CorruptionStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pCorruption, param (pCorruption) + w.deltaY * 25.0f);
}

//==============================================================================
StageSet::StageSet (CorruptionProcessor& p) : proc (p) { refresh(); }

StageSet::~StageSet()
{
    renderer.stop();
    const juce::ScopedLock sl (session->lock);
    for (auto& path : session->written)
        if (! session->kept.contains (path)) juce::File (path).deleteFile();
}

void StageSet::refresh()
{
    std::vector<float> a, m;
    proc.readMemory (a, m);
    hasOwn = m.size() >= 5 && m[2] > 0.0f;
    secs = hasOwn && m[0] > 0.0f ? m[2] / m[0] : 0.0;
    peaks = hasOwn ? sk::render::waveformPeaks (a, m, 96) : std::vector<float>();
}

juce::String StageSet::soundName() const
{
    const auto n = proc.state->state.getProperty ("soundName", "").toString();
    return hasOwn ? (n.isNotEmpty() ? n : juce::String ("Your sound")) : juce::String();
}

void StageSet::captured()
{
    proc.state->state.setProperty ("soundName", "Recorded from input", nullptr);
    refresh();
    dirty = true;
}

bool StageSet::load (const juce::File& f, juce::String& error)
{
    if (! sk::render::loadFileToSlot (proc, f, 0, Dsp::kMaxSeconds, error, true)) return false;
    proc.state->state.setProperty ("soundName", f.getFileNameWithoutExtension(), nullptr);
    refresh();
    dirty = true;
    return true;
}

void StageSet::forget()
{
    proc.loadMemory ({}, { (float) proc.engineSampleRate(), 1.0f, 0.0f, 0.0f, 0.0f });
    proc.state->state.setProperty ("soundName", "", nullptr);
    refresh();
    dirty = true;
}

void StageSet::browse (std::function<void (const juce::String&)> done)
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a sound", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, done] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            juce::String err;
            load (f, err);
            if (done) done (err);
        });
}

std::vector<juce::File> StageSet::files() const
{
    const juce::ScopedLock sl (session->lock);
    return session->latest;
}

void StageSet::keep (const std::vector<juce::File>& f)
{
    const juce::ScopedLock sl (session->lock);
    for (auto& x : f) session->kept.addIfNotAlreadyThere (x.getFullPathName());
}

juce::uint64 StageSet::hash() const
{
    juce::uint64 h = 1469598103934665603ull;
    auto mixIn = [&h] (const void* data, size_t n)
    {
        auto* b = static_cast<const unsigned char*> (data);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    };
    for (int i = 0; i < proc.numParams(); ++i) { const float v = proc.getParam (i); mixIn (&v, sizeof v); }
    const unsigned int sd = proc.currentSeed();
    mixIn (&sd, sizeof sd);
    const double r = proc.engineSampleRate();
    mixIn (&r, sizeof r);
    return h;
}

void StageSet::poll (int memVersion)
{
    if (memVersion != lastMem) { lastMem = memVersion; refresh(); dirty = true; }
    const auto h = hash();
    if (h != lastHash) { lastHash = h; dirty = true; quiet = 0; }
    else ++quiet;
    if (dirty && quiet > 4)   // a moment after the last change
    {
        dirty = false;
        request();
    }
}

void StageSet::request()
{
    std::vector<float> a, m;
    proc.readMemory (a, m);
    if (! (m.size() >= 5 && m[2] > 0.0f)) return;
    std::vector<float> params ((size_t) proc.numParams());
    for (int i = 0; i < proc.numParams(); ++i) params[(size_t) i] = proc.getParam (i);
    const unsigned int sd = proc.currentSeed();
    const double rate = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
    const auto folder = sk::render::renderFolder ("Corruption");
    const auto base = juce::File::createLegalFileName ("Corruption - " + soundName() + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderCount));
    auto sess = session;
    renderer.request ([params, a, m, sd, rate, folder, base, sess] (juce::File& out, const std::atomic<bool>& cancel)
    {
        constexpr int kFiles = kStages + 2;   // Clean, five stages, and the dial as it is now
        std::vector<std::vector<float>> Ls, Rs;
        for (int k = 0; k < kFiles; ++k)
        {
            auto p2 = params;
            if (k <= kStages) p2[(size_t) pCorruption] = (float) k * 20.0f;
            std::vector<float> L, R;
            if (! sk::render::renderOneShot<Dsp> (p2, sd, rate, a, m, cmdPlay, 30.0, cancel, L, R)) return false;
            Ls.push_back (std::move (L)); Rs.push_back (std::move (R));
        }
        // the stages come out at the loudness of the clean sound, so they crossfade evenly
        auto rms = [] (const std::vector<float>& L, const std::vector<float>& R)
        {
            double s = 0.0;
            for (size_t i = 0; i < L.size(); ++i) s += (double) L[i] * L[i] + (double) R[i] * R[i];
            return std::sqrt (s / (double) juce::jmax<size_t> (1, L.size() * 2));
        };
        const double ref = rms (Ls[0], Rs[0]);
        for (int k = 1; k <= kStages; ++k)
        {
            double g = ref / juce::jmax (1.0e-9, rms (Ls[(size_t) k], Rs[(size_t) k]));
            g = juce::jlimit (0.25, 4.0, g);
            float pk = 1.0e-6f;
            for (size_t i = 0; i < Ls[(size_t) k].size(); ++i) pk = juce::jmax (pk, std::abs (Ls[(size_t) k][i]), std::abs (Rs[(size_t) k][i]));
            g = juce::jmin (g, 0.97 / (double) pk);
            for (auto& v : Ls[(size_t) k]) v = (float) (v * g);
            for (auto& v : Rs[(size_t) k]) v = (float) (v * g);
        }
        std::vector<juce::File> files;
        for (int k = 0; k < kFiles; ++k)
        {
            const juce::String label = k <= kStages ? juce::String (k) + " " + kStageNames[k]
                                                     : "Dial " + juce::String (juce::roundToInt (params[(size_t) pCorruption])) + "pct";
            files.push_back (folder.getChildFile (base + " - " + label + ".wav"));
            if (! sk::render::writeWav (files.back(), Ls[(size_t) k], Rs[(size_t) k], rate)) return false;
        }
        out = files[0];
        const juce::ScopedLock sl (sess->lock);
        for (auto& f : files) sess->written.add (f.getFullPathName());
        sess->latest = files;
        // while open, keep only the newest few sets that never went to the DAW
        while (sess->written.size() > kFiles * 3)
        {
            const auto old = sess->written[0];
            if (! sess->kept.contains (old)) juce::File (old).deleteFile();
            sess->written.remove (0);
        }
        return true;
    });
}

//==============================================================================
CorruptionEditor::CorruptionEditor (CorruptionProcessor& p)
    : Editor (p, { "Corruption", kAbout, drawMark, 0, 0, {}, {}, false, 0, "from clean to cursed", 280.0f, 272.0f, 196.0f }), typed (p), stage (p), set (p)
{
    setStage (stage);

    // the five stages stand on the ring at 72 degrees each; Clean Bleed at the bottom
    static const char* const names[kStages] = { "Wither", "Whisper", "Rot", "Hunger", "Void" };
    static const float degrees[kStages] = { 72.0f, 144.0f, 216.0f, 288.0f, 0.0f };
    for (int k = 0; k < kStages; ++k) stageNodes[(size_t) k] = node (pWither + k, names[k], degrees[k]);
    node (pBleed, "Clean Bleed", 180.0f, 172.0f);

    chip.readyText = "DRAG THE STAGES";
    chip.busyText = "BINDING STAGES...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the sound at every stage (Clean, I to V) and as the dial is now, level-matched, into your DAW or game project. Right-click to save copies.");
    setDragSet (chip);

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (set.load (f, err)) { msg = "Bound: " + f.getFileNameWithoutExtension(); typed.sendCommand (cmdPlay); }
        else msg = err;
        msgTicks = 30;
    };

    sk::rite::dialsOnCard() = true;
    enableLightMode (corruptionPalette);   // the Light mode row, first in the settings
    setting (pDelta, "Delta Solo");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
    settingButton ("PLAY SOUND", [this] { typed.sendCommand (cmdPlay); })->setTooltip ("Play the bound sound through the corruption again.");
    settingButton ("LOAD FILE", [this] { set.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); });
    settingButton ("FORGET SOUND", [this] { set.forget(); });
}

void CorruptionEditor::tick()
{
    const auto& v = stage.view;
    if (stage.haveView)
    {
        set.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) set.captured();
        lastCaptures = v.captures;
        for (int k = 0; k < kStages; ++k)
        {
            stageNodes[(size_t) k]->lit = juce::jlimit (0.0f, 1.0f, v.act[(size_t) k] * 1.2f + 0.5f * v.w[(size_t) k]);
            stageNodes[(size_t) k]->repaint();
        }
    }
    if (msgTicks > 0) --msgTicks;
}

void CorruptionEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    if (! set.hasSound()) { s = (stage.view.recording ? juce::String ("Recording...") : juce::String ("Drop a sound on the eclipse")) + "   .   it still corrupts the track live"; return; }
    s = "Sound: " + set.soundName() + "  (" + juce::String (set.seconds(), 2) + " s)   .   " + (set.busy() ? "binding the stages..." : "stages ready");
}
