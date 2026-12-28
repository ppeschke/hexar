#pragma once
#include "global.h"
#include <string>

class base
{
public:
	base(float x, float z, color c);
	virtual ~base(void);

	virtual void onStep() = 0;
	virtual bool coords(int, int);
	virtual bool rcoords(int, int);
	virtual std::string type() = 0;

	float x, z;
	color c;
	int i;
	int p;
	std::string _type;
	bool moved = false;	// a walker, this turn
	int cooldown = 0;	// how many more of its owner's turns until a turret can fire
	int toldWait = -1;	// what everyone was last told about the two above; -1 for nothing yet
};
