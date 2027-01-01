-- Anna stands before a wolf that has just begun to swing at her.
local function fight()
  local anna = test.player("Anna", { level = 10 })
  local place = { map = 0, x = -8949.95, y = -132.49, z = 83.53 }
  world.teleport(anna, place)
  test.wait(1)
  place.x = place.x + 2
  local wolf = world.spawn(299, place)
  world.set_max_health(wolf, 5000)
  world.attack(wolf, anna)
  for _ = 1, 100 do
    test.wait(0.05)
    local told = test.sent(anna)
    if #told > 0 then return anna, wolf, told[1].lands end
  end
  error("no swing was announced")
end

test("a swing that is parried does nothing, and is answered", function()
  local anna, wolf, lands = fight()
  local whole = world.health(anna)
  test.wait(lands - 0.2)
  test.type(anna, ".parry")
  assert(world.health(wolf) == 5000, "she strikes back before it landed")
  test.wait(0.4)
  assert(world.health(anna) == whole, "it hurt her")
  assert(world.health(wolf) < 5000, "she didn't strike back")
end)

test("her client may ask for it as well, and a little late", function()
  local anna, wolf, lands = fight()
  local whole = world.health(anna)
  test.wait(lands + 0.1)
  test.client(anna, "parry")
  test.wait(0.1)
  assert(world.health(anna) == whole, "it hurt her")
  assert(world.health(wolf) < 5000, "she didn't strike back")
end)

test("too early is no parry, and then it has to wait", function()
  local anna, wolf, lands = fight()
  test.type(anna, ".parry")
  test.wait(lands - 0.1)
  test.type(anna, ".parry")
  test.wait(0.4)
  assert(world.health(wolf) == 5000, "she struck back")
end)
