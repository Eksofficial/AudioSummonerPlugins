# Console audit (2026-12-08)

All 11 consoles on this branch: Anvil, Chantry, Nimbus, Prism, Reckoner, Vane (`console`) and Fray, Temper, Thud, Vault, Warden (`console2`).
Throng is not on this branch. I read every parameter table, preset list and editor layout. I drew the windows on Linux on every page in
LIGHT and DARK, with a second of sound playing. Prism and Temper were drawn on MAIN only, because their own copy of the console code
does not take the screenshot tool's page switch.
Nothing here was heard: these are notes on the workflow and design, not on the sound.

## 1. What already works

- The header is the same everywhere: preset arrows and name, MAIN / EXTRAS, ?, licence, BIN, skin, BYPASS. The big screen on top and the panels under it make a family that reads at a glance.
- Every GAME page ends with the same **EVERY SPEAKER** 7.1 meter and a trace over the last few seconds. Keep that as the rule.
- Each plugin has its own accent colour in LIGHT (lilac Chantry, blue Nimbus and Vault, green Vane, pink Fray, orange Anvil, Thud and Reckoner). This is the best way to tell the plugins apart.
- The game features are concrete and useful: Anvil's weapon map and Busy Mix, Fray's Health and Hit Reaction, Vault's A/B scene morph, Vane's occlusion and fly-by, Nimbus's Charge and Discharge, Thud's FIRE and the weight ladder.

## 2. Inconsistencies (fix these first)

### 2.1 The GAME value is different in every plugin
A game designer wants one value per plugin to tie to a Wwise / FMOD parameter. Today that value has a different name and direction in each plugin:

| Plugin | The "one value" | 0 means | Default |
|---|---|---|---|
| Anvil | Intensity | no effect | 0 |
| Temper | Intensity | first stream only | **100** |
| Fray | Health | **broken** (100 = clean) | 100 |
| Vault | Morph A to B | room A | 0 |
| Prism | Between | table A | 0 |
| Vane | Occlusion / Fly Position | open / start | 0 |
| Chantry | Menace (and Crowd) | calm | 0 |
| Nimbus | Stability / Charge Time | cloud | 0 |
| Thud | Distance / Swell | close | 0 |
| Reckoner, Warden | none | | |

**Proposal:** every GAME page gets one big **GAME** dial in the same place (top left of the page), 0 to 100, where 0 is always "calm / near / healthy / off" and 100 is "intense / far / broken". It drives the plugin's own macro: Fray's GAME is 100 − Health, Temper's Intensity default becomes 0. Then add a **SWEEP** key next to it that moves the value 0 → 100 → 0 over a few seconds, so you can hear the whole range without automating it. This one change makes the GAME pages feel like one product.

### 2.2 "Distance" means two different things
- Prism, Nimbus and Temper: Distance is a **pan radius** (0 spreads the sound over every speaker, 100 puts it at the ring of speakers). Default 100.
- Thud: Distance is **how far away the hit is** (duller, shorter, quieter). Default 0.
- Vault calls that same idea **Place**.
- Prism's own help contradicts itself: Distance is the radius, while B Distance is "how far away the echoes sound".

**Proposal:** rename the radius to **Spread to Speakers** (or Radius). Keep **Distance** only for "how far away it sounds": Thud, and Vault (rename Place to Distance). Fix the B Distance help text.

### 2.3 The third page is found and named differently
- The GAME key is a small badge inside the title screen, while MAIN and EXTRAS sit in the header. It is easy to miss: the user sees two pages, not three.
- Reckoner puts **BANDS** (a multiband compressor) in that badge.
- Warden has no third page, so its badge is empty.
- Vane has a hidden fourth page, EXPORT, which you reach from a key inside its MONITOR panel.

**Proposal:** put the third key in the header row as MAIN · EXTRAS · GAME. Give Reckoner a real GAME page (below) and move BANDS into EXTRAS or into a fourth key. Make EXPORT a header key wherever a plugin can export (Vane, Temper, and later others).

### 2.4 Window sizes
The windows come in four heights: 624 (Prism, Temper), 672 (Anvil, Fray, Thud, Vault, Warden), 700 (Vane) and 720 (Chantry, Nimbus, Reckoner).
- **Vane at 700 is too short:** the footer ("Made by Audio Summoner…") draws over the bottom row of dials on MAIN and on EXTRAS.
- **Proposal:** use two heights, 672 and 720. Vane goes to 720.

### 2.5 Prism and Temper are separate copies of the console
Because they have their own code (`pcon`, `tcon`), they drift from the others:
- Temper has **no BIN key**, although its processor turns BIN on.
- Neither has the CRT look in DARK.
- Neither takes the kit's page hooks.
- Every kit fix has to be made twice.

**Proposal:** move both onto `SkConsole.h`, the job the kit's comment already lists. Until then, add BIN to Temper.

### 2.6 The same control has different names
| Idea | Names today | One name |
|---|---|---|
| Process the LFE | Shape the LFE, Filter the LFE too, Drive the LFE too, Reverb the LFE too, Gate and de-ess the LFE, LFE Follows | **+LFE** key, in the same spot of a SURROUND panel |
| Rear level | Rear Level, Rear Amount, Rear | **Rear** |
| Tempo sync | Tempo Sync, SYNC, Orbit Sync, Tremolo Sync | **SYNC** key beside its rate dial |
| Note value | Note, Size Note, Sync Note, Tremolo Note, One Turn | **Note** |
| Wet / dry | Mix (most), **Blend** (Nimbus's dial, and the panel title in Prism, Temper and Vane) | **Mix** |
| First preset | Init, Init Cloud, Neutral, Vane, Clean Echo, Chorus, Transients | **Init** first in every plugin |
| Output range | −24 to +12 dB, except Thud at −12 to +12 dB | −24 to +12 dB |

### 2.7 The output safety is uneven
- Ceiling is missing on **Fray, Vault and Temper**, which are the three most likely to jump in level (distortion, Shimmer and Freeze, stream solo).
- Warden's Ceiling is a full limiter.
- **Proposal:** every console gets the same Ceiling dial, −1 dB by default, beside Output.

### 2.8 Listen, solo and Delta are scattered
- Delta Listen is on Anvil's EXTRAS and on Fray's MAIN. It is missing on Reckoner, Warden, Thud and Vault.
- Anvil's per-band Solo and Mute sit on EXTRAS, while the band dials are on MAIN.
- **Proposal:** DELTA goes on MAIN in every plugin that changes the dry sound. Anvil's Solo, Mute and saturator type move onto each band card on MAIN (the cards have room once the BODY strip shrinks).

### 2.9 FIRE does four different things
| Plugin | What FIRE does |
|---|---|
| Thud | a thump |
| Fray | a hit burst |
| Nimbus | a discharge |
| Prism | rings the Magic Trail |
| Vane | flies a fly-by |

That is fine as an idea ("play the game event now"), but the key is in a different place on each page. **Proposal:**
- Put FIRE beside the GAME dial everywhere.
- Add it where it is missing: Vault (fire a click into the room to hear it), Chantry (a crowd swell), Anvil (a test hit through the weapon map).

### 2.10 Freeze and Duck come in different sizes
| Plugin | Freeze | Duck |
|---|---|---|
| Prism | Freeze and an options popup | Duck, Attack, Release, Listens To, Sensitivity |
| Chantry | Freeze and an options popup | Duck and Release |
| Nimbus | Freeze and an options popup | Reverb Duck |
| Vault | a toggle only | Duck only |

**Proposal:** one shared Duck block (amount, release, listens to) and one shared Freeze popup in the kit, used by all four.

## 3. Problems in single plugins

### Anvil
- Weapon offers Custom, Pistol, Rifle, Shotgun, Sword and Explosion. Sword is not a gun, so call the menu **Hit Type** and add Punch, Footstep, Magic and Creature.
- The saturator type is chosen on EXTRAS but driven on MAIN. Move it onto the band card.
- Oversample and Delta are hidden on EXTRAS.

### Chantry
- Its Crowd engine (Whispers, Chant, Horde, Swarm) overlaps **Throng**, which is a whole plugin for crowds. **Remove Crowd from Chantry**, or keep only Menace (drift, grit and tremble on the existing lines) and send crowd users to Throng.
- The Loop panel on EXTRAS has two dials and a large empty text box.

### Nimbus
- It has the densest EXTRAS: Motion, two LFOs, Walk, Rhythm, Follow, Chord and the reverb's placement. That is too much for one page.
- Cut **Walk** (the LFOs already cover it) and consider moving **Chord** into the MAIN Pitch area.
- It has no Seed, so grain renders cannot be repeated. Add a Seed.

### Prism
- On MAIN, the Wobble dial overlaps its "…" key. This is the only layout fault the tool found.
- The "Lines" on/off keys and the line list are two ways to set the same thing. Keep one.

### Reckoner
- MAIN is the busiest window of the set: the bottom strip has 15 controls of three sizes.
- Carve is split across two pages: the panel title says "Mode, channel and depth are on the main page". Put all of Carve on EXTRAS and leave a small CARVE on/off key on MAIN.
- Its Gale controls (loud gets bright or thin, wind) are the most game-like thing in Reckoner but sit among the "dynamic nodes". **Make Gale its GAME page**: one GAME value goes from Calm to Gale, plus "Distance Dulls" as a preset curve.
- Move BANDS to EXTRAS or to a fourth key.

### Vane
- **HEADPHONES (PREVIEW)** does the same job as the kit's **BIN** key, which is also in the header. Remove Vane's own preview (keep "headphone file" on export).
- The window is too short (see 2.4).

### Fray
- In 1 Band mode, the Mid and High mode keys and their drive dials stay lit even though only Low counts. Grey them out, or show a single mode and DRIVE.
- EXTRAS holds four dials, one key and a big text box. Fold it into MAIN, or fill it: the per-band tremolo and the "Course" render your doc lists as not done.
- Health runs in the opposite direction from the others (see 2.1).

### Thud
- MAIN is good: a clear detect → shape → level flow.
- **Missing export:** the thump alone as a file (a sub layer you can drop into the game as its own asset) would be its best game feature.

### Vault
- EXTRAS is sparse: four dials, a Shimmer pitch key with no caption ("OCTAVE UP" floats alone), Room Seed, two keys and a large text box. Move Mod Rate, Low Cut and High Cut onto MAIN's TAIL panel and drop the page, or use the space for the tail render.
- Door Muffle (Vault) and Occlusion (Vane) are the same idea. Use one word, **Occlusion**.

### Warden
- It is a utility, so not having a GAME page is fine. But hide the empty badge, or give it a small one: **Priority** (a dialogue line ducks the other Warden instances that are linked, the way Reckoner's Carve does).
- EXTRAS is small (five dials and one key). It could live in a popup.

### Temper
- It has no BIN key and no Ceiling (see 2.5 and 2.7).
- Intensity's default of 100 breaks the "0 = off" rule.

## 4. The two skins

- **DARK makes every plugin orange (ember).** The per-plugin colours disappear, so in DARK all eleven look like one plugin. **Proposal:** keep each plugin's accent in DARK as well: a lilac ember for Chantry, a green one for Vane, and so on.
- In DARK the GAME badge keeps its LIGHT colour (Nimbus's stays blue), so it looks unfinished. Draw it with the dark key style.
- The skin key reads "LIGHT" while DARK is on, and it is drawn lit. It looks like a switch that is on, not the name of the other look. Use an icon (sun / moon) or a two-way switch.
- The "corrupted" panel titles in DARK (`slate::corrupt`) make the labels harder to read where they matter. Limit the corruption to the screens and the brand, and keep control labels clean.
- The kit has a third look, HARDWARE (`hwOffered`), that no plugin offers. Ship it on one plugin or delete the code.

## 5. Features worth adding for game work

1. **Variations render.** In every console: drop a file (or ARM INPUT, as Temper and Vane do), choose N and get N files with different seeds or small random offsets. Round-robin sets are the most common game audio job, and only Temper and Vane can export anything today.
2. **GAME ladder export.** Render the dropped sound at GAME 0, 25, 50, 75 and 100 as five files. This serves engines without RTPCs and covers light-to-heavy weapon tiers, health stages and distance tiers.
3. **Seed everywhere,** with a NEW SEED key: Nimbus, Chantry, Prism (Humanize) and Anvil have none.
4. **Tail renders** (Vault, Prism, Chantry, Nimbus). A seamless loop render for the ambience cases (Nimbus Bed, Vault Freeze) is impossible live, as noted for Nimbus.
5. **Preset categories:** split the menu into **Music / Post / Game** columns. Game presets (Pistol Shot, Boss Slam, Through the Door) are mixed in among chorus and mix-bus presets today.
6. **"Copy GAME value as an RTPC curve"** (text or JSON with the parameter range and the curve shape), so the sound designer can rebuild the curve in Wwise or FMOD.

## 6. Things to remove

- Chantry's Crowd: Throng does it (see §3).
- Vane's HEADPHONES (PREVIEW): BIN does it.
- Nimbus's Walk.
- The HARDWARE skin code, unless a plugin is going to use it.
- Fray's and Vault's EXTRAS as separate pages, unless they get new content.

## 7. Order I would do it in

1. Rename Distance and Place, Temper's Intensity default, Fray's Health direction, a Ceiling on Fray, Vault and Temper, and the Vane height. These are small and remove the confusion.
2. The GAME key in the header, a GAME dial and SWEEP on every GAME page, FIRE beside it.
3. Accent colours in DARK, and clean labels.
4. Move Prism and Temper onto the kit console.
5. The variations and GAME ladder render in the kit, then turn it on plugin by plugin.

These are kit changes, so each plugin they touch gets a version bump; under the opt-in rule, each plugin turns them on in its own commit.
