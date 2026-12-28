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
	bool over;
	int playerNum;
	int turn;
};
