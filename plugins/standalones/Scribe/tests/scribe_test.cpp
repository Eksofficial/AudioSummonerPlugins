#include "ScribeName.h"
#include <cstdio>
#include <cstdlib>

static int fails = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

int main()
{
    using namespace scribe;
    Fields f;
    f.catId = "GUNRif"; f.fxName = "Rifle Close"; f.creatorId = "APK"; f.sourceId = "Library";
    f.numbering = false;
    CHECK (build (f, 0, 1) == "GUNRif_Rifle Close_APK_Library");
    f.userData = "01";
    CHECK (build (f, 0, 1) == "GUNRif_Rifle Close_APK_Library_01");
    f.userData.clear();
    f.userCategory = "Ak47"; f.vendorCategory = "Heavy";
    CHECK (build (f, 0, 1) == "GUNRif-Ak47_Heavy-Rifle Close_APK_Library");
    f.userCategory.clear(); f.vendorCategory.clear();
    f.numbering = true; f.startNumber = 8; f.digits = 2;
    CHECK (build (f, 0, 3) == "GUNRif_Rifle Close 08_APK_Library");
    CHECK (build (f, 2, 3) == "GUNRif_Rifle Close 10_APK_Library");
    CHECK (build (f, 0, 1) == "GUNRif_Rifle Close_APK_Library");     // a single file is not numbered
    f.fxName = "  Rifle_Close--  a/b ";
    CHECK (build (f, 0, 1) == "GUNRif_Rifle Close a b_APK_Library");
    CHECK (problem (f).empty());
    f.catId = "NOPE"; CHECK (! problem (f).empty());
    f.catId = "GUNRif"; f.creatorId = ""; CHECK (! problem (f).empty());

    CHECK (clashes ({ "a", "b", "a" }).size() == 2);
    CHECK (clashes ({ "a", "b" }).empty());

    auto r = search ("rifle");
    CHECK (! r.empty());
    bool found = false;
    for (int i : r) if (std::string (sk::ucs::kList[i].id) == "GUNRif") found = true;
    CHECK (found);
    CHECK (search ("weap gun").size() <= r.size());
    CHECK (search ("zzzzqq").empty());
    // every CatID in the list is found by its own name, first
    int n = (int) (sizeof (sk::ucs::kList) / sizeof (sk::ucs::kList[0])), bad = 0;
    for (int i = 0; i < n; ++i)
    {
        auto s = search (sk::ucs::kList[i].id);
        if (s.empty() || std::string (sk::ucs::kList[s[0]].id) != sk::ucs::kList[i].id)
        {
            // another id may start with it (AMB vs AMBAir); the entry itself must still be in the results
            bool in = false; for (int k : s) if (k == i) in = true;
            if (! in) ++bad;
        }
    }
    CHECK (bad == 0);
    std::printf ("%d categories, %s\n", n, fails ? "FAILED" : "ok");
    return fails ? 1 : 0;
}
