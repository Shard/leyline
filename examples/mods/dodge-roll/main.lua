-- Tap a strafe key twice to leap that way; for a moment nothing hits you.
-- Change these while you play.
local SPEED, UP = 18, 3.5      -- yards a second, sideways and upwards
local SAFE, REST = 0.5, 1.5    -- seconds untouchable, and before the next roll

local ready = {}

on("client", function(player, way)
  if way ~= "left" and way ~= "right" and way ~= "back" then return end
  local now = world.clock()
  if now < (ready[player] or 0) then return end
  ready[player] = now + REST
  world.push(player, way, SPEED, UP)
  world.spare(player, SAFE)
end)
