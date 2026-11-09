#include "AlembicEditor.h"
#include "AlembicRender.h"

using namespace alb;
using sk::cantrip::rgb;

namespace
{
    void alembicPalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff171210); P.edge = juce::Colour (0xff5a3a24); P.gold = juce::Colour (0xffe0953a);
        P.ink = juce::Colour (0xfff3e6d0); P.dim = juce::Colour (0xffa58b72); P.well = juce::Colour (0xff0d0a08);
        P.btn = juce::Colour (0xff9a4a1e); P.btnInk = juce::Colour (0xfffff0d8);
    }

    const char* const kButtons[kNumSources] = { "DRIP", "SURGE", "POUR", "SPLASH", "BLUB", "POP", "WHUMP", "GUST", "FLARE", "SPARK", "QUENCH" };

    const char* what (int source, bool loops)
    {
        juce::ignoreUnused (loops);
        return kSources[juce::jlimit (0, (int) kNumSources - 1, source)];
    }

    // how much of the fire is in the vessel (0 water .. 1 fire)
    float fireMix (int source, float e)
    {
        if (source == srcQuench) return juce::jlimit (0.0f, 1.0f, 0.5f + 0.5f * e);
        if (source >= srcCrackle && source <= srcEmbers) return 1.0f - juce::jmax (0.0f, -e);
        return juce::jmax (0.0f, e);
    }

    void disc (sk::cantrip::Pix& px, int cx, int cy, int r, uint32_t c)
    {
        for (int y = -r; y <= r; ++y)
            for (int x = -r; x <= r; ++x)
                if (x * x + y * y <= r * r + r / 2) px.set (cx + x, cy + y, c);
    }
}

juce::AudioProcessorEditor* AlembicTraits::createEditor (sk::SkProcessorBase& p)
{
    alembicPalette();
    return sk::cantrip::makeEditor<AlembicEditor> (static_cast<AlembicProcessor&> (p));
}

//==============================================================================
StillScene::StillScene (AlembicProcessor& p) : Scene (p), typed (p), rnd (23)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

bool StillScene::overPot (juce::Point<float> p)
{
    return p.x > 60.0f && p.x < 164.0f && p.y > 44.0f && p.y < 112.0f;
}

void StillScene::add (int kind, float x, float y, float vx, float vy, float life, float size)
{
    if (bits.size() < 200) bits.push_back ({ x, y, vx, vy, life, size, kind });
}

void StillScene::update (float dt)
{
    typed.copyView (view);
    if (lastBub < 0) { lastBub = view.bubbles; lastBig = view.bigBubbles; lastPops = view.pops; lastSnaps = view.snaps; lastSplash = view.splashes; lastDunk = view.dunks; }
    const float target = fireMix (view.source, view.element);
    fire += (target - fire) * juce::jmin (1.0f, dt * 2.5f);
    liquid = 1.0f - 0.0f * fire;

    // bubbles rise to the surface of the liquid and burst there
    int nb = juce::jmin (6, view.bubbles - lastBub); lastBub = view.bubbles;
    while (nb-- > 0)
        if (rnd.nextFloat() < 0.55f)
            add (0, 78.0f + rnd.nextFloat() * 68.0f, 84.0f, 0.0f, -18.0f - rnd.nextFloat() * 14.0f, 1.0f, 1.0f + (float) rnd.nextInt (2));
    int nbig = juce::jmin (3, view.bigBubbles - lastBig); lastBig = view.bigBubbles;
    while (nbig-- > 0)
        add (0, 84.0f + rnd.nextFloat() * 56.0f, 86.0f, 0.0f, -14.0f - rnd.nextFloat() * 8.0f, 1.0f, 3.0f + (float) rnd.nextInt (2));
    // sparks fly with the pops
    int np = juce::jmin (5, view.pops - lastPops); lastPops = view.pops;
    while (np-- > 0)
        add (1, 80.0f + rnd.nextFloat() * 64.0f, 100.0f, (rnd.nextFloat() - 0.5f) * 30.0f, -22.0f - rnd.nextFloat() * 30.0f, 0.5f + rnd.nextFloat() * 0.8f, 1.0f);
    if (view.snaps != lastSnaps)
    {
        lastSnaps = view.snaps; flash = 1.0f;
        for (int k = 0; k < 6; ++k) add (1, 112.0f, 96.0f, (rnd.nextFloat() - 0.5f) * 70.0f, -40.0f - rnd.nextFloat() * 40.0f, 1.0f, 2.0f);
    }
    if (view.splashes != lastSplash || view.dunks != lastDunk)
    {
        const bool dunk = view.dunks != lastDunk;
        lastSplash = view.splashes; lastDunk = view.dunks;
        flare = 1.0f;
        for (int k = 0; k < 16; ++k) add (2, 112.0f + (rnd.nextFloat() - 0.5f) * 30.0f, 62.0f, (rnd.nextFloat() - 0.5f) * 60.0f, -50.0f - rnd.nextFloat() * 50.0f, 1.2f, 1.0f);
        if (dunk) for (int k = 0; k < 8; ++k) add (3, 100.0f + rnd.nextFloat() * 24.0f, 60.0f, (rnd.nextFloat() - 0.5f) * 10.0f, -16.0f - rnd.nextFloat() * 10.0f, 2.0f, 2.0f);
    }
    // steam from a hot pot or a hiss
    if (rnd.nextFloat() < (0.04f + 0.5f * view.steam * 4.0f + 0.05f * fire) * 1.0f)
        add (3, 90.0f + rnd.nextFloat() * 44.0f, 60.0f, (rnd.nextFloat() - 0.5f) * 6.0f, -8.0f - rnd.nextFloat() * 6.0f, 2.0f, 1.0f);
    flash = juce::jmax (0.0f, flash - dt * 3.0f);
    flare = juce::jmax (0.0f, flare - dt * 2.0f);

    for (auto& b : bits)
    {
        if (b.kind == 1) { b.vy += 50.0f * dt; b.vx *= 0.99f; }
        else if (b.kind == 2) { b.vy += 170.0f * dt; }
        else if (b.kind == 3) { b.vx += (rnd.nextFloat() - 0.5f) * 20.0f * dt; }
        b.x += b.vx * dt; b.y += b.vy * dt;
        if (b.kind == 0 && b.y < 66.0f + 6.0f * (1.0f - b.size * 0.1f)) b.life = 0.0f;     // burst at the surface
        else if (b.kind == 2 && b.y > 64.0f && b.vy > 0.0f) b.life = 0.0f;                  // falls back in
        else b.life -= dt * (b.kind == 3 ? 0.5f : 0.9f);
    }
    bits.erase (std::remove_if (bits.begin(), bits.end(), [] (const Bit& b) { return b.life <= 0.0f || b.y < -4.0f; }), bits.end());
}

void StillScene::render (sk::cantrip::Pix& px)
{
    const float t = (float) time;
    // the room: dark stone, a little light from below
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const bool brick = ((y % 10) == 0) || (((x + ((y / 10) % 2) * 12) % 24) == 0);
            const float glow = juce::jlimit (0.0f, 1.0f, (1.0f - std::abs ((float) x - 112.0f) / 130.0f) * (float) y / (float) H) * (0.25f + 0.6f * fire);
            const juce::Colour base = brick ? juce::Colour (0xff1c1714) : juce::Colour (0xff27201b);
            px.set (x, y, base.interpolatedWith (juce::Colour (0xff8a3a14), glow * 0.55f).getARGB());
        }
    // the floor
    for (int y = 112; y < H; ++y) for (int x = 0; x < W; ++x) px.set (x, y, rgb (((x / 8 + y / 4) % 2) ? 0x1a1512 : 0x221b16));

    // flames under the pot
    const float flameH = fire * (14.0f + 26.0f * juce::jlimit (0.0f, 1.6f, view.flame)) + 4.0f * fire * flare;
    if (fire > 0.03f)
    {
        for (int x = 64; x < 160; ++x)
        {
            const float u = (float) (x - 112) / 48.0f;
            const float env = juce::jmax (0.0f, 1.0f - u * u);
            const float n = 0.55f + 0.25f * std::sin (t * 11.0f + (float) x * 0.7f) + 0.2f * std::sin (t * 17.0f - (float) x * 1.3f);
            const int h = (int) (flameH * env * n);
            for (int k = 0; k < h; ++k)
            {
                const float v = (float) k / (float) juce::jmax (1, h);
                const uint32_t c = v < 0.35f ? 0xffffe9a0 : (v < 0.65f ? 0xfff2a42a : (v < 0.88f ? 0xffd9561a : 0xff8a2a14));
                px.set (x, 112 - k, c);
            }
        }
        // logs
        px.rect (74, 110, 76, 4, rgb (0x3a2414)); px.rect (80, 107, 64, 3, rgb (0x5a3a22));
        px.rect (74, 110, 76, 1, rgb (0x7a4a2a));
    }
    else
    {
        px.rect (84, 110, 56, 3, rgb (0x2a1c12));
        if (fire > 0.0f) {}
    }
    // embers
    for (int k = 0; k < 10; ++k)
    {
        const float f = 0.5f + 0.5f * std::sin (t * (2.0f + (float) k * 0.37f) + (float) k);
        px.set (82 + k * 6, 111, juce::Colour (0xffe0501a).interpolatedWith (juce::Colour (0xff3a1a10), 1.0f - f * (0.3f + fire * 0.7f)).getARGB());
    }

    // the cauldron: legs, body, rim, liquid
    for (int leg : { 76, 108, 144 })
        for (int y = 98; y < 112; ++y) px.set (leg + (leg < 112 ? (y - 98) / 7 : -(y - 98) / 7) * (leg == 108 ? 0 : 1), y, rgb (0x15110f));
    const float cx = 112.0f, cy = 82.0f;
    for (int y = 56; y < 106; ++y)
    {
        const float v = ((float) y - 56.0f) / 50.0f;
        const float hw = (v < 0.0f ? 0.0f : 46.0f * std::sqrt (juce::jmax (0.0f, 1.0f - std::pow (v * 1.0f - 0.45f, 2.0f) * 1.9f)));
        const int w = (int) (hw + 1.0f);
        for (int x = -w; x <= w; ++x)
        {
            const float shade = juce::jlimit (0.0f, 1.0f, ((float) x / (float) w + 1.0f) * 0.5f);
            const float hot = fire * juce::jlimit (0.0f, 1.0f, v * 1.2f - 0.3f) * (0.5f + 0.3f * std::sin (t * 9.0f + (float) x * 0.3f));
            auto c = juce::Colour (0xff0e0c0b).interpolatedWith (juce::Colour (0xff3c3733), 0.9f - shade * 0.9f);
            c = c.interpolatedWith (juce::Colour (0xffa63e12), hot * 0.55f);
            px.set ((int) cx + x, y, c.getARGB());
        }
    }
    // rim
    for (int x = -48; x <= 48; ++x)
    {
        const int y = 56 + (int) (2.0f * std::sin ((float) x / 48.0f * 1.5708f + 1.5708f) * 0.0f);
        px.set ((int) cx + x, y - 1, rgb (0x4a4540)); px.set ((int) cx + x, y, rgb (0x2c2825));
    }
    // the liquid, a surface just under the rim: water to molten with the element
    for (int x = -44; x <= 44; ++x)
    {
        const float wave = std::sin (t * 3.0f + (float) x * 0.25f) * 0.6f + view.level * std::sin (t * 17.0f + (float) x) * 1.2f;
        const int y = 61 + (int) std::lround (wave);
        const float edge = 1.0f - std::abs ((float) x) / 46.0f;
        auto c = juce::Colour (0xff3f8fa6).interpolatedWith (juce::Colour (0xff6a2ea0), 0.0f).interpolatedWith (juce::Colour (0xffe07a2a), fire * 0.7f);
        const auto base = c.darker (0.15f + 0.3f * (1.0f - edge));
        for (int k = 0; k < 7; ++k) px.set ((int) cx + x, y + k, base.interpolatedWith (juce::Colour (0xff10222c), (float) k / 9.0f).getARGB());
        if (((x + (int) (t * 12.0f)) % 9) == 0) px.set ((int) cx + x, y, rgb (0xcdeaf2));   // glints
    }

    // the splash of flames licking up the sides
    if (fire > 0.1f)
        for (int side : { -1, 1 })
            for (int k = 0; k < 14; ++k)
            {
                const int h = (int) (flameH * 0.4f * (0.4f + 0.6f * std::sin (t * 12.0f + (float) k * 1.7f + (float) side))) ;
                if (h > 1) px.rect ((int) cx + side * (48 + k / 3) - 1, 96 - h, 2, h, rgb (k % 3 == 0 ? 0xfff2a42a : 0xffd9561a));
            }

    // particles
    for (const auto& b : bits)
    {
        const int x = (int) b.x, y = (int) b.y;
        switch (b.kind)
        {
            case 0: // a bubble: a ring with a highlight
                disc (px, x, y, (int) b.size, rgb (0x7fc4d8));
                disc (px, x, y, juce::jmax (0, (int) b.size - 1), rgb (0x2c6a80));
                px.set (x - (int) b.size / 2, y - (int) b.size / 2, rgb (0xe6f6fa));
                break;
            case 1: px.set (x, y, b.life > 0.5f ? rgb (0xffe9a0) : rgb (0xf2842a)); if (b.size > 1.5f) px.set (x + 1, y, rgb (0xf2842a)); break;
            case 2: px.set (x, y, rgb (0xbfe6f2)); px.set (x, y + 1, rgb (0x7fc4d8)); break;
            default: px.blend (x, y, juce::Colours::white, 0.22f * b.life); px.blend (x + 1, y, juce::Colours::white, 0.14f * b.life); px.blend (x, y - 1, juce::Colours::white, 0.12f * b.life); break;
        }
    }
    if (flash > 0.0f) px.blendRect (0, 0, W, H, juce::Colour (0xffffe0a0), 0.25f * flash);

    if (dropping)
    {
        px.blendRect (0, 0, W, H, juce::Colours::black, 0.6f);
        px.text ("DROP TO LOAD", 76, 50, rgb (0xf3e6d0));
        px.text ("YOUR DRIP OR POP", 59, 62, rgb (0xe0953a));
    }
}

void StillScene::sceneDown (juce::Point<float> p, const juce::MouseEvent&)
{
    if (overPot (p)) typed.sendCommand (cmdGo);
}

void StillScene::sceneMove (juce::Point<float> p)
{
    setMouseCursor (overPot (p) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

//==============================================================================
Exporter::Exporter (AlembicProcessor& p) : proc (p) {}

Exporter::~Exporter()
{
    renderer.stop();
    // every render that never went to the DAW (or into a saved copy) goes
    const juce::ScopedLock sl (session->lock);
    for (auto& path : session->all)
        if (! session->kept.contains (path)) juce::File (path).deleteFile();
}

juce::uint64 Exporter::hash() const
{
    juce::uint64 h = 1469598103934665603ull;
    auto mixIn = [&h] (const void* data, size_t n)
    {
        auto* b = static_cast<const unsigned char*> (data);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    };
    for (int i = 0; i < kNumParams; ++i)
    {
        if (i == pGo || i == pDry || i == pSensitivity) continue;   // they don't change a render
        const float v = proc.getParam (i);
        mixIn (&v, sizeof v);
    }
    mixIn (&memVersion, sizeof memVersion);
    const double r = proc.engineSampleRate();
    mixIn (&r, sizeof r);
    return h;
}

void Exporter::poll()
{
    const auto h = hash();
    if (h != lastHash) { lastHash = h; quiet = 0; pending = true; }
    else ++quiet;
    if (pending && quiet >= 4)   // 0.4 s after the last change
    {
        pending = false;
        request();
    }
}

juce::StringArray Exporter::files() const
{
    const juce::ScopedLock sl (session->lock);
    if (session->batchHash != lastHash || pending) return {};
    for (auto& f : session->batch) if (! juce::File (f).existsAsFile()) return {};
    return session->batch;
}

void Exporter::kept (const juce::StringArray& f)
{
    const juce::ScopedLock sl (session->lock);
    for (auto& s : f) session->kept.addIfNotAlreadyThere (s);
}

void Exporter::request()
{
    std::vector<float> params ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) params[(size_t) i] = proc.getParam (i);
    std::vector<float> a, m;
    proc.readMemory (a, m);
    const double rate = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
    const int n = juce::jlimit (1, 10, (int) std::lround (params[(size_t) pVariations]));
    const int seed = juce::jlimit (1, 9999, (int) std::lround (params[(size_t) pSeed]));
    const juce::String label = juce::String (what ((int) std::lround (params[(size_t) pSource]), params[(size_t) pTrigger] < 0.5f));
    const auto folder = sk::render::renderFolder ("Alembic");
    const auto stamp = juce::Time::getCurrentTime().formatted ("%H%M%S");
    const auto h = lastHash;
    auto sess = session;
    sess->done.store (0);
    sess->total.store (n);

    renderer.request ([params, a, m, rate, n, seed, label, folder, stamp, h, sess] (juce::File& out, const std::atomic<bool>& cancel)
    {
        juce::StringArray made;
        auto fail = [&made] { for (auto& f : made) juce::File (f).deleteFile(); return false; };
        sess->done.store (0);
        for (int k = 0; k < n; ++k)
        {
            std::vector<float> L, R;
            if (! renderVariation (params, rate, a, m, k, cancel, L, R)) return fail();
            const auto base = juce::File::createLegalFileName ("Alembic - " + label + " - seed " + juce::String (variationSeed (seed, k)) + " - " + stamp);
            auto f = folder.getChildFile (base + ".wav");
            for (int d = 2; f.exists(); ++d) f = folder.getChildFile (base + " (" + juce::String (d) + ").wav");   // never overwrite one a DAW plays
            if (! sk::render::writeWav (f, L, R, rate)) return fail();
            made.add (f.getFullPathName());
            sess->done.store (k + 1);
        }
        if (cancel.load()) return fail();
        const juce::ScopedLock sl (sess->lock);
        for (auto& old : sess->batch)   // the set this one replaces
            if (! sess->kept.contains (old)) { juce::File (old).deleteFile(); sess->all.removeString (old); }
        sess->batch = made;
        sess->batchHash = h;
        sess->all.addArray (made);
        out = juce::File (made[0]);
        return true;
    });
}

void Exporter::saveAll()
{
    const auto f = files();
    if (f.isEmpty()) return;
    chooser = std::make_unique<juce::FileChooser> ("Save all variations into a folder", juce::File::getSpecialLocation (juce::File::userDesktopDirectory));
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [f] (const juce::FileChooser& fc)
        {
            const auto dir = fc.getResult();
            if (dir == juce::File() || ! dir.isDirectory()) return;
            for (auto& s : f) { const juce::File src (s); src.copyFileTo (dir.getChildFile (src.getFileName())); }
        });
}

void Exporter::reveal() const
{
    const auto f = files();
    if (! f.isEmpty()) juce::File (f[0]).revealToUser();
    else sk::render::renderFolder ("Alembic").revealToUser();
}

//==============================================================================
ExportChip::ExportChip (AlembicProcessor& p, Exporter& e) : proc (p), exporter (e)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip ("Drag every variation onto your DAW at once (Continuous: seamless loops; Input Hits: one-shots). Right-click to save them into a folder.");
}

void ExportChip::paint (juce::Graphics& g)
{
    const auto& P = sk::cantrip::pal();
    const auto f = exporter.files();
    g.setColour (P.well); g.fillRect (getLocalBounds());
    if (f.isEmpty() && exporter.busy())
    {
        g.setColour (P.gold.withAlpha (0.35f));
        g.fillRect (2, 2, (int) ((float) (getWidth() - 4) * exporter.progress()), getHeight() - 4);
    }
    g.setColour (dragging || isMouseOver() ? P.gold : P.edge); g.drawRect (getLocalBounds(), 2);
    juce::String t;
    if (f.isEmpty()) t = exporter.busy() ? "RENDERING" : "...";
    else
    {
        const bool loops = proc.getParam (pTrigger) < 0.5f;
        t = "DRAG " + juce::String (f.size()) + (loops ? (f.size() == 1 ? " LOOP" : " LOOPS") : (f.size() == 1 ? " SHOT" : " SHOTS"));
    }
    sk::cantrip::drawText (g, t, (getWidth() - sk::cantrip::textWidth (t, 2)) / 2, getHeight() / 2 - 7, 2, f.isEmpty() ? P.dim : P.ink, false);
}

void ExportChip::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) return;
    const bool ok = ! exporter.files().isEmpty();
    juce::PopupMenu m;
    m.addItem (1, "Save all into a folder...", ok);
    m.addItem (2, "Show the renders folder");
    m.addItem (3, "Render again");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
        [safe = juce::Component::SafePointer<ExportChip> (this)] (int r)
        {
            if (safe == nullptr) return;
            if (r == 1) safe->exporter.saveAll();
            else if (r == 2) safe->exporter.reveal();
            else if (r == 3) safe->exporter.renderNow();
        });
}

void ExportChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5) return;
    const auto f = exporter.files();
    if (f.isEmpty()) return;
    dragging = true;
    exporter.kept (f);   // many DAWs play the file from where it is: keep it
    repaint();
    juce::DragAndDropContainer::performExternalDragDropOfFiles (f, false, this,
        [safe = juce::Component::SafePointer<ExportChip> (this)] { if (safe != nullptr) { safe->dragging = false; safe->repaint(); } });
}

//==============================================================================
SeedRow::SeedRow (AlembicProcessor& p) : proc (p)
{
    setTooltip (juce::String (help (pSeed)) + " Click the arrows to step (shift: by 100), the number to type one.");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SeedRow::paint (juce::Graphics& g)
{
    const auto& P = sk::cantrip::pal();
    sk::cantrip::drawText (g, "SEED", 0, 4, 2, isMouseOver() ? P.ink : P.dim);
    const auto v = juce::String ((int) std::lround (proc.getParam (pSeed)));
    sk::cantrip::drawText (g, "<", 150, 4, 2, P.dim);
    sk::cantrip::drawText (g, ">", getWidth() - 12, 4, 2, P.dim);
    const int mid = (150 + getWidth()) / 2;
    sk::cantrip::drawText (g, v, mid - sk::cantrip::textWidth (v, 2) / 2, 4, 2, P.ink);
}

void SeedRow::mouseDown (const juce::MouseEvent& e)
{
    const int cur = (int) std::lround (proc.getParam (pSeed));
    const int step = e.mods.isShiftDown() ? 100 : 1;
    auto set = [this] (int s) { proc.setParamFromUi (pSeed, (float) ((s - 1 + 9999 * 4) % 9999 + 1)); repaint(); };
    if (e.x < 150 + 30) { set (cur - step); return; }
    if (e.x > getWidth() - 30) { set (cur + step); return; }
    auto* w = new juce::AlertWindow ("Seed", "Type a seed (1 to 9999).", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("seed", juce::String (cur));
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<SeedRow> (this), w] (int res)
    {
        if (safe == nullptr || res != 1) return;
        const int s = w->getTextEditorContents ("seed").trim().getIntValue();
        if (s >= 1 && s <= 9999) { safe->proc.setParamFromUi (pSeed, (float) s); safe->repaint(); }
    }), true);
}

//==============================================================================
ChoiceRow::ChoiceRow (AlembicProcessor& p, int param) : proc (p), index (param)
{
    setTooltip (proc.paramHelp (index));
}

void ChoiceRow::paint (juce::Graphics& g)
{
    const auto& P = sk::cantrip::pal();
    const auto& in = proc.info (index);
    sk::cantrip::drawText (g, juce::String (in.name).toUpperCase(), 0, 4, 2, isMouseOver() ? P.ink : P.dim);
    const auto v = skc::formatValue (in, proc.getParam (index)).toUpperCase();
    sk::cantrip::drawText (g, "<", labelW, 4, 2, P.dim);
    sk::cantrip::drawText (g, ">", getWidth() - 10, 4, 2, P.dim);
    const int mid = (labelW + 12 + getWidth() - 12) / 2;
    sk::cantrip::drawText (g, v, mid - sk::cantrip::textWidth (v, 2) / 2, 4, 2, P.ink);
}

void ChoiceRow::mouseDown (const juce::MouseEvent& e)
{
    const int n = proc.info (index).numChoices;
    const int cur = (int) std::lround (proc.getParam (index));
    const int step = e.x < (labelW + getWidth()) / 2 ? -1 : 1;
    proc.setParamFromUi (index, (float) ((cur + step + n) % n));
    repaint();
}

//==============================================================================
AlembicEditor::AlembicEditor (AlembicProcessor& p)
    : Editor (p, { "Alembic", sk::ui::Emblem::flame,
                   "Liquid and fire for games and film, built from many small events: bubbles that glide up in pitch, drops, splashes, "
                   "pops, sparks and embers over a flickering roar. Pick a Source (Drip, Brook, Pour, Splash, Boil, Crackle, Campfire, Torch, "
                   "Blaze, Embers, Quench) and slide Element from Water to Fire to turn it into its counterpart. Continuous runs by itself "
                   "(drag out seamless loops); Input Hits makes every hit on the track one event. Click the cauldron or press the button. "
                   "Drop a short drip, pop or ember recording on the window and its grains replace the synthesised contacts. "
                   "The export renders every variation by itself: drag them all into your DAW. The same Seed always gives the same sound." }),
      typed (p), scene (p), exporter (p), chip (p, exporter), sourceRow (p, pSource),
      elementBar (p, pElement, {}), intensityBar (p, pIntensity, {}), seedRow (p)
{
    elementBar.labelW = intensityBar.labelW = ChoiceRow::labelW;
    setScene (scene);
    row (sourceRow);
    row (elementBar);
    row (intensityBar);
    goButton = &button ("STRIKE", [this] { typed.sendCommand (cmdGo); });
    placeUnder (chip);

    settingPage ("Sound");
    setting (pDensity);
    setting (pSize);
    setting (pBrightness);
    setting (pFlicker);
    setting (pWetness);
    setting (pRecording);
    setting (pWidth);
    setting (pDistance);
    settingButton ("LOAD SOUND", [this] { browseGrains(); });
    settingButton ("BUILT-IN", [this] { forgetGrains(); });

    settingPage ("Trigger");
    setting (pTrigger);
    setting (pSensitivity);

    settingPage ("Export");
    settingRow (seedRow);
    setting (pVariations);
    setting (pLoopLength);
    settingButton ("NEW SEED", [this] { typed.setParamFromUi (pSeed, (float) (1 + juce::Random::getSystemRandom().nextInt (9999))); });
    settingButton ("RENDER AGAIN", [this] { exporter.renderNow(); });
    settingButton ("SAVE ALL...", [this] { exporter.saveAll(); });

    settingPage ("Output");
    setting (pDry);
    setting (pOutput);
    setting (pCeiling);
    outputSettings();
}

bool AlembicEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void AlembicEditor::filesDropped (const juce::StringArray& files, int, int)
{
    scene.dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { loadGrains (juce::File (f)); return; }
}

void AlembicEditor::loadGrains (const juce::File& f)
{
    juce::String err;
    if (sk::render::loadFileToSlot (typed, f, 0, 12.0, err))
    {
        typed.state->state.setProperty ("grainSound", f.getFileNameWithoutExtension(), nullptr);
        exporter.bumpMemory();
    }
    else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Alembic", err);
}

void AlembicEditor::browseGrains()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a drip, pop or ember recording", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<AlembicEditor> (this)] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            const auto f = fc.getResult();
            if (f != juce::File()) safe->loadGrains (f);
        });
}

void AlembicEditor::forgetGrains()
{
    sk::render::setMemorySlot (typed, 0, {}, 48000.0, 0.0f);
    typed.state->state.setProperty ("grainSound", "", nullptr);
    exporter.bumpMemory();
}

void AlembicEditor::tick()
{
    exporter.poll();
    const int s = juce::jlimit (0, (int) kNumSources - 1, (int) std::lround (typed.getParam (pSource)));
    if (s != shownSource && goButton != nullptr)
    {
        shownSource = s;
        goButton->setButtonText (kButtons[s]);
    }
    chip.repaint();
    sourceRow.repaint();
    elementBar.repaint();
    intensityBar.repaint();
}

void AlembicEditor::footer (juce::String& left, juce::String& right)
{
    const int seed = (int) std::lround (typed.getParam (pSeed));
    const int n = (int) std::lround (typed.getParam (pVariations));
    const bool loops = typed.getParam (pTrigger) < 0.5f;
    left = "Seed " + juce::String (seed) + "  -  " + juce::String (n)
         + (loops ? " loops of " + juce::String ((int) std::lround (typed.getParam (pLoopLength))) + " s" : juce::String (n == 1 ? " one-shot" : " one-shots"));
    Dsp::View v;
    const bool rec = typed.copyView (v) && v.recording;
    const auto name = typed.state->state.getProperty ("grainSound", "").toString();
    right = rec ? "Sound: " + (name.isNotEmpty() ? name.substring (0, 16) : juce::String ("yours"))
                : juce::String (kSources[juce::jlimit (0, (int) kNumSources - 1, (int) std::lround (typed.getParam (pSource)))]);
}
