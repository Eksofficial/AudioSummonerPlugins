#pragma once

// Sir Longbody's scene: a great hall, a red runner, and a knightly dachshund who
// gets longer, segment by segment (and grows stubby legs to hold himself up).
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
    constexpr int kFloor = 95;          // the feet
    constexpr int kBodyTop = 71, kBodyH = 14;
    constexpr int kHeadX = 7;           // left edge of the head sprite
    constexpr int kHeadW = 22;
    constexpr int kSeg = 9;             // px per body segment

    struct State
    {
        float stretch = 2.0f, smear = 0.0f, wag = 0.0f;
        bool hasSound = false, playing = false, waiting = false, armed = false, recording = false, ready = false;
        float progress = 0.0f, recProgress = 0.0f, level = 0.0f;
        float seconds = 0.0f, outSeconds = 0.0f;
        bool dragging = false, hoverHead = false, hoverRump = false;
        double time = 0.0;
        const float* peaks = nullptr;   // 0..1, how loud the sound is along its length
        int nPeaks = 0;
    };

    // How long his body is (px) for a stretch of 0.25x .. 8x: one octave is 26 px.
    inline float bodyLen (float stretch) { return 10.0f + 26.0f * std::log2 (std::max (0.25f, stretch) / 0.25f); }
    inline float stretchForLen (float len) { return 0.25f * std::exp2 ((len - 10.0f) / 26.0f); }
    inline int bodyStart() { return kHeadX + kHeadW - 4; }
    inline int rumpX (float stretch) { return bodyStart() + (int) std::lround (bodyLen (stretch)); }

    // Where to click: the head listens, the back end stretches.
    struct Box { int x, y, w, h; bool has (float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; } };
    inline Box headBox() { return { kHeadX - 2, 56, kHeadW + 4, 34 }; }
    inline Box rumpBox (float stretch) { const int r = rumpX (stretch); return { r - 6, 56, 30, 44 }; }

    namespace detail
    {
        inline juce::Colour C (uint32_t c) { return juce::Colour (c); }

        inline const Sprite& head()
        {
            static const Sprite s = makeSprite ({
                "...........RR.........",
                "..........RRRR........",
                ".........mMMMMm.......",
                "........mMMMMMMm......",
                "........mmmmmmmmm.....",
                "...BBBBBBBBBBBBBBB....",
                "..BHHHHHHHHBBBBBBB....",
                ".NNBBBBBBBBKWBBEEEB...",
                ".NNBBBBBBBBBBBBEEEB...",
                "..BBBBBBBBBBBBBEEEEB..",
                "..BSSSSBBBBBBBBEEEEB..",
                "...SSTTSSSSSBBBBEEB...",
                "....SSTSSSSSSSBBBB....",
                ".....SSSSSSSSSSSB.....",
            }, { { 'R', 0xffc8382a }, { 'm', 0xff77818c }, { 'M', 0xffc3ccd6 }, { 'B', 0xff9b4a22 }, { 'H', 0xffc26a31 },
                 { 'S', 0xff6c3016 }, { 'E', 0xff4d2210 }, { 'N', 0xff1c1210 }, { 'K', 0xff1c1210 }, { 'W', 0xfff4ecd8 }, { 'T', 0xffd9677a } });
            return s;
        }
        inline const Sprite& headBlink()
        {
            static const Sprite s = makeSprite ({
                "...........RR.........",
                "..........RRRR........",
                ".........mMMMMm.......",
                "........mMMMMMMm......",
                "........mmmmmmmmm.....",
                "...BBBBBBBBBBBBBBB....",
                "..BHHHHHHHHBBBBBBB....",
                ".NNBBBBBBBBKKBBEEEB...",
                ".NNBBBBBBBBBBBBEEEB...",
                "..BBBBBBBBBBBBBEEEEB..",
                "..BSSSSBBBBBBBBEEEEB..",
                "...SSTTSSSSSBBBBEEB...",
                "....SSTSSSSSSSBBBB....",
                ".....SSSSSSSSSSSB.....",
            }, { { 'R', 0xffc8382a }, { 'm', 0xff77818c }, { 'M', 0xffc3ccd6 }, { 'B', 0xff9b4a22 }, { 'H', 0xffc26a31 },
                 { 'S', 0xff6c3016 }, { 'E', 0xff4d2210 }, { 'N', 0xff1c1210 }, { 'K', 0xff1c1210 }, { 'W', 0xfff4ecd8 }, { 'T', 0xffd9677a } });
            return s;
        }
        inline const Sprite& rump()
        {
            static const Sprite s = makeSprite ({
                "BBBBB....",
                "BHHBBBB..",
                "BBBBBBBB.",
                "BBBBBBBBB",
                "BBBBBBBBB",
                "BBBBBBBBB",
                "BBBBBBBB.",
                "SBBBBBBB.",
                "SSBBBBB..",
                "SSSSSS...",
            }, { { 'B', 0xff9b4a22 }, { 'H', 0xffc26a31 }, { 'S', 0xff6c3016 } });
            return s;
        }

        inline float clamp01 (float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

        inline void textC (Pix& px, const char* s, int cx, int y, uint32_t c, uint32_t shadow = 0xff000000u)
        {
            int n = 0; while (s[n] != 0) ++n;
            px.text (s, cx - (n * 6 - 1) / 2, y, c, shadow);
        }

        inline void hall (Pix& px, double t, float smear)
        {
            // wall
            px.rect (0, 0, W, 78, 0xff2b2433);
            for (int row = 0; row < 78; row += 8)
            {
                px.rect (0, row, W, 1, 0xff211b28);
                for (int x = ((row / 8) & 1) ? 6 : 16; x < W; x += 20) px.rect (x, row, 1, 8, 0xff211b28);
            }
            // two arched windows with a moon
            for (int k = 0; k < 2; ++k)
            {
                const int wx = k == 0 ? 36 : 164, wy = 8, ww = 24, wh = 44;
                px.rect (wx - 2, wy + 8, ww + 4, wh - 6, 0xff4a3f58);
                for (int y = 0; y < wh - 8; ++y) for (int x = 0; x < ww; ++x) px.set (wx + x, wy + 10 + y, y < 30 ? 0xff16213f : 0xff1b2a4d);
                for (int y = 0; y < 10; ++y)
                {
                    const int hw = (int) std::lround (std::sqrt (std::max (0.0, 144.0 - (y - 10) * (y - 10) * 1.44)));
                    const int x0 = wx + ww / 2 - std::min (hw, ww / 2 + 2);
                    px.rect (x0 - 2, wy + y, std::min (hw, ww / 2 + 2) * 2 + 4, 1, 0xff4a3f58);
                    px.rect (x0, wy + y + 1, std::min (hw, ww / 2 + 2) * 2, 1, 0xff16213f);
                }
                px.rect (wx + ww / 2, wy + 10, 1, wh - 8, 0xff4a3f58);
                px.rect (wx, wy + 28, ww, 1, 0xff4a3f58);
                if (k == 1) { px.rect (wx + 15, wy + 13, 4, 4, 0xfff0e8c8); px.rect (wx + 16, wy + 12, 2, 6, 0xfff0e8c8); px.rect (wx + 14, wy + 14, 6, 2, 0xfff0e8c8); }
                // stars
                for (int s = 0; s < 4; ++s) px.set (wx + 3 + s * 6 + (k * 3 + s) % 3, wy + 14 + (s * 5 + k * 2) % 14, 0xffc9cde8);
            }
            // banner with a bone
            px.rect (97, 4, 30, 2, 0xff8a6a2c);
            for (int y = 6; y < 40; ++y)
            {
                const int w = y < 32 ? 26 : 26 - (y - 32) * 3;
                if (w <= 0) break;
                px.rect (112 - w / 2, y, w, 1, y % 2 ? 0xff7a1f2a : 0xff86232f);
            }
            px.rect (106, 16, 12, 3, 0xffe8d8a8); px.rect (104, 14, 3, 3, 0xffe8d8a8); px.rect (104, 18, 3, 3, 0xffe8d8a8);
            px.rect (117, 14, 3, 3, 0xffe8d8a8); px.rect (117, 18, 3, 3, 0xffe8d8a8);
            px.rect (97, 6, 1, 30, 0xff1c1218); px.rect (126, 6, 1, 30, 0xff1c1218);
            // torches
            for (int k = 0; k < 2; ++k)
            {
                const int tx = k == 0 ? 8 : 214;
                px.rect (tx, 30, 3, 8, 0xff4a3220);
                const int f = (int) (t * 9.0 + k * 3) % 3;
                px.rect (tx - 1, 24 - f, 5, 6 + f, 0xffe07a1a);
                px.rect (tx, 22 - f, 3, 5, 0xfff5c050);
            }
            // the floor: planks and a long red runner
            px.rect (0, 78, W, H - 78, 0xff3a2a1c);
            for (int y = 78; y < H; y += 6) px.rect (0, y, W, 1, 0xff2c1f14);
            px.rect (0, 78, W, 2, 0xff1c140d);
            px.rect (0, 92, W, 16, 0xff7c1d27);
            px.rect (0, 92, W, 1, 0xffd9a441); px.rect (0, 107, W, 1, 0xffd9a441);
            px.rect (0, 94, W, 1, 0xff651620); px.rect (0, 105, W, 1, 0xff651620);
            for (int x = 3; x < W; x += 12) px.rect (x, 99, 5, 1, 0xffb23642);
            (void) smear;
        }
    }

    // The whole scene.
    inline void draw (Pix& px, const State& s)
    {
        using namespace detail;
        const double t = s.time;
        hall (px, t, s.smear);

        const float len = bodyLen (s.stretch);
        const int bx0 = bodyStart(), bx1 = bx0 + (int) std::lround (len);
        const bool talking = s.playing;
        const float bob = talking ? std::sin ((float) t * 14.0f) * 0.8f : 0.0f;
        const int top = kBodyTop + (int) std::lround (bob > 0.4f ? 1 : 0);

        // ghost: a washed-out copy trailing behind him when Smear is up
        if (s.smear > 0.01f)
        {
            for (int g = 1; g <= 4; ++g)
            {
                const float a = 0.22f * s.smear * (1.0f - g * 0.18f);
                const int dx = (int) std::lround (g * (3.0f + 6.0f * s.smear) + std::sin ((float) t * 1.7f + g) * 2.0f);
                const int dy = (int) std::lround (std::sin ((float) t * 2.1f + g * 1.3f) * (1.0f + 2.0f * s.smear)) - g;
                px.blendRect (kHeadX + dx, 60 + dy, kHeadW, 26, C (0xff9fd8ff), a * 0.7f);
                px.blendRect (bx0 + dx, top + dy, bx1 - bx0 + 10, kBodyH, C (0xff9fd8ff), a);
            }
            for (int m = 0; m < 14; ++m)   // motes rising
            {
                const float ph = std::fmod ((float) t * (0.15f + 0.03f * m) + m * 0.173f, 1.0f);
                const int mx = kHeadX + (int) ((bx1 + 20 - kHeadX) * std::fmod (m * 0.37f + 0.11f, 1.0f));
                if (m < 2 + (int) (12 * s.smear)) px.blend (mx, top - 2 - (int) (ph * 40), C (0xffcfeaff), (1.0f - ph) * 0.8f * s.smear);
            }
        }

        // floor shadow
        px.blendRect (kHeadX + 2, kFloor, bx1 - kHeadX + 16, 3, C (0xff000000), 0.35f);

        // legs: a pair at the front, then one every three segments; each pops up as its piece of body arrives
        {
            const int nPairs = 1 + (int) (len / (kSeg * 3));
            for (int j = 0; j < nPairs + 1; ++j)
            {
                const int lx = bx0 + 4 + j * kSeg * 3;
                const float grow = clamp01 (((float) bx1 - lx - 2.0f) / 10.0f);
                if (grow <= 0.0f) continue;
                const int lh = (int) std::lround (10.0f * grow);
                const float step = talking ? std::sin ((float) t * 14.0f + j * 1.6f) : 0.0f;
                for (int leg = 0; leg < 2; ++leg)
                {
                    const int x = lx + leg * 5 + (step > 0.5f && leg == 0 ? 1 : 0);
                    const uint32_t col = leg == 0 ? 0xff9b4a22 : 0xff6c3016;
                    const int y0 = top + kBodyH - 2, y1 = std::min (kFloor, y0 + lh);
                    px.rect (x, y0, 4, y1 - y0, col);
                    px.rect (x - 1, y1 - 2, 6, 2, 0xff1c1210);
                    if (lh > 6) px.rect (x + (leg == 0 ? 0 : 2), y0, 1, y1 - y0 - 2, leg == 0 ? 0xffc26a31 : 0xff7a3a1c);
                }
            }
        }

        // the body, a segment at a time
        for (int x = bx0; x < bx1; ++x)
        {
            const int c = x - bx0;
            const bool seam = (c % kSeg) == 0 && c > 0;
            const float edge = std::min (1.0f, std::min ((float) c, (float) (bx1 - 1 - x)) / 3.0f);
            const int yo = edge < 1.0f ? (int) std::lround ((1.0f - edge) * 2.0f) : 0;
            px.rect (x, top + yo, 1, 1, 0xff1c1210);
            px.rect (x, top + kBodyH - 1 - (yo ? 1 : 0), 1, 1, 0xff1c1210);
            for (int y = 1 + yo; y < kBodyH - 1; ++y)
            {
                uint32_t col = y < 3 ? 0xffc26a31 : (y < 10 ? 0xff9b4a22 : 0xff6c3016);
                if (seam) col = y < 3 ? 0xffa5551f : (y < 10 ? 0xff7e3a19 : 0xff55260f);
                px.set (x, top + y, col);
            }
        }
        // blanket along his back: it carries the sound (stretched with him)
        {
            const int a = bx0 + 2, b = bx1 - 2;
            for (int x = a; x < b; ++x)
            {
                px.rect (x, top + 3, 1, 7, 0xffe8d8a8);
                px.set (x, top + 3, 0xffd9a441); px.set (x, top + 9, 0xffd9a441);
                if ((x - a) % 4 == 0) { px.set (x, top + 10, 0xffc23a2c); px.set (x, top + 11, 0xffc23a2c); }   // fringe
                if (s.hasSound && s.peaks != nullptr && s.nPeaks > 0)
                {
                    const int i = std::min (s.nPeaks - 1, (int) ((double) (x - a) / std::max (1, b - a) * s.nPeaks));
                    const int hh = std::max (0, (int) std::lround (std::sqrt (s.peaks[i]) * 3.0f));
                    px.rect (x, top + 6 - hh, 1, hh * 2 + 1, 0xff3a2414);
                }
                else if (! s.hasSound && ((x - a) % 6) < 3) px.set (x, top + 6, 0xffb9a46e);
            }
            // the playhead: a glow travelling along his back
            if (s.playing)
            {
                const int gx = a + (int) std::lround (s.progress * (b - a));
                for (int k = -5; k <= 5; ++k) px.blendRect (gx + k, top + 1, 1, 12, C (0xfffff0b0), 0.5f * (1.0f - std::abs (k) / 6.0f));
                px.rect (gx, top + 2, 1, 10, 0xfffff4c8);
            }
            if (s.recording)
            {
                const int fx = a + (int) std::lround (s.recProgress * (b - a));
                px.blendRect (a, top + 3, fx - a, 7, C (0xffff5040), 0.45f);
            }
        }

        // rump and tail (the wag)
        {
            const int rx = bx1 - 2;
            px.sprite (rump(), rx, top - 1);
            const float wag = s.wag;
            const float sp = 3.0f + 14.0f * wag;
            float ang = -1.0f + std::sin ((float) t * sp) * (0.18f + 0.55f * wag) + (s.playing ? 0.15f : 0.0f);
            float tx = (float) rx + 9.0f, ty = (float) top + 3.0f;
            for (int k = 0; k < 7; ++k)
            {
                px.rect ((int) tx, (int) ty, 2, 2, k < 5 ? 0xff7e3a19 : 0xff1c1210);
                px.set ((int) tx, (int) ty, 0xff9b4a22);
                ang -= 0.03f + 0.05f * wag * std::sin ((float) t * sp - k * 0.5f);
                tx += std::cos (ang) * 2.2f; ty += std::sin (ang) * 2.2f;
            }
            // hind legs close to the rump
            const int hx = rx + 1;
            px.rect (hx, top + kBodyH - 3, 4, kFloor - (top + kBodyH - 3), 0xff6c3016);
            px.rect (hx - 1, kFloor - 2, 6, 2, 0xff1c1210);
            px.rect (hx + 5, top + kBodyH - 3, 4, kFloor - (top + kBodyH - 3), 0xff9b4a22);
            px.rect (hx + 4, kFloor - 2, 6, 2, 0xff1c1210);
        }

        // head (he blinks now and then; the tongue is out while he plays)
        {
            const bool blink = std::fmod (t, 4.3) > 4.15;
            const int hy = 58 + (talking && bob > 0.4f ? 1 : 0) + (s.hoverHead ? -1 : 0);
            px.sprite (blink ? headBlink() : head(), kHeadX, hy);
            if (s.hoverHead || s.waiting) px.rect (kHeadX - 3, hy + 1, 1, 1, 0xfff3e7cc);
        }

        // gold arrows over his back end: drag me
        {
            const bool lit = s.hoverRump || s.dragging;
            const int rx = bx1 + 6;
            const uint32_t c = lit ? 0xfffff0b0 : 0xff9c8650;
            px.text ("<>", rx - 5, 56 + (int) (std::sin ((float) t * 3.0f) * 1.5f), c);
        }

        // thinking, listening
        if (s.waiting)
        {
            const int n = 1 + (int) (t * 3.0) % 3;
            for (int i = 0; i < n; ++i) px.rect (kHeadX + 4 + i * 5, 46 + (i % 2), 3, 3, 0xfff3e7cc);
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
            else if (s.waiting) msg = "STRETCHING HIM OUT...";
            else if (s.playing) msg = "CLICK HIS HEAD TO STOP";
            else if (s.hasSound && ! s.ready) msg = "DRAG HIS BACK END";
            else if (s.hasSound) msg = "CLICK HIS HEAD TO LISTEN";
            textC (px, msg, W / 2, 112, 0xff3a2a1a, 0u);
        }
    }
}
