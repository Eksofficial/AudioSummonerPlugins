#pragma once
// Warband "Parchment" light skin: token values only (ARGB). Not wired in yet.
// Same token names as the wt:: palette (see docs/design-system/README.md), so a
// third style can be chosen next to Classic and Grimoire without changing widgets.
#include <cstdint>

namespace wb::lightskin
{
    inline constexpr uint32_t bg       = 0xfff4ecdb;  // vellum ground
    inline constexpr uint32_t panel    = 0xffebe0c8;  // bg-raised
    inline constexpr uint32_t mapBg    = 0xffe3d6b9;  // live map ground
    inline constexpr uint32_t border   = 0xffc9b88f;  // line (hairline)
    inline constexpr uint32_t line     = 0xffa8946a;  // line-strong
    inline constexpr uint32_t text     = 0xff2e2417;  // fg, ink brown
    inline constexpr uint32_t dim      = 0xff6e5f48;  // muted
    inline constexpr uint32_t brass    = 0xffb8651b;  // accent (ember)
    inline constexpr uint32_t alert    = 0xffd9822b;  // accent-hi
    inline constexpr uint32_t steel    = 0xff3f6a8f;  // accent-2
    inline constexpr uint32_t rust     = 0xff9a3b22;  // accent-3
    inline constexpr uint32_t tree     = 0xff5f7a45;
    inline constexpr uint32_t spark    = 0xffc79a1f;
    inline constexpr uint32_t ink      = 0xfffff8ea;  // text on filled accent
    inline constexpr uint32_t leader   = 0xffb8651b;  // Sources tab: the leader dot
    inline constexpr uint32_t sideTint = 0xff3f6a8f;  // Sources tab: voices that follow the sidechain
}
