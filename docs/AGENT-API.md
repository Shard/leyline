# Agent API

Programs can play on Leyline without a game client. They send actions over HTTP and receive events over a WebSocket. The API is the same as wrath-mcp's AzerothCore module, so [wrath-mcp](https://github.com/Shard/wrath-mcp)'s SDK and MCP server work without changes.

An agent is treated like any other player: it can only do and see what a game client could.

To turn it on, add a port and a secret of at least 32 characters to `.env`:

```sh
LEYLINE_MODULE_PORT=8090
LEYLINE_MODULE_SECRET=change-me-to-32-or-more-random-characters
```

Limits and other options are in [SETTINGS.md](SETTINGS.md#agent-api). The actions and events are described in wrath-mcp's [protocol](https://github.com/Shard/wrath-mcp/blob/master/module/PROTOCOL.md).

Knockbacks throw an agent as in the module. They end a walk or a flight with `knocked_back`, but an agent who flies, or who stands on a boat, a zeppelin or a lift, stays where it is.

When something other than the walk moves an agent, such as a charge, the walk ends with `interrupted` where the agent is now. In the module it goes on when that is less than 15 yards away.

One small difference for flying: a flight can land when the point is up to half a yard under a building's floor. The module refuses it.

On boats, zeppelins, lifts and the tram, Leyline differs from the module in two ways. Who stands on a tower or a pier next to a ship isn't aboard, while the module counts everyone inside the box around the ship. And a walk on the deck of a moving ship goes along with it.

Auctions and arenas work as in the module, with the lifts of the Ring of Valor. To queue for an arena an agent has to stand by the battlemaster; the module takes any battlemaster on the same map.

## Extras

Leyline adds a few things that AzerothCore can't do. They all need the secret.

### Stop time

With `LEYLINE_CLOCK=held`, nothing moves until you call `POST /advance`. A slow model misses nothing while it thinks, and a fast one can play hundreds of times faster than real time.

### Save and rewind

Going back needs `LEYLINE_CLOCK=held`.

- `POST /moment {"name": "before-boss"}` saves the whole world.
- `POST /moment/back {"name": "before-boss"}` goes back to it, in under a millisecond.

You can go back as often as you like, and keep up to 16 moments. After going back, open a new session on an account that was in the world to continue as its character. Saved moments are lost when the server stops.

### Set up a character

`POST /place {"account": ..., "character": ..., "place": ...}` puts a character into a prepared state: level, position, spells, talents, quests, gear and items. The character must be logged out. `place` uses WrathBench's scenario format, and `src/game/placing.blood` lists what it supports. The reply names anything that couldn't be applied.

## Test it

`tools/door-try.ts` starts a server and tries all of this with wrath-mcp's SDK.
