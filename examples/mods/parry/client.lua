-- Shows when a swing is about to land, and sends /parry to the server.
local sign = CreateFrame("Frame", nil, UIParent)
sign:SetPoint("CENTER", 0, 120)
sign:SetWidth(200)
sign:SetHeight(40)
sign.text = sign:CreateFontString(nil, "OVERLAY", "GameFontNormalHuge")
sign.text:SetAllPoints()
sign.text:SetText("Parry!")
sign:Hide()

local left = 0
sign:SetScript("OnUpdate", function(self, passed)
  left = left - passed
  if left <= 0 then self:Hide() end
end)

server.on(function(what)
  if type(what) == "table" and what.lands then left = what.lands sign:Show() end
end)

SLASH_LEYLINEPARRY1 = "/parry"
SlashCmdList.LEYLINEPARRY = function() server.send("parry") end
