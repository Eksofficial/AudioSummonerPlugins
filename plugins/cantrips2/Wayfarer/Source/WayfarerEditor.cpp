#include "WayfarerEditor.h"
#include "WayfarerRender.h"
#include <map>

using namespace wyf;
using sk::cantrip::rgb;

namespace
{
    void wayfarerPalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff17140f); P.edge = juce::Colour (0xff54442c); P.gold = juce::Colour (0xffd9a441);
        P.ink = juce::Colour (0xfff1e8d2); P.dim = juce::Colour (0xffa39a82); P.well = juce::Colour (0xff0d0b08);
        P.btn = juce::Colour (0xff7a5a2c); P.btnInk = juce::Colour (0xfffcf2dc);
    }

    bool indoors (int s) { return s == sStone || s == sWood || s == sGrate || s == sPlate || s == sTile; }
}

juce::AudioProcessorEditor* WayfarerTraits::createEditor (sk::SkProcessorBase& p)
{
    wayfarerPalette();
    return sk::cantrip::makeEditor<WayfarerEditor> (static_cast<WayfarerProcessor&> (p));
}

//==============================================================================
RoadScene::RoadScene (WayfarerProcessor& p) : Scene (p), typed (p), rnd (21)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void RoadScene::buildWalker (int footwear)
{
    uint32_t boot = rgb (0x3a2414), skinBoot = rgb (0xf0c49a), coat = rgb (0x5a6a3a), pants = rgb (0x4a3a2a), hat = rgb (0x6a4a2a);
    if (footwear == fBarefoot) boot = skinBoot;
    if (footwear == fSoft) boot = rgb (0x6a4a2a);
    if (footwear == fSandal) boot = rgb (0xb08a52);
    if (footwear == fPlate) { boot = rgb (0x9aa0a8); coat = rgb (0xb4bac2); pants = rgb (0x80868e); hat = rgb (0xc8ced6); }
    const std::map<char, uint32_t> m { { 'h', hat }, { 's', skinBoot }, { 'e', rgb (0x1a0e0a) }, { 'c', coat }, { 'C', pants }, { 'b', boot }, { 'g', rgb (0xd9a441) } };
    walk[0] = sk::cantrip::makeSprite ({ "..hhh..", ".hhhhh.", ".hsess.", ".hssss.", "scccccs", "scccccs", ".ccgcc.", ".ccccc.", ".CC.CC.", ".bb..bb", "bb....b" }, m);
    walk[1] = sk::cantrip::makeSprite ({ "..hhh..", ".hhhhh.", ".hsess.", ".hssss.", "scccccs", "scccccs", ".ccgcc.", ".ccccc.", "..CCC..", "..bbb..", "..b.bb." }, m);
}

void RoadScene::buildBackdrop (int s)
{
    backdrop.assign ((size_t) (W * H), 0u);
    juce::Random r (5 + s);
    auto put = [this] (int x, int y, uint32_t c) { if (x >= 0 && y >= 0 && x < W && y < H) backdrop[(size_t) (y * W + x)] = c; };
    const bool in = indoors (s);
    // sky, or a dim wall
    const juce::Colour top (in ? 0xff2a2620 : (s == sSnow ? 0xff9ab0c8 : 0xff86b8dc)), low (in ? 0xff4a443a : (s == sSnow ? 0xffe4ecf0 : 0xffd6e8d4));
    for (int y = 0; y < 84; ++y)
        for (int x = 0; x < W; ++x)
            put (x, y, top.interpolatedWith (low, juce::jlimit (0.0f, 1.0f, (float) y / 84.0f)).getARGB());
    if (in)   // wall courses and a few torch-lit gaps
    {
        for (int y = 6; y < 80; y += 10)
            for (int x = 0; x < W; ++x) put (x, y, rgb (0x1e1b16));
        for (int y = 6; y < 80; y += 10)
            for (int x = ((y / 10) & 1) * 14; x < W; x += 28)
                for (int k = 1; k < 10; ++k) put (x, y + k, rgb (0x1e1b16));
    }
    else
    {
        for (int k = 0; k < 3; ++k)
        {
            const int cx = 20 + r.nextInt (180), cy = 8 + r.nextInt (22), cw = 16 + r.nextInt (20);
            for (int x = -cw; x <= cw; ++x)
                for (int y = -4; y <= 3; ++y)
                    if ((x * x) / (float) (cw * cw) + (y * y) / 14.0f < 1.0f) put (cx + x, cy + y, s == sSnow ? rgb (0xffffff) : rgb (0xf2f4ee));
        }
        for (int x = 0; x < W; ++x)
        {
            const int topY = 66 + (int) (std::sin ((float) x * 0.04f + 1.0f) * 6.0f + std::sin ((float) x * 0.13f) * 2.0f);
            for (int y = topY; y < 84; ++y) put (x, y, s == sSnow ? rgb (0xcfd8e0) : (s == sSand ? rgb (0xcfb98a) : (s == sMud ? rgb (0x5a5a3a) : rgb (0x7fa266))));
        }
    }
    // the ground (tiles sideways, so it can scroll)
    struct Gd { uint32_t a, b, c; };
    static const Gd gd[kNumSurfaces] =
    {
        { 0x8a8680, 0x6e6a64, 0xaaa69e }, { 0x7a5a38, 0x654a2c, 0x8e6c44 }, { 0xd6bc86, 0xc4a870, 0xe6d0a0 }, { 0x4f8a32, 0x3e7428, 0x62a040 },
        { 0xe8eef2, 0xd0dae2, 0xffffff }, { 0x4a3822, 0x3a2a18, 0x5c4630 }, { 0x6c6a68, 0x585654, 0x7c7a76 }, { 0x8a6238, 0x6e4c2a, 0x9c7244 },
        { 0x3a3e44, 0x24282c, 0x50565e }, { 0x6a7078, 0x585e66, 0x7c828c }, { 0x7a7468, 0x5e5a50, 0x908a7c }, { 0xc8c4b8, 0xaaa69a, 0xdcd8cc },
    };
    const Gd G { rgb (gd[s].a), rgb (gd[s].b), rgb (gd[s].c) };   // the table has no alpha
    for (int y = 84; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const float v = r.nextFloat();
            uint32_t c = v < 0.25f ? G.b : (v < 0.9f ? G.a : G.c);
            switch (s)
            {
                case sWood:    if ((y - 84) % 7 == 0) c = rgb (0x2e1e10); else if (((x + ((y - 84) / 7) * 53) % 112) == 0) c = rgb (0x2e1e10); break;
                case sGrate:   if ((x % 6 == 0) || ((y - 84) % 5 == 0)) c = rgb (0x16181a); else if (v < 0.1f) c = G.c; break;
                case sPlate:   if (x % 56 == 0 || (y - 84) % 14 == 0) c = rgb (0x30343a); else if (x % 56 == 3 && (y - 84) % 14 == 3) c = rgb (0xa0a6b0); break;
                case sCobbles: { const int cx = (x + ((y / 6) & 1) * 4) % 8, cy = y % 6; if (cx == 0 || cy == 0) c = rgb (0x3c3a34); break; }
                case sTile:    if (x % 16 == 0 || (y - 84) % 10 == 0) c = rgb (0x7a766c); else c = v < 0.1f ? G.b : G.a; break;
                case sStone:   if ((y - 84) % 14 == 0 || (x + ((y - 84) / 14) * 37) % 74 == 0) c = rgb (0x34322f); break;
                case sMud:     { const float pu = std::sin ((float) x * 0.21f) * std::sin ((float) y * 0.9f + 1.0f); if (pu > 0.78f) c = rgb (0x4a6070); break; }
                case sGrass:   if (v > 0.93f) c = rgb (0x8cc454); break;
                case sSand:    if (((x + y * 3) % 17) == 0) c = G.b; break;
                default: break;
            }
            put (x, y, c);
        }
}

void RoadScene::puff (float x, float y, int n, uint32_t col, float up)
{
    for (int k = 0; k < n && bits.size() < 120; ++k)
        bits.push_back ({ x + (rnd.nextFloat() - 0.5f) * 8.0f, y, (rnd.nextFloat() - 0.5f) * 40.0f, -up * (0.4f + rnd.nextFloat()), 0.4f + rnd.nextFloat() * 0.4f, col });
}

void RoadScene::update (float dt)
{
    typed.copyView (view);
    const int surface = juce::jlimit (0, kNumSurfaces - 1, (int) std::lround (param (pSurface)));
    const int footwear = juce::jlimit (0, kNumFootwear - 1, (int) std::lround (param (pFootwear)));
    if (surface != shownSurface) { shownSurface = surface; buildBackdrop (surface); bits.clear(); prints.clear(); }
    if (footwear != shownFootwear) { shownFootwear = footwear; buildWalker (footwear); }
    if (lastSteps < 0) lastSteps = view.steps;
    static const uint32_t dusts[kNumSurfaces] = { 0xffc8c4bc, 0xff8e6c44, 0xffe6d0a0, 0xff62a040, 0xffffffff, 0xff5c4630, 0xffb0aea8, 0xffb08a52, 0xffa0a6b0, 0xffc0c6d0, 0xffa8a294, 0xffdcd8cc };
    dust = dusts[surface];

    if (view.steps != lastSteps)
    {
        lastSteps = view.steps;
        frame ^= 1;
        bob = 1.0f;
        const float fx = 112.0f + (view.foot ? 5.0f : -5.0f);
        prints.push_back ({ fx, view.foot ? 120.0f : 116.0f, 0.0f, view.foot });
        const bool hard = indoors (surface) || surface == sCobbles;
        puff (fx, 118.0f, hard ? 2 : 6 + (int) (view.force * 6.0f), hard ? 0xffd9c890 : dust, 22.0f);
        if (view.wet > 0.05f) puff (fx, 118.0f, 3 + (int) (view.wet * 8.0f), 0xff9cc4dc, 36.0f);
        if (view.footwear == fPlate || view.footwear == fHobnail) { if (hard) flash = 0.5f; }
    }
    // the ground slides back while there are steps
    const float target = view.sinceStep < 1.0f ? 26.0f + 50.0f * juce::jmin (1.5f, view.force) : 0.0f;
    speed += (target - speed) * juce::jmin (1.0f, dt * 3.0f);
    scroll += speed * dt;
    bob = juce::jmax (0.0f, bob - dt * 5.0f);
    flash = juce::jmax (0.0f, flash - dt * 4.0f);
    for (auto& p : prints) { p.x -= speed * dt; p.age += dt; }
    prints.erase (std::remove_if (prints.begin(), prints.end(), [] (const Print& p) { return p.x < -8.0f || p.age > 7.0f; }), prints.end());
    for (auto& b : bits) { b.vy += 90.0f * dt; b.x += (b.vx - speed) * dt; b.y += b.vy * dt; b.life -= dt; }
    bits.erase (std::remove_if (bits.begin(), bits.end(), [] (const Bit& b) { return b.life <= 0.0f || b.y > 124.0f; }), bits.end());
}

void RoadScene::render (sk::cantrip::Pix& px)
{
    const int off = (int) scroll % W;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            px.set (x, y, backdrop[(size_t) (y * W + (y >= 84 ? (x + off) % W : x))]);

    // footprints
    for (const auto& p : prints)
    {
        const float a = juce::jlimit (0.0f, 0.55f, 0.6f - p.age * 0.09f);
        const juce::Colour c = shownSurface == sSnow || shownSurface == sSand || shownSurface == sMud ? juce::Colour (0xff201810) : juce::Colour (0xff302c28);
        const int x = (int) p.x, y = (int) p.y;
        px.blendRect (x, y - 1, 4, 3, c, a);
        px.blendRect (x + 4, y, 1, 1, c, a);
        px.blendRect (x - 2, y, 2, 2, c, a * 0.8f);
    }

    // the walker
    const int by = (int) (bob * 2.0f);
    const bool heavy = param (pWeight) > 66.0f;
    const int k = 2;
    px.blendRect (100, 118, 24, 3, juce::Colours::black, 0.3f);   // a shadow
    px.spriteScaled (walk[frame], 112 - 9, 118 - walk[0].h * k + by, k, false);
    if (heavy) px.spriteScaled (walk[frame], 112 - 8, 118 - walk[0].h * k + by, k, false);

    for (const auto& b : bits) px.set ((int) b.x, (int) b.y, b.c);
    if (flash > 0.0f)
        for (int s = 0; s < 4; ++s) px.set (112 + (s - 2) * 4 + (view.foot ? 4 : -4), 116 - (int) (flash * 8.0f) - s % 2 * 2, rgb (0xfff0b0));

    if (dropping)
    {
        px.blendRect (0, 0, W, H, juce::Colours::black, 0.6f);
        px.text ("DROP TO LOAD", 76, 50, rgb (0xf1e8d2));
        px.text ("YOUR FOOTSTEP", 70, 62, rgb (0xd9a441));
    }
}

void RoadScene::sceneDown (juce::Point<float>, const juce::MouseEvent&)
{
    typed.sendCommand (cmdStep);
}

//==============================================================================
Exporter::Exporter (WayfarerProcessor& p) : proc (p) {}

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
        if (i == pStep || i == pDry || i == pTrigger || i == pSensitivity || i == pWalk) continue;   // they don't change a render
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
    const juce::String what = juce::String (kSurfaces[juce::jlimit (0, kNumSurfaces - 1, (int) std::lround (params[(size_t) pSurface]))]) + " "
                            + kFootwears[juce::jlimit (0, kNumFootwear - 1, (int) std::lround (params[(size_t) pFootwear]))] + " "
                            + kGaits[juce::jlimit (0, kNumGaits - 1, (int) std::lround (params[(size_t) pGait]))];
    const auto folder = sk::render::renderFolder ("Wayfarer");
    const auto stamp = juce::Time::getCurrentTime().formatted ("%H%M%S");
    const auto h = lastHash;
    auto sess = session;
    sess->done.store (0);
    sess->total.store (n);

    renderer.request ([params, a, m, rate, n, seed, what, folder, stamp, h, sess] (juce::File& out, const std::atomic<bool>& cancel)
    {
        juce::StringArray made;
        auto fail = [&made] { for (auto& f : made) juce::File (f).deleteFile(); return false; };
        sess->done.store (0);
        for (int k = 0; k < n; ++k)
        {
            std::vector<float> L, R;
            if (! renderVariation (params, rate, a, m, k, cancel, L, R)) return fail();
            const auto base = juce::File::createLegalFileName ("Wayfarer - " + what + " - seed " + juce::String (variationSeed (seed, k)) + " - " + stamp);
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
    else sk::render::renderFolder ("Wayfarer").revealToUser();
}

//==============================================================================
ExportChip::ExportChip (WayfarerProcessor& p, Exporter& e) : proc (p), exporter (e)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip ("Drag every variation (a walk of Length seconds each) onto your DAW at once. Right-click to save them into a folder.");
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
    else t = "DRAG " + juce::String (f.size()) + (f.size() == 1 ? " WALK" : " WALKS");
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
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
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
SeedRow::SeedRow (WayfarerProcessor& p) : proc (p)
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
ChoiceRow::ChoiceRow (WayfarerProcessor& p, int param, int labelWidth) : proc (p), index (param), labelW (labelWidth)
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
    const int room = getWidth() - 12 - (labelW + 12) - 6;   // a long name ("LEATHER BOOT") would touch both arrows: draw it smaller
    const int sc = sk::cantrip::textWidth (v, 2) > room ? 1 : 2;
    sk::cantrip::drawText (g, v, mid - sk::cantrip::textWidth (v, sc) / 2, sc == 2 ? 4 : 7, sc, P.ink);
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
WalkRow::WalkRow (WayfarerProcessor& p) : proc (p)
{
    setTooltip (juce::String (help (pWalk)));
}

void WalkRow::paint (juce::Graphics& g)
{
    const auto& P = sk::cantrip::pal();
    const bool on = proc.getParam (pWalk) > 0.5f;
    sk::cantrip::drawText (g, "WALK", 0, 2, 2, isMouseOver() ? P.ink : P.dim);
    g.setColour (P.well); g.fillRect (104, 1, 16, 16);
    g.setColour (P.edge); g.drawRect (104, 1, 16, 16, 2);
    if (on) { g.setColour (P.gold); g.fillRect (109, 6, 6, 6); }
}

void WalkRow::mouseDown (const juce::MouseEvent&)
{
    proc.setParamFromUi (pWalk, proc.getParam (pWalk) > 0.5f ? 0.0f : 1.0f);
    repaint();
}

//==============================================================================
WayfarerEditor::WayfarerEditor (WayfarerProcessor& p)
    : Editor (p, { "Wayfarer", sk::ui::Emblem::stairs,
                   "A footstep generator for games and film. The track is only a trigger, or it walks by itself while the transport plays "
                   "(or Walk is on). Pick the Surface, the Footwear and the Gait; Weight, Pace, Stagger and Left-Right make it a person. "
                   "Trigger Input Hits makes every hit on your track one step. Press the button, or click the road, to take a step. "
                   "Drop a short recording of one footstep on the window and it replaces the heel and toe contact. "
                   "The export renders every variation by itself: drag them all into your DAW. The same Seed always gives the same walk." }),
      typed (p), scene (p), exporter (p), chip (p, exporter), surfaceRow (p, pSurface, 100), footwearRow (p, pFootwear, 100), gaitRow (p, pGait, 100), walkRow (p), seedRow (p)
{
    setScene (scene);
    row (surfaceRow);
    row (footwearRow);
    row (gaitRow);
    row (walkRow);
    button ("STEP", [this] { typed.sendCommand (cmdStep); });
    placeUnder (chip);

    settingPage ("Walk");
    setting (pWeight);
    setting (pPace);
    setting (pSync);
    setting (pStagger);
    setting (pLeftRight);
    setting (pTrigger);
    setting (pSensitivity);
    setting (pWalk);
    setting (pStep);

    settingPage ("Ground");
    setting (pWetness);
    setting (pDistance);
    setting (pBody);
    setting (pShoe);
    setting (pTexture);
    setting (pWidth);
    setting (pRecording);
    settingButton ("LOAD STEPS", [this] { browseSteps(); });
    settingButton ("BUILT-IN", [this] { forgetSteps(); });

    settingPage ("Export");
    settingRow (seedRow);
    setting (pVariations);
    setting (pLength);
    settingButton ("NEW SEED", [this] { typed.setParamFromUi (pSeed, (float) (1 + juce::Random::getSystemRandom().nextInt (9999))); });
    settingButton ("RENDER AGAIN", [this] { exporter.renderNow(); });
    settingButton ("SAVE ALL...", [this] { exporter.saveAll(); });

    settingPage ("Output");
    setting (pDry);
    setting (pOutput);
    setting (pCeiling);
    outputSettings();
}

bool WayfarerEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void WayfarerEditor::filesDropped (const juce::StringArray& files, int, int)
{
    scene.dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { loadSteps (juce::File (f)); return; }
}

void WayfarerEditor::loadSteps (const juce::File& f)
{
    juce::String err;
    if (sk::render::loadFileToSlot (typed, f, 0, 12.0, err))
    {
        typed.state->state.setProperty ("stepSound", f.getFileNameWithoutExtension(), nullptr);
        exporter.bumpMemory();
    }
    else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Wayfarer", err);
}

void WayfarerEditor::browseSteps()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a footstep recording", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<WayfarerEditor> (this)] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            const auto f = fc.getResult();
            if (f != juce::File()) safe->loadSteps (f);
        });
}

void WayfarerEditor::forgetSteps()
{
    sk::render::setMemorySlot (typed, 0, {}, 48000.0, 0.0f);
    typed.state->state.setProperty ("stepSound", "", nullptr);
    exporter.bumpMemory();
}

void WayfarerEditor::tick()
{
    exporter.poll();
    gaitRow.repaint(); walkRow.repaint();
    chip.repaint();
    surfaceRow.repaint();
    footwearRow.repaint();
}

void WayfarerEditor::footer (juce::String& left, juce::String& right)
{
    const int seed = (int) std::lround (typed.getParam (pSeed));
    const int n = (int) std::lround (typed.getParam (pVariations));
    left = "Seed " + juce::String (seed) + "  -  " + juce::String (n) + (n == 1 ? " walk of " : " walks of ")
         + juce::String ((int) std::lround (typed.getParam (pLength))) + " s";
    Dsp::View v;
    const bool rec = typed.copyView (v) && v.recording;
    const auto name = typed.state->state.getProperty ("stepSound", "").toString();
    right = rec ? "Steps: " + (name.isNotEmpty() ? name.substring (0, 16) : juce::String ("yours"))
                : juce::String (kSurfaces[juce::jlimit (0, kNumSurfaces - 1, (int) std::lround (typed.getParam (pSurface)))]);
}
