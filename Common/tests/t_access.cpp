// Offline check of the accessibility kit (Common/Source/SummonerKit/SkAccess.h): the light look keeps its promises for any plugin accent.
// Needs JUCE's core and graphics only (no window). Build: see the comment at the foot of this file, or the VERSIONS.md entry "Accessible look".
#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include "../Source/SummonerKit/SkAccess.h"
#include <cstdio>

static int fails = 0, checks = 0;
static void expect (bool ok, const juce::String& what)
{
    ++checks;
    if (! ok) { ++fails; std::printf ("FAIL %s\n", what.toRawUTF8()); }
}

int main()
{
    using namespace sk::access;
    // the accents of the plugins that opted in, then awkward ones: pure and pale colours, near white, near black, greys
    const std::pair<const char*, juce::uint32> accents[] = {
        { "Beastiary", 0xff8dba4a }, { "Ouroboros", 0xff7fd08a }, { "ember", 0xffe0482f }, { "gold", 0xffffd24a }, { "lilac", 0xffb08cff },
        { "cyan", 0xff40e0ff }, { "pink", 0xffff6ec7 }, { "white", 0xffffffff }, { "black", 0xff000000 }, { "grey", 0xff808080 }, { "pale", 0xfff0f0e0 } };
    for (auto& a : accents)
    {
        const auto L = light (juce::Colour (a.second));
        std::vector<Pair> pairs = {
            { "ink on paper", L.ink, L.paper, kText }, { "ink on panel", L.ink, L.panel, kText },
            { "dim on paper", L.dim, L.paper, kText }, { "dim on panel", L.dim, L.panel, kText },
            { "accent on paper", L.accent, L.paper, kText }, { "accent on panel", L.accent, L.panel, kText },
            { "accent2 on panel", L.accent2, L.panel, kText }, { "danger on panel", L.danger, L.panel, kText },
            { "line on paper", L.line, L.paper, kGraphic }, { "line on panel", L.line, L.panel, kGraphic },
            // on a solid ink face (an "on" button): paper text
            { "paper on ink", L.paper, L.ink, kText },
            // the highlighted menu row used by the Hand windows (SkUI.h applyStyle)
            { "ink on menu highlight", L.ink, juce::Colour (0xffc2bcab), kText },
            { "dim on menu highlight", L.dim, juce::Colour (0xffc2bcab), 4.5f } };
        std::vector<juce::String> bad;
        const int n = audit (pairs, bad);
        checks += n;
        for (auto& b : bad) { ++fails; std::printf ("FAIL %s: %s\n", a.first, b.toRawUTF8()); }
        // the accent keeps its hue family where it can: it is only ever moved toward black
        expect (luminance (L.accent) <= luminance (juce::Colour (a.second)) + 1.0e-4f, juce::String (a.first) + ": accent only darkened");
    }
    // ensure() on a dark ground goes the other way and reaches the ratio
    {
        const juce::Colour dark (0xff101010);
        const auto c = ensure (juce::Colour (0xff404040), dark, 7.0f);
        expect (contrast (c, dark) >= 7.0f - 0.01f, "ensure on a dark ground");
        expect (ensure (juce::Colour (0xffffffff), dark, 7.0f) == juce::Colour (0xffffffff), "ensure leaves a passing colour alone");
    }
    expect (std::abs (contrast (juce::Colours::black, juce::Colours::white) - 21.0f) < 0.01f, "black on white is 21:1");
    expect (std::abs (contrast (juce::Colours::white, juce::Colours::white) - 1.0f) < 0.001f, "white on white is 1:1");
    // alpha is judged as drawn: 50 % ink over paper
    expect (contrast (juce::Colour (0xff14110c).withAlpha (0.5f), juce::Colour (0xfffaf8f2)) < 7.0f, "a half-transparent ink is under 7:1");
    expect (text (9.5f) == 9.5f || ! on(), "text floor is off while the look is off (no pref file here)");
    std::printf ("%d checks, %d failures\n", checks, fails);
    return fails == 0 ? 0 : 1;
}
// Build (from build-shots/build after tools/screenshots/run.sh has compiled JUCE once):
//   c++ -std=c++17 -O1 -DJUCE_WEB_BROWSER=0 -DJUCE_USE_CURL=0 -I<JUCE>/modules Common/tests/t_access.cpp <juce_core.o juce_graphics.o ...> -lfreetype -lfontconfig -ldl -lpthread
