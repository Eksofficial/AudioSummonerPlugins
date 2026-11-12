#pragma once
// Two numbers for size. One for all text: every font the kit and the plugins make is this much larger than its design size
// (1.10 = 10% bigger). Change it here; nothing else moves. Pixel-scene fonts in cantrips are left alone.
namespace sk
{
    inline constexpr float kTextScale = 1.10f;
    // ... and every window opens this much larger than its design size (projects that saved a size keep it)
    inline constexpr float kDefaultUiScale = 1.15f;
}
