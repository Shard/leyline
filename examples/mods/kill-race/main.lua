-- Counts everyone's kills and shows them in a window that client.lua draws.
state.kills = state.kills or {}

local function board()
  local names = {}
  for name in pairs(state.kills) do names[#names + 1] = name end
  table.sort(names, function(a, b) return state.kills[a] > state.kills[b] end)
  local lines = {}
  for i = 1, math.min(#names, 5) do lines[i] = i .. ". " .. names[i] .. "  " .. state.kills[names[i]] end
  return table.concat(lines, "\n")
end

local function show()
  for _, player in ipairs(world.players()) do world.send(player, board()) end
end

on("kill", function(player)
  local name = world.name(player)
  state.kills[name] = (state.kills[name] or 0) + 1
  show()
end)

-- The window asks for the list when it opens, and may start the race again.
on("client", function(player, text)
  if text == "reset" then state.kills = {} show() end
  if text == "list" then world.send(player, board()) end
end)
