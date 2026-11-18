#include "BehemothEditor.h"

using namespace bhm;
using sk::cantrip::rgb;

namespace
{
    void behemothPalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff17121c); P.edge = juce::Colour (0xff463a56); P.gold = juce::Colour (0xffd8a247);
        P.ink = juce::Colour (0xffeee6d8); P.dim = juce::Colour (0xff9a8fa8); P.well = juce::Colour (0xff0d0a11);
        P.btn = juce::Colour (0xff8a3a2a); P.btnInk = juce::Colour (0xfffff0d8);
    }

    uint32_t mixc (uint32_t a, uint32_t b, float t)
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        auto ch = [&] (int s) { return (uint32_t) std::lround ((float) ((a >> s) & 255u) * (1.0f - t) + (float) ((b >> s) & 255u) * t); };
        return 0xff000000u | (ch (16) << 16) | (ch (8) << 8) | ch (0);
    }

    uint32_t hash2 (int x, int y) { uint32_t h = (uint32_t) x * 73856093u ^ (uint32_t) y * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; return h ^ (h >> 15); }
}

juce::AudioProcessorEditor* BehemothTraits::createEditor (sk::SkProcessorBase& p)
{
    behemothPalette();
    return sk::cantrip::makeEditor<BehemothEditor> (static_cast<BehemothProcessor&> (p));
}

//==============================================================================
BehemothScene::BehemothScene (BehemothProcessor& p) : Scene (p), typed (p)
{
    for (int x = 0; x < W; ++x)   // the ridge: a few slow hills
        ridge[(size_t) x] = 78 + (int) std::lround (6.0 * std::sin (x * 0.045 + 1.0) + 4.0 * std::sin (x * 0.13 + 2.0) + 2.0 * std::sin (x * 0.31));
}

void BehemothScene::update (float dt)
{
    haveView = typed.copyView (view) || haveView;
    clock += dt;
    const float g = haveView ? juce::jlimit (0.0f, 1.0f, view.genLevel) : 0.0f;
    const float i = haveView ? juce::jlimit (0.0f, 1.0f, view.inLevel) : 0.0f;
    level += (g - level) * (g > level ? 0.6f : juce::jmin (1.0f, dt * 2.5f));
    inLevel += (i - inLevel) * (i > inLevel ? 0.6f : juce::jmin (1.0f, dt * 3.0f));
    shake = juce::jmax (shake * (1.0f - juce::jmin (1.0f, dt * 4.0f)), level);

    // dust off the ridge when the weight hits
    const int n = (int) std::floor (level * level * 90.0f * dt + rnd.nextFloat());
    for (int k = 0; k < n && dust.size() < 160; ++k)
    {
        const int x = rnd.nextInt (W);
        dust.push_back ({ (float) x, (float) ridge[(size_t) x], (rnd.nextFloat() - 0.5f) * 10.0f, -8.0f - rnd.nextFloat() * 26.0f * level, 0.6f + rnd.nextFloat() * 0.8f });
    }
    for (auto& d : dust) { d.x += d.vx * dt; d.y += d.vy * dt; d.vy += 40.0f * dt; d.life -= dt; }
    dust.erase (std::remove_if (dust.begin(), dust.end(), [] (const Dust& d) { return d.life <= 0.0f || d.y > 100.0f; }), dust.end());
}

void BehemothScene::render (sk::cantrip::Pix& px)
{
    const float lv = juce::jlimit (0.0f, 1.0f, level * 1.6f);
    const int sh = (int) std::lround (std::sin (clock * 53.0f) * shake * 2.4f);   // (the whole picture shakes)

    for (int y = 0; y < H; ++y)   // sky, dim violet to a warm horizon that wakes with the weight
    {
        const float t = (float) y / 90.0f;
        const uint32_t c = mixc (mixc (0x0c0a16, 0x2c1a34, t), 0x6a2a24, lv * 0.5f * t * t);
        for (int x = 0; x < W; ++x) px.set (x, y, c);
    }
    for (int k = 0; k < 40; ++k)   // stars
    {
        const uint32_t h = hash2 (k, 7);
        const int x = (int) (h % (uint32_t) W), y = (int) ((h >> 9) % 54u);
        px.set (x, y, mixc (0x4a4660, 0xc8c0e0, (float) ((h >> 20) & 7u) / 7.0f));
    }

    // the giant, behind the ridge: a horned head, eyes burning with the weight
    const int cx = 112 + sh, top = 30;
    for (int y = top; y < 90; ++y)
    {
        const float t = (float) (y - top) / 60.0f;
        const float half = 8.0f + 38.0f * std::sin (juce::jmin (1.0f, t * 1.15f) * juce::MathConstants<float>::halfPi) * (t < 0.55f ? 1.0f : 1.0f - (t - 0.55f) * 0.9f);
        for (int x = (int) (cx - half); x <= (int) (cx + half); ++x)
        {
            const float e = std::abs ((float) x - (float) cx) / half;
            px.set (x, y, mixc (0x0f0b14, 0x24162c, (1.0f - e) * 0.5f + (hash2 (x, y) & 3u) * 0.03f));
        }
    }
    for (int k = 0; k < 26; ++k)   // horns
        for (int s = -1; s <= 1; s += 2)
        {
            const float f = (float) k / 26.0f;
            const int hx = cx + s * (int) (34.0f + f * 22.0f), hy = (int) (top + 6.0f - f * 26.0f + f * f * 10.0f);
            px.rect (hx, hy, 3 - (k > 18 ? 1 : 0), 2, rgb (0x181020));
        }
    const float eyeGlow = 0.12f + 0.88f * lv;
    for (int s = -1; s <= 1; s += 2)
    {
        const int ex = cx + s * 15, ey = top + 24;
        px.blendRect (ex - 5, ey - 3, 11, 7, juce::Colour (0xffff6a2a), 0.22f * eyeGlow);
        px.rect (ex - 3, ey - 1, 6, 3, mixc (0x3a1a14, 0xffb04a, eyeGlow));
        px.rect (ex - 1, ey, 2, 1, mixc (0x3a1a14, 0xfff4c0, eyeGlow));
    }

    // the ridge in front, and the ground below it, which shakes
    for (int x = 0; x < W; ++x)
    {
        const int r = ridge[(size_t) x] + (int) std::lround (std::sin (x * 0.7f + clock * 46.0f) * shake * 1.6f);
        for (int y = juce::jmax (0, r); y < H; ++y)
        {
            const float depth = (float) (y - r) / 40.0f;
            const uint32_t h = hash2 (x, y);
            uint32_t c = mixc (0x1d1520, 0x0a070c, depth);
            if (y > 100) c = mixc (c, 0x2a1d1a, ((h & 7u) == 0u) ? 0.5f : 0.1f);
            px.set (x, y, c);
        }
        px.set (x, juce::jmax (0, r), mixc (0x3a2a46, 0x8a4a34, lv * 0.7f));
    }
    // cracks glowing under the ridge as the weight builds
    const float crack = juce::jlimit (0.0f, 1.0f, shake * 1.4f);
    float cxp = 112.0f;
    for (int y = 100; y < 100 + (int) (22.0f * crack); ++y)
    {
        cxp += (float) ((int) (hash2 (y, 3) % 3u) - 1) * 1.2f;
        px.set ((int) cxp + sh, y, mixc (0x6a2a1a, 0xffb04a, crack));
        if ((y & 3) == 0) px.set ((int) cxp + 1 + sh, y, mixc (0x3a1a14, 0xff6a2a, crack));
    }
    for (const auto& d : dust)
        px.set ((int) d.x + sh, (int) d.y, mixc (0x4a3a40, 0xb0a090, juce::jlimit (0.0f, 1.0f, d.life)));

    // readouts
    const bool hearing = inLevel > 0.03f && haveView;
    px.text (hearing ? juce::String ((int) std::lround (view.freq)) + " HZ" : juce::String ("--"), 4, 4, rgb (0xc8c0d8));
    if (hearing)
    {
        px.text ("SUB " + juce::String ((int) std::lround (view.freq * 0.5f)), 4, 14, rgb (0xffb04a));
        px.text ("DEEP " + juce::String ((int) std::lround (view.freq * 0.25f)), 4, 24, rgb (0xd8803a));
    }
    if (param (pDelta) > 0.5f) px.text ("DELTA", W - 40, 4, rgb (0xffd23a));
    else if (param (pSubOnly) > 0.5f) px.text ("WEIGHT ONLY", W - 72, 4, rgb (0xffd23a));
}

//==============================================================================
BehemothEditor::BehemothEditor (BehemothProcessor& p)
    : Editor (p, { "Behemoth", sk::ui::Emblem::claw,
                   "Weight for any sound, made from the sound itself. Behemoth follows the pitch of what you play and adds notes an octave and two octaves below it "
                   "(and an octave above, for small speakers), locked to the original in pitch, volume and shape. Nothing is synthesized: a boom that falls in pitch "
                   "drags its sub down with it, a voice with vibrato keeps its vibrato. Level Lock holds the added weight back whenever it would push your peaks higher, so "
                   "things get heavier, not louder. Sub and Deep are the two subharmonics (one and two octaves down), Gate cleans the rumble between hits, Drive and Low-pass shape them, and Band picks the range it follows (Low for booms, Mid, High for voices; the gear holds the Range it scales). Use Weight Only to hear what "
                   "it adds. One note at a time works best: chords and full mixes give a rumble, not a sub." }),
      typed (p), scene (p)
{
    setScene (scene);
    bar (pSub);
    bar (pDeep);
    bar (pDrive);
    bar (pOutLp);   // 1.11 (after Lowender): two subharmonics, a drive, an output low-pass; the gate and the Band are below
    button ("HEAR THE WEIGHT", [this] { typed.setParamFromUi (pSubOnly, typed.getParam (pSubOnly) > 0.5f ? 0.0f : 1.0f); });
    underButton (pBand);
    settingPage ("Tone");
    setting (pGate);
    setting (pRange);
    setting (pWeight);
    setting (pUp);
    setting (pGrit);
    setting (pSlam);
    settingPage ("Slam");   // 1.9: the three it drives, by hand
    setting (pSquash);
    setting (pPunch);
    setting (pCrunch);
    settingPage ("Output");
    setting (pLock);
    setting (pSubOnly);
    setting (pDelta);
    setting (pOutput);
    setting (pCeiling);
    outputSettings();
}

void BehemothEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    Dsp::View v;
    if (typed.copyView (v))
    {
        left = v.inLevel > 0.03f ? juce::String ((int) std::lround (v.freq)) + " Hz in" : juce::String ("Waiting for audio");
        right = v.lockGr > 0.02f ? "Lock holding " + juce::String (-20.0 * std::log10 (juce::jmax (1.0e-3, 1.0 - (double) v.lockGr)), 1) + " dB" : juce::String ("Lock idle");
    }
}
