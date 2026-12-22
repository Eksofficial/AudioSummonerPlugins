---
description: Use when proposing a new visual direction for the Audio Summoner plugin suite. Produces polished design-system directions, not one-off plugin concepts.
---
## Goal
Propose 3 design-system directions for the WHOLE suite. Each must be portable to every plugin (Beastiary, Apothecary, Changeling, Lich, Masonry, Dwindling).

## Each direction contains
1. Name + one-line concept (e.g. "Candlelit Brass", "Ink & Bone", "Obsidian Glass").
2. Style spec: palette with hex values, materials (what surfaces look like), lighting model (where light comes from), type pairing, texture/grain rules.
3. Component kit, drawn ONCE as reusable SVG <symbol>s with consistent lighting: knob, slider, toggle, button, selector, panel/frame, header + preset bar, meter, value readout, tab, section title.
4. Layout families (at least 4 per direction): hero-top + card row, radial, rack/strip, two-column split, and any others needed. Each is a template with named slots, not a plugin.
5. Proof of portability: render each direction applied to Beastiary, Apothecary and Masonry using the SAME kit and the real parameter lists.

## Polish bar
- Make visuals look better.
- Pixel-aligned grid, one spacing scale, consistent corner radius and stroke weight.
- No stock circles/rectangles. Every control uses the kit with highlight, shadow and material.
- Min text size 11px at 1x; check label collisions.
- Show hover and active states for the kit.

## Delivery
Publish into the gallery artifact 02d7318b-55f5-478d-bf24-e5aecb1eac2d with edit_version (never rewrite the whole page). One section per direction: kit sheet first, then the 3 plugin renders.

## Process
Build the kit first, screenshot and critique it, then compose layouts. Compare the 3 directions side by side; if two feel alike, redo one with a different material and palette logic.
