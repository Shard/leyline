# Making mods

A mod is a folder in `mods.d/`. Save a file in it and the running server picks up the change within a second or two. No restart, no new login.

You need a running server and a character: see [Getting started](../README.md#getting-started). Two settings in `.env` help while you work:

- `LEYLINE_OWNERS=yourname` shows mod errors in the game's chat. They are always in the server log too.
- `LEYLINE_COMMANDS=1` turns on admin commands such as `.levelup` and `.go`. Type `.help` for the list.

| To | Use |
|---|---|
| React to events and control the world | [Lua](#lua) |
| Add or change creatures, items, spells and quests | [JSON](#creatures-items-spells-and-quests) |
| Change a rule while it is applied, such as damage | [A Blood plugin](#blood-plugins) |
| Run code in the players' game client | [client.lua](#client-code) |

`examples/mods` has a working example of each.

## Your first mod

With the server running and your character in the world, create `mods.d/hello/main.lua`:

```lua
on("command", function(player, name)
  if name == "hello" then
    world.say(player, "Hello, " .. world.name(player) .. "!")
    world.push(player, "forward", 5, 8)
  end
end)
```

The log says `mod hello: loaded`. Type `.hello` in the game's chat: you get a greeting and hop forward.

Change `8` to `20`, save, and type `.hello` again to jump higher. If you make a mistake, the old version keeps running and you are told the file and line.

## Lua

- `on(event, function)` runs your function when something happens.
- `world.…` functions ask about the world or change it. The [reference](#reference) lists all of them.
- Players are numbers and creatures are strings. If one is gone, questions return `nil` and commands do nothing.
- Questions are answered right away. Commands run after your function ends, so you won't see their effect inside it. The exception is `world.spawn`, which returns the new creature's id right away.
- Events arrive after they happened. To change something as it happens, hold someone to a [rule](#rules), or use a [Blood plugin](#blood-plugins).
- `state` is a table that is saved across reloads and restarts. It can hold numbers, strings, booleans and tables of those. Everything else is reset on each reload, and creatures the mod spawned are removed. Use the `start` event to set things up again.
- `world` functions only work inside functions passed to `on`, not at the top level of a file.
- It is Lua 5.1, like the game's addons, without file access, `require`, coroutines or `os` (except `os.time`).
- All `.lua` files in the folder run in name order and share their globals.
- A function that runs too long is stopped.

`examples/mods/greeter` is a small example.

### Rules

`world.rule` changes what happens to someone before it does. With the rule `"undying"`, a blow that would kill a player or a creature leaves them with 1 health instead, and your mod hears `brink`:

```lua
on("login", function(player) world.rule(player, "undying", true) end)

on("brink", function(player, by)
  world.peace(player, 10)      -- nobody attacks them
  world.stun(player, 10)
  world.emote(player, 65, 10)  -- they lie there
end)
```

Nothing hurts them until your function is done. If it does nothing, the next blow brings `brink` again. `world.kill` lets them die after all.

`examples/mods/last-stand` is a whole mod: players go down, and a friend can help them up in time.

There are three more rules. With `"no_regen"` they don't get health back by resting. With `"no_falls"` no fall hurts a player. With `"casts_moving"` players cast, channel and shoot as they walk. Blizzard's client may still refuse or break off such a spell by itself.

### How gear looks

`world.wear` changes what everyone sees, not what somebody wears:

```lua
on("login", function(player)
  world.wear(player, "head", 0)        -- no helmet to be seen
  world.wear(player, "chest", 6834)    -- a black tuxedo instead of whatever it is
end)
```

`world.wear(player, "head")` shows the helmet again, and `world.wear(player)` everything. New gear underneath doesn't show, not even for a moment.

### Animations of your own

A mod's folder can have animations for clients, in `client/animations`; [wrathblood's guide](https://github.com/Shard/wrathblood/blob/main/docs/MODDING.md) says how to make them. `world.play` has somebody play one, for everyone who sees them:

```lua
world.play(player, "spin/dance", { emote = 10 })
world.play(friend, "spin/dance", { emote = 10, with = player, ahead = 1.4, turn = math.pi })
```

All see the same moment, also those who come later. Here `friend` is seen 1.4 yards in front of the player and turned to them. Only the picture moves: they still stand where they stood. That's how to make scenes with two or more. Blizzard's client can't show such animations, so give an `emote` for its players.

`world.play` also has the game's own animations, by their names in `AnimationData.dbc`, and can lean the body or turn it over:

```lua
world.play(boss, "Attack2H", { through = true, speed = 1.5 })
world.play(player, "Jump", { through = true, seconds = 0.6, spin = { 10.5 } })  -- a somersault
```

`lean` and `spin` are lists of three: forward, to the right, and round to the left, in radians and in radians a second.

If a mod's code in wrathblood moves a player's body itself, others see that once you let them: `world.rule(player, "own_moves", true)`, and [your mod must say that it trusts clients](#whom-the-server-believes). It is only the picture. Where they are and whom they hit is decided as ever.

Walking or a fight ends it, and your mod hears `play_over`. The server doesn't know how long an animation is, so say `seconds` when it should end by itself. For the next part of a scene, play the next animation.

### Moving, carrying and steering

These work on any unit, player or creature, and on any two together. Each has an event that says once how it ended.

`world.move` walks somebody to a place:

```lua
world.move(player, { map = 0, x = -8902, y = -162, z = 82 }, true)  -- true is to run

on("move_over", function(unit, why)
  if why == "there" then world.face(unit, guard) end
end)
```

A player's own keys do nothing on the way. They go round corners and through no wall or shut door, and have their keys back when they arrive. `world.stop` ends it early.

`world.carry` has one carry another. The rider goes wherever the carrier goes, also on a mount, in the water or in the air:

```lua
world.carry(guard, friend, { ahead = 0.6, up = 1.1, turn = math.pi / 2, emote = 12 })  -- asleep in the guard's arms
world.drop(friend)

on("carry_over", function(rider, carrier, why) end)
```

Places are in yards from the carrier's feet, and the rider turns as they turn. Riders can do all but walk, and `world.play` works on them too. A player jumps off with the jump key or the button for leaving a vehicle, unless you say `may_leave = false`; whoever does it high up falls. Without an emote a rider stands. `world.carrier(unit)` and `world.riders(unit)` tell who carries whom. Up to four can be on top of each other.

`world.control` lets a player steer somebody else and see through their eyes:

```lua
world.control(player, sheep, { seconds = 30 })
world.release(sheep)

on("control_over", function(unit, player, why) end)
```

Meanwhile the player's own body stands still, and whoever is steered can't act. Clients show no button to let go, so give your players a way, such as a `.command`, or a short time.

Nobody stays stuck. All three end when one of them dies, logs out, is teleported or gets to another map or phase, and when your mod's code changes. A player is free after 300 seconds unless you give another time.

Blizzard's client is told all this by its own messages, but nobody has tried it there. It probably seats riders on the carrier's shoulders, whatever place you give, and lets them neither fight nor cast.

### Blows that can be dodged

`world.foresee` tells your mod of the blows of creatures before they land, so that a player can do something about them:

```lua
on("login", function(player) world.foresee(player, { lead = 0.8 }) end)

on("blow", function(player, creature, blow)
  if blow.shape == "swing" and dodging[player] then world.answer(blow.id, "miss") end
end)

on("blow_over", function(player, creature, id, why) end)
```

Every swing and every harmful spell of a creature at that player comes with `blow`, about `lead` seconds before it lands. A spell with a cast time comes when the cast begins, or when the player comes into its reach. `blow` says how long it takes, its shape and how far it reaches.

`world.answer` says how it ends: `"land"`, `"miss"`, or `"block"` with a part from 0 to 1. You can answer at once or later. When the blow is due, the server waits `wait` seconds more for your answer, so a key that was pressed in time still counts when it arrives late. Without an answer the blow lands, so nobody is safe because their connection is slow.

- A blow that lands does what it always did, with the same dice. It may still miss by itself.
- One that misses does nothing at all to that player. It leaves no aura, and nothing else that comes with it.
- A spell that strikes several people is decided for each of them. Those who aren't warned are struck when they always were.
- Who is out of reach when it is due isn't struck. `blow_over` says `"far"` then. What covers an area stays where it was announced. Something that flies always arrives.
- What a blow sets off at the same player shares its answer. It isn't announced again.
- `slow = 1.5` gives creatures half as much time again between two swings at that player.

`world.interrupt(creature, 2)` breaks off its cast and its announced blows. For two seconds it begins no swing and no harmful spell, and then it fights on. Many bosses can't be interrupted in this game, and then nothing happens. Ask `world.immune(creature, "interrupt")` first. `world.answer` works on everyone's blows.

Some things aren't held back, and land as always:

- Damage over time that the player has already, and whatever it sets off.
- Fire, poison and other things on the ground, and traps.
- Auras around a creature, and those that hurt whoever strikes it, like thorns.
- Spells that only tell a boss's script something. The spell that the script casts then is announced.
- Spells that seize a player, as some bosses and vehicles do.
- The few deaths and wounds that a boss's script gives without any spell.
- What was on its way before you called `world.foresee`.
- Hits that a mod makes with `world.strike` or `world.hurt`.

### Hits of your own

`world.strike` has somebody hit as with their weapon, whenever you want:

```lua
world.strike(player, creature, { times = 1.5, stun = 1, throw = { speed = 12, up = 5 } })
```

It never misses, and neither distance nor facing matters, so check those yourself. All else is as in a normal hit: the weapon's dice, armor, critical hits, threat, the kill and its experience. Their next swing comes when it would have come anyway. To have a player hit only when you say so, keep them from swinging by themselves in your `client.lua`.

Most bosses are immune to stuns and throws in this game. The hit then does its damage without them. `world.immune(creature, "stun")` and `world.immune(creature, "throw")` tell you beforehand.

Creatures fly in an arc, and come down before a wall or the edge of a drop. `world.push` throws them too, and it also throws bosses, so ask first if yours shouldn't.

`examples/mods/parry` uses both: a swing that is parried in time does nothing, and the player strikes back.

### Keeping things about a character

`world.remember(player, "helped", 3)` keeps a value with a character, and `world.recall(player, "helped")` gives it back. It is saved with the character and goes when they are deleted. Use `state` for what belongs to the mod or the world.

Names are your mod's own, so two mods can both use `"helped"`. Both functions only work while the player is online.

## Tests

Put tests in a file such as `hello_test.lua`. They run without a client or a running server:

```lua
test("it greets and pushes", function()
  local anna = test.player("Anna")
  test.type(anna, ".hello")
  assert(test.heard(anna):find("Hello, Anna!", 1, true))
end)
```

```sh
tools/play test hello   # one mod
tools/play test         # all mods
```

Each test gets a fresh world with the real creatures and maps. Time only passes when you call `test.wait`. A test also fails if the mod causes an error.

## Creatures, items, spells and quests

These go into `.json` files, with any name except `mod.json`. This is a complete mod, `mods.d/tom/things.json`:

```json
{
  "creatures": {
    // A name makes something new, which begins as what it is like.
    "tom": {
      "like": 250, "name": "Old Tom", "level": 20, "faction": 35,
      "sells": ["tonic"],
      "spawns": [{ "map": 0, "x": -8902.6, "y": -162.6, "z": 81.9 }],
    },
    // A number changes one of the game's own: these get half as much health again.
    "6": { "HealthModifier": 1.5 },
  },
  "items": { "tonic": { "like": 118, "name": "Tom's Tonic" } },
}
```

Tom stands in Northshire Abbey. Type `.go -8902 -168 82` to go there. `.where` shows your own position, for placing other spawns.

- Only write what is different from the thing it is `like`.
- Fields are either the simple names in the [reference](#reference) or column names from AzerothCore's tables, which [their wiki](https://www.azerothcore.org/wiki/database-world) explains. Numbers must be within the range the game itself uses for that column.
- Use the same names in Lua: `world.spawn("tom", place)`. For something from another mod, add its folder name: `"tom:tonic"`.
- The server keeps running while a change is loaded. Lua files saved at the same time wait for it.
- If a file has a mistake, nothing changes and you are told the file, line and field.
- If you remove a mod, its creatures and auras disappear. Its items, quests and spells are hidden from characters, and come back if the mod does.
- Don't rename things or the mod's folder later. A new name counts as a new thing, and characters lose the old one.

**Custom spells borrow their looks from an existing spell.** The game client only knows its own spells, so a custom spell shows the icon, name, tooltip and visuals of the spell in `look`. If yours heals 180 and the tooltip says 45, explain it somewhere else, such as an item's `text`. If a player knows two spells with the same look, casting uses the game's own.

`examples/mods/old-tom` has a vendor, a custom spell in a potion, and a quest.

## Blood plugins

A plugin can change rules as they are applied: how much damage a hit does, whether a spell can be cast, whether a player dies. Plugins are written in [Blood](https://blood-lang.org) and compiled into the server, and can use everything in `src/game`.

This is `mods.d/thick-skin/thick_skin.blood`:

```blood
namespace game

pub fn thick_skin() -> Plugin { Plugin { hurts: .Some(halves) } }

/// Blows and spells take half as much from players. Falls and `world.hurt` don't come by here.
priv fn halves(mut _w: World, mut h: Harming, _data: content.Content) { if h.to is .One(_) { h.amount /= 2 } }
```

The function must have the folder's name, with `_` instead of `-`.

Run `tools/live` next to `tools/play server`. It rebuilds the server when you save and swaps it in while everyone stays connected. Each build takes one to two minutes, so try things out in Lua first where you can. The world pauses for a second or two during the swap. If the code doesn't compile, the running server isn't touched.

- To keep data across swaps, put it in `w.notes`.
- `tools/live test` runs the plugins' tests, in `*_tests.blood`.

`examples/mods/second-wind` is an example with a test.

## Client code

`client.lua` in a mod's folder runs inside the players' game client. They need the addon in `addon/Leyline`: `tools/play` installs it for you, and others copy that folder into `Interface/AddOns`. The server sends the code to the client, and again whenever it changes.

**The addon runs whatever the server sends, so only use it on servers you trust.** Other players can't send it code: the server drops such messages, and the addon only listens to the server.

The two sides can send each other messages. In `mods.d/talk/main.lua`:

```lua
on("client", function(player, text)
  world.send(player, world.name(player) .. " says " .. text)
end)
```

In `mods.d/talk/client.lua`:

```lua
server.on(function(text) print(text) end)
server.send("hello")
```

Chat shows `Anna says hello`, with your own name, each time you save `client.lua`.

- A message is a text or a table: `server.send({ choice = 2, words = { "a", "b" } })` arrives as the same table, and so does `world.send(player, { … })`. A table can hold numbers, texts, booleans and more tables.
- Messages to the server can be up to 16 KB, and those to a client up to 32 KB. Long ones are sent in pieces, so don't send them all the time.
- Players can send anything, so check what you receive: that it is a table, and what is in it.
- Players whose addon is older get no tables. The log says so.
- When the file changes, frames made with `CreateFrame` are removed, but hooks stay.

`examples/mods/dodge-roll` uses both sides, and `examples/mods/roll-call` sends tables both ways.

## Files for the client

What is in a mod's `client` folder is for [wrathblood](https://github.com/Shard/wrathblood): models, textures, animations, rows of tables, addons and more. [Its guide](https://github.com/Shard/wrathblood/blob/main/docs/MODDING.md) shows what can go in there. Blizzard's client can't load any of it.

You don't have to hand the folder out. Players who have allowed your server's mods with `wrathblood setup --server-mods on` are asked when they come in, and get the files from the server:

- **Just save.** A few seconds after you've changed something, everybody in the game who can take it is offered what is new. Only files that changed are sent.
- Everything in `mods.d/*/client` is sent, to anybody who has an account, so keep nothing else in there. Files and folders whose names begin with a dot stay here, and so do links. A mod's own folder may be a link.
- File names may have letters without accents, digits, spaces and most signs, and two can't differ only in their capitals. The log names files that can't be sent.
- There can be 4,096 files, each up to 64 MB, and 512 MB in all.
- Lua and XML only count inside an addon, `client/Interface/AddOns/Name/`.
- Players fetch over the login port, so there's nothing more to open. All of them together get 10 MB a second, unless you [set another speed](SETTINGS.md#network). `LEYLINE_MOD_FILES=0` sends nobody anything.

### How they are sent

This is for those who write a client. In the world, both sides whisper addon messages to the player himself, with the prefix `LEY`, as the addon does:

| From | Text | |
|---|---|---|
| client | `hello 3` | It can take files. Sent each time it comes into the world. The server says nothing of files to anybody else |
| server | `F` hash `\1` size | The SHA-256 of the list of files, in small hexadecimal digits, and its length in bytes. Sent after each `hello 3`, and when the list changes. With no files the length is 0 |
| client | `w` | It wants a key |
| server | `K` key | 16 bytes as 32 hexadecimal digits. Good once, for a minute, and until the next one. Nobody gets more than one a second |

Then the client opens a connection to the login port. Numbers have their lowest byte first:

| From | Bytes | |
|---|---|---|
| client | `0x35`, 16 bytes | The key. It comes first. Without a good one the server hangs up |
| client | `0x36`, 4 bytes | It wants a file, by its line in the list, from 1. 0 is the list. It may ask for all of them at once, and for each once |
| server | `0x31`, 2 bytes, data | The next piece, with its length, 1 to 16,384. What was asked for comes in that order, without anything between two files |
| server | `0x34` | It can't be had any more, since the files have changed. The server hangs up |

The last two are the messages with which Blizzard's login server sent patches.

The list is a text with a line for each file, `hash size mod/path`, each line ended by `\n` and in the order of the names in small letters. The hash is the file's SHA-256, and the path counts from the mod's `client` folder. `spin/Creature/Wolf/Wolf.m2` is such a name: up to 200 letters of ASCII without `\ : * ? " < > |`, in up to 16 parts, none of which is empty, begins with a dot or a space or ends with one. A client should check all of that again, and every hash.

A player has one such connection at a time, and there are 128 in all. Who takes nothing for half a minute is let go.

## mod.json

This file and all its fields are optional.

```json
{ "name": "Old Tom", "version": "1.0", "author": "You", "about": "A man with a tonic", "api": 1, "needs": ["greeter"] }
```

- `api`: the version of the [reference](#reference) the mod was made for. The server skips mods made for a version it doesn't know. The number only goes up when something is removed or changes meaning.
- `needs`: folder names of other mods that must load first.
- `trusts_clients`: `true` if your mod takes a player's game at its word: see [below](#whom-the-server-believes).

Otherwise mods load in the order of their folder names. If two mods change the same field, the last one wins.

## Whom the server believes

The server decides who hits whom, how hard, and who dodges. What a player's game says reaches only your mod, as the event `client`, and nothing comes of it unless your mod acts on it. Check it as if somebody had typed it by hand.

Some mods can't work that way. If a fight goes by reflexes, the player's own game has to say that they dodged, and somebody with a changed game can always say so. Such a mod says `"trusts_clients": true` in its `mod.json`. It runs only on realms whose owner has set `LEYLINE_TRUST_CLIENTS=1`; elsewhere the server leaves it out and says why.

Be honest there: the server can't tell by itself whether your Lua believes a client. It only refuses two rules to mods that don't say so: `world.rule(player, "own_moves", true)`, and `"any_pace"`, for players whose own game moves them faster than they can run.

## Reference

<!-- From here on tools/guide writes; change the code instead. -->

This is version 1 of the API.

### Events

`on(name, function(...) end)`, with what is in brackets as arguments.

- `start()`: This mod's code is in the world, for the first time or after a change. What the old code made is gone.
- `second(now)`: Once a second, by `world.clock()`.
- `client(player, what)`: `server.send(what)` in this mod's own `client.lua`: a text or a table.
- `creature_fight(creature, by)`: It begins a fight.
- `creature_calm(creature)`: Its fight is over and it lives.
- `creature_death(creature, by)`: It died; `by` is nil when nobody did it.
- `creature_arrived(creature)`: It is where `world.move` sent it; `move_over` tells of players too, and of how it ended otherwise.
- `creature_gone(creature)`: It left the world for good.
- `talk(player, creature)`: A player speaks to one that `world.talks`.
- `play_over(unit, animation, why)`: What this mod had them play with `world.play` is over: "done", "moved", "fight", "dead", "gone", or "alone" when the one it was with isn't there any more. Not when the mod ended it.
- `move_over(unit, why)`: They don't go where this mod sent them with `world.move` any more, once for each: "there" when they arrived, "no way" when none leads there, "stopped" by `world.stop` or because something else took them, "time", "death", "elsewhere" when they were teleported, took a flight or are on another map, or "gone" when they left the world.
- `carry_over(rider, carrier, why)`: What this mod began with `world.carry` is over, once for each, and the rider is on the ground: "stopped" by `world.drop` or another `world.carry`, "left" when they got off, "time", "death" of either, "elsewhere" when one of them was teleported, took a flight or is on another map or in another phase, or "gone" when one left the world.
- `control_over(unit, player, why)`: `player` doesn't steer them for this mod any more, once for each `world.control`: "stopped" by `world.release` or another `world.control`, "left" when the player let go of them, "time", "death" of either, "elsewhere" when one of them was teleported or is on another map or in another phase, or "gone" when one left the world.
- `pick(player, creature, line, [id])`: They took a line of a `world.menu`: its number, from 1, and its `id` if it has one.
- `blow(player, creature, blow)`: A creature is about to strike a player of `world.foresee`. `blow` is a table with `id`, for `world.answer`; `seconds` until it lands; `spell`, nil for a swing; `shape`: "swing", "aimed", "missile", "around" the creature, "place" or "cone"; `school`, 1 physical, 2 holy, 4 fire, 8 nature, 16 frost, 32 shadow and 64 arcane; `reach`, how far off in yards it strikes, from the creature or from `x`, `y` and `z`, which the last three shapes have; and for a cone also `o`, where it points, and `angle`, how wide it is, both in radians.
- `blow_over(player, creature, id, why)`: How that blow ended, once for each: "landed"; "missed", by your answer or the game's own dice; "blocked"; "stopped" by `world.interrupt`, a stun or whatever else breaks off a cast; "far" when it was due and didn't reach them; or "gone" when one of the two died, left or was teleported, or the creature fights somebody else or nobody any more.
- `brink(unit, by)`: What would have killed one whom this mod holds to the rule "undying" left them with 1 health; `by` is nil when nobody did it. Nothing else hurts them until this handler is done. Then `world.kill` lets them die after all, and `world.spare`, `world.peace` or `world.stun` keep them down.
- `login(player, name, level)`
- `logout(player, name)`: They are gone already, so only the name tells who it was.
- `command(player, name, rest)`: They typed `.name rest` in chat, which nobody else sees.
- `chat(player, text)`: They said or yelled something.
- `party_chat(player, text)`
- `guild_chat(player, text)`
- `level(player, level)`
- `death(player, by)`: `by` is the unit whose doing it was, nil when it was nobody's.
- `kill(player, entry, name, creature)`: A creature died and it counts for them; everyone in a party hears of it. `entry` is its kind.
- `quest_accept(player, quest, title)`
- `quest_ready(player, quest)`: The last goal is met.
- `quest_done(player, quest, title)`: They handed it in.
- `explore(player, area)`: They found a part of the map.
- `learn(player, spell)`: From a trainer.
- `skill(player, skill, value)`
- `talent(player, talent, rank)`
- `glyph(player, glyph, place)`
- `talent_set(player, set)`: They changed to their other set of talents; `set` is 0 for the first.
- `standing(player, faction, standing)`: What a faction thinks of them.
- `achievement(player, id, name, points)`
- `flight(player, from, to)`: They took a flight, between places of the taxi map.
- `barber(player, price)`
- `duel_begun(player, other)`: The countdown is over.
- `duel(winner, winner_name, loser_name, loser)`: It has been won. The loser has 1 health left, or ran away.
- `slain(player, by)`: Another player killed them.
- `honor_kill(player, victim)`
- `field_queued(player, field, size)`: They wait for a battleground or an arena.
- `field_joined(player, field)`
- `field_begun(nobody, field)`: The gates open. The first argument is 0.
- `field_over(player, field, result)`: Once for each who was there: 1 for won, -1 for lost, 0 for neither.
- `flag_taken(player)`
- `flag_returned(player)`
- `flag_captured(player, [score])`
- `base_taken(player, base)`
- `relic_taken(player)`: The attackers reached the relic in Strand of the Ancients.
- `grasp_began(nobody, side)`: The battle begins; `side` holds the keep.
- `grasp_joined(player)`
- `grasp_workshop(nobody, workshop, side)`: A side took a workshop.
- `grasp_engine(player, entry)`: They had a siege engine built.
- `grasp_over(nobody, side, taken)`: `side` holds the keep now; `taken` is 1 when it changed hands.
- `grasp_won(player)`: Once for each who fought on the winning side.
- `grasp_lost(player)`
- `front_taken(nobody, front, banner, side)`: A side took a banner. `front` is 0 for Hellfire Peninsula, then Nagrand, Zangarmarsh, Terokkar Forest, the Eastern Plaguelands, the Grizzly Hills and Silithus. `banner` counts them all, from 0; 16 is Zangarmarsh's graveyard, 17 the silithyst of Silithus.
- `dungeon_found(player, dungeon)`: Their group is made. `dungeon` is its number in the client's list.
- `dungeon_done(player, dungeon)`: The last boss of the dungeon the finder took them to fell.

### Questions

Answered at once.

- `world.clock()`: Seconds since the server first started, to the thousandth.
- `world.players([near], [yards])`: A list of all players, or of those near a place.
- `world.find(name)`: The player of that name, or nil.
- `world.creatures(near, yards, [entry])`: A list of living creatures near a place, nearest first, up to 200 yards: all, or those of a kind. Only where players are does anything live.
- `world.number(what, name)`: The number of a mod's own "creature", "item", "spell" or "quest"; nil when there is none. Wherever a function takes such a number it takes the name as well.
- `world.name(unit)`
- `world.level(unit)`
- `world.health(unit)`: 0 when dead.
- `world.max_health(unit)`
- `world.position(unit)`: A place: a table with `map`, `x`, `y`, `z`, which way they face as `o`, and `copy` in a dungeon.
- `world.distance(unit or place, unit or place)`: Yards, or nil when they are on different maps.
- `world.target(unit)`: Whom a creature fights, or whom a player has chosen; nil for nobody.
- `world.fights(unit)`: Whether they are in a fight.
- `world.aura(unit, spell)`: How many times over a spell's lasting effect is on them; nil when it isn't.
- `world.carrier(unit)`: Who carries them, or whose seat they sit in; nil for nobody.
- `world.riders(unit)`: A list of those they carry or have in their seats.
- `world.entry(creature)`: Which kind it is: its number in the tables. nil for a player.
- `world.rank(creature)`: 0 normal, 1 elite, 2 rare elite, 3 boss, 4 rare. nil for a player.
- `world.immune(unit, what)`: Whether the game keeps them from a "stun", a "throw" or an "interrupt", as it does most bosses. `world.strike` then does its damage alone, and `world.interrupt` nothing.
- `world.class(player)`: 1 warrior, 2 paladin, 3 hunter, 4 rogue, 5 priest, 6 death knight, 7 shaman, 8 mage, 9 warlock, 11 druid.
- `world.race(player)`: 1 human, 2 orc, 3 dwarf, 4 night elf, 5 undead, 6 tauren, 7 gnome, 8 troll, 10 blood elf, 11 draenei.
- `world.knows(player, spell)`: Whether it is in their book; nil when there is no such spell.
- `world.party(player)`: A list of everyone in their party or raid who is in the world, themselves as well; only themselves when they are alone.
- `world.money(player)`: In copper.
- `world.items(player, item)`: How many they carry.
- `world.recall(player, key)`: What this mod had `world.remember` keep with them; nil when there is nothing.
- `world.remember(player, key, value)`: See below. Gives true, or nil when it can't be kept.
- `os.time()`: Seconds since 1970, by the world's clock.
- `math.random([low], [high])`: As Lua's own, but the same again when the world is replayed.

### Commands

Done when the handler is, in their order. They give nothing back, but for `world.spawn`.

- `world.say(player, text)`: A line in the player's chat window, from nobody.
- `world.announce(text)`: The same for everyone.
- `world.send(player, text or table)`: To this mod's own `client.lua`, which hears it by `server.on`. A table may hold numbers, texts, booleans and tables of those, 32 KB in all. Nothing if the player has no addon.
- `world.remember(player, key, value)`: Keeps a number, text, boolean or table with the character, under a name of this mod's own: it is saved with them, and goes when they are deleted. nil forgets it. Up to 16 KB for each mod and character. `world.recall` gives it back, also in the same handler.
- `world.teleport(player, place)`: Takes a player anywhere. Also `world.teleport(player, x, y, z, [map])`.
- `world.give_item(player, item, [count])`: Puts items in the bags, if there is room.
- `world.take_item(player, item, [count])`: Takes them out, if there are so many.
- `world.give_money(player, copper)`: 10000 copper is a gold piece.
- `world.give_xp(player, amount)`: Experience; levels come by themselves.
- `world.learn(player, spell)`: Puts a spell in their book. Clients show one of a mod's own as the spell it looks like.
- `world.unlearn(player, spell)`: Takes it out.
- `world.wear(player, [slot], [item])`: Has what they wear there look like another item to everyone, or like nothing with 0. Without an item it looks as it is again, and without a slot all does. What they really wear stays, with all that it does. The slots are "head", "shoulders", "back", "chest", "shirt", "tabard", "wrists", "hands", "waist", "legs", "feet", "main_hand", "off_hand" and "ranged". It lasts until they leave, so do it again on "login".
- `world.foresee(player, [how])`: Announces to this mod, by "blow", whatever creatures are about to do to this player, and waits for its word when it is due. `how` is a table, which may be empty, with any of `lead`, how many seconds before it lands, 0.8 unless you say, up to 10; `wait`, how many it waits after that for `world.answer`, 0.25 unless you say, up to 5; and `slow`, so many times as long between two swings at them, from 0.1 to 20. Without `how` it ends. It also ends when they log out or this mod's code changes, so call it in "login" and "start". Of two mods the one that said it last hears of the blows.
- `world.answer(id, how, [part])`: How a blow of "blow" ends: "land", "miss", or "block" with the part of its damage that is kept off, from 0 to 1, all of it unless you say. The last answer before it ends counts, and it waits until the blow is due. Without one it lands.
- `world.set_rate(what, times)`: How much of its worth a kill ("xp") or a quest ("quest") gives, for everyone.
- `world.heal(unit, amount)`: Gives back health, up to what they can have.
- `world.set_health(unit, health)`: Their health now, from 1 up to what they can have. Outside of a fight they soon get back what they lack.
- `world.hurt(unit, amount, [by])`: Takes health, past armor and shields. `by`, a unit, gets the kill and the enmity.
- `world.spare(unit, seconds)`: Nothing hurts them for so long.
- `world.peace(unit, seconds)`: Nobody can attack them for so long, and those who do leave off. A player who attacks someone ends it. 0 ends it now.
- `world.rule(unit, rule, on)`: Holds them to a rule, or lets them off. "undying": what would kill them leaves them with 1 health, and this mod hears "brink"; a few ends that a raid's script brings kill all the same. "no_regen": they don't get health back by resting. "no_falls": no fall hurts a player. "casts_moving": walking neither ends nor forbids what a player casts. A rule lasts until `on` is false, they log out or this mod's code changes, so set it in "login" and "start". "own_moves": others see the moves that a mod in the player's own client makes. "any_pace": the player may be as fast as their client says. These two are only for mods whose `mod.json` says `trusts_clients`.
- `world.kill(unit, [by])`: They die, whatever `world.rule` and `world.spare` say. `by`, a unit, gets the kill.
- `world.emote(unit, emote, [seconds])`: A gesture, or with `seconds` how they hold themselves for so long; 0 as the emote ends that, and so does walking for a player who sits, sleeps, kneels or lies there. By the numbers of the client's Emotes.dbc: 1 talks, 4 cheers, 10 dances, 12 sleeps, 13 sits, 65 lies dead, 68 kneels.
- `world.play(unit, [animation], [how])`: Has them play an animation that a mod brings to clients, such as "spin/dance", for everyone who sees them, at the same moment for all. `how` is a table with any of `seconds`, how long, or until you end it; `from`, how many seconds in; `speed`; `emote`, what they hold meanwhile for clients that don't have it; `through = true`, so that neither walking nor a fight ends it; and `with`, a unit beside whom they are seen, `ahead`, `left` and `up` in yards from where that one looks and `turn` in radians. It can be one of the game's own animations too, such as "Attack1H". `lean` and `spin` turn the body over: lists of how far forward, to the right and round to the left, in radians and in radians a second, about a `middle` so many yards up, 1 unless you say. `blend` is how many seconds it takes to come in. Those four and the game's own animations don't go together with `with`. Without an animation it ends.
- `world.push(unit, way, speed, up)`: Sends them flying: "forward", "back", "left", "right" or an angle from where they face, yards a second over the ground, and upwards. A creature flies in an arc, at most 60 yards, and comes down on the ground before a wall or the edge of a drop; that breaks off its cast. Bosses fly as well. Not one that is carried, steered, aboard a ship or on its way back from a fight.
- `world.strike(unit, target, [how])`: `unit` hits `target` as with the weapon they hold, and never misses: with their strength and auras, critical hits, the target's armor, and all that follows from a hit. Distance and facing don't matter, and their own next swing comes when it would have. Nothing happens when `unit` may not attack `target`. `how` is a table with any of `times`, so many times the damage, up to 1000; `amount`, so much instead of what the weapon does, before armor; `spell`, what the log calls it; `off = true`, with the other hand; `stun`, in seconds; and `throw = { speed = 10, up = 5 }`, which sends them flying away from `unit`. A stun or a throw that they are immune to is left out, and the rest of the hit lands; see `world.immune`.
- `world.move(unit, place, [run])`: Sends them to a place on their map, on foot unless `run` is true; "move_over" when they are there or it ends otherwise. A creature stays there from then on. A player's keys do nothing until they arrive, for 300 seconds at most; they take the ways of the ground, and go through no wall and no shut door.
- `world.stop(unit)`: They leave off where `world.move` sent them, and a player has their keys back. A creature leaves off its rounds as well and stays where it is; not one that fights, see `world.calm`.
- `world.face(unit, unit or place)`: They turn that way, if they stand still.
- `world.carry(carrier, rider, [how])`: Has one unit carry another: the rider goes wherever the carrier goes, for everyone who sees them, and can do all but walk. `how` is a table with any of `ahead`, `left` and `up`, in yards from the carrier's feet and as they look, in their arms if you give none of them; `turn` in radians; `emote`, how the rider holds themselves; `seconds`; and `may_leave = false`, so that a player can't jump off. A player is let down after 300 seconds unless you say how long. Called again it changes how. "carry_over" when it ends.
- `world.drop(rider, [place])`: Whoever is carried stands on the ground beside their carrier, or at a place up to 20 yards off. Who sits in a vehicle gets out.
- `world.control(player, unit, [how])`: Has a player steer a creature or another player by their own keys, and see through their eyes, as with Mind Control. Their own body stands still meanwhile, and whoever is steered can't act. It lasts 300 seconds, or `seconds` in the table `how`; "control_over" when it ends.
- `world.release(unit)`: Whoever is steered has their own will back.
- `world.cast(unit, spell, [target], [at_once])`: Has them cast: as they would themselves, with its time and cost, or at once and for nothing when `at_once` is true.
- `world.give_aura(unit, spell, [seconds], [by])`: Leaves a spell's lasting effects on them without a cast, for its own time unless you say how long.
- `world.take_aura(unit, spell)`: Takes them off.
- `world.stun(unit, seconds)`: They can do nothing.
- `world.root(unit, seconds)`: They can't walk.
- `world.spawn(entry, place, [seconds])`: Makes a creature and gives its id at once, though it is only there once the handler is done; nil when there is no such kind. It goes after so many seconds, 300 unless you say, and when this mod's code changes. This mod hears of it.
- `world.despawn(creature)`: Takes it away. One of the world's own comes back in its time.
- `world.watch(creature or entry)`: This mod hears of that creature, or of all of a kind, as of one it made.
- `world.attack(creature, unit)`: Has it fight someone before anyone else. A player can only strike back at one whose faction lets them.
- `world.calm(creature)`: It stops fighting, where it stands. One that hates whoever is near starts again.
- `world.interrupt(creature, [seconds])`: Breaks off its cast and all its blows that were announced, and for so long it begins no swing and no spell that harms anyone. It goes on with its fight otherwise. One that is immune to being interrupted isn't; see `world.immune`.
- `world.speak(creature, text, [how], [to])`: It says something for all to hear: "say", "yell", "emote", or "whisper" to one player. `$n` in the text is the name of whom it speaks to.
- `world.set_max_health(creature, health)`: The most it can have, and all of that now.
- `world.set_size(creature, times)`: 1 is its own size, from 0.1 to 10.
- `world.set_faction(creature, faction)`: Whose side it is on: 35 is everyone's friend, 14 everyone's enemy, 7 may be attacked and starts nothing.
- `world.talks(creature, on)`: Players can talk to it, and this mod hears "talk" instead of the game showing a window. Not one that is their enemy.
- `world.menu(player, creature, text, [lines])`: Opens a window at the creature with a text and up to 32 lines to pick from; "pick" tells which one they took. A line is a text, or a table with `text` and any of `id`, a number or text that "pick" gives back; `icon`, from 0 to 20; and `ask`, a question to say yes to first. `$N` is the player's name.
- `log(text)`: A line in the server's log.

### Words of `.json` files

The parts of a file, and in each the easier words. Any other field is a column by its own name.

**"creatures"**: Columns of `creature_template`.

- `like`: The creature that a new one begins as: a number, or one of a mod's own.
- `name`
- `title`: The line under its name.
- `level`: `20` or `[18, 20]`.
- `look`: Another creature, whose looks it gets.
- `display`: Or one to four display numbers.
- `size`: 1 is as its looks are.
- `holds`: Up to three items: a weapon, what the other hand holds, what it shoots with. 0 for nothing.
- `gold`: In copper, `50` or `[20, 80]`.
- `loot`: All it drops: items, or `{ "item": "tonic", "chance": 30, "count": [1, 2] }`; `"quest": true` for those only whose quest wants it, `"group": 1` for one out of a group.
- `also_drops`: The same, besides what it dropped before.
- `sells`: All it sells: items, or `{ "item": "tonic", "most": 5, "every": 600 }` for five that are back after 600 seconds.
- `also_sells`: The same, besides what it sold before.
- `gives`: Quests that begin here.
- `takes`: Quests that end here.
- `spawns`: Where it stands: a list of `{ "map": 0, "x": 1, "y": 2, "z": 3 }`, with the words of spawns below.

**"items"**: Columns of `item_template`.

- `like`: The item that a new one begins as.
- `look`: Another item, whose looks it gets.
- `text`: The yellow line in its tooltip.
- `use`: The spell it casts when used.

**"spells"**: Columns of `spell_dbc`. `_1` to `_3` are a spell's three effects.

- `like`: The spell that a new one begins as.
- `look`: The spell that clients show in its place, `like` if you don't say. Only one of the game's own.
- `lasts`: Seconds.
- `cast_time`: Seconds.
- `cooldown`: Seconds.
- `range`: Yards.
- `cost`: Mana, or whatever it is paid with; rage in tenths.
- `amount_1`: What the effect does: `30` or `[25, 35]` damage, healing, or whatever it counts in.
- `amount_2`
- `amount_3`
- `radius_1`: Yards.
- `radius_2`
- `radius_3`
- `every_1`: Seconds between the ticks of a lasting effect; `every_2` and `every_3` too.

**"quests"**: Columns of `quest_template`, `quest_template_addon`, `quest_offer_reward`, `quest_request_items` and `quest_details`.

- `like`: The quest that a new one begins as; it may be left out.
- `title`
- `text`: What the giver says. `$N` is the player's name, `$B` a new line.
- `goal`: What to do, for the log.
- `progress`: What the taker says before all is done.
- `done`: The log's words when it is.
- `reward_text`: What the taker says in the end.
- `level`
- `min_level`
- `after`: The quest that has to be done before.
- `kill`: Up to four of `{ "creature": 6, "count": 3 }`.
- `bring`: Up to six of `{ "item": 159, "count": 5 }`.
- `rewards`: Up to four items like those.
- `choices`: Up to six, of which the player picks one.
- `money`: In copper.

**"spawns"**: The game's own spawns, by their number in the table `creature`, whose columns these are.

- `map`
- `x`
- `y`
- `z`
- `o`: Which way it faces, 0 to 6.28.
- `respawn`: Seconds until it is back.
- `wander`: Yards it strolls about.

**"rows"**: more rows for other tables, `{ "creature_text": [{ "CreatureID": 6, ... }] }`, each with all it needs by column. These tables take them: smart_scripts, creature_text, creature_template_addon, creature_onkill_reputation, creature_default_trainer, trainer, trainer_spell, gossip_menu, gossip_menu_option, conditions, waypoint_data, reference_loot_template, gameobject_loot_template, item_loot_template, skinning_loot_template, pickpocketing_loot_template, gameobject_queststarter, gameobject_questender, spell_target_position.

### Functions for tests

In `*_test.lua`, besides all of the above, which there happen at once.

- `test(name, function)`: One test. It passes when nothing in it goes wrong and nothing in the mod does; `assert(what, message)` is Lua's own.
- `test.player(name, [who])`: Someone comes into the world, with `addon/Leyline` in their client; gives the player. `who` may have `race`, `class` and `level`, a human warrior of level 1 unless it says so by the game's numbers.
- `test.wait(seconds)`: The world goes on for so long, 600 at most.
- `test.type(player, text)`: They type it in chat, also `.commands`.
- `test.heard(player)`: What chat showed them since you last asked, as one text with a line for each.
- `test.talk(player, creature)`: They click on it; stand them near it first.
- `test.pick(player, creature, line)`: They take a line of the window that `world.menu` opened, from 1.
- `test.take_quest(player, creature, quest)`: They take a quest from it.
- `test.hand_in(player, creature, quest)`: They hand it in, and take the first of the rewards to choose from.
- `test.client(player, what)`: As `server.send(what)` in `client.lua`, which itself doesn't run here.
- `test.sent(player)`: What `world.send` told `client.lua` since you last asked, as a list.
- `test.log()`: What the mod wrote or did wrong since you last asked, as one text. What you asked for doesn't fail the test.

### Plugins

From `src/game/rules.blood`.

```blood
/// Damage on its way to someone, from a swing, a spell or an aura: after armor, resistance and the
/// roll, before shields. A rule may change `amount`; at 0 the blow still lands, and does nothing.
pub struct Harming { pub to: Who, pub by: Option<Who>, pub amount: u32, pub school: u32, pub ticks: bool }

/// What a plugin wants to be asked. The folder `mods.d/dodge-roll` gives its own as `pub fn dodge_roll() -> Plugin`.
pub struct Plugin {
    pub hurts: Option<fn(mut World, mut Harming, content.Content) -> ()> = .None
    /// Why someone may not cast this, or nothing. Asked last, so all else already allows it.
    pub casts: Option<fn(mut World, Who, content.Spell, Option<Who>, content.Content) -> Option<u8>> = .None
    /// Whether a player who ran out of health lives on after all, with what the plugin gave them or 1.
    pub deaths: Option<fn(mut World, u64) -> bool> = .None
    /// Once a step, before anything moves.
    pub steps: Option<fn(mut World, content.Content) -> ()> = .None
}
```
