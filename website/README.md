# Website assets

For every plugin: a 1024 x 1024 **cover** (PNG), a **User Manual** (PDF, US Letter, 2 to 4 pages) and a **ReadMe** (README.md only, no PDF).

```
NODE_PATH=$(npm root -g) node website/build.mjs            # all plugins with a website/plugins/<Name>.json
NODE_PATH=$(npm root -g) node website/build.mjs Matterize  # one
```
Output goes to `website/out/<Name>/`. Only Playwright's Chromium is needed (no plugin builds). `template.css` is the page look (dark page, orange rules, IM Fell English SC + Spectral); `build.mjs` also draws the covers (a motif per plugin inside the shared ring-and-pentagram frame).

## Content file: `website/plugins/<Name>.json`
```
{
 "name": "Matterize",
 "tagline": "one italic sentence",
 "stats": [["4×","oversampled"],["3","bands"],["19","presets"],["Free","no key needed"]],   // exactly four [big, small] pairs
 "caption": "Matterize with the Heavy Punch preset",       // under the screenshot
 "cover": { "motif": "impact", "seed": 3 },                // motifs: wave army speakers solo impact hollow meter flame room pan fold beast siege
 "sections": [                                              // numbered I, II, ... in order
   { "title": "What it is", "paras": ["text with **bold** and *italic*"] },
   { "title": "Getting started", "steps": ["...", "..."] },
   { "title": "How the sound flows", "flow": ["Your hit","3 bands","Squash"], "paras": ["..."] },
   { "title": "The controls", "table": { "cols": ["Control","Range","What it does"], "rows": [["Matter","0–150 %","..."]] } },
   { "title": "Tips", "bullets": ["..."], "note": "small italic line" }
 ],
 "readme": { "intro": "...", "install": ["..."], "quickstart": ["..."], "notes": ["..."] }
}
```
A section may have any of `paras`, `steps`, `bullets`, `flow`, `table`, `note`, `figures` (drawn in that order; `figures` is a list of `{"src": "<Name>/part.png", "caption": "..."}`, with `src` under `screens/`). A screenshot `website/screens/<Name>.png` (the plugin window only) is used in the manual when it exists; otherwise the cover is shown.
