# Hexar

A turn-based game on a board of hexagonal tiles, for 1 to 6 players over a network. The server and the client are one Windows program, written in C++20 with OpenGL.

## Build

Visual Studio 2026 (toolset v145), x64 only. From PowerShell in this folder:

```powershell
& "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe" Hexar.slnx -p:Configuration=Debug -p:Platform=x64 -v:m -nologo
```

- The folders `glad`, `glfw` and `glm` must sit next to this one (`..\glad` and so on). They aren't in the repository.
- FreeType comes from vcpkg through `vcpkg.json`, and is installed into `vcpkg_installed\` by the build.
- The program ends up in `x64\Debug\` or `x64\Release\`.
- A new source file has to be added to both `Hexar.vcxproj` and `Hexar.vcxproj.filters`.

## Run

```powershell
.\x64\Debug\Hexar.exe --server --client --seats 2
```

That hosts a two-player game and plays in it. The other player runs `Hexar.exe --ip <address>`. With no options it's a client that asks for the address (`127.0.0.1` for a server on the same computer). `--help` lists everything; keep it in step with `ParseArguments` in `main.cpp`.

- The server listens on TCP port 17000 (`HEXAR_PORT`) and logs to stdout. A client logs to `hexarclient.log` in the folder it was started in.
- There are no automated tests. Check a change by building Debug and Release and playing it with as many clients as it concerns.

Controls: click a tile to buy it, or press B, T or W and click to put a base, turret or walker on it. M moves a walker and F fires a turret: click the piece, unless only one can do it, and then an outlined tile. S sells the piece you click. The same key again takes it back. Space ends the turn, Tab opens the chat, Escape leaves, and 1 to 6 pick a color. Every one of these except clicking tiles is also a button on screen. The speaker has no key: scroll over it to change the volume, click it to mute. That's kept in `HexarSound.txt`, in the folder the game was started in.

## Layout

- `main.cpp`: options, and starting the server (on its own thread when there's a client too) and the client.
- `Network.*`: the connections (Winsock with IOCP), heartbeats and dropping dead connections. Used by both sides.
- `NetworkMessage.*`: the protocol.
- `common.*`: logging, thread, lock and event wrappers, and finding files in `assets\`.
- `server\`: `serverloop.cpp` runs a game from start to finish (setup, turns, income, who's out, catching up a returning player), `gameplay.cpp` handles what players ask for, `server.cpp` handles seats and messages, and `global.h` has the prices and incomes.
- `client\`: `clientloop.cpp` is the main loop, `actions.cpp` handles messages from the server, `logic.cpp` builds the board and finds the tile under the pointer, `GameInputHandler.cpp` and `MenuInputHandler.cpp` handle input, `renderer.cpp` draws, `ui.cpp` lays out everything around the board, `flare.cpp` is the light a turret fires, and `audio.cpp` makes and plays the sounds (there are no sound files; the background chords and blips are all in C major).
- `assets\` is what the game loads. `art\` has the Blender originals and older models, which it doesn't use.

`server\` and `client\` each have their own `Game`, `base`, `hexagon` and `rotator`. The client's are in `namespace client`; put new client code there too, or the names clash.

## UI

- Everything is laid out for 1280 x 720, in pixels from the top left. `FitBoard` in `client\logic.cpp` keeps the board clear of the UI, so change its limits along with the layout.
- A button is a key: `AddButton` in `ui.cpp` notes where it is, and a click there is handled as that key being pressed.

## Protocol

A message is a list of comregs, each a type and usually a struct. The type says what is being asked for or done, so there are no text commands.

- To add one: add it to `ComregType` and `ComregTypeName`, and any struct to the packed section of `NetworkMessage.h`.
- Raise `CURRENT_COMREG_VERSION` whenever the types or structs change. Different versions can't play together.
- `ctSTRING` is for things everyone sees, and goes in the message log. `ctNOTICE` tells one player why they can't do something.
- `ctSTATUS` (whose turn, colors, who's connected or out) and `ctWAIT` (which pieces can't act yet) are sent by `server::SendStatus` whenever they've changed, so nothing else has to announce them.
- Read a payload with `link.As<T>()` and check for null: it's null when the payload is too short.
- `WhyNot`, `MayMove` and `MayFire` in `client\logic.cpp` repeat some of the server's rules, but only to dim buttons and outline tiles. Keep them in step with `gameplay.cpp`.
- When a turret fires, the target leaves `Game::objects` at once, as on the server. Its `Flare` keeps showing it until it lands, and only then come the sound and the message.
- The server decides everything. A client only asks, and changes its board when the server sends the result to everyone. Never trust what a client sends: check the tile exists, who owns it, and whose turn it is (`MayAct`).
- Whatever changes the state of a game must also be covered by `CatchUp`, so a returning player sees it.

## Rules of the game

- Players start in the corners of the board with a base, the tiles within two of it (`BASERADIUS`) and 88 credits. Boards are `max(4, 2 * players)` tiles to a side.
- Only the player whose turn it is can act. Unowned tiles next to your own can be bought.
- Income comes at the end of your turn: tiles earn credits, and every piece costs them: walkers the most, then bases, then turrets. The client shows it after the credits, and works it out itself (`Income` in `client\logic.cpp`), so keep that in step with `recalculateMoney` on the server.
- A player's tiles within two of any of their bases are locked: nobody can take them until that base is destroyed. Bases bought later lock land too, but don't come with any.
- Only walkers move: one space a turn each, onto a tile that isn't locked and doesn't hold a base or a piece of your own. The tile becomes yours without paying for it, and an enemy turret or walker there is removed.
- Turrets destroy one enemy piece a shot, up to five tiles away (`TURRETRANGE`), locked land or not. They're the only thing that can destroy a base. After it's bought, and after each shot, a turret waits five of its owner's turns (`TURRETCOOLDOWN`) before it can fire.
- If you can't pay the upkeep at the end of your turn, your pieces are sold for half their price until you can: walkers first, then bases, then turrets, and of the same kind the furthest from your starting corner first.
- On your turn you can also sell any piece for the same half price. Selling a base unlocks the land around it, unless another base covers it. Tiles can't be sold: they cost no upkeep.
- You're out only when you lose your last tile, which also takes your credits. Losing your base doesn't put you out. The last player left wins. Someone playing alone can go on as long as they like.
- The currency is called credits.

## Disconnecting

- A player who disconnects during a game keeps their seat, and the game waits when it's their turn. The client keeps trying to reconnect.
- The server gives each client a session, which proves whose seat it is. The client keeps it in `HexarSession1.txt` (or 2, 3 and so on) in the folder it was started in, so it also works after a restart.
- The server stops once everyone has left.

## Conventions

- Source files use CRLF line endings and tabs. Some command-line tools write LF, which makes the whole file show up as changed.
- Headers don't use `using namespace std`; source files may.
- Player numbers start at 1 in `Game::turn` and in text, but seats and `players[]` start at 0.
