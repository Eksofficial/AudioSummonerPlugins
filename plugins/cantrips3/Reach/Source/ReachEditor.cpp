#include "ReachEditor.h"
#include <algorithm>
#include <cmath>

using namespace rch;

namespace
{
    const juce::Colour kPink (0xffe0709a), kPinkDark (0xff7a2f4d), kPurple (0xffa66cff), kPurpleDark (0xff3f2a73), kCream (0xfff3e9d8);

    void reachPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = juce::Colour (0xff15141e);
        P.panel = juce::Colour (0xff1e1c2c);
        P.line = juce::Colour (0xff3b3653);
        P.ink = juce::Colour (0xfff4eefc);
        P.dim = juce::Colour (0xff9a92b5);
        P.accent = kPurple;
        P.accent2 = kPink;
        P.glow = juce::Colour (0xffe9d8ff);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    // the mark beside the title: two small squares reaching for each other
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        const auto m = r.getCentre();
        g.fillRect (m.x - 8.0f, m.y - 2.0f, 5.0f, 5.0f);
        g.fillRect (m.x + 3.0f, m.y - 2.0f, 5.0f, 5.0f);
        g.fillRect (m.x - 1.0f, m.y - 6.0f, 2.0f, 2.0f);
        g.fillRect (m.x - 1.0f, m.y + 4.0f, 2.0f, 2.0f);
    }

    unsigned hash (unsigned x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
    float hash01 (unsigned x) { return (float) (hash (x) & 0xffffff) / 16777216.0f; }

    const char* const kAbout =
        "Reach is a voice reaching for a machine.\n\n"
        "One dial, Reach, is the gap between them. At 0 you hear your voice as it is. At 100 a machine speaks in its place. In between the two reach for each other, and where the gap is smallest (around 50) a spark jumps, but only while the voice is speaking.\n\n"
        "The machine hears the voice as a picture: a spectrogram cut into pixels, and it speaks the pixels back on a pitch of its own. Bands is how many bands it hears the voice in (fewer: bigger pixels in height). Frame Hold is how long it holds each picture (more: bigger pixels in time, the voice moves in steps). Colours is how many levels each pixel can be (few: flat and posterised). The scrolling blocks behind the hands are the picture the machine sees. Machine Pitch is the buzz it speaks on, whatever pitch your voice had. Grit lowers its own sample rate and bit depth.\n\n"
        "Use it live on a track (it adds 512 samples, 10 ms, of latency, which your host compensates), or drop a line of voice on the disc and DRAG THE STEPS. DRAG THE STEPS gives you that line as your plain voice, at Reach 25, 50 and 75, as the machine, and as a sweep that starts as your voice and becomes the machine by the end of the line: for a character who turns. Reach also takes automation, so you can draw the change yourself.";
}

juce::AudioProcessorEditor* ReachTraits::createEditor (sk::SkProcessorBase& p)
{
    reachPalette();
    return sk::rite::makeEditor<ReachEditor> (static_cast<ReachProcessor&> (p));
}

//==============================================================================
ReachStage::ReachStage (ReachProcessor& p) : Stage (p), typed (p) {}

void ReachStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

void ReachStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    reachSm += (param (pReach) * 0.01f - reachSm) * 0.25f;
    sparkSm = std::max (sparkSm * 0.9f, haveView ? view.spark : 0.0f);
    levelSm += ((haveView ? view.level : 0.0f) - levelSm) * 0.3f;
}

// a hand in pixels (5 px each): pointing at (tipX, tipY), from the left (dir = 1) or the right (dir = -1)
void ReachStage::drawHand (juce::Graphics& g, float tipX, float tipY, int dir, bool robot, float glowAmt)
{
    const float u = 5.0f;
    const juce::Colour body = robot ? kPurple : kPink, shade = robot ? kPurpleDark : kPinkDark, light = robot ? juce::Colour (0xffd9c2ff) : juce::Colour (0xfff7b6cc);
    auto R = [&] (float x, float y, float w, float h, juce::Colour c)
    {
        const float x0 = dir > 0 ? tipX + x * u : tipX - (x + w) * u;
        g.setColour (c); g.fillRect (std::round (x0), std::round (tipY + y * u), w * u, h * u);
    };
    auto shape = [&] (juce::Colour c, float grow)
    {
        // index finger, palm, thumb, curled fingers, arm
        R (-9 - grow, -1 - grow, 9 + 2 * grow, 2 + 2 * grow, c);
        R (-15 - grow, -2 - grow, 7 + 2 * grow, 7 + 2 * grow, c);
        R (-13 - grow, -4 - grow, 5 + 2 * grow, 2 + 2 * grow, c);
        R (-9 - grow, -3 - grow, 3 + 2 * grow, 1 + 2 * grow, c);
        R (-8 - grow, 1 - grow, 2 + 2 * grow, 1 + 2 * grow, c); R (-8 - grow, 2 - grow, 3 + 2 * grow, 1 + 2 * grow, c); R (-8 - grow, 3 - grow, 2 + 2 * grow, 1 + 2 * grow, c);
        R (-46 - grow, 0 - grow, 32 + 2 * grow, 6 + 2 * grow, c);
    };
    // the outline is the same shape one pixel bigger, in the dark of the hand's own colour
    {
        const float grow = 0.2f;
        shape (shade, grow);
    }
    shape (body, 0.0f);
    // light along the top edge of the finger and the arm
    R (-9, -1, 9, 0.5f, light); R (-46, 0, 31, 0.5f, light);
    // shade along the underside of the arm
    R (-46, 5, 32, 1, shade);
    if (robot)
    {
        // joints: dark gaps across the finger and the arm, a glowing knuckle
        for (float x : { -3.0f, -6.0f }) R (x, -1, 0.5f, 2, shade);
        for (float x : { -20.0f, -26.0f, -32.0f, -38.0f }) R (x, 0, 0.5f, 6, shade);
        R (-8, -1, 1, 1, kPink.withAlpha (0.6f + 0.4f * glowAmt));
        R (-1, -0.5f, 1, 1, kPink.withAlpha (0.5f + 0.5f * glowAmt));
    }
    else
    {
        // knuckle lines and a cuff
        R (-9, 0, 5, 0.3f, shade);
        R (-30, -1, 1, 8, kCream.withAlpha (0.8f));
    }
}

void ReachStage::drawSpark (juce::Graphics& g, juce::Point<float> at, float amt, float zone)
{
    using namespace sk::rite;
    const double t = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const unsigned bucket = (unsigned) (t * 9.0);
    const float k = juce::jlimit (0.0f, 1.0f, std::max (amt, zone * param (pSpark) * 0.01f * 0.35f));
    if (k < 0.02f) return;
    glow (g, at, 26.0f + 30.0f * amt, kPurple, 0.12f + 0.4f * amt);
    // pixel stars: small crosses and dots in the gap
    for (int i = 0; i < 11; ++i)
    {
        const unsigned h = (unsigned) i * 7919u + bucket * 104729u;
        const float a = hash01 (h) * 6.2831853f, d = 6.0f + hash01 (h + 5u) * (14.0f + 34.0f * amt);
        const float x = std::round ((at.x + std::cos (a) * d * 1.3f) / 3.0f) * 3.0f, y = std::round ((at.y + std::sin (a) * d * 0.8f) / 3.0f) * 3.0f;
        const float life = hash01 (h + 9u);
        if (life > k * 1.6f) continue;
        g.setColour ((i & 1 ? kCream : kPurple).withAlpha (0.4f + 0.6f * life * k));
        if (i % 3 == 0) { g.fillRect (x - 3.0f, y, 9.0f, 3.0f); g.fillRect (x, y - 3.0f, 3.0f, 9.0f); }
        else g.fillRect (x, y, 3.0f, 3.0f);
    }
}

void ReachStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = sk::rite::cardOrPal();
    const juce::Rectangle<float> plate (22.0f, 16.0f, 476.0f, 208.0f);

    g.setColour (juce::Colour (0xff100f18)); g.fillRoundedRectangle (plate, 5.0f);
    g.saveState();
    juce::Path clip; clip.addRoundedRectangle (plate, 5.0f);
    g.reduceClipRegion (clip);

    // the machine's picture of the voice: blocks, newest on the right
    {
        const float cw = plate.getWidth() / (float) kCols, ch = plate.getHeight() / (float) kRows;
        for (int c = 0; c < kCols; ++c)
        {
            const int col = haveView && view.pixCount > 0 ? ((view.pixHead - (kCols - 1 - c)) % kCols + kCols) % kCols : 0;
            for (int r = 0; r < kRows; ++r)
            {
                const float lv = haveView ? (float) view.pix[(size_t) (col * kRows + r)] / 255.0f : 0.0f;
                if (lv < 0.03f) continue;
                const auto colour = kPurpleDark.interpolatedWith (kPink, juce::jlimit (0.0f, 1.0f, lv * lv * 1.2f));
                g.setColour (colour.withAlpha (0.08f + 0.55f * lv));
                g.fillRect (plate.getX() + (float) c * cw + 0.5f, plate.getBottom() - (float) (r + 1) * ch + 0.5f, cw - 1.0f, ch - 1.0f);
            }
        }
    }
    // the hands
    const float reach = reachSm, cx = plate.getCentreX(), cy = plate.getCentreY() - 8.0f;
    const float halfGap = 4.0f + (1.0f - reach) * 150.0f;
    drawHand (g, cx - halfGap, cy - 12.0f, 1, false, 0.0f);
    drawHand (g, cx + halfGap, cy + 14.0f, -1, true, sparkSm);
    drawSpark (g, { cx, cy + 1.0f }, sparkSm, 4.0f * reach * (1.0f - reach));

    // the headline: slanted, bold, purple, the last letter set apart
    {
        g.saveState();
        g.addTransform (juce::AffineTransform::shear (-0.22f, 0.0f).translated (plate.getX() + 18.0f + 0.22f * (plate.getBottom() - 52.0f), 0.0f));
        const auto f = cinzel (30.0f).boldened().withExtraKerningFactor (0.02f);
        g.setFont (f);
        const juce::String w = "REAC";
        const float y = plate.getBottom() - 56.0f;
        g.setColour (kPurple); g.drawText (w, juce::Rectangle<float> (0.0f, y, 120.0f, 36.0f), juce::Justification::centredLeft, false);
        const float wd = f.getStringWidthFloat (w);
        g.setColour (kCream); g.drawText ("H", juce::Rectangle<float> (wd + 4.0f, y + 6.0f, 40.0f, 36.0f), juce::Justification::centredLeft, false);
        g.restoreState();
    }
    g.restoreState();

    g.setColour (P.line.withAlpha (0.9f)); g.drawRoundedRectangle (plate, 5.0f, 1.2f);

    // captions in small type, as on the screen it came from
    g.setFont (mono (8.5f)); g.setColour (P.dim);
    const int mach = juce::roundToInt (100.0f * reach), hum = 100 - mach;
    g.drawText ("HUMAN " + juce::String (hum) + " %   .   MACHINE " + juce::String (mach) + " %", juce::Rectangle<float> (plate.getRight() - 230.0f, plate.getY() + 7.0f, 220.0f, 10.0f), juce::Justification::centredRight, false);
    juce::String state = haveView && view.playing ? "AUDITIONING" : (haveView && view.hasSound ? "READY" : "ARM INPUT OR DROP A VOICE");
    if (haveView && view.recording) state = "RECORDING";
    else if (haveView && view.armed) state = "ARMED: SAY SOMETHING";
    g.drawText (state, juce::Rectangle<float> (plate.getX() + 10.0f, plate.getY() + 7.0f, 220.0f, 10.0f), juce::Justification::centredLeft, false);

    // the lines under the picture lie on the window itself, so they take its ink (on parchment the screen's greys are too pale)
   #ifdef SK_GRIMOIRE_KEEP
    const auto below = sk::rite::pal().dim, spark = sk::gm::day() ? sk::rite::pal().ink : kCream;
   #else
    const auto below = P.dim, spark = kCream;
   #endif
    g.setColour (below);
    g.setFont (mono (8.0f));
    g.drawFittedText ("The machine sees this voice as " + juce::String (juce::roundToInt (param (pBands))) + " bands, " + juce::String (juce::roundToInt (param (pHold))) + " frames wide, in "
                      + juce::String (juce::roundToInt (param (pColours))) + " colours. It speaks at " + juce::String (juce::roundToInt (param (pPitch))) + " Hz.",
                      juce::Rectangle<int> (30, 236, 460, 26), juce::Justification::topLeft, 2);
    g.setColour (P.line);
    g.drawLine (30.0f, 316.0f, 498.0f, 316.0f, 0.8f);
    // a small legend, in the pixels of the picture
    {
        g.setFont (mono (8.5f));
        float x = 32.0f; const float y = 276.0f;
        auto key = [&] (juce::Colour c, const juce::String& text, bool cross)
        {
            g.setColour (c);
            if (cross) { g.fillRect (x - 1.0f, y + 4.0f, 9.0f, 3.0f); g.fillRect (x + 2.0f, y + 1.0f, 3.0f, 9.0f); }
            else g.fillRect (x, y + 2.0f, 8.0f, 8.0f);
            g.setColour (below); g.drawText (text, juce::Rectangle<float> (x + 14.0f, y, 110.0f, 12.0f), juce::Justification::centredLeft, false);
            x += 14.0f + g.getCurrentFont().getStringWidthFloat (text) + 18.0f;
        };
        key (kPink, "THE VOICE", false); key (kPurple, "THE MACHINE", false); key (spark, "THE SPARK", true);
        g.setColour (below.withAlpha (0.8f));
        const float from = juce::jmax (250.0f, x + 4.0f);   // never into the last key's words
        g.drawFittedText ("ONE BLOCK = ONE BAND FOR " + juce::String (juce::roundToInt (param (pHold))) + " FRAMES", juce::Rectangle<float> (from, y, 498.0f - from, 12.0f).toNearestInt(), juce::Justification::centredRight, 1, 0.7f);
    }
    g.setColour (P.line);
    g.drawLine (30.0f, 316.0f, 498.0f, 316.0f, 0.8f);

    if (dropping)
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (plate, 5.0f);
        g.setColour (P.ink); g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP A VOICE", plate, juce::Justification::centred, false);
    }
}

//==============================================================================
ReachEditor::ReachEditor (ReachProcessor& p)
    : Editor (p, { "Reach", kAbout, drawMark, 0, 0, {}, {}, false, 0, "a voice reaches for a machine" }), typed (p), stage (p), sound (p, Dsp::kMaxSeconds),
      set (p, "Reach", [] (const sk::rite::TakeSet<ReachProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<ReachProcessor>::Out& out)
      {
          const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
          const int srcLen = juce::jmin ((int) s.meta[2], (int) s.audio.size());
          const int len = juce::jmax (1, (int) (srcLen / ratio));
          if (len < 256) return false;
          std::vector<float> src ((size_t) len);
          sk::resampleSinc (s.audio.data(), srcLen, ratio, src.data(), len);
          const char* const names[6] = { "voice", "reach 25", "reach 50", "reach 75", "machine", "voice to machine (sweep)" };
          const float reaches[6] = { 0.0f, 25.0f, 50.0f, 75.0f, 100.0f, 0.0f };
          std::vector<std::vector<float>> L (6), R (6);
          float pk = 1.0e-9f;
          for (int k = 0; k < 6; ++k)
          {
              std::vector<float> prm (s.params.begin(), s.params.begin() + kNumParams);
              prm[(size_t) pReach] = reaches[k];
              if (! rch::renderTake (src.data(), len, s.rate, prm.data(), s.seed, k == 5, L[(size_t) k], R[(size_t) k], &cancel)) return false;
              for (size_t i = 0; i < L[(size_t) k].size(); ++i) pk = juce::jmax (pk, juce::jmax (std::abs (L[(size_t) k][i]), std::abs (R[(size_t) k][i])));
          }
          const float g = pk > 0.98f ? 0.98f / pk : 1.0f;   // one gain for all of them, so they stay at the same level beside each other
          for (int k = 0; k < 6; ++k)
          {
              for (auto& v : L[(size_t) k]) v *= g;
              for (auto& v : R[(size_t) k]) v *= g;
              out.labels.push_back (names[k]);
              out.L.push_back (std::move (L[(size_t) k])); out.R.push_back (std::move (R[(size_t) k]));
          }
          return true;
      })
{
    setStage (stage);
    sk::rite::dialsOnCard() = true;
    enableLightMode (reachPalette);   // the Light mode row, first in the settings

    auto place = [this] (int param, const char* label, float cx, float cy) { auto* n = node (param, label, 0.0f); n->setBounds ((int) (20.0f + cx - 42.0f), (int) (70.0f + cy - 42.0f), 84, 84); };
    place (pReach,   "Reach",          46.0f, 372.0f);
    place (pPitch,   "Pitch",         118.0f, 372.0f);
    place (pBands,   "Bands",         190.0f, 372.0f);
    place (pHold,    "Hold",          262.0f, 372.0f);
    place (pColours, "Colours",       334.0f, 372.0f);
    place (pGrit,    "Grit",          406.0f, 372.0f);
    place (pSpark,   "Spark",         478.0f, 372.0f);

    chip.readyText = "DRAG THE STEPS";
    chip.busyText = "BUILDING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return sound.hasSound() && set.busy(); };   // (idle with no sound: not "building")
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag out your line as the plain voice, at Reach 25, 50 and 75, as the machine, and as a sweep from the voice to the machine. Right-click to save a copy.");
    setDragSet (chip);

    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (sound.load (f, err)) { msg = "Loaded: " + f.getFileNameWithoutExtension(); typed.sendCommand (cmdPlay); }
        else msg = err;
        msgTicks = 30;
    };

    setting (pMachineLvl, "Machine level");
    setting (pOutput, "Output");
    settingButton ("LOAD FILE", [this] { sound.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); });
    settingButton ("FORGET SOUND", [this] { sound.forget(); });
}

void ReachEditor::tick()
{
    if (stage.haveView)
    {
        const auto& v = stage.view;
        const bool changed = sound.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures) sound.captured();
        lastCaptures = v.captures;
        set.poll (changed, sound.hasSound());
    }
    if (msgTicks > 0) --msgTicks;
}

void ReachEditor::footer (juce::String& left, juce::String& right)
{
    left = "REACH " + juce::String (juce::roundToInt (typed.getParam (pReach))) + " %   .   SPARK " + juce::String (juce::roundToInt (typed.getParam (pSpark))) + " %";
    right = "LATENCY 10 MS";
}

void ReachEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    const auto& v = stage.view;
    if (v.recording) { s = "Recording... (it stops when you stop speaking)"; return; }
    if (v.armed) { s = "Armed: say a line on the track"; return; }
    if (! sound.hasSound()) { s = "Works live on the track. Drop a voice on the disc (or LOAD FILE in the gear) to export the steps"; return; }
    s = "Voice: " + sound.soundName() + "  (" + juce::String (sound.seconds(), 2) + " s)   .   " + (set.busy() ? "building the steps..." : "six takes ready");
}
