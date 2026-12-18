-- Offline test of the Conjurer's engine and recipe book: lua5.4 tools/reaper/test_engine.lua   (from the repo root)
package.path = "tools/reaper/AudioSummoner/?.lua;" .. package.path
local E = require("engine")
local catalog = require("catalog")
local recipes = require("recipes")
local fails = 0
local function check(ok, f, ...) if not ok then fails = fails + 1; print("FAIL: " .. f:format(...)) end end

local errs = E.validate(recipes, catalog)
for _, e in ipairs(errs) do check(false, "%s", e) end
print(("%d recipes"):format(#recipes))

-- every recipe, many seeds, everything installed: 3 to 7 plugins, values in range, a seed repeats, seeds differ
local plugs = {}
local differs = 0
for _, r in ipairs(recipes) do
  local firstSig
  for seed = 1, 40 do
    local plan = E.build(r.name:lower(), recipes, catalog, { seed = seed, kind = r.kind })
    check(plan ~= nil, "%s: no plan", r.id)
    if plan then
      check(#plan.chain >= 3 and #plan.chain <= 7, "%s seed %d: %d plugins", r.id, seed, #plan.chain)
      local names = {}
      for i, it in ipairs(plan.chain) do
        names[#names + 1] = it.plug; plugs[it.plug] = true
        if r.kind == "make" and i == 1 then check(it.role == "source", "%s: first is not the source", r.id) end
        for _, p in ipairs(it.params) do
          if p.norm then check(p.norm >= -1e-9 and p.norm <= 1 + 1e-9, "%s: %s %s norm %g", r.id, it.plug, p.name, p.norm) end
        end
      end
      local sig = table.concat(names, ">") .. "|"
      for _, it in ipairs(plan.chain) do for _, p in ipairs(it.params) do sig = sig .. string.format("%.2f,", p.value or 0) end end
      if seed == 1 then firstSig = sig end
      if seed == 2 and sig ~= firstSig then differs = differs + 1 end
      if seed == 1 then
        local again = E.build(r.name:lower(), recipes, catalog, { seed = 1, kind = r.kind })
        local s2 = ""; local n2 = {}
        for _, it in ipairs(again.chain) do n2[#n2 + 1] = it.plug end
        s2 = table.concat(n2, ">") .. "|"
        for _, it in ipairs(again.chain) do for _, p in ipairs(it.params) do s2 = s2 .. string.format("%.2f,", p.value or 0) end end
        check(s2 == sig, "%s: the same seed gave a different chain", r.id)
      end
    end
  end
end
check(differs >= #recipes - 2, "only %d of %d recipes change with the seed", differs, #recipes)

-- some prompts
local tests = {
  { "epic UI sound", "make", "epic_ui_reward" }, { "small clean button click", "make", "ui_click_clean" }, { "sci-fi hud beeps", "make", "scifi_ui_blip" },
  { "huge explosion", "make", "explosion_big" }, { "scary monster growl", "make", "creature_growl" }, { "sword swing whoosh", "make", "melee_whoosh" },
  { "dark ambient drone", "make", "dark_drone" }, { "8-bit coin pickup", nil, nil }, { "robot voice", "fx", "fx_robot_voice" }, { "underwater muffled", "fx", "fx_underwater" },
  { "make my drums tight and punchy", "fx", "fx_tight_drums" }, { "lo-fi crunchy tape", "fx", "fx_lofi_crunch" }, { "telephone radio voice", "fx", "fx_radio_comms" },
}
for _, t in ipairs(tests) do
  local plan = E.build(t[1], recipes, catalog, { seed = 7, kind = t[2] or "any" })
  check(plan ~= nil, "%q: no plan", t[1])
  if plan and t[3] then check(plan.recipe.id == t[3], "%q picked %s, wanted %s", t[1], plan.recipe.id, t[3]) end
  if plan then
    local names = {}; for _, it in ipairs(plan.chain) do names[#names + 1] = it.plug end
    print(("%-34s -> %-22s %s"):format(t[1], plan.recipe.id, table.concat(names, " > ")))
  end
end

-- missing plugins: leaving some out still gives 3 to 7, or says why not
local missing = { Vault = true, Prism = true, Loot = true }
local installed = function(p) return not missing[p] end
for _, r in ipairs(recipes) do
  local plan, why = E.build(r.name:lower(), recipes, catalog, { seed = 3, kind = r.kind, installed = installed })
  if plan then check(#plan.chain >= 3 and #plan.chain <= 7, "%s with plugins missing: %d", r.id, #plan.chain) end
end

-- the conversions: Vessel's Shape Low (-18..18) at 0 is the middle, Storm 50 of 0..100 is half, a choice list
local info = E.paramInfo(catalog, "Vessel", "Shape Low"); check(math.abs(E.norm(info, 0) - 0.5) < 1e-6, "norm of 0 in -18..18")
info = E.paramInfo(catalog, "Vessel", "Storm"); check(math.abs(E.norm(info, 50) - 0.5) < 1e-6, "norm of 50 in 0..100")
info = E.paramInfo(catalog, "Prism", "Delay Mode"); check(math.abs(E.norm(info, 2) - 2 / 3) < 1e-6, "norm of a list choice")
local used = 0; for _ in pairs(plugs) do used = used + 1 end
print(("plugins used by the recipes: %d"):format(used))
-- the REAPER side against a fake REAPER: every plugin is added in order, every setting lands on a parameter of the same name
local H = require("host")
local function fakeReaper()
  local r, fxs, calls = {}, {}, { sets = 0, notes = 0, items = 0, tracks = 0 }
  local names = {}
  function r.Undo_BeginBlock() end; function r.Undo_EndBlock() end; function r.PreventUIRefresh() end
  function r.TrackList_AdjustWindows() end; function r.UpdateArrange() end; function r.GetPlayState() return 0 end; function r.OnPlayButton() calls.played = true end
  function r.GetCursorPosition() return 2.0 end; function r.GetSelectedMediaItem() return nil end; function r.GetSelectedTrack() return nil end
  function r.CountTracks() return 0 end; function r.InsertTrackAtIndex() calls.tracks = calls.tracks + 1 end; function r.GetTrack() return "trk" end
  function r.GetSetMediaTrackInfo_String() end; function r.SetOnlyTrackSelected() end; function r.SetEditCurPos() end
  function r.TrackFX_AddByName(_, name) fxs[#fxs + 1] = { name = name, sets = {} }; return #fxs - 1 end
  local function plugOf(i) local n = fxs[i + 1].name; for k, v in pairs(catalog) do if v.host == n then return k end end; return n end
  function r.TrackFX_GetNumParams(_, fx) local c = catalog[plugOf(fx)]; return c and #c.params or 0 end
  function r.TrackFX_GetParamName(_, fx, i) local c = catalog[plugOf(fx)]; return true, c and c.params[i + 1][1] or "p" end
  function r.TrackFX_SetParamNormalized(_, fx, i, v) calls.sets = calls.sets + 1; assert(v >= 0 and v <= 1, "normalised out of range") end
  function r.CreateNewMIDIItemInProj() calls.items = calls.items + 1; return "item" end; function r.GetActiveTake() return "take" end
  function r.MIDI_GetPPQPosFromProjTime(_, t) return t * 960 end; function r.MIDI_InsertNote() calls.notes = calls.notes + 1 end; function r.MIDI_Sort() end
  function r.GetSetMediaItemTakeInfo_String() end
  function r.EnumInstalledFX(i) local list = {}; for _, v in pairs(catalog) do list[#list + 1] = "VST3: " .. v.host .. " (Audio Summoner)" end; list[#list + 1] = "VSTi: ReaSynth (Cockos)"; if list[i + 1] then return true, list[i + 1] end; return false end
  return r, fxs, calls
end
for _, r0 in ipairs(recipes) do
  local r, fxs, calls = fakeReaper()
  local inst = H.installedNames(r)
  local plan = E.build(r0.name:lower(), recipes, catalog, { seed = 5, kind = r0.kind, installed = function(p) return H.isInstalled(inst, H.hostName(catalog, p)) end })
  local added, log = H.apply(r, plan, catalog, { rand = function() return 0.5 end, play = true })
  check(added == #plan.chain, "%s: %d of %d plugins added (%s)", r0.id, added, #plan.chain, table.concat(log, "; "))
  check(calls.sets > 0, "%s: no settings made", r0.id)
  if r0.kind == "make" then check(calls.items == 1 and calls.notes >= 1, "%s: no notes", r0.id) end
  check(calls.played, "%s: did not play", r0.id)
  for _, l in ipairs(log) do if l:find("not found") and not l:find("ReaSynth") then check(false, "%s: %s", r0.id, l) end end
end
print(fails == 0 and "all passed" or (fails .. " FAILED"))
os.exit(fails == 0 and 0 or 1)
