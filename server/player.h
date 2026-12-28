#pragma once

#include "global.h"

class player
{
public:
	player(void);
	~player(void);

	color c;
	bool active;	// still in the game: false once they've lost all their land
	int credits;
};
