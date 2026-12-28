#pragma once

#include <list>

#include "player.h"
#include "base.h"

class Game
{
public:
	Game(unsigned int pN);
	~Game(void);

	void CleanObjs();

	std::list<base*> objects;
	player* players;
	bool over;		// also true before play begins
	int playerNum;
	int boardsize;	// how many tiles long each side of the board is
	int turn;		// the player whose turn it is, from 1
};
