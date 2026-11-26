#!/usr/bin/env python3
"""Checks on a Vessel editor screenshot (from `VesselHostTest --shot FILE scale sizeFactor dump.json`):
  - clipped text: the label and the value of a row run into each other (no blank gap between them), or one text fills the whole control
  - text size: the cap height of the label's first capital in screen pixels at the window's own size, as an em size (cap height / 0.66, Spectral
    and IM Fell), against --min-ink (11)
  - contrast: WCAG ratio of the label colour against its background (text >= 4.5)
usage: ui_check.py shot.png dump.json [--min-ink 11] [--min-contrast 4.5]. Exit 1 on a failure.
Rows, toggles, buttons, choice lists and the plugin's own captions are read; pictures (the card art, the tank) are not text."""
import argparse, json, sys
import numpy as np
from PIL import Image

def lum(c):
    c = np.asarray(c, float) / 255.0
    c = np.where(c <= 0.03928, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
    return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]

def ratio(a, b):
    la, lb = lum(a), lum(b)
    hi, lo = max(la, lb), min(la, lb)
    return (hi + 0.05) / (lo + 0.05)

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('png'); ap.add_argument('dump'); ap.add_argument('--min-ink', type=float, default=11.0); ap.add_argument('--min-contrast', type=float, default=4.5)
    a = ap.parse_args()
    im = np.array(Image.open(a.png).convert('RGB')).astype(int); d = json.load(open(a.dump))
    ww, wh = d['window']; s = im.shape[1] / ww; k = ww / 900.0   # design -> window pixels
    kinds = ('Row', 'ToggleRow', 'TextButton', 'ChoiceGrid', 'Caption', 'OutputReadout', 'Knob')
    bad = 0; rows = []
    for c in d['components']:
        cls = c['cls'].split('::')[-1]
        if not any(cls == t or cls.endswith(t) for t in kinds) or c['w'] < 20 or c['h'] < 8: continue
        x0, y0 = int(c['x'] * s), int(c['y'] * s); x1, y1 = int((c['x'] + c['w']) * s), int((c['y'] + c['h']) * s)
        band = int(min(c['h'], 16 * k) * s) if cls in ('Row', 'ToggleRow') else (y1 - y0)
        if cls == 'Knob': y0 = y1 - int(34 * k * s); band = y1 - y0   # the dial is the top of a Knob; its label and value are the bottom 34
        reg = im[y0:y0 + band, x0:x1]
        if reg.size == 0: continue
        flat = reg.reshape(-1, 3); vals, cnt = np.unique(flat, axis=0, return_counts=True); bg = vals[cnt.argmax()]
        diff = np.abs(reg - bg).max(axis=2); ink = diff > 48
        if not ink.any(): continue
        cols = ink.any(axis=0)
        # the first glyph: from the first ink column until a blank column; its height is the cap height of the label's first capital
        c0 = int(np.argmax(cols)); c1 = c0
        while c1 < len(cols) and cols[c1]: c1 += 1
        gy = np.where(ink[:, c0:c1].any(axis=1))[0]; cap = (gy.max() - gy.min() + 1) / s
        ink_h = cap / 0.66                                   # em estimate, screen px
        # clusters of ink separated by a blank run of at least 6 px (a gap between the label and the value, or between words of a long label)
        gap = max(6, int(6 * s)); runs = []; i = 0
        while i < len(cols):
            if cols[i]:
                j = i
                while j < len(cols) and (cols[j] or (j + gap < len(cols) and cols[j:j + gap].any())): j += 1
                runs.append((i, j)); i = j
            else: i += 1
        span = (runs[-1][1] - runs[0][0]) / max(1, len(cols))
        edge = cls in ('Row', 'ToggleRow') and len(runs) == 1 and span > 0.92
        fg = reg[np.unravel_index(diff.argmax(), diff.shape)]
        cr = ratio(fg, bg)
        rows.append((cls, c['x'], c['y'], c['w'], c['h'], ink_h, edge, cr, c['tip']))
    print('window %dx%d, screenshot scale %.2f, %d text controls read' % (ww, wh, s, len(rows)))
    for cls in sorted(set(r[0] for r in rows)):
        sel = [r for r in rows if r[0] == cls]
        print('  %-14s n=%-3d  smallest text %5.1f px (em)   lowest contrast %5.2f' % (cls, len(sel), min(r[5] for r in sel), min(r[7] for r in sel)))
    for r in rows:
        if r[6]: print('CLIPPED?  %s at (%d,%d) %dx%d  "%s"' % (r[0], r[1], r[2], r[3], r[4], r[8])); bad += 1
    small = [r for r in rows if r[5] < a.min_ink]
    for r in small: print('SMALL     %s at (%d,%d) %dx%d  text %.1f px < %.0f  "%s"' % (r[0], r[1], r[2], r[3], r[4], r[5], a.min_ink, r[8])); bad += 1
    low = [r for r in rows if r[7] < a.min_contrast]
    for r in low: print('CONTRAST  %s at (%d,%d) %dx%d  %.2f < %.1f  "%s"' % (r[0], r[1], r[2], r[3], r[4], r[7], a.min_contrast, r[8])); bad += 1
    print('RESULT: %s (%d issue%s)' % ('FAIL' if bad else 'pass', bad, '' if bad == 1 else 's'))
    return 1 if bad else 0
sys.exit(main())
