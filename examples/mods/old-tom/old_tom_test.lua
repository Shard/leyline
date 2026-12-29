-- By the abbey, where Tom sits.
local HERE = { map = 0, x = -8904, y = -163, z = 81.9 }

test("Tom's quest ends with a visitor", function()
  local anna = test.player("Anna", { level = 5 })
  world.teleport(anna, HERE)
  test.wait(2)
  local tom = world.creatures(anna, 20, "tom")[1]
  assert(tom, "Tom isn't there")

  test.take_quest(anna, tom, "quiet")
  assert(test.heard(anna):find("Mind the big one, Anna.", 1, true))
  for _ = 1, 3 do
    local kobold = world.spawn(6, HERE)
    test.wait(0.5)
    world.hurt(kobold, 10000, anna)
    test.wait(0.5)
  end
  test.hand_in(anna, tom, "quiet")
  assert(world.items(anna, "tonic") == 2, "no tonic")

  test.wait(1)
  local big = world.creatures(anna, 20, "big one")[1]
  assert(big and world.target(big) == anna, "nobody came")
end)
