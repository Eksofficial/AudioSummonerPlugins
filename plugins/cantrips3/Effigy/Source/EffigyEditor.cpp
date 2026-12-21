#include "EffigyEditor.h"
#include <algorithm>
#include <cmath>

using namespace efg;

namespace
{
    const juce::Colour kEmber (0xffe8874a), kBone (0xffe9ddc4), kThread (0xffb0433a);

    // the material's own three colours: body, shade, light
    struct Skin { juce::Colour body, shade, light; };
    Skin skinOf (int m)
    {
        switch (m)
        {
            case matSteel: return { juce::Colour (0xff8f9bab), juce::Colour (0xff414a58), juce::Colour (0xffdfe8f4) };
            case matStone: return { juce::Colour (0xff8d8271), juce::Colour (0xff453f36), juce::Colour (0xffc9bea8) };
            case matFlesh: return { juce::Colour (0xffb4555a), juce::Colour (0xff5c2229), juce::Colour (0xffe8a09a) };
            default:       return { juce::Colour (0xffd8702c), juce::Colour (0xff6e2410), juce::Colour (0xffffd27a) };
        }
    }

    void effigyPalette()
    {
        sk::rite2::slate (kEmber, juce::Colour (0xffffd9a8), juce::Colour (0xffffb066), juce::Colour (0xff120e0d));
    }

    // the mark beside the title: a little stick doll with a pin
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        const auto m = r.getCentre();
        g.drawEllipse (m.x - 2.5f, m.y - 8.0f, 5.0f, 5.0f, 1.4f);
        g.drawLine (m.x, m.y - 3.0f, m.x, m.y + 3.0f, 1.4f);
        g.drawLine (m.x - 6.0f, m.y - 1.0f, m.x + 6.0f, m.y - 1.0f, 1.4f);
        g.drawLine (m.x, m.y + 3.0f, m.x - 4.0f, m.y + 8.0f, 1.4f);
        g.drawLine (m.x, m.y + 3.0f, m.x + 4.0f, m.y + 8.0f, 1.4f);
    }

    const char* const kAbout =
        "Effigy is a sound you perform with your mouth and hear in another body.\n\n"
        "Put it on a track with your microphone, or record a take with Arm (or drop a recording on the figure). It listens three ways. A sharp sound (T, K, B, a click) STRIKES the effigy, harder when louder, brighter for a brighter consonant. Breath and hiss (fwoosh, shhh) move AIR over it. A pitched voice (grr, hum, aaah) makes it GRIND, growl or roar, and follows your pitch.\n\n"
        "Material is what it is made of: steel, stone, flesh or fire, all synthesised. Drop up to four recordings of your own on the sockets and Samples puts them in the material's place: each hit plays the sample whose colour is nearest, and breath and voice draw grains out of the longest one, tuned to your pitch.\n\n"
        "Play hears your take again while you change things. DRAG THE TAKES gives you eight variations of it in the current material and one in each of the others. Vary sets how far apart the eight are. Size, Ring and Debris shape the body; Weight is a thump under each hit; Follow is how far it follows your pitch; Sense is how quiet a sound it hears. Vary, Mouth through, Width and Output are under the gear.\n\nA quiet room and a close microphone help: raise or lower Sense if sounds are missed or noise triggers it.";
}

juce::AudioProcessorEditor* EffigyTraits::createEditor (sk::SkProcessorBase& p)
{
    effigyPalette();
    return sk::rite2::makeEditor<EffigyEditor> (static_cast<EffigyProcessor&> (p));
}

//==============================================================================
EffigyStage::EffigyStage (EffigyProcessor& p) : typed (p)
{
    setTooltip ("Drop a mouth take on the figure. Drop your own samples on the sockets (or click one); right-click a socket to empty it.");
}

void EffigyStage::filesDropped (const juce::StringArray& files, int x, int y)
{
    dropping = false;
    juce::StringArray audio;
    for (auto& f : files) if (sk::render::isAudioFile (f)) audio.add (f);
    if (audio.isEmpty()) return;
    const int k = socketAt ({ (float) x, (float) y });
    if (k >= 0) { if (onSamples) onSamples (k, audio); }
    else if (onTake) onTake (juce::File (audio[0]));
}

void EffigyStage::mouseDown (const juce::MouseEvent& e)
{
    const int k = socketAt (e.position);
    if (k < 0) return;
    if (e.mods.isPopupMenu()) { if (onClear) onClear (k); }
    else if (onBrowse) onBrowse (k);
}

void EffigyStage::throwChips (float x, float y, int n, float force)
{
    for (auto& c : chips)
    {
        if (n <= 0) return;
        if (c.life > 0.0f) continue;
        --n;
        const float a = -3.14159f * (0.05f + 0.9f * rnd.nextFloat()), v = (1.0f + 4.5f * rnd.nextFloat()) * (0.4f + force);
        c = { x + 24.0f * (rnd.nextFloat() - 0.5f), y + 30.0f * (rnd.nextFloat() - 0.5f), std::cos (a) * v * 1.4f, std::sin (a) * v, 1.0f, 1.5f + 2.5f * rnd.nextFloat() };
    }
}

void EffigyStage::update()
{
    time += 1.0 / 30.0;
    if (typed.copyView (view)) haveView = true;
    const auto& m = view.m;
    float hit = 0.0f;
    if (haveView && m.hitCount != lastHits)
    {
        if (m.hitCount > lastHits) { hit = std::max (0.1f, m.hit); jolt = hit; throwChips (157.0f, 130.0f, (int) (5.0f + 16.0f * hit), hit); }
        lastHits = m.hitCount;
    }
    jolt *= 0.82f;
    jaw += ((haveView ? m.voice : 0.0f) - jaw) * 0.5f;
    breath += ((haveView ? m.air : 0.0f) - breath) * 0.4f;
    head = (head + 1) % (int) ribbon.size();
    ribbon[(size_t) head] = { haveView ? m.air : 0.0f, haveView ? m.voice : 0.0f, haveView ? m.pitch : 0.0f, hit, haveView ? m.colour : 0.0f };
    if (breath > 0.08f && rnd.nextFloat() < breath)
        throwChips (163.0f, 100.0f, 1, breath * 0.4f);
    for (auto& c : chips)
    {
        if (c.life <= 0.0f) continue;
        c.x += c.vx; c.y += c.vy;
        const bool fire = juce::roundToInt (param (pMaterial)) == matFire;
        c.vy += fire ? -0.18f : 0.34f;
        c.life -= 0.035f;
    }
}

// a jointed doll, 150 px tall, standing on 'foot'; each material builds its limbs its own way
void EffigyStage::drawFigure (juce::Graphics& g, juce::Point<float> foot)
{
    const int mat = juce::roundToInt (param (pMaterial));
    const Skin s = skinOf (mat);
    const float size = param (pSize) * 0.01f, k = 0.88f + 0.12f * size;
    const float t = (float) time;
    const float shake = jolt * 5.0f;
    auto P = [&] (float x, float y)
    {
        return juce::Point<float> (foot.x + x * k + shake * std::sin (t * 71.0f + y), foot.y + y * k + shake * 0.5f * std::cos (t * 57.0f + x));
    };
    auto limb = [&] (juce::Point<float> a, juce::Point<float> b, float w)
    {
        const auto d = b - a;
        const float len = std::max (1.0f, a.getDistanceFrom (b));
        const juce::Point<float> n (-d.y / len, d.x / len);
        juce::Path p;
        if (mat == matStone)
        {   // a rough block
            p.startNewSubPath (a + n * (w * 0.9f)); p.lineTo (a + d * 0.45f + n * (w * 1.15f)); p.lineTo (b + n * (w * 0.7f));
            p.lineTo (b - n * (w * 0.95f)); p.lineTo (a + d * 0.55f - n * (w * 0.75f)); p.lineTo (a - n * w); p.closeSubPath();
        }
        else if (mat == matFire)
        {   // tongues of flame rising off the limb
            p.startNewSubPath (a + n * w);
            for (int i = 0; i <= 5; ++i)
            {
                const float u = (float) i / 5.0f, flick = std::sin (t * 9.0f + u * 11.0f + a.x * 0.2f);
                p.lineTo (a + d * u + n * (w * (1.0f + 0.5f * flick)) + juce::Point<float> (0.0f, -(i % 2) * (6.0f + 6.0f * breath + 4.0f * flick)));
            }
            p.lineTo (b - n * w); p.lineTo (a - n * w); p.closeSubPath();
        }
        else
        {
            const float w2 = mat == matFlesh ? w * 0.72f : w * 0.8f, bulge = mat == matFlesh ? w * 1.25f : w * 0.95f;
            p.startNewSubPath (a + n * w);
            p.quadraticTo (a + d * 0.5f + n * bulge, b + n * w2);
            p.lineTo (b - n * w2);
            p.quadraticTo (a + d * 0.5f - n * bulge, a - n * w);
            p.closeSubPath();
        }
        g.setGradientFill (juce::ColourGradient (s.light, a.x - w, a.y - w, s.shade, b.x + w, b.y + w, false));
        g.fillPath (p);
        g.setColour (s.shade.darker (0.6f)); g.strokePath (p, juce::PathStrokeType (1.2f));
        if (mat == matSteel)
        {   // rivets at the joints
            g.setColour (s.light);
            for (auto pt : { a + d * 0.12f, a + d * 0.88f }) g.fillEllipse (pt.x - 1.8f, pt.y - 1.8f, 3.6f, 3.6f);
        }
        if (mat == matFlesh)
        {   // stitches
            g.setColour (kBone.withAlpha (0.8f));
            const auto mid = a + d * 0.5f;
            g.drawLine ({ mid - n * (w * 0.6f), mid + n * (w * 0.6f) }, 1.0f);
            for (float o : { -0.3f, 0.3f }) { const auto q = mid + n * (w * o); g.drawLine ({ q - d * (3.0f / len), q + d * (3.0f / len) }, 1.0f); }
        }
    };

    sk::rite::glow (g, P (0, -82), 70.0f + 50.0f * jolt + 25.0f * jaw, mat == matFire ? s.body : kEmber, 0.10f + 0.3f * jolt + 0.15f * jaw + (mat == matFire ? 0.12f : 0.0f));
    const float sway = 2.0f * std::sin (t * 1.3f);
    limb (P (-9, -58), P (-22, -2), 9.0f);                      // legs
    limb (P (9, -58), P (22, -2), 9.0f);
    limb (P (0, -112), P (0, -56), 19.0f);                      // body
    limb (P (-15, -106), P (-48 - sway, -68 - 10 * jolt), 7.0f); // arms
    limb (P (15, -106), P (48 + sway, -68 - 10 * jolt), 7.0f);
    // the head, and a jaw that opens with the voice
    const float open = 10.0f * jaw + 4.0f * breath;
    limb (P (0, -150), P (0, -126), 16.0f);
    limb (P (-11, -119 + open), P (11, -119 + open), 5.0f);
    const auto mouth = P (0, -123 + open * 0.5f);
    g.setColour (juce::Colour (0xff100b0a)); g.fillEllipse (mouth.x - 9.0f, mouth.y - 1.5f - open * 0.45f, 18.0f, 3.0f + open * 0.9f);
    // eyes, lit by whatever it is doing
    const float lit = juce::jlimit (0.0f, 1.0f, 0.25f + jolt + jaw * 0.7f);
    for (float x : { -7.0f, 7.0f })
    {
        const auto e = P (x, -141);
        sk::rite::glow (g, e, 9.0f, kEmber, 0.5f * lit);
        g.setColour (kBone.withAlpha (0.35f + 0.65f * lit));
        g.drawLine (e.x - 3.0f, e.y - 3.0f, e.x + 3.0f, e.y + 3.0f, 1.6f); g.drawLine (e.x + 3.0f, e.y - 3.0f, e.x - 3.0f, e.y + 3.0f, 1.6f);
    }
    // the pin through its heart
    g.setColour (kBone); g.drawLine ({ P (4, -94), P (26 + 3 * jolt, -116 - 6 * jolt) }, 1.6f);
    g.setColour (kThread); const auto pin = P (26 + 3 * jolt, -116 - 6 * jolt); g.fillEllipse (pin.x - 4.0f, pin.y - 4.0f, 8.0f, 8.0f);
}

void EffigyStage::paint (juce::Graphics& g)
{
    using sk::rite::mono;
    using sk::rite::cinzel;
    const auto& P = sk::rite::screenOrPal();
    const int mat = juce::roundToInt (param (pMaterial));
    const Skin s = skinOf (mat);
    const juce::Rectangle<float> plate = getLocalBounds().toFloat().withHeight (213.0f);

    sk::rite2::drawWell (g, getLocalBounds().toFloat());
    g.saveState();
    {
        juce::Path clip; clip.addRoundedRectangle (plate, 9.0f);
        g.reduceClipRegion (clip);

        // what it heard, newest on the right
        const float cw = plate.getWidth() / (float) ribbon.size(), base = plate.getY() + 34.0f;
        juce::Path line; bool on = false;
        for (int i = 0; i < (int) ribbon.size(); ++i)
        {
            const auto& c = ribbon[(size_t) ((head + 1 + i) % (int) ribbon.size())];
            const float x = plate.getX() + (float) i * cw;
            if (c.air > 0.03f)
            {
                const float h = 4.0f + 30.0f * c.air, cy = base - 14.0f * c.colour;
                g.setColour (kBone.withAlpha (0.10f + 0.28f * c.air)); g.fillRect (x, cy - h * 0.5f, cw, h);
            }
            if (c.voice > 0.05f && c.pitch > 30.0f)
            {
                const float y = base + 18.0f - 34.0f * juce::jlimit (0.0f, 1.0f, std::log (c.pitch / 60.0f) / std::log (8.0f));
                if (on) line.lineTo (x, y); else line.startNewSubPath (x, y);
                on = true;
            }
            else on = false;
            if (c.hit > 0.0f)
            {
                const float r = 3.0f + 7.0f * c.hit, cy = base + 14.0f - 30.0f * c.colour;
                juce::Path d; d.addQuadrilateral (x, cy - r, x + r, cy, x, cy + r, x - r, cy);
                g.setColour (kEmber); g.fillPath (d);
            }
        }
        g.setColour (kThread.brighter (0.4f)); g.strokePath (line, juce::PathStrokeType (2.2f));

        // the floor and the figure
        g.setColour (s.shade.withAlpha (0.5f)); g.fillEllipse (plate.getCentreX() - 62.0f, plate.getBottom() - 16.0f, 124.0f, 9.0f);
        drawFigure (g, { plate.getCentreX(), plate.getBottom() - 11.0f });
        for (auto& c : chips)
        {
            if (c.life <= 0.0f) continue;
            g.setColour ((mat == matFire ? s.light : mat == matFlesh ? s.body : s.light).withAlpha (juce::jlimit (0.0f, 1.0f, c.life)));
            if (mat == matFlesh || mat == matFire) g.fillEllipse (c.x, c.y, c.size * 1.4f, c.size * 1.4f);
            else g.fillRect (c.x, c.y, c.size * (mat == matSteel ? 2.2f : 1.6f), mat == matSteel ? 1.2f : c.size);
        }
    }
    g.restoreState();
    g.setFont (mono (8.5f)); g.setColour (P.dim);
    juce::String state = haveView && view.playing ? "PLAYING YOUR TAKE" : haveView && view.hasTake ? "TAKE KEPT" : "SPEAK AT IT, OR ARM A TAKE";
    if (haveView && view.recording) state = "RECORDING";
    else if (haveView && view.armed) state = "ARMED: MAKE A NOISE";
    g.drawText (state, juce::Rectangle<float> (plate.getX() + 9.0f, plate.getBottom() - 12.0f, 200.0f, 10.0f), juce::Justification::centredLeft, false);
    g.drawText (juce::String (kMaterialNames[juce::jlimit (0, kNumMaterials - 1, mat)]).toUpperCase(), juce::Rectangle<float> (plate.getRight() - 90.0f, plate.getBottom() - 12.0f, 80.0f, 10.0f), juce::Justification::centredRight, false);

    // the sockets
    const float blend = param (pSamples) * 0.01f;
    for (int i = 0; i < kSamples; ++i)
    {
        const auto r = socket (i);
        const bool full = haveView && view.sampleLen[(size_t) i] > 0, hover = dropping && dropAt == i;
        g.setColour (juce::Colour (0xff120e0d)); g.fillRoundedRectangle (r, 4.0f);
        g.setColour (hover ? kEmber : full ? kEmber.withAlpha (0.35f + 0.55f * blend) : P.line);
        g.drawRoundedRectangle (r, 4.0f, hover ? 2.0f : 1.2f);
        g.setFont (mono (8.0f));
        if (! full)
        {
            g.setColour (P.dim);
            g.drawText ("SAMPLE " + juce::String (i + 1), r.withTrimmedBottom (16.0f), juce::Justification::centred, false);
            g.setColour (P.dim.withAlpha (0.65f));
            g.drawText ("drop / click", r.withTrimmedTop (22.0f), juce::Justification::centred, false);
            continue;
        }
        const auto name = typed.state->state.getProperty ("efgName" + juce::String (i), "Sample " + juce::String (i + 1)).toString();
        g.setColour (P.ink);
        g.drawFittedText (name, r.reduced (4.0f, 3.0f).removeFromTop (26.0f).toNearestInt(), juce::Justification::centred, 2);
        g.setColour (P.dim);
        g.drawText (juce::String (view.sampleLen[(size_t) i] / juce::jmax (1.0, typed.engineSampleRate()), 2) + " s", r.reduced (5.0f, 5.0f), juce::Justification::bottomLeft, false);
        const float c = view.sampleColour[(size_t) i];
        const auto bar = juce::Rectangle<float> (r.getRight() - 33.0f, r.getBottom() - 10.0f, 28.0f, 3.0f);
        g.setColour (P.line); g.fillRect (bar);
        g.setColour (kEmber); g.fillEllipse (bar.getX() + c * (bar.getWidth() - 5.0f), bar.getY() - 1.0f, 5.0f, 5.0f);
    }
    if (dropping && dropAt < 0)
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (plate, 9.0f);
        g.setColour (P.ink); g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP A MOUTH TAKE", plate, juce::Justification::centred, false);
    }
}

//==============================================================================
EffigyEditor::EffigyEditor (EffigyProcessor& p)
    : Editor (p, { "Effigy", kAbout, drawMark }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Effigy", [] (const sk::rite::TakeSet<EffigyProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<EffigyProcessor>::Out& out)
      {
          if (s.meta.size() < 5) return false;
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int slots = juce::jmin ((int) s.meta[1], Dsp::SLOTS, (int) (s.meta.size() - 2) / 3);
          std::vector<float> take;
          std::vector<std::vector<float>> samples ((size_t) kSamples);
          size_t off = 0;
          for (int k = 0; k < slots; ++k)
          {
              const int len = juce::jmax (0, (int) s.meta[(size_t) (2 + k * 3)]);
              if (off + (size_t) len > s.audio.size()) break;
              std::vector<float> v ((size_t) (len / ratio));
              if (! v.empty()) sk::resampleSinc (s.audio.data() + off, len, ratio, v.data(), (int) v.size());
              off += (size_t) len;
              if (k == 0) take = std::move (v); else samples[(size_t) (k - 1)] = std::move (v);
          }
          if (take.size() < 256) return false;
          const int mine = juce::jlimit (0, kNumMaterials - 1, (int) std::lround (s.params[(size_t) pMaterial]));
          auto render = [&] (int material, unsigned seed, const juce::String& label)
          {
              std::vector<float> prm (s.params.begin(), s.params.begin() + kNumParams);
              prm[(size_t) pMaterial] = (float) material;
              std::vector<float> L, R;
              if (! efg::renderTake (take.data(), (int) take.size(), s.rate, prm.data(), seed, samples, L, R, &cancel)) return false;
              out.labels.push_back (label); out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
              return true;
          };
          for (int k = 0; k < 8; ++k)
              if (! render (mine, s.seed + (unsigned) k * 101u, juce::String (kMaterialNames[mine]) + " " + juce::String (k + 1))) return false;
          for (int m = 0; m < kNumMaterials; ++m)
              if (m != mine && ! render (m, s.seed, "in " + juce::String (kMaterialNames[m]))) return false;
          return true;
      })
{
    setStage (stage);

    // the cells: what the effigy is (left), how it listens and follows (right)
    using sk::rite2::Icon;
    cell (false, 0, pSize, "Size", Icon::width);
    cell (false, 1, pRing, "Ring", Icon::tail);
    cell (false, 2, pDebris, "Debris", Icon::noise);
    cell (true, 0, pWeight, "Weight", Icon::gain);
    cell (true, 1, pFollow, "Follow", Icon::wave);
    cell (true, 2, pSense, "Sense", Icon::rings);

    // the dials: the three things your mouth does
    knob (0, pHits, "Hits");
    knob (1, pVoice, "Voice");
    knob (2, pAir, "Air");

    // the switch: what it is made of; Arm and Play beside it
    segments ({ { "Steel", Icon::none }, { "Stone", Icon::none }, { "Flesh", Icon::none }, { "Fire", Icon::none } }).bindChoice (p, pMaterial);
    armPill = &actionPill ("Arm", [this] { return stage.view.armed || stage.view.recording; }, [this] { typed.sendCommand (cmdArm); },
                           "Records the next thing you do on the track as your take.");
    playPill = &actionPill ("Play", [this] { return stage.view.playing; },
                            [this] { if (sound.hasSound()) typed.sendCommand (cmdPlay); else say ("No take yet: Arm, or drop a recording on the figure"); },
                            "Plays your take through the effigy with the settings as they are.");

    // the foot: Samples, and the takes to drag out
    footRow (0, pSamples, "Samples");
    addAndMakeVisible (chip);
    chip.setBounds (30, 554, kW - 60, 30);

    chip.readyText = "DRAG THE TAKES";
    chip.busyText = "BUILDING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return sound.hasSound() && set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag out eight variations of your take in this material, and one in each of the other three. Right-click to save a copy.");

    stage.onTake = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) { say ("Take: " + f.getFileNameWithoutExtension()); typed.sendCommand (cmdPlay); }
        else say (err);
    };
    stage.onSamples = [this] (int first, const juce::StringArray& files) { loadSamples (first, files); };
    stage.onBrowse = [this] (int k) { browseSample (k); };
    stage.onClear = [this] (int k) { clearSample (k); };

    for (auto [param, label] : { std::pair<int, const char*> { pVary, "Vary takes" }, { pMouth, "Mouth through" }, { pWidth, "Width" }, { pOutput, "Output" } })
        setting (param, label);
    settingButton ("LOAD TAKE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) say (e); }); });
    settingButton ("FORGET TAKE", [this]
    {   // (only the take: the samples stay)
        sk::render::setMemorySlot (typed, 0, {}, typed.engineSampleRate(), 0.0f);
        typed.state->state.setProperty ("soundName", "", nullptr);
        sound.refresh();
    });
    settingButton ("NO SAMPLES", [this] { for (int k = 0; k < kSamples; ++k) clearSample (k); });
    enableLightMode (effigyPalette);
}

// all the files at once, into the socket they were dropped on and the ones after it
void EffigyEditor::loadSamples (int first, const juce::StringArray& files)
{
    std::vector<sk::render::SlotLoad> loads;
    juce::String err;
    int k = first;
    for (auto& path : files)
    {
        if (k >= kSamples) break;
        const juce::File f (path);
        std::vector<float> a, m;
        if (! sk::render::loadPacked (f, Dsp::kMaxSeconds, a, m, err) || m.size() < 4) { say (err); continue; }
        typed.state->state.setProperty ("efgName" + juce::String (k), f.getFileNameWithoutExtension(), nullptr);
        loads.push_back ({ k + 1, std::move (a), (double) m[0], m[3] });
        ++k;
    }
    if (loads.empty()) return;
    sk::render::setMemorySlots (typed, loads);
    say (juce::String ((int) loads.size()) + (loads.size() == 1 ? " sample in" : " samples in"));
}

void EffigyEditor::clearSample (int k)
{
    sk::render::setMemorySlots (typed, { { k + 1, {}, typed.engineSampleRate(), 0.0f } });
    typed.state->state.setProperty ("efgName" + juce::String (k), "", nullptr);
}

void EffigyEditor::browseSample (int k)
{
    chooser = std::make_unique<juce::FileChooser> ("Choose samples", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
        [this, k] (const juce::FileChooser& fc)
        {
            juce::StringArray files;
            for (auto& f : fc.getResults()) files.add (f.getFullPathName());
            if (! files.isEmpty()) loadSamples (k, files);
        });
}

void EffigyEditor::tick()
{
    stage.update();
    if (stage.haveView)
    {
        const auto& v = stage.view;
        const bool changed = sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
        const juce::String arm = v.recording ? "Rec" : v.armed ? "Armed" : "Arm", play = v.playing ? "Stop" : "Play";
        if (armPill->getButtonText() != arm) armPill->setButtonText (arm);
        if (playPill->getButtonText() != play) playPill->setButtonText (play);
    }
    chip.repaint();
    if (msgTicks > 0) --msgTicks;
}

void EffigyEditor::footer (juce::String& left, juce::String& right)
{
    int n = 0;
    for (int len : stage.view.sampleLen) if (len > 0) ++n;
    left = juce::String (kMaterialNames[juce::jlimit (0, kNumMaterials - 1, juce::roundToInt (typed.getParam (pMaterial)))]).toUpperCase()
         + "   .   " + juce::String (n) + (n == 1 ? " SAMPLE" : " SAMPLES");
    right = "NO LATENCY";
}

void EffigyEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    const auto& v = stage.view;
    if (v.recording) { s = "Recording... (it stops when you go quiet)"; return; }
    if (v.armed) { s = "Armed: make your noise on the track"; return; }
    if (! sound.hasSound()) { s = "Speak at it live, or Arm to keep a take and export it"; return; }
    s = "Take: " + sound.soundName() + "  (" + juce::String (sound.seconds(), 2) + " s)   .   " + (set.busy() ? "building the takes..." : "takes ready");
}
