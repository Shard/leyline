-- Parry a creature's swing just before it lands: it does nothing, and you strike back.
-- Type .parry, or with the addon /parry, which you can put in a macro and on a key.
-- Change these while you play.
local LEAD = 0.8                 -- seconds from when you see it coming until it lands
local HOLDS, REST = 0.4, 1.2     -- seconds that a parry holds, and before you can try again
local BACK = { times = 0.5, stun = 1 }

local coming = {}   -- by player and number: when a swing lands, and true once it is parried
local ready = {}    -- when they may parry again

local function begins(player)
  coming[player] = {}
  world.foresee(player, { lead = LEAD })
end

-- Being warned lasts until they log out or this file changes, so both have to ask for it.
on("login", begins)
on("start", function() for _, player in ipairs(world.players()) do begins(player) end end)
on("logout", function(player) coming[player], ready[player] = nil, nil end)

on("blow", function(player, creature, blow)
  if blow.shape ~= "swing" then return end
  coming[player][blow.id] = world.clock() + blow.seconds
  world.send(player, { lands = blow.seconds })
end)

local function parries(player)
  local now = world.clock()
  if not coming[player] or now < (ready[player] or 0) then return end
  ready[player] = now + REST
  -- A swing stays here for a moment after it was due, so whoever has a slow connection isn't late.
  for id, lands in pairs(coming[player]) do
    if lands ~= true and lands <= now + HOLDS then
      coming[player][id] = true
      world.answer(id, "miss")
    end
  end
end

on("command", function(player, name) if name == "parry" then parries(player) end end)
on("client", function(player, what) if what == "parry" then parries(player) end end)

on("blow_over", function(player, creature, id, why)
  if not coming[player] then return end
  if why == "missed" and coming[player][id] == true then world.strike(player, creature, BACK) end
  coming[player][id] = nil
end)
