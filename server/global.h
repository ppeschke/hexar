#pragma once
#include "color.h"

const int PLOTPRICE= 4;
const int TURRETPRICE = 150;
const int WALKERPRICE = 50;
const int BASEPRICE = 75;

const int PLOTREVENUE = 4;
const int BASEREVENUE = 10;

const int TURRETREQ = 7;
const int WALKERREQ = 20;

// In tiles
const int BASERADIUS = 2;	// the land a player starts with around their base, and the land any base locks
const int TURRETRANGE = 5;	// more than BASERADIUS, or no turret could ever reach a base

// How many of its owner's turns a turret waits after it's bought, and after each shot
const int TURRETCOOLDOWN = 5;
