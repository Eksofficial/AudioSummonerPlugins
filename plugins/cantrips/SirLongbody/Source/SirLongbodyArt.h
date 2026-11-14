#pragma once

// Sir Longbody's scene: the royal armoury. The dachshund knight (great helm with a red
// plume, red tabard with a bone) is as long as your sound: his body is a row of steel
// plates, one for every fifth of a stretch step (about 5 per 1x). Two tailor mice hold a
// tape measure from his nose to his tail and read out how many knights long he is (a
// ladder for the tailor above 6x; a pup-sized knight below 1x). A blacksmith mouse hammers
// at an anvil by the forge: the hammer strikes in the rhythm of Keep Attacks (at 0 he files
// and hums). Smear = sparks and steam, the whole scene fogs at 100 %. Wag = the tail
// sweeping and helmets shaken off the shelf with a CLANG. When a rendered result is ready
// the sword stands at his side. Click the forge to listen (it glows while it plays); drag
// the brass slider on the measuring rod on the floor to change the length (0.25x to 8x).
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
    constexpr int kFloor = 88;          // top of the floor: everyone stands on it
    constexpr int kRodX = 40, kRodY = 98;   // the measuring rod on the floor (its zero end)

    struct State
    {
        float stretch = 2.0f, smear = 0.0f, wag = 0.0f, attacks = 1.0f;
        bool hasSound = false, playing = false, waiting = false, armed = false, recording = false, ready = false;
        float progress = 0.0f, recProgress = 0.0f, level = 0.0f;
        float seconds = 0.0f, outSeconds = 0.0f;
        bool dragging = false, hoverForge = false, hoverRod = false;
        double time = 0.0;
        const float* peaks = nullptr;   // 0..1, how loud the sound is along its length (not drawn any more)
        int nPeaks = 0;
    };

    // The rod: one octave of stretch (0.25x .. 8x) is 26 px.
    inline float rodLen (float stretch) { return 10.0f + 26.0f * std::log2 (std::max (0.25f, stretch) / 0.25f); }
    inline float stretchForLen (float len) { return 0.25f * std::exp2 ((len - 10.0f) / 26.0f); }
    inline int rodStart() { return kRodX; }
    inline int rodX (float stretch) { return rodStart() + (int) std::lround (rodLen (stretch)); }

    // Where to click: the forge listens, the slider on the rod stretches.
    struct Box { int x, y, w, h; bool has (float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; } };
    inline Box forgeBox() { return { 186, 26, 38, 62 }; }
    inline Box rodBox (float stretch) { return { rodX (stretch) - 8, kRodY - 7, 17, 15 }; }

    namespace detail
    {
        inline juce::Colour C (uint32_t c) { return juce::Colour (c); }
        inline float clamp01 (float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
        // an integer hash, all unsigned (no signed overflow): 0..1
        inline float rnd (uint32_t n)
        {
            n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16;
            return (float) (n & 0xffffffu) / 16777216.0f;
        }

        constexpr uint32_t ST = 0xff8fa3b8, SH = 0xff5c6b7c, HI = 0xffcbd7e3, RV = 0xff3a4553, RED = 0xffb83a2b, REDL = 0xffd94a37,
                           FUR = 0xff8a5a3a, FURD = 0xff5a3a28, PAPER = 0xffe6d5ae, GOLD = 0xffd9a54a, MOUSE = 0xff9a9aa6, MOUSED = 0xff6c6c78,
                           DARK = 0xff0e0a08, WOOD = 0xff6a4a30;

        inline void textC (Pix& px, const char* s, int cx, int y, uint32_t c, uint32_t shadow = 0xff000000u)
        {
            int n = 0; while (s[n] != 0) ++n;
            px.text (s, cx - (n * 6 - 1) / 2, y, c, shadow);
        }

        // a mouse, 7 px wide, tail to the left
        inline void mouse (Pix& px, int x, int y, double t, int i, bool up)
        {
            const int f = (int) std::lround (std::sin (t * 9.0 + i * 1.7));
            px.rect (x + 1, y, 5, 4, MOUSE); px.rect (x, y + 1, 2, 2, MOUSED); px.rect (x + 5, y - 1, 2, 2, MOUSED); px.rect (x + 5, y + 1, 1, 1, 0xff14100e);
            px.rect (x + 1, y + 4, 1, 2 + f, MOUSED); px.rect (x + 5, y + 4, 1, 2 - f, MOUSED);
            px.rect (x - 2, y + 3 - (up ? 1 : 0), 2, 1, 0xffd9a0a8);
        }

        // a great helm facing right, 12 x 11 (small: the pup's, 8 x 7)
        inline void helm (Pix& px, int x, int y, int plume, bool small)
        {
            if (small)
            {
                px.rect (x, y, 8, 7, ST); px.rect (x, y, 8, 1, HI); px.rect (x, y + 5, 8, 2, SH);
                px.rect (x + 4, y + 2, 4, 1, DARK); px.rect (x + 2, y + 2, 2, 1, DARK); px.rect (x + 5, y + 4, 2, 1, DARK);
                px.rect (x + 3, y - 3, 2, 3, RED); px.rect (x + 1, y - 2 + plume, 3, 2, REDL);
                return;
            }
            px.rect (x, y, 12, 11, ST); px.rect (x, y, 12, 2, HI); px.rect (x, y + 9, 12, 2, SH);
            px.rect (x + 6, y + 3, 6, 2, DARK); px.rect (x + 3, y + 3, 3, 2, DARK); px.rect (x + 9, y + 6, 2, 1, DARK); px.rect (x + 10, y + 7, 1, 1, DARK);
            px.rect (x + 5, y - 4, 2, 4, RED); px.rect (x + 3, y - 6, 5, 3, RED); px.rect (x + 1, y - 4 + plume, 3, 3, REDL); px.rect (x + 8, y, 1, 11, SH);
        }

        inline void plate (Pix& px, int x, int y, int w, int h, int i, uint32_t tint, float tintA)
        {
            px.rect (x, y, w, h, ST); px.rect (x, y, w, 2, HI); px.rect (x, y + h - 2, w, 2, SH);
            px.rect (x + w / 2, y + 3, 1, h - 6, RV); px.rect (x + 1, y + 3, 1, 1, HI);
            if (i % 3 == 0) px.rect (x + 1, y + h - 4, w - 2, 2, RED);
            if (tintA > 0.0f) px.blendRect (x, y, w, h, C (tint), tintA);
        }

        inline void armoury (Pix& px)
        {
            // stone wall
            px.rect (0, 0, W, kFloor, 0xff1d1411);
            for (int yy = 0; yy < 80; yy += 9)
                for (int xx = ((yy / 9) % 2) * 8; xx < W; xx += 16)
                    px.rect (xx, yy, 15, 8, ((xx + yy) / 8) % 3 ? 0xff261a15 : 0xff2d201a);
            // a banner: red, with a bone
            px.rect (112, 4, 18, 2, 0xff5b3a24);
            px.rect (114, 6, 14, 24, 0xff7a2d22); px.rect (114, 6, 14, 2, 0xffa94a37);
            for (int k = 0; k < 7; ++k) px.rect (114 + k * 2, 30 + (k & 1) * 2, 2, 2, 0xff7a2d22);
            px.rect (118, 16, 6, 2, 0xfff0e6d0); px.rect (117, 15, 2, 4, 0xfff0e6d0); px.rect (123, 15, 2, 4, 0xfff0e6d0);
            // the shelf
            px.rect (8, 38, 92, 3, 0xff5b3a24); px.rect (8, 41, 92, 1, 0xff2a1c10);
            // floor
            px.rect (0, kFloor, W, H - kFloor, 0xff3a2619); px.rect (0, kFloor, W, 2, 0xff51341f);
            for (int xx = 0; xx < W; xx += 14) px.rect (xx, kFloor + 2, 1, H - kFloor - 2, 0xff2b1b12);
        }

        inline void shelfHelm (Pix& px, int x, int y)
        {
            px.rect (x, y, 9, 8, ST); px.rect (x, y, 9, 2, HI); px.rect (x + 4, y + 3, 5, 1, DARK);
        }

        inline void forge (Pix& px, double t, bool hot, bool hover, bool waiting)
        {
            px.rect (188, 34, 34, 54, 0xff4a342a);
            for (int row = 36; row < kFloor; row += 6)
            {
                px.rect (188, row, 34, 1, 0xff33231b);
                for (int x = 190 + (((row / 6) & 1) ? 4 : 0); x < 222; x += 9) px.rect (x, row, 1, 6, 0xff33231b);
            }
            px.rect (185, 30, 40, 5, 0xff33231b); px.rect (185, 30, 40, 1, 0xff5a4438);   // the hood
            px.rect (198, 18, 14, 13, 0xff33231b);                                        // the chimney
            px.rect (196, 56, 18, 28, DARK);                                              // the mouth
            const float heat = hot ? 1.0f : (hover || waiting ? 0.75f : 0.5f);
            for (int k = 0; k < 6; ++k)
            {
                const float f = 0.5f + 0.5f * std::sin ((float) t * (6.0f + k * 1.3f) + k * 2.1f);
                const int fh = 4 + (int) std::lround ((5.0f + 9.0f * heat) * f);
                const int fx = 197 + k * 3;
                px.rect (fx, 83 - fh, 3, fh, 0xffe8793a);
                px.rect (fx + 1, 83 - fh + 3, 1, std::max (1, fh - 4), 0xffffb04a);
            }
            px.rect (197, 82, 16, 2, 0xff4a2a14);
            px.blendRect (190, 50, 30, 38, C (0xffff8a2a), 0.10f * heat);
            if (hot) px.blendRect (188, 34, 34, 54, C (0xffff9a3a), 0.12f);
            if (hover) { px.rect (195, 62, 1, 22, 0xfffff0b0); px.rect (214, 62, 1, 22, 0xfffff0b0); px.rect (200, 55, 10, 1, 0xfffff0b0); }
        }
    }

    // The whole scene.
    inline void draw (Pix& px, const State& s)
    {
        using namespace detail;
        const double t = s.time;
        const float sm = clamp01 (s.smear), wg = clamp01 (s.wag), keep = clamp01 (s.attacks);

        armoury (px);
        forge (px, t, s.playing, s.hoverForge, s.waiting);

        // the shelf: six helmets; with Wag the tail shakes them off, one by one
        bool fallen[6] = {};
        struct Fall { int x, y; double dt; bool on; } falls[6] = {};
        for (int i = 0; i < 6; ++i)
        {
            const int hx = 12 + i * 14;
            if (wg > 0.02f)
            {
                const double period = 7.0 - 4.0 * wg, ph = (t + i * 1.7) / period;
                const double cyc = std::floor (ph), dt = (ph - cyc) * period;
                const uint32_t cu = (uint32_t) (long long) cyc;
                if (dt < 2.6 && rnd (cu * 7u + (uint32_t) i * 131u) < 0.25f + 0.7f * wg)
                {
                    fallen[i] = true;
                    falls[i] = { hx + (int) std::lround (std::min (dt, 1.6) * 10.0), (int) std::lround (std::min (78.0, 30.0 + dt * dt * 130.0)), dt, true };
                }
            }
            if (! fallen[i]) shelfHelm (px, hx, 30);
        }

        // the knight: one steel plate per fifth of a stretch step
        const int n = std::max (1, (int) std::lround (5.0f * s.stretch));
        const int cnt = std::min (n, 22), segW = 5, total = cnt * segW;
        const bool pup = s.stretch < 1.0f;
        const int hx = 112 + std::min(28, total / 2), x0 = hx - total, y0 = 70;
        const int bob = s.playing ? (int) std::lround (std::sin (t * 10.0)) : (int) std::lround (std::sin (t * 2.0) * 0.6);
        // legs
        for (int p = x0 + 4; p < hx - 6; p += 30) { px.rect (p, y0 + 9, 2, 8, FURD); px.rect (p + 5, y0 + 9, 2, 8, FURD); }
        px.rect (hx - 8, y0 + 9, 2, 8, FURD); px.rect (hx - 3, y0 + 9, 2, 8, FURD);
        px.rect (x0 + 4 + 0, y0 + 16, 3, 1, DARK);
        for (int i = 0; i < cnt; ++i)
        {
            float a = 0.0f; uint32_t col = 0xfffff0b0;
            if (s.playing && (float) (i + 1) / (float) cnt <= s.progress + 1.0f / (float) cnt && (float) i / (float) cnt <= s.progress) a = 0.30f;
            if (s.recording && (float) i / (float) cnt < s.recProgress) { a = 0.45f; col = 0xffff5040; }
            plate (px, x0 + i * segW, y0, segW, 9, i, col, a);
        }
        // the tail: sweeping
        {
            const float sw = (float) std::sin (t * (3.8 + 6.2 * wg)) * (0.15f + 0.85f * wg);
            px.rect (x0 - 4, y0 - 1 - (int) std::lround (sw * 6.0f), 4, 3, FURD);
            px.rect (x0 - 7, y0 - 4 - (int) std::lround (sw * 9.0f), 4, 4, FURD);
        }
        // head, snout, tabard with a bone
        if (pup)
        {
            helm (px, hx, y0 + 1 + bob, bob, true);
            px.rect (hx + 7, y0 + 4 + bob, 5, 3, FUR); px.rect (hx + 10, y0 + 4 + bob, 2, 2, DARK);
        }
        else
        {
            helm (px, hx, y0 - 4 + bob, bob, false);
            px.rect (hx + 11, y0 + 2 + bob, 7, 4, FUR); px.rect (hx + 16, y0 + 2 + bob, 3, 3, DARK);
        }
        px.rect (hx - 2, y0 + 3, 5, 6, RED); px.rect (hx - 1, y0 + 5, 3, 1, 0xfffaf0dc); px.rect (hx - 2, y0 + 4, 1, 3, 0xfffaf0dc); px.rect (hx + 2, y0 + 4, 1, 3, 0xfffaf0dc);

        // the sword at his side when a result is ready
        if (s.ready)
        {
            const int sx = hx + 22;
            px.rect (sx, y0 + 4, 2, 13, HI); px.rect (sx + 1, y0 + 4, 1, 13, ST); px.rect (sx - 3, y0 + 3, 8, 2, GOLD);
            px.rect (sx, y0 - 1, 2, 4, WOOD); px.rect (sx - 1, y0 - 3, 4, 2, GOLD);
            const int g = (int) (std::fmod (t * 6.0, 14.0));
            px.blend (sx, y0 + 4 + g, C (0xffffffff), 0.9f);
        }

        // the tape measure, nose to tail, held by a tailor mouse at each end
        {
            const int tapeY = y0 - 12, tx0 = x0, tx1 = hx + 14;
            px.rect (tx0, tapeY, tx1 - tx0, 3, PAPER);
            for (int p = tx0; p < tx1; p += 4) px.rect (p, tapeY + ((p % 20) < 4 ? 3 : 2), 1, (p % 20) < 4 ? 3 : 1, 0xff3d2619);
            if (s.stretch > 6.0f)   // the ladder
            {
                px.rect (tx0 - 16, tapeY - 2, 2, 28, WOOD); px.rect (tx0 - 12, tapeY - 2, 2, 28, WOOD);
                for (int q = 0; q < 4; ++q) px.rect (tx0 - 16, tapeY + 4 + q * 7, 6, 1, WOOD);
            }
            mouse (px, tx0 - 10, tapeY - 4, t, 3, false);
            mouse (px, tx1 + 3, tapeY - 4, t, 4, false);
            char buf[40];
            if (std::abs (s.stretch - 1.0f) < 0.05f) std::snprintf (buf, sizeof buf, "1.0 KNIGHT");
            else if (s.stretch < 1.0f) std::snprintf (buf, sizeof buf, "%.2f KNIGHT", (double) s.stretch);
            else std::snprintf (buf, sizeof buf, "%.1f KNIGHTS", (double) s.stretch);
            textC (px, buf, (tx0 + tx1) / 2, tapeY - 11, 0xfff0d59a);
        }

        // the blacksmith: an anvil and a hammer; Keep Attacks sets how often he strikes
        const int ax = 166;
        px.rect (ax, 82, 16, 4, 0xff33231b); px.rect (ax + 2, 78, 12, 4, 0xff4d4d58); px.rect (ax + 4, 74, 8, 4, 0xff6c6c78); px.rect (ax + 4, 74, 8, 1, 0xff9a9aa8);
        px.rect (ax + 12, 75, 4, 2, 0xff6c6c78);
        const bool striking = keep > 0.04f;
        const double period = 0.95 - 0.5 * keep, cph = std::fmod (t, period) / period;
        const bool hit = striking && cph > 0.5;
        mouse (px, 186, 80, t * (striking ? 0.5 : 1.0), 8, true);
        if (striking)
        {
            if (hit) { px.rect (ax + 3, 69, 6, 5, 0xffb0b0c0); px.rect (ax + 9, 70, 8, 2, WOOD); px.rect (ax + 16, 71, 3, 2, WOOD); }
            else { px.rect (ax + 3, 59, 6, 5, 0xffb0b0c0); px.rect (ax + 9, 62, 3, 2, WOOD); px.rect (ax + 12, 65, 3, 2, WOOD); px.rect (ax + 15, 68, 4, 2, WOOD); }
            if (hit && cph < 0.8)
            {
                const uint32_t seedBase = (uint32_t) (long long) std::floor (t / period);
                const int nS = 4 + (int) std::lround (14.0f * sm);
                const float life = (float) ((cph - 0.5) / 0.3);
                for (int k = 0; k < nS; ++k)
                {
                    const float a = rnd (seedBase * 31u + (uint32_t) k) * 3.14159f * 1.0f + 3.14159f, d = (3.0f + rnd (seedBase * 17u + (uint32_t) k + 5u) * 14.0f) * (0.4f + life);
                    px.set ((int) std::lround ((float) ax + 7.0f + std::cos (a) * d * 1.2f), (int) std::lround (72.0f + std::sin (a) * d * 0.8f), k % 3 ? 0xffffd34a : 0xfffff0b0);
                }
            }
        }
        else   // he files and hums
        {
            const int fx = (int) std::lround (std::sin (t * 7.0) * 2.0);
            px.rect (ax + 3 + fx, 72, 9, 2, 0xffb0b0c0); px.rect (ax + 12 + fx, 72, 4, 2, WOOD);
            for (int k = 0; k < 2; ++k)
            {
                const float ph = (float) std::fmod (t * 0.6 + k * 0.5, 1.0);
                const int nx = 176 + k * 7 + (int) std::lround (std::sin (ph * 6.0f) * 2.0f), ny = 66 - (int) (ph * 14.0f);
                px.blendRect (nx, ny, 2, 2, C (0xfff0d59a), 1.0f - ph); px.blendRect (nx + 1, ny - 3, 1, 3, C (0xfff0d59a), 1.0f - ph);
            }
        }
        // glowing offcuts while he forges; sparks drift with Smear
        if (sm > 0.01f)
        {
            const int nS = (int) std::lround (30.0f * sm);
            for (int k = 0; k < nS; ++k)
            {
                const float ph = (float) std::fmod (t * (0.5 + 0.4 * rnd ((uint32_t) k + 77u)) + rnd ((uint32_t) k * 3u + 1u), 1.0);
                const int sx = 196 + (int) (rnd ((uint32_t) k + 9u) * 20.0f) + (int) std::lround (std::sin (ph * 8.0f + k) * 2.0f), sy = 56 - (int) (ph * 36.0f);
                px.blendRect (sx, sy, 1, 1, C (0xffffc34a), (1.0f - ph) * 0.9f);
            }
            // steam
            const int puffs = (int) std::lround (36.0f * sm);
            for (int k = 0; k < puffs; ++k)
            {
                const float ph = (float) std::fmod (t * (0.12 + 0.05 * rnd ((uint32_t) k + 5u)) + rnd ((uint32_t) k + 2u), 1.0);
                const int sx = 150 + (int) (rnd ((uint32_t) k + 11u) * 74.0f), sy = 86 - (int) (ph * 70.0f);
                px.blendRect (sx, sy, 3 + (int) (rnd ((uint32_t) k + 21u) * 4.0f), 3, C (0xffc9c0b0), (1.0f - ph) * 0.35f);
            }
        }
        // the helmets that fell
        for (int i = 0; i < 6; ++i)
            if (falls[i].on)
            {
                const auto& f = falls[i];
                const bool landed = f.y >= 78;
                shelfHelm (px, f.x, f.y);
                if (landed && f.dt < 1.4) textC (px, "CLANG", f.x + 4, 64, 0xffd9a54a);
            }
        // the fog
        if (sm > 0.0f) px.blendRect (0, 0, W, 108, C (0xff8c8274), 0.40f * sm * sm + 0.05f * sm);

        // the measuring rod on the floor: drag the slider
        {
            px.rect (rodStart(), kRodY, 140 + 12, 2, 0xff8a6a30); px.rect (rodStart(), kRodY, 152, 1, 0xffc9a050);
            for (int k = 0; k <= 5; ++k) px.rect (rodStart() + 10 + 26 * k, kRodY - 2, 1, 6, 0xff2a1c10);
            const bool lit = s.hoverRod || s.dragging;
            const int cx = rodX (s.stretch), cy = kRodY - (lit ? 1 : 0);
            px.rect (cx - 5, cy - 5, 11, 9, lit ? 0xfffff0b0 : GOLD); px.rect (cx - 5, cy - 5, 11, 1, 0xffffe6a0); px.rect (cx - 5, cy + 3, 11, 1, 0xff8a6a24);
            px.rect (cx - 3, cy - 1, 1, 1, 0xff3a2a14); px.rect (cx - 2, cy - 2, 1, 3, 0xff3a2a14);
            px.rect (cx + 3, cy - 1, 1, 1, 0xff3a2a14); px.rect (cx + 2, cy - 2, 1, 3, 0xff3a2a14);
        }

        // hints over the forge
        if (s.hoverForge) textC (px, s.playing ? "STOP" : "LISTEN", 205, 8, 0xfffff0b0);

        // thinking, listening
        if (s.waiting)
        {
            const int k = 1 + (int) (t * 3.0) % 3;
            for (int i = 0; i < k; ++i) px.rect (hx + 2 + i * 5, y0 - 14 + (i % 2), 3, 3, 0xfff3e7cc);
        }
        if (s.armed || s.recording)
        {
            const bool on = s.recording || std::fmod (t, 1.0) < 0.6;
            if (on) px.rect (172, 8, 8, 8, 0xffe0382a);
            px.text (s.recording ? "REC" : "ARM", 183, 9, 0xfff3e7cc);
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
            else if (s.waiting) msg = "THE SMITH IS AT WORK...";
            else if (s.playing) msg = "CLICK THE FORGE TO STOP";
            else if (s.hasSound && ! s.ready) msg = "DRAG THE BRASS SLIDER";
            else if (s.hasSound) msg = "CLICK THE FORGE TO LISTEN";
            textC (px, msg, W / 2, 112, 0xff3a2a1a, 0u);
        }
    }
}
