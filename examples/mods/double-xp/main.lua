-- Twice the experience for every kill.
on("start", function() world.set_rate("xp", 2) end)
on("login", function(player) world.say(player, "Kills are worth double here.") end)
