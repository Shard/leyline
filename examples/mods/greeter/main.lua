-- Greets everyone who comes in, and knows how often they came.
on("login", function(player, name)
  state.visits = state.visits or {}
  state.visits[name] = (state.visits[name] or 0) + 1
  world.say(player, "Hello " .. name .. ", this is visit " .. state.visits[name] .. ".")
end)

on("level", function(player, level)
  world.announce(world.name(player) .. " has reached level " .. level .. "!")
end)
