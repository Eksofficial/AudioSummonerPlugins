#include "MimicEditor.h"

using namespace mmc;
using sk::cantrip::rgb;
namespace af = sk::affix;

namespace
{
    void mimicPalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff150f1a); P.edge = juce::Colour (0xff4a3658); P.gold = juce::Colour (0xffd9a441);
        P.ink = juce::Colour (0xfff1e6f4); P.dim = juce::Colour (0xff9a88a6); P.well = juce::Colour (0xff0a070d);
        P.btn = juce::Colour (0xff8a5414); P.btnInk = juce::Colour (0xfffff3dc);
    }
    uint32_t argbOf (juce::Colour c) { return c.getARGB(); }
}

juce::AudioProcessorEditor* MimicTraits::createEditor (sk::SkProcessorBase& p)
{
    mimicPalette();
    return sk::cantrip::makeEditor<MimicEditor> (static_cast<MimicProcessor&> (p));
}

//==============================================================================
Vault::Vault (MimicProcessor& p, MimicEditor& e) : Scene (p), typed (p), owner (e)
{
    const std::map<char, uint32_t> ic { { 'G', rgb (0xfff0a0) }, { 'g', rgb (0xe8b84a) }, { 'd', rgb (0xa8742a) }, { 'S', rgb (0xdfe6ee) }, { 's', rgb (0x9aa6b2) },
                                        { 'W', rgb (0xf0e8d8) }, { 'e', rgb (0x1a0f0a) }, { 'L', rgb (0x9a6e44) }, { 'l', rgb (0x6a4a2a) }, { 'R', rgb (0xff5a6a) },
                                        { 'F', rgb (0xffa83a) }, { 'Y', rgb (0xfff0a0) }, { 'B', rgb (0x6aa8ff) } };
    using sk::cantrip::makeSprite;
    icons.push_back (makeSprite ({ "...LL.", "..LllL", "..LllL", "...LL.", "...l..", "...l..", "...l..", "...l..", "...l.." }, ic));                 // 0 spoon
    icons.push_back (makeSprite ({ "LLLLL..", "LllllLL", "Lllll.L", "Lllll.L", "LllllLL", "LllllL.", ".LLLL.." }, ic));                              // 1 mug
    icons.push_back (makeSprite ({ ".SSSSSS.", "SSSSSSSS", "SseeeesS", "SSSSSSSS", "Ss.ee.sS", "S..ee..S" }, ic));                                   // 2 helm
    icons.push_back (makeSprite ({ "..ss..", ".s..s.", "ssssss", "sYFFYs", "sFYYFs", "sYFFYs", "ssssss" }, ic));                                     // 3 lantern
    icons.push_back (makeSprite ({ "GggggggG", "GggggggG", ".Gggggd.", "..Ggd...", "...gd...", "..gggd..", ".ggggdd." }, ic));                       // 4 chalice
    icons.push_back (makeSprite ({ "g..g..g", "gg.g.gg", "ggggggg", "gRgBgRg", "ggggggg" }, ic));                                                    // 5 crown
    icons.push_back (makeSprite ({ "..BB..", ".gggg.", "gg..gg", "g....g", "gg..gg", ".gggg." }, ic));                                               // 6 ring
    icons.push_back (makeSprite ({ ".WWWWWW.", "WWWWWWWW", "WeeWWeeW", "WWWWWWWW", ".WWeeWW.", ".WeWeWe." }, ic));                                   // 7 skull
    icons.push_back (makeSprite ({ "..F..", ".FYF.", "..Y..", ".WWW.", ".WWW.", ".WWW.", ".WWW.", "lllll" }, ic));                                   // 8 candle
    buildRoom();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

const sk::cantrip::Sprite& Vault::iconFor (int chest, int seed) const
{
    static const int map[4][5] = { { 0, 1, 0, 0, 1 }, { 2, 2, 3, 3, 2 }, { 4, 5, 6, 6, 4 }, { 7, 7, 8, 8, 7 } };
    return icons[(size_t) map[juce::jlimit (0, 3, chest)][juce::jlimit (0, 4, seed % 5)]];
}

void Vault::buildRoom()
{
    room.assign ((size_t) (W * H), 0u);
    juce::Random r (11);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            uint32_t c;
            if (y < 84)
            {
                const int row = y / 8, off = (row % 2) * 6;
                const bool j = (y % 8 == 0) || ((x + off) % 12 == 0);
                const float n = r.nextFloat();
                c = j ? rgb (0x120c16) : (n < 0.3f ? rgb (0x2a2033) : n < 0.85f ? rgb (0x30253b) : rgb (0x382c44));
                if (! j && (x + off) % 12 == 1) c = rgb (0x3e3150);
            }
            else
            {
                const float z = (y - 84) / 42.0f;
                const bool tile = ((int) (x / (10.0f + z * 10.0f)) + (y - 84) / 6) % 2;
                const float n = r.nextFloat();
                c = tile ? (n < 0.5f ? rgb (0x231a29) : rgb (0x271d2e)) : (n < 0.5f ? rgb (0x2c2234) : rgb (0x30263a));
            }
            room[(size_t) (y * W + x)] = c;
        }
    for (int x = 0; x < W; ++x) { room[(size_t) (83 * W + x)] = rgb (0x120c16); room[(size_t) (84 * W + x)] = rgb (0x120c16); }
    // braziers
    for (int bx : { 24, 192 })
        for (int y = 64; y < 86; ++y)
            for (int x = -4; x < 5; ++x)
            {
                uint32_t c = y < 68 ? rgb (0x5a4a3a) : rgb (0x1a1210);
                if (y < 68 && (x == -4 || x == 4)) c = rgb (0x3a2c22);
                if (y >= 68 && std::abs (x) > 2) continue;
                room[(size_t) (y * W + bx + x)] = c;
            }
    // a banner on the wall
    for (int y = 8; y < 40; ++y)
        for (int x = 100; x < 124; ++x)
        {
            const bool edge = x == 100 || x == 123;
            const bool tip = y > 34 && std::abs (x - 112) < (y - 34) * 2;
            if (tip) continue;
            room[(size_t) (y * W + x)] = edge ? rgb (0xd9a441) : rgb (0x5a1e3a);
        }
    for (int y = 14; y < 28; ++y) room[(size_t) (y * W + 112)] = rgb (0xd9a441);
    for (int x = 106; x < 119; ++x) room[(size_t) (19 * W + x)] = rgb (0xd9a441);
}

void Vault::startShake (int rarity, float seconds, bool isMimic)
{
    st = State::shaking; age = 0.0f; shakeLen = seconds; targetRarity = rarity; pendingMimic = isMimic;
}

void Vault::showItem (const af::Item& it)
{
    shown = it; st = State::open; age = 0.0f;
    coins.clear();
    if (it.rarity >= 4) for (int k = 0; k < (it.rarity == 5 ? 60 : 35); ++k) coins.push_back ({ rnd.nextFloat() * W, -rnd.nextFloat() * 120.0f, 40.0f + rnd.nextFloat() * 50.0f });
}

void Vault::startMimic() { st = State::mimic; age = 0.0f; mimicHp = 6; }
void Vault::mimicDefeated() { hitFlash = 0.4f; }
void Vault::mimicLeaves() { st = State::idle; age = 0.0f; }

void Vault::update (float dt)
{
    typed.copyView (view);
    age += dt;
    hitFlash = juce::jmax (0.0f, hitFlash - dt);
    if (st == State::shaking && age >= shakeLen)
    {
        if (pendingMimic) { pendingMimic = false; owner.revealNow(); }   // (the editor decides: mimic or item)
        else owner.revealNow();
    }
    if (st == State::open && age > 6.0f) st = State::idle;
    for (auto& c : coins) { c.y += c.vy * dt; c.vy += 60.0f * dt; }
}

void Vault::render (sk::cantrip::Pix& px)
{
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) px.set (x, y, room[(size_t) (y * W + x)]);
    const float t = (float) time;
    // brazier fires
    for (int bx : { 24, 192 })
    {
        const int f = (int) (t * 12.0f + bx) % 3;
        px.rect (bx - 3, 58 - f, 7, 6 + f, rgb (0xe8601e));
        px.rect (bx - 2, 59 - f, 5, 4 + f, rgb (0xffa83a));
        px.rect (bx - 1, 61, 3, 3, rgb (0xfff0a0));
        for (int y = 40; y < 90; ++y)
            for (int x = bx - 26; x < bx + 26; ++x)
            {
                const float d = std::hypot ((float) (x - bx), (float) (y - 62) * 1.3f) / 26.0f;
                if (d < 1.0f) px.blend (x, y, juce::Colour (0xffff9a3a), 0.12f * (1.0f - d));
            }
    }

    const juce::Colour rc = af::rarityColour (st == State::open ? shown.rarity : targetRarity);
    const int cx = 112, cy = 100;
    int shake = 0;
    if (st == State::shaking)
    {
        const float u = juce::jlimit (0.0f, 1.0f, age / shakeLen);
        shake = (int) std::lround (std::sin (t * 60.0f) * u * 2.5f);
        // light leaking from the lid, flickering through the rarities (near misses...)
        const int shownR = u < 0.85f ? juce::jlimit (0, 5, (int) (u * (targetRarity + 2)) % (targetRarity + 2)) : targetRarity;
        const auto leak = af::rarityColour (shownR);
        for (int x = cx - 11; x < cx + 12; ++x) px.blend (x + shake, cy - 13, leak, 0.4f + 0.5f * u);
    }

    // beams and the rising item
    if (st == State::open)
    {
        const float k = juce::jmin (1.0f, age / 0.3f);
        const float fade = age > 4.5f ? juce::jmax (0.0f, 1.0f - (age - 4.5f) / 1.5f) : 1.0f;
        for (int b = -3; b <= 3; ++b)
            for (int y = 0; y < cy - 10; ++y)
            {
                const float w = 2.0f + (cy - 10 - y) * 0.08f;
                const float xc = cx + b * 14.0f * (1.0f - (float) y / (cy - 10)) * 0.0f + b * (cy - 10 - y) * 0.22f;
                for (int x = (int) (xc - w); x <= (int) (xc + w); ++x) px.blend (x, y, rc, 0.16f * k * fade);
            }
        const auto& ic = iconFor (shown.chest, shown.seed);
        const int iy = (int) (cy - 24 - juce::jmin (1.0f, age / 0.6f) * 22.0f - std::sin (t * 2.5f) * 1.5f);
        for (int y = -3; y < ic.h + 3; ++y) for (int x = -3; x < ic.w + 3; ++x) px.blend (cx - ic.w / 2 + x, iy + y, rc, 0.25f * fade);
        px.sprite (ic, cx - ic.w / 2, iy);
        for (int s = 0; s < 12; ++s)
        {
            const float a = s * 0.52f + t * 1.6f, rr = 10.0f + std::fmod (t * 18.0f + s * 7.0f, 22.0f);
            px.set ((int) (cx + std::cos (a) * rr), (int) (iy + 5 + std::sin (a) * rr * 0.6f), s % 2 ? argbOf (rc) : rgb (0xfff4c0));
        }
        for (auto& c : coins)
            if (c.y > 0 && c.y < H) { px.rect ((int) c.x, (int) c.y, 2, 2, rgb (0xe8b84a)); px.set ((int) c.x, (int) c.y, rgb (0xfff6c0)); }
    }

    // the chest (or the mimic)
    const bool mimic = st == State::mimic;
    const int bob = mimic ? (int) std::abs (std::sin (t * 7.0f) * 4.0f) : 0;
    const int x0 = cx - 12 + shake, y0 = cy - 8 - bob;
    px.blendRect (x0 - 1, cy + 8, 26, 3, juce::Colours::black, 0.45f);
    auto body = [&] (uint32_t wood, uint32_t woodHi, uint32_t woodLo)
    {
        px.rect (x0, y0 + 4, 24, 12, rgb (0x2a160c));
        px.rect (x0 + 1, y0 + 5, 22, 10, wood);
        px.rect (x0 + 1, y0 + 5, 22, 2, woodHi);
        px.rect (x0 + 1, y0 + 13, 22, 2, woodLo);
        px.rect (x0 + 3, y0 + 5, 2, 10, rgb (0xe8b84a)); px.rect (x0 + 19, y0 + 5, 2, 10, rgb (0xe8b84a));
        px.rect (x0 + 3, y0 + 5, 1, 10, rgb (0xfff0a0)); px.rect (x0 + 19, y0 + 5, 1, 10, rgb (0xfff0a0));
    };
    const int chest = juce::jlimit (0, 3, (int) std::lround (param (pChest)));
    const uint32_t woods[4][3] = { { 0x8a5a30, 0xa8743e, 0x5e3a1e }, { 0x5a626c, 0x8a929c, 0x3a4048 }, { 0xb8902a, 0xe8c050, 0x8a6a1a }, { 0x3a2a3a, 0x5a4058, 0x221824 } };
    const auto* wc = woods[chest];
    if (hitFlash > 0.0f) body (rgb (0xffffff), rgb (0xffffff), rgb (0xdddddd));
    else body (rgb (wc[0]), rgb (wc[1]), rgb (wc[2]));
    if (st == State::open)
    {
        px.rect (x0 + 1, y0 + 3, 22, 2, argbOf (rc));
        px.rect (x0, y0 - 6, 24, 4, rgb (0x2a160c)); px.rect (x0 + 1, y0 - 5, 22, 2, rgb (wc[0]));
        px.rect (x0 + 3, y0 - 5, 2, 2, rgb (0xe8b84a)); px.rect (x0 + 19, y0 - 5, 2, 2, rgb (0xe8b84a));
    }
    else if (mimic)
    {
        // jaws open and shut, teeth, a tongue and two eyes
        const int jaw = 3 + (int) (std::abs (std::sin (t * 7.0f)) * 5.0f);
        px.rect (x0, y0 - 2 - jaw, 24, 6, rgb (0x2a160c)); px.rect (x0 + 1, y0 - 1 - jaw, 22, 4, rgb (wc[1]));
        px.rect (x0 + 1, y0 + 3 - jaw, 22, jaw + 2, rgb (0x3a0a12));
        for (int k = 0; k < 6; ++k) { px.set (x0 + 2 + k * 4, y0 + 3 - jaw, rgb (0xf6f1e6)); px.set (x0 + 3 + k * 4, y0 + 3, rgb (0xf6f1e6)); px.set (x0 + 3 + k * 4, y0 + 4 - jaw, rgb (0xf6f1e6)); }
        px.rect (x0 + 9, y0 + 2, 7, 2, rgb (0xd8506a));
        px.rect (x0 + 5, y0 - 4 - jaw, 3, 2, rgb (0xffd23a)); px.rect (x0 + 16, y0 - 4 - jaw, 3, 2, rgb (0xffd23a));
        px.set (x0 + 6, y0 - 4 - jaw, rgb (0x1a0806)); px.set (x0 + 17, y0 - 4 - jaw, rgb (0x1a0806));
        for (int k = 0; k < 6; ++k) px.rect (x0 + k * 4 + 1, y0 - 14, 3, 2, k < mimicHp ? rgb (0xe83a2a) : rgb (0x3a1a1a));
    }
    else
    {
        px.rect (x0, y0 - 2, 24, 7, rgb (0x2a160c)); px.rect (x0 + 1, y0 - 1, 22, 5, rgb (wc[1]));
        px.rect (x0 + 2, y0 - 1, 20, 1, rgb (0xfff4dd)); px.blendRect (x0 + 2, y0 - 1, 20, 1, juce::Colour (wc[1] | 0xff000000u), 0.6f);
        px.rect (x0 + 3, y0 - 1, 2, 5, rgb (0xe8b84a)); px.rect (x0 + 19, y0 - 1, 2, 5, rgb (0xe8b84a));
        px.rect (x0 + 10, y0 + 2, 4, 5, rgb (0xe8b84a)); px.rect (x0 + 11, y0 + 4, 2, 2, rgb (0x2a160c));
        if (st == State::idle)   // a slow inviting glint
        {
            const int gx = x0 + (int) std::fmod (t * 10.0f, 40.0f);
            if (gx < x0 + 23) px.set (gx, y0, rgb (0xfffff0));
        }
    }

    // the item banner
    const bool banner = st == State::open || st == State::idle;
    if (banner)
    {
        const auto it = st == State::open ? shown : owner.current();
        const auto c = af::rarityColour (it.rarity);
        juce::String name = af::itemName (it).toUpperCase();
        if (name.length() > 36) name = name.substring (0, 36);
        const int w = name.length() * 6 + 8;
        const int bx = W / 2 - w / 2, by = 46;
        px.blendRect (bx, by, w, 22, juce::Colour (0xff0a070d), 0.85f);
        for (int x = bx; x < bx + w; ++x) { px.set (x, by, argbOf (c)); px.set (x, by + 21, argbOf (c)); }
        px.text (name, bx + 4, by + 3, argbOf (c));
        juce::String line;
        for (int i = 0; i < 4; ++i)
            if (it.type[(size_t) i] > 0)
            {
                if (line.isNotEmpty()) line << " ";
                line << juce::String (af::kTypeNames[it.type[(size_t) i]]).toUpperCase().removeCharacters (" ").substring (0, 7);
            }
        if (line.length() > 36) line = line.substring (0, 36);
        px.text (line, W / 2 - line.length() * 3, by + 12, rgb (0xc8b8d8), 0u);
        if (st == State::idle) px.text (juce::String (af::kRarities[it.rarity]).toUpperCase(), 4, 4, argbOf (c));
    }
    if (st == State::mimic) px.text ("IT'S A MIMIC! CLICK IT!", W / 2 - 69, 30, rgb (0xff5a4a));
    else if (st == State::idle && (int) (t * 1.5f) % 3 == 0) px.text ("OPEN", W / 2 - 12, 118, rgb (0x9a88a6), 0u);
}

void Vault::sceneDown (juce::Point<float> p, const juce::MouseEvent&)
{
    if (! onChest (p)) return;
    if (st == State::mimic) { hitFlash = 0.12f; owner.hitMimic(); }
}

void Vault::sceneMove (juce::Point<float> p)
{
    setMouseCursor (st == State::mimic && onChest (p) ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
}

//==============================================================================
void StashRow::paint (juce::Graphics& g)
{
    const auto& P = sk::cantrip::pal();
    sk::cantrip::drawText (g, "STASH", 0, 4, 2, P.dim);
    const auto cur = af::encode (owner.current());
    for (int i = 0; i <= kVisible; ++i)
    {
        const juce::Rectangle<int> r (70 + i * 27, 0, 24, 22);
        g.setColour (P.well); g.fillRect (r);
        if (i < (int) owner.stash.size() && i < kVisible)
        {
            const auto& it = owner.stash[(size_t) i];
            const auto rc = af::rarityColour (it.rarity);
            const bool on = i < (int) owner.stacked.size() && owner.stacked[(size_t) i];
            const bool heard = owner.solo == -2 ? on : owner.solo == i;
            if (heard) { g.setColour (rc.withAlpha (0.35f)); g.fillRect (r.reduced (1)); }
            g.setColour (owner.solo >= -1 && owner.solo != i ? rc.withAlpha (0.35f) : rc);
            g.drawRect (r, af::encode (it) == cur || heard ? 2 : 1);
            sk::cantrip::drawText (g, juce::String (af::kRarities[it.rarity]).substring (0, 1), r.getX() + 7, r.getY() + 4, 2, rc, false);
            if (owner.solo == i) sk::cantrip::drawText (g, "S", r.getRight() - 6, r.getY() + 1, 1, P.gold, false);
            else if (on) { g.setColour (P.gold); g.fillRect (r.getRight() - 5, r.getY() + 2, 3, 3); }
        }
        else if (i == juce::jmin ((int) owner.stash.size(), kVisible))
        {
            g.setColour (P.edge); g.drawRect (r, 1);
            sk::cantrip::drawText (g, "+", r.getX() + 7, r.getY() + 4, 2, P.gold, false);
            break;
        }
        else { g.setColour (P.edge); g.drawRect (r, 1); }
    }
    if (dragged && dragTo >= 0)
    {
        g.setColour (P.gold);
        g.fillRect (70 + dragTo * 27 - 2, 0, 3, 22);
    }
    if (owner.solo >= -1)
        sk::cantrip::drawText (g, owner.solo == -1 ? "SOLO: WORN" : "SOLO", 70 + (kVisible + 1) * 27 + 4, 4, 2, P.gold, false);
}

void StashRow::mouseMove (const juce::MouseEvent& e)
{
    const int i = (e.x - 70) / 27;
    if (e.x >= 70 && i >= 0 && i < (int) owner.stash.size() && i < kVisible)
    {
        const auto& it = owner.stash[(size_t) i];
        juce::String s = af::itemName (it) + "\n";
        for (int k = 0; k < 4; ++k)
            if (it.type[(size_t) k] > 0) s << af::kTypeNames[it.type[(size_t) k]] << " " << juce::roundToInt (it.amount[(size_t) k] * 100.0f) << "%   ";
        s << "\nClick: stack it on what you wear (or take it off).  Drag: reorder.  Right-click: wear, solo or throw away.";
        setTooltip (s);
    }
    else if (e.x < 70) setTooltip ("Click to solo what you're wearing (click again to hear everything).");
    else setTooltip ("+ keeps what you're wearing in the stash.");
}

void StashRow::mouseDown (const juce::MouseEvent& e)
{
    if (e.x < 70) { owner.setSolo (owner.solo == -1 ? -2 : -1); repaint(); return; }   // "STASH" label: solo the worn item
    const int i = (e.x - 70) / 27;
    if (i < 0 || i > kVisible) return;
    if (i < (int) owner.stash.size() && i < kVisible)
    {
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m;
            const bool on = i < (int) owner.stacked.size() && owner.stacked[(size_t) i];
            m.addItem (1, on ? "Take it off the stack" : "Stack it (add its effect)");
            m.addItem (2, owner.solo == i ? "Stop soloing" : "Solo (hear only this item)");
            m.addItem (3, "Wear it");
            m.addSeparator();
            m.addItem (4, "Throw it away");
            m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
            m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<StashRow> (this), i] (int r)
            {
                if (safe == nullptr || ! juce::isPositiveAndBelow (i, (int) safe->owner.stash.size())) return;
                auto& o = safe->owner;
                if (r == 1) o.toggleStack (i);
                else if (r == 2) o.setSolo (o.solo == i ? -2 : i);
                else if (r == 3) o.wear (o.stash[(size_t) i]);
                else if (r == 4) o.removeFromStash (i);
                safe->repaint();
            });
            return;
        }
        dragFrom = i; dragTo = i; dragged = false;   // a click (stack) is decided on mouse-up
        return;
    }
    else if (i == juce::jmin ((int) owner.stash.size(), kVisible)) owner.keepCurrent();
    repaint();
}

int StashRow::slotAt (int x) const
{
    return juce::jlimit (0, juce::jmax (0, juce::jmin ((int) owner.stash.size(), kVisible) - 1), (x - 70) / 27);
}

void StashRow::mouseDrag (const juce::MouseEvent& e)
{
    if (dragFrom < 0) return;
    if (! dragged && e.getDistanceFromDragStart() < 4) return;
    dragged = true;
    dragTo = slotAt (e.x);
    repaint();
}

void StashRow::mouseUp (const juce::MouseEvent&)
{
    const int from = dragFrom, to = dragTo;
    const bool was = dragged;
    dragFrom = dragTo = -1; dragged = false;
    if (from < 0) return;
    if (was) { if (to != from) owner.moveStash (from, to); }
    else owner.toggleStack (from);
    repaint();
}

void MimicEditor::Pity::paint (juce::Graphics& g)
{
    if (ed == nullptr) return;
    const auto s = "PITY " + juce::String (ed->pity()) + "/20";
    sk::cantrip::drawText (g, s, (getWidth() - sk::cantrip::textWidth (s, 2)) / 2, 4, 2, sk::cantrip::pal().dim);
}

//==============================================================================
MimicEditor::MimicEditor (MimicProcessor& p)
    : Editor (p, { "Mimic", sk::ui::Emblem::chest,
                   "Open chests for items, and every item is an effect on your track. Rarer items carry more and stronger affixes. "
                   "Wooden chests lean warm, Iron crushed and metallic, Gilded shiny (better odds), Cursed dark and strange - big rewards, "
                   "but watch out for mimics: click them until they give up, and they drop something good. "
                   "Keep items in your stash (+). Click a stash item to stack it: its effect adds to what you wear, so effects pile up. "
                   "Drag stash items to reorder them. Right-click one to wear it, solo it or throw it away; click STASH to solo what you wear. The pity meter guarantees an Epic "
                   "within 20 chests. What you wear and stack is saved with your project and can be automated." }),
      typed (p), vault (p, *this)
{
    setScene (vault);
    bar (pMix, "Effect");
    bar (pFanfare, "Fanfare");
    row (stashRow);
    button ("OPEN", [this] { open(); });
    pityLabel.ed = this;
    placeUnder (pityLabel);
    setting (pOutput);
    setting (pCeiling);
    outputSettings();
    settingButton ("RESET", [this] { resetAll(); });

    readStash();
}

void MimicEditor::readStash()
{
    stash.clear();
    lastStash = stashText();
    af::Item it;
    for (auto& tok : juce::StringArray::fromTokens (proc.state->state.getProperty ("stash", "").toString(), ";", ""))
        if (af::decode (tok, it)) stash.push_back (it);
    const auto on = proc.state->state.getProperty ("stashOn", "").toString();
    stacked.assign (stash.size(), false);
    for (int i = 0; i < (int) stash.size() && i < on.length(); ++i) stacked[(size_t) i] = on[i] == '1';
    solo = juce::jlimit (-2, (int) stash.size() - 1, (int) proc.state->state.getProperty ("solo", -2));
}

MimicEditor::~MimicEditor()
{
    // closing mid-show: you still get your item
    if (havePending) { wear (pending); havePending = false; }
    if (vault.state() == Vault::State::mimic) typed.postEvent (evBite, 0.0f);
}

af::Item MimicEditor::current() const
{
    af::Item it;
    it.rarity = juce::roundToInt (typed.getParam (pRarity));
    it.chest = juce::roundToInt (typed.getParam (pItemChest));
    it.seed = juce::roundToInt (typed.getParam (pSeed));
    for (int i = 0; i < 4; ++i)
    {
        it.type[(size_t) i] = juce::roundToInt (typed.getParam (pT1 + i * 2));
        it.amount[(size_t) i] = typed.getParam (pA1 + i * 2) / 100.0f;
    }
    return it;
}

void MimicEditor::wear (const af::Item& it)
{
    typed.setParamFromUi (pRarity, (float) it.rarity);
    typed.setParamFromUi (pItemChest, (float) it.chest);
    typed.setParamFromUi (pSeed, (float) it.seed);
    for (int i = 0; i < 4; ++i)
    {
        typed.setParamFromUi (pT1 + i * 2, (float) it.type[(size_t) i]);
        typed.setParamFromUi (pA1 + i * 2, it.type[(size_t) i] > 0 ? std::round (it.amount[(size_t) i] * 100.0f) : 0.0f);
    }
}

void MimicEditor::saveStash()
{
    juce::StringArray s;
    for (auto& it : stash) s.add (af::encode (it));
    proc.state->state.setProperty ("stash", s.joinIntoString (";"), nullptr);
    juce::String on;
    stacked.resize (stash.size(), false);
    for (bool b : stacked) on << (b ? "1" : "0");
    proc.state->state.setProperty ("stashOn", on, nullptr);
    lastStash = stashText();
    // the host opened another state while the window was open: show its stash (the next save wrote over it)
    if (stashText() != lastStash) { readStash(); repaint(); }
    proc.state->state.setProperty ("solo", solo, nullptr);
}

// The stacked items (or the soloed one) become the Stack parameters; the worn
// item is heard unless a stash item is soloed.
void MimicEditor::applyStack()
{
    std::array<float, af::kNumTypes> a {};
    for (int i = 0; i < (int) stash.size(); ++i)
    {
        const bool use = solo == -2 ? (i < (int) stacked.size() && stacked[(size_t) i]) : solo == i;
        if (! use) continue;
        const auto& it = stash[(size_t) i];
        for (int k = 0; k < 4; ++k)
        {
            const int t = it.type[(size_t) k];
            if (t > 0) a[(size_t) t] = 1.0f - (1.0f - a[(size_t) t]) * (1.0f - it.amount[(size_t) k]);
        }
    }
    for (int t = 1; t < af::kNumTypes; ++t) typed.setParamFromUi (pStack1 + t - 1, std::round (a[(size_t) t] * 100.0f));
    typed.setParamFromUi (pWornOn, solo == -2 || solo == -1 ? 1.0f : 0.0f);
    saveStash();
}

void MimicEditor::toggleStack (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) stash.size())) return;
    stacked.resize (stash.size(), false);
    stacked[(size_t) i] = ! stacked[(size_t) i];
    if (solo >= 0) solo = -2;   // stacking ends a solo
    applyStack();
}

void MimicEditor::setSolo (int i)
{
    solo = juce::jlimit (-2, (int) stash.size() - 1, i);
    applyStack();
}

void MimicEditor::removeFromStash (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) stash.size())) return;
    stash.erase (stash.begin() + i);
    stacked.resize (stash.size() + 1, false);
    stacked.erase (stacked.begin() + i);
    if (solo == i) solo = -2; else if (solo > i) --solo;
    applyStack();
}

void MimicEditor::moveStash (int from, int to)
{
    const int n = (int) stash.size();
    if (! juce::isPositiveAndBelow (from, n) || ! juce::isPositiveAndBelow (to, n) || from == to) return;
    stacked.resize (stash.size(), false);
    const auto it = stash[(size_t) from];
    const bool on = stacked[(size_t) from];
    stash.erase (stash.begin() + from);
    stacked.erase (stacked.begin() + from);
    stash.insert (stash.begin() + to, it);
    stacked.insert (stacked.begin() + to, on);
    if (solo == from) solo = to;
    else if (solo >= 0 && from < solo && to >= solo) --solo;
    else if (solo >= 0 && from > solo && to <= solo) ++solo;
    applyStack();
}

void MimicEditor::keepCurrent()
{
    const auto c = current();
    for (auto& it : stash) if (af::encode (it) == af::encode (c)) return;
    stash.insert (stash.begin(), c);
    stacked.insert (stacked.begin(), true);
    if (solo >= 0) ++solo;
    if ((int) stash.size() > StashRow::kVisible)
    {
        stash.resize ((size_t) StashRow::kVisible);
        stacked.resize ((size_t) StashRow::kVisible);
        if (solo >= StashRow::kVisible) solo = -2;
    }
    applyStack();
}

int MimicEditor::pity() const { return (int) proc.state->state.getProperty ("pity", 0); }
void MimicEditor::setPity (int v) { proc.state->state.setProperty ("pity", v, nullptr); }

int MimicEditor::found() const
{
    const auto f = proc.state->state.getProperty ("found", "").toString();
    int n = 0;
    for (auto ch : f) if (ch == '1') ++n;
    return n;
}

void MimicEditor::markFound (const af::Item& it)
{
    auto f = proc.state->state.getProperty ("found", "").toString();
    while (f.length() < af::kNumTypes * 6) f << "0";
    for (int i = 0; i < 4; ++i)
        if (it.type[(size_t) i] > 0)
        {
            const int k = it.type[(size_t) i] * 6 + it.rarity;
            f = f.substring (0, k) + "1" + f.substring (k + 1);
        }
    proc.state->state.setProperty ("found", f, nullptr);
}

void MimicEditor::open()
{
    if (vault.state() == Vault::State::shaking || vault.state() == Vault::State::mimic) return;
    const float roll = rnd.nextFloat();
    const int chest = roll < 0.40f ? 0 : (roll < 0.70f ? 1 : (roll < 0.90f ? 2 : 3));
    typed.setParamFromUi (pChest, (float) chest);
    const int p = pity() + 1;
    const bool guaranteed = p >= 20;
    // a mimic first (never on the guaranteed chest): then there is no item until you beat it
    pendingMimic = ! guaranteed && rnd.nextFloat() < (chest == 3 ? 0.15f : 0.06f);
    if (pendingMimic)
    {
        havePending = false;
        setPity (p);
    }
    else
    {
        pending = af::roll (rnd, chest, guaranteed);
        havePending = true;
        setPity (pending.rarity >= 3 ? 0 : p);
    }
    static const float anticipation[6] = { 0.7f, 0.8f, 1.0f, 1.3f, 1.7f, 2.2f };
    const float dur = pendingMimic ? 1.0f : anticipation[pending.rarity];
    typed.postEvent (evShake, dur);
    vault.startShake (pendingMimic ? 2 : pending.rarity, dur, pendingMimic);
}

void MimicEditor::revealNow()
{
    if (pendingMimic)
    {
        pendingMimic = false;
        typed.postEvent (evBite, 1.0f);
        vault.startMimic();
        mimicTimer = 0.0f;
        return;
    }
    if (! havePending) return;
    havePending = false;
    const auto prev = current();
    if (prev.rarity > 0 || prev.type[0] > 0)
        keepCurrent();
    wear (pending);
    markFound (pending);
    typed.postEvent (evReveal, (float) pending.rarity);
    vault.showItem (pending);
    stashRow.repaint();   // the stash and its worn-item highlight update at once
}

void MimicEditor::resetAll()
{
    stash.clear();
    stacked.clear();
    solo = -2;
    setPity (0);
    proc.state->state.setProperty ("found", "", nullptr);
    proc.state->state.setProperty ("stash", "", nullptr);
    proc.state->state.setProperty ("stashOn", "", nullptr);
    proc.state->state.setProperty ("solo", -2, nullptr);
    af::Item starter;
    starter.rarity = 0;
    starter.chest = 0;
    starter.seed = 0;
    starter.type[0] = 0;
    starter.amount[0] = 0.0f;
    wear (starter);
    applyStack();
    vault.mimicLeaves();
    repaint();
}

void MimicEditor::hitMimic()
{
    if (vault.state() != Vault::State::mimic) return;
    typed.postEvent (evHit, 0.0f);
    if (--vault.mimicHp > 0) return;
    // beaten: it gives up something good
    typed.postEvent (evBite, 0.0f);
    vault.mimicDefeated();
    const int chest = juce::roundToInt (typed.getParam (pChest));
    pending = af::roll (rnd, chest, false);
    if (pending.rarity < 2) { pending = af::roll (rnd, 2, false); pending.chest = chest; pending.rarity = juce::jmax (2, pending.rarity); }
    if (pending.rarity >= 3) setPity (0);
    havePending = true;
    vault.startShake (pending.rarity, 0.6f, false);
}

void MimicEditor::tick()
{
    if (vault.state() == Vault::State::mimic)
    {
        mimicTimer += 0.1f;
        if (mimicTimer > 12.0f) { typed.postEvent (evBite, 0.0f); vault.mimicLeaves(); }
    }
}

void MimicEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    left = juce::String (found()) + " / " + juce::String ((af::kNumTypes - 1) * 6) + " found";
}
