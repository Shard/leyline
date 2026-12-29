-- What happens around Old Tom. Who he is, what he sells and what he wants is in things.json.
on("quest_accept", function(player, quest)
  if quest ~= world.number("quest", "quiet") then return end
  local tom = world.creatures(player, 30, "tom")[1]
  if tom then world.speak(tom, "Mind the big one, $n.", "say", player) end
end)

-- The big one comes for whoever hands the quest in.
on("quest_done", function(player, quest)
  if quest ~= world.number("quest", "quiet") then return end
  local at = world.position(player)
  at.x = at.x + 6
  local big = world.spawn("big one", at, 120)
  world.speak(big, "Too quiet!", "yell")
  world.attack(big, player)
end)
