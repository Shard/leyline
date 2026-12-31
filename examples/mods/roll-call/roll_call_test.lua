test("a client asks and gets a list", function()
  local anna = test.player("Anna")
  local names = { "Bert", "Cara", "Dirk", "Emma", "Finn", "Gina", "Hugo", "Ines" }
  for _, name in ipairs(names) do world.teleport(test.player(name), world.position(anna)) end
  test.wait(1)
  test.client(anna, { yards = 20 })
  local all = test.sent(anna)
  assert(#all == 1 and all[1].yards == 20 and #all[1].players == #names + 1, "one table with all of them")
  assert(type(all[1].players[1].name) == "string" and all[1].players[1].level == 1 and all[1].players[1].hurt == false)
end)

test("nonsense from a client gets nothing", function()
  local anna = test.player("Anna")
  for _, what in ipairs({ "yards", { yards = "many" }, {}, ("x"):rep(5000) }) do test.client(anna, what) end
  assert(#test.sent(anna) == 0)
end)
