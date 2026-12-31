-- /near or /near 50 lists who is around you.
SLASH_LEYLINENEAR1 = "/near"
SlashCmdList.LEYLINENEAR = function(text) server.send({ yards = tonumber(text) or 30 }) end

server.on(function(what)
  print(#what.players .. " within " .. what.yards .. " yards:")
  for _, p in ipairs(what.players) do print("  " .. p.name .. ", level " .. p.level .. (p.hurt and ", hurt" or "")) end
end)
