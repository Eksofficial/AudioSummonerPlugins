#pragma once
// Cabal: the composer. A sound asked for by what it is (action, material, size) is written as a preset in the factory's own
// language (CabalPresets.h) and read by the same reader, so what it makes is an ordinary preset: every layer can be edited.
// Plain C++, no JUCE, message thread. The same Spec gives the same text every time.
#include "CabalPresets.h"

namespace cnc::compose
{
    inline const char* const kAction[]   = { "Slam", "Break", "Whoosh", "Rise", "Drop", "Magic", "Creature", "Braam" };
    inline const char* const kMaterial[] = { "Stone", "Metal", "Wood", "Bone", "Earth", "Glass", "Energy" };
    inline const char* const kSize[]     = { "Small", "Medium", "Large", "Colossal" };
    constexpr int kActions = 8, kMaterials = 7, kSizes = 4;

    struct Spec { int action = 0, material = 0, size = 2; std::uint32_t seed = 1; };

    std::string text (const Spec&);                              // the whole preset: name, about, tags, main, layers, ...
    std::unique_ptr<factory::Preset> make (const Spec&);         // read; errors is empty when the text is sound

    inline std::string text (const Spec&)      // (stub: the composer replaces this)
    {
        return "Composed\nA composed sound.\ncomposed\nmain 0\nlayer Sub: Legion / Bass drum, octave -2, to effects\n"
               "macro A: Sub.level by 1\nmacro B: Sub.level by 1\nmacro C: Sub.level by 1\nmacro D: Sub.level by 1\nmacro E: Sub.level by 1\nmacro F: Sub.level by 1\nmacro G: Sub.level by 1\nmacro H: Sub.level by 1\n";
    }
    inline std::unique_ptr<factory::Preset> make (const Spec& s)
    {
        const auto t = text (s); auto p = std::make_unique<factory::Preset>(); factory::Reader (*p, s.action == 2 ? 1 : s.action == 3 || s.action == 4 ? 8 : s.action == 5 ? 5 : s.action == 6 ? 2 : 0, t.c_str()); return p;
    }
}
