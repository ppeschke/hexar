#pragma once
#include <algorithm>
#include <cstdlib>
#include "color.h"

const int PLOTPRICE= 4;
const int TURRETPRICE = 150;
const int WALKERPRICE = 50;
const int BASEPRICE = 75;

const int PLOTREVENUE = 4;

const int BASEREQ = 10;
const int TURRETREQ = 7;
const int WALKERREQ = 20;

// In tiles
const int BASERADIUS = 2;	// the land a player starts with around their base, and the land any base locks
const int TURRETRANGE = 5;	// more than BASERADIUS, or no turret could ever reach a base

// How many of its owner's turns a turret waits after it's bought, and after each shot
const int TURRETCOOLDOWN = 5;

// How many steps it takes to get from one tile to another, on a board this many tiles long on each side.
inline int TilesApart(int boardsize, int i1, int p1, int i2, int p2)
{
	//Up to the middle row, each row starts half a tile before the last one, and after it half a tile later.
	//Taking that out of p leaves columns that run straight across all the rows.
	const int middle = boardsize - 1;
	const int rows = i2 - i1;
	const int columns = (p2 - std::min(i2, middle)) - (p1 - std::min(i1, middle));
	return (std::abs(rows) + std::abs(columns) + std::abs(rows + columns)) / 2;
}
