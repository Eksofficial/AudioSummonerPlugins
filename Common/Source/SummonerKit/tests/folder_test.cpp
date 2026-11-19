// Offline test of SkFolder.h (no JUCE): analysis of synthetic sounds, the word matching, the picks of Siegecraft's
// and Legion's tables, shuffling by seed (repeatable), slots left alone, the summary.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch1/Siegecraft/Source -I plugins/batch3/Legion/Source -DSGC Common/Source/SummonerKit/tests/folder_test.cpp -o t_folder && ./t_folder
// (compile once with -DSGC and once with -DLGN)
#include "SkFolder.h"
#ifdef SGC
#include "SiegecraftFolder.h"
namespace plug = sgc;
static const int SLOTS = 24;
#else
#include "LegionFolder.h"
namespace plug = lgn;
static const int SLOTS = 28;
#endif
#include <cstdio>
#include <random>
using namespace sk::folder;

static const double SR = 48000.0;
static std::mt19937 rng (7);
static float nz() { return std::uniform_real_distribution<float> (-1, 1) (rng); }
static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { ++fails; std::printf ("FAIL: %s\n", msg); } } while (0)

static std::vector<float> clash (double len = 0.5)
{
    std::vector<float> x ((size_t) (len * SR)); float hp = 0, prev = 0;
    for (size_t i = 0; i < x.size(); ++i) { const float n = nz(); hp = 0.95f * (hp + n - prev); prev = n; x[i] = hp * std::exp (-(float) i / (0.08f * (float) SR)); }
    return x;
}
static std::vector<float> horn (double len = 2.0, float f = 220.0f)
{
    std::vector<float> x ((size_t) (len * SR));
    for (size_t i = 0; i < x.size(); ++i)
    {
        const float t = (float) i / (float) SR, env = std::min (1.0f, t / 0.15f);
        float s = 0; for (int h = 1; h <= 6; ++h) s += std::sin (6.2831853f * f * h * t) / (float) h;
        x[i] = 0.4f * env * s;
    }
    return x;
}
static std::vector<float> drum (double len = 1.0)
{
    std::vector<float> x ((size_t) (len * SR));
    for (size_t i = 0; i < x.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        x[i] = std::sin (6.2831853f * (70.0f + 40.0f * std::exp (-t * 30.0f)) * t) * std::exp (-t * 6.0f) + 0.2f * nz() * std::exp (-t * 60.0f);
    }
    return x;
}
static std::vector<float> wind (double len = 3.0)
{
    std::vector<float> x ((size_t) (len * SR)); float l = 0;
    for (size_t i = 0; i < x.size(); ++i) { l += 0.02f * (nz() - l); x[i] = 3.0f * l * (0.6f + 0.4f * std::sin (6.28f * 0.4f * (float) i / (float) SR)); }
    return x;
}
static std::vector<float> hooves (double len = 2.0)
{
    std::vector<float> x ((size_t) (len * SR), 0.0f);
    for (int h = 0; h < 8; ++h)
        for (size_t i = 0; i < 4000; ++i)
        {
            const size_t at = (size_t) (h * 0.22 * SR) + i; if (at >= x.size()) break;
            x[at] += std::sin (6.2831853f * 180.0f * (float) i / (float) SR) * std::exp (-(float) i / 700.0f) * 0.7f;
        }
    return x;
}
static std::vector<float> voice (double len = 1.2)
{
    std::vector<float> x ((size_t) (len * SR));
    for (size_t i = 0; i < x.size(); ++i)
    {
        const float t = (float) i / (float) SR, env = std::min (1.0f, t / 0.05f) * std::exp (-t * 1.2f);
        float s = 0; for (int h = 1; h <= 10; ++h) s += std::sin (6.2831853f * 140.0f * h * t) / (float) h;
        x[i] = 0.4f * env * (s + 0.05f * nz());
    }
    return x;
}
static std::vector<float> thump (double len = 1.5)
{
    std::vector<float> x ((size_t) (len * SR));
    for (size_t i = 0; i < x.size(); ++i) { const float t = (float) i / (float) SR; x[i] = std::sin (6.2831853f * 45.0f * t) * std::exp (-t * 3.0f); }
    return x;
}

static Candidate make (const char* path, const char* name, const char* folder, const std::vector<float>& x, float fileSeconds = 0)
{
    Candidate c; c.path = path; c.folders = normalizeName (folder);
    std::string rest;
    c.ucs = parseUcs (name, c.catId, rest);
    c.name = normalizeName (c.ucs ? std::string (name).substr (0, c.catId.size()) + "_" + rest : std::string (name));
    c.f = analyze (x.data(), (int) x.size(), SR, fileSeconds > 0 ? fileSeconds : (float) x.size() / (float) SR);
    return c;
}

int main()
{
    // words
    CHECK (normalizeName ("Sword_Clash-03.wav") == "sword clash 03 wav", "normalize underscores");
    CHECK (normalizeName ("SwordClash03") == "sword clash03", "normalize camel case");
    CHECK (anyWord ("sword clash 03", "clash,hit"), "word at start");
    CHECK (! anyWord ("white horse", "hit"), "hit is not inside white");
    CHECK (anyWord ("war horns 2", "horn"), "prefix of a word");
    CHECK (anyWord ("room tone 1", "room tone"), "two words");

    // features
    auto fc = analyze (clash().data(), (int) (0.5 * SR), SR, 0.5f);
    auto fh = analyze (horn().data(), (int) (2.0 * SR), SR, 2.0f);
    auto fd = analyze (drum().data(), (int) (1.0 * SR), SR, 1.0f);
    auto fw = analyze (wind().data(), (int) (3.0 * SR), SR, 3.0f);
    auto fo = analyze (hooves().data(), (int) (2.0 * SR), SR, 2.0f);
    auto fv = analyze (voice().data(), (int) (1.2 * SR), SR, 1.2f);
    std::printf ("clash  tonal %.2f bright %.2f low %.2f att %.3f dec %.2f steady %.2f hits %d\n", fc.tonal, fc.bright, fc.low, fc.attack, fc.decay, fc.steady, fc.hits);
    std::printf ("horn   tonal %.2f bright %.2f low %.2f att %.3f dec %.2f steady %.2f hits %d\n", fh.tonal, fh.bright, fh.low, fh.attack, fh.decay, fh.steady, fh.hits);
    std::printf ("drum   tonal %.2f bright %.2f low %.2f att %.3f dec %.2f steady %.2f hits %d\n", fd.tonal, fd.bright, fd.low, fd.attack, fd.decay, fd.steady, fd.hits);
    std::printf ("wind   tonal %.2f bright %.2f low %.2f att %.3f dec %.2f steady %.2f hits %d\n", fw.tonal, fw.bright, fw.low, fw.attack, fw.decay, fw.steady, fw.hits);
    std::printf ("hooves tonal %.2f bright %.2f low %.2f att %.3f dec %.2f steady %.2f hits %d\n", fo.tonal, fo.bright, fo.low, fo.attack, fo.decay, fo.steady, fo.hits);
    std::printf ("voice  tonal %.2f bright %.2f low %.2f att %.3f dec %.2f steady %.2f hits %d\n", fv.tonal, fv.bright, fv.low, fv.attack, fv.decay, fv.steady, fv.hits);
    CHECK (fh.tonal > 0.8f, "horn is tonal");
    CHECK (fc.tonal < 0.5f && fw.tonal < 0.5f, "noise is not tonal");
    CHECK (fc.bright > 0.5f && fc.attack < 0.01f, "clash bright and sharp");
    CHECK (fd.low > 0.5f, "drum has a low end");
    CHECK (fo.hits >= 6, "hooves are separate hits");
    CHECK (fh.steady > 0.5f && fc.steady < 0.3f, "horn steady, clash not");
    CHECK (fv.tonal > 0.7f, "voice is tonal");
    for (auto& f : { fc, fh, fd, fw, fo, fv }) CHECK (std::isfinite (f.tonal) && std::isfinite (f.bright) && std::isfinite (f.decay), "finite");
    std::vector<float> silent (4800, 0.0f), tiny (10, 1.0f);
    auto fs = analyze (silent.data(), (int) silent.size(), SR, 0.1f); (void) fs;
    auto ft = analyze (tiny.data(), (int) tiny.size(), SR, 0.1f); (void) ft;

    // UCS names
    {
        std::string id, rest;
        CHECK (parseUcs ("CRWDWalla_Busy Tavern_ABC_Lib", id, rest) && id == "crwdwalla" && rest == "Busy Tavern_ABC_Lib", "CRWDWalla_ is UCS");
        CHECK (parseUcs ("DSGNStngr_Brass Hit_ABC", id, rest) && id == "dsgnstngr", "DSGNStngr_ is UCS");
        CHECK (parseUcs ("DSGNStngr-Brass_Big Hit_ABC", id, rest) && id == "dsgnstngr" && rest == "Brass_Big Hit_ABC", "a user category after a hyphen");
        CHECK (parseUcs ("AMBForst_Birds Morning_X", id, rest) && id == "ambforst", "a CatID with a short category");
        CHECK (parseUcs ("WIND_Gentle Breeze_X", id, rest) && id == "wind", "an all-capitals CatID that is in the list (WIND)");
        CHECK (parseUcs ("ambforst_birds_x", id, rest), "case is ignored");
        CHECK (! parseUcs ("Sword_Clash_01", id, rest), "Sword_Clash is not UCS");
        CHECK (! parseUcs ("SWORD_clash_01", id, rest), "SWORD is not a CatID");
        CHECK (! parseUcs ("CRWDWalla", id, rest), "no underscore, no FXName");
        CHECK (! parseUcs ("Recording_003", id, rest), "Recording_003 is not UCS");
        CHECK (! parseUcs ("CRWDWallx_x", id, rest), "a CatID that is not in the list");
        CHECK (sk::ucs::kCount == 753, "the official list has 753 CatIDs");
    }

    // every CatID prefix in the plugin's tables is real: it starts at least one CatID of the official list
    {
        for (auto& t : plug::folderTargets())
        {
            std::string w; const std::string all = std::string (t.cat.ucs) + ",";
            for (char ch : all)
            {
                if (ch != ',') { w += ch; continue; }
                bool real = false;
                for (int i = 0; i < sk::ucs::kCount; ++i)
                {
                    std::string id = sk::ucs::kList[i].id, lw = w;
                    for (auto& c : id) c = (char) std::tolower ((unsigned char) c);
                    for (auto& c : lw) c = (char) std::tolower ((unsigned char) c);
                    if (! w.empty() && id.compare (0, lw.size(), lw) == 0) { real = true; break; }
                }
                if (! w.empty() && ! real) { std::printf ("not a UCS CatID: %s (%s)\n", w.c_str(), t.cat.name); CHECK (false, "a CatID prefix that is not in the official list"); }
                w.clear();
            }
        }
    }

    // a folder
    std::vector<Candidate> cs;
    cs.push_back (make ("a/sword_clash_01.wav", "sword_clash_01", "Steel", clash (0.5)));
    cs.push_back (make ("a/sword_clash_02.wav", "sword_clash_02", "Steel", clash (0.4)));
    cs.push_back (make ("a/Recording_003.wav", "Recording_003", "Field", clash (0.3)));       // unnamed but plainly metal
    cs.push_back (make ("a/war_horn.wav", "war_horn", "Brass", horn (2.5)));
    cs.push_back (make ("a/taiko_hit.wav", "taiko_hit", "Drums", drum (1.0)));
    cs.push_back (make ("a/wind_loop.wav", "wind_loop", "Ambience", wind (3.0), 30.0f));
    cs.push_back (make ("a/horse_gallop.wav", "horse_gallop", "Animals", hooves (2.0)));
    cs.push_back (make ("a/male_shout.wav", "male_shout", "Voices", voice (1.2)));
    cs.push_back (make ("a/cannon.wav", "cannon", "Siege", thump (1.5)));
    cs.push_back (make ("a/notes.wav", "notes", "Misc", wind (0.05)));                      // 50 ms of hiss: nothing wants it
    for (int i = 0; i < 40; ++i) cs.push_back (make ("a/x", ("misc_" + std::to_string (i)).c_str(), "Stuff", i % 2 ? clash (0.2 + 0.01 * i) : wind (2.0 + 0.01 * i)));

    auto targets = plug::folderTargets();
    std::vector<bool> freeSlot ((size_t) SLOTS, true);
    auto picks = assign (cs, targets, freeSlot, 0);
    for (auto& p : picks) std::printf ("slot %2d  %-22s %.2f\n", p.slot, cs[(size_t) p.cand].path.c_str(), p.score);
    std::printf ("%s\n", summary (picks, targets, freeSlot, (int) cs.size()).c_str());

    auto slotOf = [&] (const char* path) { for (auto& p : picks) if (cs[(size_t) p.cand].path == path) return p.slot; return -1; };
    auto inTarget = [&] (int slot, const char* name) { for (auto& t : targets) if (slot >= t.first && slot < t.first + t.count) return std::string (t.cat.name).find (name) != std::string::npos; return false; };
    CHECK (inTarget (slotOf ("a/war_horn.wav"), "Horns") || inTarget (slotOf ("a/war_horn.wav"), "Horn"), "horn in Horns");
    CHECK (inTarget (slotOf ("a/taiko_hit.wav"), "Drums"), "taiko in Drums");
    CHECK (slotOf ("a/male_shout.wav") < 0, "a shout has no bank (no voices in Siegecraft or Legion)");
    CHECK (slotOf ("a/notes.wav") < 0, "hiss of 50 ms stays out");
    CHECK (slotOf ("a/Recording_003.wav") < 0 || inTarget (slotOf ("a/Recording_003.wav"), "Steel") || inTarget (slotOf ("a/Recording_003.wav"), "Fight"), "an unnamed sound stays out unless it plainly fits the clash bank");
    for (auto& p : picks) CHECK (cs[(size_t) p.cand].path != "a/x", "unnamed filler stays out");
    CHECK (slotOf ("a/sword_clash_01.wav") >= 0 && slotOf ("a/sword_clash_02.wav") >= 0, "both clashes placed");
    { std::vector<int> seen; for (auto& p : picks) { CHECK (std::find (seen.begin(), seen.end(), p.slot) == seen.end(), "no slot twice"); seen.push_back (p.slot); } }
    { std::vector<int> seen; for (auto& p : picks) { CHECK (std::find (seen.begin(), seen.end(), p.cand) == seen.end(), "no file twice"); seen.push_back (p.cand); } }

    // UCS in a folder: the CatID decides the bank, words and features only order them
    {
        std::vector<Candidate> u;
        u.push_back (make ("u/a", "CRWDWalla_Busy Tavern_ABC_Lib", "Crowds", wind (3.0), 30.0f));
        u.push_back (make ("u/b", "WEAPSwrd_Metal Clash_ABC_Lib", "Weapons", clash (0.4)));
        u.push_back (make ("u/c", "DSGNStngr_Brass Hit_ABC_Lib", "Design", horn (2.0)));
        u.push_back (make ("u/d", "VEHHorn_Car Horn_ABC_Lib", "Vehicles", horn (1.0)));        // a real vehicle CatID: not a horn bank sound
        u.push_back (make ("u/e", "FOLYFstp_Gravel Walk_ABC_Lib", "Foley", hooves (2.0)));
        u.push_back (make ("u/f", "DSGNMisc_Horn Blast_ABC_Lib", "Design", horn (2.0)));          // a generic CatID: the FXName words may still place it
        auto t2 = plug::folderTargets();
        std::vector<bool> fr ((size_t) SLOTS, true);
        auto pk = assign (u, t2, fr, 0);
        auto where = [&] (const char* path) { for (auto& p : pk) if (u[(size_t) p.cand].path == path) { for (auto& t : t2) if (p.slot >= t.first && p.slot < t.first + t.count) return std::string (t.cat.name); } return std::string ("-"); };
        for (auto& p : pk) std::printf ("ucs: %-6s -> %s (%.2f)\n", u[(size_t) p.cand].path.c_str(), where (u[(size_t) p.cand].path.c_str()).c_str(), p.score);
        CHECK (where ("u/b").find ("Steel") != std::string::npos || where ("u/b").find ("Fight") != std::string::npos, "WEAPSwrd goes to the clash bank");
        CHECK (where ("u/d") == "-", "a vehicle horn (VEHHorn) stays out of Horns");
        CHECK (where ("u/f").find ("Horn") != std::string::npos, "a generic CatID (DSGNMisc) with Horn in its FXName goes to Horns");
        CHECK (where ("u/a") != "-", "CRWDWalla is placed");
        for (auto& p : pk) CHECK (p.score >= 0.4f, "picks are above the minimum");
        // UCS beats an unnamed lookalike for the same slot
        std::vector<Candidate> v;
        v.push_back (make ("v/plain", "sword_clash_01", "", clash (0.4)));
        v.push_back (make ("v/ucs", "WEAPSwrd_Clash_ABC", "", clash (0.4)));
        auto one = t2; for (auto& t : one) t.count = std::min (t.count, 1);
        auto pv = assign (v, one, fr, 0);
        bool ucsFirst = false; for (auto& p : pv) if (v[(size_t) p.cand].path == "v/ucs") ucsFirst = true;
        CHECK (ucsFirst, "a UCS-named file wins a tie against a plain lookalike");
    }

    // a reshuffle never takes a file again while others fit: round after round, the picks are new files until the folder runs out
    {
        std::vector<Candidate> many;
        for (int i = 0; i < 12; ++i) many.push_back (make (("m/" + std::to_string (i)).c_str(), ("sword_clash_" + std::to_string (10 + i)).c_str(), "Steel", clash (0.3 + 0.01 * i)));
        auto tg2 = plug::folderTargets();
        std::vector<bool> fr2 ((size_t) SLOTS, true);
        std::vector<bool> avoid (many.size(), false);
        bool repeat = false; size_t total = 0;
        for (int round = 0; round < 3; ++round)
        {
            auto pk = assign (many, tg2, fr2, (uint32_t) (round + 1), 0.4f, &avoid);
            for (auto& p : pk) { if (avoid[(size_t) p.cand]) repeat = true; avoid[(size_t) p.cand] = true; ++total; }
        }
        std::printf ("three rounds picked %zu files, a repeat: %s\n", total, repeat ? "yes" : "no");
        CHECK (! repeat || total > many.size(), "reshuffle rounds take new files first");
    }

    // seeds repeat and shuffle
    auto a1 = assign (cs, targets, freeSlot, 5), a2 = assign (cs, targets, freeSlot, 5), a3 = assign (cs, targets, freeSlot, 6);
    bool same = a1.size() == a2.size(), diff = a1.size() != a3.size();
    for (size_t i = 0; same && i < a1.size(); ++i) same = a1[i].cand == a2[i].cand && a1[i].slot == a2[i].slot;
    for (size_t i = 0; ! diff && i < std::min (a1.size(), a3.size()); ++i) diff = a1[i].cand != a3[i].cand;
    CHECK (same, "the same seed gives the same picks");
    CHECK (diff, "another seed shuffles");

    // a slot the user loaded by hand is left alone
    auto lockedFree = freeSlot;
    lockedFree[(size_t) targets[0].first] = false;
    auto b = assign (cs, targets, lockedFree, 0);
    for (auto& p : b) CHECK (p.slot != targets[0].first, "a locked slot is not filled");

    // nothing in the folder: nothing assigned, and no crash
    CHECK (assign ({}, targets, freeSlot, 0).empty(), "empty folder");
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
