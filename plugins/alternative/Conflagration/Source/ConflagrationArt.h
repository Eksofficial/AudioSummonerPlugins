#pragma once

// A small picture for every module (the sidebar and the drag ghost), drawn in the Rite palette.

#include "SkRite.h"
#include <string>

namespace cfl
{
    inline void drawModuleArt (juce::Graphics& g, const std::string& type, juce::Rectangle<float> r)
    {
        using sk::rite::kPi;
        const auto& P = sk::rite::screenPal();
        const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight(), cx = r.getCentreX(), cy = r.getCentreY();
        const juce::PathStrokeType thin (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), thick (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        auto line = [&] (const juce::Path& p, juce::Colour c, bool thk = false) { g.setColour (c); g.strokePath (p, thk ? thick : thin); };
        auto wave = [&] (float x0, float x1, float amp, float cycles, float phase, juce::Colour c, bool thk = false)
        {
            juce::Path p; const int n = 48;
            for (int i = 0; i <= n; ++i) { const float t = (float) i / (float) n, px = x0 + (x1 - x0) * t, py = cy - amp * std::sin (phase + cycles * sk::rite::kTwoPi * t); if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py); }
            line (p, c, thk);
        };
        g.setColour (P.bg.withAlpha (0.6f)); g.fillRoundedRectangle (r, 2.0f);
        g.setColour (P.line); g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
        sk::rite::glow (g, { cx, cy }, w * 0.6f, P.glow, 0.10f);

        if (type == "input")
        {
            wave (x + 6, cx + 8, h * 0.28f, 1.5f, 0.0f, P.accent, true);
            juce::Path a; a.startNewSubPath (cx + 10, cy); a.lineTo (x + w - 8, cy); a.lineTo (x + w - 13, cy - 4); a.startNewSubPath (x + w - 8, cy); a.lineTo (x + w - 13, cy + 4); line (a, P.accent2);
        }
        else if (type == "out")
        {
            juce::Path s; s.startNewSubPath (x + 10, cy - 5); s.lineTo (x + 18, cy - 5); s.lineTo (x + 27, cy - 13); s.lineTo (x + 27, cy + 13); s.lineTo (x + 18, cy + 5); s.lineTo (x + 10, cy + 5); s.closeSubPath ();
            g.setColour (P.accent.withAlpha (0.7f)); g.fillPath (s); line (s, P.accent2);
            for (int i = 1; i <= 3; ++i) { juce::Path a; a.addCentredArc (x + 27, cy, 5.0f * (float) i, 5.0f * (float) i, 0.0f, kPi * 0.35f, kPi * 0.65f, true); line (a, P.accent2.withAlpha (1.0f - 0.2f * (float) i)); }
        }
        else if (type == "return")
        {
            juce::Path a; a.addCentredArc (cx, cy, h * 0.3f, h * 0.3f, 0.0f, kPi * 0.3f, kPi * 1.85f, true); line (a, P.accent, true);
            const auto tip = sk::rite::onCircle ({ cx, cy }, h * 0.3f, kPi * 1.85f);
            juce::Path t; t.addTriangle (tip.x - 4, tip.y - 5, tip.x + 5, tip.y - 1, tip.x - 2, tip.y + 5); g.setColour (P.accent2); g.fillPath (t);
        }
        else if (type == "filter")
        {
            juce::Path p; p.startNewSubPath (x + 6, cy - 4); p.lineTo (cx + 2, cy - 4); p.quadraticTo (cx + 8, cy - 15, cx + 11, cy - 4); p.quadraticTo (cx + 14, cy + 10, x + w - 6, cy + 13);
            line (p, P.accent, true); g.setColour (P.accent.withAlpha (0.25f)); juce::Path f (p); f.lineTo (x + w - 6, y + h - 4); f.lineTo (x + 6, y + h - 4); f.closeSubPath (); g.fillPath (f);
        }
        else if (type == "drive")
        {
            juce::Path p; const int n = 40;
            for (int i = 0; i <= n; ++i) { const float t = (float) i / (float) n; float v = 1.8f * std::sin (sk::rite::kTwoPi * 1.5f * t); v = juce::jlimit (-1.0f, 1.0f, v); const float px = x + 6 + (w - 12) * t, py = cy - v * h * 0.32f; if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py); }
            line (p, P.accent, true); wave (x + 6, x + w - 6, h * 0.32f, 1.5f, 0.0f, P.dim.withAlpha (0.5f));
        }
        else if (type == "tide")
        {
            wave (x + 5, x + w - 5, h * 0.3f, 1.0f, 0.0f, P.accent, true); wave (x + 5, x + w - 5, h * 0.18f, 2.3f, 1.0f, P.accent2.withAlpha (0.5f));
        }
        else if (type == "hound")
        {
            juce::Path e; e.startNewSubPath (x + 6, cy + 8); e.quadraticTo (x + 14, cy - 14, x + 22, cy + 2); e.quadraticTo (cx + 4, cy + 12, x + w - 6, cy - 6); line (e, P.accent, true);
            for (int i = 0; i < 4; ++i) { juce::Path t; const float tx = x + 12 + 10.0f * (float) i; t.addTriangle (tx, y + h - 4, tx + 4, y + h - 4, tx + 2, y + h - 11); g.setColour (P.accent2); g.fillPath (t); }
        }
        else if (type == "bones")
        {
            const juce::Rectangle<float> d (cx - 15, cy - 15, 30, 30); g.setColour (P.accent2.withAlpha (0.12f)); g.fillRoundedRectangle (d, 5.0f); g.setColour (P.accent2); g.drawRoundedRectangle (d, 5.0f, 1.6f);
            for (auto o : { juce::Point<float> (-8, -8), { 8, -8 }, { 0, 0 }, { -8, 8 }, { 8, 8 } }) g.fillEllipse (cx + o.x - 2.4f, cy + o.y - 2.4f, 4.8f, 4.8f);
        }
        else if (type == "relics")
        {
            for (int i = 0; i < 6; ++i)
            {
                const float kx = x + w * (0.2f + 0.3f * (float) (i % 3)), ky = y + h * (0.32f + 0.38f * (float) (i / 3));
                g.setColour (P.line); g.drawEllipse (kx - 7, ky - 7, 14, 14, 1.4f);
                const float a = -kPi * 0.75f + kPi * 1.5f * (0.2f + 0.15f * (float) i);
                g.setColour (P.accent); g.drawLine (kx, ky, sk::rite::onCircle ({ kx, ky }, 6.0f, a).x, sk::rite::onCircle ({ kx, ky }, 6.0f, a).y, 1.8f);
            }
        }
        else if (type == "candle")
        {
            juce::Path f; f.startNewSubPath (cx, cy - 18); f.cubicTo (cx + 10, cy - 6, cx + 7, cy + 4, cx, cy + 5); f.cubicTo (cx - 7, cy + 4, cx - 10, cy - 6, cx, cy - 18); f.closeSubPath ();
            g.setColour (P.accent.withAlpha (0.8f)); g.fillPath (f); line (f, P.accent2);
            g.setColour (P.accent2); g.fillRect (cx - 5.0f, cy + 8.0f, 10.0f, 10.0f); g.setColour (P.line); g.drawLine (cx, cy + 5, cx, cy + 8, 1.5f);
        }
        else if (type == "morse")
        {
            const float lens[5] = { 4, 12, 4, 4, 12 }; float px = x + 6;
            for (int i = 0; i < 5; ++i) { g.setColour (i == 1 || i == 4 ? P.accent : P.accent2); g.fillRoundedRectangle (px, cy - 3, lens[i], 6, 3); px += lens[i] + 4; }
            g.setColour (P.dim); g.setFont (sk::rite::cinzel (8.0f)); g.drawText ("SOS", r.removeFromBottom (14.0f), juce::Justification::centred, false);
        }
        else if (type == "beads")
        {
            for (int i = 0; i < 8; ++i) { const auto p = sk::rite::onCircle ({ cx, cy }, h * 0.34f, kPi * 2.0f * (float) i / 8.0f); const bool on = (i % 3) == 0; g.setColour (on ? P.accent : P.line); g.fillEllipse (p.x - 3.5f, p.y - 3.5f, 7.0f, 7.0f); if (on) { g.setColour (P.accent2); g.drawEllipse (p.x - 3.5f, p.y - 3.5f, 7.0f, 7.0f, 1.0f); } }
        }
        else if (type == "vigil")
        {
            juce::Path e; e.startNewSubPath (x + 8, cy); e.quadraticTo (cx, cy - 22, x + w - 8, cy); e.quadraticTo (cx, cy + 22, x + 8, cy); e.closeSubPath (); line (e, P.accent2, true);
            g.setColour (P.accent); g.fillEllipse (cx - 6, cy - 6, 12, 12); g.setColour (P.bg); g.fillEllipse (cx - 2.5f, cy - 2.5f, 5, 5);
        }
        else if (type == "offering")
        {
            juce::Path b; b.addCentredArc (cx, cy - 2, 17.0f, 12.0f, 0.0f, kPi * 0.5f, kPi * 1.5f, true); b.closeSubPath (); line (b, P.accent2, true);
            for (int i = 0; i < 3; ++i) { const float ax = cx - 12.0f + 12.0f * (float) i; juce::Path a; a.startNewSubPath (ax, y + 5); a.lineTo (cx, cy - 8); line (a, P.accent.withAlpha (0.8f)); }
        }
        else if (type == "static")
        {
            sk::Rng rng; rng.seed (5);
            for (int i = 0; i < 46; ++i) { g.setColour ((i % 5 == 0 ? P.accent : P.accent2).withAlpha (0.35f + 0.5f * (float) rng.uni())); g.fillRect (x + 5.0f + (w - 10.0f) * (float) rng.uni(), y + 5.0f + (h - 10.0f) * (float) rng.uni(), 1.8f, 1.8f); }
        }
        else if (type == "stair")
        {
            juce::Path s; s.startNewSubPath (x + 6, y + h - 6); for (int i = 0; i < 4; ++i) { const float sx = x + 6 + 12.0f * (float) i, sy = y + h - 6 - 8.0f * (float) i; s.lineTo (sx, sy - 8); s.lineTo (sx + 12, sy - 8); }
            line (s, P.accent, true);
            juce::Path a; a.startNewSubPath (x + 10, y + h - 4); a.lineTo (x + w - 8, y + 6); line (a, P.accent2.withAlpha (0.6f));
        }
        else if (type == "echo")
        {
            for (int i = 0; i < 5; ++i) { const float bx = x + 8 + 11.0f * (float) i, bh = (h - 14) * std::pow (0.62f, (float) i); g.setColour (P.accent.withAlpha (1.0f - 0.17f * (float) i)); g.fillRoundedRectangle (bx, cy - bh * 0.5f, 5, bh, 2); }
        }
        else if (type == "reverb")
        {
            for (int i = 1; i <= 4; ++i) { g.setColour (P.accent.withAlpha (1.0f - 0.2f * (float) i)); g.drawEllipse (cx - 6.0f * (float) i - 4.0f, cy - 4.0f * (float) i - 2.0f, 12.0f * (float) i + 8.0f, 8.0f * (float) i + 4.0f, 1.5f); }
            g.setColour (P.accent2); g.fillEllipse (cx - 3, cy - 2, 6, 4);
        }
        else if (type == "pitch")
        {
            wave (x + 6, cx - 2, h * 0.2f, 2.5f, 0.0f, P.accent2.withAlpha (0.6f)); wave (cx + 2, x + w - 6, h * 0.2f, 1.2f, 0.0f, P.accent, true);
            juce::Path a; a.startNewSubPath (cx, y + h - 6); a.lineTo (cx, y + 8); a.lineTo (cx - 4, y + 13); a.startNewSubPath (cx, y + 8); a.lineTo (cx + 4, y + 13); line (a, P.accent2);
        }
        else if (type == "siren")
        {
            const float w3 = (w - 14) / 3.0f; float px = x + 7;
            { juce::Path s; for (int i = 0; i <= 20; ++i) { const float t = (float) i / 20.0f; const float py = cy - 9 * std::sin (sk::rite::kTwoPi * t); if (i == 0) s.startNewSubPath (px, py); else s.lineTo (px + w3 * t, py); } line (s, P.accent, true); }
            px += w3; { juce::Path s; s.startNewSubPath (px, cy + 9); s.lineTo (px + w3, cy - 9); s.lineTo (px + w3, cy + 9); line (s, P.accent2); }
            px += w3; { juce::Path s; s.startNewSubPath (px, cy + 9); s.lineTo (px, cy - 9); s.lineTo (px + w3 * 0.5f, cy - 9); s.lineTo (px + w3 * 0.5f, cy + 9); s.lineTo (px + w3, cy + 9); line (s, P.accent2); }
        }
        else if (type == "runes")
        {
            for (int c = 0; c < 4; ++c) for (int i = 0; i < 8; ++i)
            {
                const float px = x + 8 + (float) i * (w - 16) / 8.0f, py = y + 9 + (float) c * (h - 18) / 4.0f; const bool on = ((i * 3 + c * 5) % 7) < 3;
                g.setColour (on ? P.accent : P.line); g.fillRoundedRectangle (px, py, (w - 16) / 8.0f - 2, (h - 18) / 4.0f - 2, 1.5f);
            }
        }
        else if (type == "sigil")
        {
            juce::Path p; for (int i = 0; i <= 40; ++i) { const float t = (float) i / 40.0f, px = x + 8 + (w - 16) * t, py = cy - h * 0.28f * (std::sin (t * 9.0f) * 0.6f + std::sin (t * 3.1f + 1.0f) * 0.5f); if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py); }
            line (p, P.accent2, true); g.setColour (P.accent); g.fillEllipse (x + w * 0.62f - 3, cy - 3, 6, 6);
        }
        else if (type == "ember")
        {
            juce::Path a, b; a.startNewSubPath (x + 8, y + h - 9); a.lineTo (x + w * 0.3f, y + 9); a.quadraticTo (x + w * 0.5f, y + h - 12, x + w * 0.62f, y + h - 9); line (a, P.accent, true);
            b.startNewSubPath (x + w * 0.3f, y + h - 9); b.quadraticTo (x + w * 0.5f, y + 14, x + w - 8, y + h - 9); line (b, P.accent2);
        }
        else if (type == "bell")
        {
            for (int i = 0; i < 4; ++i) { g.setColour (P.accent); g.fillRect (x + 8 + (float) i * (w - 16) / 4.0f, y + h * 0.28f, 2.0f, h * 0.18f); }
            for (int i = 0; i < 8; ++i) { g.setColour (P.accent2.withAlpha (0.8f)); g.fillRect (x + 8 + (float) i * (w - 16) / 8.0f, y + h * 0.62f, 2.0f, h * 0.18f); }
        }
        else if (type == "shroud")
        {
            juce::Path a; a.startNewSubPath (x + 8, cy + 8); a.lineTo (cx - 6, cy + 8); a.lineTo (cx + 6, cy - 8); a.lineTo (x + w - 8, cy - 8); line (a, P.accent, true);
            wave (x + 8, cx, h * 0.12f, 3.0f, 0.0f, P.accent2); g.setColour (P.accent2); g.drawEllipse (cx - 5, cy - 5, 10, 10, 1.4f);
        }
        else if (type == "gathering")
        {
            for (int i = 0; i < 4; ++i)
            {
                const float px = x + 14 + (float) i * (w - 28) / 3.0f; g.setColour (P.line); g.fillRect (px - 1, y + 9, 2.0f, h - 18);
                g.setColour (P.accent); g.fillRoundedRectangle (px - 5, y + 12 + (float) ((i * 5) % 9) * (h - 34) / 9.0f, 10, 6, 1.5f);
            }
        }
        else if (type == "altar")
        {
            juce::Path a; a.startNewSubPath (x + 7, cy); a.quadraticTo (x + w * 0.25f, cy - h * 0.34f, x + w * 0.4f, cy); a.quadraticTo (x + w * 0.55f, cy + h * 0.3f, x + w * 0.7f, cy); a.quadraticTo (x + w * 0.85f, cy - h * 0.24f, x + w - 7, cy); line (a, P.accent, true);
            g.setColour (P.accent2.withAlpha (0.6f)); g.drawLine (x + 7, y + 9, x + w - 7, y + 9, 1.0f);
        }
        else if (type == "scythe")
        {
            juce::Path a; a.addCentredArc (cx + 6, cy + 4, h * 0.34f, h * 0.34f, 0.0f, kPi * 1.05f, kPi * 1.95f, true); line (a, P.accent2, true);
            g.setColour (P.accent); g.drawLine (cx - 6, cy - 6, x + 8, y + h - 8, 2.0f);
        }
        else if (type == "scorch")
        {
            juce::Path a, b; for (int i = 0; i <= 30; ++i) { const float t = (float) i / 30.0f, px = x + 8 + (w - 16) * t, v = std::sin (t * 6.2832f * 1.5f); const float py = cy - h * 0.3f * std::clamp (v * 2.2f, -1.0f, 1.0f); if (i == 0) a.startNewSubPath (px, py); else a.lineTo (px, py); }
            line (a, P.accent, true); b.startNewSubPath (cx - 4, y + h - 8); b.quadraticTo (cx - 12, cy + 6, cx, y + 8); b.quadraticTo (cx + 2, cy + 2, cx + 8, y + h - 8); line (b, P.accent2);
        }
        else if (type == "labyrinth")
        {
            for (int i = 0; i < 4; ++i) { const float r = h * (0.1f + 0.08f * (float) i); juce::Path a; a.addCentredArc (cx, cy, r * 1.4f, r, 0.0f, 0.3f * (float) i, 0.3f * (float) i + kPi * 1.6f, true); line (a, i & 1 ? P.accent : P.accent2); }
        }
        else if (type == "mimic")
        {
            for (int i = 0; i < 5; ++i) { g.setColour (P.accent.withAlpha (1.0f - 0.18f * (float) i)); g.fillRect (x + 8 + (float) i * (w - 16) / 5.0f, cy - h * (0.3f - 0.05f * (float) i), 3.0f, h * (0.6f - 0.1f * (float) i)); }
            g.setColour (P.accent2); g.drawLine (x + 8, y + h - 8, x + w - 8, y + h - 8, 1.0f);
        }
        else if (type == "canticle")
        {
            for (int i = 0; i < 4; ++i) { const float px = x + 10 + (float) i * (w - 24) / 3.5f, py = y + h - 12 - (float) i * h * 0.18f; g.setColour (P.accent.withAlpha (1.0f - 0.15f * (float) i)); g.fillEllipse (px, py - 4, 8, 8); }
            juce::Path a; a.startNewSubPath (x + 12, y + h - 12); a.lineTo (x + w - 12, y + h * 0.3f); line (a, P.accent2);
        }
        else if (type == "atten")
        {
            juce::Path a; a.startNewSubPath (x + 8, cy + 10); a.lineTo (x + w - 8, cy + 10); a.startNewSubPath (x + 8, cy - 4); a.lineTo (cx, cy - 4); a.lineTo (x + w - 8, cy + 4); line (a, P.accent2, true);
            g.setColour (P.accent); g.fillEllipse (cx - 3, cy - 7, 6, 6);
        }
        else if (type == "invert")
        {
            juce::Path a; a.startNewSubPath (x + 8, cy + 8); a.lineTo (cx, cy - 8); a.lineTo (x + w - 8, cy + 8); line (a, P.accent, true);
            juce::Path b; b.startNewSubPath (x + 8, cy - 8); b.lineTo (cx, cy + 8); b.lineTo (x + w - 8, cy - 8); line (b, P.accent2);
        }
        else if (type == "sunder")
        {
            juce::Path a; a.startNewSubPath (x + 8, cy); a.lineTo (cx - 4, cy);
            for (int i = 0; i < 3; ++i) { const float yy = y + h * (0.22f + 0.28f * (float) i); a.startNewSubPath (cx - 4, cy); a.lineTo (cx + 6, yy); a.lineTo (x + w - 8, yy); }
            line (a, P.accent2, true); g.setColour (P.accent); g.fillEllipse (cx - 7, cy - 3, 6, 6);
        }
        else if (type == "nave")
        {
            // a listener in the middle of seven speakers
            g.setColour (P.accent); g.fillEllipse (cx - 3, cy - 3, 6, 6);
            const float rx = w * 0.40f, ry = h * 0.36f;
            for (int k = 0; k < 7; ++k)
            {
                const float a = -kPi * 0.5f + (float) k * kPi * 2.0f / 7.0f + 0.45f;
                g.setColour (P.accent2); g.fillEllipse (cx + std::cos (a) * rx - 2.5f, cy + std::sin (a) * ry - 2.5f, 5.0f, 5.0f);
            }
            juce::Path a; a.addEllipse (cx - rx, cy - ry, rx * 2.0f, ry * 2.0f); line (a, P.line, false);
        }
        else if (type == "noise")
        {
            for (int i = 0; i < 40; ++i) { const float t = (float) i / 39.0f, a = std::sin ((float) i * 12.9898f) * 43758.5453f, n = (a - std::floor (a)) * 2.0f - 1.0f; g.setColour (i % 3 == 0 ? P.accent2 : P.accent); g.fillRect (x + 8.0f + (w - 16.0f) * t, cy - std::abs (n) * h * 0.34f * (0.25f + 0.75f * t), 1.5f, std::abs (n) * h * 0.68f * (0.25f + 0.75f * t) + 1.0f); }
        }
        else if (type == "tone")
        {
            juce::Path p; const int n = 80;
            for (int i = 0; i <= n; ++i) { const float t = (float) i / (float) n, px = x + 6 + (w - 12) * t, py = cy - h * 0.3f * std::sin (sk::rite::kTwoPi * (0.8f * t + 2.6f * t * t)); if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py); }
            line (p, P.accent, true);
        }
        else if (type == "gutter")
        {
            juce::Path a; a.startNewSubPath (x + 8, cy - h * 0.3f); a.cubicTo (cx, cy - h * 0.3f, cx + w * 0.2f, cy, x + w - 10, cy + h * 0.32f); line (a, P.accent, true);
            g.setColour (P.accent2); g.drawEllipse (x + 10, cy - 2, h * 0.34f, h * 0.34f, 1.6f);
        }
        else if (type == "seize")
        {
            for (int i = 0; i < 4; ++i) { const float px = x + 10 + (float) i * (w - 20) / 4.0f; juce::Path a; a.startNewSubPath (px, cy + h * 0.25f); a.lineTo (px + 3, cy - h * 0.3f); a.quadraticTo (px + 8, cy, px + (w - 20) / 4.0f - 3, cy + h * 0.2f); line (a, i == 0 ? P.accent2 : P.accent, i == 0); }
        }
        else if (type == "crypt")
        {
            juce::Path a; a.startNewSubPath (x + 12, y + h - 8); a.lineTo (x + 12, cy - 4); a.addCentredArc (cx, cy - 4, (w - 24) * 0.5f, h * 0.36f, 0.0f, -kPi * 0.5f, kPi * 0.5f, false); a.lineTo (x + w - 12, y + h - 8); line (a, P.accent2, true);
            sk::rite::glow (g, { cx, cy + 4 }, 12.0f, P.glow, 0.6f);
        }
        else
        {
            g.setColour (P.accent); g.fillEllipse (cx - 4, cy - 4, 8, 8);
        }
    }
}
