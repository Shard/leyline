-- Tells a client who is near: it asks with a table, and gets one back.
on("client", function(player, what)
  -- Clients can send anything, so look before you use it.
  if type(what) ~= "table" or type(what.yards) ~= "number" then return end
  local list = {}
  for _, other in ipairs(world.players(player, math.min(what.yards, 100))) do
    list[#list + 1] = { name = world.name(other), level = world.level(other), hurt = world.health(other) < world.max_health(other) }
  end
  world.send(player, { yards = what.yards, players = list })
end)
