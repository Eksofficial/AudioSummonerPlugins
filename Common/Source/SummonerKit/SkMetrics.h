#pragma once
// Spacing tokens from docs/design-system (spacing: space-16, control height 32, header margin 24).
// Opt-in: a window uses these when it is rebuilt on the 32 px controls; nothing else reads them.
namespace sk::metrics
{
    constexpr int   kInset    = 16;     // editor edge inset
    constexpr int   kControlH = 32;     // buttons, selectors, switches, preset bar
    constexpr int   kHeaderH  = 48;     // top bar that holds 32 px controls
    constexpr int   kGap      = 8;      // between panels
    constexpr float kDimAlpha = 0.42f;  // a control that does not apply: dimmed, and says why in its value slot
}
