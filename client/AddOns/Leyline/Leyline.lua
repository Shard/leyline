-- The client's half of Leyline's mods. A mod on the server may carry a file `client.lua`; it is sent
-- here and run, and run anew whenever it changes on the server. Installing this addon is what
-- allows that: such code can do what any addon can, and nothing more.
--
-- Client code has everything addons have, and a table `server`:
--   server.send(text)          to the mod on the server, which hears `on("client", function(player, text) ...)`
--   server.on(function(text))  called for each `world.send(player, text)` of the mod
-- Frames made with CreateFrame are put away when the code changes, so just make them again.
local PREFIX, PIECE = "LEY", 230
local mods, coming = {}, {}

local function say(name, err) DEFAULT_CHAT_FRAME:AddMessage("|cffff6060Leyline mod " .. name .. ":|r " .. tostring(err)) end
local function tell(text) SendAddonMessage(PREFIX, text, "WHISPER", UnitName("player")) end

local function stop(name)
  local m = mods[name]
  if not m then return end
  mods[name] = nil
  for _, f in ipairs(m.frames) do
    f:UnregisterAllEvents()
    f:SetScript("OnUpdate", nil)
    f:Hide()
  end
end

local function run(name, code)
  if code == "" then return stop(name) end
  local f, err = loadstring(code, "=" .. name)
  if not f then return say(name, err .. "; the old version runs on") end
  stop(name)
  local m = { frames = {} }
  local env = setmetatable({}, { __index = _G })
  env.CreateFrame = function(...)
    local f = CreateFrame(...)
    m.frames[#m.frames + 1] = f
    return f
  end
  env.server = {
    send = function(text)
      text = tostring(text)
      if #text > PIECE then error("a message to the server holds at most " .. PIECE .. " letters", 2) end
      tell("m" .. name .. "\1" .. text)
    end,
    on = function(f) m.hear = f end,
  }
  setfenv(f, env)
  mods[name] = m
  local ok, why = pcall(f)
  if not ok then stop(name) say(name, why) end
end

local frame = CreateFrame("Frame")
frame:RegisterEvent("PLAYER_ENTERING_WORLD")
frame:RegisterEvent("CHAT_MSG_ADDON")
frame:SetScript("OnEvent", function(_, event, prefix, text)
  if event == "PLAYER_ENTERING_WORLD" then return tell("hello 1") end
  if prefix ~= PREFIX then return end
  if text == "?" then return tell("hello 1") end
  -- Code comes in pieces: which mod, which piece of how many.
  local name, i, n, piece = text:match("^c([^\1]+)\1(%d+)/(%d+)\1(.*)$")
  if name then
    i, n = tonumber(i), tonumber(n)
    if i == 1 then coming[name] = {} end
    local got = coming[name]
    if not got or #got ~= i - 1 then coming[name] = nil return end
    got[i] = piece
    if i == n then coming[name] = nil run(name, table.concat(got)) end
    return
  end
  local to, line = text:match("^s([^\1]+)\1(.*)$")
  local m = to and mods[to]
  if m and m.hear then
    local ok, why = pcall(m.hear, line)
    if not ok then say(to, why) end
  end
end)
