---
description: Use whenever proposing or redesigning a plugin UI. Publishes proposals into the Summoner Layout Gallery artifact instead of editing plugin code.
---
## Where proposals go
Artifact slug: 02d7318b-55f5-478d-bf24-e5aecb1eac2d (title "Summoner Layout Gallery").
Never edit plugin code until I approve a mockup.

## How to add a proposal
1. Call get_artifact for the current version id. NEVER read the whole page or republish the full HTML: it is ~1 MB of embedded images.
2. Use edit_version with a unique anchor (insert before `<footer>`):
   - Add a nav link `<a href="#id">` to the sticky `<nav>`.
   - Add a `<section id="id">` with an `<h2>` and a short `<p>`.
   - Inside, `<div class="mock">` containing one `<figure class="m">` per concept.
3. Build each concept as ONE inline <svg viewBox> (min 700x560), NOT with the .dot/.ring/.bar/.card classes. Use real illustration: gradients, glow filters (feGaussianBlur), textures (feTurbulence for grain/ink), layered shapes, and drawn objects (candle, jar, seal, bone, rune ring). Controls must be drawn AS the ritual object, never a plain circle with a label.
4. Give 5 concepts per plugin. No two may share a topology. Assign each one a different topology from this list:
   - radial/ring
   - single vertical column
   - horizontal scroll/strip
   - asymmetric: one huge hero object plus small satellites
   - full-bleed illustration with controls embedded inside the scene
   - table/altar top-down view
5. For each concept, state its topology, ritual object, signature control, and what the user's eye hits first.
6. Before publishing, check the concepts side by side. If any two look alike when blurred, redo the weaker one.
7. Every concept needs a unique palette logic, not just a hue swap (e.g. candlelight on black, bone on oxblood, ink on parchment).
8. Keep old sections. Add, don't replace.

## Design rules
Shared: serif small-caps, italic captions, corner brackets, dark ground.
Must differ: layout skeleton, signature control, one ritual object.
Banned: plain arc knobs, hue-swap-only variants, a generic row of cards.
