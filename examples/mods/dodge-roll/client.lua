-- Two quick taps on a strafe key, or on walking backwards, ask the server for a roll.
local WITHIN = 0.28
local last, at = nil, 0

-- A hook stays for as long as the game runs, so it is made once and always calls the newest code.
_G.LeylineRoll = function(way)
  local now = GetTime()
  if last == way and now - at < WITHIN then server.send(way) last = nil else last, at = way, now end
end
if not _G.LeylineRollHooked then
  _G.LeylineRollHooked = true
  hooksecurefunc("StrafeLeftStart", function() LeylineRoll("left") end)
  hooksecurefunc("StrafeRightStart", function() LeylineRoll("right") end)
  hooksecurefunc("MoveBackwardStart", function() LeylineRoll("back") end)
end
