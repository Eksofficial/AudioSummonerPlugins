-- Audio Summoner Conjurer: the recipe book. Plain data, edit freely (then run tools/reaper/test_engine.lua).
--
-- A recipe is a chain of 3 to 7 plugins. Each slot lists the settings it picks, in the plugins' own units and names:
--   { "Name", 40 }              a fixed value            { "Name", 20, 60 }             anywhere between 20 and 60 (a different pick every seed)
--   { "Name", 20, 60, "wet" }   the pick leans with the prompt (macros: size bright wet dirt len amt weird)
--   { "Name", "Tape" }          a list choice            { "Name", {"Tape", "Tube"} }   one of these at random
-- opt = true  the slot is kept by chance (the chain never goes under 3 or over 7).  alt = { ... } other plugins that may stand in.
-- kind "make" starts with a source (a synth that plays notes: midi = ...), kind "fx" works on the sound already on the track.
-- tags: the words a prompt can hit (see SYN in engine.lua), with how strongly.
local function S(plug, set, more)
  local s = { plug = plug, set = set }
  for k, v in pairs(more or {}) do s[k] = v end
  return s
end
local function SRC(plug, set, midi, more) local s = S(plug, set, more); s.role = "source"; s.midi = midi; return s end

-- the finishing plugins several recipes share: Vessel to shape the tone and hold a ceiling, Warden's limiter to keep it safe
local function VESSEL(set, opt) return S("Vessel", set, { opt = opt }) end
local function LIMIT(ceil) return S("Warden", { { "Limiter", 1 }, { "Ceiling", ceil or -1.5 }, { "Gate Mode", 0 }, { "De-esser Mode", 0 } }, { opt = true }) end

local R = {}

----------------------------------------------------------------------------------------------------------------------------------
-- MAKE: a source plays, the chain turns it into a sound
R[#R + 1] = { id = "epic_ui_reward", kind = "make", name = "Epic UI reward",
  tags = { epic = 3, ui = 3, reward = 3, magic = 1, coin = 1, powerup = 1 },
  midi = { notes = { 60, 64, 67, 72, 76, 79, 84 }, count = { 3, 6 }, gap = { 0.07, 0.12 }, len = { 0.18, 0.5 }, vel = { 90, 120 }, tail = 4 },
  slots = {
    SRC("ReaSynth", { { "attack", 0, 0.05 }, { "release", 0.35, 0.8 }, { "saw", 0.3, 0.8 }, { "square", 0.0, 0.4 } }, nil),
    S("Loot", { { "Trigger", "Input Hits" }, { "Kind", { "Level Up", "Power-Up", "Gem", "Unlock" } }, { "Rarity", { "Epic", "Legendary", "Mythic" } }, { "Rarity Blend", 10, 70, "amt" },
                { "Flavour", { "Divine", "Pure", "Ancient" } }, { "Flavour Amount", 20, 70 }, { "Chime", 50, 100 }, { "Sparkle", 40, 100, "bright" }, { "Shine", 30, 80, "bright" },
                { "Dry Input", 10, 50 }, { "Width", 80, 140 } }),
    S("Chantry", { { "Density", 20, 55 }, { "Scale", { "Major", "Pentatonic", "Major 7" } }, { "Root", { "C", "D", "G" } }, { "Tune", 40, 90 }, { "Decay", 2, 7, "len" }, { "Size", 40, 80, "size" },
                   { "Mix", 25, 55, "wet" }, { "Spread", 40, 100 } }),
    S("Prism", { { "Delay Mode", "Shimmer" }, { "Topology", { "Ping Pong", "Cascade" } }, { "Lines", 2, 4 }, { "Feedback", 25, 55, "wet" }, { "High Pass", 300, 1200 }, { "Mix", 18, 40, "wet" } }, { opt = true }),
    S("Vault", { { "Algorithm", { "Hall", "Plate" } }, { "Size", 55, 95, "size" }, { "Decay", 2.5, 7, "len" }, { "Shimmer", 15, 55 }, { "Shimmer Pitch", "Octave Up" }, { "Mix", 18, 38, "wet" }, { "Low Cut", 150, 400 } }),
    VESSEL({ { "Shape Air", 2, 7, "bright" }, { "Shape Presence", 1, 4 }, { "Shape Low", -3, 1 }, { "Loudness", 20, 50 }, { "Ceiling", -1.5 }, { "Output", -2, 0 } }),
    S("Anvil", { { "High Attack", 10, 50 }, { "High Mid Attack", 10, 40 }, { "Mix", 70, 100 } }, { opt = true }),
  } }

R[#R + 1] = { id = "ui_click_clean", kind = "make", name = "Clean UI click",
  tags = { ui = 3, polish = 1, retro = 0.5, coin = 0.5 },
  midi = { notes = { 72, 76, 79, 84, 88 }, count = { 1, 2 }, gap = { 0.1, 0.18 }, len = { 0.04, 0.09 }, vel = { 80, 110 }, tail = 1.5 },
  slots = {
    SRC("ReaSynth", { { "attack", 0, 0.02 }, { "release", 0.05, 0.25 }, { "triangle", 0.5, 1 } }, nil),
    S("Loot", { { "Trigger", "Input Hits" }, { "Kind", { "Menu", "Coin", "Heal" } }, { "Rarity", { "Common", "Uncommon" } }, { "Chime", 20, 60 }, { "Sparkle", 0, 40 }, { "Thump", 0, 30 }, { "Dry Input", 20, 70 } }),
    S("Anvil", { { "High Attack", 20, 70 }, { "High Mid Attack", 10, 50 }, { "Low Attack", -30, 0 }, { "High Drive", 5, 25, "dirt" }, { "High Saturator", { "Tape", "Tube" } }, { "Mix", 80, 100 } }),
    S("Fray", { { "Bands", "1 Band" }, { "Low Mode", { "Tape", "Triode" } }, { "Low Drive", 5, 20, "dirt" }, { "Mix", 20, 50 } }, { opt = true }),
    S("Prism", { { "Delay Mode", "Fade" }, { "Topology", "Ping Pong" }, { "Lines", 2 }, { "Feedback", 10, 30 }, { "Low Pass", 4000, 9000, "bright" }, { "Mix", 8, 20, "wet" } }, { opt = true }),
    VESSEL({ { "Shape Presence", 1, 3 }, { "Shape Air", 0, 3 }, { "Ceiling", -2 }, { "Output", -1, 0 } }),
  } }

R[#R + 1] = { id = "scifi_ui_blip", kind = "make", name = "Sci-fi interface blips",
  tags = { scifi = 3, ui = 2, robot = 1, glitch = 1, retro = 0.5 },
  midi = { notes = { 79, 84, 88, 91, 96, 67, 72 }, count = { 3, 7 }, gap = { 0.05, 0.12 }, len = { 0.03, 0.1 }, vel = { 70, 115 }, tail = 3 },
  slots = {
    SRC("ReaSynth", { { "attack", 0, 0.01 }, { "release", 0.1, 0.4 }, { "square", 0.3, 0.9 }, { "triangle", 0, 0.5 } }, nil),
    S("Prism", { { "Delay Mode", { "Doppler", "Fade" } }, { "Topology", { "Ping Pong", "Adrift", "Cascade" } }, { "Lines", 3, 4 }, { "Time", 60, 260 }, { "Feedback", 35, 70 }, { "Pitch", -12, 12, "weird" },
                 { "Bit Depth", 6, 12, "dirt" }, { "Mix", 25, 50, "wet" } }),
    S("Fray", { { "Bands", "3 Bands" }, { "High Mode", { "Sine Fold", "Triangle Fold", "Hard Clip", "Octave Fuz" } }, { "High Drive", 20, 60, "dirt" }, { "Mid Mode", { "Soft Diode", "Transformer" } }, { "Mid Drive", 10, 35 }, { "Mix", 35, 80 } }),
    S("Chantry", { { "Density", 30, 80, "weird" }, { "Scale", { "Fifths", "Octaves", "Whole Tone" } }, { "Tune", 50, 100 }, { "Mod Depth", 20, 70 }, { "Mix", 25, 50 } }),
    S("Nimbus", { { "Mode", { "Granular", "Spectral" } }, { "Size", 10, 40 }, { "Density", 40, 90 }, { "Texture", 30, 80 }, { "Pitch", -7, 12 }, { "Blend", 25, 55 } }, { opt = true }),
    S("Vault", { { "Algorithm", "Chamber" }, { "Size", 25, 55 }, { "Decay", 0.8, 2.5, "len" }, { "Mix", 12, 28, "wet" } }),
    VESSEL({ { "Shape Air", 2, 6, "bright" }, { "Shape Presence", 1, 4 }, { "Heat", 5, 30, "dirt" }, { "Ceiling", -1.5 } }, true),
  } }

R[#R + 1] = { id = "power_up_rise", kind = "make", name = "Power-up rise",
  tags = { powerup = 3, magic = 1.5, scifi = 1, epic = 1.5, reward = 1.5, retro = 1 },
  midi = { notes = { 48, 52, 55, 60, 64, 67, 72, 76 }, count = { 5, 8 }, gap = { 0.05, 0.09 }, len = { 0.08, 0.25 }, vel = { 80, 118 }, tail = 4, rising = true },
  slots = {
    SRC("ReaSynth", { { "attack", 0, 0.03 }, { "release", 0.3, 0.7 }, { "saw", 0.4, 1 }, { "square", 0, 0.5 } }, nil),
    S("Aether", { { "Pitch", 5, 12 }, { "Formant", -2, 4 }, { "Mix", 25, 60 }, { "Mode", "Spectral" }, { "Quality", "Balanced" } }),
    S("Prism", { { "Delay Mode", "Shimmer" }, { "Topology", { "Cascade", "Ping Pong" } }, { "Lines", 3, 4 }, { "Feedback", 40, 70 }, { "Pitch", 7, 12 }, { "Mix", 25, 50, "wet" } }),
    S("Nimbus", { { "Mode", "Granular" }, { "Pitch", 5, 12 }, { "Density", 50, 90 }, { "Size", 20, 50 }, { "Reverb", 25, 55, "wet" }, { "Blend", 30, 60 } }, { opt = true }),
    S("Vault", { { "Algorithm", { "Hall", "Plate" } }, { "Decay", 2, 6, "len" }, { "Shimmer", 25, 70 }, { "Shimmer Pitch", { "Octave Up", "Fifth Up" } }, { "Mix", 20, 45, "wet" } }),
    VESSEL({ { "Shape Air", 3, 8, "bright" }, { "Shape Presence", 1, 3 }, { "Loudness", 25, 55 }, { "Ceiling", -1.5 } }),
  } }

R[#R + 1] = { id = "cinematic_impact", kind = "make", name = "Cinematic impact",
  tags = { impact = 3, epic = 3, explosion = 1.5, horror = 1, bass = 1, gun = 0.5 },
  midi = { notes = { 36, 37, 38, 39, 40, 41, 43, 45 }, count = { 1, 2 }, gap = { 0.4, 1.0 }, len = { 0.2, 0.4 }, vel = { 100, 127 }, tail = 5 },
  slots = {
    SRC("Forged", { { "Drive", 10, 40, "dirt" }, { "Smash", 25, 75, "amt" }, { "Punch", 35, 80, "amt" }, { "Hall", 15, 50, "wet" }, { "Hall Size", 45, 90, "size" }, { "Width", 55, 100 }, { "Velocity", 60, 100 } }, nil),
    S("Thud", { { "Mode", "Impact" }, { "Shape", { "Sine", "Triangle", "Soft Square" } }, { "Pitch", 32, 52, "size" }, { "Drop", -12, -3 }, { "Length", 250, 700, "len" }, { "Weight", 40, 85, "size" }, { "Level", -6, -1 }, { "Mix", 70, 100 } }),
    S("Cataclysm", { { "Amount", 55, 120, "amt" }, { "Sub", 35, 80, "size" }, { "Harmonics", 20, 60 }, { "Punch", 30, 80 }, { "Tight", 40, 85 }, { "Sub Shape", { "Classic", "Sine", "Triangle" } } }),
    S("Fray", { { "Bands", "3 Bands" }, { "Low Mode", { "Tube", "Transformer" } }, { "Low Drive", 10, 40 }, { "Mid Mode", { "Soft Clip", "Tape" } }, { "Mid Drive", 15, 50, "dirt" }, { "Mix", 25, 65 } }, { opt = true }),
    S("Vault", { { "Algorithm", "Hall" }, { "Size", 65, 100, "size" }, { "Decay", 3, 9, "len" }, { "Pre-delay", 15, 60 }, { "Bass Decay", 30, 70 }, { "Mix", 15, 40, "wet" } }),
    VESSEL({ { "Loudness", 35, 75, "amt" }, { "Shape Low", 1, 5 }, { "Shape Air", -1, 3 }, { "Splash", 10, 40 }, { "Ceiling", -1 }, { "Output", -3, -1 } }),
    LIMIT(-1),
  } }

R[#R + 1] = { id = "explosion_big", kind = "make", name = "Big explosion",
  tags = { explosion = 3, impact = 2, epic = 1.5, bass = 1, gun = 1 },
  midi = { notes = { 36, 38, 40, 42, 45 }, count = { 1, 1 }, gap = { 1, 1 }, len = { 0.3, 0.6 }, vel = { 110, 127 }, tail = 7 },
  slots = {
    SRC("Forged", { { "Drive", 20, 55, "dirt" }, { "Smash", 50, 100, "amt" }, { "Punch", 50, 100 }, { "Hall", 20, 60 }, { "Hall Size", 60, 100, "size" }, { "Texture", 10, 40 } }, nil),
    S("Thud", { { "Mode", "Whoosh + Impact" }, { "Shape", { "Triangle", "Soft Square" } }, { "Pitch", 30, 45 }, { "Drop", -18, -6 }, { "Length", 400, 900, "len" }, { "Swell", 20, 60 }, { "Mix", 60, 100 } }),
    S("Fray", { { "Bands", "3 Bands" }, { "Low Mode", { "Hard Clip", "Soft Clip", "Tube" } }, { "Low Drive", 20, 55 }, { "Mid Mode", { "Fuzz", "Hard Diode" } }, { "Mid Drive", 20, 60, "dirt" }, { "High Mode", "Tape" }, { "High Drive", 10, 30 }, { "Mix", 30, 70 } }),
    S("Cataclysm", { { "Amount", 70, 130 }, { "Sub", 45, 90 }, { "Drop", 20, 70 }, { "Drop Pitch", 32, 50 }, { "Drop Time", 0.4, 1.2, "len" }, { "Saturation", 15, 45 } }),
    S("Vault", { { "Algorithm", { "Hall", "Chamber" } }, { "Size", 70, 100 }, { "Decay", 3, 8, "len" }, { "Early", 20, 60 }, { "Mix", 20, 45, "wet" } }),
    VESSEL({ { "Loudness", 40, 80 }, { "Squash", 25, 60 }, { "Splash", 15, 45 }, { "Ceiling", -1 }, { "Output", -4, -1 } }),
    LIMIT(-1),
  } }

R[#R + 1] = { id = "horror_stinger", kind = "make", name = "Horror stinger",
  tags = { horror = 3, dark = 2, impact = 1.5, drone = 1, creature = 1, slowmo = 1 },
  midi = { notes = { 36, 39, 41, 43, 46, 48 }, count = { 1, 1 }, gap = { 1, 1 }, len = { 1.2, 2.5 }, vel = { 90, 120 }, tail = 8 },
  slots = {
    SRC("Forged", { { "Drive", 5, 30 }, { "Smash", 10, 50 }, { "Hall", 40, 80, "wet" }, { "Hall Size", 70, 100 }, { "Texture", 30, 70 }, { "Texture Feedback", 30, 65 }, { "Texture Motion", 30, 80, "weird" }, { "Velocity", 70, 100 } }, nil),
    S("Aether", { { "Pitch", -12, -3, "size" }, { "Formant", -6, 0 }, { "Weight", 30, 80 }, { "Mix", 35, 80 }, { "Mode", "Spectral" } }),
    S("Nimbus", { { "Mode", { "Stretch", "Spectral", "Granular" } }, { "Size", 50, 95, "len" }, { "Density", 30, 70 }, { "Pitch", -12, -2 }, { "Texture", 40, 90, "weird" }, { "Reverb", 30, 70, "wet" }, { "Freeze", 0 }, { "Blend", 40, 80 } }),
    S("Slumber", { { "Drone", 25, 70 }, { "Pitch", -12, -2 }, { "Fog", 30, 80, "wet" }, { "Tone", 15, 45, "bright" }, { "Mix", 25, 60 } }, { opt = true }),
    S("Vault", { { "Algorithm", { "Hall", "Chamber" } }, { "Size", 75, 100 }, { "Decay", 5, 14, "len" }, { "Damping", 55, 90, "bright" }, { "Mix", 30, 60, "wet" } }),
    VESSEL({ { "Shape Air", -8, -2 }, { "Shape Low", 1, 5 }, { "Loudness", 15, 45 }, { "Ceiling", -1.5 }, { "Output", -2, 0 } }),
  } }

R[#R + 1] = { id = "creature_growl", kind = "make", name = "Creature growl",
  tags = { creature = 3, horror = 1.5, dark = 1, swarm = 0.5, alien = 1, bass = 0.5 },
  midi = { notes = { 36, 38, 40, 42, 44, 46, 48, 50 }, count = { 1, 3 }, gap = { 0.5, 1.2 }, len = { 0.4, 1.2 }, vel = { 80, 120 }, tail = 5 },
  slots = {
    SRC("Carrion", { { "Drive", 15, 50, "dirt" }, { "Tone", 25, 65, "bright" }, { "Heft", 35, 85, "size" }, { "Smash", 20, 60, "amt" }, { "Punch", 30, 70 }, { "Hall", 15, 45, "wet" }, { "Hall Size", 40, 85 }, { "Width", 40, 90 } }, nil),
    S("Aether", { { "Pitch", -9, 3, "size" }, { "Formant", -5, 5, "weird" }, { "Mode", { "Voice", "Spectral" } }, { "Body", 20, 70 }, { "Mix", 35, 85 } }),
    S("Fray", { { "Bands", "3 Bands" }, { "Low Mode", { "Tube", "Tape" } }, { "Mid Mode", { "Fuzz", "Hard Diode", "Triode" } }, { "Mid Drive", 25, 65, "dirt" }, { "High Mode", { "Soft Clip", "Tape" } }, { "High Drive", 10, 40 }, { "Damage", 5, 35 }, { "Mix", 35, 80 } }),
    S("Chantry", { { "Density", 10, 40 }, { "Scale", { "Minor", "Diminished", "Fifths" } }, { "Tune", 30, 70 }, { "Mod Depth", 10, 50 }, { "Mix", 12, 35 } }, { opt = true }),
    S("Vault", { { "Algorithm", { "Chamber", "Hall" } }, { "Size", 40, 85 }, { "Decay", 1.5, 5, "len" }, { "Mix", 12, 35, "wet" } }),
    VESSEL({ { "Shape Presence", 1, 5 }, { "Shape Low", 0, 4 }, { "Splash", 10, 35 }, { "Loudness", 15, 45 }, { "Ceiling", -1.5 } }),
  } }

R[#R + 1] = { id = "swarm_crawl", kind = "make", name = "Swarm",
  tags = { swarm = 3, creature = 1.5, horror = 1.5, drone = 1, dark = 0.5 },
  midi = { notes = { 36 }, count = { 1, 1 }, gap = { 1, 1 }, len = { 8, 12 }, vel = { 100, 100 }, tail = 4 },
  slots = {
    SRC("Pestilence", { { "Kind A", { "Flies", "Beetles", "Locusts", "Spiders", "Maggots" } }, { "Kind B", { "Moths", "Rats", "Bats" } }, { "Blend", 20, 60 }, { "Count", 80, 320, "size" }, { "Agitation", 25, 85, "amt" },
                        { "Behaviour", { "Circle", "Mill", "Approach", "Scatter" } }, { "Speed", 25, 70 }, { "Room", 20, 60, "wet" }, { "Run", "Always" }, { "Seed", 1, 9999 } }, nil),
    S("Nimbus", { { "Mode", "Granular" }, { "Size", 10, 40 }, { "Density", 40, 85 }, { "Scatter", 40, 90, "weird" }, { "Pitch", -5, 5 }, { "Blend", 25, 55 } }),
    S("Chantry", { { "Density", 20, 60 }, { "Scale", { "Whole Tone", "Diminished", "Minor" } }, { "Tune", 20, 70 }, { "Mod Depth", 30, 80 }, { "Mix", 20, 45 } }, { opt = true }),
    S("Vane", { { "Filter", { "OTA", "Ladder" } }, { "Mode", { "LP", "BP" } }, { "Cutoff", 1200, 7000, "bright" }, { "Reso", 10, 45 }, { "Orbit", 0.5, 2.5 }, { "Mix", 60, 100 } }, { opt = true }),
    S("Vault", { { "Algorithm", "Chamber" }, { "Size", 40, 80 }, { "Decay", 2, 6, "len" }, { "Mix", 15, 35, "wet" } }),
    VESSEL({ { "Shape Air", -4, 2 }, { "Shape Low", -2, 2 }, { "Ceiling", -2 } }),
  } }

R[#R + 1] = { id = "medieval_tavern", kind = "make", name = "Medieval tavern",
  tags = { medieval = 3, ethereal = 0.5, voice = 0.5, choir = 1, drone = 1 },
  midi = { notes = { 50, 53, 55, 57, 60, 62, 65, 67 }, count = { 5, 10 }, gap = { 0.18, 0.4 }, len = { 0.2, 0.6 }, vel = { 70, 105 }, tail = 4 },
  slots = {
    SRC("Gurdy", { { "Instrument", { "Lute", "Hurdy-gurdy", "Shawm", "Recorder", "Bagpipe" } }, { "Mode", { "Dorian", "Aeolian", "Mixolydian" } }, { "Key", { "D", "A", "E" } }, { "Drone", 0, 1 } }, nil),
    S("Chantry", { { "Density", 15, 45 }, { "Scale", { "Pentatonic", "Minor", "Fifths" } }, { "Decay", 1, 3.5, "len" }, { "Mix", 12, 35, "wet" }, { "Mod Depth", 10, 45 } }, { opt = true }),
    S("Fray", { { "Bands", "1 Band" }, { "Low Mode", { "Tape", "Tube" } }, { "Low Drive", 10, 35, "dirt" }, { "Tone", -30, 10, "bright" }, { "Mix", 30, 60 } }),
    S("Prism", { { "Delay Mode", "Fade" }, { "Topology", { "Single", "Ping Pong" } }, { "Time", 200, 480 }, { "Feedback", 20, 45, "wet" }, { "Low Pass", 3000, 6500, "bright" }, { "Wobble", 10, 35 }, { "Mix", 12, 28, "wet" } }),
    S("Vault", { { "Algorithm", { "Chamber", "Hall" } }, { "Size", 35, 75, "size" }, { "Decay", 1.2, 3.5, "len" }, { "Mix", 15, 32, "wet" }, { "Damping", 40, 80 } }),
    VESSEL({ { "Shape Low", 0, 3 }, { "Shape Air", -3, 1 }, { "Heat", 5, 25 }, { "Heat Style", "Ember" }, { "Ceiling", -2 } }),
  } }

R[#R + 1] = { id = "magic_spell", kind = "make", name = "Magic spell",
  tags = { magic = 3, ethereal = 2, epic = 1, reward = 1, powerup = 1, ui = 0.5 },
  midi = { notes = { 72, 76, 79, 83, 86, 91, 95 }, count = { 2, 5 }, gap = { 0.08, 0.2 }, len = { 0.2, 0.7 }, vel = { 70, 110 }, tail = 6 },
  slots = {
    SRC("ReaSynth", { { "attack", 0, 0.1 }, { "release", 0.4, 0.9 }, { "triangle", 0.4, 1 }, { "saw", 0, 0.4 } }, nil),
    S("Nimbus", { { "Mode", { "Spectral", "Granular" } }, { "Size", 30, 80 }, { "Density", 40, 90 }, { "Pitch", 0, 12, "bright" }, { "Texture", 30, 80, "weird" }, { "Reverb", 25, 60, "wet" }, { "Shimmer Mod", 20, 70 }, { "Blend", 40, 80 } }),
    S("Prism", { { "Delay Mode", "Shimmer" }, { "Topology", { "Cascade", "Adrift" } }, { "Lines", 3, 4 }, { "Feedback", 35, 65 }, { "Pitch", 7, 12 }, { "Smear", 20, 60 }, { "Mix", 25, 50, "wet" } }),
    S("Chantry", { { "Density", 30, 75 }, { "Scale", { "Major 7", "Pentatonic", "Whole Tone" } }, { "Tune", 50, 100 }, { "Decay", 3, 8, "len" }, { "Mix", 25, 50 } }),
    S("Vault", { { "Algorithm", "Hall" }, { "Size", 60, 100, "size" }, { "Decay", 4, 10, "len" }, { "Shimmer", 30, 80 }, { "Bloom", 20, 60 }, { "Mix", 25, 50, "wet" } }),
    VESSEL({ { "Shape Air", 3, 9, "bright" }, { "Shape Presence", 0, 3 }, { "Ceiling", -1.5 }, { "Output", -2, 0 } }),
  } }

R[#R + 1] = { id = "melee_whoosh", kind = "make", name = "Weapon swing",
  tags = { swing = 3, impact = 0.5, epic = 0.5, gun = 0.2 },
  midi = { notes = { 60 }, count = { 1, 1 }, gap = { 1, 1 }, len = { 0.1, 0.1 }, vel = { 100, 100 }, tail = 3 },
  slots = {
    SRC("Reaver", { { "Swing", { "Cleaver", "Rapier", "Polearm", "Hammer", "Whip", "Scythe", "Whirl" } }, { "Trigger", "Loop" }, { "Swing Time", 250, 900, "len" }, { "Weight", 30, 80, "size" }, { "Edge", 30, 80 }, { "Whip", 20, 70 },
                    { "Doppler", 30, 80 }, { "Kinetic", 30, 80 }, { "Sweep", 30, 80 }, { "Suction", 100, 700 } }),
    S("Anvil", { { "High Attack", -20, 40 }, { "Low Sustain", -30, 20 }, { "High Drive", 5, 35, "dirt" }, { "Mix", 60, 100 } }),
    S("Vault", { { "Algorithm", "Plate" }, { "Size", 25, 65 }, { "Decay", 0.6, 2, "len" }, { "Mix", 8, 25, "wet" } }),
    S("Thud", { { "Mode", "Whoosh" }, { "Shape", "Triangle" }, { "Pitch", 40, 70 }, { "Attack", 100, 400 }, { "Length", 250, 700 }, { "Swell", 30, 80 }, { "Mix", 25, 60 } }, { opt = true }),
    VESSEL({ { "Shape Air", 0, 4 }, { "Splash", 15, 40 }, { "Ceiling", -1.5 } }),
  } }

R[#R + 1] = { id = "dark_drone", kind = "make", name = "Dark drone",
  tags = { drone = 3, dark = 3, horror = 1.5, ethereal = 1, slowmo = 1 },
  midi = { notes = { 36, 31, 38, 41 }, count = { 1, 2 }, gap = { 3, 5 }, len = { 4, 8 }, vel = { 70, 100 }, tail = 8 },
  slots = {
    SRC("ReaSynth", { { "attack", 0.3, 0.8 }, { "release", 0.7, 1 }, { "saw", 0.5, 1 }, { "square", 0, 0.5 } }, nil),
    S("Slumber", { { "Drone", 40, 90 }, { "Pitch", -12, 0 }, { "Loop", 20, 60 }, { "Tone", 15, 50, "bright" }, { "Fog", 40, 90, "wet" }, { "Resonator", 20, 60 }, { "Resonator Decay", 1.5, 5, "len" }, { "Mix", 50, 100 } }),
    S("Nimbus", { { "Mode", { "Stretch", "Spectral" } }, { "Size", 60, 100, "len" }, { "Texture", 40, 90, "weird" }, { "Pitch", -12, -1 }, { "Reverb", 30, 70, "wet" }, { "Blend", 40, 80 } }),
    S("Cataclysm", { { "Amount", 30, 80 }, { "Sub", 30, 75 }, { "Harmonics", 10, 40 }, { "Sub Shape", { "Sine", "Triangle" } } }, { opt = true }),
    S("Vault", { { "Algorithm", "Hall" }, { "Size", 80, 100 }, { "Decay", 8, 20, "len" }, { "Damping", 55, 95, "bright" }, { "Mix", 35, 70, "wet" } }),
    VESSEL({ { "Shape Air", -10, -3 }, { "Shape Low", 0, 4 }, { "Loudness", 5, 30 }, { "Ceiling", -2 } }),
  } }

R[#R + 1] = { id = "glitch_hit", kind = "make", name = "Glitch hits",
  tags = { glitch = 3, scifi = 1, retro = 1, robot = 1, ui = 0.5 },
  midi = { notes = { 60, 64, 67, 72, 48, 55 }, count = { 4, 8 }, gap = { 0.1, 0.3 }, len = { 0.05, 0.2 }, vel = { 70, 120 }, tail = 3 },
  slots = {
    SRC("ReaSynth", { { "attack", 0, 0.02 }, { "release", 0.1, 0.5 }, { "square", 0.3, 1 }, { "saw", 0, 0.6 } }, nil),
    S("Blinkstep", { { "Mode", "Stutter" }, { "Trigger", "Grid" }, { "Slice", { "1/32", "1/16", "1/16T", "1/8" } }, { "Repeats", 4, 16, "weird" }, { "Roll", 20, 70 }, { "Pitch Step", -5, 7 }, { "Reverse", 0, 40, "weird" },
                      { "Colour", { "Digital", "Tape", "Ring", "Filter Step" } }, { "Colour Amount", 25, 75, "dirt" }, { "Path", { "Ping-pong", "Scatter", "Spiral" } }, { "Width", 60, 100 } }),
    S("Fray", { { "Bands", "3 Bands" }, { "Mid Mode", { "Sine Fold", "Half Rectify", "Rails", "Octave Fuz" } }, { "Mid Drive", 25, 70, "dirt" }, { "High Mode", { "Hard Clip", "Triangle Fold" } }, { "High Drive", 20, 60 }, { "Tremolo Mode", { "Stutter Gate", "Random Steps" } }, { "Tremolo Depth", 20, 70 }, { "Mix", 40, 90 } }),
    S("Prism", { { "Delay Mode", { "Doppler", "Fade" } }, { "Topology", { "Adrift", "Ping Pong" } }, { "Time", 80, 340 }, { "Feedback", 30, 65 }, { "Bit Depth", 4, 10, "dirt" }, { "Crush Rate", 2, 10 }, { "Mix", 25, 55 } }),
    S("Anvil", { { "Low Attack", 10, 60 }, { "High Attack", 10, 60 }, { "High Drive", 10, 50, "dirt" }, { "High Saturator", { "Fold", "Clip", "Diode" } }, { "Mix", 70, 100 } }, { opt = true }),
    VESSEL({ { "Shape Presence", 0, 4 }, { "Splash", 20, 60 }, { "Ceiling", -1.5 } }),
  } }

R[#R + 1] = { id = "retro_chip", kind = "make", name = "Retro chip jingle",
  tags = { retro = 3, ui = 1.5, coin = 1.5, reward = 1.5, glitch = 0.5 },
  midi = { notes = { 72, 76, 79, 84, 88, 91, 84, 79 }, count = { 3, 7 }, gap = { 0.06, 0.1 }, len = { 0.05, 0.08 }, vel = { 100, 110 }, tail = 2 },
  slots = {
    SRC("ReaSynth", { { "attack", 0, 0.005 }, { "release", 0.03, 0.15 }, { "square", 0.8, 1 }, { "saw", 0, 0.1 } }, nil),
    S("Loot", { { "Trigger", "Input Hits" }, { "Kind", { "Coin", "Power-Up", "Level Up" } }, { "Rarity", { "Common", "Uncommon", "Rare" } }, { "8-Bit", 60, 100 }, { "Chime", 10, 40 }, { "Sparkle", 0, 30 }, { "Dry Input", 30, 80 } }),
    S("Fray", { { "Bands", "1 Band" }, { "Low Mode", { "Hard Clip", "Triangle Fold", "Rails" } }, { "Low Drive", 20, 55, "dirt" }, { "Mix", 25, 60 } }),
    S("Prism", { { "Delay Mode", "Fade" }, { "Topology", "Single" }, { "Time", 90, 220 }, { "Feedback", 15, 40 }, { "Bit Depth", 4, 8 }, { "Crush Rate", 4, 16 }, { "Mix", 12, 30, "wet" } }, { opt = true }),
    S("Crema", { { "Pull", 25, 60 }, { "Up", 20, 60 }, { "Down", 20, 60 } }, { opt = true }),
    VESSEL({ { "Shape Presence", 1, 4 }, { "Shape Air", -2, 2 }, { "Ceiling", -2 } }),
  } }

R[#R + 1] = { id = "coin_pickup", kind = "make", name = "Coin pickup",
  tags = { coin = 3, reward = 2, ui = 2, magic = 1, retro = 1 },
  midi = { notes = { 79, 84, 88, 91, 96 }, count = { 1, 3 }, gap = { 0.06, 0.1 }, len = { 0.05, 0.12 }, vel = { 95, 115 }, tail = 2.5 },
  slots = {
    SRC("ReaSynth", { { "attack", 0, 0.01 }, { "release", 0.1, 0.4 }, { "triangle", 0.4, 1 }, { "square", 0, 0.4 } }, nil),
    S("Loot", { { "Trigger", "Input Hits" }, { "Kind", { "Coin", "Gem", "Heal" } }, { "Rarity", { "Common", "Uncommon", "Rare", "Epic" } }, { "Chime", 50, 100 }, { "Sparkle", 30, 80, "bright" }, { "Shine", 20, 70 }, { "Dry Input", 10, 50 } }),
    S("Chantry", { { "Density", 10, 40 }, { "Scale", { "Major", "Pentatonic", "Fifths" } }, { "Tune", 50, 100 }, { "Mix", 15, 38 } }, { opt = true }),
    S("Prism", { { "Delay Mode", "Fade" }, { "Topology", "Ping Pong" }, { "Lines", 2, 3 }, { "Time", 90, 220 }, { "Feedback", 20, 45 }, { "High Pass", 400, 1200 }, { "Mix", 12, 30, "wet" } }),
    S("Vault", { { "Algorithm", "Plate" }, { "Size", 25, 60 }, { "Decay", 0.8, 2.2, "len" }, { "Mix", 10, 26, "wet" } }),
    VESSEL({ { "Shape Air", 1, 5, "bright" }, { "Shape Presence", 1, 3 }, { "Ceiling", -1.5 } }),
  } }

R[#R + 1] = { id = "error_denied", kind = "make", name = "Error and denied",
  tags = { error = 3, ui = 2, dark = 0.5, robot = 0.5, retro = 0.5 },
  midi = { notes = { 48, 47, 43, 41, 36 }, count = { 2, 3 }, gap = { 0.09, 0.14 }, len = { 0.08, 0.16 }, vel = { 100, 118 }, tail = 2 },
  slots = {
    SRC("ReaSynth", { { "attack", 0, 0.01 }, { "release", 0.1, 0.3 }, { "square", 0.4, 1 }, { "saw", 0.2, 0.8 } }, nil),
    S("Loot", { { "Trigger", "Input Hits" }, { "Kind", "Error" }, { "Rarity", { "Common", "Uncommon", "Rare" } }, { "Flavour", { "Cursed", "Corrupted" } }, { "Flavour Amount", 30, 80 }, { "Thump", 20, 60 }, { "Dry Input", 30, 80 } }),
    S("Fray", { { "Bands", "3 Bands" }, { "Low Mode", { "Hard Clip", "Fuzz" } }, { "Low Drive", 20, 55, "dirt" }, { "Mid Mode", { "Rails", "Half Rectify", "Hard Diode" } }, { "Mid Drive", 25, 65 }, { "Mix", 40, 85 } }),
    S("Anvil", { { "Low Attack", 20, 60 }, { "Low Mid Attack", 10, 50 }, { "Low Drive", 10, 40 }, { "Low Saturator", { "Fuzz", "Clip", "Fold" } }, { "Mix", 70, 100 } }, { opt = true }),
    S("Prism", { { "Delay Mode", "Fade" }, { "Topology", "Single" }, { "Time", 60, 160 }, { "Feedback", 20, 50 }, { "Bit Depth", 5, 10 }, { "Mix", 10, 25 } }, { opt = true }),
    VESSEL({ { "Shape Low", 0, 4 }, { "Shape Presence", 1, 4 }, { "Ceiling", -2 } }),
  } }

R[#R + 1] = { id = "ethereal_pad_swell", kind = "make", name = "Ethereal swell",
  tags = { ethereal = 3, magic = 2, drone = 1.5, epic = 1, slowmo = 0.5, space = 1 },
  midi = { notes = { 60, 64, 67, 71, 72, 76 }, count = { 3, 5 }, gap = { 0.02, 0.05 }, len = { 3, 6 }, vel = { 70, 100 }, tail = 9, chord = true },
  slots = {
    SRC("ReaSynth", { { "attack", 0.4, 0.9 }, { "release", 0.7, 1 }, { "triangle", 0.4, 1 }, { "saw", 0, 0.5 } }, nil),
    S("Nimbus", { { "Mode", { "Spectral", "Stretch" } }, { "Size", 50, 100, "len" }, { "Texture", 30, 80 }, { "Pitch", -12, 12 }, { "Reverb", 40, 85, "wet" }, { "Shimmer Mod", 30, 80 }, { "Blend", 50, 100 } }),
    S("Prism", { { "Delay Mode", "Shimmer" }, { "Topology", "Adrift" }, { "Lines", 3, 4 }, { "Feedback", 40, 70 }, { "Pitch", 7, 12 }, { "Smear", 30, 80 }, { "Mix", 30, 60, "wet" } }),
    S("Slumber", { { "Drone", 25, 70 }, { "Fog", 40, 90, "wet" }, { "Tone", 40, 80, "bright" }, { "Mix", 30, 70 } }, { opt = true }),
    S("Vault", { { "Algorithm", "Hall" }, { "Size", 75, 100 }, { "Decay", 6, 16, "len" }, { "Shimmer", 40, 85 }, { "Bloom", 30, 80 }, { "Mix", 35, 65, "wet" } }),
    VESSEL({ { "Shape Air", 3, 9, "bright" }, { "Shape Low", -4, 0 }, { "Ceiling", -2 } }),
  } }

----------------------------------------------------------------------------------------------------------------------------------
-- FX: the sound already on the track goes through the chain
R[#R + 1] = { id = "fx_epic_lift", kind = "fx", name = "Epic lift",
  tags = { epic = 3, mix = 1.5, bass = 1, impact = 1, space = 1.5, wide = 1 },
  slots = {
    S("Anvil", { { "Low Attack", 10, 50 }, { "High Mid Attack", 10, 45 }, { "Low Drive", 10, 35 }, { "Low Saturator", { "Tape", "Tube" } }, { "High Drive", 5, 25 }, { "Mix", 70, 100 } }),
    S("Cataclysm", { { "Amount", 40, 100, "size" }, { "Sub", 25, 65 }, { "Harmonics", 20, 55 }, { "Punch", 25, 65 }, { "Tight", 35, 80 } }),
    S("Vault", { { "Algorithm", "Hall" }, { "Size", 60, 100, "size" }, { "Decay", 2.5, 7, "len" }, { "Pre-delay", 10, 50 }, { "Mix", 12, 35, "wet" } }),
    VESSEL({ { "Loudness", 25, 65, "amt" }, { "Shape Low", 1, 4 }, { "Shape Air", 1, 5, "bright" }, { "Splash", 5, 30 }, { "Ceiling", -1 } }),
    LIMIT(-1),
  } }

R[#R + 1] = { id = "fx_lofi_crunch", kind = "fx", name = "Lo-fi crunch",
  tags = { lofi = 3, dirt = 0, retro = 1.5, glitch = 0.5, radio = 0.5 },
  slots = {
    S("Fray", { { "Bands", "3 Bands" }, { "Low Mode", { "Tape", "Tube" } }, { "Low Drive", 20, 50, "dirt" }, { "Mid Mode", { "Tape", "Transformer", "Triode" } }, { "Mid Drive", 20, 55, "dirt" }, { "High Mode", { "Soft Clip", "Tape" } }, { "High Drive", 10, 35 }, { "Damage", 10, 45, "dirt" }, { "Mix", 60, 100 } }),
    VESSEL({ { "Heat", 20, 55, "dirt" }, { "Heat Style", { "Ember", "Chalice" } }, { "Shape Air", -10, -3 }, { "Shape Low", 1, 4 }, { "Shape Body", 0, 3 }, { "Ceiling", -2 } }),
    S("Crema", { { "Pull", 25, 60 }, { "Up", 20, 55 }, { "Down", 15, 45 }, { "Time", 30, 70 } }),
    S("Prism", { { "Delay Mode", "Fade" }, { "Topology", "Single" }, { "Time", 120, 320 }, { "Feedback", 15, 40 }, { "Low Pass", 2500, 5000, "bright" }, { "Wobble", 15, 45 }, { "Saturation", 20, 55 }, { "Mix", 8, 22, "wet" } }, { opt = true }),
    LIMIT(-2),
  } }

R[#R + 1] = { id = "fx_robot_voice", kind = "fx", name = "Robot voice",
  tags = { robot = 3, voice = 2, scifi = 2, alien = 0.5 },
  slots = {
    S("Aether", { { "Pitch", -4, 3 }, { "Formant", -3, 3, "weird" }, { "Mode", "Voice" }, { "Mix", 70, 100 } }),
    S("Chantry", { { "Density", 40, 85, "weird" }, { "Scale", { "Fifths", "Octaves", "Whole Tone" } }, { "Tune", 70, 100 }, { "Mod Depth", 10, 40 }, { "Mix", 30, 65 } }),
    S("Fray", { { "Bands", "3 Bands" }, { "Mid Mode", { "Octave Fuz", "Sine Fold", "Hard Clip" } }, { "Mid Drive", 15, 50, "dirt" }, { "High Mode", "Soft Clip" }, { "High Drive", 10, 35 }, { "Mix", 25, 65 } }),
    S("Prism", { { "Delay Mode", "Fade" }, { "Topology", "Single" }, { "Time", 10, 30 }, { "Feedback", 40, 80 }, { "Mix", 20, 45 } }, { opt = true }),
    S("Warden", { { "De-esser Mode", 1 }, { "De-esser Threshold", -30, -18 }, { "Limiter", 1 }, { "Ceiling", -1.5 } }, { opt = true }),
    VESSEL({ { "Shape Presence", 1, 5 }, { "Shape Low", -5, -1 }, { "Ceiling", -1.5 } }),
  } }

R[#R + 1] = { id = "fx_alien_voice", kind = "fx", name = "Alien and monster voice",
  tags = { alien = 3, creature = 2.5, voice = 2, horror = 1, weird = 0 },
  slots = {
    S("Aether", { { "Pitch", -10, 5, "size" }, { "Formant", -8, 8, "weird" }, { "Mode", { "Voice", "Spectral" } }, { "Weight", 20, 70 }, { "Mix", 70, 100 } }),
    S("Throng", { { "Group", 10, 45, "size" }, { "Style", { "Crowd", "Chant" } }, { "Variety", 40, 90, "weird" }, { "Spread", 40, 100 } }, { opt = true }),
    S("Nimbus", { { "Mode", { "Granular", "Spectral" } }, { "Size", 15, 60 }, { "Pitch", -12, 12, "weird" }, { "Density", 30, 80 }, { "Blend", 25, 60 } }),
    S("Fray", { { "Bands", "3 Bands" }, { "Low Mode", "Tube" }, { "Mid Mode", { "Fuzz", "Hard Diode", "Triode" } }, { "Mid Drive", 20, 60, "dirt" }, { "High Mode", { "Soft Clip", "Tape" } }, { "High Drive", 10, 40 }, { "Mix", 35, 80 } }),
    S("Vault", { { "Algorithm", { "Chamber", "Hall" } }, { "Size", 40, 85 }, { "Decay", 1.5, 5, "len" }, { "Mix", 12, 35, "wet" } }),
    VESSEL({ { "Shape Presence", 0, 4 }, { "Shape Low", 0, 5 }, { "Splash", 5, 25 }, { "Ceiling", -1.5 } }),
  } }

R[#R + 1] = { id = "fx_choir_crowd", kind = "fx", name = "Choir and crowd",
  tags = { choir = 3, voice = 2, epic = 1, ethereal = 1, space = 1 },
  slots = {
    S("Throng", { { "Group", 55, 100, "size" }, { "Style", { "Choir", "Chant", "Crowd" } }, { "Variety", 30, 80 }, { "Harmony", { "Octaves", "Fifths", "Major", "Minor" } }, { "Harmony Amount", 20, 60 }, { "Spread", 55, 100 }, { "Room", 20, 60, "wet" }, { "Space", { "Chapel", "Hall", "Open Air" } } }),
    S("Chantry", { { "Density", 30, 70 }, { "Scale", { "Major", "Minor", "Fifths" } }, { "Tune", 40, 90 }, { "Decay", 2, 6, "len" }, { "Mix", 15, 40, "wet" } }),
    S("Vault", { { "Algorithm", "Hall" }, { "Size", 65, 100, "size" }, { "Decay", 3, 8, "len" }, { "Shimmer", 0, 40 }, { "Mix", 18, 42, "wet" } }),
    S("Warden", { { "De-esser Mode", 1 }, { "De-esser Threshold", -34, -22 }, { "Limiter", 1 }, { "Ceiling", -1.5 } }, { opt = true }),
    VESSEL({ { "Shape Air", 1, 5, "bright" }, { "Shape Body", -2, 2 }, { "Loudness", 15, 45 }, { "Ceiling", -1.5 } }),
  } }

R[#R + 1] = { id = "fx_radio_comms", kind = "fx", name = "Radio and comms",
  tags = { radio = 3, voice = 2, lofi = 1.5, scifi = 0.5, retro = 0.5 },
  slots = {
    S("Shellshock", { { "Effect", "Failing Radio" }, { "Trigger", "Play" }, { "Muffle", 20, 60 }, { "Stun", 20, 60, "dirt" }, { "Pressure", 0, 25 }, { "Mix", 70, 100 } }),
    S("Fray", { { "Bands", "1 Band" }, { "Low Mode", { "Transformer", "Hard Clip", "Soft Diode" } }, { "Low Drive", 20, 55, "dirt" }, { "Damage", 10, 40, "dirt" }, { "Mix", 40, 90 } }),
    VESSEL({ { "Shape Low", -18, -12 }, { "Shape Air", -18, -10 }, { "Shape Presence", 5, 10 }, { "Shape Body", 2, 6 }, { "Squash", 30, 70 }, { "Ceiling", -2 } }),
    S("Warden", { { "Gate Mode", 1 }, { "Gate Threshold", -50, -38 }, { "Gate Range", 15, 40 }, { "Limiter", 1 }, { "Ceiling", -2 } }, { opt = true }),
    S("Prism", { { "Delay Mode", "Fade" }, { "Topology", "Single" }, { "Time", 25, 90 }, { "Feedback", 10, 35 }, { "Mix", 6, 18 } }, { opt = true }),
  } }

R[#R + 1] = { id = "fx_underwater", kind = "fx", name = "Underwater",
  tags = { underwater = 3, dark = 1, slowmo = 1, ethereal = 0.5 },
  slots = {
    S("Shellshock", { { "Effect", "Underwater" }, { "Trigger", "Play" }, { "Muffle", 40, 90, "bright" }, { "Sway", 20, 70 }, { "Bubbles", 10, 50 }, { "Pressure", 15, 55 }, { "Mix", 80, 100 } }),
    S("Vane", { { "Filter", { "OTA", "Ladder" } }, { "Mode", "LP" }, { "Cutoff", 500, 2200, "bright" }, { "Reso", 5, 30 }, { "Mix", 60, 100 } }),
    S("Prism", { { "Delay Mode", "Doppler" }, { "Topology", "Adrift" }, { "Lines", 2, 4 }, { "Time", 90, 300 }, { "Feedback", 20, 50 }, { "Wobble", 30, 80 }, { "Low Pass", 1500, 4000 }, { "Mix", 12, 32 } }, { opt = true }),
    S("Vault", { { "Algorithm", "Chamber" }, { "Size", 55, 95 }, { "Decay", 2.5, 8, "len" }, { "Damping", 60, 95 }, { "Modulation", 30, 70 }, { "Mix", 25, 55 } }),
    VESSEL({ { "Shape Air", -18, -10 }, { "Shape Low", 0, 5 }, { "Ceiling", -2 } }),
  } }

R[#R + 1] = { id = "fx_dreamy_wash", kind = "fx", name = "Dreamy wash",
  tags = { ethereal = 3, magic = 1.5, space = 2, drone = 1, slowmo = 1 },
  slots = {
    S("Nimbus", { { "Mode", { "Spectral", "Stretch", "Looping Delay" } }, { "Size", 40, 95, "len" }, { "Texture", 30, 80 }, { "Pitch", -12, 12 }, { "Reverb", 40, 85, "wet" }, { "Shimmer Mod", 30, 80 }, { "Blend", 40, 85 } }),
    S("Prism", { { "Delay Mode", "Shimmer" }, { "Topology", { "Adrift", "Cascade" } }, { "Lines", 3, 4 }, { "Feedback", 40, 70 }, { "Pitch", 7, 12 }, { "Smear", 30, 80 }, { "Mix", 25, 55, "wet" } }),
    S("Slumber", { { "Drone", 10, 50 }, { "Fog", 40, 90, "wet" }, { "Echo", 30, 70 }, { "Tone", 35, 75, "bright" }, { "Mix", 25, 65 } }, { opt = true }),
    S("Vault", { { "Algorithm", "Hall" }, { "Size", 70, 100 }, { "Decay", 5, 14, "len" }, { "Shimmer", 30, 80 }, { "Bloom", 30, 75 }, { "Mix", 30, 60, "wet" } }),
    VESSEL({ { "Shape Air", 2, 8, "bright" }, { "Shape Low", -5, -1 }, { "Loudness", 5, 25 }, { "Ceiling", -2 } }),
  } }

R[#R + 1] = { id = "fx_tight_drums", kind = "fx", name = "Tight punchy drums",
  tags = { drums = 3, impact = 1.5, polish = 1, mix = 1, gun = 0.5 },
  slots = {
    S("Anvil", { { "Low Attack", 20, 70 }, { "Low Mid Attack", 10, 50 }, { "High Mid Attack", 10, 50 }, { "High Attack", 10, 40 }, { "Low Sustain", -50, -10 }, { "Low Mid Sustain", -30, 0 }, { "Low Drive", 10, 35 }, { "Low Saturator", { "Tape", "Tube", "Diode" } }, { "Mix", 80, 100 } }),
    S("Temper", { { "Mode", "Transient" }, { "Transient Tilt", 15, 60, "amt" }, { "Transient Decay", 20, 120 }, { "Mix", 60, 100 } }, { opt = true }),
    VESSEL({ { "Splash", 15, 55, "amt" }, { "Pool", -40, 0 }, { "Squash", 15, 45 }, { "Shape Low", 0, 4 }, { "Shape Presence", 1, 4 }, { "Ceiling", -1.5 } }),
    S("Crema", { { "Pull", 25, 65 }, { "Up", 15, 50 }, { "Down", 25, 60 }, { "Time", 10, 40 } }),
    LIMIT(-1),
  } }

R[#R + 1] = { id = "fx_sub_weight", kind = "fx", name = "Sub weight",
  tags = { bass = 3, impact = 1, epic = 1, drums = 0.5, mix = 0.5, explosion = 0.5 },
  slots = {
    S("Cataclysm", { { "Amount", 60, 130, "size" }, { "Sub", 40, 90, "size" }, { "Sub Octaves", { "1 Octave", "Both" } }, { "Sub Tone", 38, 70 }, { "Harmonics", 20, 60 }, { "Body", 2, 8 }, { "Tight", 40, 85 }, { "Saturation", 10, 40, "dirt" }, { "Lows Mono", 1 } }),
    S("Thud", { { "Mode", "Impact" }, { "Shape", { "Sine", "Triangle" } }, { "Pitch", 35, 55 }, { "Length", 150, 450, "len" }, { "Weight", 30, 80 }, { "Mix", 60, 100 } }, { opt = true }),
    S("Fray", { { "Bands", "3 Bands" }, { "Low Mode", { "Tube", "Triode", "Tape" } }, { "Low Drive", 15, 45 }, { "Mid Drive", 0, 15 }, { "High Drive", 0, 10 }, { "Mix", 30, 70 } }),
    VESSEL({ { "Shape Low", 3, 8, "size" }, { "Shape Body", -2, 2 }, { "Squash", 20, 50 }, { "Loudness", 20, 55 }, { "Ceiling", -1 } }),
    LIMIT(-1),
  } }

R[#R + 1] = { id = "fx_vocal_polish", kind = "fx", name = "Vocal polish",
  tags = { polish = 3, voice = 3, mix = 0.5, whisper = 0.5 },
  slots = {
    S("Warden", { { "Gate Mode", 1 }, { "Gate Threshold", -62, -48 }, { "Gate Range", 8, 24 }, { "De-esser Mode", 1 }, { "De-esser Frequency", 5500, 8500 }, { "De-esser Threshold", -34, -24 }, { "De-esser Ratio", 3, 8 } }),
    VESSEL({ { "Shape Body", -4, -1 }, { "Shape Presence", 1, 4 }, { "Shape Air", 2, 6, "bright" }, { "Squash", 15, 35 }, { "Ceiling", -1.5 } }),
    S("Crema", { { "Pull", 20, 50 }, { "Up", 15, 45 }, { "Down", 20, 50 }, { "Time", 40, 80 } }),
    S("Vault", { { "Algorithm", "Plate" }, { "Size", 15, 45 }, { "Decay", 0.5, 1.6, "len" }, { "Mix", 4, 14, "wet" }, { "Low Cut", 200, 500 } }, { opt = true }),
    S("Anvil", { { "High Mid Attack", 0, 25 }, { "High Mid Drive", 0, 12 }, { "Mix", 50, 90 } }, { opt = true }),
  } }

R[#R + 1] = { id = "fx_destroy", kind = "fx", name = "Glitch destroyer",
  tags = { glitch = 3, dirt = 0, weird = 0, scifi = 1, lofi = 0.5, robot = 1 },
  slots = {
    S("Blinkstep", { { "Mode", { "Stutter", "Gate" } }, { "Trigger", "Grid" }, { "Slice", { "1/32", "1/16", "1/16T", "1/8T" } }, { "Repeats", 3, 14, "weird" }, { "Roll", 10, 60 }, { "Pitch Step", -7, 7 }, { "Reverse", 0, 50, "weird" },
                      { "Colour", { "Digital", "Ring", "Tape" } }, { "Colour Amount", 25, 80, "dirt" }, { "Path", { "Scatter", "Random Jump", "Spiral" } } }),
    S("Fray", { { "Bands", "3 Bands" }, { "Low Mode", { "Hard Clip", "Rails" } }, { "Low Drive", 15, 55, "dirt" }, { "Mid Mode", { "Sine Fold", "Octave Fuz", "Half Rectify" } }, { "Mid Drive", 20, 70 }, { "High Mode", { "Triangle Fold", "Fuzz" } }, { "High Drive", 15, 60 }, { "Damage", 20, 60, "dirt" }, { "Mix", 50, 100 } }),
    S("Nimbus", { { "Mode", { "Granular", "Looping Delay" } }, { "Size", 5, 35 }, { "Density", 40, 90 }, { "Scatter", 30, 90, "weird" }, { "Pitch", -12, 12, "weird" }, { "Blend", 25, 70 } }),
    S("Prism", { { "Delay Mode", { "Doppler", "Fade" } }, { "Topology", { "Adrift", "Ping Pong" } }, { "Time", 50, 260 }, { "Feedback", 30, 70 }, { "Bit Depth", 3, 9, "dirt" }, { "Crush Rate", 2, 14 }, { "Mix", 20, 55 } }, { opt = true }),
    VESSEL({ { "Splash", 15, 50 }, { "Shape Presence", 0, 5 }, { "Ceiling", -1.5 } }),
  } }

R[#R + 1] = { id = "fx_slow_dread", kind = "fx", name = "Slow-motion dread",
  tags = { slowmo = 3, horror = 2, dark = 2, drone = 1, space = 1, epic = 0.5 },
  slots = {
    S("Horizon", { { "Fall Time", 6, 22, "len" }, { "Pull", 1.5, 3.5 }, { "Redshift", 30, 80 }, { "Lensing", 25, 75 }, { "Decay", 25, 70 }, { "Darkness", 400, 2500, "bright" }, { "Disc", 20, 65 }, { "Tidal Sub", 15, 55 } }),
    S("Nimbus", { { "Mode", "Stretch" }, { "Size", 60, 100, "len" }, { "Pitch", -12, -2 }, { "Texture", 30, 80 }, { "Reverb", 30, 70, "wet" }, { "Blend", 40, 85 } }),
    S("Aether", { { "Pitch", -12, -3 }, { "Mode", "Spectral" }, { "Weight", 20, 70 }, { "Mix", 30, 80 } }, { opt = true }),
    S("Vault", { { "Algorithm", "Hall" }, { "Size", 80, 100 }, { "Decay", 6, 18, "len" }, { "Damping", 55, 90 }, { "Mix", 30, 65, "wet" } }),
    VESSEL({ { "Shape Air", -10, -3 }, { "Shape Low", 0, 4 }, { "Loudness", 10, 40 }, { "Ceiling", -2 } }),
  } }

R[#R + 1] = { id = "fx_haunted_space", kind = "fx", name = "Haunted space",
  tags = { horror = 3, ethereal = 1.5, space = 2, dark = 1.5, drone = 1, voice = 1, whisper = 1 },
  slots = {
    S("Prism", { { "Delay Mode", { "Doppler", "Shimmer" } }, { "Topology", "Adrift" }, { "Lines", 3, 4 }, { "Time", 200, 700 }, { "Feedback", 40, 70 }, { "Pitch", -12, 7, "weird" }, { "Wobble", 25, 70 }, { "Low Pass", 2500, 7000, "bright" }, { "Mix", 25, 55 } }),
    S("Chantry", { { "Density", 40, 85 }, { "Scale", { "Diminished", "Minor", "Whole Tone" } }, { "Tune", 30, 80 }, { "Mod Depth", 30, 80 }, { "Decay", 4, 12, "len" }, { "Mix", 25, 55 } }),
    S("Slumber", { { "Drone", 10, 50 }, { "Fog", 40, 90 }, { "Resonator", 20, 65 }, { "Tone", 15, 50, "bright" }, { "Mix", 25, 60 } }, { opt = true }),
    S("Vault", { { "Algorithm", { "Hall", "Chamber" } }, { "Size", 75, 100 }, { "Decay", 6, 15, "len" }, { "Damping", 50, 90 }, { "Mix", 30, 65, "wet" } }),
    VESSEL({ { "Shape Air", -6, 1 }, { "Shape Body", -3, 2 }, { "Ceiling", -2 } }),
  } }

R[#R + 1] = { id = "fx_gun_design", kind = "fx", name = "Gunshot designer",
  tags = { gun = 3, impact = 2, explosion = 1.5, drums = 1, bass = 1 },
  slots = {
    S("Anvil", { { "Weapon", { "Pistol", "Rifle", "Shotgun" } }, { "Low Attack", 20, 70 }, { "High Attack", 20, 70 }, { "Low Sustain", -40, 0 }, { "High Drive", 10, 40, "dirt" }, { "High Saturator", { "Clip", "Diode", "Fold" } }, { "Mix", 80, 100 } }),
    S("Thud", { { "Mode", "Impact" }, { "Shape", { "Sine", "Triangle", "Soft Square" } }, { "Pitch", 38, 60 }, { "Length", 120, 380, "len" }, { "Weight", 30, 75 }, { "Click", 20, 60 }, { "Mix", 40, 90 } }),
    S("Fray", { { "Bands", "3 Bands" }, { "Low Mode", { "Tube", "Tape" } }, { "Low Drive", 10, 40 }, { "Mid Mode", { "Hard Clip", "Soft Clip" } }, { "Mid Drive", 15, 50, "dirt" }, { "Mix", 25, 60 } }, { opt = true }),
    S("Vault", { { "Algorithm", { "Chamber", "Plate", "Hall" } }, { "Size", 30, 85 }, { "Decay", 0.8, 4, "len" }, { "Early", 20, 60 }, { "Mix", 10, 35, "wet" } }),
    VESSEL({ { "Splash", 15, 55 }, { "Loudness", 20, 55 }, { "Squash", 15, 45 }, { "Ceiling", -1 } }),
    LIMIT(-1),
  } }

R[#R + 1] = { id = "fx_mix_glue", kind = "fx", name = "Loud mix glue",
  tags = { mix = 3, polish = 2, epic = 0.5, wide = 1, drums = 0.5 },
  slots = {
    VESSEL({ { "Squash", 20, 50 }, { "Squash Threshold", -30, -20 }, { "Shape Low", 1, 3 }, { "Shape Air", 1, 4 }, { "Splash", 10, 30 }, { "Loudness", 25, 60, "amt" }, { "Ceiling", -1 } }),
    S("Anvil", { { "Low Attack", 5, 30 }, { "High Mid Attack", 5, 30 }, { "Low Drive", 5, 20 }, { "High Drive", 5, 20 }, { "Mix", 50, 100 } }),
    S("Crema", { { "Pull", 25, 55 }, { "Up", 20, 50 }, { "Down", 20, 50 }, { "Time", 40, 80 } }),
    S("Cataclysm", { { "Amount", 30, 80 }, { "Sub", 15, 50 }, { "Tight", 40, 80 } }, { opt = true }),
    LIMIT(-0.8),
  } }

return R
