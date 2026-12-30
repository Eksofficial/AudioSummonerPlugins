#pragma once

// Where everything stands in the window, in points (1200 x 853). The same numbers as art/geom.py, which the Blender scene is built from.

#include <juce_gui_basics/juce_gui_basics.h>

namespace snc::ui::lay
{
    constexpr int W = 1200, H = 853;
    constexpr float kPlateW = 366, kPlateH = 192, kRingR = 58, kKnobR = 42;
    inline juce::Rectangle<float> plate (int i) { static const float y[3] = { 88, 291, 494 }; return { i < 3 ? 27.0f : 807.0f, y[i % 3], kPlateW, kPlateH }; }
    inline juce::Point<float> dial (int i) { const auto p = plate (i); return { i < 3 ? p.getX() + 92 : p.getRight() - 92, p.getY() + 86 }; }
    inline float textX (int i) { return plate (i).getX() + (i < 3 ? 180.0f : 24.0f); }
    constexpr float kSlotW = 162;
    inline juce::Point<float> slot (int i) { return { textX (i), plate (i).getY() + 164 }; }
    inline juce::Rectangle<float> thumb (int i) { const auto p = plate (i); return { p.getX() + (i < 3 ? 306.0f : 152.0f), p.getY() + 18, 32, 73 }; }
    const juce::Rectangle<int> mid { 403, 88, 394, 598 }, card { 491, 136, 219, 500 }, screen { 45, 722, 222, 72 }, foot { 27, 702, 1146, 112 };
    const juce::Rectangle<int> bypass { 560, 24, 92, 34 }, gear { 662, 24, 40, 34 }, help { 710, 24, 40, 34 }, prev { 764, 24, 40, 34 }, preset { 812, 24, 312, 34 }, next { 1132, 24, 40, 34 },
                               cardL { 434, 365, 42, 44 }, cardR { 725, 365, 42, 44 }, listen { 287, 738, 108, 40 }, same { 983, 716, 172, 38 }, changes { 983, 762, 82, 36 }, limit { 1073, 762, 82, 36 };
    inline juce::Rectangle<int> what (int i) { return { 411 + 92 * i, 740, 86, 36 }; }
    const juce::Point<float> logo { 59, 42 };
}
