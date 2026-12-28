# script

Server mods in Lua 5.1, the Lua that WoW addons use. They can be changed while the server runs. This package only runs them: the world names the functions a mod may call and the events it can hear.

## A mod

```lua
-- greeter/main.lua
on("login", function(player, name)
  state.logins = (state.logins or 0) + 1
  world.say(player, "Welcome, " .. name .. ". Login number " .. state.logins .. ".")
end)

on("xp", function(player, amount) return amount * 2 end)

on("command", function(player, name, place)
  if name == "tele" and world.level(player) >= 10 then
    world.teleport(player, place)
    return true
  end
end)

on("gossip", function(player, npc)
  return { { text = "Heal me", id = 1 }, { text = "Goodbye", id = 2 } }
end)
```

`on` may be called many times for one event. The event names and `world` functions here are examples; the world decides on the real ones.

- **Top level:** it only sets things up. `world` functions work inside handlers.
- **`state`:** a table that survives reloads and restarts. It holds plain values: numbers, text, booleans and tables of those. Everything else starts afresh on a reload.
- **Commands** (`world.say`) happen after the handlers are done and return nothing.
- **Queries** (`world.level`) answer at once. They don't work inside a `table.sort` or `gsub` function, a metamethod or an iterator: ask before it.
- **Limits:** a handler that runs too long or holds too much memory is stopped, and `pcall` can't catch the first. Commands it already gave still count.
- **Differences from Lua 5.1:** `pairs` and `next` go in key order, `tostring` of a table is just `table`, there are no weak tables or coroutines, and nothing reaches files, the clock or real randomness.

## The host

```blood
let m = script.Mods.new(["world.say", "world.teleport"], ["world.level", "math.random"], script.Limits {})
m.load("greeter", files, saved)?
let r = m.fire("login", [.Num(id), .Str(name)], { query, args => answer(w, query, args) })
for c in r.commands { apply(mut w, c) }
```

Log `r.failures`, and use `r.replies` as the event needs: the last answer, or any `true`. Every handler gets the original arguments, so two mods that double XP don't make it fourfold. `reload` swaps a mod's code or leaves the old one running; `save` gives the `state` to `load` after a restart. Pass 64-bit GUIDs as text, since Lua's numbers would round them.

Build the C part with `tools/dev tools/native` before testing. `lab script` prints what it costs.
