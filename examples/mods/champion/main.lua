-- Type .champion, and one comes who talks, fights whoever asks for it, and gives up in time.
local KIND, HEALTH = 448, 800   -- Hogger, or any other creature of the tables
local FRIEND, RIVAL = 35, 7     -- factions: one that nobody fights, and one that players may

local champion   -- the last who was called; he goes when this file changes

on("command", function(player, name)
  if name ~= "champion" then return end
  if champion then world.despawn(champion) end
  local at = world.position(player)
  at.x = at.x + 5
  champion = world.spawn(KIND, at, 600)
  world.set_faction(champion, FRIEND)
  world.set_max_health(champion, HEALTH)
  world.talks(champion, true)
  world.speak(champion, "Who dares?", "yell")
end)

on("talk", function(player, him)
  world.menu(player, him, "You look strong, $N. Shall we?", { "Fight me!", "Not today." })
end)

on("pick", function(player, him, line)
  if line ~= 1 then return end
  world.set_faction(him, RIVAL)
  world.attack(him, player)
end)

on("second", function()
  if champion and world.fights(champion) and world.health(champion) < HEALTH * 0.3 then
    world.speak(champion, "Enough! You win.")
    for _, player in ipairs(world.players(champion, 20)) do world.give_money(player, 500) end
    world.calm(champion)
  end
end)

-- Also when the other one ran or fell.
on("creature_calm", function(him) world.set_faction(him, FRIEND) end)
