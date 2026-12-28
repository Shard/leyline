-- The window. Change it while the game runs: colours, words, place.
local box = CreateFrame("Frame", nil, UIParent)
box:SetWidth(170) box:SetHeight(110)
box:SetPoint("RIGHT", UIParent, "RIGHT", -30, 60)
box:SetBackdrop({ bgFile = "Interface\\Tooltips\\UI-Tooltip-Background", edgeFile = "Interface\\Tooltips\\UI-Tooltip-Border", edgeSize = 12, insets = { left = 3, right = 3, top = 3, bottom = 3 } })
box:SetBackdropColor(0, 0, 0, 0.7)

local title = box:CreateFontString(nil, "OVERLAY", "GameFontNormal")
title:SetPoint("TOP", 0, -8) title:SetText("Kill race")
local list = box:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
list:SetPoint("TOPLEFT", 12, -26) list:SetJustifyH("LEFT")

local reset = CreateFrame("Button", nil, box, "UIPanelButtonTemplate")
reset:SetWidth(60) reset:SetHeight(18) reset:SetPoint("BOTTOM", 0, 6) reset:SetText("Again")
reset:SetScript("OnClick", function() server.send("reset") end)

server.on(function(text) list:SetText(text) end)
server.send("list")
