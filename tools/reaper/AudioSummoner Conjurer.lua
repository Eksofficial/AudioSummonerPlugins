-- @description Audio Summoner Conjurer: describe a sound, get a chain of Audio Summoner plugins
-- @version 1.0.0
-- @author Audio Summoner
-- @about
--   Type what you want ("epic UI sound", "dark creature growl", "tight punchy drums") and the Conjurer builds a chain of 3 to 7 of your installed
--   Audio Summoner plugins on a track, one after another, with settings picked from the recipe that fits your words (a different take every time).
--   It works offline: the words are matched to a recipe book (AudioSummoner/recipes.lua). Needs REAPER 6.x or newer; ReaImGui gives the window
--   (without it a small dialog is used).
--   Install: copy this file and the folder AudioSummoner next to it into REAPER's Scripts folder, then Actions > Show action list > ReaScript: Load.

local sep = package.config:sub(1, 1)
local here = (debug.getinfo(1, "S").source:match("^@(.*[/\\])") or "") .. "AudioSummoner" .. sep
package.path = here .. "?.lua;" .. package.path
local ok, E = pcall(require, "engine")
if not ok then reaper.ShowMessageBox("The folder AudioSummoner must sit next to this script.\n\n" .. tostring(E), "Conjurer", 0); return end
local catalog, recipes, H = require("catalog"), require("recipes"), require("host")

local r = reaper
local state = {
  prompt = "epic UI sound", seed = os.time() % 100000, kind = 0, play = true,   -- kind: 0 any, 1 make a sound, 2 change what is on the track
  plan = nil, status = "Describe a sound, then press Conjure.", installed = H.installedNames(r),
}
local kinds = { [0] = "any", "make", "fx" }

local function conjure(newSeed)
  if newSeed then state.seed = state.seed + 1 + math.floor(math.random() * 97) end
  local plan, err = E.build(state.prompt, recipes, catalog, {
    seed = state.seed, kind = kinds[state.kind],
    installed = function(p) return H.isInstalled(state.installed, H.hostName(catalog, p)) end,
  })
  if not plan then state.status = err or "No chain could be built."; state.plan = nil; return end
  local seedForNotes = state.seed
  local g = 1
  local rand = function() g = (g * 48271 + seedForNotes) % 2147483647; return g / 2147483647 end
  local added, log = H.apply(r, plan, catalog, { rand = rand, play = state.play })
  plan.report = log
  state.plan = plan
  local names = {}
  for _, it in ipairs(plan.chain) do names[#names + 1] = it.plug end
  state.status = ("%s: %s"):format(plan.recipe.name, table.concat(names, " > "))
end

local function undo() r.Main_OnCommand(40029, 0) end   -- Edit: Undo

local function describe(plan)
  local lines = {}
  for _, w in ipairs(plan.why) do lines[#lines + 1] = w end
  lines[#lines + 1] = ""
  for i, it in ipairs(plan.chain) do
    local bits = {}
    for _, p in ipairs(it.params) do
      local v = p.value
      if p.info and p.info.kind == 2 then v = p.info.choices[math.floor(v + 0.5) + 1] or v
      elseif type(v) == "number" then v = (math.abs(v) >= 100) and string.format("%.0f", v) or string.format("%.1f", v) end
      bits[#bits + 1] = p.name .. " " .. tostring(v)
      if #bits >= 6 then break end
    end
    lines[#lines + 1] = ("%d. %s%s"):format(i, it.plug, it.lend and ("  (from " .. it.lend .. ")") or "")
    lines[#lines + 1] = "     " .. table.concat(bits, ", ")
  end
  for _, l in ipairs(plan.report or {}) do lines[#lines + 1] = "! " .. l end
  return table.concat(lines, "\n")
end

----------------------------------------------------------------------------------------------------------------------------------
if r.ImGui_CreateContext then
  local ctx = r.ImGui_CreateContext("Audio Summoner Conjurer")
  local first = true
  local function loop()
    if first then r.ImGui_SetNextWindowSize(ctx, 560, 520, r.ImGui_Cond_FirstUseEver()); first = false end
    local visible, open = r.ImGui_Begin(ctx, "Audio Summoner Conjurer", true)
    if visible then
      r.ImGui_Text(ctx, "Describe the sound")
      r.ImGui_SetNextItemWidth(ctx, -1)
      local changed, text = r.ImGui_InputText(ctx, "##prompt", state.prompt)
      if changed then state.prompt = text end
      local enter = r.ImGui_IsItemDeactivatedAfterEdit and r.ImGui_IsItemDeactivatedAfterEdit(ctx)
      if r.ImGui_RadioButton(ctx, "Best match", state.kind == 0) then state.kind = 0 end
      r.ImGui_SameLine(ctx)
      if r.ImGui_RadioButton(ctx, "Make a new sound", state.kind == 1) then state.kind = 1 end
      r.ImGui_SameLine(ctx)
      if r.ImGui_RadioButton(ctx, "Change the selected sound", state.kind == 2) then state.kind = 2 end
      local _, p = r.ImGui_Checkbox(ctx, "Play it", state.play); state.play = p
      if r.ImGui_Button(ctx, "Conjure") or enter then conjure(false) end
      r.ImGui_SameLine(ctx)
      if r.ImGui_Button(ctx, "Another take") then undo(); conjure(true) end
      r.ImGui_SameLine(ctx)
      if r.ImGui_Button(ctx, "Undo") then undo(); state.plan = nil; state.status = "Undone." end
      r.ImGui_Separator(ctx)
      r.ImGui_TextWrapped(ctx, state.status)
      if state.plan then
        r.ImGui_Separator(ctx)
        r.ImGui_TextWrapped(ctx, describe(state.plan))
      end
      r.ImGui_End(ctx)
    end
    if open then r.defer(loop) end
  end
  r.defer(loop)
else
  -- no ReaImGui: a plain dialog
  local again = true
  while again do
    local okIn, vals = r.GetUserInputs("Audio Summoner Conjurer", 1, "Describe the sound,extrawidth=300", state.prompt)
    if not okIn then break end
    state.prompt = vals
    conjure(false)
    local msg = state.status .. (state.plan and ("\n\n" .. describe(state.plan)) or "") .. "\n\nAnother take?"
    again = r.ShowMessageBox(msg, "Conjurer", 4) == 6
    if again then undo(); conjure(true); r.ShowMessageBox(state.status, "Conjurer", 0); again = false end
  end
end
