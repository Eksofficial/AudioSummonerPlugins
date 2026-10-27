# Versions

Every plugin has its own version, in `<Plugin>/VERSION` (one line, `MAJOR.MINOR.PATCH`).
CMake stamps it into the plugin (DAWs and Windows file properties show it), and
the build downloads are named `<Plugin>-v<version>-VST3-<OS>`. A missing or
malformed VERSION file stops the build.

## The rule
Any change to a plugin bumps its version in the same commit, and adds a line
to its section below. A change to shared code (`Common/`, the Summoner Kit)
bumps every plugin it changes the sound or behaviour of.

- **PATCH** (1.0.0 -> 1.0.1): fixes and small tweaks; sessions and presets sound the same.
- **MINOR** (1.0.0 -> 1.1.0): new features, new presets, changed sound or UI;
  old sessions still open.
- **MAJOR** (1.x -> 2.0.0): old sessions or presets no longer load the same
  (parameters removed, renamed or re-ranged).

Short form in conversation: v1.0 = 1.0.0.

## Current versions

| Plugin | Version | Plugin | Version |
|---|---|---|---|
| QuickSolo71 | 1.0.0 | Gauntlet | 1.0.0 |
| Upmix71 | 1.0.0 | Castbound | 1.0.0 |
| Matterize | 1.0.0 | Leviathan | 1.0.0 |
| Warband | 1.0.0 | Loot | 1.0.0 |
| Beastiary | 1.0.0 | Lich | 1.0.0 |
| Siegecraft | 1.0.0 | Reliquary | 1.0.0 |
| Haunt | 1.0.0 | Portal | 1.0.0 |
| Incant | 1.0.0 | Gnomicide | 1.0.0 |
| Hearth | 1.0.0 | Mimic | 1.0.0 |
| Weathercaller | 1.0.0 | Bonecrawl | 1.0.0 |
| | | ItsComing | 1.0.0 |

## Changelog
Newest first. Every plugin starts at:

- **1.0.0** (2026-10-27): first versioned build, Windows. Not yet auditioned in a DAW.
