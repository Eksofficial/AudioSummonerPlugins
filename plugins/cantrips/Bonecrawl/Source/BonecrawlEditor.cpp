#include "BonecrawlEditor.h"

using namespace bcr;
using sk::cantrip::rgb;
namespace af = sk::affix;

namespace
{
    void crawlPalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff120d0b); P.edge = juce::Colour (0xff4f3a2c); P.gold = juce::Colour (0xffc9a25a);
        P.ink = juce::Colour (0xfff1e4d4); P.dim = juce::Colour (0xff9c8a78); P.well = juce::Colour (0xff080605);
        P.btn = juce::Colour (0xff3a2418); P.btnInk = juce::Colour (0xfff1e4d4);
    }
    const char* const kBaseNames[5] = { "Sword", "Ring", "Amulet", "Boots", "Helm" };
    std::string upper (const char* s) { std::string r (s); for (auto& c : r) c = (char) std::toupper ((unsigned char) c); return r; }
}

juce::String bcr::gearName (const Gear& g)
{
    if (g.type <= 0) return juce::String ("No ") + kSlotNames[juce::jlimit (0, 4, g.slot)];
    if (g.rarity >= 5)
    {
        static const char* const uniques[5] = { "Bonebreaker", "the Loop Eternal", "Heart of the Abyss", "Striders of the Void", "Crown of Silence" };
        return juce::String (kBaseNames[g.slot]) + " " + (g.slot == 0 ? "" : "of ") + uniques[g.slot];
    }
    juce::String s = juce::String (af::kPrefix[g.type]) + " " + kBaseNames[juce::jlimit (0, 4, g.slot)];
    if (g.rarity >= 3) s = s + " " + af::kSuffix[g.type];
    return s;
}

juce::String bcr::gearLine (const Gear& g)
{
    if (g.type <= 0) return "Empty";
    return juce::String (kRarityNames[g.rarity]) + " - " + af::describe (g.type, g.amount);
}

juce::AudioProcessorEditor* BonecrawlTraits::createEditor (sk::SkProcessorBase& p)
{
    crawlPalette();
    return sk::cantrip::makeEditor<BonecrawlEditor> (static_cast<BonecrawlProcessor&> (p));
}

//==============================================================================
Dungeon::Dungeon (BonecrawlProcessor& p, BonecrawlEditor& e) : Scene (p), typed (p), owner (e)
{
    game.post = [this] (int ev, float a, float b) { typed.postEvent (ev, a, b); };
    game.equipped = [this] (int s) { return owner.equipped (s); };
    game.rnd.seed ((uint32_t) juce::Time::getMillisecondCounter());
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

void Dungeon::update (float dt)
{
    lastDt = dt;
    typed.copyView (view);
    game.step (dt, view.inLevel, view.onsets);
}

void Dungeon::render (sk::cantrip::Pix&)
{
    art.render (game, lastDt);
    juce::Image::BitmapData bd (frame, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < art::CH; ++y)
    {
        auto* line = reinterpret_cast<juce::PixelARGB*> (bd.getLinePointer (y));
        const uint32_t* src = art.out.data() + (size_t) (y * art::CW);
        for (int x = 0; x < art::CW; ++x)
        {
            const uint32_t c = src[x];
            line[x].setARGB (0xff, (juce::uint8) (c >> 16), (juce::uint8) (c >> 8), (juce::uint8) c);
        }
    }
}

void Dungeon::paint (juce::Graphics& g)
{
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    g.drawImage (frame, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    const float kx = (float) getWidth() / (float) art::CW, ky = (float) getHeight() / (float) art::CH;
    for (const auto& l : art.labels) drawLabel (g, l, kx, ky);
}

void Dungeon::drawLabel (juce::Graphics& g, const art::Renderer::Label& l, float kx, float ky)
{
    using R = art::Renderer;
    const float x = l.x * kx, y = l.y * ky;
    const auto col = juce::Colour (l.c).withMultipliedAlpha (l.alpha);
    auto text = [&] (const juce::String& s, float size, float cy, juce::Colour c, bool backing)
    {
        const auto f = sk::cantrip::cinzel (size);
        g.setFont (f);
        const float w = juce::GlyphArrangement::getStringWidth (f, s) + 8.0f;
        const juce::Rectangle<float> r (x - w * 0.5f, cy - size * 0.6f, w, size * 1.2f);
        if (backing) { g.setColour (juce::Colours::black.withAlpha (0.55f * c.getFloatAlpha())); g.fillRoundedRectangle (r.expanded (1.0f, 0.0f), 2.0f); }
        g.setColour (juce::Colours::black.withAlpha (0.85f * c.getFloatAlpha()));
        g.drawText (s, r.translated (1.0f, 1.0f), juce::Justification::centred, false);
        g.setColour (c);
        g.drawText (s, r, juce::Justification::centred, false);
        return r;
    };
    switch (l.kind)
    {
        case R::lbText:   text (l.s, 13.0f, y, col, false); break;
        case R::lbBanner: text (l.s, 22.0f, y, col, false); break;
        case R::lbHint:   text (l.s, 11.0f, y, col, true); break;
        case R::lbStall:  text (l.s, 11.0f, y, col, true); break;
        case R::lbItem:   text (bcr::gearName (l.gear), 10.5f, y, col, true); break;
        case R::lbDeath:
            g.setColour (juce::Colours::black.withAlpha (0.35f * l.alpha));
            g.fillRect (getLocalBounds().toFloat().withSizeKeepingCentre ((float) getWidth(), 60.0f * ky).withCentre ({ x, y }));
            text (l.s, 36.0f, y, col, false);
            break;
        case R::lbPlate:
        {
            const auto r = text (l.s, 11.0f, y - 12.0f, col, false);
            const float bw = 46.0f * kx;
            const juce::Rectangle<float> bar (x - bw * 0.5f, r.getBottom() + 1.0f, bw, 4.0f);
            g.setColour (juce::Colours::black.withAlpha (0.75f));
            g.fillRect (bar.expanded (1.0f));
            g.setColour (juce::Colour (0xffb01a14));
            g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, l.frac)));
            break;
        }
        default: break;
    }
}

int Dungeon::stallAt (juce::Point<float> p) const
{
    // scene points are in the kit's small scene units; the painter works at its own size
    const float cx = p.x * (float) art::CW / (float) W, cy = p.y * (float) art::CH / (float) H;
    for (int i = 0; i < 3; ++i)
    {
        const auto& r = art.campRect[i];
        if (cx >= r[0] && cx < r[0] + r[2] && cy >= r[1] && cy < r[1] + r[3]) return i;
    }
    return -1;
}

void Dungeon::sceneDown (juce::Point<float> p, const juce::MouseEvent&)
{
    if (! game.camping) return;
    const int s = stallAt (p);
    if (s >= 0) campClick (s);
}

void Dungeon::sceneMove (juce::Point<float> p)
{
    setMouseCursor (game.camping && stallAt (p) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void Dungeon::toggleCamp()
{
    if (game.toggleCamp()) art.snapCamera();
}

void Dungeon::campClick (int stall)
{
    if (stall == 0)
    {
        if (game.potions >= 5) { say ("YOU CARRY FIVE ALREADY", 0xffd8c8b0u); return; }
        if (game.gold < game.potionPrice()) { say ("NOT ENOUGH GOLD", 0xffff5a4au); return; }
        game.gold -= game.potionPrice(); ++game.potions;
        typed.postEvent (bcr::evCoin, 0.0f, 0.0f);
        say ("+1 POTION", 0xffff8a7au);
    }
    else if (stall == 1)
    {
        if (game.hasBag) { say ("YOUR BAG IS FULL", 0xffd8c8b0u); return; }
        if (game.gold < game.gamblePrice()) { say ("NOT ENOUGH GOLD", 0xffff5a4au); return; }
        game.gold -= game.gamblePrice();
        game.bag = game.rollGear (game.rnd.chance (0.35f) ? 2 : 1);
        game.hasBag = true;
        typed.postEvent (bcr::evLoot, (float) game.bag.rarity, 0.0f);
        say (upper (kRarityNames[game.bag.rarity]), bcr::rarityRgb (game.bag.rarity));
    }
    else upgradeMenu();
    owner.saveRun();
}

// The anvil: raise one equipped piece a rarity (and its strength with it).
void Dungeon::upgradeMenu()
{
    juce::PopupMenu m;
    bool any = false;
    for (int s = 0; s < kSlots; ++s)
    {
        const auto g = owner.equipped (s);
        if (g.type <= 0 || g.rarity >= 5) continue;
        const int cost = game.upgradePrice (g.rarity);
        m.addItem (s + 1, juce::String (kSlotNames[s]) + ": " + bcr::gearName (g) + " -> " + kRarityNames[g.rarity + 1] + " (" + juce::String (cost) + " gold)", game.gold >= cost);
        any = true;
    }
    if (! any) { say ("NOTHING TO UPGRADE", 0xffd8c8b0u); return; }
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<Dungeon> (this)] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto g = safe->owner.equipped (r - 1);
        const int cost = safe->game.upgradePrice (g.rarity);
        if (g.type <= 0 || g.rarity >= 5 || safe->game.gold < cost) return;
        safe->game.gold -= cost;
        ++g.rarity;
        const float lo = Game::rarityLo (g.rarity), hi = Game::rarityHi (g.rarity);
        g.amount = juce::jlimit (lo, hi, juce::jmax (g.amount, lo + (hi - lo) * 0.5f));
        safe->owner.equip (g);
        safe->typed.postEvent (bcr::evLevel, 0.0f, 0.0f);
        safe->say ("UPGRADED!", 0xffffd04au);
        safe->owner.keepGear();
        safe->owner.saveRun();
    });
}

//==============================================================================
GearRow::GearRow (BonecrawlEditor& e) : owner (e)
{
    using sk::cantrip::makeSprite;
    const std::map<char, uint32_t> ip { { 'G', rgb (0xfff0a0) }, { 'g', rgb (0xe8b84a) }, { 'S', rgb (0xdfe6ee) }, { 's', rgb (0x9aa6b2) }, { 'B', rgb (0x6aa8ff) },
                                        { 'b', rgb (0x2a5ad0) }, { 'L', rgb (0x8a5a32) }, { 'l', rgb (0x5a3a22) }, { 'e', rgb (0x1a0f0a) } };
    icons[0] = makeSprite ({ "......SS", ".....SSs", "....SSs.", "g..SSs..", "ggSSs...", ".gSs....", "gLgg....", "LL......" }, ip);
    icons[1] = makeSprite ({ "..BB..", ".gBBg.", "gg..gg", "g....g", "gg..gg", ".gggg." }, ip);
    icons[2] = makeSprite ({ "g.....g", ".g...g.", "..g.g..", "...g...", "..bBb..", "..bBb..", "...b..." }, ip);
    icons[3] = makeSprite ({ ".LLL..", ".LlL..", ".LlL..", ".LlLL.", ".LllLL", ".LLLLL" }, ip);
    icons[4] = makeSprite ({ ".SSSSS.", "SSSSSSS", "SseeesS", "SSSSSSS", "Ss.e.sS", "S..e..S" }, ip);
}

int GearRow::slotAt (int x) const { return x < 0 ? -1 : x / 27; }

void GearRow::paint (juce::Graphics& g)
{
    const auto& P = sk::cantrip::pal();
    for (int s = 0; s <= kSlots; ++s)
    {
        const juce::Rectangle<int> r (s * 27 + (s == kSlots ? 10 : 0), 0, 24, 22);
        g.setColour (P.well); g.fillRect (r);
        const bool isBag = s == kSlots;
        const auto gear = isBag ? owner.dungeon.game.bag : owner.equipped (s);
        const bool has = isBag ? owner.dungeon.game.hasBag : gear.type > 0;
        g.setColour (has ? af::rarityColour (gear.rarity) : P.edge);
        g.drawRect (r, has && gear.rarity >= 3 ? 2 : 1);
        if (has)
        {
            const auto& ic = icons[(size_t) juce::jlimit (0, 4, isBag ? gear.slot : s)];
            sk::cantrip::drawSprite (g, ic, r.getCentreX() - ic.w, r.getCentreY() - ic.h, 2);
        }
        else if (! isBag)
        {
            g.setColour (P.edge.withAlpha (0.6f));
            g.fillRect (r.reduced (8));
        }
        if (isBag && has && (int) (juce::Time::getMillisecondCounter() / 400) % 2) { g.setColour (P.gold); g.drawRect (r.expanded (2), 1); }
    }
    sk::cantrip::drawText (g, "BAG", kSlots * 27 + 38, 4, 2, owner.dungeon.game.hasBag ? P.gold : P.dim);
}

void GearRow::mouseMove (const juce::MouseEvent& e)
{
    int s = slotAt (e.x);
    if (e.x >= kSlots * 27 + 10) s = kSlots;
    if (s < 0 || s > kSlots) { setTooltip ({}); return; }
    if (s == kSlots)
    {
        setTooltip (owner.dungeon.game.hasBag ? bcr::gearName (owner.dungeon.game.bag) + "\n" + bcr::gearLine (owner.dungeon.game.bag)
                                           + "\nClick: equip it (" + kSlotNames[owner.dungeon.game.bag.slot] + ").  Right-click: sell it."
                                         : juce::String ("Your bag: the cultist picks up loot on their own."));
        return;
    }
    const auto g = owner.equipped (s);
    setTooltip (juce::String (kSlotNames[s]) + ": " + bcr::gearName (g) + "\n" + bcr::gearLine (g) + (g.type > 0 ? "\nRight-click: reroll its stats for gold." : ""));
}

void GearRow::mouseDown (const juce::MouseEvent& e)
{
    if (e.x >= kSlots * 27 + 10)
    {
        if (! owner.dungeon.game.hasBag) return;
        if (e.mods.isPopupMenu()) owner.sellBag(); else owner.equipBag();
        repaint();
        return;
    }
    const int s = slotAt (e.x);
    if (s < 0 || s >= kSlots || ! e.mods.isPopupMenu()) return;
    owner.reroll (s);
    repaint();
}

void StatusRow::paint (juce::Graphics& g)
{
    if (ed == nullptr) return;
    const auto& P = sk::cantrip::pal();
    const auto& d = ed->dungeon.game;
    if (mode == 0)
    {
        const auto s = "LV " + juce::String (d.level);
        sk::cantrip::drawText (g, s, 0, 4, 2, P.ink);
        const int bx = sk::cantrip::textWidth (s, 2) + 10, bw = getWidth() - bx;
        g.setColour (P.well); g.fillRect (bx, 6, bw, 10);
        g.setColour (P.edge); g.drawRect (bx - 2, 4, bw + 4, 14, 2);
        g.setColour (P.gold); g.fillRect (bx, 6, (int) (bw * juce::jlimit (0.0f, 1.0f, (float) d.xp / (float) d.xpNeed())), 10);
    }
    else
    {
        // health keeps its place until it needs more room (from 100 up), then moves left so its end stays in the row; a fortune is shortened before it would touch it
        const auto hp = "HP " + juce::String ((int) d.hp) + "/" + juce::String (d.maxHp());
        const int hx = juce::jmin (150, getWidth() - sk::cantrip::textWidth (hp, 2) - 2);
        auto gold = "GOLD " + juce::String (d.gold);
        if (sk::cantrip::textWidth (gold, 2) + 8 > hx) gold = "GOLD " + (d.gold < 1000000 ? juce::String (d.gold / 1000) + "K" : juce::String (d.gold / 1000000) + "M");
        sk::cantrip::drawText (g, gold, 0, 4, 2, P.gold);
        sk::cantrip::drawText (g, hp, hx, 4, 2, juce::Colour (0xffe86a5a));
    }
}

void PotionButton::paint (juce::Graphics& g)
{
    if (ed == nullptr) return;
    const auto& P = sk::cantrip::pal();
    g.setColour (P.edge); g.drawRect (getLocalBounds(), 2);
    const auto s = "POTION X" + juce::String (ed->dungeon.game.potions);
    sk::cantrip::drawText (g, s, (getWidth() - sk::cantrip::textWidth (s, 2)) / 2, 4, 2, ed->dungeon.game.potions > 0 ? juce::Colour (0xffff8a7a) : P.dim);
}

void PotionButton::mouseDown (const juce::MouseEvent&) { if (ed != nullptr) { ed->dungeon.game.drinkPotion(); repaint(); } }

//==============================================================================
BonecrawlEditor::BonecrawlEditor (BonecrawlProcessor& p)
    : Editor (p, { "Bonecrawl", sk::ui::Emblem::sword,
                   "A cultist fights on their own: fire bolts at range, a ring of fire when crowded, a potion when low. Monsters come with your track: "
                   "louder parts send more, and hits send skeletons. Clear a floor and the stairs open; every fifth floor has a boss. Loot goes in your bag - click it to "
                   "equip. Your five pieces of gear ARE the effect on your track: weapons drive and crush, rings echo, amulets reverberate, boots "
                   "widen, helms muffle. Rarer gear sounds stronger and makes you stronger. When no monster is in the room you can rest at camp: "
                   "the fire heals you, the merchant sells potions, the chest gambles for gear and the anvil upgrades a piece. Your sound only "
                   "changes when you equip something. The run is saved with your project.", true }),
      typed (p), dungeon (p, *this)
{
    setScene (dungeon);
    status.ed = this; status.mode = 0;
    goldRow.ed = this; goldRow.mode = 1;
    potionButton.ed = this;
    row (status);
    row (gearRow);
    row (goldRow);
    restButton = &button ("REST AT CAMP", [this] { dungeon.toggleCamp(); typed.setParamFromUi (pRest, dungeon.game.camping ? 1.0f : 0.0f); });
    placeUnder (potionButton);
    setting (pMix);
    setting (pBattle, "Battle Sounds");
    setting (pOutput);
    setting (pCeiling);
    outputSettings();
    settingButton ("RESTORE RUN PROGRESS", [this] { restoreRun(); });
    settingButton ("NEW RUN", [this] { startNewRun(); });
    lastRun = proc.state->state.getProperty ("run", "").toString();
    dungeon.game.load (lastRun.toStdString());
    if (! proc.state->state.hasProperty ("actGearT_0")) keepGear();   // the gear a project starts with
}

BonecrawlEditor::~BonecrawlEditor() { saveRun(); }

void BonecrawlEditor::saveRun()
{
    lastRun = juce::String (dungeon.game.save());
    proc.state->state.setProperty ("run", lastRun, nullptr);
}

// The gear you chose yourself (the bag, the anvil, a reroll). A preset changes what is worn but not this, so RESTORE brings it back.
// Choosing gear also settles you into the run you are in: a run left with NEW RUN is let go.
void BonecrawlEditor::keepGear()
{
    proc.state->state.removeProperty ("oldRun", nullptr);
    for (int s = 0; s < kSlots; ++s)
    {
        const auto g = equipped (s);
        proc.state->state.setProperty ("actGearT_" + juce::String (s), g.type, nullptr);
        proc.state->state.setProperty ("actGearA_" + juce::String (s), g.amount, nullptr);
        proc.state->state.setProperty ("actGearR_" + juce::String (s), g.rarity, nullptr);
    }
}

void BonecrawlEditor::startNewRun()
{
    if (! proc.state->state.hasProperty ("oldRun"))
        proc.state->state.setProperty ("oldRun", juce::String (dungeon.game.save()), nullptr);
    dungeon.game.newRun();
    saveRun();
}

void BonecrawlEditor::restoreRun()
{
    const auto r = proc.state->state.getProperty ("oldRun", "").toString();   // the run left with NEW RUN; otherwise you are still in yours
    proc.state->state.removeProperty ("oldRun", nullptr);
    if (r.isNotEmpty())
        dungeon.game.load (r.toStdString());
    for (int s = 0; s < kSlots; ++s)
    {
        const int t = (int) proc.state->state.getProperty ("actGearT_" + juce::String (s), -1);
        if (t >= 0)
        {
            Gear g;
            g.slot = s;
            g.type = t;
            g.amount = (float) proc.state->state.getProperty ("actGearA_" + juce::String (s), 0.0f);
            g.rarity = (int) proc.state->state.getProperty ("actGearR_" + juce::String (s), 0);
            equip (g);
        }
    }
    saveRun();
    dungeon.say ("RUN PROGRESS RESTORED", 0xffffd04au);
    repaint();
}

bcr::Gear BonecrawlEditor::equipped (int slot) const
{
    Gear g;
    g.slot = slot;
    g.type = juce::roundToInt (typed.getParam (slotType (slot)));
    g.amount = typed.getParam (slotAmount (slot)) / 100.0f;
    g.rarity = juce::roundToInt (typed.getParam (slotRarity (slot)));
    return g;
}

void BonecrawlEditor::equip (const bcr::Gear& g)
{
    typed.setParamFromUi (slotType (g.slot), (float) g.type);
    typed.setParamFromUi (slotAmount (g.slot), std::round (g.amount * 100.0f));
    typed.setParamFromUi (slotRarity (g.slot), (float) g.rarity);
}

void BonecrawlEditor::equipBag()
{
    if (! dungeon.game.hasBag) return;
    const auto old = equipped (dungeon.game.bag.slot);
    equip (dungeon.game.bag);
    dungeon.game.hasBag = false;
    if (old.type > 0) dungeon.game.gold += 8 * (old.rarity + 1);   // the old piece is sold
    keepGear();
    saveRun();
}

void BonecrawlEditor::sellBag()
{
    if (! dungeon.game.hasBag) return;
    dungeon.game.gold += 10 * (dungeon.game.bag.rarity + 1) * juce::jmax (1, dungeon.game.floor / 2);
    dungeon.game.hasBag = false;
    saveRun();
}

void BonecrawlEditor::reroll (int slot)
{
    auto g = equipped (slot);
    if (g.type <= 0) return;
    const int cost = 25 * (g.rarity + 1) * juce::jmax (1, dungeon.game.floor / 2);
    juce::PopupMenu m;
    m.addItem (1, "Reroll " + bcr::gearName (g) + " (" + juce::String (cost) + " gold)", dungeon.game.gold >= cost);
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<BonecrawlEditor> (this), slot, cost] (int r)
    {
        if (safe == nullptr || r != 1 || safe->dungeon.game.gold < cost) return;
        auto gear = safe->equipped (slot);
        juce::Random rnd;
        static const float lo[6] = { 0.15f, 0.2f, 0.3f, 0.4f, 0.55f, 0.7f }, hi[6] = { 0.35f, 0.45f, 0.6f, 0.75f, 0.9f, 1.0f };
        gear.type = kFamily[slot][rnd.nextInt (4)];
        gear.amount = lo[gear.rarity] + (hi[gear.rarity] - lo[gear.rarity]) * rnd.nextFloat();
        safe->dungeon.game.gold -= cost;
        safe->equip (gear);
        safe->keepGear();
        safe->saveRun();
    });
}

void BonecrawlEditor::tick()
{
    // the host opened another state while the window was open: take its run (the next save wrote over it)
    if (const auto r = proc.state->state.getProperty ("run", "").toString(); r != lastRun) { lastRun = r; dungeon.game.load (r.toStdString()); saveTicks = 0; }
    if (++saveTicks >= 50) { saveTicks = 0; saveRun(); }
    if (restButton != nullptr)
        restButton->setButtonText (dungeon.game.camping ? "BACK TO THE FIGHT" : (dungeon.game.canCamp() ? "REST AT CAMP" : "CLEAR THE ROOM"));
    if ((typed.getParam (pRest) > 0.5f) != dungeon.game.camping) typed.setParamFromUi (pRest, dungeon.game.camping ? 1.0f : 0.0f);
}

void BonecrawlEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    left = "Depth " + juce::String (dungeon.game.floor) + "  -  best " + juce::String (dungeon.game.best) + "  -  " + juce::String (dungeon.game.kills) + " slain";
}
