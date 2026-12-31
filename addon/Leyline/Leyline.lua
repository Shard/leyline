-- The client's half of Leyline's mods. A mod on the server may carry a file `client.lua`; it is sent
-- here and run, and run anew whenever it changes on the server. Installing this addon is what
-- allows that: such code can do what any addon can, and nothing more.
--
-- Client code has everything addons have, and a table `server`:
--   server.send(what)          to the mod on the server, which hears `on("client", function(player, what) ...)`
--   server.on(function(what))  called for each `world.send(player, what)` of the mod
-- What goes either way is a text, or a table of numbers, texts, booleans and such tables.
-- Frames made with CreateFrame are put away when the code changes, so just make them again.
--
-- What is said between the two: "hello 2" is that this addon is here, and its version. "c" brings code, "s" a text to a
-- mod here and "m" one to a mod there, all at once. "t" brings a value here and "u" one there, in pieces, as `written` has it. What
-- this addon says comes back to it as well, like any whisper to oneself, so the two ways never share a letter.
local PREFIX, WHOLE, PIECE, MOST = "LEY", 230, 180, 16384
local HELLO = "hello 2"
local mods, coming, parts = {}, {}, {}

local function say(name, err) DEFAULT_CHAT_FRAME:AddMessage("|cffff6060Leyline mod " .. name .. ":|r " .. tostring(err)) end
local function tell(text) SendAddonMessage(PREFIX, text, "WHISPER", UnitName("player")) end

-- Values as text; the server has the same in src/mods/letters.blood.
local MARKS = { ["\\"] = "\\\\", ['"'] = '\\"', ["\0"] = "\\0", ["\1"] = "\\1", ["\n"] = "\\n", ["\r"] = "\\r" }
local MARKED = { ["\\"] = "\\", ['"'] = '"', ["0"] = "\0", ["1"] = "\1", n = "\n", r = "\r" }

local function written(v, deep)
  local kind = type(v)
  if kind == "boolean" then return v and "T" or "F" end
  if kind == "string" then return '"' .. v:gsub('[%z\1\n\r"\\]', MARKS) .. '"' end
  if kind == "number" and v - v == 0 then return ("n%.17g;"):format(v) end
  if kind ~= "table" then error("only numbers, texts, booleans and tables of those can be sent, not " .. (kind == "number" and "a number without end" or kind), 0) end
  if deep >= 16 then error("tables can be sent only 16 deep", 0) end
  local out = { "{" }
  for k, x in pairs(v) do
    out[#out + 1] = written(k, deep + 1)
    out[#out + 1] = written(x, deep + 1)
  end
  out[#out + 1] = "}"
  return table.concat(out)
end

local function understood(s, at)
  local first = s:sub(at, at)
  if first == "T" then return true, at + 1 end
  if first == "F" then return false, at + 1 end
  if first == "n" then
    local x, after = s:match("^([^;]*);()", at + 1)
    return tonumber(x), after
  end
  if first == '"' then
    local out = {}
    at = at + 1
    while true do
      local i = s:find('["\\]', at)
      out[#out + 1] = s:sub(at, i - 1)
      if s:sub(i, i) == '"' then return table.concat(out), i + 1 end
      out[#out + 1] = MARKED[s:sub(i + 1, i + 1)]
      at = i + 2
    end
  end
  if first ~= "{" then error("no value") end
  local t = {}
  at = at + 1
  while s:sub(at, at) ~= "}" do
    local k, v
    k, at = understood(s, at)
    v, at = understood(s, at)
    t[k] = v
  end
  return t, at + 1
end

-- Sends a text in as many pieces as it takes, none of which cuts a letter in two.
local function tell_all(name, text)
  if #text > MOST then error("a message to the server holds at most " .. MOST .. " letters, and this has " .. #text, 0) end
  local all, from = {}, 1
  while from <= #text do
    local to = math.min(from + PIECE - 1, #text)
    while to < #text and text:byte(to + 1) >= 128 and text:byte(to + 1) < 192 do to = to - 1 end
    all[#all + 1] = text:sub(from, to)
    from = to + 1
  end
  for i, piece in ipairs(all) do tell("u" .. name .. "\1" .. i .. "/" .. #all .. "\1" .. piece) end
end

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
    send = function(what)
      if type(what) ~= "table" then
        what = tostring(what)
        if #what <= WHOLE then return tell("m" .. name .. "\1" .. what) end
      end
      local ok, why = pcall(function() tell_all(name, written(what, 0)) end)
      if not ok then error(why, 2) end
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
frame:SetScript("OnEvent", function(_, event, prefix, text, way, sender)
  if event == "PLAYER_ENTERING_WORLD" then return tell(HELLO) end
  -- The server speaks as if one whispered to oneself. From anyone else it would be a player who wants their code run here.
  if prefix ~= PREFIX or way ~= "WHISPER" or sender ~= UnitName("player") then return end
  if text == "?" then return tell(HELLO) end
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
  -- So do values.
  name, i, n, piece = text:match("^t([^\1]+)\1(%d+)/(%d+)\1(.*)$")
  if name then
    i, n = tonumber(i), tonumber(n)
    if i == 1 then parts[name] = {} end
    local got = parts[name]
    if not got or #got ~= i - 1 then parts[name] = nil return end
    got[i] = piece
    if i < n then return end
    parts[name] = nil
    local ok, what = pcall(understood, table.concat(got), 1)
    local m = mods[name]
    if ok and m and m.hear then
      local fine, why = pcall(m.hear, what)
      if not fine then say(name, why) end
    end
    return
  end
  local to, line = text:match("^s([^\1]+)\1(.*)$")
  local m = to and mods[to]
  if m and m.hear then
    local ok, why = pcall(m.hear, line)
    if not ok then say(to, why) end
  end
end)
