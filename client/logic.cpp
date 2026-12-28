#include <algorithm>
#include <cmath>
#include <typeinfo>

#include "game.h"
#include "model.h"
#include "hexagon.h"
#include "renderer.h"
#include "server/global.h"
using namespace std;

namespace client
{


string toString(int i);

// From the middle of one tile to the middle of the next. A tile is 2.4 wide, so this leaves an even gap of about 0.3.
// The server has its own spacing, which only decides which tiles are neighbors.
const float TILE_STEP = 2.7f;	//along a row
const float ROW_STEP = 2.1f;	//from row to row; each row is also half a tile step over from the last

MODEL* GetModel(Game* thegame, int modelNum)
{
	for(list<MODEL*>::iterator index = thegame->models.begin(); index != thegame->models.end(); ++index)
	{
		if((*index)->modelNum == modelNum)
			return (*index);
	}
	return NULL;
}

base* getHexagon(Game* thegame, int i, int p)
{
	for(list<base*>::iterator index = thegame->objects.begin(); index != thegame->objects.end(); ++index)
	{
		if((*index)->coords(i, p) && typeid(hexagon) == typeid(**index))
			return (*index);
	}
	return nullptr;
}

base* getItem(Game* thegame, int i, int p)
{
	for(list<base*>::reverse_iterator rindex = thegame->objects.rbegin(); rindex != thegame->objects.rend(); ++rindex)
	{
		if((*rindex)->rcoords(i, p))
			return (*rindex);
	}
	return nullptr;
}

float distance(float x1, float y1, float x2, float y2)
{
	return static_cast<float>(sqrt(pow(y2 - y1, 2) + pow(x2 - x1, 2)));
}

// The tile under the mouse pointer. False, leaving i and p alone, if it isn't over one.
bool getHovered(Game* thegame, int& i, int& p)
{
	float x, z;
	if(!PixelToBoard(thegame->mouseX, thegame->mouseY, x, z))
		return false;

	base* found = nullptr;
	float dist = 1000.0f;
	for(base* tile : thegame->objects)
	{
		if(typeid(hexagon) != typeid(*tile))
			continue;
		//inside the tile's six sides, plus a little so there are no gaps between neighbors
		float dx = fabs(x - tile->x);
		float dz = fabs(z - (tile->z + 0.05f));	//the model is slightly off center
		if(dx > TILE_STEP / 2 || dz > 1.34f - 0.42f * dx)
			continue;
		float temp = distance(x, z, tile->x, tile->z);
		if(temp < dist)
		{
			dist = temp;
			found = tile;
		}
	}
	if(found == nullptr)
		return false;
	i = found->i;
	p = found->p;
	return true;
}

// Raises the tile under the pointer, and stands every piece on its tile.
// Tiles are always picked as if they were lying flat, so raising one can't move it out from under the pointer.
void UpdateHover(Game* thegame)
{
	int i, p;
	base* tile = getHovered(thegame, i, p) ? getHexagon(thegame, i, p) : nullptr;
	if(thegame->hover != nullptr)
		thegame->hover->y = 0.0f;
	thegame->hover = tile;
	if(tile != nullptr)
		tile->y = 1.0f;

	for(base* item : thegame->objects)
	{
		if(typeid(hexagon) == typeid(*item))
			continue;
		if(base* under = getHexagon(thegame, item->i, item->p))
			item->y = under->y;
	}
}

const float NEAREST_ZOOM = 40.0f;
const float FARTHEST_ZOOM = 80.0f;	//the drawing stops at 100

static bool BoardOnScreen(Game* thegame)
{
	const float margin = 20.0f;
	for(base* tile : thegame->objects)
	{
		if(!OnScreen(tile->x - 1.25f, tile->z, margin) || !OnScreen(tile->x + 1.25f, tile->z, margin)
			|| !OnScreen(tile->x, tile->z - 1.25f, margin) || !OnScreen(tile->x, tile->z + 1.25f, margin))
			return false;
	}
	return true;
}

// Centers the board, and backs away until all of it can be seen.
static void FitBoard(Game* thegame)
{
	float left = 0.0f, right = 0.0f;
	for(base* tile : thegame->objects)
	{
		left = min(left, tile->x);
		right = max(right, tile->x);
	}
	float zoom = NEAREST_ZOOM;
	do
	{
		thegame->camera.SetCamera(zoom, (left + right) / 2);
		zoom += 1.0f;
	} while(!BoardOnScreen(thegame) && zoom <= FARTHEST_ZOOM);
}

void SetupMenu(Game* thegame)
{
	thegame->camera.SetCamera(NEAREST_ZOOM);
	base* temp = NULL;
	float x = 3.5f * TILE_STEP;
	for(int i = 0; i < 6; ++i)
	{
		temp = new hexagon(x, 0.0f, 0.0f, 1.0f, (color)(i + 1), GetModel(thegame, 1), 0, i);
		thegame->objects.insert(thegame->objects.end(), temp);
		x -= TILE_STEP;
	}
	return;
}

void InitGame(Game* thegame, int playerNum, int rings)
{
	int count = rings;
	float x, rx, rz;
	rx = TILE_STEP / 2 * (rings - 1);
	rz = -ROW_STEP * (rings - 1);
	base* temp;
	for(int i = 0; i < rings * 2 - 1; ++i)
	{
		x = rx;
		for(int p = 0; p < count; ++p)
		{
			temp = new hexagon(x, 0.0f, rz, 1.0f, white, GetModel(thegame, 1), i, p);
			thegame->objects.insert(thegame->objects.end(), temp);
			x -= TILE_STEP;
		}
		count += (i + 1 < rings ? 1 : -1);
		rx += (i + 1 < rings ? TILE_STEP / 2 : -TILE_STEP / 2);
		rz += ROW_STEP;
	}
	thegame->playerNum = playerNum;
	FitBoard(thegame);
	return;
}

// What this color earns at the end of a turn, as things are now. The server does the same sum in recalculateMoney.
int Income(Game* thegame, color c)
{
	int income = 0;
	for(base* obj : thegame->objects)
	{
		if(obj->c != c)
			continue;
		switch(obj->m->modelNum)
		{
		case 1:	income += PLOTREVENUE;	break;
		case 2:	income += BASEREVENUE;	break;
		case 3:	income -= TURRETREQ;	break;
		case 4:	income -= WALKERREQ;	break;
		}
	}
	return income;
}

string toString(int i)
{
	char temp[10];
	_itoa_s(i, temp, 10);
	return (string)temp;
}
}
