-- You don't die at once: you go down, and whoever stands beside you can help you up in time.
-- Type .up beside a friend who is down, or .giveup when it is you.
local LASTS, REACH = 20, 5   -- seconds, yards
local DEAD = 65              -- the emote of one who lies dead

local down = {}

local function rises(player)
  down[player] = nil
  world.stun(player, 0)
  world.peace(player, 0)
  world.emote(player, 0)
  world.rule(player, "no_regen", false)
end

-- These last until they log out or this file changes, so both have to ask for it.
on("login", function(player) world.rule(player, "undying", true) end)
on("start", function() for _, player in ipairs(world.players()) do world.rule(player, "undying", true) end end)
on("logout", function(player) down[player] = nil end)

on("brink", function(player, by)
  down[player] = { till = world.clock() + LASTS, by = by }
  world.peace(player, LASTS + 1)
  world.spare(player, LASTS + 1)
  world.stun(player, LASTS + 1)
  world.emote(player, DEAD, LASTS + 1)
  world.rule(player, "no_regen", true)
  world.say(player, "You are down. A friend beside you can type .up within " .. LASTS .. " seconds.")
end)

on("second", function(now)
  for player, how in pairs(down) do
    if now >= how.till then rises(player) world.kill(player, how.by) end
  end
end)

on("command", function(player, name)
  if name == "giveup" and down[player] then
    local by = down[player].by
    rises(player)
    world.kill(player, by)
  elseif name == "up" and not down[player] then
    for _, friend in ipairs(world.players(player, REACH)) do
      if down[friend] then
        rises(friend)
        world.spare(friend, 3)
        world.heal(friend, world.max_health(friend) / 3)
        -- Kept with the character, for as long as there is one.
        local helped = (world.recall(player, "helped") or 0) + 1
        world.remember(player, "helped", helped)
        world.say(player, "You help " .. world.name(friend) .. " up. That makes " .. helped .. ".")
      end
    end
  end
end)
