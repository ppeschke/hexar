# Hexar to-do

## Bugs

- [ ] **Games with 3-6 players crash during setup.** Some starting positions in the server's "Giving out land" switch aren't on the board, so `getHexagon` returns NULL. With 3 players, player 3 starts at row 0, position 10, but that row has 6 spaces. The bad ones: 3 players: player 3; 4 players: players 3 and 4; 5 and 6 players: player 4. So `--seats 3` and up crash for now.
- [ ] **The turn loop ends right after `_play`.** `Game::over` starts as `true`, so the loop in `play_game` never runs. `player::active` is also never given a starting value, and `nextTurn` and `_request` rely on it.
- [ ] **Anyone can play anyone's turn.** The server never checks who sent a command: it always acts for `players[turn - 1]`. With two players, player 2 clicking a tile next to player 1's land buys it for player 1, with player 1's money.
- [ ] **The server and clients disagree about who owns some land.** Clients color the starting tiles and any tile a piece moves onto, but the server never changes its own copy (`hex->c`). So those tiles earn nothing, can still be bought, and can't be built on.
- [ ] **Garbled text.** "has ended their turn" adds a number to a string literal, which moves the pointer instead of adding text. Use `toString`.

## Later

- [ ] Give a dropped player their seat back (Downtown Dynasty does it with saved sessions; `NetworkHeader` still has the fields).