#pragma once

// Where everything stands in the window, in points

#include <juce_gui_basics/juce_gui_basics.h>

namespace snc::ui::lay
{
    constexpr int W = 1400, H = 860;
    constexpr int kPanelW = 1106, kPanelH = 224, kGap = 11;
    const juce::Rectangle<int> chain { 16, 76, 240, 694 }, stack { 268, 76, 1124, 694 }, move { 16, 784, 1368, 62 }, pane { 268, 538, 1106, 232 };
    const juce::Rectangle<int> prev { 470, 14, 36, 34 }, preset { 470, 14, 360, 34 }, next { 794, 14, 36, 34 }, gear { 850, 14, 38, 34 }, help { 896, 14, 38, 34 }, licence { 948, 17, 108, 28 },
                               meters { 1064, 14, 222, 36 }, bypass { 1304, 14, 80, 34 };
    inline juce::Rectangle<int> row (int i) { return { 28, 116 + i * 50, 216, 45 }; }
    const juce::Rectangle<int> listen { 28, 474, 104, 32 }, what { 140, 474, 104, 32 }, same { 28, 513, 216, 32 }, changes { 28, 552, 104, 32 }, limit { 140, 552, 104, 32 };
    const juce::Point<float> output { 136, 657 };
}
