#pragma once
// Hosts a game for this many players (1 to MAX_PLAYERS) until everyone has left or the program is
// ending (see AbortGame). False if it couldn't start, or everyone left before the game began.
bool RunServer(int seats);
