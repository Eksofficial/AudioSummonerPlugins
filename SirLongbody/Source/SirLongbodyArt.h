#pragma once

// Sir Longbody's scene: a medieval bakery. Your sound is a lump of dough on the
// bench and the dachshund baker (chef's hat, flour on his apron) watches over it.
// Drag the rolling pin to roll it out into a long baguette (0.25x to 8x), click the
// oven to listen: the dough turns golden as it plays. Sesame seeds sit on the
// attacks and stay put while the dough between them stretches. Flour = Smear,
// the wobble of the dough = Wag.
// Drawing only: SirLongbodyEditor.cpp feeds it the state. (The plain Pix / Sprite
// API from SkCantrip.h is all it uses, so it can be previewed outside JUCE.)

#ifdef SLB_PREVIEW
 #include "MockCantrip.h"
#else
 #include "SkCantrip.h"
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace slb::art
{
    using sk::cantrip::Pix;
    using sk::cantrip::Sprite;
    using sk::cantrip::makeSprite;

    constexpr int W = 224, H = 126;
    constexpr int kBench = 86;          // top of the bench: the dough sits on it
    constexpr int kDoughX = 58;         // left end of the dough
    constexpr int kDogX = 183, kDogY = 44;   // the baker's sprite is 39 x 42: its feet land on the bench

    struct State
    {
        float stretch = 2.0f, smear = 0.0f, wag = 0.0f, attacks = 1.0f;
        bool hasSound = false, playing = false, waiting = false, armed = false, recording = false, ready = false;
        float progress = 0.0f, recProgress = 0.0f, level = 0.0f;
        float seconds = 0.0f, outSeconds = 0.0f;
        bool dragging = false, hoverOven = false, hoverPin = false;
        double time = 0.0;
        const float* peaks = nullptr;   // 0..1, how loud the sound is along its length
        int nPeaks = 0;
    };

    // How long the dough is (px) for a stretch of 0.25x .. 8x: one octave is 26 px.
    inline float doughLen (float stretch) { return 10.0f + 26.0f * std::log2 (std::max (0.25f, stretch) / 0.25f); }
    inline float stretchForLen (float len) { return 0.25f * std::exp2 ((len - 10.0f) / 26.0f); }
    inline int doughStart() { return kDoughX; }
    inline int pinX (float stretch) { return doughStart() + (int) std::lround (doughLen (stretch)); }
    inline int doughHeight (float stretch)   // fat when short, a baguette when long
    {
        const float oct = std::log2 (std::max (0.25f, stretch) / 0.25f);   // 0 .. 5
        return 12 - (int) std::lround (oct * 1.2f);
    }

    // Where to click: the oven listens, the rolling pin stretches.
    struct Box { int x, y, w, h; bool has (float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; } };
    inline Box ovenBox() { return { 3, 28, 50, 60 }; }
    inline int pinCx (float stretch) { return pinX (stretch) - 3; }                              // the pin rests on the end of the dough
    inline int pinCy (float stretch) { return kBench - doughHeight (stretch) - 3; }
    inline Box pinBox (float stretch) { const int cx = pinCx (stretch), cy = pinCy (stretch); return { cx - 11, cy - 11, 24, 24 }; }

    namespace detail
    {
        inline juce::Colour C (uint32_t c) { return juce::Colour (c); }
        inline float clamp01 (float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

        inline void textC (Pix& px, const char* s, int cx, int y, uint32_t c, uint32_t shadow = 0xff000000u)
        {
            int n = 0; while (s[n] != 0) ++n;
            px.text (s, cx - (n * 6 - 1) / 2, y, c, shadow);
        }

        // the baker: a black-and-tan dachshund in a chef's toque and a red scarf, floppy ear, facing left towards his dough
        inline const Sprite& head (bool blink)
        {
            static const char* const open[] = {
                "..................WWWWWW.............",
                "..........WWWWWWWWWWWWWWWW...........",
                ".........WWWWWWWWWWWWWWWWWw..........",
                "........WWWWWWWWWWWWWWWWWWwwwww......",
                "........WWWWWWWWWWWWWWWWWWwwwwww.....",
                ".......WWWWWWWWWWWWWWWWWWWwwwwww.....",
                "........WWWWWWWWWWWWWWWWWWwwwwwww....",
                "........WWWWWWWWWWWWWWWWWWwwwwww.....",
                ".........WWWWWWWWWWWWWWwwwwwwwww.....",
                "..........WWWWWWWWWWWWWwwwwwwww......",
                "............wwwwwwwwwwwwwwww.........",
                "............cccccccccccccccc.........",
                ".....................................",
                "................KKKKKKKK.............",
                "...........TTTKKKKKKKKKKKK...........",
                "..........TttTTKKKKKKKKKKKK..........",
                "...........TTTKKKKKKKKKKKKKK.........",
                "...........bbbKKKKKKKKKKhkkkK........",
                "..........bEeebKKKKKKKKKuuuuk........",
                "..........bEEEbKKKKKKKhkuuuukk.......",
                ".NNN.KKKKKbEEEbKKKKKKKKuuukkuk.......",
                "NnnNNKKhhhhEEEbKKKKKKhkuukkkkkk......",
                "NNNNNKKhhhhhhKKKKKKKKKuuukkkkuk......",
                "NNNNNKKKKKKKKKKKKKKKKKuukkkkkkk......",
                ".KKKKKKKKKKKKKKKKKKKKKuukkkkkkk......",
                "..KKKKTTTTTKKKKKKKKKhkuukkkkkkkk.....",
                "...TMMMMMMMMMTKKKKKKhkuukkkkkkkk.....",
                "..TTTPPTTTTTTTTTTTTKhkuukkkkkkkk.....",
                "...TTPTTTTTTTTTTTTTThkuukkkkkkkk.....",
                "...........TTTTTTTTT.kuukkkkkkkk.....",
                "............TTTRRRRRRRRukkkkkkk......",
                "...........RRRRRRRRRRRRRRRRkkkkK.....",
                "...........RRrrrrrrrrrrrrRRkkkkKK....",
                "...........KrRRRrrrrrrrrrrkkkkkKKKK..",
                "..........KKKRRRKKKKKKhkukkkkkKKKKKK.",
                ".........KKTTRrrKKKKKKhkuukkkkKKKKKK.",
                "........KKTTTTrrKKKKKKKhkkkkkKKKKKKKK",
                ".....KKKKKKKTTTTKKKKKKKKhkkkKKKKKKKKK",
                ".....TTTTKKKTTTTKKKKKKKKKKKKKKKKKKKKK",
                ".....TTTTKKKTTTKKKKKKKKKKKKKKKKKKKKKK",
            };
            static const char* const shut[] = {
                "..................WWWWWW.............",
                "..........WWWWWWWWWWWWWWWW...........",
                ".........WWWWWWWWWWWWWWWWWw..........",
                "........WWWWWWWWWWWWWWWWWWwwwww......",
                "........WWWWWWWWWWWWWWWWWWwwwwww.....",
                ".......WWWWWWWWWWWWWWWWWWWwwwwww.....",
                "........WWWWWWWWWWWWWWWWWWwwwwwww....",
                "........WWWWWWWWWWWWWWWWWWwwwwww.....",
                ".........WWWWWWWWWWWWWWwwwwwwwww.....",
                "..........WWWWWWWWWWWWWwwwwwwww......",
                "............wwwwwwwwwwwwwwww.........",
                "............cccccccccccccccc.........",
                ".....................................",
                "................KKKKKKKK.............",
                "...........TTTKKKKKKKKKKKK...........",
                "..........TttTTKKKKKKKKKKKK..........",
                "...........TTTKKKKKKKKKKKKKK.........",
                "...........KKKKKKKKKKKKKhkkkK........",
                "..........KKKKKKKKKKKKKKuuuuk........",
                "..........KKKKKKKKKKKKhkuuuukk.......",
                ".NNN.KKKKKEEEEEKKKKKKKKuuukkuk.......",
                "NnnNNKKhhhhKKKKKKKKKKhkuukkkkkk......",
                "NNNNNKKhhhhhhKKKKKKKKKuuukkkkuk......",
                "NNNNNKKKKKKKKKKKKKKKKKuukkkkkkk......",
                ".KKKKKKKKKKKKKKKKKKKKKuukkkkkkk......",
                "..KKKKTTTTTKKKKKKKKKhkuukkkkkkkk.....",
                "...TMMMMMMMMMTKKKKKKhkuukkkkkkkk.....",
                "..TTTPPTTTTTTTTTTTTKhkuukkkkkkkk.....",
                "...TTPTTTTTTTTTTTTTThkuukkkkkkkk.....",
                "...........TTTTTTTTT.kuukkkkkkkk.....",
                "............TTTRRRRRRRRukkkkkkk......",
                "...........RRRRRRRRRRRRRRRRkkkkK.....",
                "...........RRrrrrrrrrrrrrRRkkkkKK....",
                "...........KrRRRrrrrrrrrrrkkkkkKKKK..",
                "..........KKKRRRKKKKKKhkukkkkkKKKKKK.",
                ".........KKTTRrrKKKKKKhkuukkkkKKKKKK.",
                "........KKTTTTrrKKKKKKKhkkkkkKKKKKKKK",
                ".....KKKKKKKTTTTKKKKKKKKhkkkKKKKKKKKK",
                ".....TTTTKKKTTTTKKKKKKKKKKKKKKKKKKKKK",
                ".....TTTTKKKTTTKKKKKKKKKKKKKKKKKKKKKK",
            };
            auto build = [] (const char* const* rows, size_t n)
            {
                return sk::cantrip::makeSpriteRows (std::vector<const char*> (rows, rows + n),
                                   { { 'K', 0xff231d22 }, { 'k', 0xff130f16 }, { 'h', 0xff4f4553 }, { 'T', 0xffc07a34 }, { 't', 0xffe3a35c }, { 'W', 0xfffaf6ea }, { 'w', 0xffdad3c1 }, { 'c', 0xffb9b2a0 }, { 'N', 0xff0c090b }, { 'n', 0xff6e646c }, { 'E', 0xff120a08 }, { 'b', 0xff3d1d10 }, { 'e', 0xffffffff }, { 'R', 0xffc43f2f }, { 'r', 0xff8f2c22 }, { 'M', 0xff3a1a14 }, { 'P', 0xffe0788a }, { 'u', 0xff3a2c30 } });
            };
            static const Sprite a = build (open, sizeof open / sizeof open[0]), b = build (shut, sizeof shut / sizeof shut[0]);
            return blink ? b : a;
        }

        inline void bakery (Pix& px, double t, bool lit)
        {
            // stone wall
            px.rect (0, 0, W, kBench, 0xff3b2e2b);
            for (int row = 0; row < kBench; row += 8)
            {
                px.rect (0, row, W, 1, 0xff2c2220);
                for (int x = ((row / 8) & 1) ? 6 : 16; x < W; x += 20) px.rect (x, row, 1, 8, 0xff2c2220);
            }
            // a round window with morning light
            px.rect (98, 6, 28, 28, 0xff5a4638);
            for (int y = 0; y < 24; ++y) for (int x = 0; x < 24; ++x)
            {
                const int dx = x - 12, dy = y - 12;
                if (dx * dx + dy * dy <= 144) px.set (100 + x, 8 + y, y < 12 ? 0xfff2c27a : 0xffe49a4a);
            }
            px.rect (111, 8, 2, 24, 0xff5a4638); px.rect (100, 19, 24, 2, 0xff5a4638);
            // sunbeam over the bench
            for (int k = 0; k < 18; ++k) px.blendRect (112 - k + k / 2, 34 + k * 2, 14 + k, 2, C (0xffffe6a0), 0.045f);
            // a shelf of loaves, left and right of the window
            for (int s = 0; s < 2; ++s)
            {
                const int sx = s == 0 ? 60 : 134;
                px.rect (sx, 38, 32, 3, 0xff6b4a2c); px.rect (sx, 41, 32, 1, 0xff2a1c10);
                for (int l = 0; l < 3; ++l)
                {
                    const int lx = sx + 2 + l * 10;
                    px.rect (lx + 1, 31, 8, 7, 0xffc98a3a); px.rect (lx, 33, 10, 5, 0xffc98a3a);
                    px.rect (lx + 2, 31, 4, 1, 0xffe9b45e); px.rect (lx + 2, 34, 1, 3, 0xff9a6226); px.rect (lx + 6, 34, 1, 3, 0xff9a6226);
                }
            }
            // hanging garlic and herbs
            for (int k = 0; k < 4; ++k)
            {
                const int hx = 136 + k * 10 + (k & 1);
                px.rect (hx, 6, 1, 6 + (k % 2) * 3, 0xff6b5a3a);
                px.rect (hx - 1, 12 + (k % 2) * 3, 3, 3, k % 2 ? 0xffe8e0c8 : 0xff6f8f3a);
            }
            // the bench: top, then planks and a drawer
            px.rect (0, kBench, W, 3, 0xff9a6a3a);
            px.rect (0, kBench, W, 1, 0xffc79258);
            px.rect (0, kBench + 3, W, H - kBench - 3, 0xff6a4426);
            for (int x = 0; x < W; x += 28) px.rect (x, kBench + 3, 1, H - kBench - 3, 0xff4a2e18);
            px.rect (70, 94, 40, 10, 0xff7c5030); px.rect (70, 94, 40, 1, 0xff9a6a3a); px.rect (88, 98, 4, 2, 0xffd9a441);
            px.rect (0, kBench + 3, W, 1, 0xff4a2e18);
            (void) t; (void) lit;
        }

        inline void oven (Pix& px, double t, bool hot, bool hover, bool waiting)
        {
            const int x0 = 4, x1 = 52;
            // body: a brick dome
            for (int y = 34; y < kBench; ++y)
            {
                const int inset = y < 48 ? (48 - y) / 2 + (y < 40 ? 2 : 0) : 0;
                for (int x = x0 + inset; x < x1 - inset; ++x)
                {
                    const bool mortar = ((y - 34) % 6) == 0 || (((x + (((y - 34) / 6) & 1) * 5) % 10) == 0);
                    px.set (x, y, mortar ? 0xff4a2a22 : ((x + y) % 7 == 0 ? 0xff8a4c36 : 0xff7a4130));
                }
            }
            // chimney
            px.rect (38, 22, 10, 14, 0xff6b3a2a); px.rect (36, 20, 14, 3, 0xff4a2a22);
            // the mouth
            const int mx = 14, mw = 28, my = 54, mh = 30;
            for (int y = 0; y < mh; ++y)
            {
                const int cut = y < 8 ? 8 - y : 0;
                px.rect (mx + (cut > 0 ? (int) std::lround (cut * 0.8) : 0), my + y, mw - (cut > 0 ? (int) std::lround (cut * 1.6) : 0), 1, 0xff170c08);
            }
            // fire
            const float heat = hot ? 1.0f : (hover || waiting ? 0.7f : 0.45f);
            for (int k = 0; k < 7; ++k)
            {
                const float f = 0.5f + 0.5f * std::sin ((float) t * (6.0f + k * 1.3f) + k * 2.1f);
                const int fh = 3 + (int) std::lround ((5.0f + 7.0f * heat) * f);
                const int fx = mx + 3 + k * 3;
                px.rect (fx, my + mh - fh, 3, fh, 0xffe07a1a);
                px.rect (fx + 1, my + mh - fh + 2, 1, std::max (1, fh - 3), 0xfff5c050);
            }
            px.rect (mx + 1, my + mh - 2, mw - 2, 2, 0xff4a2a14);   // logs
            px.blendRect (mx - 4, my - 2, mw + 8, mh + 6, C (0xffff8a2a), 0.10f * heat);
            if (hot) px.blendRect (x0, 34, x1 - x0, kBench - 34, C (0xffff9a3a), 0.10f);
            // the door's rim
            if (hover) { px.rect (mx - 1, my + 6, 1, mh - 6, 0xfffff0b0); px.rect (mx + mw, my + 6, 1, mh - 6, 0xfffff0b0); px.rect (mx + 6, my - 1, mw - 12, 1, 0xfffff0b0); }
            // smoke
            for (int m = 0; m < 5; ++m)
            {
                const float ph = std::fmod ((float) t * 0.35f + m * 0.2f, 1.0f);
                const int sx = 43 + (int) std::lround (std::sin (ph * 6.0f + m) * 3.0f + ph * 5.0f), sy = 18 - (int) (ph * 16.0f);
                if (sy > 0) px.blendRect (sx, sy, 3, 3, C (0xffbfb8b0), (1.0f - ph) * (hot ? 0.6f : 0.3f));
            }
        }
    }

    // The whole scene.
    inline void draw (Pix& px, const State& s)
    {
        using namespace detail;
        const double t = s.time;
        bakery (px, t, s.playing);
        oven (px, t, s.playing, s.hoverOven, s.waiting);

        // the baker behind the bench
        {
            const bool talking = s.playing;
            const float bob = talking ? std::sin ((float) t * 12.0f) : 0.0f;
            const int hy = kDogY + (talking && bob > 0.3f ? 1 : 0);
            px.rect (kDogX + 6, hy + 36, 30, kBench - hy - 36, 0xff231d22);      // (fills the gap when he bobs)
            const bool blink = std::fmod (t, 4.3) > 4.15;
            px.sprite (head (blink), kDogX, hy);
            px.set (kDogX + 30, hy + 20, 0xffffffff);                           // a speck of flour on his ear
        }

        const float len = doughLen (s.stretch);
        const int x0 = doughStart(), x1 = x0 + (int) std::lround (len);
        const int h = doughHeight (s.stretch);
        const int ilen = x1 - x0;
        const float wob = s.wag;
        const float wsp = 3.0f + 12.0f * wob;
        const float bakedX = s.playing ? (float) x0 + s.progress * (float) ilen : -1.0f;

        // shadow on the bench
        px.blendRect (x0 + 1, kBench - 1, ilen + 4, 2, C (0xff000000), 0.35f);

        // the dough, a column at a time
        for (int x = x0; x < x1; ++x)
        {
            const int c = x - x0;
            const int cm = std::min (c, ilen - 1 - c);
            const int r = h / 2;
            int inset = 0;
            if (cm < r) inset = (int) std::lround ((float) r - std::sqrt (std::max (0.0f, (float) (r * r) - (float) ((r - cm - 0.5f) * (r - cm - 0.5f)))));
            const int wob1 = (int) std::lround (std::sin ((float) x * 0.28f + (float) t * wsp) * wob * 2.0f);
            const int top = kBench - h + inset + wob1 * (cm > 2 ? 1 : 0);
            const bool baked = bakedX > 0.0f && (float) x < bakedX;
            const bool edgeGlow = bakedX > 0.0f && std::abs ((float) x - bakedX) < 4.0f;
            const uint32_t light = baked ? 0xffe0a24e : 0xfff2e2b8;
            const uint32_t mid = baked ? 0xffc98a3a : 0xffe6d09c;
            const uint32_t dark = baked ? 0xff9a6226 : 0xffc4a870;
            px.set (x, top, 0xff3a2414);
            for (int y = top + 1; y < kBench; ++y)
            {
                const int d = y - top;
                uint32_t col = d <= 1 ? light : (y >= kBench - 2 ? dark : mid);
                if (c == 0 || c == ilen - 1) col = dark;
                px.set (x, y, col);
            }
            // score marks: slashes on the crust
            if (ilen > 30 && h >= 8 && ((c + 6) % 14) < 2 && cm > 3) px.set (x, top + 2 + ((c + 6) % 14), baked ? 0xff7a4a1c : 0xffb89a60);
            if (edgeGlow) px.blend (x, top - 1, C (0xfffff0b0), 0.6f);
        }
        // the sound itself, a faint wave pressed into the dough
        if (s.hasSound && s.peaks != nullptr && s.nPeaks > 0 && ilen > 4)
        {
            for (int x = x0 + 2; x < x1 - 2; ++x)
            {
                const int i = std::min (s.nPeaks - 1, (int) ((double) (x - x0) / std::max (1, ilen) * s.nPeaks));
                const int hh = std::max (0, (int) std::lround (std::sqrt (s.peaks[i]) * (float) (h - 4) * 0.45f));
                px.blendRect (x, kBench - h / 2 - hh, 1, hh * 2 + 1, C (0xff5a3414), 0.45f);
            }
            // sesame seeds sit on the attacks and do not stretch
            const float keep = clamp01 (s.attacks);
            if (keep > 0.04f)
            {
                int lastSeed = -100;
                for (int x = x0 + 4; x < x1 - 4; ++x)
                {
                    const int i = std::min (s.nPeaks - 1, (int) ((double) (x - x0) / std::max (1, ilen) * s.nPeaks));
                    const float v = s.peaks[i];
                    const int i0 = std::max (0, i - 2), i1 = std::min (s.nPeaks - 1, i + 2);
                    bool peak = v > 0.3f;
                    for (int k = i0; k <= i1 && peak; ++k) if (s.peaks[k] > v) peak = false;
                    if (peak && x - lastSeed >= 6)
                    {
                        lastSeed = x;
                        const int sy = kBench - h + 3 + (x * 7) % std::max (1, h - 6);
                        const uint32_t col = 0xfff8f0d8;
                        px.set (x, sy, col);
                        if (keep > 0.35f) px.set (x + 1, sy, col);
                        if (keep > 0.7f) { px.set (x, sy + 1, col); px.set (x + 1, sy + 1, 0xffb89a60); }
                    }
                }
            }
        }
        else if (! s.hasSound && ilen > 6)
            for (int x = x0 + 3; x < x1 - 3; x += 6) px.set (x, kBench - h / 2, 0xffb89a60);

        if (s.recording)
        {
            const int fx = x0 + (int) std::lround (s.recProgress * (float) ilen);
            px.blendRect (x0, kBench - h, fx - x0, h, C (0xffff5040), 0.45f);
        }
        if (s.playing)   // a glow where it is baking now
        {
            const int gx = x0 + (int) std::lround (s.progress * (float) ilen);
            for (int k = -4; k <= 4; ++k) px.blendRect (gx + k, kBench - h - 2, 1, h + 2, C (0xfffff0b0), 0.4f * (1.0f - std::abs (k) / 5.0f));
        }

        // flour (Smear): a dusted top and a cloud drifting over it
        if (s.smear > 0.01f)
        {
            for (int x = x0 + 1; x < x1 - 1; ++x)
                if (((x * 13) % 10) < (int) std::lround (s.smear * 7.0f)) px.blend (x, kBench - h + 1 + (x * 5) % 3, C (0xffffffff), 0.7f * s.smear + 0.2f);
            const int puffs = 3 + (int) std::lround (s.smear * 22.0f);
            for (int m = 0; m < puffs; ++m)
            {
                const float ph = std::fmod ((float) t * (0.10f + 0.02f * (m % 7)) + m * 0.137f, 1.0f);
                const int mx = x0 + (int) ((float) ilen * std::fmod (m * 0.381f + 0.07f, 1.0f)) + (int) std::lround (std::sin (ph * 6.28f + m) * 3.0f);
                const int my = kBench - h - 1 - (int) (ph * (10.0f + 24.0f * s.smear));
                px.blendRect (mx, my, 2, 2, C (0xfffaf6ec), (1.0f - ph) * (0.35f + 0.5f * s.smear));
            }
        }

        // the rolling pin, resting on the end of the dough: drag me
        {
            const bool lit = s.hoverPin || s.dragging;
            const int cx = pinCx (s.stretch), cy = pinCy (s.stretch) - (lit ? 1 : 0);
            const float ang = len * 0.22f;
            px.blendRect (cx - 6, kBench - 2, 14, 2, C (0xff000000), 0.3f);   // its shadow
            for (int dy = -6; dy <= 6; ++dy) for (int dx = -6; dx <= 6; ++dx)
            {
                const int d2 = dx * dx + dy * dy;
                if (d2 > 38) continue;
                uint32_t col = d2 > 30 ? 0xff3a2414 : (dx + dy < -2 ? 0xffd8a868 : (dx + dy > 4 ? 0xff9a6a3a : 0xffbb8a50));
                if (lit && d2 > 30) col = 0xfffff0b0;
                px.set (cx + dx, cy + dy, col);
            }
            px.rect (cx + (int) std::lround (std::cos (ang) * 4.0f), cy + (int) std::lround (std::sin (ang) * 4.0f), 2, 2, 0xff6a4426);   // the grain turns as you roll
            px.rect (cx - 1, cy - 1, 3, 3, 0xff6a4426);   // the handle
            px.text ("<>", cx - 5, cy - 16 + (int) std::lround (std::sin ((float) t * 3.0f) * 1.5f), lit ? 0xfffff0b0 : 0xff9c8650);
        }

        // hints over the oven
        if (s.hoverOven) textC (px, s.playing ? "STOP" : "LISTEN", 28, 24, 0xfffff0b0);

        // thinking, listening
        if (s.waiting)
        {
            const int n = 1 + (int) (t * 3.0) % 3;
            for (int i = 0; i < n; ++i) px.rect (kDogX + 4 + i * 5, kDogY - 6 + (i % 2), 3, 3, 0xfff3e7cc);
        }
        if (s.armed || s.recording)
        {
            const bool on = s.recording || std::fmod (t, 1.0) < 0.6;
            if (on) px.rect (205, 8, 8, 8, 0xffe0382a);
            px.text (s.recording ? "REC" : "ARM", 176, 9, 0xfff3e7cc);
        }

        // readouts
        {
            char buf[40];
            px.blendRect (2, 2, s.hasSound ? 74 : 40, s.hasSound ? 24 : 14, C (0xff0d0a10), 0.6f);
            std::snprintf (buf, sizeof buf, "%.2fX", (double) s.stretch);
            px.text (buf, 5, 5, 0xffffe9a8);
            px.text (buf, 6, 5, 0xffffe9a8);
            if (s.hasSound)
            {
                std::snprintf (buf, sizeof buf, "%.1f > %.1f S", (double) s.seconds, (double) s.outSeconds);
                px.text (buf, 5, 15, 0xffcdbf9c);
            }
        }

        // the scroll along the bottom: status
        {
            px.rect (10, 109, W - 20, 13, 0xffe0cf9f);
            px.rect (10, 109, W - 20, 1, 0xffb59a5a); px.rect (10, 121, W - 20, 1, 0xffb59a5a);
            px.rect (7, 108, 5, 15, 0xffc9b177); px.rect (W - 12, 108, 5, 15, 0xffc9b177);
            px.rect (7, 108, 5, 1, 0xff6e5a2c); px.rect (7, 122, 5, 1, 0xff6e5a2c);
            px.rect (W - 12, 108, 5, 1, 0xff6e5a2c); px.rect (W - 12, 122, 5, 1, 0xff6e5a2c);
            const char* msg = "ARM INPUT, THEN PLAY YOUR TRACK";
            if (s.recording) msg = "LISTENING...";
            else if (s.armed) msg = "WAITING FOR A SOUND...";
            else if (s.waiting) msg = "KNEADING THE DOUGH...";
            else if (s.playing) msg = "CLICK THE OVEN TO STOP";
            else if (s.hasSound && ! s.ready) msg = "DRAG THE ROLLING PIN";
            else if (s.hasSound) msg = "CLICK THE OVEN TO LISTEN";
            textC (px, msg, W / 2, 112, 0xff3a2a1a, 0u);
        }
    }
}
