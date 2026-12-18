-- Audio Summoner Conjurer: puts a plan from the engine into REAPER (adds the plugins one after another, sets every parameter, plays a few notes into a
-- source). The REAPER API table is passed in, so tools/reaper/test_engine.lua can run this against a fake one.
local H = {}

local function lower(s) return tostring(s):lower() end

-- the installed plugins, as one lowercase string per plugin (nil when this REAPER cannot list them)
function H.installedNames(r)
  if not r.EnumInstalledFX then return nil end
  local names, i = {}, 0
  while true do
    local ok, name = r.EnumInstalledFX(i)
    if not ok then break end
    names[#names + 1] = lower(name); i = i + 1
  end
  return names
end

function H.isInstalled(names, hostName)
  if names == nil then return true end
  local want = lower(hostName)
  for _, n in ipairs(names) do if n:find(want, 1, true) then return true end end
  return false
end

-- a plain-text name for the host: "Vessel - Dynamics" for a plugin of the catalog, the name itself for REAPER's own
function H.hostName(catalog, plug)
  local c = catalog[plug]
  return c and c.host or plug
end

local function paramIndex(r, track, fx, cache, want, fuzzy)
  if not cache.names then
    cache.names = {}
    for i = 0, r.TrackFX_GetNumParams(track, fx) - 1 do
      local _, n = r.TrackFX_GetParamName(track, fx, i, "")
      cache.names[#cache.names + 1] = { i, n, lower(n) }
    end
  end
  for _, p in ipairs(cache.names) do if p[2] == want then return p[1] end end
  local w = lower(want)
  for _, p in ipairs(cache.names) do if p[3] == w then return p[1] end end
  if fuzzy then for _, p in ipairs(cache.names) do if p[3]:find(w, 1, true) then return p[1] end end end
  return nil
end

-- the notes a make recipe plays: { { time, length, pitch, velocity }, ... } and the length of the item
function H.notes(m, rand)
  local count = m.count[1] + math.floor(rand() * (m.count[2] - m.count[1] + 1))
  local pool = {}
  for _, n in ipairs(m.notes) do pool[#pool + 1] = n end
  local chosen = {}
  if m.chord then
    for i = 1, math.min(count, #pool) do chosen[i] = pool[i] end
  else
    for i = 1, count do chosen[i] = pool[1 + math.floor(rand() * #pool) % #pool] end
    if m.rising then table.sort(chosen) end
  end
  local out, t = {}, 0.05
  for i, p in ipairs(chosen) do
    local len = m.len[1] + rand() * (m.len[2] - m.len[1])
    local vel = math.floor(m.vel[1] + rand() * (m.vel[2] - m.vel[1]) + 0.5)
    out[#out + 1] = { t, len, p, vel }
    if m.chord then t = t + m.gap[1] + rand() * (m.gap[2] - m.gap[1]) * 0.2
    else t = t + m.gap[1] + rand() * (m.gap[2] - m.gap[1]) end
  end
  local last = 0
  for _, n in ipairs(out) do last = math.max(last, n[1] + n[2]) end
  return out, last + (m.tail or 3)
end

-- apply(r, plan, catalog, opts) -> report text. opts: { mode = "make"|"fx", seedRand = fn, play = bool }
function H.apply(r, plan, catalog, opts)
  local log = {}
  local function say(s) log[#log + 1] = s end
  r.Undo_BeginBlock()
  r.PreventUIRefresh(1)

  local track
  local pos = r.GetCursorPosition()
  if plan.kind == "fx" then
    local item = r.GetSelectedMediaItem(0, 0)
    if item then track = r.GetMediaItem_Track(item)
    else track = r.GetSelectedTrack(0, 0) end
    if not track then say("No track or sound was selected, so a new track was made: put the sound you want to change on it.") end
  end
  if not track then
    local n = r.CountTracks(0)
    r.InsertTrackAtIndex(n, true)
    track = r.GetTrack(0, n)
    r.GetSetMediaTrackInfo_String(track, "P_NAME", "Conjurer: " .. plan.recipe.name, true)
  end
  r.SetOnlyTrackSelected(track)

  local added = 0
  for i, item in ipairs(plan.chain) do
    local host = H.hostName(catalog, item.plug)
    local fx = r.TrackFX_AddByName(track, host, false, -1)
    if fx < 0 and item.plug ~= host then fx = r.TrackFX_AddByName(track, item.plug, false, -1) end
    if fx < 0 then
      say(("%s could not be added (not found as '%s')."):format(item.plug, host))
    else
      added = added + 1
      local cache = {}
      local missed = 0
      for _, p in ipairs(item.params) do
        local idx = paramIndex(r, track, fx, cache, p.name, p.fuzzy)
        if idx then
          local v = p.norm
          if p.fuzzy then v = math.max(0, math.min(1, p.raw or p.value)) end
          r.TrackFX_SetParamNormalized(track, fx, idx, v)
        else missed = missed + 1 end
      end
      if missed > 0 then say(("%s: %d setting(s) not found in this version."):format(item.plug, missed)) end
    end
  end

  if plan.kind == "make" and plan.midi then
    local rand = opts.rand
    local notes, len = H.notes(plan.midi, rand)
    local it = r.CreateNewMIDIItemInProj(track, pos, pos + len, false)
    local take = r.GetActiveTake(it)
    for _, n in ipairs(notes) do
      local s = r.MIDI_GetPPQPosFromProjTime(take, pos + n[1])
      local e = r.MIDI_GetPPQPosFromProjTime(take, pos + n[1] + n[2])
      r.MIDI_InsertNote(take, false, false, s, e, 0, n[3], n[4], true)
    end
    r.MIDI_Sort(take)
    r.GetSetMediaItemTakeInfo_String(take, "P_NAME", plan.recipe.name, true)
    r.SetEditCurPos(pos, false, false)
  end

  r.PreventUIRefresh(-1)
  r.TrackList_AdjustWindows(false)
  r.UpdateArrange()
  r.Undo_EndBlock("Audio Summoner Conjurer: " .. plan.recipe.name, -1)
  if opts.play and r.GetPlayState() == 0 then r.OnPlayButton() end
  return added, log
end

return H
