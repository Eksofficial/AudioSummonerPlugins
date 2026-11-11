# UI audit against `docs/design-system` (2026-11-11)

Read-only audit; nothing restyled. Source: every plugin's editor files and the shared headers (`SkUI.h`, `SkRite.h`, `SkCantrip.h`, `Grimoire.h`). Not compiled or viewed, so this is code, not pixels.

## The five UI families
| Family | Plugins | Matches the system? |
|---|---|---|
| **Kit editor** (`SkUI.h`, Grimoire/Classic) | Beastiary, Siegecraft, Castbound, Gauntlet, Leviathan, Lich, Loot, Portal, Descent, Legion, Harbinger, Liturgy (+ retired Haunt, Hearth, Incant, Inferno, Weathercaller) | **Mostly.** Grimoire fonts (IM Fell SC, Spectral) and `grimoire::col` are used; Classic = Warband's palette exactly. Gaps below. |
| **Rite** (`SkRite.h`) | Conflux, Vessel, Changeling, Congregation, Corruption, Farcall, Grindstone, Ono, Ouroboros, Penrose, Plate, Quarrel, Undercroft (+ Tongues, Distance) | **No.** Own palette, own fonts. |
| **Cantrip** (`SkCantrip.h`) | Behemoth, Bonecrawl, Bramble, Gnomicide, GoblinGate, Mimic, Sieve, SirLongbody, Sporedom, Wayfarer (+ Alembic, ItsComing, Polymorph) | **No, by design** (pixel scene, 5x7 font, 480x420). |
| **Own code, uses `grimoire::`** | Matterize, Warband, Upmix71, Hollow, Masonry, Loudmark, Pan71, DownmixCheck, QuickSolo71 | **Yes.** Matterize and Warband are the source of the system. |
| **Conjure** | Conjure | **Mostly.** Grimoire fonts and `grimoire::col`; own window (1040x700). |

## Where each family differs from the tokens
**Kit editor**
- Colour: Classic matches (bg #15120e, panel #1d1914, border #3a3124, text #e6dcc6, dim #9b8f78 are the `warband` column). Grimoire uses `grimoire::col` but each plugin overrides `grimoireAccent()` (17 plugins, 17 different accents, e.g. gold #e8b33c, teal #4fa99a, violet #9c6ce4). The system says one accent (`accent` ember) with `accent-2`/`accent-3` for groups. **Deliberate per-plugin identity vs the system's rule: your call.**
- Editor frames: 900x624 (war table and Book frames) vs the documented Warband 900x584 and Matterize 940x660. Edge inset 20 px vs the system's 16 px. Header controls 30 px high at y=18, which is Warband's own documented geometry.
- Radius: Book frame 3 px, war-table frame 10 px map corners and 4 px sliders; tokens say 2 px (Grimoire) / 6 px (Warband buttons). The Book ring knob (new) is a flat disc with an arc, not the 24-tick engraved `sigilKnob`.
- Literal colours in editors: Descent 95, Legion 86, Gauntlet 44 (ink/game art, expected); the rest 19-28 each (the Classic palette block repeated per plugin).
- Credit line "Made by Audio Summoner, with the help of AI | v..." is drawn (SkUI.h:2054).

**Rite (13 plugins plus Conflux/Vessel)**
- Palette `pal()`: bg #0b080c, panel #15101a, line #3a2f3e (violet-tinted) vs soot #120d0f / #1a1316 / #3a2a26. Each rite then sets its own accent (13 different).
- Fonts: **Cinzel Bold for everything** and a system monospace for values; the system reserves Cinzel for brand marks and uses IM Fell SC / Spectral for labels and values.
- Missing: Classic | Grimoire switch, credit line, Bypass/undo/redo header buttons (header has a preset chip 172x28, gear and help 28x28).
- Window 560x612 (Conflux 880x620).

**Cantrip**
- Pixel palette (panel #1b140d, gold #d9a441), 5x7 bitmap font, no Grimoire fonts, no switch, no credit line. Intentional identity; incompatible with the tokens.

**Conjure**
- Uses `grimoire::display/body/italic` and `col::ember/bone`. Its backdrop gradient (#2a1612 to #070303) and card colours (#281812) are literals, close to but not the tokens (`bg-glow` #2b1915, `bg` #120d0f). Radius now 2 px (cards). Accent shifts gold/violet with Magic (a deliberate extra).
- No Classic switch; credit line present.

## Suggested order (if you want convergence)
1. **Rite palette and fonts to tokens** (one shared change in `SkRite.h`: `pal()` defaults to token values; labels in IM Fell SC / Spectral; keep per-rite accent). Biggest visual gap, 15 plugins, one file. Needs your yes (it changes every rite's look).
2. **Add the credit line to Rite** (opt-in, one place).
3. **Kit editor**: decide per-plugin accents (keep, or fold into `accent` + `accent-2`), and swap Book ring knob for the engraved dial with the 24-tick ring if you want pure parity.
4. Leave Cantrips and Warband's art as they are.
