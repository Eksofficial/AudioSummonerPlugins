-- Audio Summoner Conjurer: the engine (plain Lua, no REAPER calls, so it can be tested offline: tools/reaper/test_engine.lua).
-- Reads a prompt, scores the recipes against it, and builds a chain of 3 to 7 plugins with varied settings.
local E = {}

----------------------------------------------------------------------------------------------------------------------------------
-- words: what a prompt may say, folded onto the tags the recipes use
local SYN = {
  ui="ui", interface="ui", menu="ui", button="ui", click="ui", hud="ui", tick="ui", pop="ui", 
  epic="epic", cinematic="epic", trailer="epic", heroic="epic", grand="epic", majestic="epic", triumphant="epic", legendary="epic", mythic="epic",
  scifi="scifi", ["sci-fi"]="scifi", futuristic="scifi", cyber="scifi", digital="scifi", tech="scifi", robot="robot", robotic="robot", android="robot", machine="robot",
  magic="magic", magical="magic", spell="magic", sparkle="magic", sparkly="magic", mystical="magic", enchant="magic", enchanted="magic", fairy="magic", shimmer="magic", glimmer="magic",
  reward="reward", win="reward", victory="reward", success="reward", achievement="reward", unlock="reward", levelup="reward", level="reward", loot="reward",
  coin="coin", coins="coin", pickup="coin", gem="coin", collect="coin",
  error="error", denied="error", fail="error", failure="error", wrong="error", negative="error", invalid="error", buzz="error",
  powerup="powerup", upgrade="powerup", charge="powerup", charging="powerup", rise="powerup", rising="powerup", riser="powerup", boost="powerup",
  impact="impact", hit="impact", slam="impact", boom="impact", thud="impact", punch="impact", smash="impact", crash="impact", stinger="impact",
  explosion="explosion", explode="explosion", blast="explosion", bomb="explosion", detonation="explosion",
  horror="horror", scary="horror", creepy="horror", dread="horror", eerie="horror", sinister="horror", spooky="horror", tense="horror", tension="horror", haunted="horror", ghost="horror", dark="dark", evil="dark", doom="dark", ominous="dark",
  creature="creature", monster="creature", beast="creature", growl="creature", roar="creature", demon="creature", dragon="creature", alien="alien", extraterrestrial="alien",
  swarm="swarm", insects="swarm", insect="swarm", bugs="swarm", flies="swarm", locusts="swarm", rats="swarm", crawling="swarm",
  medieval="medieval", fantasy="medieval", tavern="medieval", folk="medieval", lute="medieval", minstrel="medieval", bard="medieval", gurdy="medieval", knight="medieval",
  sword="swing", swing="swing", whoosh="swing", swoosh="swing", blade="swing", slash="swing", weapon="swing", melee="swing", whip="swing",
  drone="drone", ambience="drone", ambient="drone", atmosphere="drone", atmospheric="drone", bed="drone", soundscape="drone", texture="drone", pad="drone",
  glitch="glitch", stutter="glitch", glitchy="glitch", idm="glitch", broken="glitch", chop="glitch", chopped="glitch", scatter="glitch",
  retro="retro", ["8bit"]="retro", ["8-bit"]="retro", chiptune="retro", arcade="retro", game="retro", bit="retro", crunch="lofi", lofi="lofi", ["lo-fi"]="lofi", tape="lofi", vintage="lofi", dusty="lofi", old="lofi",
  voice="voice", vocal="voice", vocals="voice", speech="voice", dialogue="voice", singing="voice", talk="voice",
  choir="choir", chant="choir", crowd="choir", chorus="choir", congregation="choir", group="choir",
  radio="radio", telephone="radio", phone="radio", walkie="radio", intercom="radio", comms="radio", transmission="radio",
  underwater="underwater", submerged="underwater", muffled="underwater", drowned="underwater", ocean="underwater", sea="underwater",
  ethereal="ethereal", dreamy="ethereal", heavenly="ethereal", angelic="ethereal", celestial="ethereal", floating="ethereal", airy="ethereal", divine="ethereal",
  drums="drums", drum="drums", kick="drums", snare="drums", percussion="drums", tight="drums", snappy="drums",
  bass="bass", sub="bass", low="bass", weight="bass", heavy="bass", weighty="bass", deep="bass",
  polish="polish", clean="polish", smooth="polish", professional="polish", clarity="polish", crisp="polish",
  slow="slowmo", slowmo="slowmo", ["slow-motion"]="slowmo", stretch="slowmo", stretched="slowmo", time="slowmo", blackhole="slowmo", gravity="slowmo",
  space="space", spacious="space", huge="space", cavern="space", cathedral="space", hall="space", reverb="space",
  gun="gun", gunshot="gun", pistol="gun", rifle="gun", shotgun="gun", shot="gun", firearm="gun",
  mix="mix", master="mix", bus="mix", glue="mix", loud="mix", loudness="mix", mastering="mix",
  wide="wide", stereo="wide", surround="wide",
  whisper="whisper", breath="whisper", breathy="whisper",
}
-- macros: a word pushes one of these between -1 and +1; a recipe's number can follow a macro ("bright", "size" ...)
local MAC = {
  small={size=-1}, tiny={size=-1.2}, little={size=-.7}, big={size=.8}, huge={size=1.2}, massive={size=1.3}, giant={size=1.3}, enormous={size=1.3}, epic={size=.5},
  dark={bright=-1}, dull={bright=-.8}, muffled={bright=-1}, warm={bright=-.5}, bright={bright=1}, shiny={bright=.9}, crisp={bright=.6}, airy={bright=.8}, sparkly={bright=.8}, harsh={bright=.7},
  dry={wet=-1}, tight={wet=-.8, len=-.6}, close={wet=-.7}, wet={wet=.9}, spacious={wet=.9}, roomy={wet=.6}, ambient={wet=.8}, cavernous={wet=1.2}, ethereal={wet=.8}, distant={wet=1},
  clean={dirt=-1}, pure={dirt=-.8}, dirty={dirt=1}, gritty={dirt=1}, crunchy={dirt=1}, distorted={dirt=1.2}, fuzzy={dirt=.9}, broken={dirt=.8, weird=.6}, crushed={dirt=1.2},
  short={len=-1}, quick={len=-.8}, snappy={len=-.7}, brief={len=-1}, long={len=1}, slow={len=.9}, sustained={len=1}, lingering={len=1.1},
  subtle={amt=-1}, soft={amt=-.7}, gentle={amt=-.8}, light={amt=-.6}, mild={amt=-.8}, intense={amt=.8}, aggressive={amt=1}, extreme={amt=1.3}, violent={amt=1.1}, wild={amt=.9, weird=.5}, powerful={amt=.8}, heavy={amt=.6, dirt=.3},
  weird={weird=1}, strange={weird=.9}, alien={weird=1}, glitchy={weird=.8}, surreal={weird=1}, unusual={weird=.8}, normal={weird=-1}, natural={weird=-.8}, realistic={weird=-.8},
}

local function tokens(prompt)
  local out = {}
  for w in tostring(prompt):lower():gsub("[^%w%-]+", " "):gmatch("%S+") do out[#out + 1] = w end
  return out
end

local function fold(w)
  if SYN[w] then return SYN[w] end
  local s = w:gsub("s$", "")
  if SYN[s] then return SYN[s] end
  s = w:gsub("ing$", "")
  if SYN[s] then return SYN[s] end
  s = w:gsub("ed$", "")
  if SYN[s] then return SYN[s] end
  return nil
end

function E.analyse(prompt)
  local words, tags, mac = tokens(prompt), {}, { size = 0, bright = 0, wet = 0, dirt = 0, len = 0, amt = 0, weird = 0 }
  for _, w in ipairs(words) do
    local t = fold(w)
    if t then tags[t] = (tags[t] or 0) + 1 end
    local m = MAC[w] or MAC[w:gsub("s$", "")]
    if m then for k, v in pairs(m) do mac[k] = math.max(-1.5, math.min(1.5, mac[k] + v)) end end
    -- "make"/"process" cues
  end
  return { words = words, tags = tags, mac = mac }
end

----------------------------------------------------------------------------------------------------------------------------------
-- a small seeded random generator, so a seed always gives the same chain
local function rng(seed)
  local s = (seed or 1) % 2147483647; if s <= 0 then s = s + 2147483646 end
  return function() s = (s * 48271) % 2147483647; return s / 2147483647 end
end

----------------------------------------------------------------------------------------------------------------------------------
-- a value in the plugin's own units -> the 0..1 a host wants (what JUCE does for the kit's parameters)
function E.paramInfo(catalog, plug, name)
  local c = catalog[plug]; if not c then return nil end
  for i, p in ipairs(c.params) do
    if p[1] == name then return { name = p[1], lo = p[2], hi = p[3], step = p[4], def = p[5], skew = p[6], kind = p[7], choices = p[8], index = i } end
  end
  return nil
end

function E.norm(info, v)
  if info.kind == 1 then return v > 0.5 and 1 or 0 end
  if info.kind == 2 then local n = #info.choices; return n > 1 and (v / (n - 1)) or 0 end
  local span = info.hi - info.lo; if span <= 0 then return 0 end
  local p = math.max(0, math.min(1, (v - info.lo) / span))
  if info.skew > info.lo and info.skew < info.hi then
    local sk = math.log(0.5) / math.log((info.skew - info.lo) / span)
    p = p ^ sk
  end
  return p
end

local function choiceIndex(info, v)
  if type(v) == "number" then return math.max(0, math.min(#info.choices - 1, math.floor(v + 0.5))) end
  local want = tostring(v):lower()
  for i, c in ipairs(info.choices) do if c:lower() == want then return i - 1 end end
  for i, c in ipairs(info.choices) do if c:lower():sub(1, #want) == want then return i - 1 end end
  return nil
end

-- one parameter line of a recipe -> a number in the plugin's units (nil when it cannot be understood)
--   { "Name", 40 }            fixed          { "Name", 20, 60 }           anywhere from 20 to 60
--   { "Name", 20, 60, "wet" } the pick leans with the prompt's macro (dry words low, wet words high)
--   { "Name", "Tape" }        a list choice  { "Name", {"Tape","Tube"} }  one of these, at random
function E.resolve(info, spec, mac, rand)
  local a, b, m = spec[2], spec[3], spec[4]
  if info.kind == 2 or type(a) == "string" or (type(a) == "table") then
    if type(a) == "table" then a = a[1 + math.floor(rand() * #a) % #a] end
    return choiceIndex(info, a)
  end
  local v
  if b == nil or type(b) == "string" then v = a; m = b
  else
    local t = rand()
    local lean = (m and mac[m]) or 0
    t = math.max(0, math.min(1, 0.25 + 0.5 * t + 0.4 * lean))
    v = a + (b - a) * t
  end
  if info.kind == 1 then return v > 0.5 and 1 or 0 end
  v = math.max(info.lo, math.min(info.hi, v))
  if info.step >= 1 then v = math.floor(v + 0.5) end
  return v
end

----------------------------------------------------------------------------------------------------------------------------------
-- choosing a recipe: the tags score, the first words count a little more, a tie is broken by the seed
function E.rank(recipes, an, kind, rand)
  local list = {}
  for _, r in ipairs(recipes) do
    if kind == nil or kind == "any" or r.kind == kind then
      local s, hits = 0, {}
      for t, w in pairs(r.tags) do
        local n = an.tags[t]
        if n then s = s + w * (1 + 0.15 * (n - 1)); hits[#hits + 1] = t end
      end
      table.sort(hits)
      list[#list + 1] = { recipe = r, score = s + rand() * 0.05, hits = hits }
    end
  end
  table.sort(list, function(x, y) return x.score > y.score end)
  return list
end

-- build a chain: options { seed, kind = "make"|"fx"|"any", installed = function (plug) -> bool, catalog }
function E.build(prompt, recipes, catalog, opts)
  opts = opts or {}
  local seed = opts.seed or 1
  local rand = rng(seed)
  local an = E.analyse(prompt)
  local list = E.rank(recipes, an, opts.kind, rand)
  if #list == 0 then return nil, "No recipe matches." end
  local top = list[1]
  local why = {}
  if top.score < 0.5 then
    -- nothing matched: take a recipe at random, from the best few of the right kind, and say so
    local pick = list[1 + math.floor(rand() * math.min(5, #list)) % math.min(5, #list)]
    top = pick; why[#why + 1] = "Nothing in the prompt matched a recipe's words, so this is a pick from the library: try words like epic, ui, magic, creature, impact, glitch, retro, horror."
  else
    why[#why + 1] = ("Recipe: %s (matched %s)."):format(top.recipe.name, table.concat(top.hits, ", "))
  end
  local r = top.recipe
  local installed = opts.installed or function() return true end

  -- the slots: required ones always, optional ones by chance, then a second recipe may lend one effect
  local slots = {}
  for _, s in ipairs(r.slots) do slots[#slots + 1] = { spec = s, opt = s.opt } end
  local second = nil
  for i = 2, #list do if list[i].recipe.kind == r.kind and list[i].score >= 0.6 * top.score and list[i].score > 0.5 and list[i].recipe ~= r then second = list[i]; break end end

  local chain, used = {}, {}
  local function add(slot, extra)
    local plug = slot.plug
    if not installed(plug) then
      for _, alt in ipairs(slot.alt or {}) do if installed(alt) and not used[alt] then plug = alt; break end end
      if not installed(plug) then why[#why + 1] = ("%s is not installed, left out."):format(slot.plug); return false end
    end
    if used[plug] then return false end
    used[plug] = true
    local item = { plug = plug, params = {}, midi = slot.midi, role = slot.role, note = slot.note, lend = extra }
    for _, p in ipairs(slot.set or {}) do
      local info = E.paramInfo(catalog, plug, p[1])
      if info then
        local v = E.resolve(info, p, an.mac, rand)
        if v ~= nil then item.params[#item.params + 1] = { name = p[1], value = v, norm = E.norm(info, v), info = info } end
      elseif catalog[plug] then
        why[#why + 1] = ("(%s has no parameter called %s)"):format(plug, p[1])
      else
        item.params[#item.params + 1] = { name = p[1], value = p[2], fuzzy = true, raw = (type(p[3]) == "number") and (p[2] + (p[3] - p[2]) * rand()) or p[2] }
      end
    end
    chain[#chain + 1] = item
    return true
  end

  -- required and (by chance) optional slots, keeping the length between 3 and 7
  local maxLen, minLen = 7, 3
  local optIdx = {}
  for i, s in ipairs(slots) do if s.opt then optIdx[#optIdx + 1] = i end end
  local req = #slots - #optIdx
  local want = math.max(minLen, math.min(maxLen, req + math.floor(rand() * (#optIdx + 1))))
  local nOpt = math.max(0, math.min(#optIdx, want - req))
  local keep = {}
  for i, s in ipairs(slots) do if not s.opt then keep[i] = true end end
  local pool = {}; for _, i in ipairs(optIdx) do pool[#pool + 1] = i end
  for _ = 1, nOpt do
    local k = 1 + math.floor(rand() * #pool) % #pool
    keep[pool[k]] = true; table.remove(pool, k)
  end
  for i, s in ipairs(slots) do
    if keep[i] then add(s.spec) end
  end
  -- a second recipe lends one of its non-source slots when there is room
  if second and #chain < maxLen then
    local lendable = {}
    for _, s in ipairs(second.recipe.slots) do if s.role ~= "source" and not used[s.plug] then lendable[#lendable + 1] = s end end
    if #lendable > 0 and rand() < 0.7 then
      local s = lendable[1 + math.floor(rand() * #lendable) % #lendable]
      local before = #chain
      -- the lent effect goes in before the last (finishing) plugin
      if add(s, second.recipe.name) then
        local item = table.remove(chain)
        table.insert(chain, math.max(1, #chain), item)
        why[#why + 1] = ("%s lends %s."):format(second.recipe.name, item.plug)
      end
    end
  end
  -- never fewer than 3: fill from the recipe's own spares, then from a general finishing set
  local spare = r.fill or { "Vessel", "Warden", "Crema", "Vault", "Anvil" }
  for _, p in ipairs(spare) do
    if #chain >= minLen then break end
    local slot = (r.spares and r.spares[p]) or { plug = p, set = {} }
    add(slot)
  end
  if #chain < minLen then return nil, "Fewer than three of the plugins this recipe needs are installed." end
  while #chain > maxLen do table.remove(chain, #chain - 1) end
  return { recipe = r, chain = chain, why = why, analysis = an, seed = seed, kind = r.kind, midi = r.midi }
end

-- checking the recipe book against the catalog (used by the test)
function E.validate(recipes, catalog)
  local errs = {}
  local function err(f, ...) errs[#errs + 1] = f:format(...) end
  local ids = {}
  for _, r in ipairs(recipes) do
    if ids[r.id] then err("duplicate recipe id %s", r.id) end; ids[r.id] = true
    if r.kind ~= "make" and r.kind ~= "fx" then err("%s: kind must be make or fx", r.id) end
    local req, tot, seen = 0, #r.slots, {}
    for i, s in ipairs(r.slots) do
      if not s.opt then req = req + 1 end
      if seen[s.plug] then err("%s: %s twice", r.id, s.plug) end; seen[s.plug] = true
      local c = catalog[s.plug]
      if not c and not (s.plug == "ReaSynth") then err("%s: %s is not in the catalog", r.id, s.plug) end
      for _, p in ipairs(s.set or {}) do
        if c then
          local info = E.paramInfo(catalog, s.plug, p[1])
          if not info then err("%s: %s has no parameter %s", r.id, s.plug, p[1])
          else
            local vals = {}
            local a = p[2]
            if type(a) == "table" then for _, x in ipairs(a) do vals[#vals + 1] = x end else vals[1] = a end
            if type(p[3]) == "number" then vals[#vals + 1] = p[3] end
            for _, v in ipairs(vals) do
              if info.kind == 2 then
                if choiceIndex(info, v) == nil then err("%s: %s %s has no choice %s", r.id, s.plug, p[1], tostring(v)) end
              elseif type(v) ~= "number" then err("%s: %s %s should be a number", r.id, s.plug, p[1])
              elseif v < info.lo - 1e-6 or v > info.hi + 1e-6 then err("%s: %s %s = %g is outside %g..%g", r.id, s.plug, p[1], v, info.lo, info.hi) end
            end
          end
        end
      end
    end
    if tot < 3 then err("%s: only %d plugins", r.id, tot) end
    if tot > 9 then err("%s: %d slots is too many", r.id, tot) end
    if req < 3 and tot < 4 then err("%s: needs at least 3 required slots (has %d)", r.id, req) end
    if r.kind == "make" and (not r.slots[1] or r.slots[1].role ~= "source") then err("%s: a make recipe starts with a source", r.id) end
    if r.kind == "make" and not r.midi then err("%s: a make recipe needs midi", r.id) end
    if not next(r.tags or {}) then err("%s: no tags", r.id) end
  end
  return errs
end

E.choiceIndex = choiceIndex
return E
