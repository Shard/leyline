# Making mods

A mod is a folder in `mods.d/`. Save a file in it and the running game has the change a second or two later, without a restart or a new login. This page begins with a first mod and ends with lists of everything there is; those are written from the server's own code, so they are right.

You need a server that runs and a character on it: see [Playing](README.md#playing). To see mistakes in the game's chat, name your account in `.env` as `LEYLINE_OWNERS=mark`. They are in the server's log in any case. `LEYLINE_COMMANDS=1` there gives you commands such as `.levelup` and `.go`; `.help` lists them.

## A first mod

With the server running and your character in the world, make `mods.d/hello/main.lua`:

```lua
on("command", function(player, name)
  if name == "hello" then
    world.say(player, "Hello, " .. world.name(player) .. "!")
    world.push(player, "forward", 5, 8)
  end
end)
```

The log says `mod hello: loaded`, and so does the chat if it knows you as the owner. Type `.hello` in the game's chat: you are greeted, and hop.

Now change `8` to `20`, save, and type `.hello` again. That is all there is to it. If you make a mistake, the old code runs on and you are told the file and the line.

## Lua

- **`on(event, function)`** listens. **`world.…`** asks and acts. The [lists](#reference) have all of both.
- Players are numbers and creatures are texts; pass them on as you get them. They may have left by the time you use one: questions then give `nil`, and commands do nothing.
- What you ask is answered at once. What you order is done when the function ends, so you don't see its effect inside it. `world.spawn` gives the creature's id at once all the same.
- You hear of things after they happened. To change a rule as it is applied, see [plugins](#plugins-in-blood).
- `state` is a table that lasts through changes and restarts. It holds numbers, texts, booleans and tables of those. Everything else begins anew with each save, and what the mod had spawned goes. The event `start` is the place to set things up again.
- `world` functions work inside functions given to `on`, not at a file's top level.
- It is Lua 5.1, as in the game's addons, without files, `os` (but for `os.time`), `require` and coroutines. All `.lua` files of the folder run, by name, and share their globals. A function that runs too long is stopped.

`examples/mods/greeter` is a small one to copy.

## Tests

A file `hello_test.lua` in the folder tests the mod without a client or a running server:

```lua
test("it greets and pushes", function()
  local anna = test.player("Anna")
  test.type(anna, ".hello")
  assert(test.heard(anna):find("Hello, Anna!", 1, true))
end)
```

`tools/play test hello` runs it, `tools/play test` those of all mods. Each test has a new world with the game's own creatures and ground, in which time only passes while you `test.wait`. The mod must do nothing wrong either. An AI that writes a mod can check its work this way.

## New things

Creatures, items, spells and quests go into `.json` files, by any name but `mod.json`. This is a whole mod, `mods.d/tom/things.json`:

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

He stands in Northshire Abbey. `.go -8902 -168 82` takes you there, and `.where` tells you where you are, for spawns of your own.

- Only write what differs. A field is one of the easier words in the [lists](#reference), or a column of AzerothCore's table by its name; [their wiki](https://www.azerothcore.org/wiki/database-world) explains those. A number must lie within what the game's own things have in that column.
- Lua and other files use the same names: `world.spawn("tom", place)`. Another mod's is `"tom:tonic"`.
- Saving such a file doesn't stop the world: the change is worked in beside it, and is there after a second or two. Lua saved together with it waits for it.
- A file with a mistake changes nothing. You are told the file, the line and the field.
- When a mod goes, its creatures and auras go. Items, quests and spells that characters have of it sleep, and are back when it is.
- Things are known by their mod's and their own name. Under another name it is another thing, and nobody has the old one any more.

**Spells look like one of the game's own.** Clients know spells only from their own files. Yours may do something else, but icon, name, tooltip and effects on the screen are those of its `look`, so the tooltip may say 45 health where yours gives 180. Pick a look that fits, and say what it does elsewhere, such as in the `text` of an item. With another `look` it is another spell. Who knows two spells of one look casts the game's own.

`examples/mods/old-tom` has a vendor, a spell in a bottle, and a quest with a bit of Lua at its end.

## Plugins in Blood

A plugin decides while something happens: how much a blow takes, whether a spell may be cast, whether someone dies. It is [Blood](https://blood-lang.org) code compiled into the server, with all of `game/` to use. In `mods.d/thick-skin/thick_skin.blood`:

```blood
namespace game

pub fn thick_skin() -> Plugin { Plugin { hurts: .Some(halves) } }

/// Blows and spells take half as much from players. Falls and `world.hurt` don't come by here.
priv fn halves(mut _w: World, mut h: Harming, _data: content.Content) { if h.to is .One(_) { h.amount /= 2 } }
```

The function has the folder's name, with `_` for `-`. Run `tools/live` beside `tools/play server`: it builds the server now and whenever you save, and puts it in the place of the running one, with everybody still connected. The first build takes minutes, later ones less; the world then stands still for a second or two. Code that doesn't compile never gets there. What plugins put into `w.notes` lasts. `tools/live test` runs their tests (`*_tests.blood`). `examples/mods/second-wind` is one with a test.

## In the client

`client.lua` in a mod's folder runs in the players' game, if they have the addon in `client/AddOns/Leyline`. `tools/play` installs it; others copy the folder into their `Interface/AddOns`. It is sent when it changes, and can do what any addon can, so install the addon for servers you trust.

The two halves talk. In `mods.d/talk/main.lua`:

```lua
on("client", function(player, text)
  world.send(player, world.name(player) .. " says " .. text)
end)
```

and then in `mods.d/talk/client.lua`:

```lua
server.on(function(text) print(text) end)
server.send("hello")
```

Your chat says `Anna says hello`, with your own name, and again each time you save `client.lua`.

A message to the server holds 230 letters at most, and players can send whatever they like: check it. Frames made with `CreateFrame` go away when the file changes, but hooks stay. `examples/mods/dodge-roll` has both halves.

## mod.json

It may be left out. All of its fields may be too.

```json
{ "name": "Old Tom", "version": "1.0", "author": "Mark", "about": "A man with a tonic", "api": 1, "needs": ["greeter"] }
```

`api` is the version of these lists that the mod was made for; a server that doesn't know it says so and leaves the mod out. It goes up only when something changes its meaning or goes away. `needs` names the folders of other mods. Mods are read and hear of things in the order of their folders' names, but after those they need, and the last to change a field has it. One that comes while the server runs hears last until the next start.

## Reference

<!-- From here on tools/guide writes; change the code instead. -->

This is version 1 of the API.

### Events

`on(name, function(...) end)`, with what is in brackets as arguments.

- `start()`: This mod's code is in the world, for the first time or after a change. What the old code made is gone.
- `second(now)`: Once a second, by `world.clock()`.
- `client(player, text)`: `server.send(text)` in this mod's own `client.lua`.
- `creature_fight(creature, by)`: It begins a fight.
- `creature_calm(creature)`: Its fight is over and it lives.
- `creature_death(creature, by)`: It died; `by` is nil when nobody did it.
- `creature_arrived(creature)`: It is where `world.move` sent it.
- `creature_gone(creature)`: It left the world for good.
- `talk(player, creature)`: A player speaks to one that `world.talks`.
- `pick(player, creature, line)`: They took a line of a `world.menu`: its number, from 1.
- `login(player, name, level)`
- `logout(player, name)`: They are gone already, so only the name tells who it was.
- `command(player, name, rest)`: They typed `.name rest` in chat, which nobody else sees.
- `chat(player, text)`: They said or yelled something.
- `party_chat(player, text)`
- `guild_chat(player, text)`
- `level(player, level)`
- `death(player)`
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
- `duel(winner, winner_name, loser_name)`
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
- `world.entry(creature)`: Which kind it is: its number in the tables. nil for a player.
- `world.money(player)`: In copper.
- `world.items(player, item)`: How many they carry.
- `os.time()`: Seconds since 1970, by the world's clock.
- `math.random([low], [high])`: As Lua's own, but the same again when the world is replayed.

### Commands

Done when the handler is, in their order. They give nothing back, but for `world.spawn`.

- `world.say(player, text)`: A line in the player's chat window, from nobody.
- `world.announce(text)`: The same for everyone.
- `world.send(player, text)`: To this mod's own `client.lua`, which hears it by `server.on`. Nothing if the player has no addon.
- `world.teleport(player, place)`: Takes a player anywhere. Also `world.teleport(player, x, y, z, [map])`.
- `world.give_item(player, item, [count])`: Puts items in the bags, if there is room.
- `world.take_item(player, item, [count])`: Takes them out, if there are so many.
- `world.give_money(player, copper)`: 10000 copper is a gold piece.
- `world.give_xp(player, amount)`: Experience; levels come by themselves.
- `world.learn(player, spell)`: Puts a spell in their book. Clients show one of a mod's own as the spell it looks like.
- `world.unlearn(player, spell)`: Takes it out.
- `world.push(player, way, speed, up)`: Sends a player flying: "forward", "back", "left", "right" or an angle from where they face, yards a second over the ground, and upwards.
- `world.set_rate(what, times)`: How much of its worth a kill ("xp") or a quest ("quest") gives, for everyone.
- `world.heal(unit, amount)`: Gives back health, up to what they can have.
- `world.hurt(unit, amount, [by])`: Takes health, past armor and shields. `by`, a unit, gets the kill and the enmity.
- `world.spare(unit, seconds)`: Nothing hurts them for so long.
- `world.cast(unit, spell, [target], [at_once])`: Has them cast: as they would themselves, with its time and cost, or at once and for nothing when `at_once` is true.
- `world.give_aura(unit, spell, [seconds], [by])`: Leaves a spell's lasting effects on them without a cast, for its own time unless you say how long.
- `world.take_aura(unit, spell)`: Takes them off.
- `world.stun(unit, seconds)`: They can do nothing.
- `world.root(unit, seconds)`: They can't walk.
- `world.spawn(entry, place, [seconds])`: Makes a creature and gives its id at once, though it is only there once the handler is done; nil when there is no such kind. It goes after so many seconds, 300 unless you say, and when this mod's code changes. This mod hears of it.
- `world.despawn(creature)`: Takes it away. One of the world's own comes back in its time.
- `world.watch(creature or entry)`: This mod hears of that creature, or of all of a kind, as of one it made.
- `world.move(creature, place, [run])`: Sends it to a place on its map, on foot unless `run` is true, where it stays from then on; "creature_arrived" when it is there.
- `world.attack(creature, unit)`: Has it fight someone before anyone else. A player can only strike back at one whose faction lets them.
- `world.calm(creature)`: It stops fighting, where it stands. One that hates whoever is near starts again.
- `world.speak(creature, text, [how], [to])`: It says something for all to hear: "say", "yell", "emote", or "whisper" to one player. `$n` in the text is the name of whom it speaks to.
- `world.set_health(creature, health)`: Its health now. At rest it soon gets back what it lacks.
- `world.set_max_health(creature, health)`: The most it can have, and all of that now.
- `world.set_size(creature, times)`: 1 is its own size, from 0.1 to 10.
- `world.set_faction(creature, faction)`: Whose side it is on: 35 is everyone's friend, 14 everyone's enemy, 7 may be attacked and starts nothing.
- `world.talks(creature, on)`: Players can talk to it, and this mod hears "talk" instead of the game showing a window. Not one that is their enemy.
- `world.menu(player, creature, text, [lines])`: Opens a window at the creature with a text and up to 32 lines to pick from, a list of texts; "pick" has the number of the one they took. `$N` is the player's name.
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
- `test.player(name, [who])`: Someone comes into the world, with `client/AddOns/Leyline` in their client; gives the player. `who` may have `race`, `class` and `level`, a human warrior of level 1 unless it says so by the game's numbers.
- `test.wait(seconds)`: The world goes on for so long, 600 at most.
- `test.type(player, text)`: They type it in chat, also `.commands`.
- `test.heard(player)`: What chat showed them since you last asked, as one text with a line for each.
- `test.talk(player, creature)`: They click on it; stand them near it first.
- `test.pick(player, creature, line)`: They take a line of the window that `world.menu` opened, from 1.
- `test.take_quest(player, creature, quest)`: They take a quest from it.
- `test.hand_in(player, creature, quest)`: They hand it in, and take the first of the rewards to choose from.
- `test.client(player, text)`: As `server.send(text)` in `client.lua`, which itself doesn't run here.
- `test.sent(player)`: What `world.send` told `client.lua` since you last asked, as a list.
- `test.log()`: What the mod wrote or did wrong since you last asked, as one text. What you asked for doesn't fail the test.

### Plugins

From `game/rules.blood`.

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
