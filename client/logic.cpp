#include <algorithm>
#include <cmath>
#include <typeinfo>

#include "game.h"
#include "model.h"
#include "hexagon.h"
#include "renderer.h"
#include "audio.h"
#include "window.h"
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
	if(tile != nullptr && tile != thegame->hover)
		PlayHover();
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
const float FARTHEST_ZOOM = 110.0f;	//the drawing stops at 150

// The part of the window between the headline and the tools (see ui.cpp)
const float BOARD_TOP = 104.0f;
const float BOARD_BOTTOM = 624.0f;

static bool RoomFor(Game* thegame, float x, float y)
{
	const float margin = 20.0f;
	if(x < margin || x > WINDOW_WIDTH - margin || y < BOARD_TOP || y > BOARD_BOTTOM)
		return false;
	if(x < 250.0f && y < 40.0f + 40.0f * thegame->playerNum)	//the players
		return false;
	return x < 1010.0f || y > 250.0f;	//the messages
}

static bool BoardFits(Game* thegame)
{
	const float corners[4][2] = { { -1.25f, 0.0f }, { 1.25f, 0.0f }, { 0.0f, -1.25f }, { 0.0f, 1.25f } };
	for(base* tile : thegame->objects)
	{
		for(const float* corner : corners)
		{
			glm::vec2 at;
			if(!BoardToPixel(tile->x + corner[0], 0.0f, tile->z + corner[1], at) || !RoomFor(thegame, at.x, at.y))
				return false;
		}
	}
	return true;
}

// Centers the board in the room there is for it, and backs away until all of it fits.
static void FitBoard(Game* thegame)
{
	float left = 0.0f, right = 0.0f, back = 0.0f, front = 0.0f;
	for(base* tile : thegame->objects)
	{
		left = min(left, tile->x);
		right = max(right, tile->x);
		back = min(back, tile->z);
		front = max(front, tile->z);
	}
	float zoom = NEAREST_ZOOM, z = 0.0f;
	do
	{
		//the front looks bigger than the back, so the middle row isn't in the middle of the picture
		for(int i = 0; i < 4; ++i)
		{
			glm::vec2 top, bottom;
			thegame->camera.SetCamera(zoom, (left + right) / 2, z);
			if(BoardToPixel(0.0f, 0.0f, back, top) && BoardToPixel(0.0f, 0.0f, front, bottom))
				z += ((top.y + bottom.y) - (BOARD_TOP + BOARD_BOTTOM)) / 2 * (front - back) / (bottom.y - top.y);
		}
		thegame->camera.SetCamera(zoom, (left + right) / 2, z);
		zoom += 1.0f;
	} while(!BoardFits(thegame) && zoom <= FARTHEST_ZOOM);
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
	thegame->rings = rings;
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
		case 2:	income -= BASEREQ;	break;
		case 3:	income -= TURRETREQ;	break;
		case 4:	income -= WALKERREQ;	break;
		}
	}
	return income;
}

// How many of a kind this color has: tiles (1), bases (2), turrets (3) or walkers (4). Or only those that don't have to wait.
int CountPieces(Game* thegame, color c, int modelNum, bool ready)
{
	int count = 0;
	for(base* obj : thegame->objects)
	{
		if(obj->c == c && obj->m->modelNum == modelNum && (!ready || obj->wait == 0))
			++count;
	}
	return count;
}

// What the server pays for this player's piece; 0 for anything else.
int SalePrice(Game* thegame, const base* item)
{
	if(item == nullptr || item->c != thegame->playerColor)
		return 0;
	switch(item->m->modelNum)
	{
	case 2:	return BASEPRICE / 2;
	case 3:	return TURRETPRICE / 2;
	case 4:	return WALKERPRICE / 2;
	}
	return 0;
}

int CountSellable(Game* thegame)
{
	int count = 0;
	for(base* obj : thegame->objects)
		count += (SalePrice(thegame, obj) > 0);
	return count;
}

// Why one of the tools (B, W, T, M, F or S) can't be used now; empty if it can. This and the two below only decide what
// the player is shown: the server checks everything itself, in gameplay.cpp.
string WhyNot(Game* thegame, char tool)
{
	const GameStatus& status = thegame->status;
	if(!thegame->seated)
		return "You're not connected right now.";
	if(status.over)
		return "The game is over.";
	if(status.turn != thegame->seat)
		return "It's not your turn.";
	const color c = thegame->playerColor;
	if(tool == 'M')
	{
		if(CountPieces(thegame, c, 4, false) == 0)
			return "You have no walkers.";
		return CountPieces(thegame, c, 4, true) == 0 ? "Your walkers have all moved this turn." : "";
	}
	if(tool == 'F')
	{
		if(CountPieces(thegame, c, 3, false) == 0)
			return "You have no turrets.";
		return CountPieces(thegame, c, 3, true) == 0 ? "None of your turrets can fire yet." : "";
	}
	if(tool == 'S')
		return CountSellable(thegame) == 0 ? "You have nothing to sell." : "";
	const int price = (tool == 'B' ? BASEPRICE : tool == 'W' ? WALKERPRICE : TURRETPRICE);
	if(thegame->credits >= price)
		return "";
	return string(tool == 'B' ? "A base" : tool == 'W' ? "A walker" : "A turret") + " costs " + toString(price) + " credits.";
}

static bool Locked(Game* thegame, base* tile)
{
	for(base* obj : thegame->objects)
	{
		if(obj->m->modelNum == 2 && obj->c == tile->c && TilesApart(thegame->rings, obj->i, obj->p, tile->i, tile->p) <= BASERADIUS)
			return true;
	}
	return false;
}

bool MayMove(Game* thegame, base* walker, base* tile)
{
	if(TilesApart(thegame->rings, walker->i, walker->p, tile->i, tile->p) != 1)
		return false;
	base* other = getItem(thegame, tile->i, tile->p);
	if(other && (other->m->modelNum == 2 || other->c == walker->c))
		return false;
	return tile->c == walker->c || !Locked(thegame, tile);
}

bool MayFire(Game* thegame, base* turret, base* target)
{
	return target->m->modelNum != 1 && target->c != turret->c
		&& TilesApart(thegame->rings, turret->i, turret->p, target->i, target->p) <= TURRETRANGE;
}

string toString(int i)
{
	char temp[10];
	_itoa_s(i, temp, 10);
	return (string)temp;
}
}
